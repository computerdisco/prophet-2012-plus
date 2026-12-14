#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/clipbrd.h>
#include <math.h>
#include <algorithm>
#include <vector>
#include "stopwatch.h"
#include <list>
#include <map>
using namespace std;
#include "proph2000.h"
#include "theme.h"
#include "hexpanel.h"

namespace
{
   typedef wxGraphicsContext GC;
   const wxColour BLOOD(0x9a, 0x12, 0x1c), BLOOD_HI(0xe0, 0x30, 0x30), BLOOD_D(0x3a, 0x06, 0x0a), GOLDC(0xc8, 0x9a, 0x48), GOLD_HI(0xf0, 0xd0, 0x80), BONE(0xe8, 0xdc, 0xc0), ASH(0x7a, 0x70, 0x68);

   wxFont gothic(double pt, bool bold = false)   { wxFont f(wxFontInfo(pt).FaceName(wxT("Luminari"))); if(!f.IsOk()) f = Theme::baseFont((int)pt, true); return f; }
   wxFont engraved(double pt, bool bold = true)  { wxFont f(wxFontInfo(pt).FaceName(wxT("Copperplate")).Bold(bold)); if(!f.IsOk()) f = Theme::baseFont((int)pt, bold); return f; }
   wxFont script(double pt)                      { wxFont f(wxFontInfo(pt).FaceName(wxT("Apple Chancery"))); if(!f.IsOk()) f = Theme::baseFont((int)pt); return f; }
   wxFont mono(double pt)                        { wxFont f(wxFontInfo(pt).FaceName(wxT("Courier New")).Bold()); if(!f.IsOk()) f = Theme::baseFont((int)pt, true); return f; }

   void fill(GC *gc, wxGraphicsPath &p, const wxGraphicsBrush &b) { gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(b); gc->FillPath(p); }
   void fill(GC *gc, wxGraphicsPath &p, const wxBrush &b) { gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(b); gc->FillPath(p); }

   // a thorny flourish: a curl with spikes, drawn from (x,y) outwards in direction dir (+1 right / -1 left)
   void flourish(GC *gc, double x, double y, double dir, double len)
   {
      gc->SetBrush(*wxTRANSPARENT_BRUSH);
      gc->SetPen(wxPen(GOLDC, 1.4));
      wxGraphicsPath p = gc->CreatePath();
      p.MoveToPoint(x, y);
      p.AddCurveToPoint(x + dir * len * 0.35, y - 9, x + dir * len * 0.65, y + 9, x + dir * len, y - 2);
      p.AddCurveToPoint(x + dir * (len + 8), y - 8, x + dir * (len + 15), y - 1, x + dir * (len + 9), y + 4);
      gc->StrokePath(p);
      for(int i = 1; i <= 4; i++)                                      // thorns
      {
         double tx = x + dir * len * i / 5.0, ty = y + ((i & 1) ? 4.0 : -4.0) * sin(i * 1.3 + 1);
         wxGraphicsPath t = gc->CreatePath(); t.MoveToPoint(tx, ty); t.AddLineToPoint(tx + dir * 4, ty + ((i & 1) ? 7 : -7)); t.AddLineToPoint(tx + dir * 1, ty + ((i & 1) ? 1 : -1)); t.CloseSubpath();
         fill(gc, t, wxBrush(BLOOD));
      }
      wxGraphicsPath d = gc->CreatePath(); d.MoveToPoint(x - dir * 4, y); d.AddLineToPoint(x, y - 3.5); d.AddLineToPoint(x + dir * 4, y); d.AddLineToPoint(x, y + 3.5); d.CloseSubpath();
      fill(gc, d, wxBrush(GOLDC));
   }

   // pointed-arch corner bracket
   void corner(GC *gc, double x, double y, double sx, double sy)
   {
      gc->PushState(); gc->Translate(x, y); gc->Scale(sx, sy);
      gc->SetBrush(*wxTRANSPARENT_BRUSH);
      gc->SetPen(wxPen(GOLDC, 2));
      wxGraphicsPath p = gc->CreatePath(); p.MoveToPoint(0, 46); p.AddLineToPoint(0, 12); p.AddQuadCurveToPoint(0, 0, 12, 0); p.AddLineToPoint(46, 0); gc->StrokePath(p);
      gc->SetPen(wxPen(BLOOD, 1.2));
      wxGraphicsPath q = gc->CreatePath(); q.MoveToPoint(7, 40); q.AddLineToPoint(7, 16); q.AddQuadCurveToPoint(7, 7, 16, 7); q.AddLineToPoint(40, 7); gc->StrokePath(q);
      wxGraphicsPath s = gc->CreatePath(); s.MoveToPoint(0, 0); s.AddLineToPoint(15, 15); s.AddLineToPoint(0, 4); s.AddLineToPoint(4, 0); s.CloseSubpath();
      fill(gc, s, wxBrush(GOLDC));
      wxGraphicsPath sp = gc->CreatePath(); sp.MoveToPoint(46, 0); sp.AddLineToPoint(58, 3); sp.AddLineToPoint(46, 6); sp.CloseSubpath(); fill(gc, sp, wxBrush(BLOOD));
      wxGraphicsPath sp2 = gc->CreatePath(); sp2.MoveToPoint(0, 46); sp2.AddLineToPoint(3, 58); sp2.AddLineToPoint(6, 46); sp2.CloseSubpath(); fill(gc, sp2, wxBrush(BLOOD));
      gc->PopState();
   }

   // the hex sigil: a hexagon around a hexagram, with a flickering eye of light
   void sigil(GC *gc, double cx, double cy, double r, double t)
   {
      gc->SetBrush(*wxTRANSPARENT_BRUSH);
      gc->SetPen(wxPen(BLOOD, 1.6));
      wxGraphicsPath hx = gc->CreatePath();
      for(int i = 0; i < 6; i++) { double a = M_PI / 6 + i * M_PI / 3; double px = cx + cos(a) * r, py = cy + sin(a) * r; if(i == 0) hx.MoveToPoint(px, py); else hx.AddLineToPoint(px, py); }
      hx.CloseSubpath(); gc->StrokePath(hx);
      gc->SetPen(wxPen(GOLDC, 1.1));
      for(int tri = 0; tri < 2; tri++)
      {
         wxGraphicsPath p = gc->CreatePath();
         for(int i = 0; i < 3; i++) { double a = -M_PI / 2 + tri * M_PI / 3 + i * 2 * M_PI / 3; double px = cx + cos(a) * r * 0.86, py = cy + sin(a) * r * 0.86; if(i == 0) p.MoveToPoint(px, py); else p.AddLineToPoint(px, py); }
         p.CloseSubpath(); gc->StrokePath(p);
      }
      double glow = 0.55 + 0.25 * sin(t * 1.3) + 0.1 * sin(t * 3.1);
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(gc->CreateRadialGradientBrush(cx, cy, cx, cy, r * 0.5, wxColour(0xff, 0x40, 0x30, (unsigned char)(210 * glow)), wxColour(0xff, 0x40, 0x30, 0)));
      gc->DrawEllipse(cx - r * 0.5, cy - r * 0.5, r, r);
      gc->SetBrush(wxBrush(wxColour(0xff, 0xd0, 0x80)));
      gc->DrawEllipse(cx - 2, cy - 2, 4, 4);
   }


   // a tongue of flame rising from (x, base): three nested layers, swaying
   void flame(GC *gc, double x, double base, double h, double w, double sway)
   {
      static const wxColour L[3] = { wxColour(0xb8, 0x20, 0x30), wxColour(0xff, 0x6a, 0x30), wxColour(0xff, 0xd0, 0x70) };
      for(int k = 0; k < 3; k++)
      {
         double hh = h * (1.0 - 0.28 * k), ww = w * (1.0 - 0.3 * k), sx = sway * (1.0 - 0.2 * k);
         wxGraphicsPath p = gc->CreatePath();
         p.MoveToPoint(x - ww, base);
         p.AddCurveToPoint(x - ww * 1.1, base - hh * 0.45, x - ww * 0.5 + sx * 0.5, base - hh * 0.75, x + sx, base - hh);
         p.AddCurveToPoint(x + ww * 0.5 + sx * 0.5, base - hh * 0.7, x + ww * 1.1, base - hh * 0.4, x + ww, base);
         p.CloseSubpath();
         fill(gc, p, wxBrush(L[k]));
      }
   }

   // the pyre: flames along the foot of the page, tallest in the corners, with a few embers floating up
   void pyre(GC *gc, double W, double H, double t)
   {
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(gc->CreateLinearGradientBrush(0, H - 150, 0, H, wxColour(0xff, 0x40, 0x20, 0), wxColour(0xff, 0x40, 0x20, 110)));
      gc->DrawRectangle(0, H - 150, W, 150);
      for(double x = 6; x < W; x += 9)
      {
         double edge = std::min(x, W - x);
         double prof = 16 + 92 * exp(-(edge / 120.0) * (edge / 120.0));                   // a high pyre at both ends, low embers between
         double n = 0.55 + 0.45 * sin(x * 0.173 + t * 4.1) * sin(x * 0.071 - t * 2.3 + 1.0);
         double h = prof * std::max(0.25, n) * (0.8 + 0.2 * sin(x * 0.9 + t * 7.0));
         flame(gc, x, H - 8, h, 7.5 + 0.04 * h, sin(t * 3.0 + x * 0.05) * (2 + h * 0.06));
      }
      for(int i = 0; i < 26; i++)                                                        // embers
      {
         double ph = fmod(t * (0.35 + 0.07 * (i % 5)) + i * 0.137, 1.0);
         double ex = fmod(i * 97.0 + 31.0, W);
         double edge = std::min(ex, W - ex);
         double reach = 40 + 160 * exp(-(edge / 160.0) * (edge / 160.0));
         double ey = H - 12 - ph * reach, wob = sin(ph * 9.0 + i) * 8;
         gc->SetBrush(wxBrush(wxColour(0xff, (int)(0xd0 - 0x90 * ph), (int)(0x70 - 0x60 * ph), (unsigned char)(255 * (1 - ph)))));
         gc->DrawRectangle(ex + wob, ey, 2.4, 2.4);
      }
   }

   // hot wax that slowly runs down, gathers into a bead, and falls (a still picture just freezes it mid-run)
   void drip(GC *gc, double x, double y0, double len, double t, double phase, double w)
   {
      double u = fmod(t * 0.20 + phase, 1.0);
      double run = u < 0.72 ? len * (0.25 + 0.75 * u / 0.72) : len;                     // the streak lengthens, then stays
      gc->SetPen(*wxTRANSPARENT_PEN);
      wxColour wax(0xff, 0xf2, 0xc8);
      gc->SetBrush(wxBrush(wax));
      wxGraphicsPath st = gc->CreatePath(); st.AddRoundedRectangle(x - w / 2, y0, w, run, w / 2); gc->FillPath(st);
      double by = y0 + run;                                                               // the bead at the end
      if(u < 0.72) { gc->DrawEllipse(x - w * 0.95, by - w * 0.6, w * 1.9, w * 1.9); }
      else
      {
         double f = (u - 0.72) / 0.28, fall = len * 1.1 * f * f;                         // it drops, faster and faster, and fades
         int a = (int)(255 * (1.0 - f));
         gc->SetBrush(wxBrush(wxColour(wax.Red(), wax.Green(), wax.Blue(), a)));
         gc->DrawEllipse(x - w * 0.8, by + fall - w * 0.6, w * 1.6, w * 2.0);
      }
   }

   // a candle with melted wax and a living flame; dish adds a small brass holder
   void candle(GC *gc, double x, double yb, double h, double w, double t, double ph, bool dish)
   {
      double fl = 0.85 + 0.15 * sin(t * 9.0 + ph) + 0.08 * sin(t * 17.0 + ph * 2.0);
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(gc->CreateRadialGradientBrush(x, yb - h - 6, x, yb - h - 6, 78 * fl, wxColour(0xff, 0xb0, 0x50, 80), wxColour(0xff, 0xb0, 0x50, 0)));
      gc->DrawEllipse(x - 78 * fl, yb - h - 6 - 78 * fl, 156 * fl, 156 * fl);
      if(dish)
      {
         wxGraphicsPath d = gc->CreatePath(); d.AddEllipse(x - w * 1.5, yb - 2.5, w * 3.0, 6);
         fill(gc, d, gc->CreateLinearGradientBrush(x - w, yb, x + w, yb + 5, wxColour(0xf0, 0xc8, 0x58), wxColour(0x7a, 0x52, 0x14)));
         gc->SetPen(wxPen(wxColour(0x6a, 0x4a, 0x14), 2)); wxGraphicsPath st = gc->CreatePath(); st.MoveToPoint(x, yb + 3); st.AddLineToPoint(x, yb + 9); gc->StrokePath(st);
      }
      wxGraphicsPath b = gc->CreatePath(); b.AddRectangle(x - w / 2, yb - h, w, h);
      fill(gc, b, gc->CreateLinearGradientBrush(x - w / 2, 0, x + w / 2, 0, wxColour(0xa8, 0x90, 0x60), wxColour(0xff, 0xf2, 0xcc)));
      gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0x5a, 0x44, 0x24, 160), 1)); gc->StrokePath(b);
      gc->SetPen(*wxTRANSPARENT_PEN);
      for(int k = 0; k < 2; k++)                                                               // wax runs down the side
      {
         double dx = x + (k ? w * 0.22 : -w * 0.3), dh = h * (k ? 0.30 : 0.46);
         wxGraphicsPath dr = gc->CreatePath(); dr.AddRoundedRectangle(dx - 1.3, yb - h, 2.6, dh, 1.3);
         fill(gc, dr, wxBrush(wxColour(0xff, 0xf6, 0xd8)));
      }
      drip(gc, x - w * 0.3, yb - h, h * 0.8, t, ph * 0.37, 2.4);
      drip(gc, x + w * 0.22, yb - h + 1, h * 0.6, t, ph * 0.37 + 0.5, 2.0);
      wxGraphicsPath pool = gc->CreatePath(); pool.AddEllipse(x - w / 2, yb - h - 1.6, w, 3.2); fill(gc, pool, wxBrush(wxColour(0xff, 0xf8, 0xe0)));
      gc->SetPen(wxPen(wxColour(0x20, 0x14, 0x0a), 1.2)); wxGraphicsPath wk = gc->CreatePath(); wk.MoveToPoint(x, yb - h - 1); wk.AddLineToPoint(x + 0.5, yb - h - 4.5); gc->StrokePath(wk);
      flame(gc, x, yb - h - 3, 15 * fl, 3.8, sin(t * 6.0 + ph) * 1.6);
   }

   // a three-quarter skull in the grimdark manner: yellowed bone, a gunmetal cybernetic jaw with rivets and vents,
   // a brass cog on the brow and small red glints that pulse in the sockets. facing +1 looks right, -1 looks left.
   void skull(GC *gc, double cx, double cy, double s, double t, double phase, int facing)
   {
      gc->PushState(); gc->Translate(cx, cy); gc->Scale(s * facing, s);
      auto P = [&]() { return gc->CreatePath(); };
      const wxColour BR1(0xf0, 0xc8, 0x58), BR2(0x8a, 0x5a, 0x18), GM1(0x7a, 0x74, 0x8c), GM2(0x24, 0x1c, 0x32);

      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(wxColour(0, 0, 0, 95)));
      gc->DrawEllipse(-26, 34, 56, 11);

      // the cranium and upper face, turned three quarters
      wxGraphicsPath sk = P();
      sk.MoveToPoint(-26, -12);
      sk.AddCurveToPoint(-26, -30, -8, -38, 6, -35); sk.AddCurveToPoint(20, -32, 27, -20, 26, -9);
      sk.AddLineToPoint(28, -4);
      sk.AddCurveToPoint(27, 0, 26, 4, 23, 8); sk.AddCurveToPoint(23, 12, 22, 15, 20, 18);
      sk.AddLineToPoint(6, 20);
      sk.AddCurveToPoint(0, 22, -8, 22, -16, 16); sk.AddCurveToPoint(-24, 8, -27, -2, -26, -12); sk.CloseSubpath();
      fill(gc, sk, gc->CreateRadialGradientBrush(10, -20, 10, -20, 46, wxColour(0xff, 0xec, 0x98), wxColour(0x6a, 0x4a, 0x1a)));
      gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0x2a, 0x1a, 0x0c), 1.4)); gc->StrokePath(sk);

      // sutures, temple hollow and ear hole
      gc->SetPen(wxPen(wxColour(0x3a, 0x28, 0x14, 190), 1.1));
      wxGraphicsPath su1 = P(); su1.MoveToPoint(-13, -31); su1.AddQuadCurveToPoint(-8, -20, -15, -7); gc->StrokePath(su1);
      wxGraphicsPath su2 = P(); su2.MoveToPoint(3, -34); su2.AddQuadCurveToPoint(9, -24, 4, -13); gc->StrokePath(su2);
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(wxColour(0x1c, 0x10, 0x08))); gc->DrawEllipse(-13, 0, 6, 7);
      gc->SetBrush(wxBrush(wxColour(0x6a, 0x48, 0x20, 110))); gc->DrawEllipse(-22, -10, 14, 16);

      // brow ridge and cheekbone
      gc->SetBrush(*wxTRANSPARENT_BRUSH);
      gc->SetPen(wxPen(wxColour(0x7a, 0x58, 0x28, 170), 2.4)); wxGraphicsPath br = P(); br.MoveToPoint(4, -15); br.AddQuadCurveToPoint(16, -20, 27, -13); gc->StrokePath(br);
      gc->SetPen(wxPen(wxColour(0xff, 0xf2, 0xa8, 120), 1.3)); wxGraphicsPath hl = P(); hl.MoveToPoint(2, -28); hl.AddQuadCurveToPoint(14, -33, 22, -24); gc->StrokePath(hl);
      gc->SetPen(wxPen(wxColour(0x6a, 0x4a, 0x20, 140), 1.6)); wxGraphicsPath ck = P(); ck.MoveToPoint(-2, 6); ck.AddQuadCurveToPoint(10, 12, 20, 7); gc->StrokePath(ck);

      // sockets: the near one wide, the far one foreshortened on the edge of the face. dark, with pulsing red glints.
      double g1 = 0.5 + 0.5 * sin(t * 2.6 + phase), g2 = 0.5 + 0.5 * sin(t * 3.4 + phase * 1.7 + 1.0);
      wxGraphicsPath rim1 = P(); rim1.AddEllipse(4, -18, 20, 20); fill(gc, rim1, wxBrush(wxColour(0x66, 0x44, 0x1a)));
      wxGraphicsPath o1 = P(); o1.AddEllipse(5.5, -16, 17, 17.5); fill(gc, o1, gc->CreateRadialGradientBrush(14, -7, 14, -7, 10, wxColour(0x14, 0x06, 0x06), wxColour(0x04, 0x00, 0x00)));
      wxGraphicsPath o2 = P(); o2.AddEllipse(24, -17, 6, 15); fill(gc, o2, wxBrush(wxColour(0x06, 0x00, 0x00)));
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(gc->CreateRadialGradientBrush(13, -6, 13, -6, 7, wxColour(0xc0, 0x10, 0x10, (unsigned char)(26 + 40 * g1)), wxColour(0xc0, 0x10, 0x10, 0)));
      gc->DrawEllipse(6, -13, 14, 14);
      gc->SetBrush(wxBrush(wxColour(0xff, 0x28, 0x18, (unsigned char)(90 + 165 * g1)))); gc->DrawEllipse(11, -9.4, 2.4 + 0.8 * g1, 2.4 + 0.8 * g1);
      gc->SetBrush(wxBrush(wxColour(0xff, 0x40, 0x28, (unsigned char)(60 + 190 * g2)))); gc->DrawEllipse(15.4, -5.2, 2.0 + 0.8 * g2, 2.0 + 0.8 * g2);
      gc->SetBrush(wxBrush(wxColour(0xff, 0xc4, 0xa0, (unsigned char)(80 + 175 * g1)))); gc->DrawEllipse(11.6, -8.8, 1.0, 1.0);
      gc->SetBrush(wxBrush(wxColour(0xff, 0x30, 0x20, (unsigned char)(70 + 170 * g2)))); gc->DrawEllipse(26.4, -11, 1.5, 1.5);

      // nasal cavity
      wxGraphicsPath ns = P(); ns.MoveToPoint(24, -1); ns.AddCurveToPoint(29, 3, 29, 10, 24.5, 10.5); ns.AddCurveToPoint(21.5, 9, 21.5, 3, 24, -1); ns.CloseSubpath();
      fill(gc, ns, wxBrush(wxColour(0x0c, 0x02, 0x02)));

      // upper teeth along the jaw line
      gc->SetBrush(wxBrush(wxColour(0x26, 0x18, 0x0c))); wxGraphicsPath gum = P(); gum.MoveToPoint(21, 13); gum.AddLineToPoint(6, 16); gum.AddLineToPoint(6, 23); gum.AddLineToPoint(21, 21); gum.CloseSubpath(); gc->FillPath(gum);
      for(int i = 0; i < 5; i++)
      {
         double tx = 18.5 - i * 3.1, ty = 14.2 + i * 0.6, w = 2.6 - i * 0.18;
         wxGraphicsPath tt = P(); tt.AddRoundedRectangle(tx, ty, w, 7.5, 0.9);
         fill(gc, tt, gc->CreateLinearGradientBrush(0, ty, 0, ty + 7.5, wxColour(0xff, 0xee, 0xa4), wxColour(0xc4, 0xa0, 0x54)));
      }

      // the cybernetic jaw: gunmetal plates, brass trim, rivets, vents and a row of lower teeth
      wxGraphicsPath jaw = P();
      jaw.MoveToPoint(-13, 8); jaw.AddLineToPoint(-7, 20); jaw.AddLineToPoint(3, 30); jaw.AddCurveToPoint(8, 38, 19, 40, 24, 35); jaw.AddLineToPoint(23, 23); jaw.AddLineToPoint(8, 21);
      jaw.AddLineToPoint(-5, 15); jaw.CloseSubpath();
      fill(gc, jaw, gc->CreateLinearGradientBrush(-13, 8, 24, 40, GM1, GM2));
      gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0x0c, 0x08, 0x14), 1.4)); gc->StrokePath(jaw);
      gc->SetPen(wxPen(BR1, 1.8)); wxGraphicsPath trim = P(); trim.MoveToPoint(3, 30); trim.AddCurveToPoint(8, 38, 19, 40, 24, 35); gc->StrokePath(trim);
      gc->SetPen(wxPen(wxColour(0x08, 0x04, 0x10), 1.6));
      for(int i = 0; i < 3; i++) { wxGraphicsPath v = P(); v.MoveToPoint(-2 + i * 4.5, 19 + i * 3.4); v.AddLineToPoint(5 + i * 4.5, 24 + i * 2.4); gc->StrokePath(v); }
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(BR1));
      gc->DrawEllipse(-9, 11, 3, 3); gc->DrawEllipse(14, 30, 3, 3); gc->DrawEllipse(18.5, 26, 2.6, 2.6);
      for(int i = 0; i < 4; i++)                                                                // lower teeth, set into the plate
      {
         wxGraphicsPath tt = P(); tt.AddRoundedRectangle(19 - i * 3.2, 22.4 + i * 0.5, 2.5, 4.4, 0.8);
         fill(gc, tt, gc->CreateLinearGradientBrush(0, 22, 0, 27, wxColour(0xf4, 0xe0, 0x94), wxColour(0xb0, 0x8c, 0x48)));
      }

      // a brass cog on the brow: the sign of the Machine
      {
         double gx = 9, gy = -27, R = 5.6;
         wxGraphicsPath cog = P();
         for(int i = 0; i < 16; i++)
         {
            double a = i * M_PI / 8, r = (i & 1) ? R - 1.6 : R + 0.9;
            double px = gx + cos(a) * r, py = gy + sin(a) * r;
            if(i == 0) cog.MoveToPoint(px, py); else cog.AddLineToPoint(px, py);
         }
         cog.CloseSubpath();
         fill(gc, cog, gc->CreateLinearGradientBrush(gx - R, gy - R, gx + R, gy + R, BR1, BR2));
         gc->SetBrush(wxBrush(wxColour(0x1c, 0x10, 0x08))); gc->DrawEllipse(gx - 2, gy - 2, 4, 4);
         gc->SetPen(wxPen(wxColour(0x2a, 0x1a, 0x0c), 1)); gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->StrokePath(cog);
      }
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(wxColour(0x3a, 0x28, 0x14, 150)));
      for(int i = 0; i < 8; i++) gc->DrawEllipse(-18 + fmod(i * 8.3, 28), -26 + fmod(i * 5.7, 20), 1.5, 1.2);   // pitting in the bone
      // a candle burning down on the crown, wax running over the bone
      gc->SetBrush(wxBrush(wxColour(0xff, 0xf4, 0xd0)));
      for(int k = 0; k < 3; k++) { wxGraphicsPath dr = P(); dr.AddRoundedRectangle(-4 + k * 5.5, -37, 2.6, 7 + k * 3.5 * (k & 1 ? 1 : 0.4) + 2, 1.3); gc->FillPath(dr); }
      wxGraphicsPath wp = P(); wp.AddEllipse(-8, -39, 17, 6); gc->FillPath(wp);
      candle(gc, 0.5, -36, 17, 7.5, t, phase + 0.7, false);
      // wax running down over the brow and face, as slow thin runs with beads that fall
      drip(gc, -5.0, -33, 20, t, phase * 0.31, 2.6);
      drip(gc, -0.5, -32, 15, t, phase * 0.31 + 0.33, 2.2);
      drip(gc,  4.5, -32, 24, t, phase * 0.31 + 0.62, 2.8);
      drip(gc,  9.0, -33, 12, t, phase * 0.31 + 0.85, 2.0);
      gc->PopState();
   }

   struct Item { const wxChar *name; const wxChar *whisper; int kind; };         // kind: 0 memory, 1 sustain, 2 release
   const Item ITEMS[8] = {
      { wxT("Begin Address"),       wxT("where the slot opens"),       0 },
      { wxT("Start Address"),       wxT("the first breath"),           0 },
      { wxT("End Address"),         wxT("the last breath"),            0 },
      { wxT("Finish Address"),      wxT("where the slot is sealed"),   0 },
      { wxT("Sustain Loop Start"),  wxT("the circle begins"),          1 },
      { wxT("Sustain Loop End"),    wxT("the circle closes"),          1 },
      { wxT("Release Loop Start"),  wxT("the fading begins"),          2 },
      { wxT("Release Loop End"),    wxT("the fading closes"),          2 },
   };
}

// ====================================================================== HEX
static const int HX_W = 1084, ROW_W = 440, ROW_H = 48, GAP = 12;

HexPanel::HexPanel(wxWindow *parent, Proph2000 *proph, uint8_t sound) :
   wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE), m_proph(proph), m_sound(sound), m_hover(-1), m_flash(-1), m_timer(this)
{
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetMinSize(wxSize(HX_W, 440));
   SetToolTip(wxT("Click a value to copy it to the clipboard."));
   Bind(wxEVT_PAINT, &HexPanel::OnPaint, this);
   Bind(wxEVT_MOTION, &HexPanel::OnMotion, this);
   Bind(wxEVT_LEAVE_WINDOW, &HexPanel::OnLeave, this);
   Bind(wxEVT_LEFT_DOWN, &HexPanel::OnLeftDown, this);
   Bind(wxEVT_TIMER, &HexPanel::OnTimer, this);
   m_timer.Start(70);                      // flame and candle flicker
}

uint32_t HexPanel::address(int i) const
{
   const sound_param_ts &s = m_proph->m_sound_param_as[m_sound];
   const uint8_t *a = NULL;
   switch(i)
   {
      case 0: a = s.val_s.begin_addr; break;
      case 1: a = s.val_s.start_point; break;
      case 2: a = s.val_s.end_point; break;
      case 3: a = s.val_s.finish_addr; break;
      case 4: a = s.val_s.sustain_loop_start; break;
      case 5: a = s.val_s.sustain_loop_end; break;
      case 6: a = s.val_s.release_loop_start; break;
      default: a = s.val_s.release_loop_end; break;
   }
   return (uint32_t)a[2] | ((uint32_t)a[1] << 8) | ((uint32_t)a[0] << 16);
}

wxRect HexPanel::rowRect(int i) const
{
   int w = GetClientSize().GetWidth();
   int colx = (w - (2 * ROW_W + 40)) / 2;
   int col = i / 4, row = i % 4;
   return wxRect(colx + col * (ROW_W + 40), 128 + row * (ROW_H + GAP), ROW_W, ROW_H);
}

int HexPanel::hit(const wxPoint &p) const
{
   for(int i = 0; i < 8; i++) if(rowRect(i).Contains(p)) return i;
   return -1;
}

void HexPanel::OnMotion(wxMouseEvent &e)
{
   int h = hit(e.GetPosition());
   if(h != m_hover) { m_hover = h; SetCursor(h >= 0 ? wxCursor(wxCURSOR_HAND) : wxNullCursor); Refresh(false); }
}
void HexPanel::OnLeave(wxMouseEvent &) { if(m_hover != -1) { m_hover = -1; Refresh(false); } }
void HexPanel::OnLeftDown(wxMouseEvent &e)
{
   int h = hit(e.GetPosition());
   if(h < 0) return;
   if(wxTheClipboard->Open())
   {
      wxTheClipboard->SetData(new wxTextDataObject(wxString::Format(wxT("0x%06x"), address(h))));
      wxTheClipboard->Close();
      m_flash = h; Refresh(false);
   }
}
void HexPanel::OnTimer(wxTimerEvent &)
{
   static int n = 0; n++;
   if(m_flash >= 0 && (n % 8) == 0) m_flash = -1;
   if(IsShownOnScreen() && (!Theme::reduceMotion() || m_flash >= 0 || (n % 10) == 0)) Refresh(false);
}

// The page is composed twice: once without text into a small bitmap that is reduced to a fixed gothic palette with
// an ordered dither and scaled up with hard edges (the 16-bit look), then once with only the text, crisp on top.
void HexPanel::paintPage(wxGraphicsContext *gc, bool text, double W, double H, double tt)
{
   auto txt = [&](const wxFont &f, const wxColour &c, const wxString &str, double x, double y) {
      if(!text) return;
      gc->SetFont(f, wxColour(0x0a, 0x02, 0x04)); gc->DrawText(str, x + 1, y + 1);       // hard shadow, like the old text boxes
      gc->SetFont(f, c); gc->DrawText(str, x, y);
   };
   auto extent = [&](const wxFont &f, const wxString &str, double &tw, double &th) { gc->SetFont(f, *wxWHITE); gc->GetTextExtent(str, &tw, &th); };

   if(!text)
   {
      // page: near-black with a blood-red bloom behind the title
      wxGraphicsPath bg = gc->CreatePath(); bg.AddRectangle(0, 0, W, H);
      fill(gc, bg, gc->CreateLinearGradientBrush(0, 0, 0, H, wxColour(0x14, 0x0a, 0x0e), wxColour(0x06, 0x04, 0x06)));
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(gc->CreateRadialGradientBrush(W / 2, 62, W / 2, 62, 330, wxColour(0x90, 0x14, 0x1c, 110), wxColour(0x90, 0x14, 0x1c, 0)));
      gc->DrawRectangle(0, 0, W, 300);
      pyre(gc, W, H, tt);
      {  // candles on little brass dishes down both margins
         static const double ys[3] = { 128, 202, 276 }, hs[3] = { 28, 38, 24 };
         for(int i = 0; i < 3; i++)
         {
            candle(gc, 33, ys[i] + 12, hs[i], 8, tt, i * 1.3, true);
            candle(gc, W - 33, ys[i] + 12, hs[(i + 1) % 3], 8, tt, i * 1.3 + 2.1, true);
         }
      }
      // frame
      gc->SetBrush(*wxTRANSPARENT_BRUSH);
      gc->SetPen(wxPen(wxColour(0x5a, 0x42, 0x26), 2)); gc->DrawRectangle(14, 10, W - 28, H - 20);
      corner(gc, 14, 10, 1, 1); corner(gc, W - 14, 10, -1, 1); corner(gc, 14, H - 10, 1, -1); corner(gc, W - 14, H - 10, -1, -1);
   }

   // title
   {
      double tw, th; extent(gothic(52), wxT("HEX"), tw, th);
      double tx = (W - tw) / 2, ty = 18;
      if(!text)
      {
         // the glyphs drawn dark here so the art layer carries a blood-red echo under the crisp letters
         gc->SetFont(gothic(52), wxColour(0x7a, 0x0c, 0x16)); gc->DrawText(wxT("HEX"), tx + 3, ty + 4);
         sigil(gc, tx - 52, ty + th / 2 + 2, 26, tt);
         sigil(gc, tx + tw + 52, ty + th / 2 + 2, 26, tt + 1.7);
         flourish(gc, tx - 90, ty + th / 2 + 2, -1, 130);
         flourish(gc, tx + tw + 90, ty + th / 2 + 2, 1, 130);
      }
      txt(gothic(52), BLOOD_HI, wxT("HEX"), tx, ty);
      wxString sub = wxT("Here lie the raw addresses of this sound. Meddle at thine own peril.");
      double sw, sh; extent(script(15), sub, sw, sh);
      txt(script(15), wxColour(0xb4, 0xa8, 0x9a), sub, (W - sw) / 2, ty + 66);
   }

   // the eight entries
   for(int i = 0; i < 8; i++)
   {
      wxRect r = rowRect(i);
      bool hot = (i == m_hover), flash = (i == m_flash);
      wxColour edge = ITEMS[i].kind == 0 ? wxColour(0xe0, 0x30, 0x30) : (ITEMS[i].kind == 1 ? wxColour(0xf0, 0xc0, 0x30) : wxColour(0x3c, 0xd0, 0x6a));
      if(!text)
      {
         wxGraphicsPath p = gc->CreatePath();
         p.MoveToPoint(r.x + 14, r.y); p.AddLineToPoint(r.GetRight() - 14, r.y); p.AddLineToPoint(r.GetRight(), r.y + r.height / 2.0);
         p.AddLineToPoint(r.GetRight() - 14, r.GetBottom()); p.AddLineToPoint(r.x + 14, r.GetBottom()); p.AddLineToPoint(r.x, r.y + r.height / 2.0); p.CloseSubpath();
         fill(gc, p, gc->CreateLinearGradientBrush(r.x, r.y, r.x, r.GetBottom(), hot ? wxColour(0x4a, 0x14, 0x1a) : wxColour(0x2c, 0x0e, 0x12), wxColour(0x10, 0x06, 0x08)));
         gc->SetBrush(*wxTRANSPARENT_BRUSH);
         gc->SetPen(wxPen(hot ? GOLD_HI : GOLDC, hot ? 3 : 2)); gc->StrokePath(p);
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(edge));
         wxGraphicsPath gem = gc->CreatePath(); gem.MoveToPoint(r.x + 15, r.y + r.height / 2.0 - 7); gem.AddLineToPoint(r.x + 22, r.y + r.height / 2.0); gem.AddLineToPoint(r.x + 15, r.y + r.height / 2.0 + 7); gem.AddLineToPoint(r.x + 8, r.y + r.height / 2.0); gem.CloseSubpath(); gc->FillPath(gem);
      }
      uint32_t a = address(i);
      wxString hex = wxString::Format(wxT("0x%06x"), a);
      txt(gothic(19), BONE, ITEMS[i].name, r.x + 32, r.y + 3);
      txt(script(13), wxColour(0xb4, 0xa8, 0x9a), ITEMS[i].whisper, r.x + 33, r.y + 28);
      double tw, th; extent(mono(20), hex, tw, th);
      txt(mono(20), flash ? wxColour(0xff, 0xff, 0xff) : GOLD_HI, hex, r.GetRight() - 26 - tw, r.y + 4);
      wxString dec = flash ? wxString(wxT("COPIED")) : wxString::Format(wxT("%u"), a);
      double dw, dh; extent(engraved(12), dec, dw, dh);
      txt(engraved(12), wxColour(0xb4, 0xa8, 0x9a), dec, r.GetRight() - 26 - dw, r.y + 29);
   }

   if(!text)                                    // two guardians at the foot of the page
   {
      skull(gc, 50, H - 86, 1.0, tt, 0.0, 1);
      skull(gc, W - 50, H - 86, 1.0, tt, 1.9, -1);
   }

   // the rune ruler: where each address lies inside the slot
   {
      double x0 = rowRect(0).x, x1 = rowRect(4).GetRight(), y = 128 + 4 * (ROW_H + GAP) + 46;
      uint32_t lo = address(0), hi = address(3);
      if(hi <= lo) hi = lo + 1;
      if(!text)
      {
         wxGraphicsPath rib = gc->CreatePath(); rib.AddRoundedRectangle(x0, y, x1 - x0, 12, 3);
         fill(gc, rib, gc->CreateLinearGradientBrush(x0, y, x1, y, wxColour(0x38, 0x0a, 0x10), wxColour(0x6c, 0x14, 0x1a)));
         gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(GOLDC, 2)); gc->StrokePath(rib);
         for(int k = 0; k <= 32; k++)
         {
            double tx = x0 + (x1 - x0) * k / 32.0;
            gc->SetPen(wxPen(wxColour(0x8a, 0x68, 0x34), 2)); wxGraphicsPath t = gc->CreatePath(); t.MoveToPoint(tx, y + 12); t.AddLineToPoint(tx, y + (k % 4 == 0 ? 21 : 16)); gc->StrokePath(t);
         }
      }
      static const char *tag[8] = { "BEGIN", "START", "END", "FINISH", "SUS IN", "SUS OUT", "REL IN", "REL OUT" };
      struct Group { uint32_t addr; wxString text; int kind; };
      std::vector<Group> groups;
      for(int i = 0; i < 8; i++)
      {
         uint32_t a = address(i);
         bool merged = false;
         for(auto &g : groups) if(g.addr == a) { g.text += wxT(" · ") + wxString::FromUTF8(tag[i]); merged = true; break; }
         if(!merged) groups.push_back({ a, wxString::FromUTF8(tag[i]), ITEMS[i].kind });
      }
      std::sort(groups.begin(), groups.end(), [](const Group &p, const Group &q) { return p.addr < q.addr; });
      for(size_t k = 0; k < groups.size(); k++)
      {
         const Group &g = groups[k];
         double f = ((double)g.addr - lo) / (double)(hi - lo);
         if(f < 0 || f > 1) continue;
         double mx = x0 + (x1 - x0) * f;
         int tier = (int)(k % 3);
         wxColour c = g.kind == 0 ? wxColour(0xe0, 0x30, 0x30) : (g.kind == 1 ? wxColour(0xf0, 0xc0, 0x30) : wxColour(0x3c, 0xd0, 0x6a));
         if(!text) { gc->SetPen(wxPen(c, 3)); wxGraphicsPath m = gc->CreatePath(); m.MoveToPoint(mx, y - 6 - tier * 13); m.AddLineToPoint(mx, y + 12); gc->StrokePath(m); }
         double tw, th; extent(engraved(12), g.text, tw, th);
         double lx = f < 0.5 ? mx + 5 : mx - tw - 5;
         txt(engraved(12), c, g.text, std::max(x0, std::min(x1 - tw, lx)), y - 19 - tier * 14);
      }
      wxString len = wxString::Format(wxT("%u words are bound within this slot."), (unsigned)(address(3) - address(0) + 1));
      double tw, th; extent(script(14), len, tw, th);
      txt(script(14), wxColour(0xb4, 0xa8, 0x9a), len, (x0 + x1 - tw) / 2, y + 28);
   }
}

void HexPanel::OnPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   GC *gc = GC::Create(dc);
   if(!gc) return;
   wxSize sz = GetClientSize();
   double W = sz.GetWidth(), H = sz.GetHeight();
   static double tt = 0; if(!Theme::reduceMotion()) tt += 0.07;
   const int PXS = 2;

   // art layer: low resolution, fixed gothic palette, ordered dither
   wxBitmap lo((int)(W / PXS), (int)(H / PXS), 24);
   {
      wxMemoryDC mdc(lo);
      GC *pg = GC::Create(mdc);
      if(pg)
      {
         pg->SetAntialiasMode(wxANTIALIAS_NONE);
         pg->Scale(1.0 / PXS, 1.0 / PXS);
         paintPage(pg, false, W, H, tt);
         delete pg;
      }
   }
   wxImage img = lo.ConvertToImage();
   {
      static const unsigned char PAL[24][3] = {
         {0x00,0x00,0x00}, {0x0a,0x06,0x08}, {0x16,0x0a,0x0e}, {0x24,0x10,0x1a}, {0x3a,0x0a,0x10}, {0x5c,0x10,0x18}, {0x8a,0x14,0x20}, {0xb8,0x20,0x30},
         {0xe0,0x3a,0x30}, {0xff,0x6a,0x3c}, {0xff,0xa0,0x50}, {0x3a,0x2a,0x1a}, {0x5a,0x42,0x26}, {0x7a,0x5a,0x30}, {0xa0,0x7a,0x3c}, {0xc8,0x9a,0x48},
         {0xe8,0xc0,0x68}, {0xf8,0xe0,0x98}, {0xe8,0xdc,0xc0}, {0xff,0xf8,0xe8}, {0x4a,0x44,0x58}, {0x6a,0x64,0x78}, {0x8a,0x84,0x98}, {0x2a,0x20,0x36} };
      static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
      unsigned char *d = img.GetData();
      int w = img.GetWidth(), h = img.GetHeight();
      for(int y = 0; y < h; y++)
         for(int x = 0; x < w; x++)
         {
            int off = (int)(((bayer[y & 3][x & 3] + 0.5) / 16.0 - 0.5) * 34);
            unsigned char *px = d + (y * w + x) * 3;
            int r = px[0] + off, g = px[1] + off, b = px[2] + off, best = 0, bd = 1 << 30;
            for(int k = 0; k < 24; k++)
            {
               int dr = r - PAL[k][0], dg = g - PAL[k][1], db = b - PAL[k][2];
               int dd = dr * dr * 3 + dg * dg * 4 + db * db * 2;
               if(dd < bd) { bd = dd; best = k; }
            }
            px[0] = PAL[best][0]; px[1] = PAL[best][1]; px[2] = PAL[best][2];
         }
   }
   wxBitmap pix(img);
   gc->SetInterpolationQuality(wxINTERPOLATION_NONE);
   gc->DrawBitmap(pix, 0, 0, pix.GetWidth() * PXS, pix.GetHeight() * PXS);
   gc->SetInterpolationQuality(wxINTERPOLATION_DEFAULT);

   // text layer: crisp, with a hard one-pixel shadow
   paintPage(gc, true, W, H, tt);
   delete gc;
}

// ====================================================================== glance card
GlanceCard::GlanceCard(wxWindow *parent, Proph2000 *proph, uint8_t sound) :
   wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE), m_proph(proph), m_sound(sound)
{
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetMinSize(wxSize(400, 470));
   Bind(wxEVT_PAINT, &GlanceCard::OnPaint, this);
}

static wxString noteStr(int n)
{
   static const char *nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
   return wxString::Format(wxT("%s%d"), wxString::FromUTF8(nm[n % 12]), n / 12 - 2);
}

void GlanceCard::OnPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   GC *gc = GC::Create(dc);
   if(!gc) return;
   wxSize sz = GetClientSize();
   double W = sz.GetWidth(), H = sz.GetHeight();
   gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);

   const uint8_t s = m_sound;
   unsigned words = m_proph->getSampleWords(s);
   unsigned rate = 0;
   switch(m_proph->getSampleRate(s)) { case Proph2000::SR_15625HZ: rate = 15625; break; case Proph2000::SR_31250HZ: rate = 31250; break; case Proph2000::SR_41667HZ: rate = 41667; break; default: break; }
   wxString name = wxString::FromUTF8(m_proph->getSampleName(s));

   wxColour teal = Theme::accentColour(Theme::ACCENT_TEAL), blue = Theme::accentColour(Theme::ACCENT_BLUE);
   double x = 4, y = 2;
   gc->SetFont(Theme::baseFont(20, true), Theme::LEGEND);
   gc->DrawText(words ? (name.empty() ? wxString(wxT("(unnamed)")) : name) : wxString(wxT("Empty slot")), x, y);
   y += 38;

   auto row = [&](const wxString &label, const wxString &value, bool dim = false) {
      gc->SetFont(Theme::baseFont(10, true), wxColour(0x8f, 0x98, 0xa5)); gc->DrawText(label.Upper(), x, y + 3);
      gc->SetFont(Theme::baseFont(14, false), dim ? wxColour(0x62, 0x62, 0x6a) : Theme::TEXT); gc->DrawText(value, x + 118, y);
      y += 30;
   };
   if(words)
   {
      double secs = rate ? (double)words / rate : 0;
      row(wxT("Length"), wxString::Format(wxT("%.1f KW   ·   %.2f seconds"), words / 1024.0, secs));
      row(wxT("Sample rate"), wxString::Format(wxT("%.3f kHz"), rate / 1000.0));
      row(wxT("Root key"), noteStr(m_proph->m_sound_param_as[s].val_s.root_key));
      // loops with red triangle LEDs
      for(int k = 0; k < 2; k++)
      {
         bool on = k == 0 ? m_proph->sustainLoopEnabled(s) : m_proph->releaseLoopEnabled(s);
         gc->SetFont(Theme::baseFont(10, true), wxColour(0x8f, 0x98, 0xa5)); gc->DrawText(k == 0 ? wxT("SUSTAIN LOOP") : wxT("RELEASE LOOP"), x, y + 3);
         wxGraphicsPath tri = gc->CreatePath(); tri.MoveToPoint(x + 128, y + 3); tri.AddLineToPoint(x + 128, y + 15); tri.AddLineToPoint(x + 138, y + 9); tri.CloseSubpath();
         fill(gc, tri, wxBrush(on ? Theme::LED_ON : Theme::LED_OFF));
         gc->SetFont(Theme::baseFont(14, false), on ? Theme::TEXT : wxColour(0x62, 0x62, 0x6a)); gc->DrawText(on ? wxT("on") : wxT("off"), x + 148, y);
         y += 30;
      }
   }
   else
   {
      gc->SetFont(Theme::baseFont(13, false), wxColour(0x62, 0x62, 0x6a));
      gc->DrawText(wxT("Nothing is stored here yet. Import a WAV or"), x, y);
      gc->DrawText(wxT("use the Waveform Gen on the Samples page."), x, y + 20);
      y += 60;
   }

   // memory of this bank: each sample a block; this one highlighted
   y += 6;
   gc->SetFont(Theme::baseFont(10, true), wxColour(0x8f, 0x98, 0xa5));
   int bank = s / 8;
   unsigned cap = (m_proph->getExtendedMemory() ? MAX_SAMPLE_BANK_WORDS_EXTENDED : MAX_SAMPLE_BANK_WORDS_UNEXTENDED) - 1;
   unsigned used = 0; for(int i = bank * 8; i < bank * 8 + 8; i++) used += m_proph->getSampleWords(i);
   gc->DrawText(wxString::Format(wxT("MEMORY · BANK %s"), bank ? wxT("B") : wxT("A")), x, y);
   y += 22;
   double bw = W - 12, bh = 18;
   wxGraphicsPath trk = gc->CreatePath(); trk.AddRoundedRectangle(x, y, bw, bh, 3);
   fill(gc, trk, wxBrush(wxColour(0x08, 0x08, 0x0a)));
   double px = x;
   for(int i = bank * 8; i < bank * 8 + 8; i++)
   {
      unsigned w2 = m_proph->getSampleWords(i);
      if(!w2) continue;
      double sw = std::max(2.0, bw * w2 / cap);
      wxGraphicsPath b = gc->CreatePath(); b.AddRectangle(px, y + 1, sw - 1, bh - 2);
      fill(gc, b, wxBrush(i == s ? teal : wxColour(0x3a, 0x40, 0x50)));
      px += sw;
   }
   gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0x40, 0x44, 0x50), 1)); gc->StrokePath(trk);
   y += bh + 8;
   gc->SetFont(Theme::baseFont(13, false), Theme::TEXT);
   gc->DrawText(wxString::Format(wxT("%u%% used  ·  %.0f KW free"), used * 100 / cap, (double)(cap - std::min(cap, used)) / 1024.0), x, y);
   y += 34;
   gc->SetFont(Theme::baseFont(11, false), wxColour(0x62, 0x62, 0x6a));
   gc->DrawText(wxT("The raw sample addresses live on the HEX tab."), x, y);
   delete gc;
}


// a big, un-dithered picture of the skull (both facings) so it can be judged and refined
bool HexPanel::saveSkullPreview(const wxString &path)
{
   wxBitmap bmp(900, 600);
   wxMemoryDC dc(bmp);
   dc.SetBackground(wxBrush(wxColour(0x16, 0x0a, 0x0c))); dc.Clear();
   GC *gc = GC::Create(dc);
   if(!gc) return false;
   gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);
   skull(gc, 230, 360, 5.0, 3.0, 0.0, 1);
   skull(gc, 670, 360, 5.0, 3.0, 1.9, -1);
   delete gc;
   dc.SelectObject(wxNullBitmap);
   return bmp.SaveFile(path, wxBITMAP_TYPE_PNG);
}
