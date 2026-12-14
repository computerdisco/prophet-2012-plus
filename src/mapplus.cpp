#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/scrolwin.h>
#include <algorithm>
#include <memory>
#include "stopwatch.h"
#include <list>
#include <map>
using namespace std;
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "main.h"
#include "keymapview.h"
#include "mapplus.h"
#include "ui.h"
#include "scope.h"

#define MV (m_proph->m_map_param_as[m_map].val_s)

namespace
{
   wxColour soundColour(int i)
   {
      static const wxColour c[16] = { SOUND1_COLOUR, SOUND2_COLOUR, SOUND3_COLOUR, SOUND4_COLOUR, SOUND5_COLOUR, SOUND6_COLOUR, SOUND7_COLOUR, SOUND8_COLOUR,
                                      SOUND9_COLOUR, SOUND10_COLOUR, SOUND11_COLOUR, SOUND12_COLOUR, SOUND13_COLOUR, SOUND14_COLOUR, SOUND15_COLOUR, SOUND16_COLOUR };
      return c[i & 15];
   }
   // the scaling value (-127..127, stored +0x80) as the percentage the original page shows
   int percentOf(int v) { return v >= 0 ? 100 + (v * 100) / 127 : 100 - ((-v) * 100) / 127; }
   int scaleRate(uint8_t sound, int pct)           // rates: 0 = instant, 63 = infinite
   {
      if(sound == 0x3f) return 0x3f;
      int t = (sound * pct) / 100; if(t >= 0x3e) t = 0x3e; if(t == 0) t = 1; return t;
   }
}

// ---------------------------------------------------------------- which sound is which colour in the graphs
class SoundLegend : public wxControl
{
public:
   SoundLegend(wxWindow *parent, Proph2000 *proph) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(300, 24), wxBORDER_NONE), m_proph(proph) { SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(200, 24)); Bind(wxEVT_PAINT, &SoundLegend::OnPaint, this); }
   std::vector<int> sounds;
private:
   Proph2000 *m_proph;
   void OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, GetClientSize().x, 24);
      double x = 0;
      for(int s : sounds)
      {
         gc->SetBrush(wxBrush(soundColour(s))); gc->DrawRoundedRectangle(x, 7, 12, 4, 2);
         wxString t = wxString::Format(wxT("%d"), s + 1);
         gc->SetFont(Theme::baseFont(11, true), wxColour(0xc8, 0xc8, 0xcc));
         double tw, th; gc->GetTextExtent(t, &tw, &th);
         gc->DrawText(t, x + 16, 3);
         x += 16 + tw + 14;
      }
      delete gc;
   }
};

// ---------------------------------------------------------------- an envelope graph that draws at any size
struct EnvCurve { int a, d, s, r, r2, vol; wxColour col; };

class EnvGraph : public wxControl
{
public:
   EnvGraph(wxWindow *parent) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(300, 190), wxBORDER_NONE)
   { SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(240, 170)); Bind(wxEVT_PAINT, &EnvGraph::OnPaint, this); }
   std::vector<EnvCurve> curves;
private:
   static const int D_INF = 63, R_INF = 63;
   void OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      double W = GetClientSize().x, H = GetClientSize().y;
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
      Scope::glass(gc, 0, 0, W, H, 4, 8);
      wxGraphicsPath bg = gc->CreatePath(); bg.AddRectangle(0.5, 0.5, W - 1, H - 1);
      gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0x1c, 0x44, 0x2a), 1)); gc->StrokePath(bg);
      const double padL = 10, padR = 10, padT = 14, padB = 20;
      double gw = W - padL - padR, gh = H - padT - padB;
      gc->SetFont(Theme::baseFont(10, false), wxColour(0x5a, 0x5e, 0x68));
      gc->DrawText(wxT("time →"), padL + gw - 40, H - 16);
      gc->DrawText(wxT("level"), padL + 2, 1);
      auto beam = [&](const wxGraphicsPath &path, const wxColour &col) { Scope::beam(gc, path, col); };
      // a common horizontal scale so the sounds can be compared
      auto steps = [](const EnvCurve &c) { int d = c.d >= D_INF ? 22 : std::max(3, c.d); int r = c.r >= R_INF ? 30 : std::max(1, c.r); return c.a + d + ((c.d < D_INF && c.s) ? 12 : 0) + r; };
      double total = 20; for(auto &c : curves) total = std::max(total, (double)steps(c));
      const double sx = gw * 0.96 / total;
      const int n = (int)curves.size();
      for(int k = n - 1; k >= 0; k--)                                    // draw back to front like the classic graph
      {
         const EnvCurve &c = curves[k];
         double ox = k * 2.5, oy = -k * 2.5, vol = std::max(0.05, std::min(1.0, c.vol / 255.0));
         auto Y = [&](double lvl) { return padT + gh * (1.0 - lvl * vol) + oy; };
         double x = padL + ox;
         wxGraphicsPath p = gc->CreatePath();
         p.MoveToPoint(x, Y(0));
         double lvl = 0;
         if(c.a == 0) { p.AddLineToPoint(x, Y(1.0)); lvl = 1.0; }
         else for(int i = 1; i <= c.a; i++) { x += sx; lvl = c.a > 1 ? log((double)i) / log((double)c.a) : 1.0; if(i == 1) lvl = std::max(lvl, 0.05); p.AddLineToPoint(x, Y(lvl)); }
         double S = c.s / 255.0, hold = 1.0;
         if(c.d >= D_INF) { for(int i = 0; i < 22; i++) { x += sx; p.AddLineToPoint(x, Y(1.0)); } hold = 1.0; }
         else
         {
            int D = std::max(3, c.d);
            for(int i = 1; i <= D; i++) { x += sx; double t = (double)(D - i) / D; lvl = S + (1.0 - S) * t * t; p.AddLineToPoint(x, Y(lvl)); }
            if(c.s) for(int i = 0; i < 12; i++) { x += sx; p.AddLineToPoint(x, Y(S)); }
            hold = S;
         }
         double xr = x; double lvlr = hold;
         // 2nd release (a dimmer line) and the main release, both leaving from the same point
         auto rel = [&](int R, const wxColour &col, double width) {
            wxGraphicsPath q = gc->CreatePath(); q.MoveToPoint(xr, Y(lvlr));
            double xx = xr;
            if(R <= 1) q.AddLineToPoint(xx, Y(0));
            else if(R >= R_INF) { xx = padL + gw; q.AddLineToPoint(xx, Y(lvlr)); }
            else for(int i = 1; i <= R; i++) { xx += sx; double t = (double)(R - i) / R; q.AddLineToPoint(xx, Y(lvlr * t * t)); }
            if(width > 1.5) beam(q, col); else { gc->SetPen(wxPen(col, width)); gc->StrokePath(q); }
         };
         wxColour dim(std::max(0, c.col.Red() - 70), std::max(0, c.col.Green() - 70), std::max(0, c.col.Blue() - 70));
         if(c.r2 > 1) rel(c.r2, dim, 1.2);
         beam(p, c.col);
         rel(c.r, c.col, 1.8);
      }
      delete gc;
   }
};

MapPlus::MapPlus(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, uint8_t map) :
   wxPanel(parent, wxID_ANY), m_topframe(topframe), m_proph(proph), m_map(map), m_busy(false),
   m_sel(NULL), m_grid(NULL), m_vca(NULL), m_vcf(NULL), m_legend(NULL), m_summary(NULL), m_empty(NULL), m_keymap(NULL)
{
   SetBackgroundColour(Theme::PANEL);
   SetMinSize(wxSize(640, 400));
   build();
   update();
}

void MapPlus::commit(void)
{
   m_proph->updateParamBytesFromStruct();
   if(m_topframe->getOnlineUpdateActive())
      if(m_proph->transferMap2Proph(m_map)) m_topframe->transferStarted();
   m_topframe->updateGUI();
}

bool MapPlus::soundUsed(int i) const
{
   const sound_param_ts &sp = m_proph->m_sound_param_as[i];
   if((i / 8) != (m_map / 8)) return false;
   int f = m_map % 8;
   return (&sp.val_s.transpose_map1)[f] != SOUND_NOT_MAPPED_VALUE && (sp.val_s.sample_status & 0x10);
}

int MapPlus::usedSounds(void) const { int n = 0; for(int i = 0; i < 16; i++) if(soundUsed(i)) n++; return n; }

bool MapPlus::removeSelected(void) { return m_keymap && m_keymap->removeSelected(); }
void MapPlus::setMap(uint8_t map) { m_map = map; if(m_keymap) m_keymap->setMap(map); update(); }

void MapPlus::redrawGraphs(void)
{
   if(!m_vca) return;
   m_vca->curves.clear(); m_vcf->curves.clear(); m_legend->sounds.clear();
   const int f = m_map % 8, s0 = (m_map / 8) * 8;
   for(int i = s0; i < s0 + 8; i++)
   {
      if(!soundUsed(i)) continue;
      const sound_param_ts &sp = m_proph->m_sound_param_as[i];
      int volume = (&sp.val_s.relative_mix_map1)[f];
      m_legend->sounds.push_back(i);
      auto M = [&](uint8_t v) { return percentOf((int8_t)(v - 0x80)); };
      EnvCurve va, vf;
      va.col = vf.col = soundColour(i);
      va.vol = volume; vf.vol = 255;
      va.r = scaleRate(sp.val_s.amp_release_rate, M(MV.amp_release_rate)); va.r2 = scaleRate(sp.val_s.amp_2nd_release_rate, M(MV.amp_2nd_release_rate)); va.d = scaleRate(sp.val_s.amp_decay_rate, M(MV.amp_decay_rate));
      va.s = sp.val_s.amp_sustain_level ? std::min(255, sp.val_s.amp_sustain_level * M(MV.amp_sustain_level) / 100) : 0;
      va.a = sp.val_s.amp_attack_rate ? std::min(62, sp.val_s.amp_attack_rate * M(MV.amp_attack_rate) / 100) : 0;
      vf.r = scaleRate(sp.val_s.filt_release_rate, M(MV.filt_release_rate)); vf.r2 = scaleRate(sp.val_s.filt_2nd_release_rate, M(MV.filt_2nd_release_rate)); vf.d = scaleRate(sp.val_s.filt_decay_rate, M(MV.filt_decay_rate));
      vf.s = sp.val_s.filt_sustain_level ? std::min(255, sp.val_s.filt_sustain_level * M(MV.filt_sustain_level) / 100) : 0;
      vf.a = sp.val_s.filt_attack_rate ? std::min(62, sp.val_s.filt_attack_rate * M(MV.filt_attack_rate) / 100) : 0;
      m_vca->curves.push_back(va); m_vcf->curves.push_back(vf);
   }
   m_vca->Refresh(false); m_vcf->Refresh(false); m_legend->Refresh(false);
}

void MapPlus::update(void)
{
   m_busy = true;
   for(auto &f : m_pull) f();
   m_busy = false;
   if(m_sel) m_sel->setSelected(m_map);
   redrawGraphs();
   int n = usedSounds();
   static const wxChar *names[16] = { wxT("Map 1"), wxT("Map 2"), wxT("Map 3"), wxT("Map 4"), wxT("Map 5"), wxT("Map 6"), wxT("Map 7"), wxT("Map 8"), wxT("Map 9"), wxT("Map A"), wxT("Map B"), wxT("Map C"), wxT("Map D"), wxT("Map E"), wxT("Map F"), wxT("Map G") };
   m_summary->SetLabel(wxString::Format(wxT("%s  ·  %d sound%s"), names[m_map & 15], n, n == 1 ? wxT("") : wxT("s")));
   bool wasShown = m_empty->IsShown();
   m_empty->Show(n == 0);
   if(m_keymap) m_keymap->Refresh(true);
   if(wasShown != (n == 0)) Layout();
   if(m_grid) m_grid->relayout();
}

void MapPlus::build(void)
{
   wxBoxSizer *page = new wxBoxSizer(wxVERTICAL);
   auto busy = [this]() { return m_busy; };

   std::vector<wxString> keys; { static const wxChar *l[16] = { wxT("1"), wxT("2"), wxT("3"), wxT("4"), wxT("5"), wxT("6"), wxT("7"), wxT("8"), wxT("9"), wxT("A"), wxT("B"), wxT("C"), wxT("D"), wxT("E"), wxT("F"), wxT("G") }; for(auto c : l) keys.push_back(c); }
   m_sel = new Ui::SelectorBar(this, wxT("Maps:"), keys, 8, Theme::ACCENT_MAGENTA, [this](int i) { m_topframe->activateMapOnGui((uint8_t)i); });
   page->Add(m_sel, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, Ui::S4);

   m_summary = new wxStaticText(this, wxID_ANY, wxEmptyString);
   { wxFont f = m_summary->GetFont(); f.SetPointSize(f.GetPointSize() + 2); f.SetWeight(wxFONTWEIGHT_BOLD); m_summary->SetFont(f); }
   page->Add(m_summary, 0, wxLEFT | wxTOP, Ui::S4 + 4);
   page->Add(Ui::note(this, wxT("A map holds up to eight sounds spread over the keyboard. The controls change all of them together: 100% leaves each sound as it is.")), 0, wxLEFT | wxBOTTOM, Ui::S4 + 4);
   m_empty = new wxStaticText(this, wxID_ANY, wxT("No sounds in this map yet. Click a sound in the strip at the bottom to add it, then drag its zone on the keyboard."));
   m_empty->SetForegroundColour(wxColour(0xe6, 0xb4, 0x44));
   page->Add(m_empty, 0, wxLEFT | wxBOTTOM, Ui::S4 + 4);

   m_grid = new Ui::CardGrid(this, 470, 2);
   page->Add(m_grid, 1, wxEXPAND);

   // ===== the envelopes, side by side
   {
      Ui::Card *card = new Ui::Card(m_grid, wxT("Envelopes"), false, true, Theme::ACCENT_MAGENTA);
      wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
      wxBoxSizer *l = new wxBoxSizer(wxVERTICAL), *r = new wxBoxSizer(wxVERTICAL);
      l->Add(Ui::label(card, wxT("Volume")), 0, wxBOTTOM, 2);
      m_vca = new EnvGraph(card); l->Add(m_vca, 1, wxEXPAND);
      r->Add(Ui::label(card, wxT("Filter")), 0, wxBOTTOM, 2);
      m_vcf = new EnvGraph(card); r->Add(m_vcf, 1, wxEXPAND);
      row->Add(l, 1, wxEXPAND | wxRIGHT, Ui::S3); row->Add(r, 1, wxEXPAND);
      card->body()->Add(row, 0, wxEXPAND);
      m_legend = new SoundLegend(card, m_proph);
      card->body()->Add(m_legend, 0, wxEXPAND | wxTOP, Ui::S2);
      card->body()->Add(Ui::note(card, wxT("Each coloured line is one sound of this map (the numbers are the sound numbers).")), 0);
      card->finish(); m_grid->add(card, Ui::CardGrid::FULL);
   }

   // ===== the scaling controls
   auto scaleRow = [&](Ui::Card *card, const wxString &label, std::function<uint8_t&()> ref, int kind) {
      auto words = [kind](int v) -> wxString {
         int pct = percentOf(v);
         if(pct == 100) return wxString(wxT("100%  as set"));
         if(kind == 0) return wxString::Format(wxT("%d%%  %s"), pct, pct > 100 ? wxT("slower") : wxT("faster"));
         if(kind == 1) return wxString::Format(wxT("%d%%  %s"), pct, pct > 100 ? wxT("higher") : wxT("lower"));
         return wxString::Format(wxT("%d%%  %s"), pct, pct > 100 ? wxT("more") : wxT("less"));
      };
      m_pull.push_back(Ui::sliderRow(card, card->body(), label, -127, 127, [this, ref]() { return (int)(int8_t)(ref() - 0x80); },
         [this, ref](int v) {
            uint8_t val = (uint8_t)(v + 0x80);
            uint8_t *base = (uint8_t*)&m_proph->m_map_param_as[m_map].val_s; size_t off = (uint8_t*)&ref() - base;
            ref() = val;
            if(m_proph->getStereoMode()) { uint8_t other = m_map < 8 ? m_map + 8 : m_map - 8; ((uint8_t*)&m_proph->m_map_param_as[other].val_s)[off] = val; }
            commit();
         }, words, busy));
   };
   auto section = [&](const wxString &title, const wxString &help, bool open) {
      Ui::Card *card = new Ui::Card(m_grid, title, true, open, Theme::ACCENT_MAGENTA);
      card->body()->Add(Ui::note(card, help), 0, wxBOTTOM, Ui::S2);
      return card;
   };
   Ui::Card *c;
   c = section(wxT("Volume envelope"), wxT("Reshapes how every sound in this map swells and fades."), true);
   scaleRow(c, wxT("Attack"), [this]() -> uint8_t& { return MV.amp_attack_rate; }, 0);
   scaleRow(c, wxT("Decay"), [this]() -> uint8_t& { return MV.amp_decay_rate; }, 0);
   scaleRow(c, wxT("Sustain"), [this]() -> uint8_t& { return MV.amp_sustain_level; }, 1);
   scaleRow(c, wxT("Release"), [this]() -> uint8_t& { return MV.amp_release_rate; }, 0);
   scaleRow(c, wxT("2nd release"), [this]() -> uint8_t& { return MV.amp_2nd_release_rate; }, 0);
   c->finish(); m_grid->add(c, 0);

   c = section(wxT("Filter envelope"), wxT("Reshapes how the filter opens and closes over a note."), true);
   scaleRow(c, wxT("Attack"), [this]() -> uint8_t& { return MV.filt_attack_rate; }, 0);
   scaleRow(c, wxT("Decay"), [this]() -> uint8_t& { return MV.filt_decay_rate; }, 0);
   scaleRow(c, wxT("Sustain"), [this]() -> uint8_t& { return MV.filt_sustain_level; }, 1);
   scaleRow(c, wxT("Release"), [this]() -> uint8_t& { return MV.filt_release_rate; }, 0);
   scaleRow(c, wxT("2nd release"), [this]() -> uint8_t& { return MV.filt_2nd_release_rate; }, 0);
   c->finish(); m_grid->add(c, 1);

   c = section(wxT("Filter"), wxT("The filter itself: brightness, resonance and how much the envelope and keyboard move it."), true);
   scaleRow(c, wxT("Cutoff"), [this]() -> uint8_t& { return MV.filt_cutoff; }, 1);
   scaleRow(c, wxT("Resonance"), [this]() -> uint8_t& { return MV.filt_resonance; }, 1);
   scaleRow(c, wxT("Envelope amount"), [this]() -> uint8_t& { return MV.filt_env_amount; }, 2);
   scaleRow(c, wxT("Key tracking"), [this]() -> uint8_t& { return MV.filt_keyboard_tracking; }, 2);
   c->finish(); m_grid->add(c, 0);

   c = section(wxT("Velocity"), wxT("How much playing harder changes things."), true);
   scaleRow(c, wxT("Attack"), [this]() -> uint8_t& { return MV.attack_vel_sensitivity; }, 2);
   scaleRow(c, wxT("Release"), [this]() -> uint8_t& { return MV.release_vel_sensitivity; }, 2);
   scaleRow(c, wxT("Volume peak"), [this]() -> uint8_t& { return MV.amp_peak_vel_sensitivity; }, 2);
   scaleRow(c, wxT("Filter peak"), [this]() -> uint8_t& { return MV.filt_peak_vel_sensitivity; }, 2);
   scaleRow(c, wxT("Sample start"), [this]() -> uint8_t& { return MV.velocity_start_point; }, 2);
   m_pull.push_back(Ui::checkRow(c, c->body(), wxT("Play the sounds in reverse"), [this]() { return (MV.sound_direction & 0x08) != 0; },
      [this](bool on) { MV.sound_direction = (MV.sound_direction & ~0x08) | (on ? 0x08 : 0); commit(); }, busy));
   c->finish(); m_grid->add(c, 1);

   // ===== the key map, pinned under the scrolling cards
   {
      Ui::Card *card = new Ui::Card(this, wxT("Key map"), false, true, Theme::ACCENT_MAGENTA);   // pinned at the bottom: the cards scroll above it
      m_keymap = new KeyMapView(card, m_proph, m_map);
      m_keymap->onChanged = [this](int sound, bool final) {
         if(!final) return;
         m_proph->updateParamBytesFromStruct();
         m_topframe->updateGUI();
         if(m_topframe->getOnlineUpdateActive())
            if(m_proph->transferSoundParam2Proph((uint8_t)sound)) m_topframe->transferStarted();
      };
      card->body()->Add(m_keymap, 0, wxEXPAND);
      card->finish(); page->Add(card, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, Ui::S4);
   }

   SetSizer(page);
}
