#ifndef __THEMEH__
#define __THEMEH__

#include <wx/wx.h>
#include <functional>

// Look inspired by the Sequential Prophet 2000/2002 front panels:
// matte black body, slate-grey label buttons, coloured function buttons, red LEDs.
namespace Theme
{
   enum Accent { ACCENT_SLATE, ACCENT_TEAL, ACCENT_BLUE, ACCENT_MAGENTA, ACCENT_GOLD, ACCENT_RED };

   const wxColour PANEL(0x15, 0x15, 0x17);
   const wxColour PANEL_LIGHT(0x2a, 0x2a, 0x2d);
   const wxColour TEXT(0xe4, 0xe4, 0xe6);
   const wxColour LED_ON(0xff, 0x2a, 0x1a);
   const wxColour LED_OFF(0x6a, 0x16, 0x1a);
   const wxColour LEGEND(0xf4, 0xf1, 0xe8);   // off-white legend print

   wxColour accentColour(Accent a);
   wxColour controlAccent(const wxWindow *w);   // the colour of the page a control sits on (teal, blue for Presets, magenta for Maps)

   // Walks the window tree: dark panels, readable fonts, accent for themed buttons.
   void apply(wxWindow *win, Accent accent = ACCENT_SLATE);
   void forceDarkAppearance();
   void skinChoice(wxWindow *choice, const wxColour &edge);   // flat, square, dark look for a native pop-up menu button
   // Make 'win' lay out as if it were 'logical' units large while occupying its real frame (zoom).
   void setViewZoom(wxWindow *win, const wxSize &logical);
   // Zoom 'win' so a layout designed for 'base' fits its current client size; returns the scale.
   double zoomToFit(wxWindow *win, const wxSize &base);
   // Draws the value of a spin box or read-only text box as lit dot-matrix (OLED style) over the control. Clicking a spin box's dots switches to typing; leaving it puts the dots back.
   void oled(wxWindow *control);
   // Runs fn on the main thread when the app is asked to terminate (SIGTERM, e.g. a restart): used to cancel a Studio 440 transfer cleanly first.
   void onTerminateSignal(std::function<void()> fn);
   wxFont baseFont(int pointsize, bool bold = false);   // never smaller than 12 points
   // reading and motion preferences (View menu); stored in the settings
   bool highContrast();      void setHighContrast(bool on);
   bool reduceMotion();      void setReduceMotion(bool on);
   wxColour mutedText();     // secondary text: brighter in high contrast
}

#endif
