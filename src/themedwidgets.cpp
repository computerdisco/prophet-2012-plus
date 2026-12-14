#include "themedwidgets.h"
#undef wxCheckBox
#undef wxSlider
#undef wxNotebook
#include "theme.h"
#include <wx/dcbuffer.h>
#include <wx/graphics.h>

static wxFont labelFont()
{
   // body labels use the regular (not condensed) face at a comfortable size: easier to read
   wxFont f(14, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_MEDIUM, false, wxT("Avenir Next"));
   if(!f.IsOk() || !f.GetFaceName().Contains(wxT("Avenir")))
      f = Theme::baseFont(14);
   return f;
}

// ---------------------------------------------------------------------------------------------
// check box: flat square key with a triangle LED (teal when set, dark when clear)
// ---------------------------------------------------------------------------------------------
wxBEGIN_EVENT_TABLE(ThemedCheckBox, wxControl)
   EVT_PAINT(ThemedCheckBox::onPaint)
   EVT_ERASE_BACKGROUND(ThemedCheckBox::onErase)
   EVT_LEFT_DOWN(ThemedCheckBox::onMouse)
   EVT_LEFT_DCLICK(ThemedCheckBox::onMouse)
   EVT_ENTER_WINDOW(ThemedCheckBox::onMouse)
   EVT_LEAVE_WINDOW(ThemedCheckBox::onMouse)
wxEND_EVENT_TABLE()

static const int BOX = 18;

ThemedCheckBox::ThemedCheckBox(wxWindow *parent, wxWindowID id, const wxString &label, const wxPoint &pos,
                               const wxSize &size, long style, const wxValidator &validator, const wxString &name)
   : m_value(false), m_right((style & wxALIGN_RIGHT) != 0), m_hover(false)
{
   wxControl::Create(parent, id, pos, size, wxBORDER_NONE, validator, name);
   wxControl::SetLabel(label);
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetFont(labelFont());
   SetInitialSize(size);
}

wxSize ThemedCheckBox::DoGetBestSize() const
{
   wxClientDC dc(const_cast<ThemedCheckBox*>(this));
   dc.SetFont(GetFont());
   wxSize s = dc.GetTextExtent(GetLabel());
   return wxSize(s.x + 8 + BOX + 4, wxMax(s.y, BOX) + 4);
}

void ThemedCheckBox::onMouse(wxMouseEvent &e)
{
   if(e.Entering()) m_hover = true;
   else if(e.Leaving()) m_hover = false;
   else if((e.LeftDown() || e.LeftDClick()) && IsEnabled())
   {
      m_value = !m_value;
      wxCommandEvent evt(wxEVT_CHECKBOX, GetId());
      evt.SetEventObject(this);
      evt.SetInt(m_value);
      GetEventHandler()->ProcessEvent(evt);
   }
   Refresh();
}

void ThemedCheckBox::onPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   wxWindow *p = GetParent();
   dc.SetBackground(wxBrush(p ? p->GetBackgroundColour() : Theme::PANEL));
   dc.Clear();
   wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
   if(!gc) return;
   bool en = IsEnabled();
   wxSize cs = GetClientSize();

   gc->SetFont(GetFont(), en ? Theme::LEGEND : wxColour(0x80, 0x80, 0x86));
   wxString label = GetLabel();
   double tw, th;
   gc->GetTextExtent(label, &tw, &th);
   double by = (cs.y - BOX) / 2.0;
   double bx, tx;
   if(m_right) { bx = cs.x - BOX - 2; tx = bx - 8 - tw; }
   else        { bx = 2;              tx = bx + BOX + 8; }
   gc->DrawText(label, tx, (cs.y - th) / 2.0);

   wxColour fill = m_value ? Theme::controlAccent(this) : wxColour(0x34, 0x38, 0x40);
   if(m_hover && en) fill = fill.ChangeLightness(115);
   if(!en) fill = wxColour((fill.Red() + 0x15) / 2, (fill.Green() + 0x15) / 2, (fill.Blue() + 0x17) / 2);
   gc->SetPen(*wxTRANSPARENT_PEN);
   gc->SetBrush(wxBrush(fill));
   gc->DrawRectangle(bx, by, BOX, BOX);
   // triangle LED
   gc->SetBrush(wxBrush(!en ? wxColour(0x40, 0x20, 0x22) : (m_value ? Theme::LED_ON : Theme::LED_OFF)));
   wxGraphicsPath tri = gc->CreatePath();
   double cx = bx + BOX / 2.0, cy = by + BOX / 2.0;
   tri.MoveToPoint(cx, cy - 5);
   tri.AddLineToPoint(cx + 5.5, cy + 4.5);
   tri.AddLineToPoint(cx - 5.5, cy + 4.5);
   tri.CloseSubpath();
   gc->FillPath(tri);
   delete gc;
}

// ---------------------------------------------------------------------------------------------
// slider: flat track, teal fill, square keycap thumb, value labels like wxSL_LABELS
// ---------------------------------------------------------------------------------------------
wxBEGIN_EVENT_TABLE(ThemedSlider, wxControl)
   EVT_PAINT(ThemedSlider::onPaint)
   EVT_ERASE_BACKGROUND(ThemedSlider::onErase)
   EVT_LEFT_DOWN(ThemedSlider::onMouse)
   EVT_LEFT_UP(ThemedSlider::onMouse)
   EVT_MOTION(ThemedSlider::onMouse)
   EVT_ENTER_WINDOW(ThemedSlider::onMouse)
   EVT_LEAVE_WINDOW(ThemedSlider::onMouse)
   EVT_MOUSE_CAPTURE_LOST(ThemedSlider::onCaptureLost)
wxEND_EVENT_TABLE()

ThemedSlider::ThemedSlider(wxWindow *parent, wxWindowID id, int value, int minValue, int maxValue, const wxPoint &pos,
                           const wxSize &size, long style, const wxValidator &validator, const wxString &name)
   : m_value(value), m_min(minValue), m_max(maxValue > minValue ? maxValue : minValue + 1), m_style(style),
     m_drag(false), m_hover(false)
{
   wxControl::Create(parent, id, pos, size, wxBORDER_NONE, validator, name);
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetFont(labelFont());
   if(m_value < m_min) m_value = m_min;
   if(m_value > m_max) m_value = m_max;
   SetInitialSize(size);
}

wxSize ThemedSlider::DoGetBestSize() const
{
   return vertical() ? wxSize(56, 130) : wxSize(150, 44);
}

void ThemedSlider::SetValue(int v)
{
   if(v < m_min) v = m_min;
   if(v > m_max) v = m_max;
   m_value = v;
   Refresh();
}

// track rectangle and the position (0..1 along the track, from its start) of the value
void ThemedSlider::geometry(wxRect &track, double &frac) const
{
   wxSize cs = GetClientSize();
   bool inv = (m_style & wxSL_INVERSE) != 0;
   double f = (double)(m_value - m_min) / (m_max - m_min);
   if(vertical())
   {
      track = wxRect(cs.x / 2 - 12, 12, 6, cs.y - 24);                 // thumb centre runs between y = 12 and cs.y - 12
      frac = inv ? 1.0 - f : f;                             // wx: min at the top unless inverted -> max at the top
      // wxSL_INVERSE on a vertical slider puts the maximum at the top
      frac = inv ? 1.0 - f : f;
   }
   else
   {
      track = wxRect(10, 8, cs.x - 20, 6);
      frac = inv ? 1.0 - f : f;                             // inverted: maximum at the left
   }
}

int ThemedSlider::valueAt(const wxPoint &p) const
{
   wxRect tr; double dummy;
   geometry(tr, dummy);
   bool inv = (m_style & wxSL_INVERSE) != 0;
   double f = vertical() ? (double)(p.y - tr.y) / tr.height : (double)(p.x - tr.x) / tr.width;
   if(f < 0) f = 0; if(f > 1) f = 1;
   if(inv) f = 1.0 - f;
   return m_min + (int)(f * (m_max - m_min) + 0.5);
}

void ThemedSlider::sendScroll(wxEventType type)
{
   wxScrollEvent evt(type, GetId(), m_value, vertical() ? wxVERTICAL : wxHORIZONTAL);
   evt.SetEventObject(this);
   GetEventHandler()->ProcessEvent(evt);
}

void ThemedSlider::onMouse(wxMouseEvent &e)
{
   if(e.Entering()) { m_hover = true; Refresh(); return; }
   if(e.Leaving()) { m_hover = false; Refresh(); return; }
   if(!IsEnabled()) return;
   if(e.LeftDown())
   {
      m_drag = true;
      if(!HasCapture()) CaptureMouse();
      int v = valueAt(e.GetPosition());
      if(v != m_value) { m_value = v; Refresh(); sendScroll(wxEVT_SCROLL_THUMBTRACK); }
   }
   else if(e.Dragging() && m_drag)
   {
      int v = valueAt(e.GetPosition());
      if(v != m_value) { m_value = v; Refresh(); sendScroll(wxEVT_SCROLL_THUMBTRACK); }
   }
   else if(e.LeftUp() && m_drag)
   {
      m_drag = false;
      if(HasCapture()) ReleaseMouse();
      Refresh();
      sendScroll(wxEVT_SCROLL_THUMBRELEASE);
      sendScroll(wxEVT_SCROLL_CHANGED);
   }
}

void ThemedSlider::onPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   wxWindow *p = GetParent();
   dc.SetBackground(wxBrush(p ? p->GetBackgroundColour() : Theme::PANEL));
   dc.Clear();
   wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
   if(!gc) return;
   bool en = IsEnabled();
   wxRect tr; double frac;
   geometry(tr, frac);
   bool inv = (m_style & wxSL_INVERSE) != 0;
   bool labels = (m_style & wxSL_LABELS) != 0;
   wxSize cs = GetClientSize();

   // track
   gc->SetPen(*wxTRANSPARENT_PEN);
   gc->SetBrush(wxBrush(wxColour(0x34, 0x38, 0x40)));
   gc->DrawRectangle(tr.x, tr.y, tr.width, tr.height);

   // thumb centre
   double along = vertical() ? tr.y + frac * tr.height : tr.x + frac * tr.width;

   // filled part from the "min" end up to the thumb
   wxColour fillc = en ? Theme::controlAccent(this) : wxColour(0x40, 0x50, 0x50);
   gc->SetBrush(wxBrush(fillc));
   if(vertical())
   {
      double minpos = inv ? tr.y + tr.height : tr.y;      // inverted: min at the bottom
      gc->DrawRectangle(tr.x, wxMin(minpos, along), tr.width, fabs(along - minpos));
   }
   else
   {
      double minpos = inv ? tr.x + tr.width : tr.x;
      gc->DrawRectangle(wxMin(minpos, along), tr.y, fabs(along - minpos), tr.height);
   }

   // thumb: slate keycap, lights red while dragged
   wxColour tc = m_drag ? Theme::LED_ON : (en ? Theme::accentColour(Theme::ACCENT_SLATE) : wxColour(0x58, 0x5c, 0x64));
   if(m_hover && !m_drag && en) tc = tc.ChangeLightness(112);
   gc->SetBrush(wxBrush(tc));
   if(vertical())
      gc->DrawRectangle(tr.x + tr.width / 2.0 - 10, along - 5, 20, 10);
   else
      gc->DrawRectangle(along - 5, tr.y + tr.height / 2.0 - 10, 10, 20);

   if(labels)
   {
      wxColour lc = en ? wxColour(0xc8, 0xc8, 0xcc) : wxColour(0x80, 0x80, 0x86);
      gc->SetFont(wxFont(12, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_MEDIUM, false, GetFont().GetFaceName()), lc);
      wxString smin = wxString::Format(wxT("%d"), m_min), smax = wxString::Format(wxT("%d"), m_max), sval = wxString::Format(wxT("%d"), m_value);
      double tw, th;
      if(vertical())
      {
         double lx = tr.x + tr.width + 14;
         double ytop = tr.y, ybot = tr.y + tr.height;
         gc->GetTextExtent(smax, &tw, &th);
         gc->DrawText(inv ? smax : smin, lx, ytop - th / 2);
         gc->DrawText(inv ? smin : smax, lx, ybot - th / 2);
         gc->GetTextExtent(sval, &tw, &th);
         if(fabs(along - ytop) > th + 2 && fabs(along - ybot) > th + 2)
            gc->DrawText(sval, lx, along - th / 2);
      }
      else
      {
         double ly = tr.y + tr.height + 12;
         gc->GetTextExtent(smin, &tw, &th);
         gc->DrawText(inv ? smax : smin, tr.x, ly);
         gc->GetTextExtent(inv ? smin : smax, &tw, &th);
         gc->DrawText(inv ? smin : smax, tr.x + tr.width - tw, ly);
         gc->GetTextExtent(sval, &tw, &th);
         double vx = along - tw / 2;
         if(vx < tr.x) vx = tr.x; if(vx + tw > tr.x + tr.width) vx = tr.x + tr.width - tw;
         gc->DrawText(sval, vx, ly);
      }
   }
   delete gc;
}

// ---------------------------------------------------------------------------------------------
// notebook with flat square tabs
// ---------------------------------------------------------------------------------------------
wxBEGIN_EVENT_TABLE(ThemedNotebook, wxControl)
   EVT_PAINT(ThemedNotebook::onPaint)
   EVT_SIZE(ThemedNotebook::onSize)
   EVT_ERASE_BACKGROUND(ThemedNotebook::onErase)
   EVT_LEFT_DOWN(ThemedNotebook::onMouse)
   EVT_MOTION(ThemedNotebook::onMouse)
   EVT_LEAVE_WINDOW(ThemedNotebook::onMouse)
wxEND_EVENT_TABLE()

static const int TAB_H = 28, TAB_GAP = 4, TAB_PAD = 22, STRIP_H = TAB_H + 8, RAIL_H = 26, STEP_GAP = 20, CHIP_W = 128, EXTRA_GAP = 22;

ThemedNotebook::ThemedNotebook(wxWindow *parent, wxWindowID id, const wxPoint &pos, const wxSize &size, long, const wxString &name)
   : m_sel(-1), m_hover(-1)
{
   wxControl::Create(parent, id, pos, size, wxBORDER_NONE, wxDefaultValidator, name);
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetFont(labelFont());
   SetInitialSize(size);
   m_pulse_timer.SetOwner(this);
   Bind(wxEVT_TIMER, &ThemedNotebook::onPulse, this);
}

void ThemedNotebook::SetPagePulse(size_t n, bool on)
{
   if(n >= m_pages.size()) return;
   m_pages[n].pulse = on;
   bool any = false; for(auto &p : m_pages) any = any || p.pulse;
   if(any && !m_pulse_timer.IsRunning()) m_pulse_timer.Start(50);
   if(!any) m_pulse_timer.Stop();
   Refresh(false);
}

bool ThemedNotebook::AddPage(wxWindow *page, const wxString &text, bool select, int)
{
   Page p; p.page = page; p.text = text;
   m_pages.push_back(p);
   page->Hide();
   if(m_sel < 0 || select)
      doSelect(m_pages.size() - 1, false);
   layoutPages();
   Refresh();
   return true;
}

bool ThemedNotebook::SetPageText(size_t n, const wxString &text)
{
   if(n >= m_pages.size()) return false;
   m_pages[n].text = text;
   Refresh();
   return true;
}

int ThemedNotebook::SetSelection(size_t n) { return doSelect(n, true); }
int ThemedNotebook::ChangeSelection(size_t n) { return doSelect(n, false); }

int ThemedNotebook::doSelect(size_t n, bool fire)
{
   int old = m_sel;
   if(n >= m_pages.size() || (int)n == m_sel) return old;
   m_sel = (int)n;
   for(size_t i = 0; i < m_pages.size(); i++)
      m_pages[i].page->Show(i == n);
   layoutPages();
   Refresh();
   if(fire)
   {
      wxNotebookEvent evt(wxEVT_NOTEBOOK_PAGE_CHANGED, GetId(), m_sel, old);
      evt.SetEventObject(this);
      GetEventHandler()->ProcessEvent(evt);
   }
   return old;
}

int ThemedNotebook::stripH() const { return STRIP_H + (m_flow.empty() ? 0 : RAIL_H); }

void ThemedNotebook::SetWorkflow(const std::vector<int> &stepOfPage, const std::function<void()> &transfer)
{
   m_flow = stepOfPage; m_transfer = transfer; layoutPages(); Refresh();
}

void ThemedNotebook::SetPageVisible(size_t n, bool visible)
{
   if(n >= m_pages.size() || m_pages[n].visible == visible) return;
   m_pages[n].visible = visible;
   if(!visible) { m_pages[n].page->Hide(); if((int)n == m_sel) { for(size_t i = 0; i < m_pages.size(); i++) if(m_pages[i].visible) { doSelect(i, true); break; } } }
   layoutPages(); Refresh();
}

void ThemedNotebook::layoutPages()
{
   wxSize cs = GetClientSize(); int sh = stripH();
   for(size_t i = 0; i < m_pages.size(); i++)
      m_pages[i].page->SetSize(0, sh, cs.x, cs.y - sh > 0 ? cs.y - sh : 0);
}

void ThemedNotebook::geometry(std::vector<wxRect> &r, wxRect rail[4], int &divX) const
{
   wxClientDC dc(const_cast<ThemedNotebook*>(this));
   dc.SetFont(GetFont());
   const bool flow = !m_flow.empty(); const int y0 = 3 + (flow ? RAIL_H : 0);
   std::vector<int> w(m_pages.size(), 0), gapBefore(m_pages.size(), 0);
   int total = 0, prevStep = -1, last = -1; bool seenExtra = false;
   for(size_t i = 0; i < m_pages.size(); i++)
   {
      if(!m_pages[i].visible) continue;
      wxString t = m_pages[i].text; t.Trim().Trim(false);
      w[i] = dc.GetTextExtent(t.Upper()).x + 2 * TAB_PAD;
      int step = flow && i < m_flow.size() ? m_flow[i] : 1;
      int gap = last < 0 ? 0 : TAB_GAP;
      if(flow && last >= 0 && step != prevStep) gap = step == 0 ? CHIP_W + 2 * EXTRA_GAP : STEP_GAP;       // a new step, or the extra machine after the Transfer chip
      if(flow && step == 0) seenExtra = true;
      gapBefore[i] = gap; total += w[i] + gap; prevStep = step; last = (int)i;
   }
   if(flow && !seenExtra) total += CHIP_W + EXTRA_GAP;                                                       // the Transfer chip still needs its place
   int x = (GetClientSize().x - total) / 2; if(x < 4) x = 4;
   r.assign(m_pages.size(), wxRect());
   divX = -1; int endOfFlow = x; bool placedChip = false;
   for(size_t i = 0; i < m_pages.size(); i++)
   {
      if(!m_pages[i].visible) continue;
      int step = flow && i < m_flow.size() ? m_flow[i] : 1;
      if(flow && step == 0 && !placedChip) { endOfFlow = x; }
      x += gapBefore[i]; r[i] = wxRect(x, y0, w[i], TAB_H); x += w[i];
      if(flow && step != 0) endOfFlow = x;
   }
   for(int k = 0; k < 4; k++) rail[k] = wxRect();
   if(flow)
   {
      for(int s = 1; s <= 3; s++)
      {
         int lo = 1 << 30, hi = -1;
         for(size_t i = 0; i < m_pages.size(); i++) if(m_pages[i].visible && i < m_flow.size() && m_flow[i] == s) { lo = std::min(lo, r[i].x); hi = std::max(hi, r[i].GetRight() + 1); }
         if(hi > 0) rail[s - 1] = wxRect(lo, 3, hi - lo, RAIL_H - 6);
      }
      rail[3] = wxRect(endOfFlow + STEP_GAP, 3, CHIP_W - 2, RAIL_H - 6);
      divX = endOfFlow + STEP_GAP + CHIP_W + EXTRA_GAP / 2;
   }
}

void ThemedNotebook::tabRects(std::vector<wxRect> &r) const { wxRect rail[4]; int dx; geometry(r, rail, dx); }

void ThemedNotebook::onMouse(wxMouseEvent &e)
{
   std::vector<wxRect> r; wxRect rail[4]; int divX;
   geometry(r, rail, divX);
   int h = -1, hr = -1;
   for(size_t i = 0; i < r.size(); i++)
      if(!e.Leaving() && !r[i].IsEmpty() && r[i].Contains(e.GetPosition())) h = (int)i;
   for(int k = 0; k < 4; k++) if(!e.Leaving() && !rail[k].IsEmpty() && rail[k].Contains(e.GetPosition())) hr = k;
   if(e.LeftDown() && h >= 0)
      SetSelection((size_t)h);
   if(e.LeftDown() && hr >= 0)
   {
      if(hr == 3) { if(m_transfer) m_transfer(); }
      else for(size_t i = 0; i < m_pages.size(); i++) if(m_pages[i].visible && i < m_flow.size() && m_flow[i] == hr + 1) { SetSelection(i); break; }      // a step chip: its first tab
   }
   if(h != m_hover || hr != m_hoverRail) { m_hover = h; m_hoverRail = hr; Refresh(); }
}

void ThemedNotebook::onPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   wxWindow *p = GetParent();
   dc.SetBackground(wxBrush(p ? p->GetBackgroundColour() : Theme::PANEL));
   dc.Clear();
   wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
   if(!gc) return;
   wxSize cs = GetClientSize();

   std::vector<wxRect> r; wxRect rail[4]; int divX;
   geometry(r, rail, divX);
   static const Theme::Accent acc[5] = { Theme::ACCENT_TEAL, Theme::ACCENT_BLUE, Theme::ACCENT_MAGENTA, Theme::ACCENT_BLUE, Theme::ACCENT_GOLD };
   wxFont f(15, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD, false, wxT("Avenir Next Condensed"));
   if(!f.IsOk() || !f.GetFaceName().Contains(wxT("Condensed"))) f = Theme::baseFont(12, true);

   const bool oneColour = GetName() == wxT("accent-teal"), redStrip = GetName() == wxT("accent-red");        // a sub-page strip (Sounds) stays teal: magenta is for Maps, blue for Presets; the Studio 440 strips are red
   const bool mainStrip = m_pages.size() == 6 && GetName().Trim() == wxT("Prophet2012");                       // the main tabs: the sixth, Studio 440, is red
   auto accOf = [&](size_t i) { return redStrip ? Theme::ACCENT_RED : oneColour ? Theme::ACCENT_TEAL : (mainStrip && i == 5) ? Theme::ACCENT_RED : acc[i % 5]; };
   const bool flowOn = !m_flow.empty();
   for(size_t i = 0; i < r.size(); i++)
   {
      if(r[i].IsEmpty()) continue;                                                                          // a hidden tab
      bool sel = (int)i == m_sel, hov = (int)i == m_hover;
      const bool extra = flowOn && i < m_flow.size() && m_flow[i] == 0;                                     // the extra machine: quieter than the Prophet's own tabs
      wxColour accent = Theme::accentColour(accOf(i));
      wxColour fill = sel ? Theme::accentColour(Theme::ACCENT_SLATE) : (extra ? wxColour(0x27, 0x2a, 0x30) : wxColour(0x34, 0x38, 0x40));
      if(hov && !sel) fill = fill.ChangeLightness(120);
      double pulse = 0;
      if(m_pages[i].pulse)
      {
         // a slow, dark-red breathing glow: about one breath every three seconds
         pulse = Theme::reduceMotion() ? 0.6 : 0.5 + 0.5 * sin((double)(wxGetLocalTimeMillis() % 100000).ToLong() * 0.0021);
         wxColour blood(0x8c, 0x10, 0x18);
         fill = wxColour((int)(fill.Red() + (blood.Red() - fill.Red()) * (0.25 + 0.65 * pulse)), (int)(fill.Green() + (blood.Green() - fill.Green()) * (0.25 + 0.65 * pulse)), (int)(fill.Blue() + (blood.Blue() - fill.Blue()) * (0.25 + 0.65 * pulse)));
         accent = wxColour(0xe0, 0x20, 0x28);
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(gc->CreateRadialGradientBrush(r[i].x + r[i].width / 2.0, r[i].y + r[i].height / 2.0, r[i].x + r[i].width / 2.0, r[i].y + r[i].height / 2.0, r[i].width * 0.75, wxColour(0xff, 0x20, 0x20, (unsigned char)(40 + 90 * pulse)), wxColour(0xff, 0x20, 0x20, 0)));
         gc->DrawRectangle(r[i].x - 14, r[i].y - 3, r[i].width + 28, r[i].height + 10);
      }
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(fill));
      gc->DrawRectangle(r[i].x, r[i].y, r[i].width, r[i].height);
      if(m_pages[i].pulse && !sel) { gc->SetBrush(wxBrush(wxColour(0xe0, 0x20, 0x28))); gc->DrawRectangle(r[i].x, r[i].y, r[i].width, 4); }
      if(sel)
      {
         gc->SetBrush(wxBrush(accent));
         gc->DrawRectangle(r[i].x, r[i].y, r[i].width, 4);    // group bar on the selected tab
      }
      wxString t = m_pages[i].text; t.Trim().Trim(false);
      t = t.Upper();
      gc->SetFont(f, m_pages[i].pulse ? wxColour((int)(0xd8 + 0x27 * pulse), (int)(0x70 - 0x30 * (1 - pulse)), (int)(0x68 - 0x30 * (1 - pulse))) : (sel ? Theme::LEGEND : (extra ? wxColour(0x86, 0x8a, 0x92) : wxColour(0xb4, 0xb8, 0xc0))));
      double tw, th;
      gc->GetTextExtent(t, &tw, &th);
      gc->DrawText(t, r[i].x + (r[i].width - tw) / 2, r[i].y + 2 + (r[i].height - 2 - th) / 2);
   }
   if(flowOn)
   {
      // the workflow bar: 1 Get sounds, 2 Shape, 3 Arrange, 4 Transfer, each over its own tabs; the current step is lit
      static const wxChar *names[4] = { wxT("1   GET SOUNDS"), wxT("2   SHAPE"), wxT("3   ARRANGE"), wxT("4   TRANSFER") };
      int curStep = (m_sel >= 0 && (size_t)m_sel < m_flow.size()) ? m_flow[(size_t)m_sel] : 0;
      wxFont sf = Theme::baseFont(11, true);
      for(int k = 0; k < 4; k++)
      {
         if(rail[k].IsEmpty()) continue;
         bool cur = curStep == k + 1, hov = m_hoverRail == k, past = curStep > 0 && k + 1 < curStep;
         wxColour fill = cur ? Theme::accentColour(accOf((size_t)m_sel)) : (hov ? wxColour(0x44, 0x49, 0x52) : (past ? wxColour(0x3a, 0x3f, 0x47) : wxColour(0x2a, 0x2d, 0x33)));
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(fill)); gc->DrawRoundedRectangle(rail[k].x, rail[k].y, rail[k].width, rail[k].height, 3);
         gc->SetFont(sf, cur ? wxColour(0x10, 0x12, 0x16) : wxColour(0xc4, 0xc8, 0xd0));
         double tw, th; gc->GetTextExtent(names[k], &tw, &th);
         gc->DrawText(names[k], rail[k].x + (rail[k].width - tw) / 2, rail[k].y + (rail[k].height - th) / 2);
         if(k < 3 && !rail[k + 1].IsEmpty())                                                              // the arrow into the next step
         {
            double ax = rail[k].GetRight() + 1 + (rail[k + 1].x - rail[k].GetRight() - 1) / 2.0, ay = rail[k].y + rail[k].height / 2.0;
            wxGraphicsPath ar = gc->CreatePath(); ar.MoveToPoint(ax - 3, ay - 5); ar.AddLineToPoint(ax + 3, ay); ar.AddLineToPoint(ax - 3, ay + 5);
            gc->SetPen(wxPen(wxColour(0x8a, 0x8e, 0x96), 2)); gc->StrokePath(ar);
         }
      }
      if(divX > 0)                                                                                           // a dashed line sets the extra machine apart
      {
         wxPen dash(wxColour(0x58, 0x5c, 0x64), 1, wxPENSTYLE_SHORT_DASH); gc->SetPen(dash);
         gc->StrokeLine(divX, 4, divX, STRIP_H + RAIL_H - 6);
      }
   }
   // thin rule under the tabs, in the colour of the selected tab
   if(m_sel >= 0)
   {
      gc->SetBrush(wxBrush(Theme::accentColour(accOf((size_t)m_sel))));
      gc->DrawRectangle(0, stripH() - 3, cs.x, 2);
   }
   delete gc;
}


#undef wxSpinCtrl
#undef wxChoice
// ---------------------------------------------------------------- ThemedSpin
#include "theme.h"
#include "dotmatrix.h"
#include <wx/graphics.h>
#include <wx/dcbuffer.h>
#include <wx/timer.h>

wxIMPLEMENT_CLASS(ThemedSpin, wxSpinCtrl);

class SpinKeys : public wxControl
{
public:
   SpinKeys(wxWindow *parent, ThemedSpin *spin) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(18, 30), wxBORDER_NONE), m_spin(spin), m_hot(0), m_down(0), m_timer(this)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT);
      Bind(wxEVT_PAINT, &SpinKeys::onPaint, this);
      Bind(wxEVT_LEFT_DOWN, &SpinKeys::onDown, this);
      Bind(wxEVT_LEFT_DCLICK, &SpinKeys::onDown, this);
      Bind(wxEVT_LEFT_UP, [this](wxMouseEvent &) { release(); });
      Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent &) { m_down = 0; m_timer.Stop(); Refresh(false); });
      Bind(wxEVT_MOTION, [this](wxMouseEvent &e) { int h = half(e.GetPosition()); if(h != m_hot) { m_hot = h; Refresh(false); } });
      Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) { m_hot = 0; Refresh(false); });
      Bind(wxEVT_ERASE_BACKGROUND, [](wxEraseEvent &) {});
      Bind(wxEVT_TIMER, [this](wxTimerEvent &) { if(m_down) { m_spin->step(m_down); m_timer.Start(70); } });
   }
   bool AcceptsFocus() const wxOVERRIDE { return false; }
private:
   ThemedSpin *m_spin; int m_hot, m_down; wxTimer m_timer;
   int half(const wxPoint &p) const { return p.y < GetClientSize().y / 2 ? 1 : -1; }
   void onDown(wxMouseEvent &e)
   {
      if(!m_spin->IsEnabled()) return;
      m_down = half(e.GetPosition()); m_spin->step(m_down); Refresh(false);
      if(!HasCapture()) CaptureMouse();
      m_timer.Start(420);
   }
   void release() { m_down = 0; m_timer.Stop(); if(HasCapture()) ReleaseMouse(); Refresh(false); }
   void onPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      dc.SetBackground(wxBrush(Theme::PANEL)); dc.Clear();
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      double W = GetClientSize().x, H = GetClientSize().y, kh = H / 2.0;
      bool en = m_spin->IsEnabled();
      wxColour edge = Theme::controlAccent(m_spin); if(!en) edge = edge.ChangeLightness(50);
      for(int k = 0; k < 2; k++)
      {
         int dir = k == 0 ? 1 : -1;
         double y = k * kh;
         bool pressed = m_down == dir, hot = m_hot == dir && en;
         wxColour hi = pressed ? wxColour(0x16, 0x18, 0x1c) : (hot ? wxColour(0x3a, 0x40, 0x48) : wxColour(0x2e, 0x32, 0x38));
         wxColour lo = pressed ? wxColour(0x22, 0x26, 0x2c) : wxColour(0x1c, 0x1f, 0x24);
         gc->SetBrush(gc->CreateLinearGradientBrush(0, y, 0, y + kh, hi, lo));
         gc->SetPen(wxPen(edge.ChangeLightness(hot ? 100 : 75), 1));
         gc->DrawRoundedRectangle(1.5, y + 1.5, W - 3, kh - 3, 3);
         double cx = W / 2, cy = y + kh / 2 + (pressed ? 0.5 : 0), tw = 4.2, th = 3.2;
         wxGraphicsPath p = gc->CreatePath();
         if(dir > 0) { p.MoveToPoint(cx - tw, cy + th / 2); p.AddLineToPoint(cx + tw, cy + th / 2); p.AddLineToPoint(cx, cy - th); }
         else        { p.MoveToPoint(cx - tw, cy - th / 2); p.AddLineToPoint(cx + tw, cy - th / 2); p.AddLineToPoint(cx, cy + th); }
         p.CloseSubpath();
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(wxBrush(!en ? wxColour(0x60, 0x60, 0x68) : (pressed ? Theme::LED_ON : wxColour(0xd8, 0xe4, 0xe4))));
         gc->FillPath(p);
      }
      delete gc;
   }
};

ThemedSpin::ThemedSpin(wxWindow *parent, wxWindowID id, const wxString &value, const wxPoint &pos, const wxSize &size, long style, int min, int max, int initial, const wxString &name) :
   wxSpinCtrl(parent, id, value, pos, size, style, min, max, initial, name), m_keys(NULL)
{
   m_keys = new SpinKeys(parent, this);
   Bind(wxEVT_SIZE, [this](wxSizeEvent &e) { place(); e.Skip(); });
   Bind(wxEVT_MOVE, [this](wxMoveEvent &e) { place(); e.Skip(); });
   Bind(wxEVT_DESTROY, [this](wxWindowDestroyEvent &e) { if(e.GetEventObject() == this && m_keys) { SpinKeys *k = m_keys; m_keys = NULL; k->Destroy(); } e.Skip(); });
   CallAfter([this]() { place(); });
}

void ThemedSpin::place()
{
   if(!m_keys) return;
   if(m_keys->GetParent() != GetParent()) m_keys->Reparent(GetParent());   // follows the spin box when it is moved into a card
   for(wxWindowList::compatibility_iterator n = GetChildren().GetFirst(); n; n = n->GetNext())   // the native stepper is a child wxSpinButton: hide it
      if(wxDynamicCast(n->GetData(), wxSpinButton) && n->GetData()->IsShown()) n->GetData()->Hide();
   wxRect r = GetRect();
   m_keys->SetSize(r.GetRight() - 17, r.y, 18, std::max(20, r.height));
   m_keys->Show(IsShown());
   m_keys->Raise(); m_keys->Refresh();
   if(getenv("P2K_SPINDBG")) fprintf(stderr, "spin %d,%d %dx%d shown=%d keys shown=%d\n", r.x, r.y, r.width, r.height, (int)IsShown(), (int)m_keys->IsShown());
}

bool ThemedSpin::Show(bool show) { bool r = wxSpinCtrl::Show(show); if(m_keys) m_keys->Show(show); return r; }
bool ThemedSpin::Enable(bool enable) { bool r = wxSpinCtrl::Enable(enable); if(m_keys) m_keys->Refresh(false); return r; }

void ThemedSpin::step(int dir)
{
   int v = GetValue() + dir;
   if(v < GetMin() || v > GetMax()) return;
   SetValue(v);
   wxSpinEvent ev(wxEVT_SPINCTRL, GetId());
   ev.SetEventObject(this); ev.SetInt(v);
   ProcessWindowEvent(ev);
}

// ---------------------------------------------------------------- ThemedChoice
ThemedChoice::ThemedChoice(wxWindow *parent, wxWindowID id, const wxPoint &pos, const wxSize &size, int n, const wxString choices[], long style, const wxValidator &validator, const wxString &name) :
   wxChoice(parent, id, pos, size, n, choices, style, validator, name) { skin(); }
ThemedChoice::ThemedChoice(wxWindow *parent, wxWindowID id, const wxPoint &pos, const wxSize &size, const wxArrayString &choices, long style, const wxValidator &validator, const wxString &name) :
   wxChoice(parent, id, pos, size, choices, style, validator, name) { skin(); }
void ThemedChoice::skin() { Theme::skinChoice(this, Theme::controlAccent(this)); CallAfter([this]() { Theme::skinChoice(this, Theme::controlAccent(this)); }); }   // again once it has its parent's page colour


// ---------------------------------------------------------------- the dot-matrix face over a number box
class OledOverlay : public wxPanel
{
public:
   OledOverlay(wxWindow *target, bool editable) : wxPanel(target->GetParent(), wxID_ANY, wxDefaultPosition, wxSize(10, 10)), m_t(target), m_editable(editable), m_editing(false), m_timer(this)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT);
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); paint(dc); });
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &) { if(m_editable && m_t->IsEnabled()) { m_editing = true; Hide(); m_t->SetFocus(); if(wxSpinCtrl *s = wxDynamicCast(m_t, wxSpinCtrl)) s->SetSelection(-1, -1); } });
      Bind(wxEVT_TIMER, [this](wxTimerEvent &) { sync(); });
      m_timer.Start(120);
      m_t->Bind(wxEVT_DESTROY, [this](wxWindowDestroyEvent &e) { if(e.GetEventObject() == m_t) { m_timer.Stop(); m_t = NULL; CallAfter([this]() { Destroy(); }); } e.Skip(); });
      sync();
   }
private:
   wxWindow *m_t; bool m_editable, m_editing; wxTimer m_timer; wxString m_text; bool m_enabled = true;
   wxString read() const
   {
      if(wxSpinCtrl *s = wxDynamicCast(m_t, wxSpinCtrl)) return wxString::Format(wxT("%d"), s->GetValue());
      if(wxTextCtrl *tc = wxDynamicCast(m_t, wxTextCtrl)) return tc->GetValue();
      return m_t->GetLabel();
   }
   void sync()
   {
      if(!m_t) return;
      if(!m_t->IsShownOnScreen()) return;                                      // on a hidden page: nothing to keep in step
      bool changed = false;
      if(GetParent() != m_t->GetParent()) { Reparent(m_t->GetParent()); changed = true; }
      bool focused = false;
      if(m_editing) { wxWindow *f = wxWindow::FindFocus(); focused = f && (f == m_t || m_t->IsDescendant(f)); if(!focused) m_editing = false; }
      wxRect r = m_t->GetRect(); if(m_editable) r.width -= 20;                 // leave the stepper keys
      r.Deflate(1, 1);
      if(GetRect() != r) { SetSize(r); changed = true; }
      bool show = m_t->IsShown() && !m_editing && r.width > 20;
      if(IsShown() != show) { Show(show); changed = true; }
      wxString t = read(); bool en = m_t->IsEnabled();
      if(t != m_text || en != m_enabled) { m_text = t; m_enabled = en; Refresh(false); }
      if(show && changed) Raise();                                             // raising every tick made the window rebuild its layers eight times a second
   }
   void paint(wxAutoBufferedPaintDC &dc)
   {
      wxSize s = GetClientSize();
      dc.SetBrush(wxBrush(wxColour(0, 0, 0))); dc.SetPen(wxPen(wxColour(0x4a, 0x4a, 0x50), 1)); dc.DrawRoundedRectangle(0, 0, s.x, s.y, 3);
      int pitch = s.y >= 28 ? 3 : 2; wxString t = DotMatrix::ascii(m_text);
      int w = (int)t.length() * DotMatrix::advance(pitch) - pitch;
      DotMatrix::text(dc, t, std::max(5, s.x - w - 8), (s.y - DotMatrix::height(pitch) + pitch) / 2, pitch, m_enabled ? OLED_LIT : OLED_DIM, m_enabled ? &OLED_OFF : NULL);
   }
};

namespace Theme
{
   void oled(wxWindow *control)
   {
      if(!control) return;
      bool spin = wxDynamicCast(control, wxSpinCtrl) != NULL;
      new OledOverlay(control, spin);
   }
}
