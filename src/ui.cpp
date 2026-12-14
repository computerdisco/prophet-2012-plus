#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/wrapsizer.h>
#include <algorithm>
#include <memory>
#include "themedwidgets.h"
#include "themedbutton.h"
#include <wx/config.h>
#include <algorithm>
#include "ui.h"
#include "help.h"

wxDEFINE_EVENT(EVT_UI_RELAYOUT, wxCommandEvent);

namespace Ui
{
   wxFont headingFont(double pt)
   {
      wxFont f(wxFontInfo(pt).FaceName(wxT("Avenir Next Condensed")).Bold().Italic());
      if(!f.IsOk() || !f.GetFaceName().Contains(wxT("Condensed"))) { f = Theme::baseFont((int)pt - 1, true); f.SetStyle(wxFONTSTYLE_ITALIC); }
      return f;
   }
   wxColour cardBorder() { return Theme::highContrast() ? wxColour(0x7a, 0x80, 0x8c) : wxColour(0x34, 0x37, 0x40); }
   wxColour cardHeader() { return wxColour(0x1e, 0x20, 0x26); }
   wxColour muted() { return Theme::mutedText(); }
   wxColour accentLight(Theme::Accent a) { return Theme::accentColour(a).ChangeLightness(a == Theme::ACCENT_TEAL ? 100 : 135); }

   wxStaticText *note(wxWindow *parent, const wxString &text)
   {
      wxStaticText *t = new wxStaticText(parent, wxID_ANY, text);
      t->SetForegroundColour(muted());
      t->SetFont(Theme::baseFont(13));
      return t;
   }
   wxStaticText *label(wxWindow *parent, const wxString &text, int minWidth)
   {
      return new wxStaticText(parent, wxID_ANY, text, wxDefaultPosition, wxSize(minWidth > 0 ? minWidth : -1, -1));
   }

   // ============================================================ Card
   class CardHeader : public wxControl
   {
   public:
      CardHeader(Card *card) : wxControl(card, wxID_ANY, wxDefaultPosition, wxSize(-1, 34), wxBORDER_NONE), m_card(card), m_hover(false)
      {
         SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(40, 34));
         Bind(wxEVT_PAINT, &CardHeader::OnPaint, this);
         Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &) { if(m_card->m_collapsible) m_card->setOpen(!m_card->m_open); });
         Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent &) { m_hover = true; Refresh(false); });
         Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) { m_hover = false; Refresh(false); });
         if(card->m_collapsible) SetCursor(wxCursor(wxCURSOR_HAND));
      }
   private:
      Card *m_card; bool m_hover;
      void OnPaint(wxPaintEvent &)
      {
         wxAutoBufferedPaintDC dc(this);
         wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
         if(!gc) return;
         double W = GetClientSize().GetWidth(), H = GetClientSize().GetHeight();
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(wxBrush(m_hover && m_card->m_collapsible ? cardHeader().ChangeLightness(112) : cardHeader()));
         gc->DrawRectangle(0, 0, W, H);
         gc->SetBrush(wxBrush(Theme::accentColour(m_card->m_accent)));
         gc->DrawRectangle(0, 0, 4, H);
         double x = 14;
         if(m_card->m_collapsible)
         {
            gc->SetBrush(wxBrush(muted()));
            wxGraphicsPath p = gc->CreatePath();
            if(m_card->m_open) { p.MoveToPoint(x, H / 2 - 3); p.AddLineToPoint(x + 9, H / 2 - 3); p.AddLineToPoint(x + 4.5, H / 2 + 4); }
            else { p.MoveToPoint(x + 1, H / 2 - 5); p.AddLineToPoint(x + 1, H / 2 + 5); p.AddLineToPoint(x + 8, H / 2); }
            p.CloseSubpath(); gc->FillPath(p);
            x += 20;
         }
         gc->SetFont(headingFont(15), accentLight(m_card->m_accent));
         wxString t = m_card->m_title.Upper();
         double tw, th; gc->GetTextExtent(t, &tw, &th);
         gc->DrawText(t, x, (H - th) / 2);
         if(!m_card->m_summary.empty())
         {
            gc->SetFont(Theme::baseFont(13, false), muted());
            double sw, sh; gc->GetTextExtent(m_card->m_summary, &sw, &sh);
            double sx = x + tw + 16;
            if(sx + sw > W - 8) sx = std::max(x + tw + 8, W - 8 - sw);
            gc->DrawText(m_card->m_summary, sx, (H - sh) / 2);
         }
         delete gc;
      }
   };

   Card::Card(wxWindow *parent, const wxString &title, bool collapsible, bool open, Theme::Accent accent) :
      wxPanel(parent, wxID_ANY), m_title(title), m_collapsible(collapsible), m_open(open), m_accent(accent), m_header(NULL), m_body(NULL), m_outer(NULL), m_lastW(0)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT);
      if(accent == Theme::ACCENT_MAGENTA) SetName(wxT("accent-magenta"));      // controls inside take the page colour
      else if(accent == Theme::ACCENT_BLUE) SetName(wxT("accent-blue"));
      Help::setContext(title);                       // controls built next belong to this card (their tooltips use it)
      m_outer = new wxBoxSizer(wxVERTICAL);
      m_header = new CardHeader(this);
      m_outer->Add(m_header, 0, wxEXPAND | wxLEFT | wxTOP | wxRIGHT, 1);
      m_body = new wxBoxSizer(wxVERTICAL);
      wxBoxSizer *pad = new wxBoxSizer(wxHORIZONTAL);
      pad->AddSpacer(S4 + 4); pad->Add(m_body, 1, wxEXPAND); pad->AddSpacer(S4);
      m_outer->Add(pad, 1, wxEXPAND | wxTOP | wxBOTTOM, S4);
      SetSizer(m_outer);
      m_bodyWrap = pad;
      Bind(wxEVT_PAINT, &Card::OnPaint, this);
      Bind(wxEVT_SIZE, &Card::OnSize, this);
   }

   void Card::setSummary(const wxString &s) { if(s != m_summary) { m_summary = s; m_header->Refresh(false); } }
   void Card::finish() { applyOpen(); }
   void Card::setOpen(bool open)
   {
      if(open == m_open) return;
      m_open = open; applyOpen();
      wxCommandEvent e(EVT_UI_RELAYOUT); e.SetEventObject(this); ProcessWindowEvent(e);
      if(GetParent()) { wxCommandEvent e2(EVT_UI_RELAYOUT); e2.SetEventObject(this); GetParent()->GetEventHandler()->ProcessEvent(e2); }
   }
   void Card::applyOpen() { m_outer->Show(m_bodyWrap, m_open, true); m_header->Refresh(false); Layout(); }
   void Card::OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      dc.SetBackground(wxBrush(Theme::PANEL)); dc.Clear();
      dc.SetPen(wxPen(cardBorder(), 1)); dc.SetBrush(*wxTRANSPARENT_BRUSH);
      dc.DrawRectangle(0, 0, GetClientSize().x, GetClientSize().y);
   }
   void Card::OnSize(wxSizeEvent &e) { if(e.GetSize().x != m_lastW) { m_lastW = e.GetSize().x; if(onWidth) onWidth(m_lastW - 2 * S4 - 8); } Layout(); e.Skip(); }

   // ============================================================ CardGrid
   static std::vector<CardGrid*> &grids() { static std::vector<CardGrid*> g; return g; }
   std::function<void()> onStackedChanged;
   static int s_stacked = -1;
   bool stackedLayout()
   {
      if(s_stacked < 0) s_stacked = wxConfigBase::Get()->ReadBool(wxT("/Layout/Stacked"), false) ? 1 : 0;
      return s_stacked == 1;
   }
   void setStackedLayout(bool on)
   {
      s_stacked = on ? 1 : 0;
      wxConfigBase::Get()->Write(wxT("/Layout/Stacked"), on);
      for(CardGrid *g : grids()) g->relayout();
      if(onStackedChanged) onStackedChanged();
   }
   CardGrid::~CardGrid() { auto &g = grids(); g.erase(std::remove(g.begin(), g.end(), this), g.end()); }
   CardGrid::CardGrid(wxWindow *parent, int minCardWidth, int maxColumns, int maxContentWidth) :
      wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL), m_minW(minCardWidth), m_maxCols(maxColumns), m_maxContent(maxContentWidth), m_inLayout(false)
   {
      SetScrollRate(0, 12);
      SetBackgroundColour(Theme::PANEL);
      grids().push_back(this);
      Bind(wxEVT_SIZE, &CardGrid::OnSize, this);
      Bind(EVT_UI_RELAYOUT, &CardGrid::OnRelayout, this);
   }
   void CardGrid::add(wxWindow *card, int column) { m_items.push_back({ card, column }); }
   void CardGrid::OnSize(wxSizeEvent &e) { relayout(); e.Skip(); }
   void CardGrid::OnRelayout(wxCommandEvent &) { CallAfter([this]() { relayout(); }); }

   void CardGrid::relayout()
   {
      if(m_inLayout) return;
      m_inLayout = true;
      const int gap = S5, margin = S5;
      int W = GetClientSize().x;
      if(W < 100) { m_inLayout = false; return; }
      const bool stacked = stackedLayout();
      int avail = std::min(W, m_maxContent) - 2 * margin;
      if(stacked) avail = std::min(avail, 1000);                    // one readable column, centred
      int cols = stacked ? 1 : std::max(1, std::min(m_maxCols, (avail + gap) / (m_minW + gap)));
      int cw = (avail - (cols - 1) * gap) / cols;
      int x0 = stacked ? (W - avail) / 2 : (W - std::min(W, m_maxContent)) / 2 + margin;

      auto place = [&](wxWindow *w, int x, int y, int width) -> int {      // returns the card's height
         w->SetSize(width, 20);
         w->Layout();
         wxSizer *sz = w->GetSizer();
         int h = sz ? std::max(40, sz->CalcMin().y) : 40;
         w->SetSize(x, y, width, h);
         w->Layout();
         return h;
      };

      int y = margin;
      size_t i = 0;
      while(i < m_items.size())
      {
         if(!m_items[i].w->IsShown()) { i++; continue; }
         if(m_items[i].col == FULL)                                          // a full-width card closes the band
         {
            y += place(m_items[i].w, x0, y, avail) + gap;
            i++;
            continue;
         }
         // a band of column cards, up to the next full-width card
         std::vector<Item> band;
         while(i < m_items.size() && m_items[i].col != FULL) { if(m_items[i].w->IsShown()) band.push_back(m_items[i]); i++; }
         if(cols == 1) std::stable_sort(band.begin(), band.end(), [](const Item &a, const Item &b) { return a.col < b.col; });   // reading order
         std::vector<int> colY(cols, y);
         for(auto &it : band)
         {
            int c = cols == 1 ? 0 : std::min(it.col, cols - 1);
            colY[c] += place(it.w, x0 + c * (cw + gap), colY[c], cw) + gap;
         }
         y = *std::max_element(colY.begin(), colY.end());
      }
      SetVirtualSize(W, y + margin);
      m_inLayout = false;
   }

   // ============================================================ SelectorBar
   SelectorBar::SelectorBar(wxWindow *parent, const wxString &title, const std::vector<wxString> &keys, int groupBreakAfter, Theme::Accent accent, std::function<void(int)> cb) :
      wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(-1, 40), wxBORDER_NONE), m_title(title), m_keys(keys), m_break(groupBreakAfter), m_accent(accent), m_cb(cb), m_sel(-1), m_hover(-1)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(300, 40));
      Bind(wxEVT_PAINT, &SelectorBar::OnPaint, this);
      Bind(wxEVT_LEFT_DOWN, &SelectorBar::OnMouse, this); Bind(wxEVT_MOTION, &SelectorBar::OnMouse, this); Bind(wxEVT_LEAVE_WINDOW, &SelectorBar::OnMouse, this);
   }
   void SelectorBar::geometry(std::vector<wxRect> &r) const
   {
      wxClientDC dc(const_cast<SelectorBar*>(this));
      dc.SetFont(headingFont(16));
      int lw = dc.GetTextExtent(m_title.Upper()).x + 16;
      int W = GetClientSize().x, n = (int)m_keys.size();
      int gaps = 8 * (n - 1) + (m_break > 0 && m_break < n ? 26 : 0);
      int kw = std::max(34, std::min(96, (W - lw - gaps - 12) / std::max(1, n)));
      int total = lw + n * kw + gaps;
      int x = std::max(0, (W - total) / 2) + lw;
      for(int i = 0; i < n; i++)
      {
         r.push_back(wxRect(x, 3, kw, GetClientSize().y - 6));
         x += kw + 8;
         if(i + 1 == m_break) x += 26;
      }
   }
   void SelectorBar::OnMouse(wxMouseEvent &e)
   {
      std::vector<wxRect> r; geometry(r);
      int h = -1;
      if(!e.Leaving()) for(size_t i = 0; i < r.size(); i++) if(r[i].Contains(e.GetPosition())) h = (int)i;
      if(e.LeftDown() && h >= 0 && m_cb) m_cb(h);
      if(h != m_hover) { m_hover = h; Refresh(false); }
   }
   void SelectorBar::setLit(int i, bool on)
   {
      if(m_lit.size() < m_keys.size()) m_lit.assign(m_keys.size(), 0);
      if(i >= 0 && i < (int)m_lit.size() && (m_lit[i] != 0) != on) { m_lit[i] = on ? 1 : 0; Refresh(false); }
   }

   void SelectorBar::OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      dc.SetBackground(wxBrush(Theme::PANEL)); dc.Clear();
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      std::vector<wxRect> r; geometry(r);
      gc->SetFont(headingFont(16), accentLight(m_accent));
      double tw, th; gc->GetTextExtent(m_title.Upper(), &tw, &th);
      double tx = r.empty() ? 0 : r[0].x - tw - 12;
      gc->DrawText(m_title.Upper(), std::max(0.0, tx), (GetClientSize().y - th) / 2);
      for(size_t i = 0; i < r.size(); i++)
      {
         wxColour fill = Theme::accentColour(m_accent == Theme::ACCENT_MAGENTA || m_accent == Theme::ACCENT_BLUE ? m_accent : Theme::ACCENT_TEAL);
         const bool tracked = !m_lit.empty(), lit = tracked && i < m_lit.size() && m_lit[i];
         if(tracked) fill = lit ? fill.ChangeLightness(135) : fill.ChangeLightness(78);      // a key that holds a sound is lighter than an empty one
         if((int)i == m_hover) fill = fill.ChangeLightness(110);
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(fill));
         gc->DrawRectangle(r[i].x, r[i].y, r[i].width, r[i].height);
         gc->SetFont(headingFont(15), lit ? wxColour(0x06, 0x1c, 0x1c) : Theme::LEGEND);
         double w, h; gc->GetTextExtent(m_keys[i], &w, &h);
         gc->DrawText(m_keys[i], r[i].x + (r[i].width - w) / 2 + 5, r[i].y + (r[i].height - h) / 2);
         double cx = r[i].x + 11, cy = r[i].y + r[i].height / 2.0;
         gc->SetBrush(wxBrush((int)i == m_sel ? Theme::LED_ON : Theme::LED_OFF));
         wxGraphicsPath p = gc->CreatePath(); p.MoveToPoint(cx, cy - 4); p.AddLineToPoint(cx + 4.5, cy + 3.5); p.AddLineToPoint(cx - 4.5, cy + 3.5); p.CloseSubpath(); gc->FillPath(p);
      }
      delete gc;
   }

   // ============================================================ Chip
   Chip::Chip(wxWindow *parent, const wxString &label, std::function<void()> cb) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(34, 28), wxBORDER_NONE), m_label(label), m_on(false), m_hover(false), m_cb(cb)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(34, 28));
      Bind(wxEVT_PAINT, &Chip::OnPaint, this);
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &) { m_cb(); });
      Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent &) { m_hover = true; Refresh(false); });
      Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) { m_hover = false; Refresh(false); });
   }
   void Chip::OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      double W = GetClientSize().x, H = GetClientSize().y;
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
      wxGraphicsPath r = gc->CreatePath(); r.AddRoundedRectangle(0.5, 0.5, W - 1, H - 1, 3);
      gc->SetBrush(wxBrush(m_on ? Theme::controlAccent(this) : (m_hover ? wxColour(0x2e, 0x30, 0x38) : wxColour(0x22, 0x23, 0x29)))); gc->FillPath(r);
      gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(m_on ? Theme::controlAccent(this).ChangeLightness(125) : wxColour(0x30, 0x32, 0x3a), 1)); gc->StrokePath(r);
      gc->SetFont(Theme::baseFont(11, true), m_on ? wxColour(0x04, 0x14, 0x16) : Theme::mutedText());
      double tw, th; gc->GetTextExtent(m_label, &tw, &th);
      gc->DrawText(m_label, (W - tw) / 2, (H - th) / 2);
      delete gc;
   }

   // ============================================================ rows
   std::function<void()> sliderRow(wxWindow *parent, wxSizer *into, const wxString &label, int lo, int hi, std::function<int()> get,
                                   std::function<void(int)> set, std::function<wxString(int)> fmt, std::function<bool()> busy)
   {
      wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL);
      wxStaticText *lab = Ui::label(parent, label, LABEL_W); Help::attach(lab, label);
      r->Add(lab, 0, wxALIGN_CENTER_VERTICAL);
      ThemedSlider *s = new ThemedSlider(parent, wxID_ANY, lo, lo, hi, wxDefaultPosition, wxSize(160, 26));
      Help::attach(s, label);
      wxStaticText *v = new wxStaticText(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(VALUE_W, -1));
      r->Add(s, 1, wxALIGN_CENTER_VERTICAL); r->Add(v, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, S2);
      into->Add(r, 0, wxEXPAND | wxBOTTOM, S2);
      auto h = [s, v, set, fmt, busy](wxScrollEvent &) { v->SetLabel(fmt(s->GetValue())); if(busy()) return; set(s->GetValue()); };
      s->Bind(wxEVT_SCROLL_THUMBTRACK, h); s->Bind(wxEVT_SCROLL_CHANGED, h);
      return [s, v, get, fmt]() { s->SetValue(get()); v->SetLabel(fmt(get())); };
   }

   std::function<void()> choiceRow(wxWindow *parent, wxSizer *into, const wxString &label, const std::vector<wxString> &items,
                                   std::function<int()> get, std::function<void(int)> set, std::function<bool()> busy)
   {
      wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL);
      wxStaticText *lab = Ui::label(parent, label, LABEL_W); Help::attach(lab, label);
      r->Add(lab, 0, wxALIGN_CENTER_VERTICAL);
      wxChoice *c = new wxChoice(parent, wxID_ANY, wxDefaultPosition, wxSize(170, -1));
      Help::attach(c, label);
      for(auto &i : items) c->Append(i);
      r->Add(c, 0, wxALIGN_CENTER_VERTICAL);
      into->Add(r, 0, wxBOTTOM, S2);
      c->Bind(wxEVT_CHOICE, [c, set, busy](wxCommandEvent &) { if(!busy()) set(c->GetSelection()); });
      return [c, get]() { c->SetSelection(get()); };
   }

   std::function<void()> checkRow(wxWindow *parent, wxSizer *into, const wxString &label, std::function<bool()> get,
                                  std::function<void(bool)> set, std::function<bool()> busy, const wxString &tip)
   {
      ThemedCheckBox *c = new ThemedCheckBox(parent, wxID_ANY, label);
      if(!tip.empty()) c->SetToolTip(tip); else Help::attach(c, label);
      into->Add(c, 0, wxBOTTOM, S2);
      c->Bind(wxEVT_CHECKBOX, [c, set, busy](wxCommandEvent &) { if(!busy()) set(c->GetValue()); });
      return [c, get]() { c->SetValue(get()); };
   }

   std::function<void()> chipRow(wxWindow *parent, wxSizer *into, const std::vector<wxString> &labels, int breakAfter,
                                 std::function<int()> get, std::function<void(int)> set, std::function<bool()> busy)
   {
      wxWrapSizer *w = new wxWrapSizer(wxHORIZONTAL);
      auto chips = std::make_shared<std::vector<Chip*>>();
      for(size_t i = 0; i < labels.size(); i++)
      {
         Chip *c = new Chip(parent, labels[i], [i, set, busy]() { if(!busy()) set((int)i); });
         c->SetName(wxT("accent-magenta"));      // chip rows pick maps, and maps are magenta everywhere
         chips->push_back(c);
         w->Add(c, 0, wxRIGHT | wxBOTTOM, (int)i + 1 == breakAfter ? S3 + 4 : 4);
      }
      into->Add(w, 0, wxEXPAND | wxBOTTOM, S2);
      return [chips, get]() { int g = get(); for(size_t i = 0; i < chips->size(); i++) (*chips)[i]->setOn((int)i == g); };
   }
}
