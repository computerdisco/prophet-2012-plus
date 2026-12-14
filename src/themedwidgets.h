#ifndef __THEMEDWIDGETS_H__
#define __THEMEDWIDGETS_H__

#include <wx/wx.h>
#include <functional>
#include <vector>
#include <wx/slider.h>
#include <wx/checkbox.h>
#include <wx/button.h>
#include <wx/tglbtn.h>
#include <wx/spinctrl.h>
#include "themedbutton.h"

// Flat, square, front-panel style replacements for the native checkbox and slider.
// They keep the API and the events of wxCheckBox / wxSlider, so the generated layout code is unchanged.

class ThemedCheckBox : public wxControl
{
public:
   ThemedCheckBox(wxWindow *parent, wxWindowID id, const wxString &label = wxEmptyString,
                  const wxPoint &pos = wxDefaultPosition, const wxSize &size = wxDefaultSize,
                  long style = 0, const wxValidator &validator = wxDefaultValidator,
                  const wxString &name = wxT("checkbox"));
   bool GetValue() const { return m_value; }
   bool IsChecked() const { return m_value; }
   void SetValue(bool v) { m_value = v; Refresh(); }
   bool Enable(bool enable = true) wxOVERRIDE { bool r = wxControl::Enable(enable); Refresh(); return r; }
   void SetLabel(const wxString &l) wxOVERRIDE { wxControl::SetLabel(l); InvalidateBestSize(); Refresh(); }
   bool AcceptsFocus() const wxOVERRIDE { return false; }

protected:
   wxSize DoGetBestSize() const wxOVERRIDE;
private:
   void onPaint(wxPaintEvent &);
   void onMouse(wxMouseEvent &);
   void onErase(wxEraseEvent &) {}
   bool m_value, m_right, m_hover;
   wxDECLARE_EVENT_TABLE();
};

class ThemedSlider : public wxControl
{
public:
   ThemedSlider(wxWindow *parent, wxWindowID id, int value, int minValue, int maxValue,
                const wxPoint &pos = wxDefaultPosition, const wxSize &size = wxDefaultSize,
                long style = wxSL_HORIZONTAL, const wxValidator &validator = wxDefaultValidator,
                const wxString &name = wxT("slider"));
   int GetValue() const { return m_value; }
   void SetValue(int v);
   int GetMin() const { return m_min; }
   int GetMax() const { return m_max; }
   void SetRange(int lo, int hi) { m_min = lo; m_max = hi > lo ? hi : lo + 1; SetValue(m_value); }
   // API compatibility with wxSlider (no visible effect)
   void SetLineSize(int) {}
   void SetPageSize(int) {}
   void SetTickFreq(int) {}
   void SetThumbLength(int) {}
   void SetTick(int) {}
   bool Enable(bool enable = true) wxOVERRIDE { bool r = wxControl::Enable(enable); Refresh(); return r; }
   bool AcceptsFocus() const wxOVERRIDE { return false; }

protected:
   wxSize DoGetBestSize() const wxOVERRIDE;
private:
   bool vertical() const { return (m_style & wxSL_VERTICAL) != 0; }
   void geometry(wxRect &track, double &frac) const;
   int valueAt(const wxPoint &p) const;
   void sendScroll(wxEventType type);
   void onPaint(wxPaintEvent &);
   void onMouse(wxMouseEvent &);
   void onCaptureLost(wxMouseCaptureLostEvent &) { m_drag = false; Refresh(); }
   void onErase(wxEraseEvent &) {}
   int m_value, m_min, m_max;
   long m_style;
   bool m_drag, m_hover;
   wxDECLARE_EVENT_TABLE();
};

#include <wx/notebook.h>
#include <vector>

// Flat tab control: square keycap tabs (coloured group bar on the selected one) instead of the native pill tabs.
class ThemedNotebook : public wxControl
{
public:
   ThemedNotebook(wxWindow *parent, wxWindowID id, const wxPoint &pos = wxDefaultPosition, const wxSize &size = wxDefaultSize,
                  long style = 0, const wxString &name = wxT("notebook"));
   bool AddPage(wxWindow *page, const wxString &text, bool select = false, int imageId = -1);
   int SetSelection(size_t n);          // fires page-changed event like wxNotebook::SetSelection
   int ChangeSelection(size_t n);       // silent
   int GetSelection() const { return m_sel; }
   wxWindow *GetPage(size_t n) const { return n < m_pages.size() ? m_pages[n].page : NULL; }
   wxWindow *GetCurrentPage() const { return GetPage(m_sel); }
   size_t GetPageCount() const { return m_pages.size(); }
   bool SetPageText(size_t n, const wxString &text);
   void SetPagePulse(size_t n, bool on);   // a tab that slowly pulses red (used for the HEX tab)
   // The workflow bar: a row above the tabs numbering the steps of the Prophet's journey (1 Get sounds, 2 Shape, 3 Arrange, 4 Transfer).
   // stepOfPage gives each tab its step (1-3), or 0 for an extra that sits apart, quieter, at the right. 'transfer' is called when step 4 is clicked.
   void SetWorkflow(const std::vector<int> &stepOfPage, const std::function<void()> &transfer);
   void SetPageVisible(size_t n, bool visible);
   bool IsPageVisible(size_t n) const { return n < m_pages.size() ? m_pages[n].visible : false; }
   wxString GetPageText(size_t n) const { return n < m_pages.size() ? m_pages[n].text : wxString(); }
   bool AcceptsFocus() const wxOVERRIDE { return false; }

private:
   struct Page { Page() : page(NULL), pulse(false), visible(true) {} wxWindow *page; wxString text; bool pulse; bool visible; };
   std::vector<int> m_flow; std::function<void()> m_transfer; int m_hoverRail = -1;
   int stripH() const;
   void geometry(std::vector<wxRect> &tabs, wxRect rail[4], int &divX) const;
   int doSelect(size_t n, bool fire);
   void layoutPages();
   void tabRects(std::vector<wxRect> &r) const;
   void onPaint(wxPaintEvent &);
   void onSize(wxSizeEvent &e) { layoutPages(); Refresh(); e.Skip(); }
   void onMouse(wxMouseEvent &);
   void onErase(wxEraseEvent &) {}
   std::vector<Page> m_pages;
   int m_sel, m_hover;
   wxTimer m_pulse_timer;
   void onPulse(wxTimerEvent &) { Refresh(false); }
   wxDECLARE_EVENT_TABLE();
};


// A spin box whose little up/down stepper is redrawn as two dark keycaps (the native one is covered by an overlay).
// It is a real wxSpinCtrl underneath, so the values, ranges, typing and events are unchanged.
class SpinKeys;
class ThemedSpin : public wxSpinCtrl
{
public:
   ThemedSpin(wxWindow *parent, wxWindowID id = wxID_ANY, const wxString &value = wxEmptyString,
              const wxPoint &pos = wxDefaultPosition, const wxSize &size = wxDefaultSize,
              long style = wxSP_ARROW_KEYS, int min = 0, int max = 100, int initial = 0, const wxString &name = wxT("wxSpinCtrl"));
   void step(int dir);                      // one step up (+1) or down (-1), then the spin event
   bool Show(bool show = true) wxOVERRIDE;
   bool Enable(bool enable = true) wxOVERRIDE;
private:
   void place();
   SpinKeys *m_keys;
   wxDECLARE_CLASS(ThemedSpin);
};


// A pop-up choice drawn flat and square in the page colour (the native one is a rounded pill). Same API and events as wxChoice.
class ThemedChoice : public wxChoice
{
public:
   ThemedChoice() { }
   ThemedChoice(wxWindow *parent, wxWindowID id, const wxPoint &pos = wxDefaultPosition, const wxSize &size = wxDefaultSize,
                int n = 0, const wxString choices[] = NULL, long style = 0, const wxValidator &validator = wxDefaultValidator, const wxString &name = wxT("choice"));
   ThemedChoice(wxWindow *parent, wxWindowID id, const wxPoint &pos, const wxSize &size, const wxArrayString &choices,
                long style = 0, const wxValidator &validator = wxDefaultValidator, const wxString &name = wxT("choice"));
   void skin();
};


#define wxNotebook ThemedNotebook
#define wxCheckBox ThemedCheckBox
#define wxSlider ThemedSlider
#define wxSpinCtrl ThemedSpin
#define wxChoice ThemedChoice

#endif
