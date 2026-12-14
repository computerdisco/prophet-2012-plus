#ifndef __MEMORYBAR_H__
#define __MEMORYBAR_H__

#include <wx/wx.h>

// Sample memory usage bar: black -> blue -> magenta -> teal gradient, marker every 10%.
class MemoryBar : public wxControl
{
public:
   MemoryBar(wxWindow *parent, wxWindowID id, int range = 100, const wxPoint &pos = wxDefaultPosition,
             const wxSize &size = wxDefaultSize, long style = 0);
   void SetValue(int value) { m_value = value < 0 ? 0 : (value > m_range ? m_range : value); Refresh(); }
   int GetValue() const { return m_value; }
   void SetRange(int range) { m_range = range > 0 ? range : 1; Refresh(); }
   bool AcceptsFocus() const wxOVERRIDE { return false; }

protected:
   wxSize DoGetBestSize() const wxOVERRIDE { return wxSize(400, 26); }

private:
   void onPaint(wxPaintEvent &);
   void onErase(wxEraseEvent &) {}
   int m_value, m_range;
   wxDECLARE_EVENT_TABLE();
};

#endif
