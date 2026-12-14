#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <algorithm>
#include <math.h>
#include "wavedisp.h"
#include "theme.h"

static const int STRIP_H = 20;           // zoom / overview strip at the bottom
static const int FLAG_H = 14, FLAG_GAP = 2, FLAG_TOP = 3;

static const char *MARKER_TEXT[WaveDisp::M_COUNT] = { "START", "END", "SUS START", "SUS END", "REL START", "REL END" };
static const int MARKER_TIER[WaveDisp::M_COUNT] = { 0, 0, 1, 1, 2, 2 };
static bool markerIsEnd(int m) { return (m & 1) != 0; }
static wxColour markerColour(int m)
{
   switch(m)
   {
      case WaveDisp::M_START: case WaveDisp::M_END: return wxColour(0xff, 0x3a, 0x2a);
      case WaveDisp::M_SUS_START: case WaveDisp::M_SUS_END: return wxColour(0xf0, 0xc0, 0x30);
      default: return wxColour(0x3c, 0xd0, 0x6a);
   }
}

WaveDisp::WaveDisp(wxWindow *parent, wxWindowID id, const wxPoint& pos, const wxSize& size) :
   wxPanel(parent, id, pos, size, wxFULL_REPAINT_ON_RESIZE | wxWANTS_CHARS),
   hightlighttype_e(WAVEDISP_NOHIGHLIGHT), m_sample_data_u16(NULL), m_sample_words(0),
   m_display_sustain_loop(false), m_display_release_loop(false),
   m_zoom(1.0), m_view_start(0.0), m_drag(-1), m_hover(-1), m_pan(false), m_pan_anchor_start(0), m_pan_anchor_x(0),
   m_ov_drag(false), m_ov_grab(0), m_snap_zero(true), m_seam(false), m_note_time(0)
{
   for(int i = 0; i < M_COUNT; i++) m_pos[i] = 0;
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetMinSize(size);
   SetToolTip(wxT("Zoom: + / - buttons, mouse wheel or pinch. Scroll: drag the waveform or the bar below. "
                  "Drag the coloured flags to set the start, end and loop points; ZERO X makes them snap to zero crossings."));
   Bind(wxEVT_PAINT, &WaveDisp::OnPaint, this);
   Bind(wxEVT_SIZE, &WaveDisp::OnSize, this);
   Bind(wxEVT_MOUSEWHEEL, &WaveDisp::OnMouseWheel, this);
   Bind(wxEVT_MAGNIFY, &WaveDisp::OnMagnify, this);
   Bind(wxEVT_KEY_DOWN, &WaveDisp::OnKeyEvent, this);
   Bind(wxEVT_LEFT_DOWN, &WaveDisp::OnLeftDown, this);
   Bind(wxEVT_LEFT_UP, &WaveDisp::OnLeftUp, this);
   Bind(wxEVT_MOTION, &WaveDisp::OnMotion, this);
   Bind(wxEVT_LEAVE_WINDOW, &WaveDisp::OnLeave, this);
   Bind(wxEVT_MOUSE_CAPTURE_LOST, &WaveDisp::OnCaptureLost, this);
}

WaveDisp::~WaveDisp() {}

// ---------------------------------------------------------------- view maths
double WaveDisp::viewLen(void) const { return std::max(1.0, (double)m_sample_words / m_zoom); }

void WaveDisp::clampView(void)
{
   double len = viewLen();
   if(m_view_start > (double)m_sample_words - len) m_view_start = (double)m_sample_words - len;
   if(m_view_start < 0) m_view_start = 0;
}

double WaveDisp::sampleAtX(int x) const
{
   int w = std::max(1, GetClientSize().GetWidth());
   return m_view_start + (double)x * viewLen() / w;
}

int WaveDisp::xOfSample(double s) const
{
   int w = std::max(1, GetClientSize().GetWidth());
   return (int)floor((s - m_view_start) * w / viewLen() + 0.5);
}

void WaveDisp::zoomAt(double factor, double focus)
{
   if(!m_sample_words) return;
   double len = viewLen();
   double frac = (len > 0) ? (focus - m_view_start) / len : 0.5;
   double maxzoom = std::max(1.0, (double)m_sample_words / 24.0);   // down to ~24 samples across
   m_zoom = std::min(maxzoom, std::max(1.0, m_zoom * factor));
   m_view_start = focus - frac * viewLen();
   clampView();
   Refresh(false);
}

void WaveDisp::zoomIn(void)  { zoomAt(2.0, m_view_start + viewLen() / 2); }
void WaveDisp::zoomOut(void) { zoomAt(0.5, m_view_start + viewLen() / 2); }
void WaveDisp::resetZoom(void) { m_zoom = 1.0; m_view_start = 0; Refresh(false); }

// ---------------------------------------------------------------- setters
void WaveDisp::setHighlightType(hightlighttype_te type) { hightlighttype_e = type; Refresh(false); }
void WaveDisp::setSampleWords(uint32_t w) { m_sample_words = w; clampView(); Refresh(false); }
void WaveDisp::setStartPoint(uint32_t v) { m_pos[M_START] = v; Refresh(false); }
void WaveDisp::setEndPoint(uint32_t v) { m_pos[M_END] = v; Refresh(false); }
void WaveDisp::setSustainLoopStart(uint32_t v) { m_pos[M_SUS_START] = v; Refresh(false); }
void WaveDisp::setSustainLoopEnd(uint32_t v) { m_pos[M_SUS_END] = v; Refresh(false); }
void WaveDisp::setDisplaySustainLoop(bool f) { m_display_sustain_loop = f; Refresh(false); }
void WaveDisp::setReleaseLoopStart(uint32_t v) { m_pos[M_REL_START] = v; Refresh(false); }
void WaveDisp::setReleaseLoopEnd(uint32_t v) { m_pos[M_REL_END] = v; Refresh(false); }
void WaveDisp::setDisplayReleaseLoop(bool f) { m_display_release_loop = f; Refresh(false); }

// ---------------------------------------------------------------- layout
bool WaveDisp::markerActive(int m) const
{
   if(m == M_START || m == M_END) return true;
   return hightlighttype_e != WAVEDISP_NOHIGHLIGHT;       // loops only exist in the sound editor
}

wxRect WaveDisp::stripRect(void) const
{
   wxSize s = GetClientSize();
   return wxRect(0, s.GetHeight() - STRIP_H, s.GetWidth(), STRIP_H);
}

wxRect WaveDisp::btnRect(int i) const
{
   static const int X[6] = { 62, 88, 114, 156, 222, 312 }, Wd[6] = { 24, 24, 36, 60, 84, 60 };
   wxRect st = stripRect();
   return wxRect(st.x + X[i], st.y + 2, Wd[i], STRIP_H - 4);
}

wxRect WaveDisp::overviewRect(void) const
{
   wxRect st = stripRect();
   int x0 = btnRect(5).GetRight() + 12;
   int hint = st.width > 820 ? 330 : 0;                       // room for the hint text on wide displays
   return wxRect(x0, st.y + 4, std::max(10, st.width - x0 - 8 - hint), STRIP_H - 8);
}

wxRect WaveDisp::flagRectDC(int m) const
{
   wxClientDC dc(const_cast<WaveDisp*>(this));
   wxFont f(8, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
   dc.SetFont(f);
   wxSize ts = dc.GetTextExtent(wxString::FromUTF8(MARKER_TEXT[m]));
   int fw = ts.GetWidth() + 10;
   int x = xOfSample((double)m_pos[m]);
   int w = GetClientSize().GetWidth();
   int fx = markerIsEnd(m) ? x - fw + 1 : x;
   if(fx < 0) fx = 0;
   if(fx + fw > w) fx = w - fw;
   return wxRect(fx, FLAG_TOP + MARKER_TIER[m] * (FLAG_H + FLAG_GAP), fw, FLAG_H);
}

int WaveDisp::hitMarker(const wxPoint &p) const
{
   if(!m_handler || !m_sample_words) return -1;
   if(p.y >= stripRect().y) return -1;
   for(int m = M_COUNT - 1; m >= 0; m--)                  // flags first
      if(markerActive(m) && flagRectDC(m).Contains(p)) return m;
   int best = -1, bestd = 7;
   // prefer the markers of the selected edit mode when several lines coincide
   static const int order_whole[M_COUNT] = { M_START, M_END, M_SUS_START, M_SUS_END, M_REL_START, M_REL_END };
   static const int order_sus[M_COUNT] = { M_SUS_START, M_SUS_END, M_START, M_END, M_REL_START, M_REL_END };
   static const int order_rel[M_COUNT] = { M_REL_START, M_REL_END, M_START, M_END, M_SUS_START, M_SUS_END };
   const int *ord = hightlighttype_e == WAVEDISP_SUSTAINLOOP ? order_sus : (hightlighttype_e == WAVEDISP_RELEASELOOP ? order_rel : order_whole);
   for(int k = 0; k < M_COUNT; k++)
   {
      int m = ord[k];
      if(!markerActive(m)) continue;
      int d = abs(xOfSample((double)m_pos[m]) - p.x);
      if(d < bestd) { bestd = d; best = m; }
   }
   return best;
}

// nearest rising zero crossing (sample below the centre followed by one above it) within radius samples
uint32_t WaveDisp::snapToZero(uint32_t v, double radius) const
{
   if(!m_sample_data_u16 || m_sample_words < 3) return v;
   int r = std::max(2, (int)radius);
   int lo = std::max(1, (int)v - r), hi = std::min((int)m_sample_words - 1, (int)v + r);
   int best = -1, bestd = 1 << 30;
   for(int i = lo; i <= hi; i++)
   {
      if(m_sample_data_u16[i - 1] <= 2048 && m_sample_data_u16[i] > 2048)
      {
         int d = abs(i - (int)v);
         if(d < bestd) { bestd = d; best = i; }
      }
   }
   return best >= 0 ? (uint32_t)best : v;
}

uint32_t WaveDisp::clampValue(int m, double s) const
{
   double hi = (double)m_sample_words;
   if(m != M_END) hi = std::max(0.0, hi - 1);
   if(s < 0) s = 0;
   if(s > hi) s = hi;
   return (uint32_t)floor(s + 0.5);
}

// ---------------------------------------------------------------- painting
void WaveDisp::OnPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
   if(!gc) return;
   wxSize sz = GetClientSize();
   int W = sz.GetWidth(), H = sz.GetHeight();
   int AH = H - STRIP_H;                                   // wave area height
   double cy = AH / 2.0;

   gc->SetPen(*wxTRANSPARENT_PEN);
   gc->SetBrush(wxBrush(wxColour(2, 7, 4)));
   gc->DrawRectangle(0, 0, W, H);
   {  // the glass of a vector scope: a soft green bloom in the middle, darker toward the edges
      gc->SetBrush(gc->CreateRadialGradientBrush(W / 2.0, AH / 2.0, W / 2.0, AH / 2.0, std::max(W * 0.62, (double)AH), wxColour(0x08, 0x30, 0x16, 70), wxColour(0x02, 0x07, 0x04, 0)));
      gc->DrawRectangle(0, 0, W, AH);
   }
   {  // a faint phosphor graticule behind the beam
      gc->SetPen(wxPen(wxColour(0x16, 0x52, 0x2c, 70), 1));
      for(int k = 1; k < 4; k++) gc->StrokeLine(0, AH * k / 4.0, W, AH * k / 4.0);
      for(int k = 1; k < 16; k++) gc->StrokeLine(W * k / 16.0, 0, W * k / 16.0, AH);
   }

   if(m_sample_words)
   {
      double vs = m_view_start, vl = viewLen();
      double ppx = W / vl;                                 // pixels per sample

      // shaded regions
      auto shade = [&](uint32_t a, uint32_t b, const wxColour &c) {
         double x0 = (a - vs) * ppx, x1 = (b - vs) * ppx;
         x0 = std::max(0.0, x0); x1 = std::min((double)W, x1);
         if(x1 > x0) { gc->SetBrush(wxBrush(c)); gc->DrawRectangle(x0, 0, x1 - x0, AH); }
      };
      {  // translucent bands: sample range (blue-grey), sustain loop (amber), release loop (green); the selected one is stronger
         bool whole = hightlighttype_e == WAVEDISP_SAMPLERANGE || hightlighttype_e == WAVEDISP_NOHIGHLIGHT;
         shade(m_pos[M_START], m_pos[M_END], wxColour(0x20, 0xff, 0x70, whole ? 5 : 3));
         if(hightlighttype_e != WAVEDISP_NOHIGHLIGHT)
         {
            bool sus = hightlighttype_e == WAVEDISP_SUSTAINLOOP, rel = hightlighttype_e == WAVEDISP_RELEASELOOP;
            shade(m_pos[M_SUS_START], m_pos[M_SUS_END], wxColour(0xf0, 0xc0, 0x30, (sus ? 110 : 42) * (m_display_sustain_loop ? 10 : 6) / 10));
            shade(m_pos[M_REL_START], m_pos[M_REL_END], wxColour(0x3c, 0xd0, 0x6a, (rel ? 110 : 42) * (m_display_release_loop ? 10 : 6) / 10));
         }
      }

      // centre line
      gc->SetPen(wxPen(wxColour(0x20, 0xff, 0x60, 30), 5)); gc->StrokeLine(0, cy, W, cy);
      gc->SetPen(wxPen(wxColour(0x2a, 0xd0, 0x5a, 120), 1)); gc->StrokeLine(0, cy, W, cy);

      // zero crossings (rising): small ticks on the centre line once zoomed in far enough to use them
      if(m_snap_zero && m_sample_data_u16 && ppx >= 0.25)
      {
         gc->SetPen(wxPen(wxColour(0x3d, 0xb0, 0xaa), 1));
         uint32_t i0 = (uint32_t)std::max(1.0, floor(vs)), i1 = (uint32_t)std::min((double)m_sample_words, ceil(vs + vl) + 1);
         for(uint32_t i = i0; i < i1; i++)
            if(m_sample_data_u16[i - 1] <= 2048 && m_sample_data_u16[i] > 2048)
            {
               double x = (i - vs) * ppx;
               gc->StrokeLine(x, cy - 6, x, cy + 6);
            }
      }

      // waveform
      if(m_sample_data_u16)
      {
         double amp = AH / 2.0 - 3;
         auto yOf = [&](uint16_t v) { return cy - ((double)v - 2048.0) / 2048.0 * amp; };
         // drawn like a green laser: a wide soft halo, a bright body and a hot white-green core
         auto beam = [&](const wxGraphicsPath &path, double k = 1.0) {
            static const struct { double w; unsigned char r, g, b, a; } pass[5] = {
               { 13.0, 0x00, 0xff, 0x30, 16 }, { 7.0, 0x10, 0xff, 0x40, 40 }, { 3.6, 0x30, 0xff, 0x60, 130 }, { 1.8, 0x90, 0xff, 0xa8, 230 }, { 1.0, 0xf0, 0xff, 0xf4, 255 } };
            for(const auto &ps : pass) { wxPen pn(wxColour(ps.r, ps.g, ps.b, (unsigned char)(ps.a * k)), (int)(ps.w + 0.5)); pn.SetCap(wxCAP_ROUND); pn.SetJoin(wxJOIN_ROUND); gc->SetPen(pn); gc->StrokePath(path); }
         };
         double spp = vl / W;                               // samples per pixel
         if(spp >= 1.0)
         {
            // zoomed out: the beam scribbles up and down through every column, like a laser on a scope
            wxGraphicsPath trace = gc->CreatePath(), top = gc->CreatePath(), bot = gc->CreatePath();
            bool first = true, up = true;
            for(int x = 0; x < W; x++)
            {
               uint32_t i0 = (uint32_t)(vs + x * spp), i1 = (uint32_t)(vs + (x + 1) * spp);
               if(i1 <= i0) i1 = i0 + 1;
               if(i0 >= m_sample_words) break;
               if(i1 > m_sample_words) i1 = m_sample_words;
               uint16_t mn = 4095, mx = 0;
               for(uint32_t i = i0; i < i1; i++) { uint16_t v = m_sample_data_u16[i]; if(v < mn) mn = v; if(v > mx) mx = v; }
               double ya = yOf(mx), yb = yOf(mn);
               if(yb - ya < 1.0) yb = ya + 1.0;
               double y1 = up ? ya : yb, y2 = up ? yb : ya;
               if(first) { trace.MoveToPoint(x + 0.2, y1); top.MoveToPoint(x + 0.5, ya); bot.MoveToPoint(x + 0.5, yb); first = false; }
               else { trace.AddLineToPoint(x + 0.2, y1); top.AddLineToPoint(x + 0.5, ya); bot.AddLineToPoint(x + 0.5, yb); }
               trace.AddLineToPoint(x + 0.8, y2);
               up = !up;
            }
            beam(trace, 0.16);                                    // the shimmer inside
            beam(top); beam(bot);                                 // the two bright edges of the beam
         }
         else
         {
            wxGraphicsPath path = gc->CreatePath();
            uint32_t i0 = (uint32_t)std::max(0.0, floor(vs) - 1), i1 = (uint32_t)std::min((double)m_sample_words, ceil(vs + vl) + 1);
            bool first = true;
            for(uint32_t i = i0; i < i1; i++)
            {
               double x = (i - vs) * ppx, y = yOf(m_sample_data_u16[i]);
               if(first) { path.MoveToPoint(x, y); first = false; } else path.AddLineToPoint(x, y);
            }
            beam(path);
            if(ppx >= 5)                                   // individual samples when zoomed far in
            {
               gc->SetPen(*wxTRANSPARENT_PEN);
               gc->SetBrush(wxBrush(wxColour(0xd0, 0xff, 0xdc)));
               for(uint32_t i = i0; i < i1; i++)
                  gc->DrawRectangle((i - vs) * ppx - 1.5, yOf(m_sample_data_u16[i]) - 1.5, 3, 3);
            }
         }
      }

      // the beam's bright head where the sample ends, and a hint of scan lines across the glass
      if(m_sample_data_u16 && m_sample_words > 1)
      {
         double hx = ((double)m_sample_words - 1 - vs) * ppx;
         if(hx >= 0 && hx <= W + 20)
         {
            double hy = cy - ((double)m_sample_data_u16[m_sample_words - 1] - 2048.0) / 2048.0 * (AH / 2.0 - 3);
            gc->SetPen(*wxTRANSPARENT_PEN);
            gc->SetBrush(gc->CreateRadialGradientBrush(hx, hy, hx, hy, 16, wxColour(0xd8, 0xff, 0xe4, 230), wxColour(0x10, 0xff, 0x50, 0)));
            gc->DrawEllipse(hx - 16, hy - 16, 32, 32);
         }
      }
      gc->SetPen(wxPen(wxColour(0, 0, 0, 38), 1));
      for(int ly = 1; ly < AH; ly += 3) gc->StrokeLine(0, ly, W, ly);

      // marker lines
      for(int m = 0; m < M_COUNT; m++)
      {
         if(!markerActive(m)) continue;
         int x = xOfSample((double)m_pos[m]);
         if(x < -2 || x > W + 2) continue;
         bool dim = (m == M_SUS_START || m == M_SUS_END) ? !m_display_sustain_loop : ((m == M_REL_START || m == M_REL_END) ? !m_display_release_loop : false);
         wxColour c = markerColour(m);
         if(dim) c = wxColour(c.Red() / 2, c.Green() / 2, c.Blue() / 2);
         gc->SetPen(wxPen(c, (m == m_drag || m == m_hover) ? 2 : 1));
         gc->StrokeLine(x + 0.5, 0, x + 0.5, AH);
      }
      // flags with legends (drawn last so they stay readable)
      wxFont f(8, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
      gc->SetFont(f, wxColour(10, 10, 12));
      for(int m = 0; m < M_COUNT; m++)
      {
         if(!markerActive(m)) continue;
         int x = xOfSample((double)m_pos[m]);
         if(x < -60 || x > W + 60) continue;
         wxRect r = flagRectDC(m);
         bool dim = (m == M_SUS_START || m == M_SUS_END) ? !m_display_sustain_loop : ((m == M_REL_START || m == M_REL_END) ? !m_display_release_loop : false);
         wxColour c = markerColour(m);
         if(dim) c = wxColour(c.Red() * 6 / 10, c.Green() * 6 / 10, c.Blue() * 6 / 10);
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(wxBrush(c));
         gc->DrawRoundedRectangle(r.x, r.y, r.width, r.height, 2);
         if(m == m_drag || m == m_hover)
         {
            gc->SetPen(wxPen(*wxWHITE, 1)); gc->SetBrush(*wxTRANSPARENT_BRUSH);
            gc->DrawRoundedRectangle(r.x, r.y, r.width, r.height, 2);
         }
         double tw, th; gc->GetTextExtent(wxString::FromUTF8(MARKER_TEXT[m]), &tw, &th);
         gc->DrawText(wxString::FromUTF8(MARKER_TEXT[m]), r.x + (r.width - tw) / 2, r.y + (r.height - th) / 2);
      }
   }
   else
   {
      gc->SetPen(wxPen(wxColour(0x2a, 0x6a, 0x4a), 1));
      gc->StrokeLine(0, cy, W, cy);
   }

   // ---- the loop seam: the end of the sustain loop joined to its start. a smooth join means no click.
   if(m_seam && m_sample_data_u16 && hightlighttype_e != WAVEDISP_NOHIGHLIGHT && m_pos[M_SUS_END] > m_pos[M_SUS_START] + 8)
   {
      const int N = 96;
      double bw = std::min(220.0, W * 0.4), bh = 78, bx = W - bw - 10, by = AH - bh - 8;
      wxGraphicsPath box = gc->CreatePath(); box.AddRoundedRectangle(bx, by, bw, bh, 4);
      gc->SetPen(wxPen(wxColour(0xf0, 0xc0, 0x30), 1)); gc->SetBrush(wxBrush(wxColour(6, 6, 10, 235))); gc->DrawPath(box);
      uint32_t E = m_pos[M_SUS_END], S = m_pos[M_SUS_START];
      wxGraphicsPath p = gc->CreatePath(); bool first = true;
      for(int k = 0; k < 2 * N; k++)
      {
         int64_t idx = k < N ? (int64_t)E - N + k : (int64_t)S + (k - N);
         if(idx < 0 || idx >= (int64_t)m_sample_words) continue;
         double x = bx + 6 + (bw - 12) * k / (2.0 * N - 1), y = by + bh / 2 - ((double)m_sample_data_u16[idx] - 2048) / 2048 * (bh / 2 - 8);
         if(first) { p.MoveToPoint(x, y); first = false; } else p.AddLineToPoint(x, y);
      }
      gc->SetPen(wxPen(wxColour(0xd8, 0xee, 0xec), 1.5)); gc->StrokePath(p);
      gc->SetPen(wxPen(wxColour(0xf0, 0xc0, 0x30), 1)); wxGraphicsPath mid = gc->CreatePath(); mid.MoveToPoint(bx + bw / 2, by + 4); mid.AddLineToPoint(bx + bw / 2, by + bh - 4); gc->StrokePath(mid);
      gc->SetFont(wxFont(11, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD), wxColour(0xf0, 0xc0, 0x30));
      gc->DrawText(wxT("LOOP SEAM  end \u2192 start"), bx + 8, by + 2);
   }

   // ---- bottom strip: zoom readout, - + fit, overview bar
   wxRect st = stripRect();
   gc->SetPen(*wxTRANSPARENT_PEN);
   gc->SetBrush(wxBrush(wxColour(0x15, 0x15, 0x17)));
   gc->DrawRectangle(st.x, st.y, st.width, st.height);
   {
      wxFont f(8, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
      gc->SetFont(f, wxColour(0xc8, 0xc8, 0xcc));
      gc->DrawText(wxString::Format(wxT("ZOOM ×%g"), m_zoom), st.x + 6, st.y + 4);
      static const wxChar *lab[6] = { wxT("−"), wxT("+"), wxT("FIT"), wxT("ZERO X"), wxT("FIND LOOP"), wxT("SEAM") };
      for(int i = 0; i < 6; i++)
      {
         wxRect b = btnRect(i);
         bool on = (i == 3 && m_snap_zero) || (i == 5 && m_seam);
         wxColour tealc(0x3d, 0xb0, 0xaa), amber(0xd0, 0x8a, 0x2a);
         wxColour edge = i == 4 ? amber : tealc, txt = i == 4 ? wxColour(0xf0, 0xc0, 0x60) : wxColour(0xd8, 0xe4, 0xe4);
         wxGraphicsBrush fillb = gc->CreateLinearGradientBrush(b.x, b.y, b.x, b.y + b.height,
            on ? wxColour(0x4a, 0xc4, 0xbd) : wxColour(0x2e, 0x32, 0x38), on ? wxColour(0x2c, 0x8c, 0x87) : wxColour(0x1c, 0x1f, 0x24));
         gc->SetBrush(fillb);
         gc->SetPen(wxPen(on ? wxColour(0x8a, 0xf0, 0xe8) : edge.ChangeLightness(on ? 100 : 70), 1));
         gc->DrawRoundedRectangle(b.x + 0.5, b.y + 0.5, b.width - 1, b.height - 1, 5);
         if(!on) { gc->SetPen(wxPen(wxColour(255, 255, 255, 26), 1)); gc->StrokeLine(b.x + 5, b.y + 2, b.x + b.width - 5, b.y + 2); }   // top highlight
         gc->SetFont(wxFont(i < 2 ? 14 : 11, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD), on ? wxColour(0x06, 0x1a, 0x1a) : txt);
         double tw, th; gc->GetTextExtent(lab[i], &tw, &th);
         gc->DrawText(lab[i], b.x + (b.width - tw) / 2, b.y + (b.height - th) / 2);
      }
      // the "−" button zooms out, "+" zooms in (the labels read left to right as out / in)
      wxRect ov = overviewRect();
      gc->SetBrush(wxBrush(wxColour(0x2a, 0x2a, 0x30)));
      gc->DrawRectangle(ov.x, ov.y, ov.width, ov.height);
      if(m_sample_words)
      {
         double tf = (double)ov.width / m_sample_words;
         double tx = ov.x + m_view_start * tf, tw = std::max(6.0, viewLen() * tf);
         // markers on the overview
         for(int m = 0; m < M_COUNT; m++)
         {
            if(!markerActive(m)) continue;
            gc->SetPen(wxPen(markerColour(m), 1));
            double mx = ov.x + m_pos[m] * tf;
            gc->StrokeLine(mx, ov.y, mx, ov.y + ov.height);
         }
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(wxBrush(wxColour(0x3d, 0xb0, 0xaa, 150)));
         gc->DrawRectangle(tx, ov.y - 1, tw, ov.height + 2);
         gc->SetPen(wxPen(wxColour(0x3d, 0xb0, 0xaa), 1));
         gc->SetBrush(*wxTRANSPARENT_BRUSH);
         gc->DrawRectangle(tx, ov.y - 1, tw, ov.height + 2);
      }
      if(!m_note.empty() && (wxGetLocalTimeMillis() - m_note_time) < 6000)
      {
         gc->SetFont(wxFont(12, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD), wxColour(0xf0, 0xc0, 0x30));
         gc->DrawText(m_note, ov.GetRight() + 12, st.y + 3);
      }
      else if(st.width > 1000)
      {
         gc->SetFont(wxFont(11, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL), Theme::mutedText());
         gc->DrawText(wxT("Wheel / pinch: zoom  \u00b7  Drag wave or bar: scroll  \u00b7  Drag the flags: set points"), ov.GetRight() + 12, st.y + 4);
      }
   }
   delete gc;
}

void WaveDisp::OnSize(wxSizeEvent &event) { Refresh(false); event.Skip(); }

// ---------------------------------------------------------------- input
void WaveDisp::updateCursor(const wxPoint &p)
{
   int h = hitMarker(p);
   if(h != m_hover) { m_hover = h; Refresh(false); }
   if(h >= 0) SetCursor(wxCursor(wxCURSOR_SIZEWE));
   else if(stripRect().Contains(p) && (btnRect(0).Contains(p) || btnRect(1).Contains(p) || btnRect(2).Contains(p) || btnRect(3).Contains(p) || btnRect(4).Contains(p) || btnRect(5).Contains(p))) SetCursor(wxCursor(wxCURSOR_HAND));
   else if(m_zoom > 1.0 && p.y < stripRect().y) SetCursor(wxCursor(wxCURSOR_OPEN_HAND));
   else SetCursor(wxNullCursor);
}

void WaveDisp::OnLeftDown(wxMouseEvent &event)
{
   SetFocus();
   wxPoint p = event.GetPosition();
   if(stripRect().Contains(p))
   {
      if(btnRect(0).Contains(p)) { zoomOut(); return; }
      if(btnRect(1).Contains(p)) { zoomIn(); return; }
      if(btnRect(2).Contains(p)) { resetZoom(); return; }
      if(btnRect(3).Contains(p)) { m_snap_zero = !m_snap_zero; Refresh(false); return; }
      if(btnRect(4).Contains(p)) { if(onFindLoop) onFindLoop(); return; }
      if(btnRect(5).Contains(p)) { m_seam = !m_seam; Refresh(false); return; }
      wxRect ov = overviewRect();
      if(ov.Contains(p) && m_sample_words)
      {
         double tf = (double)ov.width / m_sample_words;
         double s = (p.x - ov.x) / tf;
         if(s < m_view_start || s > m_view_start + viewLen()) { m_view_start = s - viewLen() / 2; clampView(); }
         m_ov_drag = true; m_ov_grab = s - m_view_start;
         CaptureMouse(); Refresh(false);
      }
      return;
   }
   int h = hitMarker(p);
   if(h >= 0)
   {
      m_drag = h;
      CaptureMouse();
      Refresh(false);
      return;
   }
   if(m_zoom > 1.0)
   {
      m_pan = true; m_pan_anchor_x = p.x; m_pan_anchor_start = m_view_start;
      CaptureMouse();
      SetCursor(wxCursor(wxCURSOR_CLOSED_HAND));
   }
}

void WaveDisp::OnMotion(wxMouseEvent &event)
{
   wxPoint p = event.GetPosition();
   if(m_drag >= 0 && event.LeftIsDown())
   {
      uint32_t v = clampValue(m_drag, sampleAtX(p.x));
      if(m_snap_zero) v = clampValue(m_drag, snapToZero(v, 10.0 * viewLen() / std::max(1, GetClientSize().GetWidth())));
      if(m_handler) m_handler(m_drag, v);
      return;
   }
   if(m_ov_drag && event.LeftIsDown())
   {
      wxRect ov = overviewRect();
      double tf = (double)ov.width / std::max<uint32_t>(1, m_sample_words);
      m_view_start = (p.x - ov.x) / tf - m_ov_grab;
      clampView(); Refresh(false);
      return;
   }
   if(m_pan && event.LeftIsDown())
   {
      m_view_start = m_pan_anchor_start - (double)(p.x - m_pan_anchor_x) * viewLen() / std::max(1, GetClientSize().GetWidth());
      clampView(); Refresh(false);
      return;
   }
   updateCursor(p);
}

void WaveDisp::OnLeftUp(wxMouseEvent &event)
{
   if(HasCapture()) ReleaseMouse();
   m_drag = -1; m_pan = false; m_ov_drag = false;
   Refresh(false);
   updateCursor(event.GetPosition());
}

void WaveDisp::OnCaptureLost(wxMouseCaptureLostEvent &) { m_drag = -1; m_pan = false; m_ov_drag = false; Refresh(false); }

void WaveDisp::OnLeave(wxMouseEvent &event)
{
   if(m_hover != -1 && m_drag < 0) { m_hover = -1; Refresh(false); }
   event.Skip();
}

void WaveDisp::OnMouseWheel(wxMouseEvent &event)
{
   if(!m_sample_words) return;
   double rot = event.GetWheelRotation();
   double delta = event.GetWheelDelta() ? event.GetWheelDelta() : 120;
   if(event.GetWheelAxis() == wxMOUSE_WHEEL_HORIZONTAL || event.ShiftDown())
   {
      m_view_start += (rot / delta) * viewLen() * 0.08 * (event.GetWheelAxis() == wxMOUSE_WHEEL_HORIZONTAL ? 1 : -1);
      clampView(); Refresh(false);
      return;
   }
   double f = pow(1.25, rot / delta);                      // scroll up: zoom in
   zoomAt(f, sampleAtX(event.GetPosition().x));
}

void WaveDisp::OnMagnify(wxMouseEvent &event)
{
   zoomAt(1.0 + event.GetMagnification() * 2.0, sampleAtX(event.GetPosition().x));
}

void WaveDisp::OnKeyEvent(wxKeyEvent &event)
{
   int k = event.GetKeyCode();
   if(k == '+' || k == '=' || k == WXK_NUMPAD_ADD) zoomIn();
   else if(k == '-' || k == WXK_NUMPAD_SUBTRACT) zoomOut();
   else if(k == '0') resetZoom();
   else event.Skip();
}
