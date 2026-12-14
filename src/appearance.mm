#import <Cocoa/Cocoa.h>
#include "theme.h"

// wxWidgets 3.2 has no wxApp::SetAppearance, so ask AppKit directly:
// native controls (text fields, tabs, menus, scrollbars) then render in the dark style.
void Theme::forceDarkAppearance()
{
   if(@available(macOS 10.14, *))
      [NSApp setAppearance:[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua]];
}

void Theme::setViewZoom(wxWindow *win, const wxSize &logical)
{
   NSView *v = (NSView*)win->GetHandle();
   if(v)
   {
      [v setBoundsSize:NSMakeSize(logical.GetWidth(), logical.GetHeight())];
   }
}

double Theme::zoomToFit(wxWindow *win, const wxSize &base)
{
   wxSize cs = win->GetClientSize();
   if(cs.GetWidth() <= 0 || cs.GetHeight() <= 0)
      return 1.0;
   double sx = (double)cs.GetWidth() / base.GetWidth();
   double sy = (double)cs.GetHeight() / base.GetHeight();
   double s = sx < sy ? sx : sy;
   if(s < 0.5) s = 0.5;
   setViewZoom(win, wxSize((int)(cs.GetWidth() / s + 0.5), (int)(cs.GetHeight() / s + 0.5)));
   return s;
}

// the native pop-up button redrawn as a flat dark keycap with a thin accent edge (the menu it opens stays the system one)
void Theme::skinChoice(wxWindow *win, const wxColour &edge)
{
   NSView *v = (NSView*)win->GetHandle();
   if(!v || ![v isKindOfClass:[NSPopUpButton class]]) return;
   NSPopUpButton *b = (NSPopUpButton*)v;
   [b setBordered:NO];
   [b setWantsLayer:YES];
   CALayer *l = [b layer];
   l.backgroundColor = [[NSColor colorWithCalibratedRed:0x24/255.0 green:0x27/255.0 blue:0x2e/255.0 alpha:1.0] CGColor];
   l.borderColor = [[NSColor colorWithCalibratedRed:edge.Red()/255.0 green:edge.Green()/255.0 blue:edge.Blue()/255.0 alpha:0.75] CGColor];
   l.borderWidth = 1.0;
   l.cornerRadius = 3.0;
}


#include <dispatch/dispatch.h>
#include <signal.h>
static std::function<void()> g_termFn;
void Theme::onTerminateSignal(std::function<void()> fn)
{
   g_termFn = fn;
   signal(SIGTERM, SIG_IGN);
   dispatch_source_t s = dispatch_source_create(DISPATCH_SOURCE_TYPE_SIGNAL, SIGTERM, 0, dispatch_get_main_queue());
   dispatch_source_set_event_handler(s, ^{ if(g_termFn) g_termFn(); });
   dispatch_resume(s);
}
