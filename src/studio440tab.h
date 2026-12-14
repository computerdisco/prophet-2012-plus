#ifndef __STUDIO440TAB_H__
#define __STUDIO440TAB_H__

// The Studio 440 tab: a strip of two sub-tabs, SOUNDS AND KIT (the guided load / edit / output page) and SEQUENCER (the drum-grid sequence editor).

#include <wx/wx.h>

class MyPanel;
class Proph2000;
class Audio;
class MIDI;
class Studio440Panel;
class Sequencer440;
class ThemedButton;

class Studio440Tab : public wxPanel
{
public:
   Studio440Tab(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, MIDI *midi);
   Studio440Panel *sounds(void) const { return m_sounds; }
   Sequencer440 *seq(void) const { return m_seq; }
   void showSub(int i);                       // 0 sounds and kit, 1 sequencer
   int sub(void) const { return m_sub; }
private:
   Studio440Panel *m_sounds; Sequencer440 *m_seq; ThemedButton *m_b[2]; int m_sub;
};

#endif
