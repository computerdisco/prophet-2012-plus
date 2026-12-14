#include "types.h"
#include <wx/wx.h>
#include <wx/spinctrl.h>
#include <wx/wrapsizer.h>
#include <algorithm>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "main.h"
#include "soundparam.h"
#include "envdisp.h"
#include "analogueplus.h"
#include "ui.h"

#define FLD(n) [](sound_param_ts &p) -> uint8_t & { return p.val_s.n; }

namespace
{
   wxString rate(int v, const wxString &zero = wxEmptyString)
   {
      if(v == 63) return wxT("Infinite");
      if(v == 0 && !zero.empty()) return zero;
      return wxString::Format(wxT("%d"), v);
   }
   wxString half(int v) { return wxString::Format(wxT("%d"), v / 2); }
   wxString signedv(int v) { return wxString::Format(wxT("%+d"), v); }
   int word(const uint8_t *hi_lo) { return ((int)hi_lo[0] << 8) | hi_lo[1]; }
}

AnaloguePlus::AnaloguePlus(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, MySoundParam *owner, uint8_t sound) :
   wxPanel(parent, wxID_ANY), m_topframe(topframe), m_proph(proph), m_owner(owner), m_sound(sound), m_busy(false), m_vca(NULL), m_vcf(NULL)
{
   for(int i = 0; i < 16; i++) m_chip[i] = NULL;
   SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *page = new wxBoxSizer(wxVERTICAL);
   Ui::CardGrid *grid = new Ui::CardGrid(this, 300, 3);
   page->Add(grid, 1, wxEXPAND);
   auto busy = [this]() { return m_busy; };

   // one row that edits a single byte-sized field on this sound (and its stereo partner)
   auto field = [this, busy](wxWindow *p, wxSizer *into, const wxString &label, int lo, int hi, std::function<uint8_t&(sound_param_ts &)> f, int bias,
                             std::function<wxString(int)> fmt, const wxString &hint) {
      m_pull.push_back(Ui::sliderRow(p, into, label, lo, hi,
         [this, f, bias]() { return (int)f(m_proph->m_sound_param_as[m_sound]) - bias; },
         [this, f, bias](int v) { forSoundAndPartner([&](uint8_t s) { f(m_proph->m_sound_param_as[s]) = (uint8_t)(v + bias); }); commit(); },
         fmt, busy));
      (void)hint;
   };

   // ---- column 0: the two envelopes (what happens over time)
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Volume envelope (VCA)"), false, true, Theme::ACCENT_TEAL);
      wxBoxSizer *b = card->body();
      m_vca = new EnvDisp(card, wxID_ANY, wxDefaultPosition, wxSize(300, 170));
      m_vca->SetMinSize(wxSize(300, 170)); m_vca->SetMaxSize(wxSize(300, 170));
      b->Add(m_vca, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, Ui::S3);
      field(card, b, wxT("Attack"), 0, 62, FLD(amp_attack_rate), 0, [](int v) { return rate(v, wxT("Instant")); }, wxT("How quickly the sound swells up. Instant = at once."));
      field(card, b, wxT("Decay"), 1, 63, FLD(amp_decay_rate), 0, [](int v) { return rate(v); }, wxT("How quickly it falls to the sustain level."));
      field(card, b, wxT("Sustain"), 0, 255, FLD(amp_sustain_level), 0, [](int v) { return v == 0 ? wxString(wxT("Off")) : half(v); }, wxT("The level held while the key is down."));
      field(card, b, wxT("Release"), 1, 63, FLD(amp_release_rate), 0, [](int v) { return rate(v); }, wxT("How quickly it dies away after the key is let go."));
      field(card, b, wxT("2nd release"), 1, 63, FLD(amp_2nd_release_rate), 0, [](int v) { return rate(v); }, wxT("A second, slower tail after the release."));
      card->finish(); grid->add(card, 0);
   }
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Filter envelope (VCF)"), false, true, Theme::ACCENT_TEAL);
      wxBoxSizer *b = card->body();
      m_vcf = new EnvDisp(card, wxID_ANY, wxDefaultPosition, wxSize(300, 170));
      m_vcf->SetMinSize(wxSize(300, 170)); m_vcf->SetMaxSize(wxSize(300, 170));
      b->Add(m_vcf, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, Ui::S3);
      field(card, b, wxT("Attack"), 0, 62, FLD(filt_attack_rate), 0, [](int v) { return rate(v, wxT("Instant")); }, wxT("How quickly the filter opens."));
      field(card, b, wxT("Decay"), 1, 63, FLD(filt_decay_rate), 0, [](int v) { return rate(v); }, wxT("How quickly the filter falls to its sustain level."));
      field(card, b, wxT("Sustain"), 0, 255, FLD(filt_sustain_level), 0, [](int v) { return v == 0 ? wxString(wxT("Off")) : half(v); }, wxT("Where the filter rests while the key is down."));
      field(card, b, wxT("Release"), 1, 63, FLD(filt_release_rate), 0, [](int v) { return rate(v); }, wxT("How the filter closes after the key is let go."));
      field(card, b, wxT("2nd release"), 1, 63, FLD(filt_2nd_release_rate), 0, [](int v) { return rate(v); }, wxT("A second, slower closing."));
      card->finish(); grid->add(card, 1);
   }

   // ---- column 1: the filter itself, how hard you play, and which sounds follow your edits
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Filter"), false, true, Theme::ACCENT_TEAL);
      wxBoxSizer *b = card->body();
      m_pull.push_back(Ui::sliderRow(card, b, wxT("Cutoff"), 0, 255,
         [this]() { return std::max(0, (word(m_proph->m_sound_param_as[m_sound].val_s.filt_cutoff) - 127) / 128); },
         [this](int v) {
            int t = v * 128 + 127;
            forSoundAndPartner([&](uint8_t s) { m_proph->m_sound_param_as[s].val_s.filt_cutoff[1] = t & 0xff; m_proph->m_sound_param_as[s].val_s.filt_cutoff[0] = (t & 0xff00) >> 8; });
            commit(); }, half, busy));
      m_pull.push_back(Ui::sliderRow(card, b, wxT("Resonance"), 0, 255,
         [this]() { int t = word(m_proph->m_sound_param_as[m_sound].val_s.filt_resonance); return t == 0 ? 0 : std::max(0, (t - 63) / 64); },
         [this](int v) {
            int t = v * 64 + 63;
            forSoundAndPartner([&](uint8_t s) { m_proph->m_sound_param_as[s].val_s.filt_resonance[1] = t & 0xff; m_proph->m_sound_param_as[s].val_s.filt_resonance[0] = (t & 0xff00) >> 8; });
            commit(); }, half, busy));
      field(card, b, wxT("Envelope amount"), -127, 127, FLD(filt_env_amount), 0x80, signedv, wxT("How far the filter envelope opens (or, below zero, closes) the filter."));
      field(card, b, wxT("Keyboard tracking"), 0, 255, FLD(filt_key_tracking), 0, half, wxT("Higher notes open the filter more, so the tone stays even across the keys."));
      card->finish(); grid->add(card, 2);
   }
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Velocity response"), false, true, Theme::ACCENT_TEAL);
      wxBoxSizer *b = card->body();
      field(card, b, wxT("Attack speed"), -127, 127, FLD(attack_vel_sensitivity), 0x80, signedv, wxT("Harder playing shortens (or lengthens) the volume attack."));
      field(card, b, wxT("Release speed"), -127, 127, FLD(release_vel_sensitivity), 0x80, signedv, wxT("How key speed changes the release time."));
      field(card, b, wxT("Volume"), -127, 127, FLD(amp_peak_vel_sensitivity), 0x80, signedv, wxT("How much harder playing raises the volume."));
      field(card, b, wxT("Brightness"), -127, 127, FLD(filt_peak_vel_sensitivity), 0x80, signedv, wxT("How much harder playing opens the filter."));
      card->finish(); grid->add(card, 2);
   }
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Link edits to"), false, true, Theme::ACCENT_TEAL);
      wxBoxSizer *b = card->body();
      b->Add(Ui::note(card, wxT("Tick the sounds that should follow the changes you make here. The sound you are editing is always changed.")), 0, wxBOTTOM, Ui::S2);
      wxWrapSizer *chips = new wxWrapSizer(wxHORIZONTAL);
      for(int i = 0; i < 16; i++)
      {
         m_chip[i] = new Ui::Chip(card, wxString::Format(wxT("%d"), i + 1), [this, i]() {
            if(i == m_sound) return;
            m_owner->setLinked(i, !m_owner->isLinked(i));
            m_owner->refreshLinks();
         });
         chips->Add(m_chip[i], 0, wxRIGHT | wxBOTTOM, i == 7 ? Ui::S5 : Ui::S2);
      }
      b->Add(chips, 0, wxEXPAND | wxBOTTOM, Ui::S2);
      wxBoxSizer *btns = new wxBoxSizer(wxHORIZONTAL);
      ThemedButton *all = new ThemedButton(card, wxID_ANY, wxT("All"), wxDefaultPosition, wxSize(80, 30));
      ThemedButton *none = new ThemedButton(card, wxID_ANY, wxT("None"), wxDefaultPosition, wxSize(80, 30));
      ThemedButton *bank = new ThemedButton(card, wxID_ANY, wxT("Same bank"), wxDefaultPosition, wxSize(120, 30));
      btns->Add(all, 0, wxRIGHT, Ui::S2); btns->Add(none, 0, wxRIGHT, Ui::S2); btns->Add(bank, 0);
      b->Add(btns, 0, wxBOTTOM, Ui::S2);
      m_link_note = Ui::note(card, wxEmptyString);
      b->Add(m_link_note, 0);
      all->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_owner->setAllLinked(true); m_owner->refreshLinks(); });
      none->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_owner->setAllLinked(false); m_owner->refreshLinks(); });
      bank->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { for(int i = 0; i < 16; i++) m_owner->setLinked(i, (i / 8) == (m_sound / 8)); m_owner->refreshLinks(); });
      card->finish(); grid->add(card, Ui::CardGrid::FULL);
   }

   SetSizer(page);
   update();
}

template<class F> void AnaloguePlus::forSoundAndPartner(F f)
{
   f(m_sound);
   if(m_proph->getStereoMode()) f((uint8_t)(m_sound < 8 ? m_sound + 8 : m_sound - 8));
}

void AnaloguePlus::setSound(uint8_t sound) { m_sound = sound; update(); }

void AnaloguePlus::commit(void)
{
   bool linked = m_owner->syncLinked();                 // pass the change on to the linked sounds
   m_proph->updateParamBytesFromStruct();
   if(m_topframe->getOnlineUpdateActive())
   {
      if(linked) m_owner->transferLinked();
      else if(m_proph->transferSoundParam2Proph(m_sound)) m_topframe->transferStarted();
   }
   m_owner->updateGUI();                                // refreshes this page and the classic one
}

void AnaloguePlus::refreshLinks(void)
{
   int n = 0;
   for(int i = 0; i < 16; i++)
   {
      if(!m_chip[i]) continue;
      bool on = m_owner->isLinked(i) && i != m_sound;
      m_chip[i]->setOn(on || i == m_sound);
      if(on) n++;
   }
   m_link_note->SetLabel(n == 0 ? wxString(wxT("Editing this sound only.")) : wxString::Format(wxT("Editing this sound and %d other%s."), n, n == 1 ? wxT("") : wxT("s")));
}

void AnaloguePlus::update(void)
{
   m_busy = true;
   for(auto &f : m_pull) f();
   const auto &v = m_proph->m_sound_param_as[m_sound].val_s;
   m_vca->clearView();
   m_vca->drawADSR(v.amp_attack_rate, v.amp_decay_rate, v.amp_sustain_level, v.amp_release_rate, v.amp_2nd_release_rate, 255, wxColour(0x30, 0xff, 0x60), 0, 1);
   m_vca->Refresh();
   m_vcf->clearView();
   m_vcf->drawADSR(v.filt_attack_rate, v.filt_decay_rate, v.filt_sustain_level, v.filt_release_rate, v.filt_2nd_release_rate, 255, wxColour(0x30, 0xff, 0x60), 0, 1);
   m_vcf->Refresh();
   refreshLinks();
   m_busy = false;
}
