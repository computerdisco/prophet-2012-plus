#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/textfile.h>
#include <wx/stdpaths.h>
#include <wx/filename.h>
#include <wx/spinctrl.h>
#include <wx/wrapsizer.h>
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
#include "presetplus.h"
#include "ui.h"

#define PV (m_proph->m_preset_param_as[m_preset].val_s)

namespace
{
   wxString noteStr(int n)
   {
      static const char *nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
      return wxString::Format(wxT("%s%d"), wxString::FromUTF8(nm[((n % 12) + 12) % 12]), n / 12 - 2);
   }
   const wxColour LEFTC(0x3d, 0xb0, 0xaa), RIGHTC(0xb8, 0x2a, 0x68);
   const char *MODE_NAME[9] = { "Merge", "Split", "Right only", "Left only", "Layer", "Positional crossfade", "Velocity switch", "Velocity crossfade", "Mod wheel crossfade" };
   const char *MODE_HELP[9] = {
      "Both maps share the whole keyboard, notes alternate between them.",
      "Left map below the split point, right map above it.",
      "Only the right map plays.",
      "Only the left map plays.",
      "Both maps play together on every key.",
      "The sound fades from the left map to the right map up the keyboard.",
      "Soft playing triggers the left map, hard playing the right map.",
      "Playing harder fades from the left map into the right map.",
      "The mod wheel fades from the left map into the right map." };

   // names for the twelve presets are kept by the app (the hardware has none)
   std::vector<wxString> &names()
   {
      static std::vector<wxString> n; static bool loaded = false;
      if(!loaded)
      {
         loaded = true; n.assign(12, wxEmptyString);
         wxTextFile f(wxStandardPaths::Get().GetUserDataDir() + wxT("/presetnames.txt"));
         if(f.Exists() && f.Open()) { for(size_t i = 0; i < 12 && i < f.GetLineCount(); i++) n[i] = f.GetLine(i); }
      }
      return n;
   }
   void saveNames()
   {
      wxFileName::Mkdir(wxStandardPaths::Get().GetUserDataDir(), wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
      wxTextFile f(wxStandardPaths::Get().GetUserDataDir() + wxT("/presetnames.txt"));
      if(f.Exists()) { f.Open(); f.Clear(); } else f.Create();
      for(auto &s : names()) f.AddLine(s);
      f.Write(); f.Close();
   }
   std::vector<uint8_t> &clip() { static std::vector<uint8_t> c; return c; }
}

wxString PresetNames::get(int preset) { return (preset >= 0 && preset < 12) ? names()[preset] : wxString(); }
void PresetNames::set(int preset, const wxString &name) { if(preset >= 0 && preset < 12) { names()[preset] = name; saveNames(); } }

// ---------------------------------------------------------------- one tile per keyboard mode, with a little diagram
class ModeTile : public wxControl
{
public:
   ModeTile(wxWindow *parent, int mode, std::function<void(int)> cb) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(168, 74), wxBORDER_NONE), m_mode(mode), m_on(false), m_hover(false), m_cb(cb)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(168, 74));
      SetToolTip(wxString::FromUTF8(MODE_HELP[mode]));
      Bind(wxEVT_PAINT, &ModeTile::OnPaint, this);
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &) { m_cb(m_mode); });
      Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent &) { m_hover = true; Refresh(false); });
      Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) { m_hover = false; Refresh(false); });
   }
   void setOn(bool on) { m_on = on; Refresh(false); }
private:
   int m_mode; bool m_on, m_hover; std::function<void(int)> m_cb;
   void OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      double W = GetClientSize().GetWidth(), H = GetClientSize().GetHeight();
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
      wxGraphicsPath card = gc->CreatePath(); card.AddRoundedRectangle(1, 1, W - 2, H - 2, 5);
      gc->SetBrush(wxBrush(m_on ? wxColour(0x2a, 0x2c, 0x36) : (m_hover ? wxColour(0x24, 0x25, 0x2c) : wxColour(0x1c, 0x1d, 0x22)))); gc->FillPath(card);
      gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(m_on ? wxColour(0xe6, 0xb4, 0x44) : wxColour(0x34, 0x36, 0x40), m_on ? 2 : 1)); gc->StrokePath(card);
      // diagram: quiet until the mode is chosen
      const double amt = m_on ? 1.0 : (m_hover ? 0.62 : 0.38);
      auto mute = [&](const wxColour &c) { wxColour b(0x1c, 0x1d, 0x22); return wxColour((int)(b.Red() + (c.Red() - b.Red()) * amt), (int)(b.Green() + (c.Green() - b.Green()) * amt), (int)(b.Blue() + (c.Blue() - b.Blue()) * amt)); };
      const wxColour LEFTC = mute(::LEFTC), RIGHTC = mute(::RIGHTC);
      double bx = 12, by = 10, bw = W - 24, bh = 30;
      auto fillR = [&](double x, double y, double w, double h, const wxColour &c) { gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(c)); gc->DrawRectangle(x, y, w, h); };
      auto gradH = [&](double x, double y, double w, double h) { gc->SetBrush(gc->CreateLinearGradientBrush(x, y, x + w, y, LEFTC, RIGHTC)); gc->SetPen(*wxTRANSPARENT_PEN); gc->DrawRectangle(x, y, w, h); };
      switch(m_mode)
      {
         case 0: for(int i = 0; i < 12; i++) fillR(bx + i * bw / 12, by, bw / 12 - 1, bh, (i & 1) ? RIGHTC : LEFTC); break;
         case 1: fillR(bx, by, bw / 2 - 1, bh, LEFTC); fillR(bx + bw / 2 + 1, by, bw / 2 - 1, bh, RIGHTC); break;
         case 2: fillR(bx, by, bw, bh, RIGHTC); break;
         case 3: fillR(bx, by, bw, bh, LEFTC); break;
         case 4: fillR(bx, by, bw, bh / 2 - 1, LEFTC); fillR(bx, by + bh / 2 + 1, bw, bh / 2 - 1, RIGHTC); break;
         case 5: gradH(bx, by, bw, bh); break;
         case 6: fillR(bx, by + bh / 2 + 1, bw, bh / 2 - 1, LEFTC); fillR(bx, by, bw, bh / 2 - 1, RIGHTC); break;
         case 7: gc->SetBrush(gc->CreateLinearGradientBrush(bx, by + bh, bx, by, LEFTC, RIGHTC)); gc->SetPen(*wxTRANSPARENT_PEN); gc->DrawRectangle(bx, by, bw, bh); break;
         case 8: gradH(bx, by, bw, bh); gc->SetBrush(wxBrush(wxColour(0x10, 0x10, 0x12))); gc->DrawRoundedRectangle(bx + bw / 2 - 5, by + 4, 10, bh - 8, 3); fillR(bx + bw / 2 - 3, by + 9, 6, 2, wxColour(0xe0, 0xe0, 0xe0)); break;
      }
      // keyboard ticks over the diagram
      gc->SetPen(wxPen(wxColour(0, 0, 0, 90), 1));
      for(int i = 1; i < 14; i++) { wxGraphicsPath t = gc->CreatePath(); t.MoveToPoint(bx + i * bw / 14, by + bh - 7); t.AddLineToPoint(bx + i * bw / 14, by + bh); gc->StrokePath(t); }
      gc->SetFont(Theme::baseFont(13, true), m_on ? Theme::LEGEND : wxColour(0xc8, 0xcc, 0xd4));
      gc->DrawText(wxString::FromUTF8(MODE_NAME[m_mode]), 12, 46);
      // LED
      wxGraphicsPath tri = gc->CreatePath(); tri.MoveToPoint(W - 20, 47); tri.AddLineToPoint(W - 20, 59); tri.AddLineToPoint(W - 10, 53); tri.CloseSubpath();
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(m_on ? Theme::LED_ON : Theme::LED_OFF)); gc->FillPath(tri);
      delete gc;
   }
};

// ---------------------------------------------------------------- a keyboard strip: click or drag to set a split point
class SplitStrip : public wxControl
{
public:
   SplitStrip(wxWindow *parent, std::function<void(int)> cb) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(220, 44), wxBORDER_NONE), m_note(60), m_drag(false), m_cb(cb)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(220, 44));
      SetToolTip(wxT("Click or drag to move the split point."));
      Bind(wxEVT_PAINT, &SplitStrip::OnPaint, this);
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &e) { m_drag = true; CaptureMouse(); pick(e.GetX()); });
      Bind(wxEVT_MOTION, [this](wxMouseEvent &e) { if(m_drag && e.LeftIsDown()) pick(e.GetX()); });
      Bind(wxEVT_LEFT_UP, [this](wxMouseEvent &) { if(HasCapture()) ReleaseMouse(); m_drag = false; });
   }
   void set(int note) { m_note = note; Refresh(false); }
private:
   int m_note; bool m_drag; std::function<void(int)> m_cb;
   static bool black(int n) { int m = n % 12; return m == 1 || m == 3 || m == 6 || m == 8 || m == 10; }
   int noteAt(double x) const
   {
      const int N0 = 36, N1 = 96; int whites = 0; for(int n = N0; n <= N1; n++) if(!black(n)) whites++;
      double ww = (double)GetClientSize().GetWidth() / whites; int wi = (int)(x / ww);
      if(wi < 0) wi = 0; if(wi >= whites) wi = whites - 1;
      int c = 0; for(int n = N0; n <= N1; n++) { if(black(n)) continue; if(c == wi) return n; c++; }
      return N1;
   }
   void pick(int x) { int n = noteAt(x); if(n != m_note) { m_note = n; Refresh(false); m_cb(n); } }
   void OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      double W = GetClientSize().GetWidth(), H = GetClientSize().GetHeight();
      const int N0 = 36, N1 = 96; int whites = 0; for(int n = N0; n <= N1; n++) if(!black(n)) whites++;
      double ww = W / whites;
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
      int wi = 0; double splitX = 0;
      for(int n = N0; n <= N1; n++)
      {
         if(black(n)) continue;
         bool left = n < m_note;
         gc->SetBrush(wxBrush(left ? wxColour(0x27, 0x66, 0x63) : wxColour(0x6c, 0x1c, 0x40)));
         gc->DrawRectangle(wi * ww + 0.5, 4, ww - 1, H - 8);
         if(n == m_note) splitX = wi * ww;
         wi++;
      }
      wi = 0;
      for(int n = N0; n <= N1; n++)
      {
         if(!black(n)) { wi++; continue; }
         gc->SetBrush(wxBrush(n < m_note ? wxColour(0x15, 0x50, 0x4e) : wxColour(0x50, 0x10, 0x30)));
         gc->DrawRectangle(wi * ww - ww * 0.3, 4, ww * 0.6, (H - 8) * 0.6);
      }
      gc->SetPen(wxPen(wxColour(0xe6, 0xb4, 0x44), 2)); wxGraphicsPath l = gc->CreatePath(); l.MoveToPoint(splitX, 0); l.AddLineToPoint(splitX, H); gc->StrokePath(l);
      wxString t = wxT("SPLIT ") + noteStr(m_note);
      gc->SetFont(Theme::baseFont(10, true), wxColour(0x10, 0x10, 0x12));
      double tw, th; gc->GetTextExtent(t, &tw, &th);
      double fx = std::min(W - tw - 10, splitX + 3);
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(wxColour(0xe6, 0xb4, 0x44))); gc->DrawRoundedRectangle(fx, 4, tw + 8, th + 3, 2);
      gc->DrawText(t, fx + 4, 5);
      delete gc;
   }
};

// ---------------------------------------------------------------- the page
PresetPlus::PresetPlus(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, uint8_t preset) :
   wxPanel(parent, wxID_ANY), m_topframe(topframe), m_proph(proph), m_preset(preset), m_busy(false),
   m_name(NULL), m_summary(NULL), m_sel(NULL), m_grid(NULL), m_mode_text(NULL), m_split(NULL), m_arp_split(NULL),
   m_cardSounds(NULL), m_cardKeys(NULL), m_cardVoices(NULL), m_cardMod(NULL), m_cardMidi(NULL), m_cardArp(NULL), m_leftBox(NULL), m_rightBox(NULL), m_splitBox(NULL), m_velBox(NULL), m_wrapW(380)
{
   SetBackgroundColour(Theme::PANEL);
   SetMinSize(wxSize(640, 400));
   build();
   update();
}

void PresetPlus::commit(void)
{
   m_proph->updateParamBytesFromStruct();
   if(m_topframe->getOnlineUpdateActive())
      if(m_proph->transferPreset2Proph(m_preset)) m_topframe->transferStarted();
   m_topframe->updateGUI();             // keeps the classic page and everything else in step
}

void PresetPlus::setPreset(uint8_t preset) { m_preset = preset; update(); }

void PresetPlus::update(void)
{
   m_busy = true;
   for(auto &f : m_pull) f();
   if(m_name) m_name->ChangeValue(names()[m_preset]);
   if(m_summary) m_summary->SetLabel(summaryText());
   if(m_sel) m_sel->setSelected(m_preset);
   m_busy = false;
   relayoutCards();
}

void PresetPlus::relayoutCards(void)
{
   // show only what matters for the chosen keyboard mode
   int km = std::min<int>(8, PV.keyboard_mode);
   bool changed = false;
   auto setShow = [&](wxSizer *parent, wxSizer *child, bool on) { if(parent && child && parent->IsShown(child) != on) { parent->Show(child, on, true); changed = true; } };
   if(m_cardSounds) { setShow(m_cardSounds->body(), m_leftBox, km != 2); setShow(m_cardSounds->body(), m_rightBox, km != 3); }
   if(m_cardKeys) { setShow(m_cardKeys->body(), m_splitBox, km == 1); setShow(m_cardKeys->body(), m_velBox, km == 6); }
   if(changed) { if(m_cardSounds) m_cardSounds->Layout(); if(m_cardKeys) m_cardKeys->Layout(); }
   if(m_grid) m_grid->relayout();
}

wxString PresetPlus::summaryText(void) const
{
   auto mapName = [](int num, int side) { return wxString::Format(wxT("Map %c"), side == 0 ? wxT('1') + num : (num == 0 ? wxT('9') : wxT('A') + num - 1)); };
   static const char *midiModes[9] = { "0", "1", "3A", "3B", "4", "1.", "3.A", "3.B", "4." };
   int km = std::min<int>(8, PV.keyboard_mode);
   int voices[4] = { 1, 2, 4, 8 };
   wxString s = wxString::FromUTF8(MODE_NAME[km]).Upper() + wxT("  ·  ") + mapName(PV.left_x_map_number, PV.left_x_map_side);
   if(km != 2 && km != 3) s += wxT(" + ") + mapName(PV.right_y_map_number, PV.right_y_map_side);
   if(km == 1) s += wxT("  ·  split ") + noteStr(PV.split_point);
   s += wxString::Format(wxT("  ·  MIDI %s ch %d/%d"), wxString::FromUTF8(midiModes[std::min<int>(8, PV.midi_mode)]), PV.midi_left_ch + 1, PV.midi_right_ch + 1);
   if(PV.stack_voices & 0x20) s += wxString::Format(wxT("  ·  stack x%d"), voices[PV.stack_voices & 3]);
   if(PV.arp_mode & 0x10) s += wxT("  ·  arp on");
   return s;
}

void PresetPlus::copyPreset(void)
{
   const uint8_t *p = (const uint8_t*)&m_proph->m_preset_param_as[m_preset];
   clip().assign(p, p + sizeof(m_proph->m_preset_param_as[m_preset]));
}

void PresetPlus::pastePreset(void)
{
   if(clip().size() != sizeof(m_proph->m_preset_param_as[m_preset])) return;
   memcpy(&m_proph->m_preset_param_as[m_preset], &clip()[0], clip().size());
   commit();
}

void PresetPlus::copyMidiToAll(void)
{
   for(int i = 0; i < 12; i++)
   {
      if(i == m_preset) continue;
      m_proph->m_preset_param_as[i].val_s.midi_mode = PV.midi_mode;
      m_proph->m_preset_param_as[i].val_s.midi_opts = PV.midi_opts;
      m_proph->m_preset_param_as[i].val_s.midi_left_ch = PV.midi_left_ch;
      m_proph->m_preset_param_as[i].val_s.midi_right_ch = PV.midi_right_ch;
   }
   commit();
   wxMessageBox(wxT("The MIDI settings of this preset were copied to all the other presets.\nUse Transfer ▸ To Prophet to send them all to the hardware."), wxT("Copy MIDI to all presets"), wxOK | wxICON_INFORMATION);
}

void PresetPlus::build(void)
{
   wxBoxSizer *page = new wxBoxSizer(wxVERTICAL);
   auto busy = [this]() { return m_busy; };
   // a setter that writes the change and then sends it / refreshes everything
   auto p2 = [this](std::function<void(int)> f) { return std::function<void(int)>([this, f](int v) { f(v); commit(); }); };
   auto p2b = [this](std::function<void(bool)> f) { return std::function<void(bool)>([this, f](bool v) { f(v); commit(); }); };
   auto add = [this](std::function<void()> f) { m_pull.push_back(f); };

   // ---- selector, name and tools
   std::vector<wxString> keys; for(int i = 1; i <= 12; i++) keys.push_back(wxString::Format(wxT("%d"), i));
   m_sel = new Ui::SelectorBar(this, wxT("Presets:"), keys, 0, Theme::ACCENT_BLUE, [this](int i) { m_topframe->activatePreset((uint8_t)i); });
   page->Add(m_sel, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, Ui::S4);

   wxBoxSizer *top = new wxBoxSizer(wxHORIZONTAL);
   top->Add(Ui::label(this, wxT("Name")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, Ui::S2);
   m_name = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(260, 30));
   m_name->SetHint(wxT("Name this preset"));
   top->Add(m_name, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, Ui::S4);
   m_summary = new wxStaticText(this, wxID_ANY, wxEmptyString);
   top->Add(m_summary, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, Ui::S3);
   ThemedButton *cp = new ThemedButton(this, wxID_ANY, wxT("Copy"), wxDefaultPosition, wxSize(72, 30));
   ThemedButton *ps = new ThemedButton(this, wxID_ANY, wxT("Paste"), wxDefaultPosition, wxSize(72, 30));
   ThemedButton *cm = new ThemedButton(this, wxID_ANY, wxT("MIDI to all"), wxDefaultPosition, wxSize(104, 30));
   cm->SetToolTip(wxT("Copy this preset's MIDI mode, channels and options to every other preset."));
   ThemedButton *gp = new ThemedButton(this, wxID_ANY, wxT("Generate..."), wxDefaultPosition, wxSize(120, 30));
   gp->SetToolTip(wxT("Design a Bass, Pad, Lead or Ambient sound with its samples, map and preset (Create menu, Ctrl-G)."));
   gp->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_topframe->openGenPresets(); });
   top->Add(gp, 0, wxRIGHT, 12);
   top->Add(cp, 0, wxRIGHT, 4); top->Add(ps, 0, wxRIGHT, 4); top->Add(cm, 0);
   page->Add(top, 0, wxEXPAND | wxALL, Ui::S4);
   m_name->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { if(m_busy) return; names()[m_preset] = m_name->GetValue(); saveNames(); });
   cp->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { copyPreset(); });
   ps->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { pastePreset(); });
   cm->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { copyMidiToAll(); });

   m_grid = new Ui::CardGrid(this, 480, 2);
   page->Add(m_grid, 1, wxEXPAND);

   auto mapName = [](int num, int side) { return wxString::Format(wxT("Map %c"), side == 0 ? wxT('1') + num : (num == 0 ? wxT('9') : wxT('A') + num - 1)); };
   static const wxString midiModeName[9] = { wxT("Mode 0"), wxT("Mode 1"), wxT("Mode 3A"), wxT("Mode 3B"), wxT("Mode 4"), wxT("Mode 1."), wxT("Mode 3.A"), wxT("Mode 3.B"), wxT("Mode 4.") };
   auto modeSentence = [this, mapName]() {
      wxString L = mapName(PV.left_x_map_number, PV.left_x_map_side), R = mapName(PV.right_y_map_number, PV.right_y_map_side);
      switch(std::min<int>(8, PV.keyboard_mode))
      {
         case 0: return wxString::Format(wxT("Merge: %s and %s share the keyboard; notes alternate between them."), L, R);
         case 1: return wxString::Format(wxT("Split: %s plays below %s, %s plays from %s upwards."), L, noteStr(PV.split_point), R, noteStr(PV.split_point));
         case 2: return wxString::Format(wxT("Right only: just %s plays."), R);
         case 3: return wxString::Format(wxT("Left only: just %s plays."), L);
         case 4: return wxString::Format(wxT("Layer: %s and %s play together on every key."), L, R);
         case 5: return wxString::Format(wxT("Positional crossfade: %s fades into %s as you play up the keyboard."), L, R);
         case 6: return wxString::Format(wxT("Velocity switch: soft playing triggers %s; playing harder than %d triggers %s."), L, (int)PV.vel_switch_threshold, R);
         case 7: return wxString::Format(wxT("Velocity crossfade: the harder you play, the more %s turns into %s."), L, R);
         default: return wxString::Format(wxT("Mod wheel crossfade: the mod wheel fades from %s into %s."), L, R);
      }
   };
   std::vector<wxString> mapKeys; { static const wxChar *l[16] = { wxT("1"), wxT("2"), wxT("3"), wxT("4"), wxT("5"), wxT("6"), wxT("7"), wxT("8"), wxT("9"), wxT("A"), wxT("B"), wxT("C"), wxT("D"), wxT("E"), wxT("F"), wxT("G") }; for(auto c : l) mapKeys.push_back(c); }

   // ===== Sounds
   m_cardSounds = new Ui::Card(m_grid, wxT("Sounds"), true, true, Theme::ACCENT_BLUE);
   {
      wxBoxSizer *b = m_cardSounds->body();
      m_leftBox = new wxBoxSizer(wxVERTICAL); m_rightBox = new wxBoxSizer(wxVERTICAL);
      m_leftBox->Add(Ui::label(m_cardSounds, wxT("Left map")), 0, wxBOTTOM, 2);
      add(Ui::chipRow(m_cardSounds, m_leftBox, mapKeys, 8, [this]() { return PV.left_x_map_side * 8 + PV.left_x_map_number; }, p2([this](int i) { PV.left_x_map_side = i / 8; PV.left_x_map_number = i % 8; }), busy));
      m_rightBox->Add(Ui::label(m_cardSounds, wxT("Right map")), 0, wxBOTTOM, 2);
      add(Ui::chipRow(m_cardSounds, m_rightBox, mapKeys, 8, [this]() { return PV.right_y_map_side * 8 + PV.right_y_map_number; }, p2([this](int i) { PV.right_y_map_side = i / 8; PV.right_y_map_number = i % 8; }), busy));
      b->Add(m_leftBox, 0, wxEXPAND); b->Add(m_rightBox, 0, wxEXPAND);
      b->Add(Ui::note(m_cardSounds, wxT("Maps 1–8 come out of the left output, maps 9–G out of the right.")), 0);
      add([this, mapName]() { m_cardSounds->setSummary(mapName(PV.left_x_map_number, PV.left_x_map_side) + wxT(" (left)  +  ") + mapName(PV.right_y_map_number, PV.right_y_map_side) + wxT(" (right)")); });
   }
   m_cardSounds->finish(); m_grid->add(m_cardSounds, 0);

   // ===== Keyboard
   m_cardKeys = new Ui::Card(m_grid, wxT("Keyboard"), true, true, Theme::ACCENT_BLUE);
   {
      wxBoxSizer *b = m_cardKeys->body();
      wxWrapSizer *tiles = new wxWrapSizer(wxHORIZONTAL);
      for(int i = 0; i < 9; i++)
      {
         m_mode[i] = new ModeTile(m_cardKeys, i, [this](int mode) { if(m_busy) return; PV.keyboard_mode = mode; commit(); });
         tiles->Add(m_mode[i], 0, wxRIGHT | wxBOTTOM, 6);
      }
      b->Add(tiles, 0, wxEXPAND | wxBOTTOM, Ui::S2);
      add([this]() { for(int i = 0; i < 9; i++) m_mode[i]->setOn(PV.keyboard_mode == i); });
      m_mode_text = new wxStaticText(m_cardKeys, wxID_ANY, wxEmptyString);
      { wxFont f = m_mode_text->GetFont(); f.SetPointSize(f.GetPointSize() + 2); m_mode_text->SetFont(f); m_mode_text->SetForegroundColour(Theme::LEGEND); }
      m_cardKeys->onWidth = [this](int w) { m_wrapW = std::max(160, w); };
      b->Add(m_mode_text, 0, wxEXPAND | wxBOTTOM, Ui::S3);
      add([this, modeSentence]() { m_mode_text->SetLabel(modeSentence()); m_mode_text->Wrap(m_wrapW); });
      m_splitBox = new wxBoxSizer(wxVERTICAL);
      m_splitBox->Add(Ui::label(m_cardKeys, wxT("Split point: drag along the keys")), 0, wxBOTTOM, 2);
      m_split = new SplitStrip(m_cardKeys, [this](int n) { if(m_busy) return; PV.split_point = n; commit(); });
      m_splitBox->Add(m_split, 0, wxEXPAND | wxBOTTOM, Ui::S2);
      add([this]() { m_split->set(PV.split_point); });
      b->Add(m_splitBox, 0, wxEXPAND);
      m_velBox = new wxBoxSizer(wxVERTICAL);
      add(Ui::sliderRow(m_cardKeys, m_velBox, wxT("Switch at velocity"), 0, 127, [this]() { return (int)PV.vel_switch_threshold; }, p2([this](int v) { PV.vel_switch_threshold = (uint8_t)v; }), [](int v) { return wxString::Format(wxT("%d"), v); }, busy));
      b->Add(m_velBox, 0, wxEXPAND);
      add(Ui::sliderRow(m_cardKeys, b, wxT("Transpose"), -12, 12, [this]() { return (int)(int8_t)PV.transpose; }, p2([this](int v) { PV.transpose = (uint8_t)(int8_t)v; }), [](int v) { return wxString::Format(wxT("%+d st"), v); }, busy));
      add(Ui::sliderRow(m_cardKeys, b, wxT("Pitch wheel range"), 0, 4, [this]() { return (int)PV.pitchwheel_range; }, p2([this](int v) { PV.pitchwheel_range = (uint8_t)v; }), [](int v) { return wxString::Format(wxT("%d"), v); }, busy));
      add([this]() { m_cardKeys->setSummary(wxString::FromUTF8(MODE_NAME[std::min<int>(8, PV.keyboard_mode)])); });
   }
   m_cardKeys->finish(); m_grid->add(m_cardKeys, 0);

   // ===== Voices
   m_cardVoices = new Ui::Card(m_grid, wxT("Voices"), true, true, Theme::ACCENT_BLUE);
   {
      wxBoxSizer *b = m_cardVoices->body();
      add(Ui::checkRow(m_cardVoices, b, wxT("Stacking on"), [this]() { return (PV.stack_voices & 0x20) != 0; }, p2b([this](bool on) { PV.stack_voices = (PV.stack_voices & 0x03) | (on ? 0x20 : 0); }), busy, wxT("Play several voices per key for a thicker sound.")));
      add(Ui::choiceRow(m_cardVoices, b, wxT("Voices per key"), { wxT("1"), wxT("2"), wxT("4"), wxT("8") }, [this]() { return (int)(PV.stack_voices & 3); }, p2([this](int v) { PV.stack_voices = (PV.stack_voices & 0x20) | (v & 3); }), busy));
      add(Ui::sliderRow(m_cardVoices, b, wxT("Stack delay"), 0, 127, [this]() { return (int)PV.stack_delay; }, p2([this](int v) { PV.stack_delay = (uint8_t)v; }), [](int v) { return wxString::Format(wxT("%d"), v); }, busy));
      add(Ui::sliderRow(m_cardVoices, b, wxT("Stack detune"), 0, 63, [this]() { return (int)PV.stack_detune; }, p2([this](int v) { PV.stack_detune = (uint8_t)v; }), [](int v) { return wxString::Format(wxT("%d"), v); }, busy));
      add(Ui::checkRow(m_cardVoices, b, wxT("Dynamic voice allocation"), [this]() { return PV.dyn_alloc != 0; }, p2b([this](bool on) { PV.dyn_alloc = on ? 1 : 0; }), busy, wxT("Off keeps the left and right sounds on their own four voices each.")));
      add([this]() { static const int v[4] = { 1, 2, 4, 8 }; m_cardVoices->setSummary((PV.stack_voices & 0x20) ? wxString::Format(wxT("stacking on: %d voices per key"), v[PV.stack_voices & 3]) : wxString(wxT("one voice per key"))); });
   }
   m_cardVoices->finish(); m_grid->add(m_cardVoices, 1);

   // ===== Modulation
   m_cardMod = new Ui::Card(m_grid, wxT("Modulation"), true, true, Theme::ACCENT_BLUE);
   {
      wxBoxSizer *b = m_cardMod->body();
      add(Ui::sliderRow(m_cardMod, b, wxT("LFO speed"), 0, 255, [this]() { return (int)PV.lfo_freq; }, p2([this](int v) { PV.lfo_freq = (uint8_t)v; }), [](int v) { return wxString::Format(wxT("%d"), v); }, busy));
      add(Ui::sliderRow(m_cardMod, b, wxT("LFO amount"), 0, 255, [this]() { return (int)PV.lfo_init_amount; }, p2([this](int v) { PV.lfo_init_amount = (uint8_t)v; }), [](int v) { return wxString::Format(wxT("%d"), v); }, busy));
      add(Ui::sliderRow(m_cardMod, b, wxT("LFO by velocity"), -127, 127, [this]() { return (int)PV.lfo_vel_sensitivity - 0x80; }, p2([this](int v) { PV.lfo_vel_sensitivity = (uint8_t)(v + 0x80); }), [](int v) { return wxString::Format(wxT("%+d"), v); }, busy));
      std::vector<wxString> lfo = { wxT("Off"), wxT("LFO"), wxT("Inverse LFO") };
      add(Ui::choiceRow(m_cardMod, b, wxT("Moves the pitch"), lfo, [this]() { return (int)PV.vibrato; }, p2([this](int v) { PV.vibrato = v; }), busy));
      add(Ui::choiceRow(m_cardMod, b, wxT("Moves the filter"), lfo, [this]() { return (int)PV.lfo_filt; }, p2([this](int v) { PV.lfo_filt = v; }), busy));
      add(Ui::choiceRow(m_cardMod, b, wxT("Moves the volume"), lfo, [this]() { return (int)PV.lfo_amp; }, p2([this](int v) { PV.lfo_amp = v; }), busy));
      add([this]() { m_cardMod->setSummary((PV.lfo_init_amount || PV.vibrato || PV.lfo_filt || PV.lfo_amp) ? wxString(wxT("LFO in use")) : wxString(wxT("no LFO"))); });
   }
   m_cardMod->finish(); m_grid->add(m_cardMod, 1);

   // ===== MIDI
   m_cardMidi = new Ui::Card(m_grid, wxT("MIDI"), true, true, Theme::ACCENT_BLUE);
   {
      wxBoxSizer *b = m_cardMidi->body();
      std::vector<wxString> ch; for(int i = 1; i <= 16; i++) ch.push_back(wxString::Format(wxT("%d"), i));
      add(Ui::choiceRow(m_cardMidi, b, wxT("Left channel"), ch, [this]() { return (int)PV.midi_left_ch; }, p2([this](int v) { PV.midi_left_ch = v; }), busy));
      add(Ui::choiceRow(m_cardMidi, b, wxT("Right channel"), ch, [this]() { return (int)PV.midi_right_ch; }, p2([this](int v) { PV.midi_right_ch = v; }), busy));
      add(Ui::choiceRow(m_cardMidi, b, wxT("MIDI mode"), { wxT("Mode 0"), wxT("Mode 1"), wxT("Mode 3A"), wxT("Mode 3B"), wxT("Mode 4"), wxT("Mode 1."), wxT("Mode 3.A"), wxT("Mode 3.B"), wxT("Mode 4.") }, [this]() { return (int)PV.midi_mode; }, p2([this](int v) { PV.midi_mode = v; }), busy));
      b->Add(Ui::note(m_cardMidi, wxT("3A: everything on the base channel.   3B: left map on the left channel, right map on the right.")), 0, wxBOTTOM, 6);
      static const struct { const wxChar *name; int bit; } opts[8] = { { wxT("Send mod wheel"), 0x01 }, { wxT("Send pitch wheel"), 0x02 }, { wxT("Send program change"), 0x04 }, { wxT("Send mod wheel as pressure"), 0x08 },
                                                                         { wxT("Receive mod wheel"), 0x10 }, { wxT("Receive pitch wheel"), 0x20 }, { wxT("Receive program change"), 0x40 }, { wxT("Receive pressure as mod wheel"), 0x80 } };
      for(int i = 0; i < 8; i++)
      {
         int bit = opts[i].bit;
         add(Ui::checkRow(m_cardMidi, b, opts[i].name, [this, bit]() { return (PV.midi_opts & bit) != 0; }, p2b([this, bit](bool on) { PV.midi_opts = (PV.midi_opts & ~bit) | (on ? bit : 0); }), busy));
      }
      add([this]() { m_cardMidi->setSummary(wxString::Format(wxT("%s, channels %d / %d"), midiModeName[std::min<int>(8, PV.midi_mode)], PV.midi_left_ch + 1, PV.midi_right_ch + 1)); });
   }
   m_cardMidi->finish(); m_grid->add(m_cardMidi, 1);

   // ===== Arpeggiator
   m_cardArp = new Ui::Card(m_grid, wxT("Arpeggiator"), true, true, Theme::ACCENT_BLUE);
   {
      wxBoxSizer *b = m_cardArp->body();
      add(Ui::checkRow(m_cardArp, b, wxT("Arpeggiator on"), [this]() { return (PV.arp_mode & 0x10) != 0; }, p2b([this](bool on) { PV.arp_mode = (PV.arp_mode & 0x07) | (on ? 0x10 : 0); }), busy));
      add(Ui::choiceRow(m_cardArp, b, wxT("Pattern"), { wxT("Up/Down"), wxT("Up"), wxT("Down"), wxT("Assign"), wxT("Random") }, [this]() { return (int)(PV.arp_mode & 7); }, p2([this](int v) { PV.arp_mode = (PV.arp_mode & 0x10) | (v & 7); }), busy));
      add(Ui::choiceRow(m_cardArp, b, wxT("Octaves"), { wxT("1"), wxT("2"), wxT("3") }, [this]() { return std::max(0, (int)PV.arp_oct - 1); }, p2([this](int v) { PV.arp_oct = v + 1; }), busy));
      add(Ui::choiceRow(m_cardArp, b, wxT("Repeats"), { wxT("1"), wxT("2"), wxT("3"), wxT("4"), wxT("8"), wxT("16"), wxT("Random") }, [this]() { return (int)PV.arp_repeats; }, p2([this](int v) { PV.arp_repeats = v; }), busy));
      add(Ui::choiceRow(m_cardArp, b, wxT("Latch"), { wxT("Normal"), wxT("Auto Latch"), wxT("Extend") }, [this]() { return (int)PV.arp_latch_mode; }, p2([this](int v) { PV.arp_latch_mode = v; }), busy));
      add(Ui::sliderRow(m_cardArp, b, wxT("Speed"), 0, 199, [this]() { return (int)PV.arp_rate; }, p2([this](int v) { PV.arp_rate = (uint8_t)v; }), [](int v) { return wxString::Format(wxT("%d"), v); }, busy));
      add(Ui::choiceRow(m_cardArp, b, wxT("Applies to"), { wxT("Whole keyboard"), wxT("Below split"), wxT("Above split") }, [this]() { return (int)PV.arp_split_type; }, p2([this](int v) { PV.arp_split_type = v; }), busy));
      b->Add(Ui::label(m_cardArp, wxT("Arpeggiator split point")), 0, wxBOTTOM, 2);
      m_arp_split = new SplitStrip(m_cardArp, [this](int n) { if(m_busy) return; PV.arp_split_point = n; commit(); });
      b->Add(m_arp_split, 0, wxEXPAND | wxBOTTOM, 4);
      add([this]() { m_arp_split->set(PV.arp_split_point); });
      add([this]() { m_cardArp->setSummary((PV.arp_mode & 0x10) ? wxString(wxT("on")) : wxString(wxT("off"))); });
   }
   m_cardArp->finish(); m_grid->add(m_cardArp, 0);

   SetSizer(page);
}
