#ifndef __SCOPEH__
#define __SCOPEH__

#include <wx/wx.h>
#include <wx/graphics.h>

// One look for every graph in the app: black glass with a faint phosphor graticule and a soft green bloom,
// curves drawn as a laser beam (wide halo, bright body, hot core).
namespace Scope
{
   inline wxColour laser() { return wxColour(0x30, 0xff, 0x60); }

   inline void glass(wxGraphicsContext *gc, double x, double y, double w, double h, int hDiv = 4, int vDiv = 16)
   {
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(wxColour(2, 7, 4)));
      gc->DrawRectangle(x, y, w, h);
      gc->SetBrush(gc->CreateRadialGradientBrush(x + w / 2, y + h / 2, x + w / 2, y + h / 2, std::max(w * 0.62, h), wxColour(0x08, 0x30, 0x16, 70), wxColour(0x02, 0x07, 0x04, 0)));
      gc->DrawRectangle(x, y, w, h);
      gc->SetPen(wxPen(wxColour(0x16, 0x52, 0x2c, 70), 1));
      for(int k = 1; k < hDiv; k++) gc->StrokeLine(x, y + h * k / hDiv, x + w, y + h * k / hDiv);
      for(int k = 1; k < vDiv; k++) gc->StrokeLine(x + w * k / vDiv, y, x + w * k / vDiv, y + h);
   }

   inline void beam(wxGraphicsContext *gc, const wxGraphicsPath &path, const wxColour &col, double k = 1.0)
   {
      wxColour hot(std::min(255, col.Red() + 150), std::min(255, col.Green() + 120), std::min(255, col.Blue() + 150));
      struct P { double w; wxColour c; } ps[5] = {
         { 13.0, wxColour(col.Red(), col.Green(), col.Blue(), (unsigned char)(16 * k)) }, { 7.0, wxColour(col.Red(), col.Green(), col.Blue(), (unsigned char)(40 * k)) },
         { 3.6, wxColour(col.Red(), col.Green(), col.Blue(), (unsigned char)(130 * k)) }, { 1.8, wxColour(col.Red(), col.Green(), col.Blue(), (unsigned char)(230 * k)) },
         { 1.0, wxColour(hot.Red(), hot.Green(), hot.Blue(), (unsigned char)(255 * k)) } };
      for(auto &q : ps) { wxPen pn(q.c, std::max(1, (int)(q.w + 0.5))); pn.SetCap(wxCAP_ROUND); pn.SetJoin(wxJOIN_ROUND); gc->SetPen(pn); gc->StrokePath(path); }
   }
}

#endif
