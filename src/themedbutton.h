#ifndef __THEMEDBUTTONH__
#define __THEMEDBUTTONH__

#include <wx/wx.h>
#include "theme.h"

// Owner-drawn replacement for wxButton / wxToggleButton (native Cocoa buttons ignore colours).
class ThemedButton : public wxControl
{
public:
   ThemedButton(wxWindow *parent, wxWindowID id, const wxString &label = wxEmptyString,
                const wxPoint &pos = wxDefaultPosition, const wxSize &size = wxDefaultSize,
                long style = 0, const wxValidator &validator = wxDefaultValidator,
                const wxString &name = wxT("button"));

   void setAccent(Theme::Accent a) { m_accent = a; Refresh(); }
   void setUseAccent(bool f) { m_use_accent = f; Refresh(); }
   bool Enable(bool enable = true) wxOVERRIDE;
   void SetLabel(const wxString &label) wxOVERRIDE;
   bool AcceptsFocus() const wxOVERRIDE { return false; }
   void SetDefault() {}

protected:
   ThemedButton() {}
   void init(bool toggle, const wxSize &size);
   wxSize DoGetBestSize() const wxOVERRIDE;
   void fire();

   bool m_toggle, m_value, m_hover, m_down, m_use_accent, m_flash;
   wxTimer m_flash_timer;
   Theme::Accent m_accent;

private:
   void onPaint(wxPaintEvent &);
   void onMouse(wxMouseEvent &);
   void onLeave(wxMouseEvent &);
   void onCaptureLost(wxMouseCaptureLostEvent &) { m_down = false; Refresh(); }
   void onErase(wxEraseEvent &) {}
   wxDECLARE_EVENT_TABLE();
};

class ThemedToggleButton : public ThemedButton
{
public:
   ThemedToggleButton(wxWindow *parent, wxWindowID id, const wxString &label = wxEmptyString,
                      const wxPoint &pos = wxDefaultPosition, const wxSize &size = wxDefaultSize,
                      long style = 0, const wxValidator &validator = wxDefaultValidator,
                      const wxString &name = wxT("togglebutton"));
   bool GetValue() const { return m_value; }
   void SetValue(bool v) { m_value = v; Refresh(); }
};

#endif
