#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/spinctrl.h>
#include <math.h>
#include <algorithm>
#include "stopwatch.h"
#include <list>
#include <map>
using namespace std;
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "main.h"
#include "soundparam.h"
#include "hexpanel.h"
#include "sampleplus.h"
#include "scan.h"
#include "ui.h"
#include "scope.h"

static wxString noteStr(int n)
{
   static const char *nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
   return wxString::Format(wxT("%s%d"), wxString::FromUTF8(nm[((n % 12) + 12) % 12]), n / 12 - 2);
}

// ---------------------------------------------------------------- a mini keyboard showing where a sound plays in a map
class ZoneStrip : public wxControl
{
public:
   ZoneStrip(wxWindow *parent) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(200, 24), wxBORDER_NONE), m_lo(0), m_hi(0), m_root(-1), m_mapped(false)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(120, 24));
      Bind(wxEVT_PAINT, &ZoneStrip::OnPaint, this);
   }
   void set(bool mapped, int lo, int hi, int root) { m_mapped = mapped; m_lo = lo; m_hi = hi; m_root = root; Refresh(false); }
private:
   int m_lo, m_hi, m_root; bool m_mapped;
   void OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      wxSize sz = GetClientSize(); double W = sz.GetWidth(), H = sz.GetHeight();
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
      const int N0 = 36, N1 = 96;                       // C1 .. C6
      double kw = W / (N1 - N0 + 1);
      auto isBlack = [](int n) { int m = n % 12; return m == 1 || m == 3 || m == 6 || m == 8 || m == 10; };
      // white keys first, then black
      int whites = 0; for(int n = N0; n <= N1; n++) if(!isBlack(n)) whites++;
      double ww = W / whites; int wi = 0;
      for(int n = N0; n <= N1; n++)
      {
         if(isBlack(n)) continue;
         bool in = m_mapped && n >= m_lo && n <= m_hi;
         gc->SetBrush(wxBrush(in ? wxColour(0xb8, 0x2a, 0x68) : wxColour(0x3a, 0x3c, 0x44)));
         gc->DrawRectangle(wi * ww + 0.5, 2, ww - 1, H - 4);
         if(n == m_root && m_mapped) { gc->SetBrush(wxBrush(Theme::LED_ON)); gc->DrawEllipse(wi * ww + ww / 2 - 2.5, H - 9, 5, 5); }
         wi++;
      }
      wi = 0;
      for(int n = N0; n <= N1; n++)
      {
         if(!isBlack(n)) { wi++; continue; }
         bool in = m_mapped && n >= m_lo && n <= m_hi;
         gc->SetBrush(wxBrush(in ? wxColour(0x7c, 0x1a, 0x46) : wxColour(0x14, 0x14, 0x18)));
         gc->DrawRectangle(wi * ww - ww * 0.3, 2, ww * 0.6, (H - 4) * 0.6);
      }
      if(!m_mapped)
      {
         gc->SetFont(Theme::baseFont(10, false), wxColour(0x8a, 0x8a, 0x94));
         gc->DrawText(wxT("not used in this map"), 8, 4);
      }
      delete gc;
   }
};

// ---------------------------------------------------------------- read-only waveform preview with the loop regions
class WavePreview : public wxControl
{
public:
   WavePreview(wxWindow *parent, Proph2000 *proph) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(260, 80), wxBORDER_NONE), m_proph(proph), m_sound(0)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(160, 80));
      Bind(wxEVT_PAINT, &WavePreview::OnPaint, this);
   }
   void setSound(uint8_t s) { m_sound = s; Refresh(false); }
private:
   Proph2000 *m_proph; uint8_t m_sound;
   void OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      wxSize sz = GetClientSize(); double W = sz.GetWidth(), H = sz.GetHeight();
      Scope::glass(gc, 0, 0, W, H, 2, 8);
      uint32_t words = m_proph->getSampleWords(m_sound);
      uint16_t *d = m_proph->getSampleData(m_sound);
      gc->SetPen(wxPen(wxColour(0x2a, 0xd0, 0x5a, 110), 1)); wxGraphicsPath c = gc->CreatePath(); c.MoveToPoint(0, H / 2); c.AddLineToPoint(W, H / 2); gc->StrokePath(c);
      if(words > 2 && d)
      {
         auto shade = [&](uint32_t a, uint32_t b, const wxColour &col) { gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(col)); gc->DrawRectangle(a * W / words, 0, std::max(1.0, (b - a) * W / words), H); };
         if(m_proph->sustainLoopEnabled(m_sound)) shade(m_proph->getSustainLoopStart(m_sound), m_proph->getSustainLoopEnd(m_sound), wxColour(0xf0, 0xc0, 0x30, 50));
         if(m_proph->releaseLoopEnabled(m_sound)) shade(m_proph->getReleaseLoopStart(m_sound), m_proph->getReleaseLoopEnd(m_sound), wxColour(0x3c, 0xd0, 0x6a, 45));
         wxGraphicsPath p = gc->CreatePath(), top = gc->CreatePath(), bot = gc->CreatePath(); bool firstc = true;
         for(int x = 0; x < (int)W; x++)
         {
            uint32_t i0 = (uint64_t)x * words / (uint32_t)W, i1 = (uint64_t)(x + 1) * words / (uint32_t)W; if(i1 <= i0) i1 = i0 + 1; if(i1 > words) i1 = words;
            uint16_t mn = 4095, mx = 0; for(uint32_t i = i0; i < i1; i++) { mn = std::min(mn, d[i]); mx = std::max(mx, d[i]); }
            double ya = H / 2 - ((double)mx - 2048) / 2048 * (H / 2 - 2), yb = H / 2 - ((double)mn - 2048) / 2048 * (H / 2 - 2);
            p.MoveToPoint(x + 0.5, ya); p.AddLineToPoint(x + 0.5, std::max(yb, ya + 1)); if(firstc) { top.MoveToPoint(x + 0.5, ya); bot.MoveToPoint(x + 0.5, yb); firstc = false; } else { top.AddLineToPoint(x + 0.5, ya); bot.AddLineToPoint(x + 0.5, yb); }
         }
         gc->SetPen(wxPen(wxColour(0x20, 0xff, 0x50, 40), 1)); gc->StrokePath(p); Scope::beam(gc, top, Scope::laser()); Scope::beam(gc, bot, Scope::laser());
      }
      else
      {
         gc->SetFont(Theme::baseFont(11, false), wxColour(0x62, 0x62, 0x6a)); gc->DrawText(wxT("no sample"), 10, H / 2 - 8);
      }
      delete gc;
   }
};

// ---------------------------------------------------------------- the page
SamplePlus::SamplePlus(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, MySoundParam *owner, uint8_t sound) :
   wxPanel(parent, wxID_ANY), m_topframe(topframe), m_proph(proph), m_owner(owner), m_sound(sound), m_busy(false)
{
   SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *page = new wxBoxSizer(wxVERTICAL);
   Ui::CardGrid *grid = new Ui::CardGrid(this, 340, 3);
   page->Add(grid, 1, wxEXPAND);
   auto busy = [this]() { return m_busy; };

   // ---- column 1: what the sample is (the original "Memory" panel, in plain language)
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Sample at a glance"), false, true, Theme::ACCENT_BLUE);
      m_glance = new GlanceCard(card, proph, sound);
      m_glance->SetMinSize(wxSize(260, 340));
      card->body()->Add(m_glance, 1, wxEXPAND);
      card->finish(); grid->add(card, 0);
   }

   // ---- column 2: how it plays (the original "Sample configuration" panel)
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Pitch & playback"), false, true, Theme::ACCENT_BLUE);
      wxBoxSizer *b = card->body();
      m_wave = new WavePreview(card, proph);
      b->Add(m_wave, 0, wxEXPAND | wxBOTTOM, Ui::S3);

      b->Add(Ui::label(card, wxT("Root key")), 0);
      wxBoxSizer *rk = new wxBoxSizer(wxHORIZONTAL);
      m_root = new wxChoice(card, wxID_ANY, wxDefaultPosition, wxSize(96, -1));
      for(int n = 12; n <= 120; n++) m_root->Append(noteStr(n));
      rk->Add(m_root, 0, wxRIGHT, 8);
      ThemedButton *det = new ThemedButton(card, wxID_ANY, wxT("Detect pitch"), wxDefaultPosition, wxSize(130, 26));
      rk->Add(det, 0);
      b->Add(rk, 0, wxTOP | wxBOTTOM, 3);
      b->Add(Ui::note(card, wxT("The key at which the sample plays at its original pitch.")), 0);
      m_detect_text = Ui::note(card, wxEmptyString); m_detect_text->SetForegroundColour(wxColour(0x3d, 0xb0, 0xaa));
      b->Add(m_detect_text, 0, wxBOTTOM, Ui::S3);

      m_pull_extra.push_back(Ui::sliderRow(card, b, wxT("Velocity start"), -127, 127, [this]() { return (int)m_proph->m_sound_param_as[m_sound].val_s.velocity_start_point - 0x80; },
         [this](int v) { forSoundAndPartner([&](uint8_t s) { m_proph->m_sound_param_as[s].val_s.velocity_start_point = (uint8_t)(v + 0x80); }); commit(); },
         [](int v) { return wxString::Format(wxT("%+d"), v); }, busy));
      b->Add(Ui::note(card, wxT("Harder playing starts the sample further in.")), 0, wxBOTTOM, Ui::S2);
      m_pull_extra.push_back(Ui::sliderRow(card, b, wxT("Tune"), 0, 22, [this]() { return (int)m_proph->m_sound_param_as[m_sound].val_s.tune_table; },
         [this](int v) { forSoundAndPartner([&](uint8_t s) { m_proph->m_sound_param_as[s].val_s.tune_table = (uint8_t)v; }); commit(); },
         [](int v) { return wxString::Format(wxT("%d"), v); }, busy));
      b->Add(Ui::note(card, wxT("Fine tuning table, 0–22.")), 0, wxBOTTOM, Ui::S2);

      m_rate = new wxStaticText(card, wxID_ANY, wxEmptyString);
      b->Add(m_rate, 0, wxTOP, 4);
      b->Add(Ui::note(card, wxT("Fixed when the sample was imported; re-import to change it.")), 0, wxBOTTOM, 4);
      m_status = new wxStaticText(card, wxID_ANY, wxEmptyString);
      b->Add(m_status, 0);
      card->finish(); grid->add(card, 1);

      m_root->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) {
         if(m_busy) return;
         forSoundAndPartner([&](uint8_t s) { m_proph->m_sound_param_as[s].val_s.root_key = (uint8_t)(12 + m_root->GetSelection()); });
         commit();
      });
      det->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { detectPitch(); });
   }

   // ---- column 3: where it plays (the original "Map configuration" panel)
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Where this sound plays"), false, true, Theme::ACCENT_BLUE);
      wxBoxSizer *b = card->body();
      wxFlexGridSizer *g = new wxFlexGridSizer(3, 6, 8);
      g->AddGrowableCol(1);
      for(int i = 0; i < 8; i++)
      {
         m_map_btn[i] = new ThemedButton(card, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(64, 24));
         g->Add(m_map_btn[i], 0, wxALIGN_CENTER_VERTICAL);
         m_zone[i] = new ZoneStrip(card);
         g->Add(m_zone[i], 1, wxEXPAND | wxALIGN_CENTER_VERTICAL);
         m_vol[i] = new wxSpinCtrl(card, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(62, -1), wxSP_ARROW_KEYS, 0, 255, 255);
         m_vol[i]->SetToolTip(wxT("Volume of this sound in the map (0–255)"));
         g->Add(m_vol[i], 0, wxALIGN_CENTER_VERTICAL);
         m_map_btn[i]->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent &) { m_topframe->activateMapOnGui((uint8_t)(i + (m_sound < 8 ? 0 : 8))); });
         m_vol[i]->Bind(wxEVT_SPINCTRL, [this, i](wxSpinEvent &) {
            if(m_busy) return;
            forSoundAndPartner([&](uint8_t s) { (&m_proph->m_sound_param_as[s].val_s.relative_mix_map1)[i] = (uint8_t)m_vol[i]->GetValue(); });
            commit();
         });
      }
      b->Add(g, 0, wxEXPAND | wxBOTTOM, Ui::S2);
      b->Add(Ui::note(card, wxT("Magenta keys: where the sound plays. Red dot: its root key. Click a map name to open that map.")), 0);
      b->Add(Ui::note(card, wxT("Volume is how loud the sound is in that map compared with the others.")), 0);
      card->finish(); grid->add(card, 2);
   }

   SetSizer(page);
   update();
}

template<class F> void SamplePlus::forSoundAndPartner(F f)
{
   f(m_sound);
   if(m_proph->getStereoMode()) f((uint8_t)(m_sound < 8 ? m_sound + 8 : m_sound - 8));
}

void SamplePlus::setSound(uint8_t sound) { m_sound = sound; m_glance->setSound(sound); m_wave->setSound(sound); update(); }

void SamplePlus::commit(void)
{
   m_proph->updateParamBytesFromStruct();
   if(m_topframe->getOnlineUpdateActive())
      if(m_proph->transferSoundParam2Proph(m_sound)) m_topframe->transferStarted();
   m_owner->updateGUI();                 // refreshes this page and the classic one
}

void SamplePlus::update(void)
{
   m_busy = true;
   const sound_param_ts &sp = m_proph->m_sound_param_as[m_sound];
   m_glance->update(); m_wave->setSound(m_sound);
   m_root->SetSelection(std::max(0, std::min(108, (int)sp.val_s.root_key - 12)));
   for(auto &f : m_pull_extra) f();
   unsigned rate = 0;
   switch(m_proph->getSampleRate(m_sound)) { case Proph2000::SR_15625HZ: rate = 15625; break; case Proph2000::SR_31250HZ: rate = 31250; break; case Proph2000::SR_41667HZ: rate = 41667; break; default: break; }
   m_rate->SetLabel(wxString::Format(wxT("Sample rate: %.3f kHz"), rate / 1000.0));
   m_status->SetLabel(m_proph->getSampleWords(m_sound) ? wxString::Format(wxT("Status: sample present (%u words)"), m_proph->getSampleWords(m_sound)) : wxString(wxT("Status: empty slot")));

   // the zones: for each map field, every sound of the same half that is mapped there, ordered by its highest key
   const int half = (m_sound / 8) * 8;
   for(int f = 0; f < 8; f++)
   {
      bool mapped = (&sp.val_s.transpose_map1)[f] != SOUND_NOT_MAPPED_VALUE;
      int hi = (&sp.val_s.hi_key_map1)[f], lo = 36;
      for(int s = half; s < half + 8; s++)
      {
         if(s == m_sound) continue;
         const sound_param_ts &o = m_proph->m_sound_param_as[s];
         if((&o.val_s.transpose_map1)[f] == SOUND_NOT_MAPPED_VALUE) continue;
         int oh = (&o.val_s.hi_key_map1)[f];
         if(oh < hi || (oh == hi && s < m_sound)) lo = std::max(lo, oh + 1);
      }
      m_zone[f]->set(mapped, lo, hi, sp.val_s.root_key + (int8_t)(&sp.val_s.transpose_map1)[f]);
      m_vol[f]->SetValue((&sp.val_s.relative_mix_map1)[f]);
      m_vol[f]->Enable(mapped);
      wxString lab = wxString::Format(wxT("MAP %c"), f < 8 ? (m_sound < 8 ? wxT('1') + f : (f == 0 ? wxT('9') : wxT('A') + f - 1)) : wxT('?'));
      m_map_btn[f]->SetLabel(lab);
   }
   m_busy = false;
}

// pitch detection (shared with the Import window)
void SamplePlus::detectPitch(void)
{
   unsigned rate = 0;
   switch(m_proph->getSampleRate(m_sound)) { case Proph2000::SR_15625HZ: rate = 15625; break; case Proph2000::SR_31250HZ: rate = 31250; break; case Proph2000::SR_41667HZ: rate = 41667; break; default: break; }
   int n, cents; double f; wxString why;
   if(!Scan::detectPitch(m_proph->getSampleData(m_sound), m_proph->getSampleWords(m_sound), rate, n, cents, f, why)) { m_detect_text->SetLabel(why); return; }
   forSoundAndPartner([&](uint8_t s) { m_proph->m_sound_param_as[s].val_s.root_key = (uint8_t)std::max(12, std::min(120, n)); });
   m_detect_text->SetLabel(wxString::Format(wxT("Detected %s (%+d cents), %.1f Hz"), noteStr(n), cents, f));
   commit();
}
