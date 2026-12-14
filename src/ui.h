#ifndef __UIKIT_H__
#define __UIKIT_H__

// The shared look and the building blocks of the newer pages: one set of spacings, fonts and colours, plus
//   Card        a titled block (optionally foldable, with a one-line summary)
//   CardGrid    cards that re-flow into 1, 2 or 3 columns depending on the room (masonry), scrolling vertically
//   SelectorBar the row of numbered keys (SOUNDS: / MAPS: / PRESETS:) that stretches with the window
//   ChipRow     quiet selection chips that wrap
//   *Row        label + control rows (slider, choice, check box) that share the same alignment
#include <wx/wx.h>
#include <wx/scrolwin.h>
#include <functional>
#include <vector>
#include "theme.h"

wxDECLARE_EVENT(EVT_UI_RELAYOUT, wxCommandEvent);

namespace Ui
{
   // one column, top to bottom, instead of the side-by-side columns (remembered, applies to every card page)
   bool stackedLayout();
   void setStackedLayout(bool on);
   extern std::function<void()> onStackedChanged;
   // spacing scale (points)
   const int S1 = 4, S2 = 8, S3 = 12, S4 = 16, S5 = 24;
   const int LABEL_W = 150;          // width of the label column in parameter rows
   const int VALUE_W = 92;           // width of the readout after a slider

   wxFont headingFont(double pt = 13);
   wxColour cardBorder();
   wxColour cardHeader();
   wxColour muted();
   wxColour accentLight(Theme::Accent a);

   wxStaticText *note(wxWindow *parent, const wxString &text);      // small, quiet explanatory text
   wxStaticText *label(wxWindow *parent, const wxString &text, int minWidth = 0);

   // ---- Card ------------------------------------------------------------------------------------------------
   class Card : public wxPanel
   {
   public:
      Card(wxWindow *parent, const wxString &title, bool collapsible = false, bool open = true, Theme::Accent accent = Theme::ACCENT_BLUE);
      wxBoxSizer *body() { return m_body; }
      void setSummary(const wxString &s);
      bool isOpen() const { return m_open; }
      void setOpen(bool open);
      void finish();                                     // call once the body has been filled
      std::function<void(int)> onWidth;                  // told the width it was given (to wrap text, etc.)
   private:
      friend class CardHeader;
      wxString m_title, m_summary;
      bool m_collapsible, m_open;
      Theme::Accent m_accent;
      wxWindow *m_header;
      wxBoxSizer *m_body, *m_outer;
      wxSizer *m_bodyWrap;
      int m_lastW;
      void applyOpen();
      void OnPaint(wxPaintEvent &);
      void OnSize(wxSizeEvent &);
   };

   // ---- CardGrid --------------------------------------------------------------------------------------------
   // A page is laid out in fixed columns: every card says which column it belongs to, so the arrangement is the same at every
   // window size (the columns just get wider). Only when the window is too narrow for the columns do they stack, in reading
   // order (left column first). A full-width card closes the band above it: later cards start below it.
   class CardGrid : public wxScrolledWindow
   {
   public:
      ~CardGrid();
      CardGrid(wxWindow *parent, int minCardWidth = 470, int maxColumns = 2, int maxContentWidth = 1900);
      void add(wxWindow *card, int column = 0);          // column 0..maxColumns-1, or FULL for the whole width
      static const int FULL = -1;
      void relayout();
   private:
      struct Item { wxWindow *w; int col; };
      std::vector<Item> m_items;
      int m_minW, m_maxCols, m_maxContent;
      bool m_inLayout;
      void OnSize(wxSizeEvent &e);
      void OnRelayout(wxCommandEvent &e);
   };

   // ---- SelectorBar -----------------------------------------------------------------------------------------
   class SelectorBar : public wxControl
   {
   public:
      SelectorBar(wxWindow *parent, const wxString &title, const std::vector<wxString> &keys, int groupBreakAfter, Theme::Accent accent,
                  std::function<void(int)> onSelect);
      void setSelected(int i) { if(i != m_sel) { m_sel = i; Refresh(false); } }
      int selected() const { return m_sel; }
      void setLit(int i, bool on);                 // keys that "hold something" (a sound in a slot) are drawn lighter
      wxSize DoGetBestSize() const override { return wxSize(400, 40); }
   private:
      wxString m_title; std::vector<wxString> m_keys; int m_break; Theme::Accent m_accent; std::function<void(int)> m_cb;
      int m_sel, m_hover;
      std::vector<char> m_lit;
      void geometry(std::vector<wxRect> &r) const;
      void OnPaint(wxPaintEvent &);
      void OnMouse(wxMouseEvent &);
   };

   // ---- Chips -----------------------------------------------------------------------------------------------
   class Chip : public wxControl
   {
   public:
      Chip(wxWindow *parent, const wxString &label, std::function<void()> cb);
      void setOn(bool on) { if(on != m_on) { m_on = on; Refresh(false); } }
   private:
      wxString m_label; bool m_on, m_hover; std::function<void()> m_cb;
      void OnPaint(wxPaintEvent &);
   };

   // each *Row adds a row to `into` and returns the function that refreshes it from the data.
   // `busy` is true while the page itself is writing values into the controls (no data is changed then).
   std::function<void()> sliderRow(wxWindow *parent, wxSizer *into, const wxString &label, int lo, int hi, std::function<int()> get,
                                   std::function<void(int)> set, std::function<wxString(int)> fmt, std::function<bool()> busy);
   std::function<void()> choiceRow(wxWindow *parent, wxSizer *into, const wxString &label, const std::vector<wxString> &items,
                                   std::function<int()> get, std::function<void(int)> set, std::function<bool()> busy);
   std::function<void()> checkRow(wxWindow *parent, wxSizer *into, const wxString &label, std::function<bool()> get,
                                  std::function<void(bool)> set, std::function<bool()> busy, const wxString &tip = wxEmptyString);
   std::function<void()> chipRow(wxWindow *parent, wxSizer *into, const std::vector<wxString> &labels, int breakAfter,
                                 std::function<int()> get, std::function<void(int)> set, std::function<bool()> busy);
}

#endif
