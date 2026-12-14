#ifndef __S440WIDGETS_H__
#define __S440WIDGETS_H__

// The Studio 440 front-panel look, shared by the Studio 440 tab pages: red-tabbed header, grey pads with red flags, amber-on-green LCD,
// the sound RAM strip and a text panel for sound parameters.

#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/dnd.h>
#include <functional>
#include <vector>
#include <string>
#include "theme.h"

// ---- Studio 440 front-panel look: black panel, red-flagged grey pads, amber-on-green LCD, red-tabbed section bar ----
static const wxColour RED440(0xd0, 0x22, 0x1e), PAD440(0x9c, 0x9c, 0x9c), PADDIM440(0x5e, 0x5e, 0x60), LCDBG(0x17, 0x17, 0x19), LCDFG(0xf4, 0xf1, 0xe8);


#include "dotmatrix.h"

// a small OLED readout for one number (or a few characters)
class Oled440 : public wxPanel
{
public:
   Oled440(wxWindow *p, const wxSize &size = wxSize(64, 32), int pitch = 3) : wxPanel(p, wxID_ANY, wxDefaultPosition, size), m_pitch(pitch)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(size);
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); wxSize s = GetClientSize();
         dc.SetBrush(wxBrush(wxColour(0x00, 0x00, 0x00))); dc.SetPen(wxPen(wxColour(0x46, 0x46, 0x4a), 1)); dc.DrawRoundedRectangle(0, 0, s.x, s.y, 3);
         int w = (int)m_text.length() * DotMatrix::advance(m_pitch) - m_pitch;
         DotMatrix::text(dc, m_text, s.x - w - 6, (s.y - DotMatrix::height(m_pitch) + m_pitch) / 2, m_pitch, IsEnabled() ? OLED_LIT : OLED_DIM, IsEnabled() ? &OLED_OFF : NULL); });
   }
   void SetLabel(const wxString &t) wxOVERRIDE { if(t != m_text) { m_text = t; Refresh(); } }
   wxString GetLabel() const wxOVERRIDE { return m_text; }
private:
   wxString m_text; int m_pitch;
};

class Header440 : public wxPanel
{
public:
   Header440(wxWindow *p, const wxString &t) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(-1, 30)), m_t(t)
   { SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(640, 30)); Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); paint(dc); }); }
private:
   wxString m_t;
   void paint(wxDC &dc)
   {
      wxSize s = GetClientSize();
      dc.SetBrush(wxBrush(Theme::PANEL)); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRectangle(0, 0, s.x, s.y);
      dc.SetBrush(wxBrush(wxColour(0x30, 0x30, 0x32))); dc.DrawRectangle(0, 4, s.x, s.y - 8);
      wxPoint tab[4] = { wxPoint(0, 4), wxPoint(250, 4), wxPoint(236, s.y - 4), wxPoint(0, s.y - 4) };
      dc.SetBrush(wxBrush(RED440)); dc.DrawPolygon(4, tab);
      dc.SetBrush(wxBrush(wxColour(0x90, 0x10, 0x10))); dc.DrawCircle(14, s.y / 2, 5);
      wxFont f = GetFont(); f.SetWeight(wxFONTWEIGHT_BOLD); f.SetStyle(wxFONTSTYLE_ITALIC); dc.SetFont(f);
      dc.SetTextForeground(*wxWHITE); dc.DrawText(m_t, 30, (s.y - dc.GetCharHeight()) / 2);
   }
};

// the sound RAM as a strip, like the Samples page: one segment per pad in memory order, widths in proportion to length, the free space at the end
class Map440 : public wxPanel
{
public:
   struct Seg { int pad; unsigned words; wxString name; };
   std::function<void(int)> onSelect;
   Map440(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(640, 90)), m_cap(524288), m_sel(0)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(640, 90));
      wxFont f(14, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD, false, wxT("Avenir Next Condensed"));
      bool ok = f.IsOk() && f.GetFaceName().Contains(wxT("Condensed"));
      m_head = ok ? f : Theme::baseFont(13, true);
      m_num = ok ? wxFont(20, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD, false, wxT("Avenir Next Condensed")) : Theme::baseFont(16, true);
      m_text = ok ? wxFont(15, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_MEDIUM, false, wxT("Avenir Next Condensed")) : Theme::baseFont(12);
      m_small = ok ? wxFont(13, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_MEDIUM, false, wxT("Avenir Next Condensed")) : Theme::baseFont(10);
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); paint(dc); });
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &e) { int s = hit(e.GetPosition()); if(s && onSelect) onSelect(s); });
   }
   void set(const std::vector<Seg> &segs, unsigned capacity, int selected) { m_segs = segs; m_cap = capacity ? capacity : 1; m_sel = selected; Refresh(); }
private:
   std::vector<Seg> m_segs; unsigned m_cap; int m_sel; wxFont m_head, m_num, m_text, m_small;
   static const int PAD_ = 4, TOP_ = 28, BAR_H = 38;
   static wxColour segColour(int i) { static const wxColour c[4] = { wxColour(0xd0, 0x22, 0x1e), wxColour(0x8e, 0x8e, 0x92), wxColour(0x8a, 0x1a, 0x18), wxColour(0xc4, 0xc4, 0xc8) }; return c[i % 4]; }
   int hit(wxPoint p) const
   {
      double barw = GetClientSize().x - 2 * PAD_; unsigned pos = 0;
      if(p.y < TOP_ || p.y > TOP_ + BAR_H) return 0;
      for(const Seg &s : m_segs) { double x0 = PAD_ + barw * pos / m_cap, x1 = PAD_ + barw * (pos + s.words) / m_cap; if(p.x >= x0 && p.x < x1) return s.pad; pos += s.words; }
      return 0;
   }
   void paint(wxAutoBufferedPaintDC &dc)
   {
      dc.SetBackground(wxBrush(Theme::PANEL)); dc.Clear();
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc); if(!gc) return;
      const int W_ = GetClientSize().x; double barw = W_ - 2 * PAD_;
      unsigned used = 0; for(const Seg &s : m_segs) used += s.words;
      bool over = used > m_cap; unsigned freew = over ? 0 : m_cap - used;
      wxColour accent = RED440;
      gc->SetFont(m_head, wxColour(0xff, 0x4a, 0x3c)); gc->DrawText(wxT("SOUND RAM"), PAD_ + 2, 2);
      gc->SetFont(m_small, wxColour(0x9a, 0xa0, 0xaa)); gc->DrawText(wxString::Format(wxT("%u KW   ·   PADS 1–32"), m_cap / 1024), PAD_ + 100, 7);
      wxString usage = wxString::Format(wxT("%.0f%% USED   ·   %u KW FREE"), 100.0 * used / m_cap, freew / 1024);
      gc->SetFont(m_text, over ? wxColour(0xff, 0x40, 0x30) : Theme::LEGEND);
      double tw, th; gc->GetTextExtent(usage, &tw, &th); gc->DrawText(usage, W_ - PAD_ - 2 - tw, 3);
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(accent)); gc->DrawRectangle(PAD_, TOP_ - 5, barw, 2);
      gc->SetBrush(wxBrush(wxColour(0x08, 0x08, 0x0a))); gc->SetPen(wxPen(wxColour(0x3a, 0x3a, 0x40), 1)); gc->DrawRectangle(PAD_, TOP_, barw, BAR_H);
      unsigned pos = 0;
      for(const Seg &s : m_segs)
      {
         double x0 = PAD_ + barw * pos / m_cap, x1 = PAD_ + barw * (pos + s.words) / m_cap; pos += s.words;
         if(x1 > PAD_ + barw) x1 = PAD_ + barw; if(x1 - x0 < 1) continue;
         wxColour c = segColour(s.pad - 1); bool sel = s.pad == m_sel;
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(sel ? c.ChangeLightness(120) : c)); gc->DrawRectangle(x0 + 1, TOP_ + 1, x1 - x0 - 1, BAR_H - 2);
         if(x1 - x0 > 16) { gc->SetFont(m_num, Theme::LEGEND); gc->DrawText(wxString::Format(wxT("%d"), s.pad), x0 + 5, TOP_ + 4); }
         if(x1 - x0 > 80 && !s.name.empty()) { gc->SetFont(m_small, Theme::LEGEND); gc->PushState(); gc->Clip(wxRegion(wxRect((int)x0 + 1, TOP_, (int)(x1 - x0 - 4), BAR_H))); gc->DrawText(s.name.Upper(), x0 + 30, TOP_ + BAR_H - 17); gc->PopState(); }
         if(sel) { gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0xff, 0xff, 0xff), 2)); gc->DrawRectangle(x0 + 1, TOP_ + 1, x1 - x0 - 2, BAR_H - 2); }
      }
      gc->SetPen(wxPen(wxColour(0x8a, 0x8a, 0x92), 1)); gc->SetFont(m_small, wxColour(0x8a, 0x8a, 0x92));
      for(int k = 0; k <= 10; k++)
      {
         double x = (int)(PAD_ + barw * k / 10.0) + 0.5, len = (k % 5 == 0) ? 7 : 4; gc->StrokeLine(x, TOP_ + BAR_H, x, TOP_ + BAR_H + len);
         if(k % 5 == 0) { wxString t = wxString::Format(wxT("%d%%"), k * 10); gc->GetTextExtent(t, &tw, &th); double tx = x - tw / 2; if(k == 0) tx = x + 2; else if(k == 10) tx = x - tw - 2; gc->DrawText(t, tx, TOP_ + BAR_H + 5); }
      }
      delete gc;
   }
};

class Lcd440 : public wxPanel
{
public:
   Lcd440(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(640, 74))
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(640, 74));
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); paint(dc); });
   }
   void setLine(int i, const wxString &t) { m_l[i] = t; Refresh(); }
private:
   wxString m_l[2];
   void paint(wxAutoBufferedPaintDC &dc)
   {
      wxSize s = GetClientSize();
      dc.SetBrush(wxBrush(wxColour(0x50, 0x50, 0x54))); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRoundedRectangle(0, 0, s.x, s.y, 3);       // bezel
      dc.SetBrush(wxBrush(wxColour(0, 0, 0))); dc.DrawRectangle(5, 5, s.x - 10, s.y - 10);                                                 // the OLED
      const int pitch0 = 3; int y = 11;
      for(int i = 0; i < 2; i++)
      {
         wxString t = DotMatrix::ascii(m_l[i]); int maxW = s.x - 28; int pitch = DotMatrix::fitPitch(t, pitch0, maxW);          // a long name gets smaller dots rather than being cut
         DotMatrix::text(dc, t, 14, y + i * (DotMatrix::height(pitch0) + 6) + (DotMatrix::height(pitch0) - DotMatrix::height(pitch)) / 2, pitch, OLED_LIT, &OLED_OFF, maxW);
      }
   }
};

class PadGrid440 : public wxPanel
{
public:
   // state per pad: 0 unknown, 1 empty, 2 on the 440, 3 fetched
   std::function<void()> onSelect;
   std::function<void(const wxArrayString &, int)> onDropFiles;
   std::function<void()> onActivate;                     // a double click on a pad: it is played
   std::function<void(int, int)> onMove;                 // a sound was dragged from one pad onto another (move, or swap if the target holds a sound)
   PadGrid440(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(640, 150)), m_sel(0)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(640, 150)); for(int i = 0; i < 33; i++) m_st[i] = 0;
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); paint(dc); });
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &e) {
         int s = hit(e.GetPosition());
         if(s) { m_sel = s; m_from = m_st[s] == 3 ? s : 0; m_down = e.GetPosition(); m_dragging = false; if(m_from && !HasCapture()) CaptureMouse(); Refresh(); if(onSelect) onSelect(); } });
      Bind(wxEVT_MOTION, [this](wxMouseEvent &e) {
         if(!m_from || !e.LeftIsDown()) return;
         wxPoint d = e.GetPosition() - m_down;
         if(!m_dragging && (abs(d.x) > 6 || abs(d.y) > 6)) { m_dragging = true; SetCursor(wxCursor(wxCURSOR_HAND)); }
         if(m_dragging) { m_pos = e.GetPosition(); Refresh(); } });
      Bind(wxEVT_LEFT_UP, [this](wxMouseEvent &e) {
         bool was = m_dragging; int from = m_from; m_from = 0; m_dragging = false; if(HasCapture()) ReleaseMouse(); SetCursor(wxNullCursor);
         if(was && from) { int to = hit(e.GetPosition()); if(to && to != from && onMove) onMove(from, to); }
         Refresh(); });
      Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent &e) { int s = hit(e.GetPosition()); if(s) { m_sel = s; Refresh(); if(onSelect) onSelect(); if(onActivate) onActivate(); } });
      Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent &) { m_from = 0; m_dragging = false; Refresh(); });
      struct DT : public wxFileDropTarget
      {
         PadGrid440 *g; DT(PadGrid440 *grid) : g(grid) {}
         bool OnDropFiles(wxCoord x, wxCoord y, const wxArrayString &f) wxOVERRIDE { if(!g->onDropFiles) return false; g->onDropFiles(f, g->hit(wxPoint(x, y))); return true; }
      };
      SetDropTarget(new DT(this));
   }
   int selected() const { return m_sel; }
   void setState(int s, int st) { m_st[s] = st; Refresh(); }
   void select(int s) { m_sel = s; Refresh(); }
private:
   int m_sel, m_st[33], m_from = 0; bool m_dragging = false; wxPoint m_down, m_pos;
public:
   int hit(wxPoint p) const { for(int s = 1; s <= 32; s++) if(cell(s).Contains(p)) return s; return 0; }
   wxRect cell(int s) const { int i = s - 1, c = i % 8, r = i / 8; wxSize z = GetClientSize(); int cw = (z.x - 20) / 8, ch = (z.y - 12) / 4; return wxRect(10 + c * cw + 3, 6 + r * ch + 3, cw - 6, ch - 6); }
   void paint(wxDC &dc)
   {
      wxSize z = GetClientSize();
      dc.SetBrush(wxBrush(wxColour(0x0e, 0x0e, 0x10))); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRectangle(0, 0, z.x, z.y);
      wxFont f = GetFont(); f.SetWeight(wxFONTWEIGHT_BOLD); dc.SetFont(f);
      for(int s = 1; s <= 32; s++)
      {
         wxRect r = cell(s); int st = m_st[s];
         wxColour base = st == 2 || st == 3 ? PAD440 : st == 1 ? wxColour(0x3a, 0x3a, 0x3c) : PADDIM440;
         dc.SetBrush(wxBrush(base)); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRoundedRectangle(r, 2);
         wxPoint flag[3] = { wxPoint(r.x, r.y), wxPoint(r.x + r.width / 3, r.y), wxPoint(r.x, r.y + r.height / 2) };
         dc.SetBrush(wxBrush(st == 1 ? wxColour(0x60, 0x20, 0x20) : RED440)); dc.DrawPolygon(3, flag);
         dc.SetTextForeground(st == 1 ? wxColour(0x80, 0x80, 0x80) : wxColour(0x20, 0x20, 0x20));
         wxString t = wxString::Format(wxT("%d"), s); wxCoord w, h; dc.GetTextExtent(t, &w, &h);
         dc.DrawText(t, r.x + r.width / 2 - w / 2 + 6, r.y + r.height / 2 - h / 2);
         if(st == 3) { dc.SetBrush(wxBrush(wxColour(0xf4, 0xf1, 0xe8))); dc.DrawCircle(r.GetRight() - 9, r.GetBottom() - 9, 4); }
         if(s == m_sel) { dc.SetBrush(*wxTRANSPARENT_BRUSH); dc.SetPen(wxPen(wxColour(0xf4, 0xf1, 0xe8), 3)); dc.DrawRoundedRectangle(r.Deflate(1), 2); }
      }
      if(m_dragging && m_from)
      {
         int to = hit(m_pos);
         if(to && to != m_from)                                   // where it would land: a white frame, with MOVE or SWAP
         {
            wxRect r = cell(to); dc.SetBrush(*wxTRANSPARENT_BRUSH); dc.SetPen(wxPen(wxColour(0xff, 0x4a, 0x24), 3)); dc.DrawRoundedRectangle(r, 2);
            wxString t = m_st[to] == 3 ? wxT("SWAP") : wxT("MOVE"); dc.SetTextForeground(wxColour(0xff, 0x4a, 0x24)); dc.DrawText(t, r.x + 6, r.GetBottom() - 16);
         }
         wxRect g(m_pos.x - 22, m_pos.y - 12, 44, 24);               // the sound being carried
         dc.SetBrush(wxBrush(RED440)); dc.SetPen(wxPen(wxColour(0xf4, 0xf1, 0xe8), 2)); dc.DrawRoundedRectangle(g, 3);
         dc.SetTextForeground(wxColour(0xf4, 0xf1, 0xe8)); wxString n = wxString::Format(wxT("%d"), m_from); wxCoord tw, th; dc.GetTextExtent(n, &tw, &th); dc.DrawText(n, g.x + (g.width - tw) / 2, g.y + (g.height - th) / 2);
      }
   }
};


class ParamBox440 : public wxPanel
{
public:
   ParamBox440(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(640, 228))
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(640, 228));
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); paint(dc); });
   }
   void setText(const wxString &title, const std::vector<std::string> &a, const std::vector<std::string> &b, const wxString &note)
   { m_title = title; m_a = a; m_b = b; m_note = note; Refresh(); }
private:
   wxString m_title, m_note; std::vector<std::string> m_a, m_b;
   void paint(wxAutoBufferedPaintDC &dc)
   {
      wxSize s = GetClientSize();
      dc.SetBrush(wxBrush(wxColour(0x50, 0x50, 0x54))); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRoundedRectangle(0, 0, s.x, s.y, 3);
      dc.SetBrush(wxBrush(wxColour(0, 0, 0))); dc.DrawRectangle(4, 4, s.x - 8, s.y - 8);
      const int pitch = 2, lh = DotMatrix::height(pitch) + 6; int y = 12, half = s.x / 2;
      DotMatrix::text(dc, m_title, 14, y, DotMatrix::fitPitch(m_title, pitch, s.x - 28), OLED_DIM, NULL, s.x - 28); y += lh + 6;
      if(m_a.empty()) { DotMatrix::text(dc, m_note, 14, y, pitch, OLED_LIT, NULL, s.x - 28); return; }
      DotMatrix::text(dc, wxT("SET A"), 14, y, pitch, wxColour(0xff, 0xf0, 0xe0)); DotMatrix::text(dc, wxT("SET B  (ALT PARAMS)"), half + 8, y, pitch, wxColour(0xff, 0xf0, 0xe0)); y += lh;
      for(size_t i = 0; i < m_a.size(); i++)
      {
         DotMatrix::text(dc, wxString::FromUTF8(m_a[i].c_str()), 14, y + (int)i * lh, pitch, OLED_LIT, NULL, half - 24);
         if(i < m_b.size()) DotMatrix::text(dc, wxString::FromUTF8(m_b[i].c_str()), half + 8, y + (int)i * lh, pitch, OLED_LIT, NULL, half - 24);
      }
   }
};


// a dark card with a titled edge, like a section of the 440's front panel
class Card440 : public wxPanel
{
public:
   Card440(wxWindow *parent, const wxString &title, const wxColour &accent) : wxPanel(parent, wxID_ANY), m_title(title), m_accent(accent)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT);
      m_body = new wxBoxSizer(wxVERTICAL);
      wxBoxSizer *outer = new wxBoxSizer(wxVERTICAL); outer->AddSpacer(m_title.IsEmpty() ? 12 : 36); outer->Add(m_body, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 14); SetSizer(outer);
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); paint(dc); });
   }
   wxBoxSizer *body(void) { return m_body; }
private:
   wxString m_title; wxColour m_accent; wxBoxSizer *m_body;
   void paint(wxAutoBufferedPaintDC &dc)
   {
      wxSize s = GetClientSize();
      dc.SetBackground(wxBrush(Theme::PANEL)); dc.Clear();
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc); if(!gc) return;
      gc->SetPen(wxPen(wxColour(0x34, 0x34, 0x3a), 1)); gc->SetBrush(wxBrush(wxColour(0x18, 0x18, 0x1b)));
      gc->DrawRoundedRectangle(0.5, 0.5, s.x - 1, s.y - 1, 6);
      if(!m_title.IsEmpty())
      {
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(m_accent)); gc->DrawRoundedRectangle(0.5, 0.5, s.x - 1, 28, 6); gc->DrawRectangle(0.5, 14, s.x - 1, 14);
         wxFont f(wxFontInfo(13).Bold().Italic()); gc->SetFont(f, wxColour(0xf4, 0xf1, 0xe8));
         gc->DrawText(m_title, 14, 5);
      }
      delete gc;
   }
};

inline wxStaticText *caps(wxWindow *p, const wxString &t, bool muted = true)
{
   wxStaticText *s = new wxStaticText(p, wxID_ANY, t);
   wxFont f = s->GetFont(); f.SetPointSize(f.GetPointSize() - 1); f.SetWeight(wxFONTWEIGHT_BOLD); s->SetFont(f);
   s->SetForegroundColour(muted ? Theme::mutedText() : Theme::LEGEND);
   return s;
}


// the step bar: 1 LOAD SOUNDS > 2 EDIT > 3 SEND OR SAVE. The current step is red, finished steps are marked, the others wait.
class Stepper440 : public wxPanel
{
public:
   std::function<void(int)> onStep;
   Stepper440(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(900, 52)), m_cur(0)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(640, 52)); for(int i = 0; i < 3; i++) { m_done[i] = false; m_on[i] = true; }
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); paint(dc); });
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &e) { int i = at(e.GetPosition()); if(i >= 0 && onStep) onStep(i); });
      Bind(wxEVT_MOTION, [this](wxMouseEvent &e) { int h = at(e.GetPosition()); if(h != m_hover) { m_hover = h; Refresh(); } });
      Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) { m_hover = -1; Refresh(); });
   }
   void set(int cur, bool d0, bool d1, bool d2, bool on1, bool on2) { m_cur = cur; m_done[0] = d0; m_done[1] = d1; m_done[2] = d2; m_on[1] = on1; m_on[2] = on2; Refresh(); }
private:
   int m_cur, m_hover = -1; bool m_done[3], m_on[3];
   wxRect box(int i) const { wxSize s = GetClientSize(); int w = (s.x - 40) / 3; return wxRect(i * (w + 20), 4, w, s.y - 8); }
   int at(wxPoint p) const { for(int i = 0; i < 3; i++) if(box(i).Contains(p)) return i; return -1; }
   void paint(wxAutoBufferedPaintDC &dc)
   {
      dc.SetBackground(wxBrush(Theme::PANEL)); dc.Clear();
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc); if(!gc) return;
      static const char *T[3] = { "LOAD SOUNDS", "EDIT", "SEND OR SAVE" };
      static const char *S[3] = { "where they come from", "shape each sound", "where the kit goes" };
      for(int i = 0; i < 3; i++)
      {
         wxRect r = box(i); bool act = i == m_cur, on = m_on[i], hov = i == m_hover && on;
         gc->SetPen(wxPen(act ? wxColour(0xff, 0x4a, 0x3c) : wxColour(0x44, 0x44, 0x4a), 1));
         gc->SetBrush(wxBrush(act ? RED440 : (hov ? wxColour(0x34, 0x34, 0x38) : wxColour(0x22, 0x22, 0x26))));
         gc->DrawRoundedRectangle(r.x + 0.5, r.y + 0.5, r.width - 1, r.height - 1, 5);
         // number disc
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(act ? wxColour(0xf4, 0xf1, 0xe8) : (m_done[i] ? wxColour(0xf4, 0xf1, 0xe8) : wxColour(0x4a, 0x4a, 0x50))));
         gc->DrawEllipse(r.x + 12, r.y + (r.height - 28) / 2, 28, 28);
         wxFont nf(wxFontInfo(15).Bold().Italic()); gc->SetFont(nf, act ? RED440 : (m_done[i] ? wxColour(0x16, 0x16, 0x18) : wxColour(0xc0, 0xc0, 0xc4)));
         wxString num = m_done[i] && !act ? wxString(wxT("\u2713")) : wxString::Format(wxT("%d"), i + 1); double tw, th; gc->GetTextExtent(num, &tw, &th);
         gc->DrawText(num, r.x + 12 + (28 - tw) / 2, r.y + (r.height - th) / 2);
         wxFont tf(wxFontInfo(14).Bold().Italic()); gc->SetFont(tf, on ? wxColour(0xf4, 0xf1, 0xe8) : wxColour(0x78, 0x78, 0x7e));
         gc->DrawText(wxString::FromUTF8(T[i]), r.x + 52, r.y + 6);
         wxFont sf(wxFontInfo(10)); gc->SetFont(sf, act ? wxColour(0xff, 0xd8, 0xd0) : wxColour(0x8a, 0x8a, 0x92)); gc->DrawText(wxString::FromUTF8(S[i]), r.x + 52, r.y + r.height - 22);
         if(i < 2) { gc->SetPen(wxPen(wxColour(0x66, 0x66, 0x6c), 2)); double x = r.GetRight() + 4, y = r.y + r.height / 2.0; gc->StrokeLine(x, y, x + 12, y); gc->StrokeLine(x + 7, y - 5, x + 13, y); gc->StrokeLine(x + 7, y + 5, x + 13, y); }
      }
      delete gc;
   }
};

#endif
