#include "types.h"
#include <wx/wx.h>
#include <wx/textfile.h>
#include <wx/stdpaths.h>
#include <wx/filename.h>
#include "themedbutton.h"
#include <algorithm>
#include <vector>
#include "viewswitcher.h"
#include "ui.h"

// the choice is remembered per page in a tiny text file next to the settings
static wxString prefPath() { return wxStandardPaths::Get().GetUserDataDir() + wxT("/views.txt"); }

bool ViewSwitcher::loadPref(const wxString &key)
{
   wxTextFile f(prefPath());
   if(!f.Exists() || !f.Open()) return false;
   for(size_t i = 0; i < f.GetLineCount(); i++) if(f.GetLine(i) == key + wxT("=classic")) return true;
   return false;
}

void ViewSwitcher::savePref(const wxString &key, bool classic)
{
   wxFileName::Mkdir(wxStandardPaths::Get().GetUserDataDir(), wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
   wxTextFile f(prefPath());
   if(f.Exists()) f.Open(); else f.Create();
   for(size_t i = f.GetLineCount(); i-- > 0;) if(f.GetLine(i).StartsWith(key + wxT("="))) f.RemoveLine(i);
   f.AddLine(key + (classic ? wxT("=classic") : wxT("=friendly")));
   f.Write(); f.Close();
}

static std::vector<ViewSwitcher*> &switchers() { static std::vector<ViewSwitcher*> v; return v; }

ViewSwitcher::~ViewSwitcher() { auto &v = switchers(); v.erase(std::remove(v.begin(), v.end(), this), v.end()); }

ViewSwitcher::ViewSwitcher(wxWindow *parent, const wxString &key) :
   wxPanel(parent, wxID_ANY), m_key(key), m_friendly(NULL), m_classic(NULL), m_button(NULL), m_stack(NULL), m_back(NULL), m_classic_on(false)
{
   m_classic_on = loadPref(key);
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxBoxSizer *bar = new wxBoxSizer(wxHORIZONTAL);
   // classic layout only: a plain way back, where the eye starts, in the page's own colour
   ThemedButton *back = new ThemedButton(this, wxID_ANY, wxString::FromUTF8("\xE2\x80\xB9  Back"), wxDefaultPosition, wxSize(140, 30));
   back->SetName(key == wxT("maps") ? wxT("accent-magenta") : key == wxT("presets") ? wxT("accent-blue") : wxT("accent-teal"));
   back->SetToolTip(wxT("Back to the new layout."));
   m_back = back;
   bar->Add(m_back, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 12);
   bar->AddStretchSpacer(1);
   ThemedButton *s = new ThemedButton(this, wxID_ANY, wxT("One column"), wxDefaultPosition, wxSize(150, 26));
   s->SetToolTip(wxT("Lay the cards out top to bottom in one column, or side by side in columns."));
   m_stack = s;
   bar->Add(m_stack, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
   ThemedButton *b = new ThemedButton(this, wxID_ANY, wxT("Classic layout"), wxDefaultPosition, wxSize(150, 26));
   b->SetToolTip(wxT("Switch between the friendlier layout and the original one."));
   m_button = b;
   bar->Add(m_button, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
   v->Add(bar, 0, wxEXPAND | wxTOP | wxBOTTOM, 4);
   SetSizer(v);
   m_button->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { showClassic(!m_classic_on); });
   m_back->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { CallAfter([this]() { showClassic(false); }); });
   m_stack->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { Ui::setStackedLayout(!Ui::stackedLayout()); });
   switchers().push_back(this);
   Ui::onStackedChanged = []() { for(ViewSwitcher *v : switchers()) v->refreshLabels(); };
}

void ViewSwitcher::setViews(wxWindow *friendly, wxWindow *classic)
{
   m_friendly = friendly; m_classic = classic;
   GetSizer()->Add(m_friendly, 1, wxEXPAND);
   GetSizer()->Add(m_classic, 1, wxEXPAND);
   apply();
}

void ViewSwitcher::showClassic(bool on)
{
   m_classic_on = on;
   savePref(m_key, on);
   apply();
}

void ViewSwitcher::apply(void)
{
   if(m_friendly) GetSizer()->Show(m_friendly, !m_classic_on);
   if(m_classic) GetSizer()->Show(m_classic, m_classic_on);
   m_button->SetLabel(wxT("Classic layout"));
   m_button->Show(!m_classic_on);
   m_back->Show(m_classic_on);
   m_stack->Show(!m_classic_on);
   m_stack->SetLabel(Ui::stackedLayout() ? wxT("Side by side") : wxT("One column"));
   Layout();
   Refresh();
}
