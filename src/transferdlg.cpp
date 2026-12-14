#include "transferdlg.h"
#include "theme.h"
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <math.h>
#include <algorithm>
#include <wx/textfile.h>
#include <wx/stdpaths.h>
#include <wx/filename.h>

static const int SW = 520, SH = 226;        // stage size in points
static const int GY = 192;                  // the keyboard's top edge: where the wizard's feet touch
static const int PX = 3;                    // size of one art pixel on screen
static const double LEFT_X = 66, RIGHT_X = SW - 66 - 140;
static const double CUBE_AHEAD = 112;             // the levitating cube floats this far in front of him
static const int TICK_MS = 33;
static const int SWd = 348, SHd = 152;      // size of the stage on screen: the scene is composed at SW x SH and shown at two thirds
static const double WALK_SPEED = 1.7;       // points per tick
static const int PICKUP_T = 54, PUTDOWN_T = 50, POOF_T = 36, APPEAR_T = 40;

static wxColour withAlpha(const wxColour &c, double a) { return wxColour(c.Red(), c.Green(), c.Blue(), (unsigned char)std::max(0.0, std::min(255.0, 255.0 * a))); }
static double smooth(double t) { t = std::max(0.0, std::min(1.0, t)); return t * t * (3 - 2 * t); }
static double lerp(double a, double b, double t) { return a + (b - a) * t; }

static int g_scene = -1;
static wxString scenePath() { return wxStandardPaths::Get().GetUserDataDir() + wxT("/transferscene.txt"); }
int TransferDlg::scene()
{
   if(g_scene < 0)
   {
      g_scene = 0;
      wxTextFile f(scenePath());
      if(f.Exists() && f.Open() && f.GetLineCount() && f.GetLine(0) == wxT("machines")) g_scene = 1;
   }
   return g_scene;
}
void TransferDlg::setScene(int s)
{
   g_scene = s ? 1 : 0;
   wxFileName::Mkdir(wxStandardPaths::Get().GetUserDataDir(), wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
   wxTextFile f(scenePath()); if(f.Exists()) f.Open(); else f.Create();
   f.Clear(); f.AddLine(g_scene ? wxT("machines") : wxT("wizard")); f.Write(); f.Close();
}

TransferDlg::TransferDlg() :
   wxDialog(NULL, wxID_ANY, wxT("Transfer"), wxDefaultPosition, wxDefaultSize, wxCAPTION),
   m_percent(0), m_receiving(false), m_slot(-1), m_timer(this), m_phase(P_PICKUP), m_t(0), m_x(LEFT_X), m_tick(0)
{
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetBackgroundColour(Theme::PANEL);
   for(int i = 0; i < 16; i++) m_weights[i] = 0;
   const int pad = 16;
   SetClientSize(SWd + 2 * pad, SHd + 2 * pad + 26 + 30 + 24 + 18);
   Bind(wxEVT_PAINT, &TransferDlg::OnPaint, this);
   Bind(wxEVT_TIMER, &TransferDlg::OnTimer, this);
}

TransferDlg::~TransferDlg() { m_timer.Stop(); }

bool TransferDlg::Update(int percent, const wxString &msg)
{
   wxCriticalSectionLocker lock(m_cs);
   m_percent = std::max(0, std::min(100, percent));
   if(!msg.empty())
   {
      m_msg = msg;
      m_receiving = msg.StartsWith(wxT("Receiving"));
      m_slot = -1;
      int p = msg.Find(wxT("sample #"));
      if(p != wxNOT_FOUND) { long n = 0; if(msg.Mid(p + 8).BeforeFirst(wxT(' ')).ToLong(&n) && n >= 1 && n <= 16) m_slot = (int)n - 1; }
   }
   return true;
}

void TransferDlg::setSampleWeights(const unsigned *words16)
{
   wxCriticalSectionLocker lock(m_cs);
   for(int i = 0; i < 16; i++) m_weights[i] = words16 ? words16[i] : 0;
}

bool TransferDlg::Show(bool show)
{
   if(wxIsMainThread()) doShow(show);
   else CallAfter([this, show]() { doShow(show); });          // GUI work belongs to the main thread
   return true;
}

void TransferDlg::reset(void) { m_phase = P_PICKUP; m_t = 0; m_x = LEFT_X; m_tick = 0; }

void TransferDlg::doShow(bool show)
{
   if(show)
   {
      if(IsShown()) return;
      reset();
      wxWindow *top = wxTheApp ? wxTheApp->GetTopWindow() : NULL;
      if(top && top != this) Move(top->GetScreenPosition() + wxPoint((top->GetSize().x - GetSize().x) / 2, (top->GetSize().y - GetSize().y) / 2));
      else Centre();
      wxDialog::Show(true);
      m_timer.Start(TICK_MS);
   }
   else
   {
      m_timer.Stop();
      wxDialog::Show(false);
   }
}

void TransferDlg::OnTimer(wxTimerEvent &)
{
   if(Theme::reduceMotion()) { Refresh(false); return; }          // a still scene; the progress bar and percentage still update
   m_tick++; m_t++;
   switch(m_phase)
   {
      case P_PICKUP:    if(m_t >= PICKUP_T) { m_phase = P_WALK_FWD; m_t = 0; } break;
      case P_WALK_FWD:  m_x += WALK_SPEED; if(m_x >= RIGHT_X) { m_x = RIGHT_X; m_phase = P_PUTDOWN; m_t = 0; } break;
      case P_PUTDOWN:   if(m_t >= PUTDOWN_T) { m_phase = P_POOF; m_t = 0; } break;
      case P_POOF:      if(m_t >= POOF_T) { m_phase = P_WALK_BACK; m_t = 0; } break;
      case P_WALK_BACK: m_x -= WALK_SPEED; if(m_x <= LEFT_X) { m_x = LEFT_X; m_phase = P_APPEAR; m_t = 0; } break;
      case P_APPEAR:    if(m_t >= APPEAR_T) { m_phase = P_PICKUP; m_t = 0; } break;
   }
   Refresh(false);
}

// ------------------------------------------------------------------ drawing helpers
namespace
{
   typedef wxGraphicsContext GC;

   void fillPath(GC *gc, wxGraphicsPath &p, const wxBrush &b) { gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(b); gc->FillPath(p); }
   void fillPath(GC *gc, wxGraphicsPath &p, const wxGraphicsBrush &b) { gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(b); gc->FillPath(p); }

   // fill, then a thin black outline: the Gold Box sprites all have one
   void fillOut(GC *gc, wxGraphicsPath &p, const wxGraphicsBrush &b) { fillPath(gc, p, b); gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0, 0, 0), 1)); gc->StrokePath(p); }
   void fillOut(GC *gc, wxGraphicsPath &p, const wxBrush &b) { fillPath(gc, p, b); gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0, 0, 0), 1)); gc->StrokePath(p); }

   void line(GC *gc, double x1, double y1, double x2, double y2, double w, const wxColour &c)
   {
      wxPen pen(c, (int)ceil(w)); pen.SetCap(wxCAP_ROUND); pen.SetJoin(wxJOIN_ROUND);
      gc->SetPen(pen);
      wxGraphicsPath p = gc->CreatePath(); p.MoveToPoint(x1, y1); p.AddLineToPoint(x2, y2); gc->StrokePath(p);
   }

   const wxColour TEAL_HI(0x7a, 0xf0, 0xe6), TEAL(0x3d, 0xb0, 0xaa), RED(0xff, 0x2a, 0x1a);

   // two-bone arm from shoulder to hand
   void arm(GC *gc, double sx, double sy, double hx, double hy, const wxColour &sleeve, const wxColour &sleeveD, const wxColour &skin, int bendSide)
   {
      const double L = 15.5;
      double dx = hx - sx, dy = hy - sy, len = sqrt(dx * dx + dy * dy) + 1e-9, d = std::max(0.5, std::min(len, 2 * L - 0.5));
      double ux = dx / len, uy = dy / len;
      double a = d / 2, h = sqrt(std::max(0.0, L * L - a * a));
      double px = -uy * bendSide, py = ux * bendSide;
      if(py < 0) { px = -px; py = -py; }                                // elbows hang down
      double ex = sx + ux * a + px * h, ey = sy + uy * a + py * h;
      line(gc, sx, sy, ex, ey, 9, sleeveD);  line(gc, sx, sy, ex, ey, 7, sleeve);
      line(gc, ex, ey, hx, hy, 8, sleeveD);  line(gc, ex, ey, hx, hy, 6, sleeve);
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(skin));
      gc->DrawEllipse(hx - 2.8, hy - 2.8, 5.6, 5.6);
   }

   // ---- the levitating cube: a real rotating 3D box
   struct V3 { double x, y, z; };
   static V3 rot(V3 v, double yaw, double pitch)
   {
      V3 a = { v.x * cos(yaw) + v.z * sin(yaw), v.y, -v.x * sin(yaw) + v.z * cos(yaw) };
      return V3{ a.x, a.y * cos(pitch) - a.z * sin(pitch), a.y * sin(pitch) + a.z * cos(pitch) };
   }

   void drawCube3D(GC *gc, double cx, double cy, double yaw, double alpha, double solid)   // solid 0 = wireframe only, 1 = fully formed
   {
      if(alpha <= 0.01) return;
      const double s = 19, pitch = 0.5;
      static const int F[6][4] = { {0,1,2,3}, {5,4,7,6}, {4,0,3,7}, {1,5,6,2}, {4,5,1,0}, {3,2,6,7} };
      static const V3 N[6] = { {0,0,-1}, {0,0,1}, {-1,0,0}, {1,0,0}, {0,-1,0}, {0,1,0} };
      V3 cv[8] = { {-s,-s,-s}, {s,-s,-s}, {s,s,-s}, {-s,s,-s}, {-s,-s,s}, {s,-s,s}, {s,s,s}, {-s,s,s} };
      V3 p[8]; for(int i = 0; i < 8; i++) p[i] = rot(cv[i], yaw, pitch);
      // glow
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(gc->CreateRadialGradientBrush(cx, cy, cx, cy, 64, wxColour(0x3d, 0xb0, 0xaa, (unsigned char)(34 * alpha)), wxColour(0x3d, 0xb0, 0xaa, 0)));
      gc->DrawEllipse(cx - 64, cy - 64, 128, 128);
      struct FD { int f; double z; } order[6];
      for(int f = 0; f < 6; f++) { double z = 0; for(int k = 0; k < 4; k++) z += p[F[f][k]].z; order[f] = { f, z / 4 }; }
      std::sort(order, order + 6, [](const FD &a, const FD &b) { return a.z > b.z; });     // far to near
      V3 L = { -0.45, -0.75, -0.5 };
      for(int i = 0; i < 6; i++)
      {
         int f = order[i].f;
         V3 n = rot(N[f], yaw, pitch);
         bool visible = n.z < 0.02;
         wxGraphicsPath path = gc->CreatePath();
         for(int k = 0; k < 4; k++)
         {
            double px = cx + p[F[f][k]].x, py = cy + p[F[f][k]].y;
            if(k == 0) path.MoveToPoint(px, py); else path.AddLineToPoint(px, py);
         }
         path.CloseSubpath();
         double lit = 0.30 + 0.70 * std::max(0.0, -(n.x * L.x + n.y * L.y + n.z * L.z));
         if(visible && solid > 0)
         {
            wxColour c((int)(0x18 + 0x40 * lit), (int)(0x50 + 0x90 * lit), (int)(0x50 + 0x8c * lit), (unsigned char)(235 * alpha * solid));
            fillPath(gc, path, wxBrush(c));
            if(f == 0)                                                                    // red LED triangle on the front face
            {
               V3 q[3] = { {-4, -5, -s}, {-4, 5, -s}, {5, 0, -s} };
               wxGraphicsPath t = gc->CreatePath();
               for(int k = 0; k < 3; k++) { V3 r = rot(q[k], yaw, pitch); if(k == 0) t.MoveToPoint(cx + r.x, cy + r.y); else t.AddLineToPoint(cx + r.x, cy + r.y); }
               t.CloseSubpath();
               fillPath(gc, t, wxBrush(wxColour(RED.Red(), RED.Green(), RED.Blue(), (unsigned char)(240 * alpha * solid))));
            }
         }
         // glowing edges (the back ones fainter): lets you see through the spell
         gc->SetBrush(*wxTRANSPARENT_BRUSH);
         gc->SetPen(wxPen(wxColour(0x9a, 0xfa, 0xf0, (unsigned char)((visible ? 230 : 70) * alpha)), 1));
         gc->StrokePath(path);
      }
   }

   void sparkle(GC *gc, double x, double y, double r, const wxColour &c)
   {
      wxGraphicsPath p = gc->CreatePath();
      p.MoveToPoint(x, y - r); p.AddQuadCurveToPoint(x, y, x + r, y); p.AddQuadCurveToPoint(x, y, x, y + r);
      p.AddQuadCurveToPoint(x, y, x - r, y); p.AddQuadCurveToPoint(x, y, x, y - r); p.CloseSubpath();
      fillPath(gc, p, wxBrush(c));
   }

   // magic circle on the keys under the cube
   void runeCircle(GC *gc, double cx, double cy, double rx, double strength, double spin)
   {
      if(strength <= 0.01) return;
      gc->SetBrush(*wxTRANSPARENT_BRUSH);
      for(int ring = 0; ring < 2; ring++)
      {
         double r = rx * (ring ? 0.62 : 1.0);
         gc->SetPen(wxPen(wxColour(0x7a, 0xf0, 0xe6, (unsigned char)(150 * strength * (ring ? 0.7 : 1.0))), 1));
         wxGraphicsPath e = gc->CreatePath(); e.AddEllipse(cx - r, cy - r * 0.2, 2 * r, r * 0.4); gc->StrokePath(e);
      }
      // rotating glyph ticks between the rings
      for(int i = 0; i < 18; i++)
      {
         double a = spin + i * 0.349, r1 = rx * 0.68, r2 = rx * (0.78 + 0.1 * ((i * 7) % 3) / 2.0);
         gc->SetPen(wxPen(wxColour(0x7a, 0xf0, 0xe6, (unsigned char)(170 * strength)), 1));
         wxGraphicsPath g = gc->CreatePath();
         g.MoveToPoint(cx + cos(a) * r1, cy + sin(a) * r1 * 0.2); g.AddLineToPoint(cx + cos(a) * r2, cy + sin(a) * r2 * 0.2); gc->StrokePath(g);
      }
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(gc->CreateRadialGradientBrush(cx, cy, cx, cy, rx, wxColour(0x3d, 0xb0, 0xaa, (unsigned char)(30 * strength)), wxColour(0x3d, 0xb0, 0xaa, 0)));
      gc->DrawEllipse(cx - rx, cy - rx * 0.2, 2 * rx, rx * 0.4);
   }

   // streams of light from the wizard's palm to the cube
   void tendrils(GC *gc, double x1, double y1, double x2, double y2, double tick, double strength)
   {
      if(strength <= 0.01) return;
      for(int k = 0; k < 3; k++)
      {
         double ph = tick * 0.09 + k * 2.1;
         double mx = (x1 + x2) / 2, my = (y1 + y2) / 2;
         double c1x = lerp(x1, mx, 0.7) + sin(ph) * 6, c1y = lerp(y1, my, 0.7) - 10 + cos(ph * 1.3) * 7 * (k - 1);
         double c2x = lerp(mx, x2, 0.6) + cos(ph * 0.8) * 6, c2y = lerp(my, y2, 0.5) + sin(ph * 1.1) * 8 * (1 - k);
         gc->SetBrush(*wxTRANSPARENT_BRUSH);
         gc->SetPen(wxPen(wxColour(0x7a, 0xf0, 0xe6, (unsigned char)(150 * strength)), 1));
         wxGraphicsPath p = gc->CreatePath(); p.MoveToPoint(x1, y1); p.AddCurveToPoint(c1x, c1y, c2x, c2y, x2, y2); gc->StrokePath(p);
         // light travelling along the strand
         for(int j = 0; j < 3; j++)
         {
            double t = fmod(tick * 0.025 + j / 3.0 + k * 0.17, 1.0), u = 1 - t;
            double bx = u * u * u * x1 + 3 * u * u * t * c1x + 3 * u * t * t * c2x + t * t * t * x2;
            double by = u * u * u * y1 + 3 * u * u * t * c1y + 3 * u * t * t * c2y + t * t * t * y2;
            sparkle(gc, bx, by, 2.4 * strength, wxColour(0xc8, 0xff, 0xfa, (unsigned char)(230 * strength)));
         }
      }
   }

   void embers(GC *gc, double cx, double cy, double t, bool inward)       // t 0..1
   {
      static const wxColour cols[3] = { wxColour(0x9a, 0xf0, 0xe8), wxColour(0xf0, 0x6a, 0xa8), wxColour(0xf8, 0xe0, 0x90) };
      double k = inward ? 1.0 - t : t, fade = inward ? t : 1.0 - t;
      for(int i = 0; i < 22; i++)
      {
         double ang = i * 0.2856 + 0.4 * (i % 3);
         double r = k * (10 + 34 * ((i * 5) % 7) / 6.0);
         double px = cx + cos(ang) * r, py = cy + sin(ang) * r * 0.7 - k * (14 + (i % 4) * 6);   // drift upward like embers
         sparkle(gc, px, py, (1.2 + 2.6 * ((i * 3) % 5) / 4.0) * (0.4 + 0.6 * fade), withAlpha(cols[i % 3], std::min(1.0, fade * 1.5)));
      }
   }

   struct WizardPose
   {
      double step; bool walking;
      double cast;                 // 0..1: near arm outstretched towards the cube, staff crystal blazing
      double handX, handY;         // palm target relative to his feet when casting
      double orbGlow;
      int facing;
   };

   const wxColour GOLD(0xe6, 0xb4, 0x44), GOLD_D(0x9a, 0x6a, 0x1c), GOLD_L(0xff, 0xe0, 0x8a);

   // wide sleeve: tapered arm with a flared, gold-edged cuff
   void sleeveArm(GC *gc, double sx, double sy, double hx, double hy, const wxColour &c1, const wxColour &c2, const wxColour &skin, double bend)
   {
      const double L = 17;
      double dx = hx - sx, dy = hy - sy, len = sqrt(dx * dx + dy * dy) + 1e-9, d = std::max(0.5, std::min(len, 2 * L - 0.5));
      double ux = dx / len, uy = dy / len, a = d / 2, h = sqrt(std::max(0.0, L * L - a * a));
      double px = -uy, py = ux; if(py < 0) { px = -px; py = -py; }
      double ex = sx + ux * a + px * h * bend, ey = sy + uy * a + py * h * bend;
      line(gc, sx, sy, ex, ey, 11, c2);  line(gc, sx, sy, ex, ey, 9, c1);
      // forearm into a bell cuff
      double fx = hx - ex, fy = hy - ey, fl = sqrt(fx * fx + fy * fy) + 1e-9, fux = fx / fl, fuy = fy / fl, fnx = -fuy, fny = fux;
      double bx = hx - fux * 11, by = hy - fuy * 11;
      wxGraphicsPath cuff = gc->CreatePath();
      cuff.MoveToPoint(ex + fnx * 5, ey + fny * 5); cuff.AddLineToPoint(bx + fnx * 5.5, by + fny * 5.5);
      cuff.AddLineToPoint(hx - fux * 1 + fnx * 11, hy - fuy * 1 + fny * 11); cuff.AddLineToPoint(hx - fux * 1 - fnx * 11, hy - fuy * 1 - fny * 11);
      cuff.AddLineToPoint(bx - fnx * 5.5, by - fny * 5.5); cuff.AddLineToPoint(ex - fnx * 5, ey - fny * 5); cuff.CloseSubpath();
      fillPath(gc, cuff, gc->CreateLinearGradientBrush(ex, ey, hx, hy, c1, c2));
      gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(GOLD, 2));
      wxGraphicsPath rim = gc->CreatePath(); rim.MoveToPoint(hx - fux * 1 + fnx * 11, hy - fuy * 1 + fny * 11); rim.AddLineToPoint(hx - fux * 1 - fnx * 11, hy - fuy * 1 - fny * 11); gc->StrokePath(rim);
      // open hand with fingers
      double hx2 = hx + fux * 3, hy2 = hy + fuy * 3;
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(skin));
      gc->DrawEllipse(hx2 - 3.4, hy2 - 3.2, 6.8, 6.4);
      for(int k = -1; k <= 1; k++) line(gc, hx2, hy2, hx2 + fux * 6 + fnx * k * 3.2, hy2 + fuy * 6 + fny * k * 3.2, 1.8, skin);
   }

   void crystal(GC *gc, double x, double y, double glow)
   {
      double R = 7 + 12 * glow;
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(gc->CreateRadialGradientBrush(x, y, x, y, R * 2.6, wxColour(0x5a, 0xe8, 0xff, (unsigned char)(48 * std::min(1.0, 0.3 + glow))), wxColour(0x5a, 0xe8, 0xff, 0)));
      gc->DrawEllipse(x - R * 2.0, y - R * 2.0, R * 4.0, R * 4.0);
      // faceted gem
      wxGraphicsPath g = gc->CreatePath();
      g.MoveToPoint(x, y - 13); g.AddLineToPoint(x + 6.5, y - 5); g.AddLineToPoint(x + 4.5, y + 6); g.AddLineToPoint(x, y + 11); g.AddLineToPoint(x - 4.5, y + 6); g.AddLineToPoint(x - 6.5, y - 5); g.CloseSubpath();
      fillPath(gc, g, gc->CreateLinearGradientBrush(x - 6, y - 12, x + 6, y + 10, wxColour(0xcf, 0xfb, 0xff), wxColour(0x1e, 0x8c, 0xc8)));
      wxGraphicsPath f1 = gc->CreatePath(); f1.MoveToPoint(x, y - 13); f1.AddLineToPoint(x + 6.5, y - 5); f1.AddLineToPoint(x, y + 1); f1.CloseSubpath();
      fillPath(gc, f1, wxBrush(wxColour(0xe8, 0xff, 0xff, 170)));
      wxGraphicsPath f2 = gc->CreatePath(); f2.MoveToPoint(x, y + 1); f2.AddLineToPoint(x + 6.5, y - 5); f2.AddLineToPoint(x + 4.5, y + 6); f2.AddLineToPoint(x, y + 11); f2.CloseSubpath();
      fillPath(gc, f2, wxBrush(wxColour(0x0e, 0x50, 0x88, 150)));
      gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0x10, 0x48, 0x78), 1)); gc->StrokePath(g);
   }

   // x = centre, feetY = ground. Mirrors itself when facing < 0.
   void drawWizard(GC *gc, double x, double feetY, const WizardPose &w, double &palmX, double &palmY, double tick)
   {
      gc->PushState();
      gc->Translate(x, feetY);
      if(w.facing < 0) gc->Scale(-1, 1);
      const double K = 1.5;                                          // size of the figure
      gc->Scale(K, K);
      gc->Rotate(w.cast * 0.06);                                     // leans into the spell

      const wxColour b1(0x58, 0x58, 0xf0), b2(0x20, 0x20, 0xc0), b3(0x06, 0x06, 0x7c), skin(0xe0, 0x98, 0x58), skinD(0x8a, 0x50, 0x20),
                     wood(0xb4, 0x6a, 0x28), woodD(0x4a, 0x26, 0x08);
      double sp = w.walking ? sin(w.step) : 0.0;
      double bob = w.walking ? -fabs(cos(w.step)) * 2.0 : 0.0;
      double wind = (w.walking ? -12.0 : -6.0) + 3.0 * sin(tick * 0.09);        // the hem streams out behind him

      // ---- staff: gnarled wood, claws holding a crystal
      double sx = 17 + (w.walking ? 4 * sp : 0) - w.cast * 4, sLift = w.walking ? std::max(0.0, -cos(w.step)) * 3.5 : 0.0;
      double sTopX = sx + 3 + w.cast * 22, sTopY = -98 - sLift + w.cast * 6;
      for(int pass = 0; pass < 2; pass++)
      {
         double wd = pass ? 3.0 : 5.0; wxColour c = pass ? wood : woodD;
         wxPen pen(c, (int)ceil(wd)); pen.SetCap(wxCAP_ROUND); gc->SetPen(pen);
         wxGraphicsPath p = gc->CreatePath(); p.MoveToPoint(sx, -sLift);
         p.AddCurveToPoint(sx + 3 + w.cast * 3, -30, sx - 2 + w.cast * 10, -62, sTopX, sTopY); gc->StrokePath(p);
      }
      gc->SetPen(wxPen(woodD, 2)); for(int i = 0; i < 3; i++) { double yy = -22 - i * 22 - sLift; wxGraphicsPath k = gc->CreatePath(); k.MoveToPoint(sx - 3, yy); k.AddLineToPoint(sx + 3, yy + 2); gc->StrokePath(k); }
      { // claws
         wxPen pen(wood, 3); pen.SetCap(wxCAP_ROUND); gc->SetPen(pen);
         wxGraphicsPath c1 = gc->CreatePath(); c1.MoveToPoint(sTopX, sTopY); c1.AddQuadCurveToPoint(sTopX - 7, sTopY - 2, sTopX - 6.5, sTopY - 12); gc->StrokePath(c1);
         wxGraphicsPath c2 = gc->CreatePath(); c2.MoveToPoint(sTopX, sTopY); c2.AddQuadCurveToPoint(sTopX + 7, sTopY - 2, sTopX + 6.5, sTopY - 12); gc->StrokePath(c2);
      }
      crystal(gc, sTopX, sTopY - 9, w.orbGlow);

      // ---- boots peeking from the hem
      double bx1 = 9 * sp, bx2 = -9 * sp, lift1 = w.walking ? std::max(0.0, cos(w.step)) * 4 : 0, lift2 = w.walking ? std::max(0.0, -cos(w.step)) * 4 : 0;
      { wxGraphicsPath p = gc->CreatePath(); p.AddEllipse(-13 + bx2 - 4, -6 - lift2, 15, 7); fillOut(gc, p, wxBrush(wxColour(0x12, 0x0e, 0x0c))); }
      { wxGraphicsPath p = gc->CreatePath(); p.AddEllipse(-8 + bx1, -6 - lift1, 16, 7); fillOut(gc, p, wxBrush(wxColour(0x24, 0x1a, 0x14))); }

      // ---- billowing robe
      {
         wxGraphicsPath p = gc->CreatePath();
         p.MoveToPoint(-12, -56 + bob);
         p.AddCurveToPoint(-15, -42 + bob, -24 + wind * 0.6, -20, -29 + wind, -3);          // back edge streams in the wind
         // ragged hem
         const int n = 8;
         for(int i = 0; i <= n; i++)
         {
            double t = (double)i / n, hx = lerp(-29 + wind, 27 + wind * 0.2, t), hy = -3 + ((i & 1) ? 3.5 : -1.5) + 1.4 * sin(tick * 0.1 + i * 1.3);
            p.AddLineToPoint(hx, hy);
         }
         p.AddCurveToPoint(24, -20, 16, -42 + bob, 12, -56 + bob);
         p.AddCurveToPoint(5, -61 + bob, -5, -61 + bob, -12, -56 + bob);
         p.CloseSubpath();
         fillOut(gc, p, gc->CreateLinearGradientBrush(-24, -60, 28, 0, b1, b3));
         // deep folds + lit ridges
         for(int i = -3; i <= 3; i++)
         {
            double fx = i * 4.4, ex = i * 6.8 + wind * 0.5 * (i < 0 ? 1 : 0.2) + sp * 2;
            gc->SetPen(wxPen(wxColour(0x08, 0x0c, 0x28), 1));
            wxGraphicsPath f = gc->CreatePath(); f.MoveToPoint(fx, -38 + bob); f.AddQuadCurveToPoint(fx * 1.2, -20, ex, -4); gc->StrokePath(f);
            gc->SetPen(wxPen(wxColour(0x5a, 0x7a, 0xcc, 120), 1));
            wxGraphicsPath g = gc->CreatePath(); g.MoveToPoint(fx + 1.6, -38 + bob); g.AddQuadCurveToPoint(fx * 1.2 + 1.6, -20, ex + 1.6, -4); gc->StrokePath(g);
         }
         // rim light from the spell on the leading edge
         gc->SetPen(wxPen(wxColour(0x7a, 0xe8, 0xff, (unsigned char)(50 + 140 * w.cast)), 1));
         wxGraphicsPath rim = gc->CreatePath(); rim.MoveToPoint(12, -56 + bob); rim.AddCurveToPoint(16, -42 + bob, 24, -20, 27 + wind * 0.2, -3); gc->StrokePath(rim);
         // golden hem band, centre seam and embroidery
         gc->SetPen(wxPen(GOLD, 2));
         wxGraphicsPath hem = gc->CreatePath(); hem.MoveToPoint(-28 + wind, -6); for(int i = 1; i <= n; i++) hem.AddLineToPoint(lerp(-28 + wind, 26 + wind * 0.2, (double)i / n), -6 + ((i & 1) ? 2.5 : -1.2)); gc->StrokePath(hem);
         gc->SetPen(wxPen(GOLD_D, 1));
         wxGraphicsPath hem2 = gc->CreatePath(); hem2.MoveToPoint(-27 + wind, -11); hem2.AddLineToPoint(25 + wind * 0.2, -11); gc->StrokePath(hem2);
         gc->SetPen(wxPen(GOLD, 1.5));
         wxGraphicsPath seam = gc->CreatePath(); seam.MoveToPoint(2, -56 + bob); seam.AddQuadCurveToPoint(1, -28, 2 + wind * 0.2, -6); gc->StrokePath(seam);
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(GOLD));
         for(int i = 0; i < 6; i++) { double dx = lerp(-22 + wind, 20, i / 5.0); wxGraphicsPath d = gc->CreatePath(); d.MoveToPoint(dx, -9); d.AddLineToPoint(dx + 2, -7); d.AddLineToPoint(dx, -5); d.AddLineToPoint(dx - 2, -7); d.CloseSubpath(); gc->FillPath(d); }
         // sash + buckle
         gc->SetBrush(wxBrush(wxColour(0x10, 0x16, 0x40)));
         wxGraphicsPath b = gc->CreatePath(); b.AddRoundedRectangle(-14, -34 + bob, 28, 5, 1.5); gc->FillPath(b);
         gc->SetPen(wxPen(GOLD, 1)); gc->SetBrush(wxBrush(GOLD)); gc->DrawRoundedRectangle(-3.5, -35.5 + bob, 7, 8, 1.5);
      }

      // ---- mantle with gold collar
      {
         wxGraphicsPath m = gc->CreatePath();
         m.MoveToPoint(-15, -56 + bob); m.AddQuadCurveToPoint(0, -63 + bob, 15, -56 + bob); m.AddLineToPoint(17, -46 + bob); m.AddQuadCurveToPoint(0, -41 + bob, -17, -46 + bob); m.CloseSubpath();
         fillOut(gc, m, gc->CreateLinearGradientBrush(-16, -60, 16, -42, b1, b2));
         gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(GOLD, 1.6));
         wxGraphicsPath e = gc->CreatePath(); e.MoveToPoint(-17, -46 + bob); e.AddQuadCurveToPoint(0, -41 + bob, 17, -46 + bob); gc->StrokePath(e);
      }

      // ---- long beard
      {
         wxGraphicsPath p = gc->CreatePath();
         p.MoveToPoint(-9, -63 + bob);
         p.AddCurveToPoint(-16, -52 + bob, -14, -36 + bob, -5 + sp, -18 + bob);
         p.AddCurveToPoint(-1, -13 + bob, 2, -17 + bob, 4 + sp, -21 + bob);
         p.AddCurveToPoint(14, -36 + bob, 15, -52 + bob, 9, -63 + bob);
         p.CloseSubpath();
         fillOut(gc, p, gc->CreateLinearGradientBrush(-10, -62, 8, -24, wxColour(0xf8, 0xfa, 0xff), wxColour(0x9a, 0xa2, 0xc0)));
         gc->SetPen(wxPen(wxColour(0x90, 0x98, 0xb2), 1));
         for(int i = -2; i <= 2; i++) { wxGraphicsPath s2 = gc->CreatePath(); s2.MoveToPoint(i * 3.0, -56 + bob); s2.AddQuadCurveToPoint(i * 4.0 + sp, -42 + bob, i * 2.2 + sp, -30 + bob); gc->StrokePath(s2); }
      }

      // ---- face in the shadow of the hat
      {
         wxGraphicsPath h = gc->CreatePath(); h.AddEllipse(-8, -74 + bob, 16, 15);
         fillOut(gc, h, gc->CreateRadialGradientBrush(2, -68 + bob, 2, -66 + bob, 11, skin, skinD));
         wxGraphicsPath nose = gc->CreatePath();
         nose.MoveToPoint(6, -69 + bob); nose.AddQuadCurveToPoint(13, -66 + bob, 8, -62 + bob); nose.AddLineToPoint(6, -64 + bob); nose.CloseSubpath();
         fillOut(gc, nose, wxBrush(wxColour(0x9a, 0x78, 0x66)));
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(gc->CreateLinearGradientBrush(0, -74 + bob, 0, -65 + bob, wxColour(0x06, 0x08, 0x18, 240), wxColour(0x06, 0x08, 0x18, 0)));
         gc->DrawRectangle(-8, -74 + bob, 16, 10);
         gc->SetBrush(wxBrush(wxColour(0xb8, 0xf8, 0xff, (unsigned char)(150 + 100 * w.cast))));
         gc->DrawEllipse(2.2, -69.3 + bob, 2.0, 1.5);
         gc->SetBrush(wxBrush(wxColour(0xe8, 0xea, 0xf4)));
         wxGraphicsPath bw = gc->CreatePath(); bw.MoveToPoint(0.5, -71 + bob); bw.AddLineToPoint(7.5, -73 + bob); bw.AddLineToPoint(7, -70.5 + bob); bw.CloseSubpath(); gc->FillPath(bw);
         wxGraphicsPath m = gc->CreatePath(); m.MoveToPoint(-2, -63 + bob); m.AddQuadCurveToPoint(4, -66 + bob, 9, -62 + bob); m.AddQuadCurveToPoint(4, -60 + bob, -2, -61 + bob); m.CloseSubpath(); gc->FillPath(m);
      }

      // ---- tall hat with a curled tip, gold band, crescent moon
      {
         wxGraphicsPath brim = gc->CreatePath(); brim.AddEllipse(-23, -80 + bob, 46, 10);
         fillOut(gc, brim, gc->CreateLinearGradientBrush(-23, -80, 23, -70, b1, b3));
         wxGraphicsPath cone = gc->CreatePath();
         cone.MoveToPoint(-13, -75 + bob);
         cone.AddCurveToPoint(-11, -92 + bob, -8, -106 + bob, -16, -116 + bob);
         cone.AddCurveToPoint(-22, -120 + bob, -26, -112 + bob, -22, -108 + bob);          // the curled tip
         cone.AddCurveToPoint(-12, -112 + bob, 2, -100 + bob, 13, -75 + bob);
         cone.AddCurveToPoint(4, -69 + bob, -4, -69 + bob, -13, -75 + bob);
         cone.CloseSubpath();
         fillOut(gc, cone, gc->CreateLinearGradientBrush(-13, -110, 13, -72, b1, b3));
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(GOLD));
         wxGraphicsPath band = gc->CreatePath(); band.MoveToPoint(-13, -75.5 + bob); band.AddCurveToPoint(-4, -69.5 + bob, 4, -69.5 + bob, 13, -75.5 + bob);
         band.AddLineToPoint(12.2, -79.5 + bob); band.AddCurveToPoint(4, -74 + bob, -4, -74 + bob, -12.2, -79.5 + bob); band.CloseSubpath(); gc->FillPath(band);
         // crescent moon + star
         gc->SetBrush(wxBrush(GOLD_L));
         wxGraphicsPath mo = gc->CreatePath(); mo.AddArc(1, -90 + bob, 4.2, -0.9 * M_PI, 0.9 * M_PI, true); mo.AddArc(2.4, -90 + bob, 3.2, 0.9 * M_PI, -0.9 * M_PI, false); mo.CloseSubpath(); gc->FillPath(mo);
         gc->DrawEllipse(7, -95 + bob, 2, 2);
      }

      // ---- one arm only: the hand grips the staff
      {
         double hx = lerp(sx, sTopX, 0.36) + 1, hy = lerp(-sLift, sTopY, 0.36);
         sleeveArm(gc, 8, -52 + bob, hx, hy, b2, b3, skin, 1.0);
      }
      // the crystal's position in the stage frame: the spell leaves from here
      palmX = x + K * (w.facing < 0 ? -sTopX : sTopX); palmY = feetY + K * (sTopY - 9);
      gc->PopState();
   }
}

// ------------------------------------------------------------------ painting
void TransferDlg::OnPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   dc.SetBackground(wxBrush(Theme::PANEL));
   dc.Clear();
   GC *gc = GC::Create(dc);
   if(!gc) return;
   gc->SetAntialiasMode(wxANTIALIAS_DEFAULT);

   int pct; wxString msg; bool rx; int slot; unsigned wts[16];
   { wxCriticalSectionLocker lock(m_cs); pct = m_percent; msg = m_msg; rx = m_receiving; slot = m_slot; for(int i = 0; i < 16; i++) wts[i] = m_weights[i]; }
   // pct is "this sample"; `total` is the whole transfer (the key row), weighted by sample size when the sizes are known
   int total = pct;
   if(slot >= 0)
   {
      double sum = 0, done = 0;
      for(int i = 0; i < 16; i++) sum += wts[i];
      if(sum > 0) { for(int i = 0; i < slot; i++) done += wts[i]; total = (int)(100.0 * (done + wts[slot] * pct / 100.0) / sum); }
      else total = (int)(100.0 * (slot + pct / 100.0) / 16.0);
      total = std::max(0, std::min(100, total));
   }

   const double pad = 16, titleH = 26;
   const double ax = pad, ay = pad + titleH;

   gc->SetFont(Theme::baseFont(12, true), wxColour(0xff, 0xdc, 0x70));
   gc->DrawText(msg.empty() ? wxString(wxT("Transfer")) : msg.Upper(), pad, pad);

   auto drawStage = [&](GC *gc) {
   gc->PushState();

   // ---- the dark front panel
   {
      wxGraphicsPath bg = gc->CreatePath(); bg.AddRectangle(0, 0, SW, SH);
      fillPath(gc, bg, wxBrush(wxColour(0x08, 0x08, 0x10)));
      // black sky full of stars (each one a single art pixel, a few brighter with a cross)
      {
         wxColour cols[4] = { wxColour(0xff, 0xff, 0xff), wxColour(0x55, 0xff, 0xff), wxColour(0xff, 0xff, 0x55), wxColour(0x88, 0x88, 0xff) };
         for(int i = 0; i < 45; i++)
         {
            unsigned h = (unsigned)(i + 1) * 2654435761u;
            int sx2 = (int)((h >> 3) % (SW / PX)) * PX, sy2 = (int)((h >> 14) % ((GY - 6) / PX)) * PX;
            double ph = ((h >> 22) & 255) * 0.0246;                       // each star has its own phase
            double lvl = 0.5 + 0.5 * sin(m_tick * 0.017 + ph);            // a slow pulse, about one breath every twenty seconds
            wxColour c = (i % 9 == 0) ? cols[1 + (i / 9) % 3] : cols[0];
            wxColour dim(0x30, 0x30, 0x58);
            wxColour now((int)lerp(dim.Red(), c.Red(), lvl), (int)lerp(dim.Green(), c.Green(), lvl), (int)lerp(dim.Blue(), c.Blue(), lvl));
            gc->SetPen(*wxTRANSPARENT_PEN);
            gc->SetBrush(wxBrush(now));
            gc->DrawRectangle(sx2, sy2, PX, PX);
            if(i % 11 == 0 && lvl > 0.8)                                  // the bright ones glow with a little cross at their peak
            {
               gc->SetBrush(wxBrush(wxColour((int)lerp(dim.Red(), c.Red(), 0.6), (int)lerp(dim.Green(), c.Green(), 0.6), (int)lerp(dim.Blue(), c.Blue(), 0.6))));
               gc->DrawRectangle(sx2 - PX, sy2, PX, PX); gc->DrawRectangle(sx2 + PX, sy2, PX, PX);
               gc->DrawRectangle(sx2, sy2 - PX, PX, PX); gc->DrawRectangle(sx2, sy2 + PX, PX, PX);
            }
         }
      }

      // pixel horizon: a faint blue glow rising from a stepped line of single pixels
      {
         int hy = (GY - 30) / PX * PX;
         wxGraphicsPath glow = gc->CreatePath(); glow.AddRectangle(0, hy - 22, SW, 22 + PX);
         fillPath(gc, glow, gc->CreateLinearGradientBrush(0, hy - 22, 0, hy + PX, wxColour(0x20, 0x40, 0xff, 0), wxColour(0x30, 0x50, 0xff, 105)));
         gc->SetPen(*wxTRANSPARENT_PEN);
         for(int x = 0; x < SW; x += PX)
         {
            int off = (int)lround(1.6 * sin(x / 41.0 + 0.7) + 1.3 * sin(x / 15.0 + 2.0) + 0.7 * sin(x / 6.0)) * PX;
            gc->SetBrush(wxBrush(wxColour(0x55, 0x55, 0xff)));
            gc->DrawRectangle(x, hy + off, PX, PX);
            gc->SetBrush(wxBrush(wxColour(0x00, 0x00, 0xaa)));
            gc->DrawRectangle(x, hy + off + PX, PX, PX);                       // a darker pixel row under the line gives it body
            if(((x / PX) * 7 + (int)(m_tick / 60)) % 31 == 0) { gc->SetBrush(wxBrush(wxColour(0xff, 0xff, 0xff))); gc->DrawRectangle(x, hy + off - PX, PX, PX); }   // glint
         }
      }
      // drifting motes in the dark
      for(int i = 0; i < 20; i++)
      {
         double mx = fmod(i * 97.0 + m_tick * (0.12 + 0.03 * (i % 4)), SW), my = 44 + fmod(i * 53.0, GY - 50) - 6 * sin(m_tick * 0.02 + i);
         double a = 0.25 + 0.25 * sin(m_tick * 0.05 + i * 1.7);
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(wxColour(0x9a, 0xf0, 0xe8, (unsigned char)(255 * a * 0.5))));
         gc->DrawEllipse(mx, my, 1.6, 1.6);
      }
   }

   // ---- aged keyboard, fading into the dark
   {
      const double kw = 24, kh = SH - GY;
      int n = (int)ceil(SW / kw) + 1;
      for(int i = 0; i < n; i++)
      {
         wxGraphicsPath k = gc->CreatePath(); k.AddRoundedRectangle(i * kw + 0.5, GY, kw - 1, kh + 4, 2);
         fillPath(gc, k, gc->CreateLinearGradientBrush(0, GY, 0, SH, wxColour(0xc4, 0xc0, 0xb4), wxColour(0x5c, 0x5a, 0x56)));
      }
      for(int i = 0; i < n; i++)
      {
         int m = i % 7;
         if(m == 2 || m == 6) continue;
         double kx = (i + 1) * kw - 7;
         wxGraphicsPath k = gc->CreatePath(); k.AddRoundedRectangle(kx, GY - 1, 14, 24, 2);
         fillPath(gc, k, gc->CreateLinearGradientBrush(kx, GY, kx, GY + 24, wxColour(0x2a, 0x2a, 0x30), wxColour(0x06, 0x06, 0x08)));
      }
      wxGraphicsPath fog = gc->CreatePath(); fog.AddRectangle(0, GY - 14, SW, 22);
      
      wxGraphicsPath vig = gc->CreatePath(); vig.AddRectangle(0, GY, SW, kh + 4);
      fillPath(gc, vig, gc->CreateLinearGradientBrush(0, GY, 0, SH, wxColour(0x10, 0x10, 0x40, 60), wxColour(0x00, 0x00, 0x08, 190)));
   }

   // ---- actors (mirrored when receiving: the cube then travels right to left)
   gc->PushState();
   if(rx) { gc->Translate(SW, 0); gc->Scale(-1, 1); }

   const double feet = GY + 3;
   double walkStep = m_tick * 0.30;
   const double hover = 70;                                        // cube centre height above the keys while levitating
   const double restY = feet - 21;                                // cube centre when resting on the keys
   double x = m_x;
   WizardPose w = { walkStep, false, 0, 0, 0, 0.15, 1 };
   double cubeX = x + CUBE_AHEAD, cubeY = restY, cubeAlpha = 0, solid = 1, spin = 0.6, runes = 0, stream = 0;
   bool emberOut = false, emberIn = false; double emberT = 0;

   switch(m_phase)
   {
      case P_PICKUP:          // the spell: runes ignite, the cube rises and begins to turn
      {
         double t = (double)m_t / PICKUP_T;
         double rise = smooth((t - 0.30) / 0.60);
         w.cast = smooth(t / 0.30);
         w.orbGlow = 0.2 + 0.8 * smooth(t / 0.4);
         runes = smooth(t / 0.25);
         cubeAlpha = 1;
         cubeY = lerp(restY, feet - hover, rise);
         spin = 0.6 + 0.8 * rise;
         stream = smooth((t - 0.2) / 0.3);
         break;
      }
      case P_WALK_FWD:
         w.walking = true; w.cast = 1; w.orbGlow = 0.9;
         cubeAlpha = 1; cubeY = feet - hover + 3 * sin(m_tick * 0.12) - fabs(cos(walkStep)) * 1.2; spin = 1.4; runes = 0.0; stream = 1;
         break;
      case P_PUTDOWN:         // the spell eases off, the cube settles on the keys
      {
         double t = (double)m_t / PUTDOWN_T;
         double down = smooth(t / 0.7);
         w.cast = 1 - smooth((t - 0.7) / 0.3); w.orbGlow = 0.8 - 0.5 * smooth(t);
         cubeAlpha = 1; cubeY = lerp(feet - hover, restY, down);
         spin = lerp(1.4, 0.2, down); runes = smooth((t - 0.3) / 0.4); stream = 1 - smooth((t - 0.6) / 0.3);
         break;
      }
      case P_POOF:            // a final word: the cube comes apart into light
      {
         double t = (double)m_t / POOF_T;
         w.cast = t < 0.4 ? smooth(t / 0.15) : 1 - smooth((t - 0.4) / 0.5); w.orbGlow = t < 0.5 ? smooth(t / 0.2) : 1 - smooth((t - 0.5) / 0.5);
         solid = std::max(0.0, 1 - t / 0.5); cubeAlpha = std::max(0.0, 1 - std::max(0.0, t - 0.35) / 0.4);
         runes = 1 - smooth((t - 0.5) / 0.5); spin = 0.2 + 3.0 * t; stream = 0.6 * (1 - t);
         emberOut = true; emberT = t;
         break;
      }
      case P_WALK_BACK:
         w.walking = true; w.facing = -1; w.orbGlow = 0.1;
         break;
      case P_APPEAR:          // at the start: runes ignite, the cube is drawn out of nothing
      {
         double t = (double)m_t / APPEAR_T;
         w.cast = 0.6 * smooth(t / 0.3) * (1 - smooth((t - 0.7) / 0.3)); w.orbGlow = t < 0.5 ? smooth(t / 0.3) : 1 - 0.8 * smooth((t - 0.5) / 0.5);
         runes = smooth(t / 0.3); cubeAlpha = smooth((t - 0.2) / 0.3); solid = smooth((t - 0.5) / 0.4); spin = 0.6; stream = 0.5 * smooth(t / 0.3);
         emberIn = true; emberT = t;
         break;
      }
   }
   // palm target: toward the cube

   double palmX = x, palmY = feet - 30;
   // shadow of the cube on the keys, rune circle
   double heightFrac = std::max(0.0, std::min(1.0, (restY - cubeY) / hover));
   if(cubeAlpha > 0 || runes > 0)
   {
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(wxColour(0, 0, 0, (unsigned char)(90 * cubeAlpha * (1 - 0.5 * heightFrac)))));
      double sr = 22 - 6 * heightFrac;
      gc->DrawEllipse(cubeX - sr, feet - 2, 2 * sr, 5);
      runeCircle(gc, cubeX, feet + 1, 46, runes, m_tick * 0.05);
   }
   drawWizard(gc, x, feet, w, palmX, palmY, m_tick);
   if(w.facing > 0) tendrils(gc, palmX, palmY, cubeX, cubeY, m_tick, stream * cubeAlpha);
   if(cubeAlpha > 0) drawCube3D(gc, cubeX, cubeY, m_tick * 0.045 * spin, cubeAlpha, solid);
   if(emberOut) embers(gc, cubeX, cubeY, emberT, false);
   if(emberIn) embers(gc, cubeX, cubeY, emberT, true);
   gc->PopState();
   gc->PopState();
   };

   // ---- the other scene: a Macintosh Classic on one side of a MIDI cable, a Prophet 2000 on the other; sample cubes run along the cable
   auto drawMachines = [&](GC *gc) {
      auto R = [&](double x, double y, double w, double h, const wxColour &c) {
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(c));
         double X = floor(x / PX) * PX, Y = floor(y / PX) * PX, W = std::max((double)PX, floor((x + w) / PX) * PX - X), H = std::max((double)PX, floor((y + h) / PX) * PX - Y);
         gc->DrawRectangle(X, Y, W, H);
      };
      const wxColour K(0, 0, 0), W(255, 255, 255), G1(170, 170, 170), G2(85, 85, 85), TL(0, 170, 170), BL(85, 85, 255), MG(170, 0, 170), OR(170, 85, 0), YL(255, 255, 85), RD(255, 85, 85), GN(85, 255, 85);
      R(0, 0, SW, SH, wxColour(0, 0, 0x2a));
      for(int i = 0; i < 40; i++)                                                  // a few stars through the window
      {
         unsigned hh = (unsigned)(i + 3) * 2654435761u;
         double sx2 = (hh >> 3) % SW, sy2 = (hh >> 14) % 120;
         if(((m_tick / 12) + i) % 9) R(sx2, sy2, PX, PX, (i % 5 == 0) ? wxColour(85, 255, 255) : wxColour(120, 120, 170));
      }
      R(0, GY, SW, SH - GY, wxColour(0x55, 0x2a, 0x00));                           // the desk
      R(0, GY, SW, PX, OR);
      R(0, GY + PX * 2, SW, 1, wxColour(0x30, 0x18, 0x00));

      // ---- Macintosh Classic
      const double mx = 30, my = GY - 138;
      R(mx + 6, my, 96, 8, G1); R(mx + 6, my, 96, PX, W);                          // the top cap
      R(mx, my + 8, 108, 130, G1); R(mx, my + 8, 108, PX, W); R(mx, my + 8, PX, 130, W); R(mx + 105, my + 8, PX, 130, G2); R(mx, my + 135, 108, PX, G2);
      R(mx + 12, my + 18, 84, 66, K);                                              // the screen bezel
      const double sx0 = mx + 18, sy0 = my + 24, sw0 = 72, sh0 = 54;
      double flashMac = 0;
      const int NP = 6;
      auto cableAt = [&](double t, double &px, double &py) { px = lerp(mx + 111, 272, t); py = lerp(GY - 30, GY - 26, t) + 17 * sin(3.14159 * t); };
      double flashPro = 0;
      for(int i = 0; i < NP; i++)
      {
         double u = fmod(m_tick * 0.010 + (double)i / NP, 1.0), t = rx ? 1.0 - u : u;
         if(t > 0.93) flashPro = std::max(flashPro, (t - 0.93) / 0.07);
         if(t < 0.07) flashMac = std::max(flashMac, (0.07 - t) / 0.07);
         if(rx) { if(t > 0.93) flashPro = std::max(flashPro, 0.0); }
      }
      R(sx0, sy0, sw0, sh0, flashMac > 0.3 && !rx ? wxColour(255, 255, 255) : wxColour(0xd8, 0xf0, 0xd8));      // the screen: pale green-white
      {
         // a little waveform; while receiving it is drawn in as the data arrives
         int cols = (int)(sw0 / PX), shown = rx ? std::max(1, cols * pct / 100) : cols;
         for(int c2 = 0; c2 < shown; c2++)
         {
            double a = 0.5 * sin(c2 * 0.55 + m_tick * (rx ? 0.0 : 0.12)) + 0.35 * sin(c2 * 1.7 + 1.0) + 0.15 * sin(c2 * 3.1 + m_tick * (rx ? 0.0 : 0.05));
            double hgt = 4 + fabs(a) * 22;
            R(sx0 + c2 * PX, sy0 + 20 - hgt / 2, PX, hgt, K);
         }
         R(sx0 + 3, sy0 + sh0 - 9, sw0 - 6, 6, K); R(sx0 + 4, sy0 + sh0 - 8, sw0 - 8, 4, W);       // progress bar in a black frame
         R(sx0 + 4, sy0 + sh0 - 8, (sw0 - 8) * pct / 100.0, 4, K);
         R(sx0 + 3, sy0 + 3, 9, 8, K);                                                               // a tiny disk icon in the corner
         R(sx0 + 4, sy0 + 4, 7, 3, W);
      }
      R(mx + 14, my + 94, 80, 3, G2);                                              // the floppy slot with a disk poking out
      R(mx + 56, my + 91, 26, 9, BL); R(mx + 60, my + 91, 12, 4, G1);
      R(mx + 90, my + 92, 4, 3, ((m_tick / 10) & 1) ? GN : wxColour(0, 85, 0));
      static const wxColour rb[6] = { wxColour(85, 255, 85), wxColour(255, 255, 85), wxColour(170, 85, 0), wxColour(255, 85, 85), wxColour(170, 0, 170), wxColour(85, 85, 255) };
      for(int i = 0; i < 6; i++) R(mx + 14 + i * 2, my + 112 + i * 0, 2, 8, rb[i]);              // the rainbow
      R(mx + 14, my + 122, 80, 2, G2);
      R(mx + 100, GY - 36, 8, 12, G2);                                             // the MIDI interface plug on the side
      R(mx + 108, GY - 33, 6, 6, K);

      // ---- Prophet 2000
      const double px0 = 272, pw = 222, py0 = GY - 72;
      R(px0 - 4, py0 + 2, pw + 8, 70, K);                                          // the case
      R(px0, py0, pw, 44, wxColour(85, 85, 85));                                   // the panel
      R(px0, py0, pw / 4, 4, TL); R(px0 + pw / 4, py0, pw / 4, 4, BL); R(px0 + pw / 2, py0, pw / 4, 4, MG); R(px0 + 3 * pw / 4, py0, pw / 4, 4, OR);
      R(px0 + 10, py0 + 10, 42, 26, K);                                            // the display
      {
         static const char *digs[10] = { "111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001", "111100111001111", "111100111101111", "111001001001001", "111101111101111", "111101111001111" };
         int n = (slot >= 0 ? slot + 1 : 0);
         wxColour led = (flashPro > 0.2 ? wxColour(255, 255, 255) : wxColour(255, 85, 85));
         for(int d = 0; d < 2; d++)
         {
            int v = d == 0 ? (n / 10) % 10 : n % 10;
            if(d == 0 && n < 10) continue;
            for(int cy = 0; cy < 5; cy++) for(int cx = 0; cx < 3; cx++) if(digs[v][cy * 3 + cx] == '1') R(px0 + 13 + d * 12 + cx * PX, py0 + 14 + cy * PX, PX, PX, led);
         }
         R(px0 + 42, py0 + 13, 6, 3, rx ? RD : GN);                               // a lamp: green while it listens, red while it speaks
      }
      for(int row = 0; row < 2; row++)
         for(int c2 = 0; c2 < 8; c2++)
         {
            double bx = px0 + 62 + c2 * 19, by = py0 + 10 + row * 15;
            R(bx, by + 3, 14, 7, c2 < 4 ? TL : (c2 < 6 ? BL : MG));
            bool lit = ((m_tick / 7 + c2 * 3 + row * 5) % 11) < 2 || flashPro > 0.4;
            R(bx + 2, by, 3, 3, lit ? RD : wxColour(85, 0, 0));
         }
      R(px0, py0 + 44, pw, 24, W);                                                 // the keys
      for(double kx = px0 + 12; kx < px0 + pw - 2; kx += 12) R(kx, py0 + 44, 1, 24, G1);
      int ki = 0;
      for(double kx = px0 + 12; kx < px0 + pw - 14; kx += 12, ki++) { int m = ki % 7; if(m == 2 || m == 6) continue; R(kx - 3, py0 + 44, 7, 15, K); }

      // ---- the cable and the cubes running along it
      gc->SetBrush(*wxTRANSPARENT_BRUSH);
      for(int pass = 0; pass < 2; pass++)
      {
         wxGraphicsPath p = gc->CreatePath();
         for(int i = 0; i <= 40; i++) { double x, y; cableAt(i / 40.0, x, y); if(i == 0) p.MoveToPoint(x, y); else p.AddLineToPoint(x, y); }
         gc->SetPen(wxPen(pass == 0 ? K : G2, pass == 0 ? 6 : 2));
         gc->StrokePath(p);
      }
      static const wxColour cc[3] = { wxColour(85, 255, 255), wxColour(255, 85, 255), wxColour(255, 255, 85) };
      for(int i = 0; i < NP; i++)
      {
         double u = fmod(m_tick * 0.010 + (double)i / NP, 1.0), t = rx ? 1.0 - u : u, x, y;
         cableAt(t, x, y);
         double bob = 2 * sin(m_tick * 0.2 + i);
         R(x - 6, y - 13 + bob, 12, 12, K);                                         // a sample cube: dark outline, bright face, light top edge
         R(x - 4, y - 11 + bob, 8, 8, cc[i % 3]); R(x - 4, y - 11 + bob, 8, 2, W);
      }
      if(flashPro > 0 && !rx) { for(int k = 0; k < 4; k++) R(px0 - 8 - k * 4 * flashPro, GY - 40 - k * 5 + (k & 1) * 8, PX, PX, YL); }
      if(flashMac > 0 && rx) { for(int k = 0; k < 4; k++) R(mx + 114 + k * 4 * flashMac, GY - 40 - k * 5 + (k & 1) * 8, PX, PX, YL); }
   };

   // ---- render the stage at low resolution, reduce the palette with an ordered dither, and scale it up sharp: 16-bit look
   {
      wxBitmap lo(SW / PX, SH / PX, 24);
      {
         wxMemoryDC mdc(lo);
         GC *pg = GC::Create(mdc);
         if(pg)
         {
            pg->SetAntialiasMode(wxANTIALIAS_NONE);
            pg->Scale(1.0 / PX, 1.0 / PX);
            if(TransferDlg::scene() == 1) drawMachines(pg); else drawStage(pg);
            delete pg;
         }
      }
      wxImage img = lo.ConvertToImage();
      unsigned char *d = img.GetData();
      static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
      static const unsigned char EGA[16][3] = { {0,0,0}, {0,0,170}, {0,170,0}, {0,170,170}, {170,0,0}, {170,0,170}, {170,85,0}, {170,170,170},
                                                {85,85,85}, {85,85,255}, {85,255,85}, {85,255,255}, {255,85,85}, {255,85,255}, {255,255,85}, {255,255,255} };
      int w = img.GetWidth(), h = img.GetHeight();
      for(int y = 0; y < h; y++)
         for(int x = 0; x < w; x++)
         {
            int off = (int)(((bayer[y & 3][x & 3] + 0.5) / 16.0 - 0.5) * 30);          // ordered dither, like the old 16-colour screens
            unsigned char *px = d + (y * w + x) * 3;
            int r = px[0] + off, g = px[1] + off, b2 = px[2] + off, best = 0, bd = 1 << 30;
            for(int k = 0; k < 16; k++)
            {
               int dr = r - EGA[k][0], dg = g - EGA[k][1], db = b2 - EGA[k][2];
               int dd = dr * dr * 3 + dg * dg * 4 + db * db * 2;
               if(dd < bd) { bd = dd; best = k; }
            }
            px[0] = EGA[best][0]; px[1] = EGA[best][1]; px[2] = EGA[best][2];
         }
      wxBitmap pixelated(img);
      gc->SetInterpolationQuality(wxINTERPOLATION_NONE);
      gc->DrawBitmap(pixelated, ax, ay, SWd, SHd);
      gc->SetInterpolationQuality(wxINTERPOLATION_DEFAULT);
   }

   // ---- ornate frame, brown and gold with rivets
   {
      gc->SetBrush(*wxTRANSPARENT_BRUSH);
      gc->SetPen(wxPen(wxColour(0x5a, 0x34, 0x14), 6)); gc->DrawRectangle(ax - 4, ay - 4, SWd + 8, SHd + 8);
      gc->SetPen(wxPen(wxColour(0xe6, 0xb4, 0x44), 1.5)); gc->DrawRectangle(ax - 6.5, ay - 6.5, SWd + 13, SHd + 13);
      gc->SetPen(wxPen(wxColour(0x2a, 0x16, 0x08), 1)); gc->DrawRectangle(ax - 1, ay - 1, SWd + 2, SHd + 2);
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(wxColour(0xf4, 0xd0, 0x70)));
      for(int i = 0; i < 4; i++) { double cx = ax - 4 + (i & 1) * (SWd + 8), cy = ay - 4 + (i >> 1) * (SHd + 8); gc->DrawEllipse(cx - 3.5, cy - 3.5, 7, 7); }
   }

   // ---- the sound keys stay crisp on top: one more LED lights per sixteenth of the transfer
   gc->PushState();
   gc->Translate(ax, ay);
   {
      for(int i = 0; i < 16; i++)
      {
         double kx = i * ((SWd - 20) / 15.0), ky = SHd + 6;
         wxGraphicsPath k = gc->CreatePath(); k.AddRoundedRectangle(kx, ky, 20, 16, 2);
         fillPath(gc, k, gc->CreateLinearGradientBrush(kx, ky, kx, ky + 16, wxColour(0x34, 0x86, 0x84), wxColour(0x1c, 0x56, 0x56)));
         bool lit = total >= (i + 1) * 100 / 16 && total > 0;
         bool next = !lit && (i == total * 16 / 100) && ((m_tick / 14) & 1);
         wxGraphicsPath tri = gc->CreatePath();
         tri.MoveToPoint(kx + 3, ky + 4); tri.AddLineToPoint(kx + 3, ky + 12); tri.AddLineToPoint(kx + 8, ky + 8); tri.CloseSubpath();
         fillPath(gc, tri, wxBrush(lit ? Theme::LED_ON : (next ? wxColour(0xa0, 0x24, 0x1a) : wxColour(0x4a, 0x12, 0x14))));
         gc->SetFont(wxFont(6, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD), wxColour(0xc8, 0xc6, 0xbe));
         gc->DrawText(wxString::Format(wxT("%d"), i + 1), kx + 9.5, ky + 4);
      }
   }
   gc->PopState();

   // ---- progress bar
   {
      double by = ay + SHd + 32, bw = SWd;
      wxGraphicsPath tr = gc->CreatePath(); tr.AddRoundedRectangle(ax, by, bw, 14, 3);
      fillPath(gc, tr, wxBrush(wxColour(0x0a, 0x0a, 0x0c)));
      gc->SetPen(wxPen(wxColour(0x40, 0x44, 0x50), 1)); gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->StrokePath(tr);
      double fw = (bw - 4) * pct / 100.0;
      if(fw > 1)
      {
         wxGraphicsPath f = gc->CreatePath(); f.AddRoundedRectangle(ax + 2, by + 2, fw, 10, 2);
         fillPath(gc, f, gc->CreateLinearGradientBrush(ax, 0, ax + bw, 0, wxColour(0x2f, 0x6a, 0xc2), wxColour(0xb8, 0x2a, 0x68)));
      }
      gc->SetFont(Theme::baseFont(10, true), Theme::LEGEND);
      wxString ps = slot >= 0 ? wxString::Format(wxT("THIS SAMPLE %d%%   ALL %d%%"), pct, total) : wxString::Format(wxT("%d%%"), pct);
      double tw, th; gc->GetTextExtent(ps, &tw, &th);
      gc->DrawText(ps, ax + bw - tw, by + 20);

      // what is happening and why it takes a while
      int dots = Theme::reduceMotion() ? 3 : (m_tick / 10) % 4;
      wxString head = (rx ? wxString(wxT("RECEIVING OVER MIDI")) : wxString(wxT("SENDING OVER MIDI"))) + wxString(wxT('.'), dots);
      gc->SetFont(Theme::baseFont(11, true), wxColour(0xff, 0xdc, 0x70));
      gc->DrawText(head, ax, by + 20);
      gc->SetFont(Theme::baseFont(10, true), Theme::mutedText());
      gc->DrawText(wxT("MIDI is slow, be patient.   Bar = this sample   Keys = all"), ax, by + 40);
   }
   delete gc;
}
