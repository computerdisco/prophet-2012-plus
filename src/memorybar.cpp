#include "memorybar.h"
#include "theme.h"
#include <wx/dcbuffer.h>
#include <wx/graphics.h>

wxBEGIN_EVENT_TABLE(MemoryBar, wxControl)
   EVT_PAINT(MemoryBar::onPaint)
   EVT_ERASE_BACKGROUND(MemoryBar::onErase)
wxEND_EVENT_TABLE()

MemoryBar::MemoryBar(wxWindow *parent, wxWindowID id, int range, const wxPoint &pos, const wxSize &size, long)
   : m_value(0), m_range(range > 0 ? range : 1)
{
   wxControl::Create(parent, id, pos, size, wxBORDER_NONE);
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetInitialSize(size);
}

void MemoryBar::onPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   wxWindow *p = GetParent();
   dc.SetBackground(wxBrush(p ? p->GetBackgroundColour() : Theme::PANEL));
   dc.Clear();
   wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
   if(!gc) return;

   double w = GetClientSize().GetWidth(), h = GetClientSize().GetHeight();
   const double x0 = 1.5, y0 = 1.5, bw = w - 3, bh = h - 3;

   // track
   gc->SetPen(wxPen(wxColour(0x50, 0x50, 0x56), 1));
   gc->SetBrush(wxBrush(wxColour(0x08, 0x08, 0x0a)));
   gc->DrawRoundedRectangle(x0, y0, bw, bh, 4);

   // filled part: gradient is fixed over the full scale, so the colour shows how full the memory is
   double fw = bw * m_value / m_range;
   if(fw > 1)
   {
      wxGraphicsGradientStops stops(wxColour(0, 0, 0), wxColour(0x1f, 0x8f, 0x84));
      stops.Add(wxColour(0x2f, 0x6f, 0xc0), 0.33f);
      stops.Add(wxColour(0x96, 0x2a, 0x78), 0.66f);
      gc->SetBrush(gc->CreateLinearGradientBrush(x0, 0, x0 + bw, 0, stops));
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->PushState();
      wxGraphicsPath clip = gc->CreatePath();
      clip.AddRoundedRectangle(x0, y0, bw, bh, 4);
      gc->Clip(wxRegion(wxRect((int)x0, (int)y0, (int)(fw + 0.5), (int)bh + 1)));
      gc->DrawRoundedRectangle(x0, y0, bw, bh, 4);
      gc->PopState();
   }

   // markers every 10%: thin, evenly spaced, full height of the bar
   gc->SetPen(wxPen(wxColour(0xe4, 0xe4, 0xe6, 0x90), 1));
   for(int i = 1; i < 10; i++)
   {
      double x = (int)(x0 + bw * i / 10.0) + 0.5;
      gc->StrokeLine(x, y0 + 1, x, y0 + bh - 1);
   }
   delete gc;
}
