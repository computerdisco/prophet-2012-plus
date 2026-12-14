#ifndef __HELPH__
#define __HELPH__

#include <wx/wx.h>

// In-app help: tooltips (written for this app, naming the Prophet 2000 manual section to read) and the Workflow Guide.
// The manual itself is not reproduced here: Help ▸ Open the Manual opens your copy or the online one.
namespace Help
{
   // the text for a control: "Context/Label" first, then "Label"; empty if unknown
   wxString tipFor(const wxString &context, const wxString &label);
   // pages set the context while they build a card, so "Attack" under "Volume envelope" gets its own explanation
   void setContext(const wxString &context);
   const wxString &context();
   // set the tooltip on `w` if there is one for this label (does nothing if the window already has a tooltip)
   void attach(wxWindow *w, const wxString &label);

   void showGuide(wxWindow *parent, const wxString &topic = wxEmptyString);   // Workflow Guide window; topic ids: samples, sounds, loop, sampleconfig, analogue, hex, maps, presets, sending, disks
   void openManual(wxWindow *parent);                                          // the user's PDF if set, else the online manual
   void chooseManualFile(wxWindow *parent);
}

#endif
