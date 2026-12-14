#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/wrapsizer.h>
#include <algorithm>
#include <math.h>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "audio.h"
#include "midi.h"
#include "main.h"
#include "disk440.h"
#include "studio440dlg.h"
#include "s440widgets.h"
#include "samplehost.h"
#include "voice440.h"
#include "eqdlg.h"
#include "blenddlg.h"
#include "recorddlg.h"
#include "sampleeditor440.h"

static wxString noteName(int key)
{
   static const char *N[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
   int midi = key + 21; return wxString::Format(wxT("%s%d"), wxString::FromUTF8(N[midi % 12]), midi / 12 - 2);
}

// ---- the waveform ---------------------------------------------------------------------------------------------------------------------------------------

class WaveView440 : public wxPanel
{
public:
   long viewStart = 0, viewLen = 0;           // what is shown, in words
   long selA = -1, selB = -1;                 // the selection (words), -1 = none
   bool snapZero = false;

   WaveView440(wxWindow *p, SampleEditor440 *ed) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(900, 210)), m_ed(ed), m_drag(0), m_marker(-1), m_hoverX(-1)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(640, 210));
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); paint(dc); });
      Bind(wxEVT_LEFT_DOWN, &WaveView440::onDown, this); Bind(wxEVT_LEFT_UP, &WaveView440::onUp, this); Bind(wxEVT_MOTION, &WaveView440::onMove, this);
      Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent &) { long n = len(); if(n > 1) { selA = 0; selB = n - 1; Refresh(); notify(); } });
      Bind(wxEVT_MOUSEWHEEL, &WaveView440::onWheel, this);
      Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) { m_hoverX = -1; Refresh(); });
      Bind(wxEVT_SIZE, [this](wxSizeEvent &e) { Refresh(); e.Skip(); });
   }
   long len(void) const;
   void fit(void) { viewStart = 0; viewLen = std::max(1L, len()); Refresh(); }
   void zoom(double factor, double centre = 0.5)
   {
      long n = len(); if(n < 2) return; if(viewLen <= 0) viewLen = n;
      long nl = std::max(32L, std::min(n, (long)(viewLen * factor)));
      long c = viewStart + (long)(viewLen * centre); viewStart = c - (long)(nl * centre); viewLen = nl; clampView(); Refresh();
   }
   void zoomSelection(void) { if(selA >= 0 && selB > selA) { viewStart = selA; viewLen = std::max(32L, selB - selA + 1); clampView(); Refresh(); } }
   void clampView(void) { long n = len(); if(viewLen > n) viewLen = n; if(viewLen < 1) viewLen = 1; if(viewStart < 0) viewStart = 0; if(viewStart + viewLen > n) viewStart = n - viewLen; }
   std::function<void()> onSelection;
private:
   SampleEditor440 *m_ed; int m_drag, m_marker; long m_anchor = 0; int m_hoverX;
   static const int RULER = 20;

   void notify(void) { if(onSelection) onSelection(); }
   long xToWord(int x) const { int w = GetClientSize().x - 8; return viewStart + (long)((double)(x - 4) / std::max(1, w) * viewLen); }
   int wordToX(long i) const { int w = GetClientSize().x - 8; return 4 + (int)((double)(i - viewStart) / std::max(1L, viewLen) * w); }
   long snap(long i) const;
   int markerAt(int x) const;
   void onDown(wxMouseEvent &e)
   {
      if(len() < 2) return; SetFocus(); int x = e.GetX(); int m = markerAt(x);
      if(m >= 0) { m_drag = 2; m_marker = m; CaptureMouse(); return; }
      m_drag = 1; m_anchor = std::max(0L, std::min(len() - 1, xToWord(x))); selA = selB = -1; CaptureMouse(); Refresh();
   }
   void onMove(wxMouseEvent &e)
   {
      m_hoverX = e.GetX(); long n = len();
      if(m_drag == 1 && n > 1) { long c = std::max(0L, std::min(n - 1, xToWord(e.GetX()))); if(c != m_anchor) { selA = std::min(m_anchor, c); selB = std::max(m_anchor, c); } else selA = selB = -1; }
      else if(m_drag == 2 && n > 1)
      {
         long c = snap(std::max(0L, std::min(n - 1, xToWord(e.GetX())))); int pad = m_ed->pad();
         Studio440Panel *o = m_ed->m_owner;
         // keep start <= end for the play and the loop points
         if(m_marker == 0) c = std::min(c, (long)o->padPoint(pad, 1)); else if(m_marker == 1) c = std::max(c, (long)o->padPoint(pad, 0));
         else if(m_marker == 2) c = std::min(c, (long)o->padPoint(pad, 3)); else c = std::max(c, (long)o->padPoint(pad, 2));
         o->setPadPoint(pad, m_marker, (uint32_t)c);
      }
      else SetCursor(markerAt(e.GetX()) >= 0 ? wxCursor(wxCURSOR_SIZEWE) : wxCursor(wxCURSOR_CROSS));
      Refresh();
   }
   void onUp(wxMouseEvent &) { if(m_drag && HasCapture()) ReleaseMouse(); m_drag = 0; m_marker = -1; notify(); Refresh(); }
   void onWheel(wxMouseEvent &e)
   {
      long n = len(); if(n < 2) return; if(viewLen <= 0) viewLen = n;
      if(e.GetWheelAxis() == wxMOUSE_WHEEL_HORIZONTAL || e.ShiftDown()) { viewStart += (long)(-e.GetWheelRotation() * viewLen / 400.0); clampView(); Refresh(); return; }
      double centre = std::max(0.0, std::min(1.0, (double)(e.GetX() - 4) / std::max(1, GetClientSize().x - 8)));
      zoom(e.GetWheelRotation() > 0 ? 0.8 : 1.25, centre);
   }
   void paint(wxAutoBufferedPaintDC &dc);
};

long WaveView440::len(void) const { int p = m_ed->pad(); return p ? (long)m_ed->m_owner->padData(p).size() : 0; }

long WaveView440::snap(long i) const
{
   if(!snapZero) return i;
   int p = m_ed->pad(); if(!p) return i; const std::vector<uint16_t> &d = m_ed->m_owner->padData(p); long n = (long)d.size();
   for(long k = 0; k < 400; k++)
      for(int sgn = -1; sgn <= 1; sgn += 2)
      {
         long j = i + sgn * k; if(j < 1 || j >= n) continue;
         if(((int)d[j - 1] - 2048 <= 0 && (int)d[j] - 2048 > 0) || ((int)d[j - 1] - 2048 >= 0 && (int)d[j] - 2048 < 0)) return j;
      }
   return i;
}

int WaveView440::markerAt(int x) const
{
   int p = m_ed->pad(); if(!p) return -1;
   int best = -1, bd = 7;
   for(int f = 0; f < 4; f++) { if(f >= 2 && !m_ed->m_owner->padLoopOn(p)) continue; int mx = wordToX((long)m_ed->m_owner->padPoint(p, f)); int d = abs(mx - x); if(d < bd) { bd = d; best = f; } }
   return best;
}

void WaveView440::paint(wxAutoBufferedPaintDC &dc)
{
   wxSize s = GetClientSize(); int p = m_ed->pad();
   dc.SetBrush(wxBrush(wxColour(0x50, 0x50, 0x54))); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRoundedRectangle(0, 0, s.x, s.y, 3);
   dc.SetBrush(wxBrush(wxColour(0, 0, 0))); dc.DrawRectangle(3, 3, s.x - 6, s.y - 6);
   if(!p) return;
   const std::vector<uint16_t> &d = m_ed->m_owner->padData(p); long n = (long)d.size(); if(n < 2) return;
   if(viewLen <= 0 || viewLen > n) { viewLen = n; viewStart = 0; }
   clampView();
   unsigned hz = m_ed->m_owner->padRate(p) ? m_ed->m_owner->padRate(p) : 31250;
   const int x0 = 4, W = s.x - 8, top = RULER + 3, bot = s.y - 6, mid = (top + bot) / 2, amp = (bot - top) / 2 - 2;

   // ruler: time
   double secPerView = (double)viewLen / hz; double step = 1e-3; static const double steps[] = { 1e-3, 2e-3, 5e-3, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10 };
   for(double st : steps) { step = st; if(secPerView / st < 12) break; }
   dc.SetFont(wxFont(wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE))); dc.SetTextForeground(OLED_DIM); dc.SetPen(wxPen(wxColour(0x50, 0x24, 0x20), 1));
   for(double t = ceil((double)viewStart / hz / step) * step; t < (double)(viewStart + viewLen) / hz; t += step)
   {
      int x = wordToX((long)(t * hz)); dc.DrawLine(x, RULER - 5, x, RULER);
      dc.DrawText(step < 0.01 ? wxString::Format(wxT("%.0fms"), t * 1000) : wxString::Format(wxT("%.2fs"), t), x + 2, 3);
   }
   // centre line and faint level lines
   dc.SetPen(wxPen(wxColour(0x3a, 0x12, 0x10), 1)); dc.DrawLine(x0, mid, x0 + W, mid); dc.DrawLine(x0, mid - amp / 2, x0 + W, mid - amp / 2); dc.DrawLine(x0, mid + amp / 2, x0 + W, mid + amp / 2);

   // loop region
   bool loopOn = m_ed->m_owner->padLoopOn(p);
   long ps = (long)m_ed->m_owner->padPoint(p, 0), pe = (long)m_ed->m_owner->padPoint(p, 1), ls = (long)m_ed->m_owner->padPoint(p, 2), le = (long)m_ed->m_owner->padPoint(p, 3);
   if(loopOn && le > ls) { int a = std::max(x0, wordToX(ls)), b = std::min(x0 + W, wordToX(le)); if(b > a) { dc.SetBrush(wxBrush(wxColour(0x40, 0x0c, 0x0a))); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRectangle(a, top, b - a, bot - top); } }
   // selection
   if(selA >= 0 && selB > selA) { int a = std::max(x0, wordToX(selA)), b = std::min(x0 + W, wordToX(selB)); if(b > a) { dc.SetBrush(wxBrush(wxColour(0x70, 0x70, 0x78))); dc.SetPen(*wxTRANSPARENT_PEN); dc.SetLogicalFunction(wxOR); dc.DrawRectangle(a, top, b - a, bot - top); dc.SetLogicalFunction(wxCOPY); } }

   // the waveform in red: a min/max line per column, or the joined samples when zoomed far in
   wxColour red(0xff, 0x3a, 0x26);
   dc.SetPen(wxPen(red, 1));
   if((double)viewLen / W <= 1.0)
   {
      int px = -1000, py = 0;
      for(long i = viewStart; i < viewStart + viewLen + 1 && i < n; i++)
      {
         int x = wordToX(i), y = mid - (int)(((int)d[i] - 2048) / 2048.0 * amp);
         if(px > -999) dc.DrawLine(px, py, x, y);
         px = x; py = y;
         if((double)W / viewLen > 6) { dc.SetBrush(wxBrush(red)); dc.DrawRectangle(x - 1, y - 1, 3, 3); }
      }
   }
   else
   {
      for(int x = 0; x < W; x++)
      {
         long i0 = viewStart + (long)((double)x / W * viewLen), i1 = viewStart + (long)((double)(x + 1) / W * viewLen); if(i1 <= i0) i1 = i0 + 1; if(i1 > n) i1 = n; if(i0 >= n) break;
         int mn = 4095, mx = 0; long stride = std::max(1L, (i1 - i0) / 64);
         for(long i = i0; i < i1; i += stride) { int v = d[i]; mn = std::min(mn, v); mx = std::max(mx, v); }
         int y1 = mid - (int)((mx - 2048) / 2048.0 * amp), y2 = mid - (int)((mn - 2048) / 2048.0 * amp); if(y2 <= y1) y2 = y1 + 1;
         dc.DrawLine(x0 + x, y1, x0 + x, y2);
      }
   }
   // play and loop points
   auto marker = [&](long w, const wxColour &c, const wxString &label, bool top2) {
      if(w < viewStart || w > viewStart + viewLen) return; int x = wordToX(w);
      dc.SetPen(wxPen(c, 2)); dc.DrawLine(x, top - 2, x, bot + 1);
      dc.SetBrush(wxBrush(c)); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRectangle(x - 7, top2 ? top - 2 : bot - 14, 14, 14);
      dc.SetTextForeground(wxColour(0, 0, 0)); dc.SetFont(wxFont(wxFontInfo(9).Bold())); dc.DrawText(label, x - 3, top2 ? top - 2 : bot - 14); };
   marker(ps, wxColour(0xf4, 0xf1, 0xe8), wxT("S"), true); marker(pe, wxColour(0xf4, 0xf1, 0xe8), wxT("E"), true);
   if(loopOn) { marker(ls, wxColour(0xff, 0x70, 0x40), wxT("L"), false); marker(le, wxColour(0xff, 0x70, 0x40), wxT("R"), false); }
   // the cursor position
   if(m_hoverX >= x0 && m_hoverX <= x0 + W)
   {
      long w = std::max(0L, std::min(n - 1, xToWord(m_hoverX)));
      wxString t = wxString::Format(wxT("%ld  %.1fms"), w, w * 1000.0 / hz);
      dc.SetFont(wxFont(wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE))); dc.SetTextForeground(OLED_LIT); wxSize ts = dc.GetTextExtent(t); dc.DrawText(t, s.x - ts.x - 10, 3);
   }
   if(selA >= 0 && selB > selA) { wxString t = wxString::Format(wxT("SEL %ld-%ld  %ld words"), selA, selB, selB - selA + 1); dc.SetFont(wxFont(wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE))); dc.SetTextForeground(wxColour(0xf4, 0xf1, 0xe8)); dc.DrawText(t, s.x / 2 - 90, 3); }
}

// ---- the editor -----------------------------------------------------------------------------------------------------------------------------------------

int SampleEditor440::pad(void) const { int p = m_owner->selectedPad(); return (p >= 1 && m_owner->padComplete(p)) ? p : 0; }

bool SampleEditor440::range(long &a, long &b)
{
   int p = pad(); if(!p) return false; long n = (long)m_owner->padData(p).size();
   if(m_wave->selA >= 0 && m_wave->selB > m_wave->selA) { a = std::max(0L, m_wave->selA); b = std::min(n - 1, m_wave->selB); }
   else { a = 0; b = n - 1; }
   return b > a;
}

void SampleEditor440::edit(const std::vector<uint16_t> &w, const wxString &what, std::function<long(long)> mapPoint)
{
   int p = pad(); if(!p || w.empty()) return;
   if(m_owner->editPut(p, w, m_owner->padRate(p), std::string(), mapPoint)) { m_owner->audio()->stop(); (void)what; m_wave->Refresh(); syncButtons(); }
}

void SampleEditor440::doReverse(void)
{
   int p = pad(); long a, b; if(!range(a, b)) return; std::vector<uint16_t> w = m_owner->padData(p);
   std::reverse(w.begin() + a, w.begin() + b + 1);
   long n = (long)w.size(); bool whole = (a == 0 && b == n - 1);
   edit(w, wxT("reverse"), whole ? std::function<long(long)>([n](long v) { return n - 1 - v; }) : std::function<long(long)>());
   if(whole) { uint32_t ps = m_owner->padPoint(p, 0), pe = m_owner->padPoint(p, 1), ls = m_owner->padPoint(p, 2), le = m_owner->padPoint(p, 3); m_owner->setPadPoint(p, 0, std::min(ps, pe)); m_owner->setPadPoint(p, 1, std::max(ps, pe)); m_owner->setPadPoint(p, 2, std::min(ls, le)); m_owner->setPadPoint(p, 3, std::max(ls, le)); }
}

void SampleEditor440::doTrim(void)
{
   int p = pad(); if(!p) return; const std::vector<uint16_t> &d = m_owner->padData(p); long n = (long)d.size(), a, b;
   if(m_wave->selA >= 0 && m_wave->selB > m_wave->selA) { a = m_wave->selA; b = std::min(n - 1, m_wave->selB); }
   else { a = (long)m_owner->padPoint(p, 0); b = (long)m_owner->padPoint(p, 1); }          // no selection: keep what plays (between S and E)
   if(b <= a || (a == 0 && b == n - 1)) return;
   std::vector<uint16_t> w(d.begin() + a, d.begin() + b + 1);
   edit(w, wxT("trim"), [a](long v) { return v - a; });
   m_wave->selA = m_wave->selB = -1; m_wave->fit();
}

void SampleEditor440::doCut(void)
{
   int p = pad(); if(!p || m_wave->selA < 0 || m_wave->selB <= m_wave->selA) return; const std::vector<uint16_t> &d = m_owner->padData(p);
   long a = m_wave->selA, b = std::min((long)d.size() - 1, m_wave->selB); std::vector<uint16_t> w(d.begin(), d.begin() + a); w.insert(w.end(), d.begin() + b + 1, d.end());
   if(w.size() < 16) return;
   edit(w, wxT("cut"), [a, b](long v) { return v <= a ? v : v > b ? v - (b - a + 1) : a; });
   m_wave->selA = m_wave->selB = -1; m_wave->clampView(); m_wave->Refresh();
}

void SampleEditor440::doSilence(void)
{
   int p = pad(); long a, b; if(!range(a, b)) return; std::vector<uint16_t> w = m_owner->padData(p);
   for(long i = a; i <= b; i++) w[i] = 2048;
   edit(w, wxT("silence"));
}

void SampleEditor440::doFade(bool in)
{
   int p = pad(); long a, b; if(!range(a, b)) return; std::vector<uint16_t> w = m_owner->padData(p);
   for(long i = a; i <= b; i++) { double t = (double)(i - a) / (double)(b - a); double g = in ? t : 1.0 - t; g = g * g * (3 - 2 * g); w[i] = (uint16_t)std::max(0, std::min(4095, 2048 + (int)lround(((int)w[i] - 2048) * g))); }
   edit(w, in ? wxT("fade in") : wxT("fade out"));
}

void SampleEditor440::doNormalise(void)
{
   int p = pad(); long a, b; if(!range(a, b)) return; std::vector<uint16_t> w = m_owner->padData(p);
   int pk = 1; for(long i = a; i <= b; i++) pk = std::max(pk, abs((int)w[i] - 2048)); double g = 2030.0 / pk;
   for(long i = a; i <= b; i++) w[i] = (uint16_t)std::max(0, std::min(4095, 2048 + (int)lround(((int)w[i] - 2048) * g)));
   edit(w, wxT("normalise"));
}

void SampleEditor440::doGain(void)
{
   int p = pad(); long a, b; if(!range(a, b)) return;
   wxString s = wxGetTextFromUser(wxT("Change the level by how many dB? (for example -3 or 6). Loud peaks are limited, not wrapped."), wxT("Gain"), wxT("0"), this);
   double db; if(s.IsEmpty() || !s.ToDouble(&db) || fabs(db) < 0.01) return; double g = pow(10.0, db / 20.0);
   std::vector<uint16_t> w = m_owner->padData(p);
   for(long i = a; i <= b; i++) w[i] = (uint16_t)std::max(0, std::min(4095, 2048 + (int)lround(((int)w[i] - 2048) * g)));
   edit(w, wxT("gain"));
}

void SampleEditor440::doEq(void) { int p = pad(); if(!p) return; m_owner->audio()->stop(); EqDlg dlg(m_owner, NULL, NULL, m_owner->audio(), p - 1, m_owner->host()); dlg.ShowModal(); m_wave->Refresh(); syncButtons(); }
void SampleEditor440::doBlend(void) { int p = pad(); if(!p) return; m_owner->audio()->stop(); BlendDlg dlg(m_owner, NULL, NULL, m_owner->audio(), p - 1, m_owner->host()); dlg.ShowModal(); m_wave->Refresh(); syncButtons(); }
void SampleEditor440::doRecord(void) { int p = pad(); if(!p) p = m_owner->selectedPad() > 0 ? m_owner->selectedPad() : 1; m_owner->audio()->stop(); RecordDlg dlg(m_owner, NULL, NULL, m_owner->audio(), p - 1, m_owner->host()); dlg.ShowModal(); m_wave->Refresh(); syncButtons(); }

// the loop becomes the selection (and is switched on)
void SampleEditor440::doLoopFromSelection(void)
{
   int p = pad(); if(!p || m_wave->selA < 0 || m_wave->selB <= m_wave->selA) return;
   m_owner->setPadPoint(p, 2, (uint32_t)m_wave->selA); m_owner->setPadPoint(p, 3, (uint32_t)m_wave->selB); m_owner->setPadLoopOn(p, true); m_loopOn->SetValue(true); m_wave->Refresh();
}

// move both loop points to the nearest rising zero crossing, so the loop does not click
void SampleEditor440::doZeroCross(void)
{
   int p = pad(); if(!p) return; bool was = m_wave->snapZero; m_wave->snapZero = true;
   const std::vector<uint16_t> &d = m_owner->padData(p); long n = (long)d.size();
   for(int f : { 2, 3 })
   {
      long i = (long)m_owner->padPoint(p, f), best = i;
      for(long k = 0; k < 600; k++) { bool found = false; for(int sg = -1; sg <= 1; sg += 2) { long j = i + sg * k; if(j < 1 || j >= n) continue; if((int)d[j - 1] - 2048 <= 0 && (int)d[j] - 2048 > 0) { best = j; found = true; break; } } if(found) break; }
      m_owner->setPadPoint(p, f, (uint32_t)best);
   }
   m_wave->snapZero = was; m_wave->Refresh();
}

// audition: the stored sample plainly, or the way the 440 would play it with this pad's settings (an approximation)
void SampleEditor440::hear440(bool plain)
{
   int p = pad(); if(!p) return; m_owner->audio()->stop();
   const std::vector<uint16_t> &d = m_owner->padData(p);
   if(plain)
   {
      long a, b; if(!range(a, b)) return; std::vector<uint16_t> w(d.begin() + a, d.begin() + b + 1);
      m_owner->audio()->setAudioData(&w[0], (uint32_t)w.size()); m_owner->audio()->play(false, m_owner->padRate(p)); return;
   }
   Disk440::Sound &s = m_owner->soundParams(p);
   // the sound as the 440 would hold it: from its play start; loop and play points are relative to the audio we hold
   Voice440::Options o; o.key = m_key->GetValue() < 0 ? -1 : m_key->GetValue(); o.velocity = m_vel->GetValue(); o.gateSeconds = m_len->GetValue() / 10.0; o.set = m_set->GetSelection() == 1 ? 1 : 0; o.outRate = 44100;
   Disk440::Sound t = s;                                                                   // points relative to the first word we pass in
   long ps = (long)m_owner->padPoint(p, 0), pe = (long)m_owner->padPoint(p, 1); if(pe <= ps) { ps = 0; pe = (long)d.size() - 1; }
   std::vector<uint16_t> w(d.begin() + ps, d.begin() + pe + 1);
   uint32_t base = m_owner->diskMode() ? s.firstWord : s.begin;
   for(Disk440::Sub *u : { &t.a, &t.b }) { u->start = base + 0; u->loopStart = (uint32_t)std::max(0L, (long)u->loopStart - (long)base - ps) + base; u->loopEnd = (uint32_t)std::max(0L, (long)u->loopEnd - (long)base - ps) + base; }
   t.begin = base;
   // Voice440 reads loop points relative to u.start: after the lines above start == base, so pass it that way
   std::vector<uint16_t> out = Voice440::render(w, m_owner->padRate(p), t, o);
   if(out.empty()) return;
   m_owner->audio()->setAudioData(&out[0], (uint32_t)out.size()); m_owner->audio()->play(false, 44100);
}

void SampleEditor440::updateKeyName(void) { int k = m_key->GetValue(); m_keyName->SetLabel(k < 0 ? wxString(wxT("root")) : noteName(k)); }

void SampleEditor440::syncButtons(void)
{
   m_undo->Enable(m_owner->canUndoEdit()); m_redo->Enable(m_owner->canRedoEdit());
   int p = pad(); if(p) m_loopOn->SetValue(m_owner->padLoopOn(p));
   m_wave->Refresh();
}

void SampleEditor440::refresh(void)
{
   int p = pad(); bool show = p != 0;
   if(show != IsShown()) { Show(show); wxWindow *par = GetParent(); if(par) { par->Layout(); par->FitInside(); } }
   if(!show) { m_lastPad = 0; return; }
   if(p != m_lastPad) { m_lastPad = p; m_wave->selA = m_wave->selB = -1; m_wave->fit(); m_key->SetValue(-1); updateKeyName(); }
   syncButtons();
}

SampleEditor440::SampleEditor440(wxWindow *parent, Studio440Panel *owner) : wxPanel(parent, wxID_ANY), m_owner(owner), m_lastPad(0)
{
   SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxFont f = GetFont(); f.SetWeight(wxFONTWEIGHT_BOLD); f.SetStyle(wxFONTSTYLE_ITALIC);
   m_wave = new WaveView440(this, this);
   v->Add(m_wave, 0, wxEXPAND | wxBOTTOM, 6);

   auto btn = [&](const wxString &label, int w, std::function<void()> fn) { ThemedButton *b = new ThemedButton(this, wxID_ANY, label, wxDefaultPosition, wxSize(w, 30)); b->Bind(wxEVT_BUTTON, [fn](wxCommandEvent &) { fn(); }); m_buttons.push_back(b); return b; };
   auto row = [&]() { wxWrapSizer *r = new wxWrapSizer(wxHORIZONTAL); v->Add(r, 0, wxEXPAND | wxBOTTOM, 4); return r; };
   wxWrapSizer *r1 = row();
   for(auto &bb : std::vector<std::pair<wxString, std::function<void()>>>{ { wxT("REVERSE"), [this]() { doReverse(); } }, { wxT("TRIM"), [this]() { doTrim(); } }, { wxT("CUT"), [this]() { doCut(); } }, { wxT("SILENCE"), [this]() { doSilence(); } },
        { wxT("FADE IN"), [this]() { doFade(true); } }, { wxT("FADE OUT"), [this]() { doFade(false); } }, { wxT("NORMALISE"), [this]() { doNormalise(); } }, { wxT("GAIN..."), [this]() { doGain(); } },
        { wxT("EQ..."), [this]() { doEq(); } }, { wxT("BLEND..."), [this]() { doBlend(); } }, { wxT("RECORD..."), [this]() { doRecord(); } } })
      r1->Add(btn(bb.first, 98, bb.second), 0, wxRIGHT | wxBOTTOM, 4);
   m_undo = btn(wxT("UNDO"), 80, [this]() { m_owner->undoEdit(); m_wave->clampView(); syncButtons(); });
   m_redo = btn(wxT("REDO"), 80, [this]() { m_owner->redoEdit(); m_wave->clampView(); syncButtons(); });
   r1->Add(m_undo, 0, wxRIGHT | wxBOTTOM | wxLEFT, 4); r1->Add(m_redo, 0, wxRIGHT | wxBOTTOM, 4);

   wxWrapSizer *r2 = row();
   r2->Add(btn(wxT("ZOOM IN"), 90, [this]() { m_wave->zoom(0.5); }), 0, wxRIGHT | wxBOTTOM, 4); r2->Add(btn(wxT("ZOOM OUT"), 90, [this]() { m_wave->zoom(2.0); }), 0, wxRIGHT | wxBOTTOM, 4);
   r2->Add(btn(wxT("FIT"), 60, [this]() { m_wave->fit(); }), 0, wxRIGHT | wxBOTTOM, 4); r2->Add(btn(wxT("SELECTION"), 96, [this]() { m_wave->zoomSelection(); }), 0, wxRIGHT | wxBOTTOM, 14);
   m_loopOn = new ThemedToggleButton(this, wxID_ANY, wxT("LOOP"), wxDefaultPosition, wxSize(80, 30));
   m_loopOn->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) { int p = pad(); if(p) { m_owner->setPadLoopOn(p, m_loopOn->GetValue()); m_wave->Refresh(); } });
   r2->Add(m_loopOn, 0, wxRIGHT | wxBOTTOM, 4);
   r2->Add(btn(wxT("LOOP = SELECTION"), 150, [this]() { doLoopFromSelection(); }), 0, wxRIGHT | wxBOTTOM, 4);
   r2->Add(btn(wxT("ZERO-CROSS LOOP"), 140, [this]() { doZeroCross(); }), 0, wxRIGHT | wxBOTTOM, 4);
   m_snap = new ThemedToggleButton(this, wxID_ANY, wxT("SNAP TO ZERO"), wxDefaultPosition, wxSize(130, 30));
   m_snap->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) { m_wave->snapZero = m_snap->GetValue(); });
   r2->Add(m_snap, 0, wxRIGHT | wxBOTTOM, 4);

   // audition
   wxBoxSizer *r3 = new wxBoxSizer(wxHORIZONTAL);
   wxStaticText *au = new wxStaticText(this, wxID_ANY, wxT("AUDITION")); au->SetFont(f); au->SetForegroundColour(wxColour(0xff, 0x4a, 0x3c));
   r3->Add(au, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
   r3->Add(new wxStaticText(this, wxID_ANY, wxT("KEY")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
   m_key = new wxSpinCtrl(this, wxID_ANY, wxT("-1"), wxDefaultPosition, wxSize(78, -1), wxSP_ARROW_KEYS, -1, 87, -1);
   m_keyName = new wxStaticText(this, wxID_ANY, wxT("root"), wxDefaultPosition, wxSize(40, -1)); m_keyName->SetForegroundColour(Theme::LEGEND);
   m_key->Bind(wxEVT_SPINCTRL, [this](wxCommandEvent &) { updateKeyName(); }); m_key->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { updateKeyName(); });
   r3->Add(m_key, 0, wxRIGHT, 4); r3->Add(m_keyName, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
   r3->Add(new wxStaticText(this, wxID_ANY, wxT("VELOCITY")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
   m_vel = new ThemedSlider(this, wxID_ANY, 100, 1, 127, wxDefaultPosition, wxSize(100, 26)); m_velV = new Oled440(this, wxSize(58, 28), 2); m_velV->SetLabel(wxT("100"));
   m_vel->Bind(wxEVT_SCROLL_THUMBTRACK, [this](wxScrollEvent &) { m_velV->SetLabel(wxString::Format(wxT("%d"), m_vel->GetValue())); });
   m_vel->Bind(wxEVT_SCROLL_CHANGED, [this](wxScrollEvent &) { m_velV->SetLabel(wxString::Format(wxT("%d"), m_vel->GetValue())); });
   r3->Add(m_vel, 0, wxALIGN_CENTER_VERTICAL); r3->Add(m_velV, 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 6);
   r3->Add(new wxStaticText(this, wxID_ANY, wxT("HELD")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
   m_len = new ThemedSlider(this, wxID_ANY, 10, 1, 60, wxDefaultPosition, wxSize(100, 26)); m_lenV = new Oled440(this, wxSize(66, 28), 2); m_lenV->SetLabel(wxT("1.0S"));
   m_len->Bind(wxEVT_SCROLL_THUMBTRACK, [this](wxScrollEvent &) { m_lenV->SetLabel(wxString::Format(wxT("%.1fS"), m_len->GetValue() / 10.0)); });
   m_len->Bind(wxEVT_SCROLL_CHANGED, [this](wxScrollEvent &) { m_lenV->SetLabel(wxString::Format(wxT("%.1fS"), m_len->GetValue() / 10.0)); });
   r3->Add(m_len, 0, wxALIGN_CENTER_VERTICAL); r3->Add(m_lenV, 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 6);
   m_set = new wxChoice(this, wxID_ANY); m_set->Append(wxT("Set A")); m_set->Append(wxT("Set B (ALT)")); m_set->SetSelection(0);
   r3->Add(m_set, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
   ThemedButton *h440 = btn(wxT("HEAR AS 440"), 130, [this]() { hear440(false); }); h440->SetName(wxT("accent-red"));
   r3->Add(h440, 0, wxRIGHT, 4); r3->Add(btn(wxT("HEAR PLAIN"), 110, [this]() { hear440(true); }), 0, wxRIGHT, 4); r3->Add(btn(wxT("STOP"), 70, [this]() { m_owner->audio()->stop(); }), 0);
   v->Add(r3, 0, wxEXPAND | wxBOTTOM, 4);
   wxStaticText *note = new wxStaticText(this, wxID_ANY, wxT("Drag on the waveform to select. Drag the S, E and L, R flags to move the play and loop points. Scroll to zoom. HEAR AS 440 is an approximation: sample, filter, envelopes and pitch envelope with this pad's settings."));
   note->SetForegroundColour(Theme::mutedText()); note->Wrap(880); v->Add(note, 0, wxBOTTOM, 4);
   SetSizer(v);
   m_wave->onSelection = [this]() { syncButtons(); };
   Theme::apply(this);
   Hide();
}
