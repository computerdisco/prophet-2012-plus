#include "types.h"
#include <wx/wx.h>
#include <algorithm>
#include <math.h>
#include <memory>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "audio.h"
#include "memory.h"
#include "main.h"
#include "samplehost.h"
#include "blenddlg.h"

extern "C"
{
   #include "samplerate.h"
}

static const unsigned RATES[3] = { 15625, 31250, 41667 };

unsigned BlendDlg::rateOf(int slot) const
{
   return m_host->rate(slot);
}

// a sample as -1..1 floats at the wanted rate
void BlendDlg::fetch(int slot, unsigned toRate, std::vector<float> &out) const
{
   uint32_t n = m_host->words(slot);
   const uint16_t *p = m_host->data(slot);
   std::vector<float> in(n);
   for(uint32_t i = 0; i < n; i++) in[i] = ((int)p[i] - 2048) / 2048.0f;
   unsigned from = rateOf(slot);
   if(from == toRate || n < 2) { out = in; return; }
   std::vector<float> o((size_t)(n * (double)toRate / from) + 64);
   SRC_DATA sd; memset(&sd, 0, sizeof(sd));
   sd.data_in = &in[0]; sd.data_out = &o[0];
   sd.input_frames = (long)n; sd.output_frames = (long)o.size();
   sd.src_ratio = (double)toRate / from;
   src_simple(&sd, SRC_SINC_MEDIUM_QUALITY, 1);
   o.resize((size_t)sd.output_frames_gen);
   out = o;
}

// words still free in the bank of the destination slot (what the slot already holds is given back when it is replaced)
int BlendDlg::bankFree(int destSlot) const
{
   return m_host->freeFor(destSlot);
}

BlendDlg::~BlendDlg() { if(m_ownHost) delete m_host; }

BlendDlg::BlendDlg(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, int firstSound, SampleHost *host) :
   wxDialog(parent, wxID_ANY, wxT("Blend two samples"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE),
   m_main(main), m_proph(proph), m_host(host ? host : new ProphHost(proph)), m_ownHost(host == NULL), m_audio(audio), m_done(false), m_building(true), m_outRate(31250), m_fits(false)
{
   SetBackgroundColour(Theme::PANEL);
   for(int i = 0; i < m_host->slotCount(); i++) if(m_host->words(i)) m_loaded.push_back(i);

   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxStaticText *intro = new wxStaticText(this, wxID_ANY, wxT("Combine two of your samples into one new sound: layer them, fade from one into the other, or play one after the other."));
   intro->SetForegroundColour(Theme::mutedText()); intro->Wrap(560);
   v->Add(intro, 0, wxALL, 16);

   wxFlexGridSizer *g = new wxFlexGridSizer(2, 10, 12); g->AddGrowableCol(1);
   auto row = [&](const wxString &label, wxWindow *w) {
      g->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
      g->Add(w, 1, wxEXPAND);
   };
   m_a = new wxChoice(this, wxID_ANY); m_b = new wxChoice(this, wxID_ANY);
   int ia = 0, ib = 0;
   for(size_t k = 0; k < m_loaded.size(); k++)
   {
      int s = m_loaded[k];
      wxString t = wxString::Format(wxT("%d   %s  (%.1f KW)"), s + 1, wxString::FromUTF8(m_host->name(s).c_str()), m_host->words(s) / 1024.0);
      m_a->Append(t); m_b->Append(t);
      if(s == firstSound) ia = (int)k;
   }
   ib = m_loaded.size() > 1 ? (ia + 1) % (int)m_loaded.size() : 0;
   m_a->SetSelection(ia); m_b->SetSelection(ib);
   row(wxT("First sample"), m_a);
   row(wxT("Second sample"), m_b);
   m_mode = new wxChoice(this, wxID_ANY);
   m_mode->Append(wxT("Mix: layer them together"));
   m_mode->Append(wxT("Crossfade: first fades into the second"));
   m_mode->Append(wxT("Join: the first, then the second"));
   m_mode->SetSelection(0);
   row(wxT("How"), m_mode);
   m_balance = new ThemedSlider(this, wxID_ANY, 50, 0, 100, wxDefaultPosition, wxSize(300, 40), wxSL_HORIZONTAL | wxSL_LABELS);
   m_balLabel = new wxStaticText(this, wxID_ANY, wxT("Balance"));
   g->Add(m_balLabel, 0, wxALIGN_CENTER_VERTICAL); g->Add(m_balance, 1, wxEXPAND);
   m_rate = new wxChoice(this, wxID_ANY);
   m_rate->Append(wxT("15.625 kHz  (smallest)")); m_rate->Append(wxT("31.25 kHz")); m_rate->Append(wxT("41.667 kHz  (best quality)"));
   unsigned ra = m_loaded.empty() ? 31250 : rateOf(m_loaded[ia]), rb = m_loaded.empty() ? 31250 : rateOf(m_loaded[ib]);
   unsigned hi = std::max(ra, rb);
   m_rate->SetSelection(hi <= 15625 ? 0 : (hi <= 31250 ? 1 : 2));
   row(wxT("Sample rate"), m_rate);
   m_dest = new wxChoice(this, wxID_ANY);
   row(wxT("Put the result in"), m_dest);
   m_name = new wxTextCtrl(this, wxID_ANY, wxEmptyString);
   m_name->SetMaxLength(10);
   m_name->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { m_name->SetName(wxT("user")); });   // typed by hand: keep it
   row(wxT("Name"), m_name);
   v->Add(g, 0, wxEXPAND | wxLEFT | wxRIGHT, 16);

   m_info = new wxStaticText(this, wxID_ANY, wxEmptyString);
   m_info->SetMinSize(wxSize(560, 54));
   v->Add(m_info, 0, wxALL, 16);

   wxBoxSizer *b = new wxBoxSizer(wxHORIZONTAL);
   m_hear = new ThemedButton(this, wxID_ANY, wxT("HEAR IT"), wxDefaultPosition, wxSize(130, 36));
   m_go = new ThemedButton(this, wxID_ANY, wxT("BLEND"), wxDefaultPosition, wxSize(150, 36));
   m_go->SetName(wxT("accent-teal"));
   ThemedButton *cancel = new ThemedButton(this, wxID_ANY, wxT("CANCEL"), wxDefaultPosition, wxSize(110, 36));
   b->Add(m_hear, 0, wxRIGHT, 10); b->AddStretchSpacer(1); b->Add(m_go, 0, wxRIGHT, 10); b->Add(cancel);
   v->Add(b, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 16);

   auto again = [this](wxCommandEvent &) { if(!m_building) { refreshDest(); rebuild(); } };
   m_a->Bind(wxEVT_CHOICE, again); m_b->Bind(wxEVT_CHOICE, again);
   m_mode->Bind(wxEVT_CHOICE, again); m_rate->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { if(!m_building) rebuild(); });
   m_dest->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { if(!m_building) rebuild(); });
   m_balance->Bind(wxEVT_SCROLL_CHANGED, [this](wxScrollEvent &) { if(!m_building) rebuild(); });
   m_balance->Bind(wxEVT_SCROLL_THUMBRELEASE, [this](wxScrollEvent &) { if(!m_building) rebuild(); });
   m_hear->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { play(); });
   m_go->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { commit(); });
   cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_audio->stop(); EndModal(wxID_CANCEL); });
   Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) { m_audio->stop(); e.Skip(); });

   SetSizerAndFit(v);
   Theme::apply(this);
   CentreOnParent();
   refreshDest();
   m_building = false;
   rebuild();
}

// the places the result can go: a free slot, or over one of the two samples
void BlendDlg::refreshDest(void)
{
   bool was = m_building; m_building = true;
   m_dest->Clear(); m_destSlots.clear();
   if(m_loaded.empty()) { m_building = was; return; }
   int a = m_loaded[std::max(0, m_a->GetSelection())], b = m_loaded[std::max(0, m_b->GetSelection())];
   for(int s = 0; s < m_host->slotCount(); s++)
      if(!m_host->words(s)) { m_destSlots.push_back(s); m_dest->Append(wxString::Format(wxT("Sample %d  (empty)"), s + 1)); }
   m_destSlots.push_back(a); m_dest->Append(wxString::Format(wxT("Replace the first sample (%d)"), a + 1));
   if(b != a) { m_destSlots.push_back(b); m_dest->Append(wxString::Format(wxT("Replace the second sample (%d)"), b + 1)); }
   m_dest->SetSelection(0);
   m_building = was;
}

void BlendDlg::rebuild(void)
{
   m_words.clear(); m_fits = false;
   m_go->Enable(false); m_hear->Enable(false);
   int mode = m_mode->GetSelection();
   m_balance->Enable(mode == 0);
   m_balLabel->SetLabel(mode == 0 ? wxT("Balance (first <-> second)") : wxT("Balance (only for Mix)"));
   if(m_loaded.size() < 2) { m_info->SetLabel(wxT("You need at least two samples in memory to blend. Import another one first.")); return; }
   int sa = m_loaded[m_a->GetSelection()], sb = m_loaded[m_b->GetSelection()];
   if(sa == sb) { m_info->SetLabel(wxT("Choose two different samples.")); return; }
   m_outRate = RATES[std::max(0, m_rate->GetSelection())];
   std::vector<float> a, b; fetch(sa, m_outRate, a); fetch(sb, m_outRate, b);
   size_t la = a.size(), lb = b.size();
   std::vector<float> o;
   if(mode == 0)
   {
      double bal = m_balance->GetValue() / 100.0;
      double wa = bal < 0.5 ? 1.0 : 2.0 * (1.0 - bal), wb = bal > 0.5 ? 1.0 : 2.0 * bal;      // the middle is both at full level; moving over turns one down
      o.assign(std::max(la, lb), 0.0f);
      for(size_t i = 0; i < la; i++) o[i] += (float)(a[i] * wa);
      for(size_t i = 0; i < lb; i++) o[i] += (float)(b[i] * wb);
   }
   else if(mode == 1)
   {
      size_t n = std::max(la, lb); o.assign(n, 0.0f);
      for(size_t i = 0; i < n; i++)
      {
         double t = n > 1 ? (double)i / (n - 1) : 0.0;
         double ga = cos(t * 1.5707963267949), gb = sin(t * 1.5707963267949);
         o[i] = (float)((i < la ? a[i] : 0.0f) * ga + (i < lb ? b[i] : 0.0f) * gb);
      }
   }
   else
   {
      o = a; o.insert(o.end(), b.begin(), b.end());
      size_t x = std::min<size_t>(std::min(la, lb), (size_t)(m_outRate * 0.004));              // a few ms of overlap hides the join
      for(size_t i = 0; i < x; i++) { float t = (float)i / x; o[la - x + i] = a[la - x + i] * (1.0f - t) + b[i] * t; }
      if(x) { o.erase(o.begin() + la, o.begin() + la + x); }
   }
   float pk = 1e-6f; for(float v : o) pk = std::max(pk, fabsf(v));
   if(pk > 0.98f) for(float &v : o) v = v / pk * 0.98f;                                          // never clip; never boost
   if(o.size() > MAX_SAMPLE_WORDS_PER_MEMORY) o.resize(MAX_SAMPLE_WORDS_PER_MEMORY);
   m_words.resize(o.size());
   for(size_t i = 0; i < o.size(); i++) { int w = 2048 + (int)floor(o[i] * 2040.0f + 0.5f); m_words[i] = (uint16_t)std::max(0, std::min(4095, w)); }

   int dest = m_destSlots.empty() ? sa : m_destSlots[std::max(0, m_dest->GetSelection())];
   int free = bankFree(dest);
   m_fits = (int)m_words.size() <= free;
   wxString name = m_name->GetValue();
   if(name.empty() || m_name->GetName() != wxT("user"))
   {
      wxString na = wxString::FromUTF8(m_host->name(sa).c_str()), nb = wxString::FromUTF8(m_host->name(sb).c_str());
      m_name->ChangeValue((na.Left(4) + wxT("+") + nb.Left(5)).Trim());
   }
   wxString msg = wxString::Format(wxT("The blend is %.1f KW (%.2f s at %.3f kHz). That bank has %.1f KW free for it."),
      m_words.size() / 1024.0, (double)m_words.size() / m_outRate, m_outRate / 1000.0, free / 1024.0);
   if(!m_fits) msg += wxT("\nIt does not fit. Pick a lower sample rate, or put the result in the other bank.");
   m_info->SetLabel(msg);
   m_info->SetForegroundColour(m_fits ? Theme::mutedText() : wxColour(0xff, 0x70, 0x70));
   m_go->Enable(m_fits && !m_words.empty()); m_hear->Enable(!m_words.empty());
   Layout();
}

void BlendDlg::play(void)
{
   if(m_words.empty()) return;
   m_audio->stop();
   m_audio->setAudioData(&m_words[0], (uint32_t)m_words.size());
   m_audio->play(false, m_outRate);
}

void BlendDlg::commit(void)
{
   if(!m_fits || m_words.empty() || m_destSlots.empty()) return;
   m_audio->stop();
   int sa = m_loaded[m_a->GetSelection()];
   int dest = m_destSlots[std::max(0, m_dest->GetSelection())];
   if(!m_host->prophet())                                   // a Studio 440 pad: the host keeps the undo
   {
      if(!m_host->put(dest, m_words, m_outRate, std::string(m_name->GetValue().mb_str()))) return;
      m_done = true; EndModal(wxID_OK); return;
   }
   Proph2000 *p = m_proph;
   // before the change: the audio and the settings of the destination, so undo can bring it all back
   auto before = std::make_shared<Proph2000::SampleBackup>(p->backupSample((uint8_t)dest));
   auto after = std::make_shared<Proph2000::SampleBackup>();
   uint8_t d = (uint8_t)dest;
   m_main->beginUndoStep([p, d, before]() { p->restoreSample(d, *before); }, [p, d, after]() { p->restoreSample(d, *after); });

   bool fresh = p->getSampleWords(d) == 0;
   if(fresh && dest != sa)                                       // a new sound starts with the first sample's envelopes, filter and root key
   {
      auto &s = p->m_sound_param_as[sa].val_s; auto &t = p->m_sound_param_as[dest].val_s;
      t.amp_attack_rate = s.amp_attack_rate; t.amp_decay_rate = s.amp_decay_rate; t.amp_sustain_level = s.amp_sustain_level;
      t.amp_release_rate = s.amp_release_rate; t.amp_2nd_release_rate = s.amp_2nd_release_rate; t.amp_peak_vel_sensitivity = s.amp_peak_vel_sensitivity;
      t.filt_attack_rate = s.filt_attack_rate; t.filt_decay_rate = s.filt_decay_rate; t.filt_sustain_level = s.filt_sustain_level;
      t.filt_release_rate = s.filt_release_rate; t.filt_2nd_release_rate = s.filt_2nd_release_rate; t.filt_peak_vel_sensitivity = s.filt_peak_vel_sensitivity;
      t.filt_resonance[0] = s.filt_resonance[0]; t.filt_resonance[1] = s.filt_resonance[1];
      t.filt_cutoff[0] = s.filt_cutoff[0]; t.filt_cutoff[1] = s.filt_cutoff[1];
      t.filt_env_amount = s.filt_env_amount; t.filt_key_tracking = s.filt_key_tracking;
      t.attack_vel_sensitivity = s.attack_vel_sensitivity; t.release_vel_sensitivity = s.release_vel_sensitivity;
      t.root_key = s.root_key; t.tune_table = s.tune_table;
   }
   p->setSampleName(m_name->GetValue().mb_str(), d);
   p->setSampleData(d, &m_words[0], (uint32_t)m_words.size(), m_outRate);
   *after = p->backupSample(d);
   if(p->onParamsChanged) p->onParamsChanged();                  // registers the step (the audio is not in the parameter snapshot)
   m_done = true;
   EndModal(wxID_OK);
}
