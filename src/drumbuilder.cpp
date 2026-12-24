#include "resample12.h"
#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/dnd.h>
#include <wx/dir.h>
#include <wx/filename.h>
#include <algorithm>
#include <memory>
#include <math.h>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "wave.h"
#include "logger.h"
#include "memory.h"
#include "scan.h"
#include "audiofile.h"
#include "scope.h"
#include "audio.h"
#include "main.h"
#include "presetplus.h"
#include "drumbuilder.h"
#include "drumsynth.h"
#include "drumsynthdlg.h"

extern "C"
{
   #include "samplerate.h"
}

namespace
{
   const wxColour GOLD(0xd0, 0x8a, 0x2a);
   wxString keyName(int n)
   {
      static const char *nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
      return wxString::Format(wxT("%s%d"), wxString::FromUTF8(nm[n % 12]), n / 12 - 2);
   }
   unsigned rateHz(int idx) { return idx == 0 ? 15625 : (idx == 1 ? 31250 : 41667); }

   // which kind of drum a file name looks like: the order the pads are filled in
   int drumRank(const wxString &nameIn)
   {
      wxString n = nameIn.Lower();
      auto has = [&](const wxChar *s) { return n.Contains(s); };
      if(has(wxT("kick")) || has(wxT("bd")) || has(wxT("bassdrum")) || has(wxT("bass drum"))) return 0;
      if(has(wxT("rim")) || has(wxT("side")) || has(wxT("stick"))) return 2;
      if(has(wxT("snare")) || has(wxT("snr")) || has(wxT("sd_")) || n.StartsWith(wxT("sd"))) return 1;
      if(has(wxT("clap"))) return 3;
      if(has(wxT("open")) || has(wxT("ohh")) || has(wxT("oh_"))) return 5;
      if(has(wxT("hat")) || has(wxT("hh")) || has(wxT("closed")) || has(wxT("chh"))) return 4;
      if(has(wxT("pedal"))) return 6;
      if(has(wxT("tom"))) return 7;
      if(has(wxT("ride"))) return 8;
      if(has(wxT("crash")) || has(wxT("cym"))) return 9;
      if(has(wxT("conga")) || has(wxT("bongo")) || has(wxT("cowbell")) || has(wxT("shaker")) || has(wxT("tamb")) || has(wxT("perc")) || has(wxT("clave"))) return 10;
      return 11;
   }
}

// ---------------------------------------------------------------- the two memory bars
class DrumMem : public wxControl
{
public:
   DrumMem(wxWindow *parent) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(400, 58), wxBORDER_NONE), m_cap(1)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(300, 58));
      for(int i = 0; i < 2; i++) m_use[i] = 0;
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) {
         wxAutoBufferedPaintDC dc(this);
         wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
         if(!gc) return;
         double W = GetClientSize().x, H = GetClientSize().y;
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
         gc->SetFont(Theme::baseFont(12, true), Theme::LEGEND);
         for(int b = 0; b < 2; b++)
         {
            double y = 4 + b * 28, x0 = 80, w = W - x0 - 150;
            gc->DrawText(b == 0 ? wxT("BANK A") : wxT("BANK B"), 6, y + 1);
            gc->SetBrush(wxBrush(wxColour(0x1c, 0x1d, 0x22))); gc->DrawRectangle(x0, y, w, 20);
            bool over = m_use[b] > m_cap;
            gc->SetBrush(wxBrush(over ? wxColour(0xd0, 0x40, 0x34) : GOLD));
            gc->DrawRectangle(x0, y, w * std::min(1.0, (double)m_use[b] / m_cap), 20);
            gc->SetFont(Theme::baseFont(12, false), over ? wxColour(0xff, 0x7a, 0x6a) : wxColour(0xd8, 0xd8, 0xd8));
            gc->DrawText(wxString::Format(wxT("%.1f / %.1f KW"), m_use[b] / 1024.0, m_cap / 1024.0), x0 + w + 10, y + 1);
            gc->SetFont(Theme::baseFont(12, true), Theme::LEGEND);
         }
         delete gc;
      });
   }
   void set(unsigned cap, unsigned a, unsigned b) { m_cap = std::max(1u, cap); m_use[0] = a; m_use[1] = b; Refresh(false); }
private:
   unsigned m_cap, m_use[2];
};

// ---------------------------------------------------------------- one pad
class DrumPad : public wxControl
{
public:
   DrumPad(wxWindow *parent, DrumBuilder *owner, int idx) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(170, 104), wxBORDER_NONE), m_owner(owner), m_i(idx), m_hover(false), m_dragFrom(-1)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(130, 90));
      Bind(wxEVT_PAINT, &DrumPad::OnPaint, this);
      Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent &) { m_hover = true; Refresh(false); });
      Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) { m_hover = false; Refresh(false); });
      Bind(wxEVT_LEFT_DOWN, &DrumPad::OnDown, this);
      Bind(wxEVT_LEFT_UP, &DrumPad::OnUp, this);
      Bind(wxEVT_MOTION, &DrumPad::OnMove, this);
      Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent &) { m_maybeDrag = m_dragging = false; });
      Bind(wxEVT_RIGHT_DOWN, [this](wxMouseEvent &) { if(m_owner->pad(m_i).loaded()) m_owner->padCleared(m_i); });
      SetToolTip(wxT("Click to make a sound in the synth or choose a sound file. You can also drop a file here, drag a pad onto another to swap them, or right-click to clear."));
      // dropping files on one pad: the first goes here, the rest follow on the next pads
      struct DT : public wxFileDropTarget
      {
         DrumPad *p; DT(DrumPad *pp) : p(pp) {}
         bool OnDropFiles(wxCoord, wxCoord, const wxArrayString &f) wxOVERRIDE
         {
            for(size_t k = 0; k < f.GetCount() && p->m_i + (int)k < 16; k++) p->m_owner->padFile(p->m_i + (int)k, f[k]);
            return true;
         }
      };
      SetDropTarget(new DT(this));
   }
   void flash() { m_flash = 8; Refresh(false); }
private:
   friend struct DT;
   DrumBuilder *m_owner; int m_i; bool m_hover; int m_dragFrom; int m_flash = 0;
   wxRect playRect() const { return wxRect(8, GetClientSize().y - 28, 29, 22); }
   wxPoint m_downAt; bool m_maybeDrag = false, m_dragging = false;
   void OnUp(wxMouseEvent &e)
   {
      if(m_dragging)
      {
         m_dragging = false; if(HasCapture()) ReleaseMouse(); SetCursor(wxNullCursor);
         wxWindow *w = wxFindWindowAtPoint(ClientToScreen(e.GetPosition()));
         for(; w; w = w->GetParent()) if(DrumPad *dp = dynamic_cast<DrumPad*>(w)) { if(dp != this) m_owner->padSwap(m_i, dp->m_i); break; }
         return;
      }
      if(m_maybeDrag) { m_maybeDrag = false; if(HasCapture()) ReleaseMouse(); m_owner->padClicked(m_i); }
   }
   void OnMove(wxMouseEvent &e)
   {
      if(m_maybeDrag && e.LeftIsDown() && (abs(e.GetX() - m_downAt.x) + abs(e.GetY() - m_downAt.y)) > 10) { m_maybeDrag = false; m_dragging = true; SetCursor(wxCursor(wxCURSOR_HAND)); }
   }
   void OnDown(wxMouseEvent &e)
   {
      const DrumBuilder::Pad &p = m_owner->pad(m_i);
      if(p.loaded() && playRect().Contains(e.GetPosition())) { m_owner->padPreview(m_i); flash(); return; }
      if(!p.loaded()) { m_owner->padClicked(m_i); return; }              // an empty pad: ask synth or file at once
      m_downAt = e.GetPosition(); m_maybeDrag = true; if(!HasCapture()) CaptureMouse();   // a loaded pad: a click asks what to do, a drag onto another pad swaps
   }
   void OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      const DrumBuilder::Pad &p = m_owner->pad(m_i);
      double W = GetClientSize().x, H = GetClientSize().y;
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
      wxGraphicsPath r = gc->CreatePath(); r.AddRoundedRectangle(2, 2, W - 4, H - 4, 6);
      wxColour fill = p.loaded() ? wxColour(0x22, 0x24, 0x2a) : wxColour(0x1a, 0x1b, 0x20);
      if(m_hover) fill = fill.ChangeLightness(118);
      gc->SetBrush(wxBrush(fill)); gc->FillPath(r);
      gc->SetBrush(*wxTRANSPARENT_BRUSH);
      gc->SetPen(wxPen(m_flash > 0 ? wxColour(0xff, 0xdc, 0x70) : (p.loaded() ? GOLD : wxColour(0x3a, 0x3c, 0x44)), p.loaded() ? 2 : 1)); gc->StrokePath(r);
      if(m_flash > 0) m_flash--;
      // pad number and its key
      gc->SetFont(Theme::baseFont(13, true), p.loaded() ? GOLD : wxColour(0x80, 0x84, 0x8c));
      gc->DrawText(wxString::Format(wxT("%d"), m_i + 1), 10, 7);
      if(m_owner->layout() > 0)
      {
         gc->SetFont(Theme::baseFont(11, true), m_i < 8 ? wxColour(0x7a, 0xe0, 0xd8) : wxColour(0xff, 0x9a, 0x6a));
         gc->DrawText(m_i < 8 ? wxT("SOFT") : wxT("HARD"), 34, 9);
         gc->SetFont(Theme::baseFont(12, false), Theme::mutedText());
      }
      gc->SetFont(Theme::baseFont(12, false), Theme::mutedText());
      wxString key = keyName(m_owner->keyFor(m_i)); double kw, kh; gc->GetTextExtent(key, &kw, &kh);
      gc->DrawText(key, W - kw - 10, 8);
      if(!p.loaded())
      {
         gc->SetFont(Theme::baseFont(13, false), wxColour(0x80, 0x84, 0x8c));
         wxString t = wxT("click or drop a sound"); double tw, th; gc->GetTextExtent(t, &tw, &th);
         gc->DrawText(t, (W - tw) / 2, H / 2 - th / 2);
      }
      else
      {
         // a small laser picture of the hit
         double x0 = 10, x1 = W - 10, y0 = 28, y1 = H - 34, cy = (y0 + y1) / 2;
         wxGraphicsPath tr = gc->CreatePath();
         wxGraphicsPath bt = gc->CreatePath();
         int n = (int)p.peaks.size();
         for(int k = 0; k < n; k++)
         {
            double x = x0 + (x1 - x0) * k / std::max(1, n - 1), a = p.peaks[k] * (y1 - y0) / 2;
            if(k == 0) { tr.MoveToPoint(x, cy - a); bt.MoveToPoint(x, cy + a); } else { tr.AddLineToPoint(x, cy - a); bt.AddLineToPoint(x, cy + a); }
         }
         gc->SetPen(wxPen(wxColour(0x20, 0xff, 0x50, 40), 1));
         for(int k = 0; k < n; k++) { double x = x0 + (x1 - x0) * k / std::max(1, n - 1), a = p.peaks[k] * (y1 - y0) / 2; gc->StrokeLine(x, cy - a, x, cy + a); }
         Scope::beam(gc, tr, Scope::laser(), 0.8); Scope::beam(gc, bt, Scope::laser(), 0.8);
         // play key and the name
         wxGraphicsPath tri = gc->CreatePath(); wxRect pr = playRect();
         tri.MoveToPoint(pr.x + 6, pr.y + 3.3); tri.AddLineToPoint(pr.x + 6, pr.y + 18.7); tri.AddLineToPoint(pr.x + 21.4, pr.y + 11); tri.CloseSubpath();
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(wxColour(0xe8, 0xe8, 0xe0))); gc->FillPath(tri);
         gc->SetFont(Theme::baseFont(12, false), Theme::TEXT);
         wxString nm = p.name; double tw, th; gc->GetTextExtent(nm, &tw, &th);
         while(nm.length() > 3 && tw > W - 50) { nm = nm.Left(nm.length() - 2); gc->GetTextExtent(nm + wxT("…"), &tw, &th); }
         gc->DrawText(nm == p.name ? nm : nm + wxT("…"), 41, H - 26);
      }
      delete gc;
   }
};

// ---------------------------------------------------------------- the page
DrumBuilder::DrumBuilder(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, Logger *log) :
   wxPanel(parent, wxID_ANY), m_main(main), m_proph(proph), m_audio(audio), m_log(log), m_mem(NULL), m_status(NULL), m_quality(NULL), m_length(NULL), m_preset(NULL), m_layout(NULL), m_trim(NULL), m_match(NULL),
   m_kit_name(NULL), m_build(NULL), m_maxSec(2.0f)
{
   SetBackgroundColour(Theme::PANEL);
   SetName(wxT("accent-gold"));
   for(int i = 0; i < 16; i++) m_rate[i] = 1;
   m_maxSecBank[0] = m_maxSecBank[1] = 2.0f;
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);

   wxStaticText *intro = new wxStaticText(this, wxID_ANY, wxT("Build a drum kit: point me at up to sixteen single hits. Each one gets its own key (C1 upwards), as a one-shot, and everything is fitted into the Prophet's memory."));
   intro->SetForegroundColour(Theme::mutedText());
   intro->Wrap(900);
   v->Add(intro, 0, wxALL, 16);

   wxBoxSizer *top = new wxBoxSizer(wxHORIZONTAL);
   ThemedButton *folder = new ThemedButton(this, wxID_ANY, wxT("Choose folder..."), wxDefaultPosition, wxSize(160, 32));
   ThemedButton *files = new ThemedButton(this, wxID_ANY, wxT("Choose files..."), wxDefaultPosition, wxSize(150, 32));
   ThemedButton *sort = new ThemedButton(this, wxID_ANY, wxT("Sort by drum type"), wxDefaultPosition, wxSize(170, 32));
   ThemedButton *clear = new ThemedButton(this, wxID_ANY, wxT("Clear all"), wxDefaultPosition, wxSize(110, 32));
   ThemedButton *synkit = new ThemedButton(this, wxID_ANY, wxT("Synthesise a kit"), wxDefaultPosition, wxSize(170, 32));
   synkit->SetToolTip(wxT("Fills the pads with a synthesised kit: choose Synth, 808, 909, TR-606, DMX or LinnDrum style. Choose again for a variation. Click a pad to tweak its hit."));
   ThemedButton *synone = new ThemedButton(this, wxID_ANY, wxT("Synthesise a sound"), wxDefaultPosition, wxSize(190, 32));
   synkit->SetName(wxT("accent-teal")); synone->SetName(wxT("accent-teal"));
   synone->SetToolTip(wxT("Designs one synthesised hit for the first empty pad. To choose the pad yourself, click it."));
   sort->SetToolTip(wxT("Re-orders the pads: kick, snare, rim, clap, hats, toms, ride, crash, percussion."));
   top->Add(folder, 0, wxRIGHT, 10); top->Add(files, 0, wxRIGHT, 10); top->Add(synkit, 0, wxRIGHT, 10); top->Add(synone, 0, wxRIGHT, 10); top->Add(sort, 0, wxRIGHT, 10); top->Add(clear, 0);
   v->Add(top, 0, wxLEFT | wxRIGHT | wxBOTTOM, 16);
   folder->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { chooseFolder(); });
   files->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { chooseFiles(); });
   sort->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { sortByType(); });
   clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { clearAll(); });
   synkit->Bind(wxEVT_BUTTON, [this, synkit](wxCommandEvent &)
   {
      static const wchar_t *label[DS::ST_COUNT] = { L"Synth kit", L"808 style", L"909 style", L"TR-606 style", L"DMX style", L"LinnDrum style" };
      wxMenu menu;
      for(int s = 0; s < DS::ST_COUNT; s++) menu.Append(wxID_HIGHEST + 1 + s, label[s]);
      const int got = synkit->GetPopupMenuSelectionFromUser(menu, wxPoint(0, synkit->GetSize().y));
      if(got != wxID_NONE) synthKit(got - wxID_HIGHEST - 1);
   });
   synone->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { synthNext(); });

   wxGridSizer *grid = new wxGridSizer(4, 4, 10, 10);
   for(int i = 0; i < 16; i++) { m_view[i] = new DrumPad(this, this, i); grid->Add(m_view[i], 1, wxEXPAND); }
   v->Add(grid, 1, wxEXPAND | wxLEFT | wxRIGHT, 16);

   m_mem = new DrumMem(this);
   v->Add(m_mem, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 16);
   m_status = new wxStaticText(this, wxID_ANY, wxEmptyString);
   v->Add(m_status, 0, wxLEFT | wxTOP, 16);

   wxBoxSizer *lay = new wxBoxSizer(wxHORIZONTAL);
   lay->Add(new wxStaticText(this, wxID_ANY, wxT("Kit layout")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
   m_layout = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(420, -1));
   m_layout->Append(wxT("16 different hits (bank A below, bank B above a split)"));
   m_layout->Append(wxT("8 drums x 2 layers: soft and hard (velocity switch)"));
   m_layout->Append(wxT("8 drums x 2 layers: soft and hard (velocity crossfade)"));
   m_layout->SetSelection(0);
   m_layout->SetToolTip(wxT("Layers: pads 1-8 are the soft hits (bank A), pads 9-16 the hard hits (bank B) of the same drums, on the same keys. Playing harder brings in the hard layer."));
   lay->Add(m_layout, 0, wxALIGN_CENTER_VERTICAL);
   v->Add(lay, 0, wxLEFT | wxTOP, 16);
   m_layout->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { refreshAll(); });

   wxBoxSizer *opt = new wxBoxSizer(wxHORIZONTAL);
   opt->Add(new wxStaticText(this, wxID_ANY, wxT("Quality")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
   m_quality = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(210, -1));
   m_quality->Append(wxT("Automatic (cheapest that keeps the top end)")); m_quality->Append(wxT("15.6 kHz")); m_quality->Append(wxT("31.25 kHz")); m_quality->Append(wxT("41.7 kHz"));
   m_quality->SetSelection(0);
   opt->Add(m_quality, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 18);
   opt->Add(new wxStaticText(this, wxID_ANY, wxT("Longest hit")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
   m_length = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(150, -1));
   m_length->Append(wxT("Fit to memory")); m_length->Append(wxT("0.5 s")); m_length->Append(wxT("1 s")); m_length->Append(wxT("2 s")); m_length->Append(wxT("4 s"));
   m_length->SetSelection(0);
   opt->Add(m_length, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 18);
   m_trim = new wxCheckBox(this, wxID_ANY, wxT("Trim silence")); m_trim->SetValue(true);
   m_match = new wxCheckBox(this, wxID_ANY, wxT("Even loudness")); m_match->SetValue(true);
   opt->Add(m_trim, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 14); opt->Add(m_match, 0, wxALIGN_CENTER_VERTICAL);
   v->Add(opt, 0, wxALL, 16);
   m_quality->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { plan(); });
   m_length->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { plan(); });

   wxBoxSizer *bld = new wxBoxSizer(wxHORIZONTAL);
   bld->Add(new wxStaticText(this, wxID_ANY, wxT("Kit name")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
   m_kit_name = new wxTextCtrl(this, wxID_ANY, wxT("Drum Kit"), wxDefaultPosition, wxSize(200, 30));
   bld->Add(m_kit_name, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 18);
   bld->Add(new wxStaticText(this, wxID_ANY, wxT("Preset")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
   m_preset = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(200, -1));
   for(int i = 0; i < 12; i++) { wxString nm = PresetNames::get(i); m_preset->Append(wxString::Format(wxT("%d%s"), i + 1, nm.empty() ? wxT("") : (wxT("  -  ") + nm))); }
   m_preset->SetSelection(11);
   bld->Add(m_preset, 0, wxALIGN_CENTER_VERTICAL);
   bld->AddStretchSpacer(1);
   m_build = new ThemedButton(this, wxID_ANY, wxT("BUILD KIT"), wxDefaultPosition, wxSize(190, 40));
   m_build->SetToolTip(wxT("Writes the samples into the banks, builds the key maps and sets the chosen preset to play them."));
   bld->Add(m_build, 0, wxALIGN_CENTER_VERTICAL);
   v->Add(bld, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 16);
   m_build->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { build(); });
   SetSizer(v);
   plan();
   if(getenv("P2K_DRUM_SYNTH"))                      // developer aid: fill the pads with a synthesised kit (and open pad N's synth window)
   {
      wxTimer *tm = new wxTimer(this);
      Bind(wxEVT_TIMER, [this](wxTimerEvent &) { const char *st = getenv("P2K_DRUM_STYLE"); synthKit(st ? atoi(st) : 0); }, tm->GetId());
      tm->StartOnce(2500);
   }
   if(const char *lo = getenv("P2K_DRUM_LAYOUT")) m_layout->SetSelection(atoi(lo));          // developer aid
   if(const char *d = getenv("P2K_DRUM_DIR"))        // developer aid: load a folder at start (and build it with P2K_DRUM_BUILD)
   {
      wxTimer *tm = new wxTimer(this);
      wxString dir = wxString::FromUTF8(d);
      Bind(wxEVT_TIMER, [this, dir](wxTimerEvent &) { loadFolder(dir); if(getenv("P2K_DRUM_BUILD")) build(); }, tm->GetId());
      tm->StartOnce(2500);
   }
}

// ---- loading
bool DrumBuilder::loadPad(int i, const wxString &path)
{
   Pad p; p.path = path; p.name = wxFileName(path).GetName();
   unsigned rate = 0;
   if(!AudioFile::read(path, p.orig, rate, m_lastWhy)) return false;
   p.origRate = rate;
   if(p.orig.size() > (size_t)(rate * 12)) p.orig.resize((size_t)rate * 12);                 // a drum hit is never longer than this
   if(m_trim->GetValue())
   {
      int peak = 0; for(uint16_t x : p.orig) peak = std::max(peak, std::abs((int)x - 2048));
      if(peak < 8) { m_lastWhy = wxT("it is silent"); return false; }
      size_t a = 0, b = p.orig.size();
      while(a + 1 < b && std::abs((int)p.orig[a] - 2048) < peak * 3 / 100) a++;
      while(b > a + 2 && std::abs((int)p.orig[b - 1] - 2048) < peak * 15 / 1000) b--;
      a = a > 16 ? a - 16 : 0;                                        // keep the very start of the attack
      p.orig = std::vector<uint16_t>(p.orig.begin() + a, p.orig.begin() + b);
   }
   wxString why; p.sugg = Scan::suggestRate(&p.orig[0], (uint32_t)p.orig.size(), p.origRate, why);
   if(p.sugg < 0) p.sugg = 1;
   while(p.sugg > 0 && rateHz(p.sugg) > p.origRate + 200) p.sugg--;
   const int N = 64; p.peaks.assign(N, 0.0f);
   for(int k = 0; k < N; k++)
   {
      size_t i0 = p.orig.size() * k / N, i1 = std::max(i0 + 1, p.orig.size() * (k + 1) / N); int pk = 0;
      for(size_t j = i0; j < i1 && j < p.orig.size(); j++) pk = std::max(pk, std::abs((int)p.orig[j] - 2048));
      p.peaks[k] = std::min(1.0f, pk / 2048.0f * 1.15f);
   }
   m_pad[i] = p;
   return true;
}

void DrumBuilder::padFile(int i, const wxString &path)
{
   if(i < 0 || i > 15) return;
   if(!loadPad(i, path)) wxMessageBox(wxString::Format(wxT("Could not use \"%s\": %s."), wxFileName(path).GetFullName(), m_lastWhy), wxT("Drums"), wxOK | wxICON_WARNING, this);
   refreshAll();
}

// a click on a pad: a small window with the two ways to fill it (and, for a full pad, play and clear)
void DrumBuilder::padClicked(int i)
{
   enum { DO_SYNTH = wxID_HIGHEST + 50, DO_FILE, DO_PLAY, DO_CLEAR };
   const bool full = m_pad[i].loaded();
   wxDialog dlg(this, wxID_ANY, wxString::Format(wxT("Pad %d  -  %s"), i + 1, keyName(keyFor(i))), wxDefaultPosition, wxDefaultSize, wxCAPTION | wxCLOSE_BOX);
   dlg.SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxStaticText *what = new wxStaticText(&dlg, wxID_ANY, full ? m_pad[i].name : wxString(wxT("Empty pad")), wxDefaultPosition, wxSize(260, -1), wxALIGN_CENTRE_HORIZONTAL | wxST_ELLIPSIZE_END);
   what->SetFont(Theme::baseFont(14, true)); what->SetForegroundColour(Theme::TEXT);
   v->Add(what, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 18);
   auto add = [&](int id, const wxString &label, const wxString &accent)
   {
      ThemedButton *b = new ThemedButton(&dlg, id, label, wxDefaultPosition, wxSize(260, 42));
      if(!accent.empty()) b->SetName(accent);
      v->Add(b, 0, wxLEFT | wxRIGHT | wxTOP, 12);
      b->Bind(wxEVT_BUTTON, [this, &dlg, i, id](wxCommandEvent &) { if(id == DO_PLAY) padPreview(i); else dlg.EndModal(id); });
   };
   add(DO_SYNTH, m_pad[i].synth ? wxT("Edit in the synth") : wxT("Synthesise a sound"), wxT("accent-teal"));
   add(DO_FILE, wxT("Choose a sound file..."), wxT("accent-gold"));
   if(full) { add(DO_PLAY, wxT("Play"), wxEmptyString); add(DO_CLEAR, wxT("Clear pad"), wxEmptyString); }
   add(wxID_CANCEL, wxT("Cancel"), wxEmptyString);
   v->AddSpacer(18);
   dlg.SetSizerAndFit(v);
   dlg.CentreOnParent();
   dlg.Bind(wxEVT_CHAR_HOOK, [&dlg](wxKeyEvent &e) { if(e.GetKeyCode() == WXK_ESCAPE) dlg.EndModal(wxID_CANCEL); else e.Skip(); });
   const int got = dlg.ShowModal();
   if(got == DO_SYNTH) padSynth(i);
   else if(got == DO_FILE) padChooseFile(i);
   else if(got == DO_CLEAR) padCleared(i);
}

void DrumBuilder::padChooseFile(int i)
{
   wxFileDialog fd(this, wxString::Format(wxT("Sound for pad %d"), i + 1), wxEmptyString, wxEmptyString, wxT("Sound files (*.wav;*.aif;*.aiff)|*.wav;*.WAV;*.aif;*.AIF;*.aiff;*.AIFF;*.aifc"), wxFD_OPEN | wxFD_MULTIPLE);
   if(fd.ShowModal() != wxID_OK) return;
   wxArrayString f; fd.GetPaths(f);
   for(size_t k = 0; k < f.GetCount() && i + (int)k < 16; k++) padFile(i + (int)k, f[k]);
}

void DrumBuilder::padCleared(int i) { m_pad[i] = Pad(); refreshAll(); }

void DrumBuilder::padSwap(int a, int b) { std::swap(m_pad[a], m_pad[b]); refreshAll(); }

bool DrumBuilder::dropFiles(const wxArrayString &files)
{
   wxArrayString wavs;
   for(auto &f : files) if(f.Lower().EndsWith(wxT(".wav")) || AudioFile::isAiff(f)) wavs.Add(f);
   if(wavs.IsEmpty()) return false;
   if(layout() > 0 && wavs.GetCount() > 1) { loadLayered(wavs); return true; }       // dropping many files in the layered layout: pair them up
   if(wavs.GetCount() > 1 && wavs.GetCount() >= 8) { /* a whole folder's worth: fill from the first pad */ for(int i = 0; i < 16; i++) m_pad[i] = Pad(); for(size_t k = 0; k < wavs.GetCount() && k < 16; k++) loadPad((int)k, wavs[k]); sortByType(); return true; }
   int at = 0; for(int i = 0; i < 16; i++) if(!m_pad[i].loaded()) { at = i; break; }
   for(size_t k = 0; k < wavs.GetCount() && at + (int)k < 16; k++) loadPad(at + (int)k, wavs[k]);
   refreshAll();
   return true;
}

void DrumBuilder::chooseFiles(void)
{
   wxFileDialog fd(this, wxT("Choose up to sixteen drum hits"), wxEmptyString, wxEmptyString, wxT("Sound files (*.wav;*.aif;*.aiff)|*.wav;*.WAV;*.aif;*.AIF;*.aiff;*.AIFF;*.aifc"), wxFD_OPEN | wxFD_MULTIPLE);
   if(fd.ShowModal() != wxID_OK) return;
   wxArrayString f; fd.GetPaths(f);
   if(layout() > 0) { loadLayered(f); return; }
   for(int i = 0; i < 16; i++) m_pad[i] = Pad();
   for(size_t k = 0; k < f.GetCount() && k < 16; k++) loadPad((int)k, f[k]);
   sortByType();
}

void DrumBuilder::chooseFolder(void)
{
   wxDirDialog dd(this, wxT("Choose a folder of drum hits"), wxEmptyString, wxDD_DEFAULT_STYLE | wxDD_DIR_MUST_EXIST);
   if(dd.ShowModal() != wxID_OK) return;
   loadFolder(dd.GetPath());
}

// files that belong together as the soft and hard hits of one drum: names such as Snare_soft / Snare_hard, Snare v1 / v2, Snare_p / Snare_f
void DrumBuilder::loadLayered(const wxArrayString &files)
{
   struct F { wxString path, base; int rank, layer; };
   std::vector<F> all;
   static const wxChar *softW[] = { wxT("soft"), wxT("light"), wxT("quiet"), wxT("pp"), wxT("mp"), wxT("_lo"), wxT(" lo"), wxT("low"), wxT("vel1"), wxT("v1"), wxT("_p") };
   static const wxChar *hardW[] = { wxT("hard"), wxT("loud"), wxT("heavy"), wxT("ff"), wxT("mf"), wxT("_hi"), wxT(" hi"), wxT("high"), wxT("vel2"), wxT("v2"), wxT("v3"), wxT("_f") };
   for(auto &p : files)
   {
      wxString n = wxFileName(p).GetName().Lower(); int layer = -1; wxString base = n;
      for(auto w : softW) if(n.Contains(w)) { layer = 0; base.Replace(w, wxT("")); break; }
      if(layer < 0) for(auto w : hardW) if(n.Contains(w)) { layer = 1; base.Replace(w, wxT("")); break; }
      all.push_back({ p, base, drumRank(n), layer });
   }
   std::stable_sort(all.begin(), all.end(), [](const F &a, const F &b) { if(a.rank != b.rank) return a.rank < b.rank; if(a.base != b.base) return a.base < b.base; return a.layer < b.layer; });
   // groups: same drum kind and same name once the layer word is taken away
   std::vector<std::vector<F>> groups;
   for(auto &f : all) { if(groups.empty() || groups.back()[0].rank != f.rank || groups.back()[0].base != f.base) groups.push_back({ f }); else groups.back().push_back(f); }
   // files with no layer words at all: neighbours of the same kind pair up in name order (first = soft, second = hard)
   std::vector<std::vector<F>> pairs;
   for(auto &g : groups)
   {
      if(g.size() >= 2 || g[0].layer >= 0) pairs.push_back(g);
      else if(!pairs.empty() && pairs.back().size() == 1 && pairs.back()[0].layer < 0 && pairs.back()[0].rank == g[0].rank) pairs.back().push_back(g[0]);
      else pairs.push_back(g);
   }
   wxBusyCursor busy;
   for(int i = 0; i < 16; i++) m_pad[i] = Pad();
   for(size_t d = 0; d < pairs.size() && d < 8; d++)
   {
      auto &g = pairs[d]; const F *soft = NULL, *hard = NULL;
      for(auto &f : g) { if(f.layer == 0 && !soft) soft = &f; else if(f.layer == 1 && !hard) hard = &f; }
      for(auto &f : g) { if(!soft && &f != hard) soft = &f; }
      for(auto &f : g) { if(!hard && &f != soft) hard = &f; }
      if(soft) loadPad((int)d, soft->path);
      if(hard) loadPad((int)d + 8, hard->path);
   }
   refreshAll();
}

void DrumBuilder::loadFolder(const wxString &dir)
{
   wxArrayString f; { wxArrayString a; wxDir::GetAllFiles(dir, &f, wxT("*.wav"), wxDIR_FILES | wxDIR_DIRS); wxDir::GetAllFiles(dir, &a, wxT("*.aif*"), wxDIR_FILES | wxDIR_DIRS); for(auto &x : a) f.Add(x); }
   if(f.IsEmpty()) { wxMessageBox(wxT("No WAV or AIFF files in that folder."), wxT("Drums"), wxOK | wxICON_INFORMATION, this); return; }
   if(layout() > 0) { loadLayered(f); return; }
   // 16 of them: the most useful mix, one of each kind first
   std::vector<std::pair<int, wxString>> all;
   for(auto &p : f) all.push_back({ drumRank(wxFileName(p).GetName()), p });
   std::stable_sort(all.begin(), all.end(), [](const std::pair<int, wxString> &a, const std::pair<int, wxString> &b) { return a.first != b.first ? a.first < b.first : a.second < b.second; });
   std::vector<wxString> chosen; std::vector<bool> used(all.size(), false);
   for(int rank = 0; rank <= 11; rank++)                                 // first one of each kind
      for(size_t k = 0; k < all.size(); k++) if(all[k].first == rank && !used[k]) { chosen.push_back(all[k].second); used[k] = true; break; }
   for(size_t k = 0; k < all.size() && chosen.size() < 16; k++) if(!used[k]) { chosen.push_back(all[k].second); used[k] = true; }   // then fill up
   if(chosen.size() > 16) chosen.resize(16);
   wxBusyCursor busy;
   for(int i = 0; i < 16; i++) m_pad[i] = Pad();
   int n = 0; for(auto &p : chosen) if(loadPad(n, p)) n++;
   sortByType();
}

// a synthesised hit becomes a pad like any loaded file (the audio is already 12-bit)
void DrumBuilder::padData(int i, const std::vector<uint16_t> &words, unsigned rate, const wxString &name, const DS::Params *synth)
{
   Pad p; p.path = wxEmptyString; p.name = name; p.orig = words; p.origRate = rate;
   wxString why; p.sugg = Scan::suggestRate(&p.orig[0], (uint32_t)p.orig.size(), p.origRate, why);
   if(p.sugg < 0) p.sugg = 1;
   const int N = 64; p.peaks.assign(N, 0.0f);
   for(int k = 0; k < N; k++)
   {
      size_t i0 = p.orig.size() * k / N, i1 = std::max(i0 + 1, p.orig.size() * (k + 1) / N); int pk = 0;
      for(size_t j = i0; j < i1 && j < p.orig.size(); j++) pk = std::max(pk, std::abs((int)p.orig[j] - 2048));
      p.peaks[k] = std::min(1.0f, pk / 2048.0f * 1.15f);
   }
   if(synth) { p.synth = true; p.sp = *synth; }
   m_pad[i] = p;
}

void DrumBuilder::synthNext(void)
{
   int at = 0; for(int i = 0; i < 16; i++) if(!m_pad[i].loaded()) { at = i; break; }
   padSynth(at);
}

void DrumBuilder::padSynth(int i)
{
   const bool edit = m_pad[i].synth;                 // a pad the synth made opens on its own sound; anything else starts fresh
   DrumSynthDlg dlg(this, m_audio, i, edit ? &m_pad[i].sp : NULL);
   if(dlg.ShowModal() == wxID_OK && !dlg.words().empty()) { padData(i, dlg.words(), DS::RATE, dlg.hitName(), &dlg.params()); refreshAll(); }
}

// sixteen synthesised hits in one style (DS::kitPad holds the layouts)
void DrumBuilder::synthKit(int style)
{
   static unsigned roll = 1;
   wxBusyCursor busy;
   roll += 7;
   for(int i = 0; i < 16; i++)
   {
      DS::Params p; DS::kitPad(style, i, roll, p);
      std::vector<float> d; DS::render(p, d);
      std::vector<uint16_t> w; DS::toWords(d, w);
      padData(i, w, DS::RATE, wxString::Format(wxT("%s %s %d"), wxString::FromUTF8(DS::styleName(style)), wxString::FromUTF8(DS::typeName(p.type)), i + 1), &p);
   }
   refreshAll();
}

void DrumBuilder::clearAll(void) { for(int i = 0; i < 16; i++) m_pad[i] = Pad(); refreshAll(); }

void DrumBuilder::sortByType(void)
{
   if(layout() > 0) { refreshAll(); return; }                         // layers: the rows already pair soft and hard hits
   std::vector<Pad> v; for(int i = 0; i < 16; i++) if(m_pad[i].loaded()) v.push_back(m_pad[i]);
   std::stable_sort(v.begin(), v.end(), [](const Pad &a, const Pad &b) { int ra = drumRank(a.name), rb = drumRank(b.name); return ra != rb ? ra < rb : a.name < b.name; });
   for(int i = 0; i < 16; i++) m_pad[i] = i < (int)v.size() ? v[i] : Pad();
   refreshAll();
}

// ---- preview
void DrumBuilder::padPreview(int i)
{
   std::vector<uint16_t> d; convert(i, d);
   if(d.empty()) return;
   m_audio->stop();
   m_audio->setAudioData(&d[0], (uint32_t)d.size());
   m_audio->play(false, rateHz(m_rate[i]));
   m_view[i]->flash();
}

// ---- memory plan: the rate of each hit, and the longest length that makes both banks fit
int DrumBuilder::layout() const { return m_layout ? m_layout->GetSelection() : 0; }

unsigned DrumBuilder::wordsFor(int i) const
{
   const Pad &p = m_pad[i];
   if(!p.loaded() || !p.origRate) return 0;
   double sec = std::min((double)p.orig.size() / p.origRate, (double)m_maxSecBank[i / 8]);
   return (unsigned)(sec * rateHz(m_rate[i]));
}

void DrumBuilder::plan(void)
{
   static const float fixedLen[5] = { 0, 0.5f, 1.0f, 2.0f, 4.0f };
   int q = m_quality ? m_quality->GetSelection() : 0;
   int ls = m_length ? m_length->GetSelection() : 0;
   for(int i = 0; i < 16; i++) m_rate[i] = !m_pad[i].loaded() ? 1 : (q <= 0 ? m_pad[i].sugg : q - 1);
   for(int i = 0; i < 16; i++) while(m_pad[i].loaded() && m_rate[i] > 0 && rateHz(m_rate[i]) > m_pad[i].origRate + 200) m_rate[i]--;
   const unsigned cap = Mem::bankCapacity(m_proph);
   auto bankWords = [&](int b) { unsigned w = 0; for(int i = b * 8; i < b * 8 + 8; i++) w += wordsFor(i); return w; };
   // each bank gets the longest tails that fit it (bank A may keep longer hits than a fuller bank B)
   for(int b = 0; b < 2; b++)
   {
      m_maxSecBank[b] = ls > 0 ? fixedLen[ls] : 4.0f;
      if(ls == 0)
         for(int guard = 0; guard < 40 && bankWords(b) > cap; guard++) m_maxSecBank[b] *= 0.85f;
      if(m_maxSecBank[b] < 0.05f) m_maxSecBank[b] = 0.05f;
   }
   m_maxSec = std::min(m_maxSecBank[0], m_maxSecBank[1]);
   m_mem->set(cap, bankWords(0), bankWords(1));
   int n = 0; for(int i = 0; i < 16; i++) if(m_pad[i].loaded()) n++;
   bool fits = bankWords(0) <= cap && bankWords(1) <= cap;
   wxString s;
   if(n == 0) s = wxT("Choose a folder, pick files, or drop up to sixteen WAV files on the pads.");
   else if(!fits) s = wxT("This does not fit: shorten \"Longest hit\", pick a lower quality, or use fewer hits.");
   else s = wxString::Format(wxT("%d hit%s. %s"), n, n == 1 ? wxT("") : wxT("s"), ls == 0 && m_maxSec < 3.9f ? wxString::Format(wxT("Long tails are trimmed (bank A to %.1f s, bank B to %.1f s) so it all fits."), m_maxSecBank[0], m_maxSecBank[1]) : wxString(wxT("Everything fits.")));
   m_status->SetLabel(s);
   m_status->SetForegroundColour(n && !fits ? wxColour(0xff, 0x7a, 0x6a) : Theme::mutedText());
   m_build->Enable(n > 0 && fits);
}

void DrumBuilder::refreshAll(void)
{
   plan();
   for(int i = 0; i < 16; i++) m_view[i]->Refresh(false);
   Layout();
}

// ---- conversion of one hit to its chosen rate and length (12-bit words)
void DrumBuilder::convert(int i, std::vector<uint16_t> &out) const
{
   out.clear();
   const Pad &p = m_pad[i];
   if(!p.loaded()) return;
   size_t keep = std::min(p.orig.size(), (size_t)(m_maxSecBank[i / 8] * p.origRate));
   if(keep < 8) keep = std::min<size_t>(p.orig.size(), 8);
   const unsigned dest = rateHz(m_rate[i]);
   if(dest == p.origRate) out.assign(p.orig.begin(), p.orig.begin() + keep);
   else resample12(&p.orig[0], keep, (double)dest / p.origRate, (size_t)(keep * (double)dest / p.origRate) + 64, out);
   // a short fade at the very end so a trimmed tail does not click, and the loudness
   size_t fade = std::min<size_t>(out.size() / 2, (size_t)(dest * 0.012));
   for(size_t k = 0; k < fade; k++) { double g = (double)k / fade; size_t at = out.size() - 1 - k; out[at] = (uint16_t)(2048 + ((int)out[at] - 2048) * g); }
   if(m_match->GetValue())
   {
      int pk = 1; for(uint16_t x : out) pk = std::max(pk, std::abs((int)x - 2048));
      double sc = 2000.0 / pk;
      for(auto &x : out) x = (uint16_t)std::max(0.0, std::min(4095.0, 2048.0 + ((int)x - 2048) * sc));
   }
}

// ---- build: samples, key maps, preset
void DrumBuilder::build(void)
{
   int n = 0, bankNeeded[2] = { 0, 0 };
   for(int i = 0; i < 16; i++) if(m_pad[i].loaded()) { n++; bankNeeded[i / 8] = 1; }
   if(n == 0) return;
   int replaced = 0;
   for(int b = 0; b < 2; b++) if(bankNeeded[b]) for(int s = 0; s < 8; s++) if(m_proph->getSampleWords((uint8_t)(b * 8 + s))) replaced++;
   if(replaced)
   {
      wxMessageDialog dlg(this, wxString::Format(wxT("Build the kit into bank%s?"), bankNeeded[0] && bankNeeded[1] ? wxT("s A and B") : (bankNeeded[0] ? wxT(" A") : wxT(" B"))), wxT("Build drum kit"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION);
      dlg.SetExtendedMessage(wxString::Format(wxT("This replaces the %d sample%s now in %s. A copy of everything is saved first (in the app's Backups folder), and Cmd-Z undoes the whole build and brings every sample back."), replaced, replaced == 1 ? wxT("") : wxT("s"), bankNeeded[0] && bankNeeded[1] ? wxT("those banks") : wxT("that bank")));
      dlg.SetYesNoLabels(wxT("Build"), wxT("Cancel"));
      if(dlg.ShowModal() != wxID_YES) return;
   }
   m_main->backup(wxT("Before-drumkit"));
   wxBusyCursor busy;
   // all the heavy work first, so the writes below happen in one quick burst and count as ONE undo step
   std::vector<std::vector<uint16_t>> conv(16);
   for(int i = 0; i < 16; i++) if(m_pad[i].loaded()) convert(i, conv[i]);
   auto before = std::make_shared<std::vector<Proph2000::SampleBackup>>();
   auto after = std::make_shared<std::vector<Proph2000::SampleBackup>>();
   for(int i = 0; i < 16; i++) before->push_back(m_proph->backupSample((uint8_t)i));
   Proph2000 *pp = m_proph;
   m_main->beginUndoStep(
      [pp, before]() { for(int i = 0; i < 16; i++) pp->restoreSample((uint8_t)i, (*before)[i]); },
      [pp, after]() { if(after->size() == 16) for(int i = 0; i < 16; i++) pp->restoreSample((uint8_t)i, (*after)[i]); });
   // clear the banks being rebuilt
   for(int b = 0; b < 2; b++) if(bankNeeded[b]) for(int s = 0; s < 8; s++) { m_proph->setSampleName("", (uint8_t)(b * 8 + s)); m_proph->deleteSample((uint8_t)(b * 8 + s)); }
   for(int i = 0; i < 16; i++)
   {
      if(!m_pad[i].loaded()) continue;
      std::vector<uint16_t> &d = conv[i];
      if(d.empty()) continue;
      const uint8_t slot = (uint8_t)i, key = (uint8_t)keyFor(i);
      wxString nm = m_pad[i].name.Upper(); if(nm.length() > 14) nm = nm.Left(14);
      m_proph->setSampleName(nm.mb_str(), slot);
      m_proph->setSampleData(slot, &d[0], (uint32_t)d.size(), rateHz(m_rate[i]));
      auto &v = m_proph->m_sound_param_as[slot].val_s;
      v.root_key = key;                                                // plays at its own pitch on its own key
      v.sample_status &= ~0x03;                                        // one-shot: no sustain loop, no release loop
      v.amp_attack_rate = 0; v.amp_decay_rate = 63; v.amp_sustain_level = 255; v.amp_release_rate = 4; v.amp_2nd_release_rate = 1;
      v.filt_attack_rate = 0; v.filt_decay_rate = 63; v.filt_sustain_level = 255; v.filt_release_rate = 4; v.filt_2nd_release_rate = 1;
      unsigned t = 255u * 128 + 127; v.filt_cutoff[1] = t & 0xff; v.filt_cutoff[0] = (t & 0xff00) >> 8;                   // filter wide open
      t = 63; v.filt_resonance[1] = t & 0xff; v.filt_resonance[0] = (t & 0xff00) >> 8;
      v.filt_env_amount = 0x80; v.filt_key_tracking = 0;
      // Map 1 (bank A) / Map 9 (bank B): this sound alone on its key
      (&v.transpose_map1)[0] = 0; (&v.hi_key_map1)[0] = key; (&v.relative_mix_map1)[0] = 255;
      for(int m = 1; m < 8; m++) (&v.transpose_map1)[m] = SOUND_NOT_MAPPED_VALUE;
   }
   // sounds of a rebuilt bank without a hit stay out of its map
   for(int b = 0; b < 2; b++) if(bankNeeded[b]) for(int s = 0; s < 8; s++) if(!m_pad[b * 8 + s].loaded()) (&m_proph->m_sound_param_as[b * 8 + s].val_s.transpose_map1)[0] = SOUND_NOT_MAPPED_VALUE;
   const int p = m_preset->GetSelection();
   auto &pr = m_proph->m_preset_param_as[p].val_s;
   pr.left_x_map_number = 0; pr.left_x_map_side = 0;
   pr.right_y_map_number = 0; pr.right_y_map_side = 1;
   if(layout() > 0 && bankNeeded[0] && bankNeeded[1]) { pr.keyboard_mode = layout() == 1 ? 6 : 7; pr.vel_switch_threshold = 64; }   // soft map left, hard map right: velocity decides
   else if(bankNeeded[0] && bankNeeded[1]) { pr.keyboard_mode = 1; pr.split_point = (uint8_t)keyOfPad(8); }          // split: bank A below, bank B from pad 9's key
   else { pr.keyboard_mode = bankNeeded[0] ? 3 : 2; }                                                                // one bank only: left only / right only
   wxString kit = m_kit_name->GetValue().Trim(); if(kit.empty()) kit = wxT("Drum Kit");
   PresetNames::set(p, kit);
   m_proph->updateParamBytesFromStruct();
   m_proph->updateStructsFromParamBytes();
   for(int i = 0; i < 16; i++) after->push_back(m_proph->backupSample((uint8_t)i));      // for redo
   m_main->updateGUI();
   m_main->resetWaveViewZoom();
   m_main->updateWaveView();
   for(int i = 0; i < 12; i++) { wxString nmx = PresetNames::get(i); m_preset->SetString(i, wxString::Format(wxT("%d%s"), i + 1, nmx.empty() ? wxT("") : (wxT("  -  ") + nmx))); }
   if(!getenv("P2K_DRUM_BUILD")) wxMessageBox(wxString::Format(wxT("Kit \"%s\" is built into preset %d.\n\nPads 1-%d sit on %s-%s%s"), kit, p + 1, bankNeeded[1] ? 16 : 8, keyName(keyOfPad(0)), keyName(keyOfPad(bankNeeded[1] ? 15 : 7)),
                bankNeeded[0] && bankNeeded[1] ? wxString::Format(wxT(" (split at %s: bank A below, bank B from there up)."), keyName(keyOfPad(8))) : wxString(wxT("."))), wxT("Drum kit built"), wxOK | wxICON_INFORMATION, this);
}
