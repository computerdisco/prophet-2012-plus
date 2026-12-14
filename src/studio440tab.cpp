#include "types.h"
#include <wx/wx.h>
using namespace std;
#include "stopwatch.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "main.h"
#include "studio440dlg.h"
#include "sequencer440.h"
#include "studio440tab.h"
#include "audio.h"

Studio440Tab::Studio440Tab(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, MIDI *midi) : wxPanel(parent, wxID_ANY), m_sounds(NULL), m_seq(NULL), m_sub(0)
{
   SetBackgroundColour(Theme::PANEL); SetName(wxT("accent-red"));
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxBoxSizer *strip = new wxBoxSizer(wxHORIZONTAL);
   const wxChar *names[2] = { wxT("SOUNDS AND KIT"), wxT("SEQUENCER") };
   for(int i = 0; i < 2; i++)
   {
      m_b[i] = new ThemedButton(this, wxID_ANY, names[i], wxDefaultPosition, wxSize(190, 34));
      strip->Add(m_b[i], 0, wxRIGHT, 8);
      m_b[i]->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent &) { showSub(i); });
   }
   v->Add(strip, 0, wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, 10);
   m_sounds = new Studio440Panel(this, main, proph, audio, midi);
   m_seq = new Sequencer440(this, main, m_sounds, audio);
   v->Add(m_sounds, 1, wxEXPAND); v->Add(m_seq, 1, wxEXPAND);
   SetSizer(v);
   showSub(0);
}

void Studio440Tab::showSub(int i)
{
   m_sub = i == 1 ? 1 : 0;
   if(m_sub != 1 && m_seq) m_seq->stopPlayback();
   m_sounds->Show(m_sub == 0); m_seq->Show(m_sub == 1);
   for(int k = 0; k < 2; k++) { m_b[k]->SetName(k == m_sub ? wxT("accent-red") : wxT("")); m_b[k]->Refresh(); }
   Layout();
}
