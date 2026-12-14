#include "sampleview.h"
#include "theme.h"
#include <wx/dcbuffer.h>
#include <wx/graphics.h>

wxBEGIN_EVENT_TABLE(SampleView, wxControl)
   EVT_PAINT(SampleView::onPaint)
   EVT_ERASE_BACKGROUND(SampleView::onErase)
   EVT_LEFT_DOWN(SampleView::onMouse)
   EVT_LEFT_DCLICK(SampleView::onMouse)
   EVT_MOTION(SampleView::onMotion)
   EVT_LEFT_UP(SampleView::onUp)
   EVT_MOUSE_CAPTURE_LOST(SampleView::onLost)
wxEND_EVENT_TABLE()

// geometry (logical px)
static const int W0 = 820;
static const int PAD = 4;
static const int HEAD_H = 28, MAP_H0 = 48, RULER_H = 16, ROW_H0 = 24, SEC_GAP = 18, SEC_GAP_IN = 8;
static const int SEC_H0 = HEAD_H + SEC_GAP_IN + MAP_H0 + RULER_H + SEC_GAP_IN + 8 * ROW_H0;
static const int TOTAL_H = 2 * SEC_H0 + SEC_GAP;
static const int COL_NUM = 26, COL_NAME = 58;   // the other columns sit at fractions of the width (right edges)

static wxColour segColour(int i)
{
   static const wxColour c[4] = { wxColour(0x3d, 0xb0, 0xaa), wxColour(0x2f, 0x6a, 0xc2), wxColour(0xb8, 0x2a, 0x68), wxColour(0x8f, 0x98, 0xa5) };
   return c[i % 4];
}

SampleView::SampleView(wxWindow *parent, wxWindowID id)
   : m_info(16), m_capacity(128 * 1024 - 1), m_selected(0)
{
   wxControl::Create(parent, id, wxDefaultPosition, wxSize(W0, TOTAL_H), wxBORDER_NONE);
   SetBackgroundStyle(wxBG_STYLE_PAINT);
   SetMinSize(wxSize(560, 380));              // shorter windows squeeze the bars and rows instead of cutting off the last sample
   Bind(wxEVT_SIZE, &SampleView::onSize, this);
   m_mapH = MAP_H0; m_rowH = ROW_H0;
   wxFont f(14, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD, false, wxT("Avenir Next Condensed"));
   bool ok = f.IsOk() && f.GetFaceName().Contains(wxT("Condensed"));
   m_font_head = ok ? f : Theme::baseFont(13, true);
   m_font_num = ok ? wxFont(20, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD, false, wxT("Avenir Next Condensed")) : Theme::baseFont(16, true);
   m_font_text = ok ? wxFont(15, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_MEDIUM, false, wxT("Avenir Next Condensed")) : Theme::baseFont(12);
   m_font_small = ok ? wxFont(13, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_MEDIUM, false, wxT("Avenir Next Condensed")) : Theme::baseFont(10);
}

wxSize SampleView::DoGetBestSize() const { return wxSize(W0, TOTAL_H); }

int SampleView::secH() const { return HEAD_H + SEC_GAP_IN + m_mapH + RULER_H + SEC_GAP_IN + 8 * m_rowH; }

// spare height goes into taller map bars and roomier table rows
void SampleView::onSize(wxSizeEvent &e)
{
   int H = GetClientSize().GetHeight();
   int extra = std::max(0, H - TOTAL_H);
   m_mapH = MAP_H0 + std::min(44, extra * 35 / 100 / 2);
   m_rowH = ROW_H0 + std::min(10, extra * 65 / 100 / 16);
   if(H > 0 && H < TOTAL_H)                          // too short for the normal rows: squeeze the flexible parts
   {
      const int fixed = 2 * (HEAD_H + SEC_GAP_IN + RULER_H + SEC_GAP_IN) + SEC_GAP;
      int flex = std::max(0, H - fixed) / 2;        // per bank: map bar + 8 rows
      m_rowH = std::max(17, std::min(ROW_H0, flex * 70 / 100 / 8));
      m_mapH = std::max(14, flex - 8 * m_rowH);
   }
   Refresh(false);
   e.Skip();
}

void SampleView::setData(const std::vector<Info> &infos, unsigned cap)
{
   m_info = infos;
   m_info.resize(16);
   m_capacity = cap ? cap : 1;
   Refresh();
}

void SampleView::select(int s)
{
   if(s < -1 || s > 15) s = -1;
   if(s == m_selected) return;
   m_selected = s;
   Refresh();
   if(onSelect) onSelect(s);
}

void SampleView::layout(int bank, int &y_head, int &y_map, int &y_table) const
{
   int y = bank * (secH() + SEC_GAP);
   y_head = y;
   y_map = y + HEAD_H + SEC_GAP_IN;
   y_table = y_map + m_mapH + RULER_H + SEC_GAP_IN;
}

int SampleView::hitTest(const wxPoint &p) const
{
   const int W_ = GetClientSize().GetWidth() > 0 ? GetClientSize().GetWidth() : W0;
   for(int b = 0; b < 2; b++)
   {
      int yh, ym, yt;
      layout(b, yh, ym, yt);
      // table rows
      if(p.y >= yt && p.y < yt + (8 * m_rowH))
         return b * 8 + (p.y - yt) / m_rowH;
      // map segments
      if(p.y >= ym && p.y < ym + m_mapH && p.x >= PAD && p.x < W_ - PAD)
      {
         double barw = W_ - 2 * PAD;
         unsigned pos = 0;
         for(int i = 0; i < 8; i++)
         {
            unsigned w = m_info[b * 8 + i].words;
            if(!w) continue;
            double x0 = PAD + barw * pos / m_capacity, x1 = PAD + barw * (pos + w) / m_capacity;
            if(p.x >= x0 && p.x < x1) return b * 8 + i;
            pos += w;
         }
      }
   }
   return -1;
}

void SampleView::onMouse(wxMouseEvent &e)
{
   int s = hitTest(e.GetPosition());
   if(s < 0) return;
   select(s);
   if(e.LeftDClick() && onActivate)
      onActivate(s);
   else if(e.LeftDown() && m_info[s].words && onMove)               // a sample can be dragged to another slot
   {
      m_dragFrom = s; m_down = e.GetPosition(); m_dragging = false;
      if(!HasCapture()) CaptureMouse();
   }
}

void SampleView::onMotion(wxMouseEvent &e)
{
   if(m_dragFrom < 0 || !e.LeftIsDown()) return;
   wxPoint d = e.GetPosition() - m_down;
   if(!m_dragging && (abs(d.x) > 6 || abs(d.y) > 6)) { m_dragging = true; SetCursor(wxCursor(wxCURSOR_HAND)); }
   if(m_dragging) { m_pos = e.GetPosition(); Refresh(false); }
}

void SampleView::onUp(wxMouseEvent &e)
{
   bool was = m_dragging; int from = m_dragFrom; m_dragFrom = -1; m_dragging = false;
   if(HasCapture()) ReleaseMouse();
   SetCursor(wxNullCursor);
   if(was && from >= 0) { int to = hitTest(e.GetPosition()); if(to >= 0 && to != from && onMove) onMove(from, to); }
   Refresh(false);
}

static wxString duration(const SampleView::Info &i)
{
   if(!i.words || !i.rate_hz) return wxEmptyString;
   return wxString::Format(wxT("%.1f s"), (double)i.words / i.rate_hz);
}

void SampleView::onPaint(wxPaintEvent &)
{
   const int W_ = GetClientSize().GetWidth() > 0 ? GetClientSize().GetWidth() : W0;
   wxAutoBufferedPaintDC dc(this);
   dc.SetBackground(wxBrush(Theme::PANEL));
   dc.Clear();
   wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
   if(!gc) return;

   for(int b = 0; b < 2; b++)
   {
      int yh, ym, yt;
      layout(b, yh, ym, yt);
      wxColour accent = Theme::accentColour(b == 0 ? Theme::ACCENT_TEAL : Theme::ACCENT_MAGENTA);

      unsigned used = 0;
      for(int i = 0; i < 8; i++) used += m_info[b * 8 + i].words;
      double pct = 100.0 * used / m_capacity;
      bool over = used > m_capacity;
      unsigned freew = over ? 0 : m_capacity - used;

      // heading in legend style: coloured italic caps, coloured bar underneath
      gc->SetFont(m_font_head, accent);
      gc->DrawText(wxString::Format(wxT("BANK %c"), b == 0 ? 'A' : 'B'), PAD + 2, yh + 3);
      wxString range = wxString::Format(wxT("SAMPLES %d–%d"), b * 8 + 1, b * 8 + 8);
      gc->SetFont(m_font_small, wxColour(0x9a, 0xa0, 0xaa));
      gc->DrawText(range, PAD + 78, yh + 8);
      wxString usage = wxString::Format(wxT("%.0f%% USED   ·   %u KW FREE"), pct, freew / 1024);
      gc->SetFont(m_font_text, over ? wxColour(0xff, 0x40, 0x30) : Theme::LEGEND);
      double tw, th;
      gc->GetTextExtent(usage, &tw, &th);
      gc->DrawText(usage, W_ - PAD - 2 - tw, yh + 4);
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(accent));
      gc->DrawRectangle(PAD, yh + HEAD_H - 4, W_ - 2 * PAD, 3);

      // memory map
      double barw = W_ - 2 * PAD;
      gc->SetBrush(wxBrush(wxColour(0x08, 0x08, 0x0a)));
      gc->SetPen(wxPen(wxColour(0x3a, 0x3a, 0x40), 1));
      gc->DrawRectangle(PAD, ym, barw, m_mapH);
      unsigned pos = 0;
      for(int i = 0; i < 8; i++)
      {
         const Info &in = m_info[b * 8 + i];
         if(!in.words) continue;
         double x0 = PAD + barw * pos / m_capacity;
         double x1 = PAD + barw * (pos + in.words) / m_capacity;
         if(x1 > PAD + barw) x1 = PAD + barw;
         pos += in.words;
         if(x1 - x0 < 1) continue;
         bool sel = (b * 8 + i == m_selected);
         wxColour c = segColour(b * 8 + i);
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(wxBrush(sel ? c.ChangeLightness(120) : c));
         gc->DrawRectangle(x0 + 1, ym + 1, x1 - x0 - 1, m_mapH - 2);
         if(x1 - x0 > 18)
         {
            gc->SetFont(m_font_num, Theme::LEGEND);
            gc->DrawText(wxString::Format(wxT("%d"), b * 8 + i + 1), x0 + 7, ym + 4);
            if(x1 - x0 > 80 && !in.name.empty())
            {
               gc->SetFont(m_font_small, Theme::LEGEND);
               gc->PushState();
               gc->Clip(wxRegion(wxRect((int)x0 + 1, ym, (int)(x1 - x0 - 4), m_mapH)));
               gc->DrawText(in.name.Upper(), x0 + 7, ym + m_mapH - 16);
               gc->PopState();
            }
         }
         if(sel)
         {
            gc->SetBrush(*wxTRANSPARENT_BRUSH);
            gc->SetPen(wxPen(wxColour(0xff, 0xff, 0xff), 2));
            gc->DrawRectangle(x0 + 1, ym + 1, x1 - x0 - 2, m_mapH - 2);
         }
      }
      // 10% markers on a ruler under the bar
      gc->SetPen(wxPen(wxColour(0x8a, 0x8a, 0x92), 1));
      gc->SetFont(m_font_small, wxColour(0x8a, 0x8a, 0x92));
      for(int k = 0; k <= 10; k++)
      {
         double x = (int)(PAD + barw * k / 10.0) + 0.5;
         double len = (k % 5 == 0) ? 7 : 4;
         gc->StrokeLine(x, ym + m_mapH, x, ym + m_mapH + len);
         if(k % 5 == 0)
         {
            wxString t = wxString::Format(wxT("%d%%"), k * 10);
            gc->GetTextExtent(t, &tw, &th);
            double tx = x - tw / 2;
            if(k == 0) tx = x + 2; else if(k == 10) tx = x - tw - 2;
            gc->DrawText(t, tx, ym + m_mapH + 5);
         }
      }

      // table of the eight samples of this bank
      for(int i = 0; i < 8; i++)
      {
         int s = b * 8 + i;
         const Info &in = m_info[s];
         int y = yt + i * m_rowH;
         bool sel = (s == m_selected);
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(wxBrush(sel ? wxColour(0x2c, 0x36, 0x48) : (i % 2 ? wxColour(0x15, 0x15, 0x17) : wxColour(0x1c, 0x1c, 0x1f))));
         gc->DrawRectangle(PAD, y, W_ - 2 * PAD, m_rowH - 1);
         if(in.words)
         {
            gc->SetBrush(wxBrush(segColour(s)));
            gc->DrawRectangle(PAD, y, 4, m_rowH - 1);
         }
         {  // right-facing red triangle LED: lit on the selected row
            double cx = PAD + 11, cy = y + (m_rowH - 1) / 2.0;
            gc->SetBrush(wxBrush(sel ? Theme::LED_ON : Theme::LED_OFF));
            wxGraphicsPath tri = gc->CreatePath();
            tri.MoveToPoint(cx - 3.5, cy - 4.5);
            tri.AddLineToPoint(cx + 4.0, cy);
            tri.AddLineToPoint(cx - 3.5, cy + 4.5);
            tri.CloseSubpath();
            gc->FillPath(tri);
         }
         wxColour txt = in.words ? Theme::LEGEND : wxColour(0x62, 0x62, 0x6a);
         gc->SetFont(m_font_num.IsOk() ? m_font_head : m_font_text, txt);
         gc->DrawText(wxString::Format(wxT("%d"), s + 1), COL_NUM, y + 3);
         gc->SetFont(m_font_text, txt);
         if(in.words)
         {
            gc->DrawText(in.name.empty() ? wxString(wxT("(unnamed)")) : in.name, COL_NAME, y + 4);
            wxString len = wxString::Format(wxT("%u KW"), (in.words + 512) / 1024);
            if(in.words < 1024) len = wxString::Format(wxT("%u W_"), in.words);
            gc->GetTextExtent(len, &tw, &th);
            gc->DrawText(len, (int)(W_ * 0.683) - tw, y + 4);
            wxString d = duration(in);
            gc->GetTextExtent(d, &tw, &th);
            gc->DrawText(d, (int)(W_ * 0.805) - tw, y + 4);
            wxString r = in.rate_hz ? wxString::Format(wxT("%.3f kHz"), in.rate_hz / 1000.0) : wxString();
            gc->GetTextExtent(r, &tw, &th);
            gc->DrawText(r, (int)(W_ * 0.927) - tw, y + 4);
         }
         else
            gc->DrawText(wxT("EMPTY"), COL_NAME, y + 4);
      }
   }
   // nothing loaded yet: say what to do
   bool any = false; for(const Info &in : m_info) if(in.words) any = true;
   if(!any)
   {
      int yh, ym, yt; layout(0, yh, ym, yt);
      gc->SetFont(m_font_text, wxColour(0xe6, 0xb4, 0x44));
      wxString msg = wxT("No samples yet.  Press Import (pick several files for a multisample), or Waveform Gen to design one.");
      double tw, th; gc->GetTextExtent(msg, &tw, &th);
      gc->DrawText(msg, std::max(10.0, (GetClientSize().GetWidth() - tw) / 2), ym + (m_mapH - th) / 2);
   }
   if(m_dragging && m_dragFrom >= 0)
   {
      int to = hitTest(m_pos);
      if(to >= 0 && to != m_dragFrom)                       // the landing slot, with MOVE or SWAP
      {
         int bk = to / 8, yh, ym, yt; layout(bk, yh, ym, yt);
         wxRect r(PAD, yt + (to % 8) * m_rowH, W_ - 2 * PAD, m_rowH - 1);
         gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0xff, 0xff, 0xff), 2)); gc->DrawRectangle(r.x, r.y, r.width, r.height);
         gc->SetFont(m_font_text, wxColour(0xff, 0xff, 0xff)); gc->DrawText(m_info[to].words ? wxT("SWAP") : wxT("MOVE"), r.x + r.width - 70, r.y + 4);
      }
      gc->SetBrush(wxBrush(wxColour(0xb8, 0x2a, 0x30))); gc->SetPen(wxPen(wxColour(0xff, 0xff, 0xff), 2));
      gc->DrawRoundedRectangle(m_pos.x - 24, m_pos.y - 13, 48, 26, 4);
      gc->SetFont(m_font_text, wxColour(0xff, 0xff, 0xff)); gc->DrawText(wxString::Format(wxT("%d"), m_dragFrom + 1), m_pos.x - 7, m_pos.y - 10);
   }
   delete gc;
}
