#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <list>
#include <map>
#include <algorithm>
using namespace std;
#include "keymapview.h"
#include "theme.h"
#include "stopwatch.h"
#include "proph2000.h"

wxBEGIN_EVENT_TABLE(KeyMapView, wxControl)
   EVT_PAINT(KeyMapView::onPaint)
   EVT_ERASE_BACKGROUND(KeyMapView::onErase)
   EVT_LEFT_DOWN(KeyMapView::onMouse)
   EVT_LEFT_UP(KeyMapView::onMouse)
   EVT_LEFT_DCLICK(KeyMapView::onMouse)
   EVT_RIGHT_DOWN(KeyMapView::onMouse)
   EVT_MOTION(KeyMapView::onMouse)
   EVT_LEAVE_WINDOW(KeyMapView::onMouse)
   EVT_MOUSE_CAPTURE_LOST(KeyMapView::onCaptureLost)
wxEND_EVENT_TABLE()

static const int W0 = 1085, H0 = 262;
static const int N_LO = 36, N_HI = 96;                       // C1 .. C6: the 61 keys of the Prophet keyboard
static const int CHIP_H = 44, BAND_Y = 52, BAND_H = 46, PIANO_Y = 102;

static bool isBlack(int n) { int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
static const char *NN[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static wxString noteStr(int n) { return wxString::Format(wxT("%s%d"), wxString::FromUTF8(NN[n % 12]), n / 12 - 2); }   // Prophet naming: C1 = 36, C3 (middle C) = 60

KeyMapView::KeyMapView(wxWindow *parent, Proph2000 *proph, uint8_t map)
   : m_proph(proph), m_map(map), m_sel(-1), m_drag(0), m_drag_sound(-1), m_hover_chip(-1)
{
   wxControl::Create(parent, wxID_ANY, wxDefaultPosition, wxSize(W0, H0), wxBORDER_NONE);
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetMinSize(wxSize(560, H0));            // stretches with the window: the zones, chips and piano all follow its width
   Bind(wxEVT_SIZE, [this](wxSizeEvent &e) { Refresh(false); e.Skip(); });
}

wxSize KeyMapView::DoGetBestSize() const { return wxSize(W0, H0); }
int KeyMapView::W() const { return std::max(560, GetClientSize().GetWidth()); }
int KeyMapView::pianoH() const { return std::max(112, GetClientSize().GetHeight() - PIANO_Y - 48); }
int KeyMapView::infoY() const { return PIANO_Y + pianoH() + 8; }

void KeyMapView::setMap(uint8_t map) { m_map = map; m_sel = -1; Refresh(); }

// --- data access (a map's data lives in its 8 sounds: transpose_mapN / hi_key_mapN, N = field + 1) ---
uint8_t &KeyMapView::hiRef(int s) const { return (&m_proph->m_sound_param_as[s].val_s.hi_key_map1)[field()]; }
uint8_t &KeyMapView::transRef(int s) const { return (&m_proph->m_sound_param_as[s].val_s.transpose_map1)[field()]; }
bool KeyMapView::mapped(int s) const { return transRef(s) != SOUND_NOT_MAPPED_VALUE; }
int KeyMapView::rootKey(int s) const { return m_proph->m_sound_param_as[s].val_s.root_key; }
int KeyMapView::origKey(int s) const { return rootKey(s) + (int8_t)transRef(s); }

void KeyMapView::zones(std::vector<Zone> &z) const
{
   z.clear();
   for(int i = 0; i < 8; i++)
   {
      int s = half() * 8 + i;
      if(mapped(s)) { Zone zz; zz.sound = s; zz.lo = 0; zz.hi = hiRef(s); z.push_back(zz); }
   }
   std::stable_sort(z.begin(), z.end(), [](const Zone &a, const Zone &b) { return a.hi < b.hi; });
   int prev = N_LO - 1;
   for(size_t i = 0; i < z.size(); i++) { z[i].lo = prev + 1; prev = std::max(prev, z[i].hi); }
}

void KeyMapView::setHi(int s, int v)
{
   v = std::max(0, std::min(127, v));
   hiRef(s) = (uint8_t)v;
   if(m_proph->getStereoMode()) { int o = s < 8 ? s + 8 : s - 8; hiRef(o) = (uint8_t)v; }
}

void KeyMapView::setTrans(int s, int v)
{
   v = std::max(-0x57, std::min(0x57, v));
   transRef(s) = (uint8_t)(int8_t)v;
   if(m_proph->getStereoMode()) { int o = s < 8 ? s + 8 : s - 8; transRef(o) = (uint8_t)(int8_t)v; }
}

bool KeyMapView::removeSelected(void)
{
   if(m_sel < 0 || !mapped(m_sel)) return false;
   int s = m_sel; unmapSound(s); commit(s, true); Refresh(); return true;
}

void KeyMapView::unmapSound(int s)
{
   transRef(s) = SOUND_NOT_MAPPED_VALUE;
   hiRef(s) = 0;
   if(m_proph->getStereoMode()) { int o = s < 8 ? s + 8 : s - 8; transRef(o) = SOUND_NOT_MAPPED_VALUE; hiRef(o) = 0; }
}

void KeyMapView::addSound(int s)
{
   std::vector<Zone> z; zones(z);
   int hi;
   if(z.empty()) hi = N_HI;
   else
   {
      // split the widest zone: the new sound takes its upper half
      size_t best = 0; int bw = -1;
      for(size_t i = 0; i < z.size(); i++) { int w = std::min(z[i].hi, N_HI) - z[i].lo + 1; if(w > bw) { bw = w; best = i; } }
      if(bw < 2) { wxBell(); return; }
      int mid = z[best].lo + (bw + 1) / 2;
      hi = z[best].hi;
      setHi(z[best].sound, mid - 1);
   }
   setHi(s, hi);
   setTrans(s, 0);
   m_sel = s;
}

void KeyMapView::commit(int s, bool final)
{
   if(onChanged) onChanged(s, final);
}

// --- geometry ---------------------------------------------------------------------------------
double KeyMapView::noteEdge(int note) const
{
   // white key centres; black keys sit on the boundary between their neighbours. Edge = midpoint of neighbouring centres.
   int whites = 0;
   for(int n = N_LO; n <= N_HI; n++) if(!isBlack(n)) whites++;
   double wk = (double)(W() - 20) / whites;
   auto centre = [&](int n) -> double
   {
      int wi = 0;
      for(int k = N_LO; k < n; k++) if(!isBlack(k)) wi++;
      return isBlack(n) ? 10 + wi * wk : 10 + wi * wk + wk / 2;
   };
   if(note <= N_LO) return 10;
   if(note > N_HI) return W() - 10;
   return (centre(note - 1) + centre(note)) / 2;
}

int KeyMapView::noteAt(double x) const
{
   for(int n = N_LO; n <= N_HI; n++) if(x < noteEdge(n + 1)) return n;
   return N_HI;
}

wxRect KeyMapView::chipRect(int i) const { int cw = (W() - 20) / 8; return wxRect(10 + i * cw, 0, cw - 4, CHIP_H); }
wxRect KeyMapView::bandRect() const { return wxRect(10, BAND_Y, W() - 20, BAND_H); }
wxRect KeyMapView::pianoRect() const { return wxRect(10, PIANO_Y, W() - 20, pianoH()); }

wxColour KeyMapView::zoneColour(int s) const
{
   static const wxColour c[8] = { wxColour(0x3d, 0xb0, 0xaa), wxColour(0x2f, 0x6a, 0xc2), wxColour(0xb8, 0x2a, 0x68), wxColour(0xd0, 0x8a, 0x2a),
                                  wxColour(0x7a, 0x5c, 0xc8), wxColour(0x4c, 0xa0, 0x58), wxColour(0xc8, 0x4c, 0x4c), wxColour(0x8f, 0x98, 0xa5) };
   return c[s % 8];
}

// --- painting ---------------------------------------------------------------------------------
void KeyMapView::onPaint(wxPaintEvent &)
{
   wxAutoBufferedPaintDC dc(this);
   dc.SetBackground(wxBrush(Theme::PANEL));
   dc.Clear();
   wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
   if(!gc) return;

   wxFont fHead(13, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD, false, wxT("Avenir Next Condensed"));
   wxFont fText(12, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_MEDIUM, false, wxT("Avenir Next Condensed"));
   wxFont fSmall(10, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_MEDIUM, false, wxT("Avenir Next Condensed"));
   const wxColour cream = Theme::LEGEND, dim(0x8a, 0x8e, 0x96);
   double tw, th;

   std::vector<Zone> z; zones(z);

   // --- sound chips
   for(int i = 0; i < 8; i++)
   {
      int s = half() * 8 + i;
      wxRect r = chipRect(i);
      bool on = mapped(s), sel = (s == m_sel);
      wxColour c = zoneColour(s);
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(on ? (sel ? c.ChangeLightness(125) : c) : wxColour(0x24, 0x26, 0x2a)));
      gc->DrawRectangle(r.x, r.y, r.width, r.height);
      if(sel) { gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(*wxWHITE, 2)); gc->DrawRectangle(r.x + 1, r.y + 1, r.width - 2, r.height - 2); }
      gc->SetFont(fHead, on ? cream : dim);
      gc->DrawText(wxString::Format(wxT("%d"), s + 1), r.x + 8, r.y + 4);
      wxString name = wxString::FromUTF8(m_proph->getSampleName(s));
      bool has = m_proph->getSampleWords(s) > 0;
      gc->SetFont(fSmall, on ? cream : dim);
      gc->PushState();
      gc->Clip(wxRegion(wxRect(r.x + 30, r.y, r.width - 54, r.height)));
      gc->DrawText(has ? (name.empty() ? wxString(wxT("(unnamed)")) : name.Upper()) : wxString(wxT("EMPTY SLOT")), r.x + 30, r.y + 7);
      gc->PopState();
      gc->SetFont(fSmall, on ? cream : (has ? Theme::accentColour(Theme::ACCENT_TEAL) : wxColour(0x55, 0x58, 0x5e)));
      bool hasKeys = false;
      for(size_t zi = 0; zi < z.size(); zi++) if(z[zi].sound == s && z[zi].lo <= std::min(z[zi].hi, N_HI)) hasKeys = true;
      gc->DrawText(on ? (hasKeys ? wxString(wxT("IN THIS MAP  ×")) : wxString(wxT("NO KEYS (hidden)  ×"))) : (has ? wxString(wxT("+ ADD TO MAP")) : wxString(wxT(""))), r.x + 8, r.y + 26);
   }

   // --- zone band
   wxRect band = bandRect();
   gc->SetBrush(wxBrush(wxColour(0x08, 0x08, 0x0a)));
   gc->SetPen(wxPen(wxColour(0x3a, 0x3a, 0x40), 1));
   gc->DrawRectangle(band.x, band.y, band.width, band.height);
   for(size_t i = 0; i < z.size(); i++)
   {
      int lo = z[i].lo, hi = std::min(z[i].hi, N_HI);
      if(hi < lo) continue;
      double x0 = noteEdge(lo), x1 = noteEdge(hi + 1);
      bool sel = z[i].sound == m_sel;
      wxColour c = zoneColour(z[i].sound);
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(sel ? c.ChangeLightness(120) : c));
      gc->DrawRectangle(x0 + 1, band.y + 1, x1 - x0 - 2, band.height - 2);
      gc->SetFont(fHead, cream);
      gc->PushState();
      gc->Clip(wxRegion(wxRect((int)x0 + 2, band.y, (int)(x1 - x0 - 4), band.height)));
      gc->DrawText(wxString::Format(wxT("%d  %s"), z[i].sound + 1, wxString::FromUTF8(m_proph->getSampleName(z[i].sound)).Upper()), x0 + 8, band.y + 4);
      gc->SetFont(fSmall, cream);
      wxString range = wxString::Format(wxT("%s – %s"), noteStr(lo), z[i].hi >= N_HI ? wxString(wxT("top")) : noteStr(hi));
      gc->DrawText(range, x0 + 8, band.y + 26);
      gc->PopState();
      if(sel)   // edge handle on the right side of the selected zone
      {
         gc->SetBrush(wxBrush(*wxWHITE));
         gc->DrawRectangle(x1 - 4, band.y + 8, 3, band.height - 16);
      }
   }
   if(z.empty())
   {
      gc->SetFont(fText, dim);
      gc->DrawText(wxT("No sound is mapped yet – click “+ ADD TO MAP” on a sound above."), band.x + 14, band.y + 18);
   }

   // --- piano
   wxRect pr = pianoRect();
   auto zoneOf = [&](int n) -> int { for(size_t i = 0; i < z.size(); i++) if(n >= z[i].lo && n <= z[i].hi) return z[i].sound; return -1; };
   int whites = 0; for(int n = N_LO; n <= N_HI; n++) if(!isBlack(n)) whites++;
   double wk = (double)pr.width / whites;
   int wi = 0;
   std::vector<double> wl(N_HI + 2, 0.0);
   for(int n = N_LO; n <= N_HI; n++) { if(!isBlack(n)) { wl[n] = pr.x + wi * wk; wi++; } }
   for(int n = N_LO; n <= N_HI; n++)
      if(!isBlack(n))
      {
         int zs = zoneOf(n);
         gc->SetPen(wxPen(wxColour(0x30, 0x30, 0x34), 1));
         gc->SetBrush(wxBrush(zs >= 0 ? zoneColour(zs).ChangeLightness(185) : wxColour(0xee, 0xee, 0xee)));
         gc->DrawRectangle(wl[n], pr.y, wk, pr.height);
      }
   for(int n = N_LO; n <= N_HI; n++)
      if(isBlack(n))
      {
         int zs = zoneOf(n);
         double x = wl[n - 1] + wk * 0.68;
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(wxBrush(zs >= 0 ? zoneColour(zs).ChangeLightness(60) : wxColour(0x20, 0x20, 0x24)));
         gc->DrawRectangle(x, pr.y, wk * 0.64, pr.height * 0.6);
      }
   // octave labels
   gc->SetFont(fSmall, wxColour(0x55, 0x55, 0x5a));
   for(int n = N_LO; n <= N_HI; n += 12) gc->DrawText(noteStr(n), wl[n] + 3, pr.y + pr.height - 16);
   // original-key triangles
   for(size_t i = 0; i < z.size(); i++)
   {
      int ok = origKey(z[i].sound);
      if(ok < N_LO || ok > N_HI) continue;
      double cx = isBlack(ok) ? wl[ok - 1] + wk * 1.0 : wl[ok] + wk / 2;
      double cy = isBlack(ok) ? pr.y + pr.height * 0.45 : pr.y + pr.height - 30;
      gc->SetBrush(wxBrush(Theme::LED_ON));
      gc->SetPen(wxPen(wxColour(0, 0, 0), 1));
      wxGraphicsPath tri = gc->CreatePath();
      tri.MoveToPoint(cx, cy - 8); tri.AddLineToPoint(cx + 8, cy + 6); tri.AddLineToPoint(cx - 8, cy + 6); tri.CloseSubpath();
      gc->FillPath(tri); gc->StrokePath(tri);
      if(z[i].sound == m_sel)
      {
         gc->SetFont(fSmall, wxColour(0x10, 0x10, 0x10));
         gc->DrawText(wxString::Format(wxT("%d"), z[i].sound + 1), cx - 3, cy + 7);
      }
   }

   // --- info line
   gc->SetFont(fText, cream);
   wxString info;
   if(m_sel >= 0 && mapped(m_sel))
   {
      int s = m_sel;
      int tr = (int8_t)transRef(s);
      info = wxString::Format(wxT("SOUND %d  –  plays at original pitch on %s (root %s %+d).   Drag the right edge of the zone to resize it, the red triangle to retune it.   Double-click: scaled values.   Right-click zone: remove."),
                              s + 1, noteStr(origKey(s)), noteStr(rootKey(s)), tr);
   }
   else
      info = wxT("Click a sound to add it, then drag the zone edges to place it on the keyboard. The red triangle is the key where the sound plays at its recorded pitch.");
   gc->PushState(); gc->Clip(wxRegion(wxRect(10, infoY(), W() - 20, 36))); gc->DrawText(info, 10, infoY()); gc->PopState();
   (void)tw; (void)th;
   delete gc;
}

// --- mouse -----------------------------------------------------------------------------------
void KeyMapView::onMouse(wxMouseEvent &e)
{
   wxPoint p = e.GetPosition();
   std::vector<Zone> z; zones(z);

   if(e.Leaving()) { m_hover_chip = -1; return; }

   if(m_drag && e.Dragging())
   {
      int n = noteAt(p.x);
      if(m_drag == 1)
      {
         // new high key of the dragged zone, between its lower neighbour's edge and the next zone's edge
         size_t idx = 0;
         for(size_t i = 0; i < z.size(); i++) if(z[i].sound == m_drag_sound) idx = i;
         int lo = z[idx].lo;
         int upper = (idx + 1 < z.size()) ? z[idx + 1].hi - 1 : 127;
         int v = std::max(lo, std::min(upper, n));
         setHi(m_drag_sound, v);
      }
      else if(m_drag == 2)
         setTrans(m_drag_sound, std::max(N_LO, std::min(N_HI, n)) - rootKey(m_drag_sound));
      Refresh();
      commit(m_drag_sound, false);
      return;
   }

   if(e.LeftUp() && m_drag)
   {
      int s = m_drag_sound;
      m_drag = 0;
      if(HasCapture()) ReleaseMouse();
      Refresh();
      commit(s, true);
      return;
   }

   // chips
   for(int i = 0; i < 8; i++)
   {
      wxRect r = chipRect(i);
      if(!r.Contains(p)) continue;
      int s = half() * 8 + i;
      if(e.LeftDown() || e.LeftDClick())
      {
         if(!mapped(s))
         {
            if(m_proph->getSampleWords(s) > 0) { addSound(s); Refresh(); commit(s, true); }
         }
         else
         {
            if(p.x > r.x + r.width - 44 && p.y > r.y + 22) { unmapSound(s); if(m_sel == s) m_sel = -1; Refresh(); commit(s, true); }   // the "x"
            else { m_sel = s; Refresh(); }
         }
      }
      return;
   }

   wxRect band = bandRect(), pr = pianoRect();
   if(e.LeftDown() || e.RightDown() || e.LeftDClick())
   {
      // original-key triangle?
      for(size_t i = 0; i < z.size() && e.LeftDown(); i++)
      {
         int ok = origKey(z[i].sound);
         if(ok < N_LO || ok > N_HI) continue;
         double cx = (noteEdge(ok) + noteEdge(ok + 1)) / 2;
         if(p.y >= pr.y + pr.height * 0.35 && fabs(p.x - cx) < 14)
         {
            m_sel = z[i].sound; m_drag = 2; m_drag_sound = z[i].sound;
            if(!HasCapture()) CaptureMouse();
            Refresh();
            return;
         }
      }
      if(p.y >= band.y - 4 && p.y <= pr.y + pr.height)
      {
         // zone edge or zone body (band, or piano)
         for(size_t i = 0; i < z.size(); i++)
         {
            int hi = std::min(z[i].hi, N_HI);
            double ex = noteEdge(hi + 1);
            if(e.LeftDown() && p.y <= band.y + band.height && fabs(p.x - ex) < 7 && z[i].hi < N_HI + 1 && !(i + 1 == z.size() && hi >= N_HI))
            {
               m_sel = z[i].sound; m_drag = 1; m_drag_sound = z[i].sound;
               if(!HasCapture()) CaptureMouse();
               Refresh();
               return;
            }
         }
         int n = noteAt(p.x);
         for(size_t i = 0; i < z.size(); i++)
            if(n >= z[i].lo && n <= std::min(z[i].hi, N_HI))
            {
               m_sel = z[i].sound;
               Refresh();
               if(e.RightDown()) { unmapSound(z[i].sound); m_sel = -1; Refresh(); commit(z[i].sound, true); }
               else if(e.LeftDClick() && onOpenSound) onOpenSound(z[i].sound);
               return;
            }
         if(e.LeftDown()) { m_sel = -1; Refresh(); }
      }
   }
   else if(e.Moving() && !e.Dragging())
   {
      // cursor hints
      bool edge = false;
      if(p.y >= band.y && p.y <= band.y + band.height)
         for(size_t i = 0; i < z.size(); i++) { int hi = std::min(z[i].hi, N_HI); if(fabs(p.x - noteEdge(hi + 1)) < 7 && !(i + 1 == z.size() && hi >= N_HI)) edge = true; }
      SetCursor(edge ? wxCursor(wxCURSOR_SIZEWE) : wxCursor(wxCURSOR_ARROW));
   }
}
