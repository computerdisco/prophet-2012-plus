#ifndef __VIEWSWITCHERH__
#define __VIEWSWITCHERH__

#include <wx/wx.h>

// Hosts two versions of a page: the friendly layout and the original ("classic") one, with a small button to swap.
class ViewSwitcher : public wxPanel
{
public:
   ViewSwitcher(wxWindow *parent, const wxString &key);
   ~ViewSwitcher();
   void refreshLabels(void) { apply(); }
   void setViews(wxWindow *friendly, wxWindow *classic);
   bool classicShown() const { return m_classic_on; }
   void showClassic(bool on);

private:
   wxString m_key;
   wxWindow *m_friendly, *m_classic;
   wxControl *m_button, *m_stack, *m_back;
   bool m_classic_on;
   void apply(void);
   static bool loadPref(const wxString &key);
   static void savePref(const wxString &key, bool classic);
};

#endif
