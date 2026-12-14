#ifndef __DRUMSYNTHDLGH__
#define __DRUMSYNTHDLGH__

#include <wx/wx.h>
#include <vector>
#include <stdint.h>
#include "drumsynth.h"

class Audio;
class ThemedSlider;
class ThemedToggleButton;
class ThemedButton;
class DrumScope;

// "Syncussion" window: design one synthesised drum hit (kick, snare, tom, syn tom, hat, clap, perc), hear it, and send it to a pad.
class DrumSynthDlg : public wxDialog
{
public:
   DrumSynthDlg(wxWindow *parent, Audio *audio, int pad, const DS::Params *start = NULL);      // start: a hit to carry on editing
   const DS::Params &params() const { return m_p; }
   void setType(int type, bool randomise = false);
   const std::vector<uint16_t> &words() const { return m_words; }
   wxString hitName() const { return m_name; }
   bool accepted() const { return m_accepted; }

private:
   Audio *m_audio;
   int m_pad;
   DS::Params m_p;
   std::vector<float> m_data;
   std::vector<uint16_t> m_words;
   wxString m_name;
   bool m_accepted, m_building;
   ThemedToggleButton *m_type[DS::T_COUNT];
   ThemedToggleButton *m_style[DS::ST_COUNT];
   ThemedSlider *m_macro[DS::NUM_MACROS];
   wxStaticText *m_macro_label[DS::NUM_MACROS];
   wxStaticText *m_info;
   ThemedButton *m_voice;
   DrumScope *m_scope;
   unsigned m_roll;

   void show(void);
   void collect(void);
   void rerender(bool audition);
   void play(void);
   void refreshLabels(void);
};

#endif
