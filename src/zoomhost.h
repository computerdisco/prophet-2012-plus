#ifndef __ZOOMHOSTH__
#define __ZOOMHOSTH__

#include <wx/wx.h>

// Hosts a page that was designed for one fixed size (the classic layouts): it is scaled to fit the space it is given
// and centred. New pages do not need this: they lay themselves out in the space available.
class ZoomHost : public wxPanel
{
public:
   ZoomHost(wxWindow *parent, double minScale = 0.5, double maxScale = 1.6);
   void setContent(wxWindow *content, const wxSize &base = wxDefaultSize);   // content must be a child of this host
   double scale() const { return m_scale; }
   // For a classic (generated) page inside a ZoomHost: call from its constructor. Once its controls have their real sizes, every column is made as wide as what it
   // holds and the host is told the size the page really needs; measured too early, columns were squeezed or cut off.
   static void remeasureLater(wxWindow *page);

private:
   wxWindow *m_content;
   wxSize m_base;
   double m_minScale, m_maxScale, m_scale;
   void OnSize(wxSizeEvent &e);
   void relayout(int w, int h);
};

#endif
