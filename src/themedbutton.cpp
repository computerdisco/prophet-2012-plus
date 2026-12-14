#include "themedbutton.h"
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/tglbtn.h>

wxBEGIN_EVENT_TABLE(ThemedButton, wxControl)
   EVT_PAINT(ThemedButton::onPaint)
   EVT_ERASE_BACKGROUND(ThemedButton::onErase)
   EVT_LEFT_DOWN(ThemedButton::onMouse)
   EVT_LEFT_UP(ThemedButton::onMouse)
   EVT_LEFT_DCLICK(ThemedButton::onMouse)
   EVT_ENTER_WINDOW(ThemedButton::onMouse)
   EVT_LEAVE_WINDOW(ThemedButton::onLeave)
   EVT_MOUSE_CAPTURE_LOST(ThemedButton::onCaptureLost)
wxEND_EVENT_TABLE()

ThemedButton::ThemedButton(wxWindow *parent, wxWindowID id, const wxString &label, const wxPoint &pos,
                           const wxSize &size, long style, const wxValidator &validator, const wxString &name)
{
   wxControl::Create(parent, id, pos, size, wxBORDER_NONE, validator, name);
   wxControl::SetLabel(label);
   init(false, size);
}

ThemedToggleButton::ThemedToggleButton(wxWindow *parent, wxWindowID id, const wxString &label, const wxPoint &pos,
                                       const wxSize &size, long style, const wxValidator &validator, const wxString &name)
{
   wxControl::Create(parent, id, pos, size, wxBORDER_NONE, validator, name);
   wxControl::SetLabel(label);
   init(true, size);
}

void ThemedButton::init(bool toggle, const wxSize &size)
{
   m_toggle = toggle;
   m_value = m_hover = m_down = m_flash = false;
   m_flash_timer.SetOwner(this);
   Bind(wxEVT_TIMER, [this](wxTimerEvent &) { m_flash = false; Refresh(); });
   m_use_accent = false;
   m_accent = Theme::ACCENT_SLATE;
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   wxFont f(14, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD, false, wxT("Avenir Next Condensed"));
   if(!f.IsOk() || !f.GetFaceName().Contains(wxT("Condensed")))
   {
      f = Theme::baseFont(11, true);
      f.SetStyle(wxFONTSTYLE_ITALIC);
   }
   SetFont(f);
   SetInitialSize(size);
}

wxSize ThemedButton::DoGetBestSize() const
{
   wxClientDC dc(const_cast<ThemedButton*>(this));
   dc.SetFont(GetFont());
   wxSize s = dc.GetTextExtent(GetLabel().Upper());
   return wxSize(s.x + 30, wxMax(s.y + 12, 32));
}

bool ThemedButton::Enable(bool enable)
{
   bool r = wxControl::Enable(enable);
   Refresh();
   return r;
}

void ThemedButton::SetLabel(const wxString &label)
{
   wxControl::SetLabel(label);
   Refresh();
}

void ThemedButton::fire()
{
   m_flash = true;                       // red LED blink after a push (arrow keys)
   m_flash_timer.Start(170, wxTIMER_ONE_SHOT);
   if(m_toggle)
      m_value = !m_value;
   wxCommandEvent evt(m_toggle ? wxEVT_TOGGLEBUTTON : wxEVT_BUTTON, GetId());
   evt.SetEventObject(this);
   evt.SetInt(m_value);
   evt.SetString(GetLabel());
   GetEventHandler()->ProcessEvent(evt);
   Refresh();
}

void ThemedButton::onMouse(wxMouseEvent &e)
{
   if(e.Entering())
      m_hover = true;
   else if(e.LeftDown() || e.LeftDClick())
   {
      if(IsEnabled())
      {
         m_down = true;
         if(!HasCapture()) CaptureMouse();
      }
   }
   else if(e.LeftUp())
   {
      bool inside = wxRect(GetSize()).Contains(e.GetPosition());
      bool was_down = m_down;
      m_down = false;
      if(HasCapture()) ReleaseMouse();
      if(was_down && inside && IsEnabled())
      {
         fire();
         return;
      }
   }
   Refresh();
}

void ThemedButton::onLeave(wxMouseEvent &)
{
   m_hover = false;
   Refresh();
}

void ThemedButton::onPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   wxWindow *p = GetParent();
   dc.SetBackground(wxBrush(p ? p->GetBackgroundColour() : Theme::PANEL));
   dc.Clear();
   wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
   if(!gc) return;

   // Look of the Prophet 2000 front panel overlay: flat keycaps, sharp corners, white italic capitals,
   // a coloured group bar on top of function keys, solid teal numbered keys with a red triangle LED.
   wxRect r(GetSize());
   r.Deflate(m_toggle ? 2 : 4, 1);   // black gutters between keycaps, like the legend overlay
   bool en = IsEnabled();

   wxColour fill, text = Theme::LEGEND;
   if(m_toggle)
      fill = Theme::controlAccent(this);
   else
   {
      // key colours by function: Play dark magenta, Delete grey, Import/Export blue, Generate teal
      wxString l = GetLabel().Lower();
      if(GetName() == wxT("accent-teal")) fill = Theme::accentColour(Theme::ACCENT_TEAL);   // buttons that ask for a teal key
      else if(GetName() == wxT("accent-red")) fill = Theme::accentColour(Theme::ACCENT_RED);   // and the Studio 440 page asks for red
      else if(l == wxT("play"))          fill = wxColour(0x8c, 0x1e, 0x5a);
      else if(l.StartsWith(wxT("map "))) fill = Theme::accentColour(Theme::ACCENT_MAGENTA);   // map buttons are magenta everywhere
      else if(l == wxT("import") || l == wxT("export")) fill = Theme::accentColour(Theme::ACCENT_BLUE);
      else if(l == wxT("generate") || l == wxT("waveform gen")) fill = Theme::accentColour(Theme::ACCENT_TEAL);
      else if(l == wxT("send to prophet")) fill = wxColour(0xd0, 0x8a, 0x2a);   // gold: the one that writes to the hardware
      else if(l == wxT("clear memory")) fill = wxColour(0xb0, 0x2c, 0x2c);   // destructive: red
      else                          fill = Theme::accentColour(Theme::ACCENT_SLATE);   // Delete and everything else
   }
   if(m_down)       fill = fill.ChangeLightness(82);
   else if(m_hover) fill = fill.ChangeLightness(110);
   if(!en)
   {
      fill = wxColour((fill.Red() + 0x15) / 2, (fill.Green() + 0x15) / 2, (fill.Blue() + 0x17) / 2);
      text = wxColour(0x9a, 0x9a, 0xa0);
   }

   double top = 0;
   if(!m_toggle && m_use_accent)
   {
      wxColour bar = Theme::accentColour(m_accent);
      if(!en) bar = bar.ChangeLightness(60);
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(bar));
      gc->DrawRectangle(r.x, r.y, r.width, 4);
      top = 4;
   }
   wxString raw = GetLabel();
   bool left = raw == wxT("<") || raw == wxT("<<"), right = raw == wxT(">") || raw == wxT(">>");
   if(left || right)
   {
      // nudge keys: dark keycap with a thin accent edge, like the Loop Editor's strip buttons
      wxColour edge = Theme::controlAccent(this);
      if(!en) edge = edge.ChangeLightness(50);
      wxColour hi = m_down ? wxColour(0x16, 0x18, 0x1c) : (m_hover ? wxColour(0x3a, 0x40, 0x48) : wxColour(0x2e, 0x32, 0x38));
      wxColour lo = m_down ? wxColour(0x22, 0x26, 0x2c) : wxColour(0x1c, 0x1f, 0x24);
      gc->SetBrush(gc->CreateLinearGradientBrush(r.x, r.y, r.x, r.y + r.height, hi, lo));
      gc->SetPen(wxPen(edge.ChangeLightness(m_hover ? 100 : 75), 1));
      gc->DrawRoundedRectangle(r.x + 0.5, r.y + 0.5, r.width - 1, r.height - 1, 4);
   }
   else
   {
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(fill));
      gc->DrawRectangle(r.x, r.y + top, r.width, r.height - top);
   }
   if(left || right)
   {
      // nudge keys: triangle graphics (like the panel's LED triangles), red while pushed and for a moment after
      int n = raw.length();
      // sized to the key: the triangles always sit inside it with an even margin (single = one wide triangle, double = a tight pair)
      double gap = n > 1 ? 1.5 : 0;
      double th_ = std::min(r.height - 10.0, 14.0);                              // every key's triangles are the same height
      double tw_ = std::min(th_ * 0.72, (r.width - 8.0 - (n - 1) * gap) / n);
      double total = n * tw_ + (n - 1) * gap;
      double x = r.x + (r.width - total) / 2.0, y = r.y + (r.height - th_) / 2.0 + (m_down ? 1 : 0);
      wxColour tri = !en ? wxColour(0x60, 0x60, 0x68) : ((m_down || m_flash) ? Theme::LED_ON : wxColour(0xd8, 0xe4, 0xe4));
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(tri));
      for(int i = 0; i < n; i++)
      {
         wxGraphicsPath p = gc->CreatePath();
         double x0 = x + i * (tw_ + gap);
         if(left) { p.MoveToPoint(x0 + tw_, y); p.AddLineToPoint(x0 + tw_, y + th_); p.AddLineToPoint(x0, y + th_ / 2); }
         else     { p.MoveToPoint(x0, y); p.AddLineToPoint(x0, y + th_); p.AddLineToPoint(x0 + tw_, y + th_ / 2); }
         p.CloseSubpath();
         gc->FillPath(p);
      }
      delete gc;
      return;
   }
   wxString label = GetLabel().Upper();
   gc->SetFont(GetFont(), text);
   double tw, th;
   gc->GetTextExtent(label, &tw, &th);
   double tx = r.x + (r.width - tw) / 2 + (m_toggle ? 5 : 0);
   if(tx < r.x + (m_toggle ? 24 : 2)) tx = r.x + (m_toggle ? 24 : 2);   // keep clear of the LED triangle
   gc->DrawText(label, tx, r.y + top + (r.height - top - th) / 2 + (m_down ? 1 : 0));

   if(m_toggle)
   {
      // red triangle LED, lit when the button is on
      double cx = r.x + 11, cy = r.y + r.height / 2.0;
      wxColour led = !en ? wxColour(0x40, 0x20, 0x22) : (m_value ? Theme::LED_ON : Theme::LED_OFF);
      gc->SetBrush(wxBrush(led));
      wxGraphicsPath tri = gc->CreatePath();
      tri.MoveToPoint(cx, cy - 4);
      tri.AddLineToPoint(cx + 4.5, cy + 3.5);
      tri.AddLineToPoint(cx - 4.5, cy + 3.5);
      tri.CloseSubpath();
      gc->FillPath(tri);
   }
   delete gc;
}
