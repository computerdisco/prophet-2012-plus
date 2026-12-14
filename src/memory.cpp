#include "types.h"
#include <wx/wx.h>
#include "stopwatch.h"
#include <list>
#include <map>
using namespace std;
#include "proph2000.h"
#include "theme.h"
#include "memory.h"

namespace Mem
{
   unsigned bankCapacity(const Proph2000 *p) { return (p->getExtendedMemory() ? MAX_SAMPLE_BANK_WORDS_EXTENDED : MAX_SAMPLE_BANK_WORDS_UNEXTENDED) - 1; }

   unsigned bankUsed(const Proph2000 *p, int bank)
   {
      unsigned n = 0;
      for(int i = bank * 8; i < bank * 8 + 8; i++) n += const_cast<Proph2000*>(p)->getSampleWords((uint8_t)i);
      return n;
   }

   wxString describe(const Proph2000 *p)
   {
      return p->getExtendedMemory() ? wxString(wxT("512KW memory expansion: two banks of 256K words"))
                                    : wxString(wxT("Standard 256KW memory: two banks of 128K words"));
   }

   bool ask(wxWindow *parent, bool current, std::function<void(bool)> apply)
   {
      wxDialog dlg(parent, wxID_ANY, wxT("Which memory does your Prophet have?"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE);
      dlg.SetBackgroundColour(Theme::PANEL);
      wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
      wxStaticText *intro = new wxStaticText(&dlg, wxID_ANY,
         wxT("The editor sizes its memory bars, warnings, Automap and disk images to your sampler.\n"
             "A standard Prophet 2000 has 256K words of sample memory (two banks of 128K). The memory expansion\n"
             "board doubles that to 512K words (two banks of 256K)."));
      intro->SetFont(Theme::baseFont(14));
      v->Add(intro, 0, wxALL, 16);
      wxRadioButton *std_ = new wxRadioButton(&dlg, wxID_ANY, wxT("Standard memory  (256KW, banks of 128K)"), wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
      wxRadioButton *ext = new wxRadioButton(&dlg, wxID_ANY, wxT("With the 512KW memory expansion  (banks of 256K)"));
      std_->SetFont(Theme::baseFont(15, true)); ext->SetFont(Theme::baseFont(15, true));
      std_->SetValue(!current); ext->SetValue(current);
      v->Add(std_, 0, wxLEFT | wxRIGHT | wxBOTTOM, 20);
      v->Add(ext, 0, wxLEFT | wxRIGHT | wxBOTTOM, 20);
      wxStaticText *hint = new wxStaticText(&dlg, wxID_ANY, wxT("Not sure? Choose Standard: samples that fit it will always fit. You can change this any time in Options or on the Samples page."));
      hint->SetFont(Theme::baseFont(13)); hint->SetForegroundColour(Theme::mutedText());
      v->Add(hint, 0, wxLEFT | wxRIGHT | wxBOTTOM, 20);
      v->Add(dlg.CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 12);
      dlg.SetSizerAndFit(v);
      dlg.CentreOnParent();
      if(dlg.ShowModal() != wxID_OK) return false;
      apply(ext->GetValue());
      return true;
   }
}
