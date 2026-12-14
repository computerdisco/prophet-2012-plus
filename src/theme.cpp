#include "theme.h"
#include "help.h"
#include "themedbutton.h"
#include "themedwidgets.h"
#include <wx/notebook.h>

namespace Theme
{
   wxColour accentColour(Accent a)
   {
      switch(a)
      {
         case ACCENT_TEAL:    return wxColour(0x3d, 0xb0, 0xaa);
         case ACCENT_BLUE:    return wxColour(0x2f, 0x6a, 0xc2);
         case ACCENT_MAGENTA: return wxColour(0xb8, 0x2a, 0x68);
         case ACCENT_GOLD:    return wxColour(0xd0, 0x8a, 0x2a);
         case ACCENT_RED:     return wxColour(0xd0, 0x22, 0x1e);   // the Studio 440 page: red, black, grey and white only
         default:             return wxColour(0x8f, 0x98, 0xa5);   // slate grey keycaps
      }
   }

   wxColour controlAccent(const wxWindow *w)
   {
      for(const wxWindow *p = w; p; p = p->GetParent())
      {
         if(p->GetName() == wxT("accent-teal")) return accentColour(ACCENT_TEAL);
         if(p->GetName() == wxT("accent-magenta")) return accentColour(ACCENT_MAGENTA);
         if(p->GetName() == wxT("accent-blue")) return accentColour(ACCENT_BLUE);
         if(p->GetName() == wxT("accent-gold")) return accentColour(ACCENT_GOLD);
         if(p->GetName() == wxT("accent-red")) return accentColour(ACCENT_RED);
      }
      return accentColour(ACCENT_TEAL);
   }

   static bool g_hc = false, g_rm = false;
   bool highContrast() { return g_hc; }
   void setHighContrast(bool on) { g_hc = on; }
   bool reduceMotion() { return g_rm; }
   void setReduceMotion(bool on) { g_rm = on; }
   wxColour mutedText() { return g_hc ? wxColour(0xd2, 0xd6, 0xde) : wxColour(0xa4, 0xa9, 0xb4); }

   wxFont baseFont(int pointsize, bool bold)
   {
      wxFont f = wxSystemSettings::GetFont(wxSYS_DEFAULT_GUI_FONT);
      f.SetPointSize(pointsize < 12 ? 12 : pointsize);
      if(bold) f.SetWeight(wxFONTWEIGHT_BOLD);
      return f;
   }

   static void applyRec(wxWindow *w, Accent accent)
   {
      if(w->GetName() == wxT("accent-red")) accent = ACCENT_RED;      // the Studio 440 tab is red, black, grey and white throughout
      if(ThemedButton *b = dynamic_cast<ThemedButton*>(w))
      {
         b->setAccent(accent);
         b->setUseAccent(false);   // group bars are reserved for explicit use; every-row bars were too busy
      }
      else if(dynamic_cast<wxPanel*>(w) && !dynamic_cast<wxNotebook*>(w))
      {
         w->SetBackgroundColour(PANEL);
         w->SetForegroundColour(TEXT);
      }
      else if(dynamic_cast<wxStaticText*>(w) || dynamic_cast<wxStaticBox*>(w))   // radio boxes keep their native font: their width is fixed at creation and the labels would clip
      {
         wxFont old = w->GetFont();
         bool bold = old.GetWeight() >= wxFONTWEIGHT_BOLD;
         wxStaticText *heading = dynamic_cast<wxStaticText*>(w);
         if(heading && bold && heading->GetBackgroundColour() != *wxBLACK && !heading->GetLabel().empty())
         {
            // section titles: coloured italic condensed capitals, like the group legends on the front panel
            wxFont hf(14, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD, false, wxT("Avenir Next Condensed"));
            if(!hf.IsOk() || !hf.GetFaceName().Contains(wxT("Condensed"))) { hf = baseFont(13, true); hf.SetStyle(wxFONTSTYLE_ITALIC); }
            heading->SetFont(hf);
            heading->SetLabel(heading->GetLabel().Upper());
            heading->SetForegroundColour(accentColour(accent == ACCENT_SLATE ? ACCENT_TEAL : accent).ChangeLightness(accent == ACCENT_TEAL ? 100 : 135));
            goto children;
         }
         // keep tiny/small labels readable, never shrink below 11pt
         w->SetFont(baseFont(13, bold));
         if(wxStaticText *lab = dynamic_cast<wxStaticText*>(w)) Help::attach(lab, lab->GetLabel());   // hovering a label explains the control next to it
         // static texts with an explicit black background (bank labels etc.) keep their colours
         if(wxStaticText *st = dynamic_cast<wxStaticText*>(w))
         {
            if(st->GetBackgroundColour() != *wxBLACK)
               st->SetForegroundColour(TEXT);
         }
         else
            w->SetForegroundColour(TEXT);
      }

      children:
      wxNotebook *nb = dynamic_cast<wxNotebook*>(w);
      if(nb)
      {
         static const Accent page_accent[] = { ACCENT_TEAL, ACCENT_BLUE, ACCENT_MAGENTA, ACCENT_BLUE, ACCENT_GOLD };
         for(size_t i = 0; i < nb->GetPageCount(); i++)
            applyRec(nb->GetPage(i), (accent == ACCENT_SLATE && i < 5) ? page_accent[i] : accent);
         return;
      }
      const wxWindowList &kids = w->GetChildren();
      for(wxWindowList::compatibility_iterator n = kids.GetFirst(); n; n = n->GetNext())
         applyRec(n->GetData(), accent);
   }

   // fonts changed after the sizers were built: recompute best sizes and layouts bottom-up
   static void relayout(wxWindow *w)
   {
      const wxWindowList &kids = w->GetChildren();
      for(wxWindowList::compatibility_iterator n = kids.GetFirst(); n; n = n->GetNext())
         relayout(n->GetData());
      w->InvalidateBestSize();
      if(w->GetSizer())
         w->Layout();
   }

   void apply(wxWindow *win, Accent accent)
   {
      win->SetBackgroundColour(PANEL);
      applyRec(win, accent);
      relayout(win);
      win->Refresh();
   }
}
