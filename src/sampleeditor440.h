#ifndef __SAMPLEEDITOR440_H__
#define __SAMPLEEDITOR440_H__

#include <wx/wx.h>
#include <wx/spinctrl.h>
#include <vector>
#include <stdint.h>

class Studio440Panel;
class ThemedButton;
class ThemedToggleButton;
class ThemedSlider;
class Oled440;
class WaveView440;

// The sample editor of the Studio 440 tab: shows the selected pad's audio as a red waveform with its play and loop points, edits it (reverse, trim, cut,
// silence, fades, normalise, gain, EQ, blend, record) and plays it back, either plainly or the way the 440 would play it with the pad's settings.
class SampleEditor440 : public wxPanel
{
public:
   SampleEditor440(wxWindow *parent, Studio440Panel *owner);
   void refresh(void);                        // follow the selected pad: shown only when the pad holds a sound
   int pad(void) const;
private:
   friend class WaveView440;
   Studio440Panel *m_owner;
   WaveView440 *m_wave;
   ThemedButton *m_undo, *m_redo;
   ThemedToggleButton *m_loopOn, *m_snap;
   wxSpinCtrl *m_key;
   wxStaticText *m_keyName;
   ThemedSlider *m_vel, *m_len;
   Oled440 *m_velV, *m_lenV;
   wxChoice *m_set;
   std::vector<ThemedButton *> m_buttons;
   int m_lastPad;

   bool range(long &a, long &b);               // the selection, or the whole sample
   void edit(const std::vector<uint16_t> &w, const wxString &what, std::function<long(long)> mapPoint = nullptr);
   void doReverse(void); void doTrim(void); void doCut(void); void doSilence(void);
   void doFade(bool in); void doNormalise(void); void doGain(void);
   void doEq(void); void doBlend(void); void doRecord(void);
   void doLoopFromSelection(void); void doZeroCross(void);
   void hear440(bool plain);
   void updateKeyName(void);
   void syncButtons(void);
};

#endif
