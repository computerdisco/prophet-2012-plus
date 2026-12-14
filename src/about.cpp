#include "types.h"
//#include <unistd.h>
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include "GUILayout.h"
#include "about.h"
#include "main.h"
#include "theme.h"
#include "themedwidgets.h"
#include <wx/stdpaths.h>
#include <wx/image.h>

// "prophet 2012" in the style of the logo on the front of the Sequential Prophet 2000, plus the credits.
class AboutPanel : public wxControl
{
public:
   AboutPanel(wxWindow *parent) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(620, 585), wxBORDER_NONE)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT);
      SetMinSize(wxSize(620, 585));
      Bind(wxEVT_PAINT, &AboutPanel::onPaint, this);
      if(!wxImage::FindHandler(wxBITMAP_TYPE_PNG))
         wxImage::AddHandler(new wxPNGHandler);
      wxString f = wxStandardPaths::Get().GetResourcesDir() + wxT("/plus_logo.png");   // the "plus +" artwork of the Prophet 2002 plus
      if(wxFileExists(f))
         m_plus.LoadFile(f, wxBITMAP_TYPE_PNG);
   }

private:
   wxImage m_plus;
   static wxFont logoFont(int size)
   {
      wxFont f(size, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL, false, wxT("Impact"));
      if(!f.IsOk() || !f.GetFaceName().Contains(wxT("Impact")))
         f = wxFont(size, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD, false, wxT("Arial Narrow"));
      return f;
   }
   static wxFont textFont(int size, bool italic_bold)
   {
      wxFont f(size, wxFONTFAMILY_SWISS, italic_bold ? wxFONTSTYLE_ITALIC : wxFONTSTYLE_NORMAL,
               italic_bold ? wxFONTWEIGHT_BOLD : wxFONTWEIGHT_MEDIUM, false, wxT("Avenir Next Condensed"));
      if(!f.IsOk() || !f.GetFaceName().Contains(wxT("Condensed")))
         f = Theme::baseFont(size - 1, italic_bold);
      return f;
   }

   void onPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      dc.SetBackground(wxBrush(Theme::PANEL));
      dc.Clear();
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      const double W = GetClientSize().x;
      double tw, th;

      // --- logo: blue triangle, "prophet" in off-white, "2012" in teal right-aligned underneath
      // the front-panel lettering is tall and narrow, so Impact is condensed horizontally
      const wxColour cream(0xee, 0xea, 0xdc), teal(0x3d, 0xb0, 0xaa), blue(0x46, 0x78, 0xcd);
      const double SX = 0.60, SY = 1.22;
      gc->SetFont(logoFont(96), cream);
      gc->GetTextExtent(wxT("prophet"), &tw, &th);
      double w1 = tw * SX;
      // the "plus +" artwork after the number (as on the Prophet 2002 plus logo); text fallback if the file is missing
      wxFont pf(80, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_NORMAL, false, wxT("Apple Chancery"));
      if(!pf.IsOk() || !pf.GetFaceName().Contains(wxT("Chancery"))) pf = textFont(70, true);
      const double PLUS_W = 200;
      double plus_h = 0;
      double tw3 = 0, th3 = 0;
      if(m_plus.IsOk())
      {
         tw3 = PLUS_W;
         plus_h = PLUS_W * m_plus.GetHeight() / m_plus.GetWidth();
      }
      else
      {
         gc->SetFont(pf, cream);
         gc->GetTextExtent(wxT("plus"), &tw3, &th3);
      }
      double lx = (W - (w1 + tw3 + 8)) / 2 + 28, ly = 18;
      gc->SetFont(logoFont(96), cream);
      gc->PushState();
      gc->Translate(lx, ly);
      gc->Scale(SX, SY);
      gc->DrawText(wxT("prophet"), 0, 0);
      gc->PopState();
      double right = lx + w1;
      gc->SetFont(logoFont(96), teal);
      double tw2, th2;
      gc->GetTextExtent(wxT("2012"), &tw2, &th2);
      double w2 = tw2 * SX;
      double y2 = ly + th * SY * 0.74;
      gc->PushState();
      gc->Translate(right - w2, y2);
      gc->Scale(SX, SY);
      gc->DrawText(wxT("2012"), 0, 0);
      gc->PopState();
      if(m_plus.IsOk())
      {
         wxGraphicsBitmap bm = gc->CreateBitmapFromImage(m_plus);
         gc->DrawBitmap(bm, right + 8, y2 + th2 * SY * 0.55 - plus_h * 0.72, PLUS_W, plus_h);
      }
      else
      {
         gc->SetFont(pf, cream);
         for(int dx = 0; dx <= 1; dx++)   // two passes: the script face has no bold, this thickens it
            gc->DrawText(wxT("plus"), right + 8 + dx * 0.9, y2 + th2 * SY * 0.50 - th3 * 0.62);
      }
      // triangle pointing at the lettering (as on the front panel)
      gc->SetPen(*wxTRANSPARENT_PEN);
      gc->SetBrush(wxBrush(blue));
      wxGraphicsPath tri = gc->CreatePath();
      double ty = ly + th * SY * 0.42;
      tri.MoveToPoint(lx - 52, ty - 28);
      tri.AddLineToPoint(lx - 52, ty + 28);
      tri.AddLineToPoint(lx - 10, ty);
      tri.CloseSubpath();
      gc->FillPath(tri);

      double y = ly + th * SY * 0.74 + th2 * SY * 0.86 + 20;
      gc->SetBrush(wxBrush(teal));
      gc->DrawRectangle(40, y, W - 80, 3);
      y += 14;

      // --- subtitle
      gc->SetFont(textFont(14, false), wxColour(0xb4, 0xb8, 0xc0));
      wxString sub = wxT("SAMPLE EDITOR & LIBRARIAN FOR THE SEQUENTIAL PROPHET 2000 / 2002");
      gc->GetTextExtent(sub, &tw, &th);
      gc->DrawText(sub, (W - tw) / 2, y);
      y += th + 4;
      gc->SetFont(textFont(13, false), wxColour(0x8a, 0x8e, 0x96));
      wxString ver = wxString::Format(wxT("%s  ·  macOS (Apple Silicon)  ·  built %s"), wxString::FromUTF8(VERSION_STR), wxString::FromUTF8(__DATE__));
      gc->GetTextExtent(ver, &tw, &th);
      gc->DrawText(ver, (W - tw) / 2, y);
      y += th + 22;

      // --- credits: legend-style headings (coloured italic caps) with the names underneath
      struct Credit { const wxChar *head; const wxChar *l1; const wxChar *l2; wxColour col; };
      Credit credits[] = {
         { wxT("ORIGINAL EDITOR"), wxT("Marius Goebel  ·  Bertil"), wxT("written for the Prophet 2000 / 2002 community"), teal },
         { wxT("MACOS PORT, REDESIGN & DISK TOOLS · 2026"), wxT("James Bell  &  Claude"), wxT("Apple Silicon build, new panel look, floppy-image import/export"), wxColour(0xd2, 0x3a, 0x7a) },
         { wxT("PROPHET 2000 DISK FORMAT"), wxT("Klaus Michael Indlekofer  (p2000floppy)"), wxT("format documentation and reference tools"), wxColour(0x5a, 0x8c, 0xe6) },
      };
      for(size_t i = 0; i < sizeof(credits) / sizeof(credits[0]); i++)
      {
         gc->SetFont(textFont(14, true), credits[i].col);
         gc->GetTextExtent(credits[i].head, &tw, &th);
         gc->DrawText(credits[i].head, (W - tw) / 2, y);
         y += th + 2;
         gc->SetFont(textFont(17, false), cream);
         gc->GetTextExtent(credits[i].l1, &tw, &th);
         gc->DrawText(credits[i].l1, (W - tw) / 2, y);
         y += th;
         gc->SetFont(textFont(12, false), wxColour(0x8a, 0x8e, 0x96));
         gc->GetTextExtent(credits[i].l2, &tw, &th);
         gc->DrawText(credits[i].l2, (W - tw) / 2, y);
         y += th + 14;
      }
      gc->SetFont(textFont(12, false), wxColour(0x8a, 0x8e, 0x96));
      wxString foot = wxT("Open source and free forever  ·  built with wxWidgets, PortAudio, RtMidi, libsamplerate");
      gc->GetTextExtent(foot, &tw, &th);
      gc->DrawText(foot, (W - tw) / 2, y);
      delete gc;
   }
};

About::About(wxWindow* parent, wxWindowID id):
   AboutDlg(parent)
{
   // keep the generated dialog object (the rest of the app uses it) but replace its contents
   const wxWindowList &kids = GetChildren();
   for(wxWindowList::compatibility_iterator n = kids.GetFirst(); n; n = n->GetNext())
      n->GetData()->Hide();

   SetTitle(wxT("About Prophet 2012 Plus"));
   SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *sizer = new wxBoxSizer(wxVERTICAL);
   sizer->Add(new AboutPanel(this), 0, wxALIGN_CENTER_HORIZONTAL);
   ThemedButton *close = new ThemedButton(this, wxID_OK, wxT("Close"), wxDefaultPosition, wxSize(120, 30));
   close->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { EndModal(wxID_OK); });
   sizer->Add(close, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 18);
   SetSizer(sizer, true);
   SetMinSize(wxSize(-1, -1));
   Fit();
   CentreOnParent();
}


About::~About()
{
}
