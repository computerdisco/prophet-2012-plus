#ifndef __WAVEDESIGNER_H__
#define __WAVEDESIGNER_H__

#include <wx/wx.h>
#include <vector>
#include "wavedesign.h"
#include "themedwidgets.h"

class MyPanel;
class Proph2000;
class Audio;
class WaveGen;
class WaveScope;

// Intuitive waveform designer: pick an engine, move a few macro controls, hear it, send it to a sample slot.
class WaveDesigner : public wxDialog
{
public:
   WaveDesigner(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, WaveGen *classic);
   ~WaveDesigner();
   void setSound(uint8_t sound);
   void runAutomap(int start, int width, int zones, bool stereo = false, float stereoWidth = 0.5f);   // also used by the headless test hook

private:
   enum { ID_ENG = 6000, ID_VAR = 6100, ID_MODE = 6200 };
   MyPanel *m_main;
   Proph2000 *m_proph;
   Audio *m_audio;
   WaveGen *m_classic;
   uint8_t m_sound;

   WD::Params m_p;
   WD::Result m_r;
   std::vector<uint16_t> m_words;

   ThemedToggleButton *m_eng[WD::ENG_COUNT];
   ThemedToggleButton *m_var[8];
   ThemedSlider *m_macro[WD::NUM_MACROS];
   wxStaticText *m_macro_label[WD::NUM_MACROS];
   wxChoice *m_note, *m_rate, *m_length;
   ThemedToggleButton *m_loop_btn, *m_shot_btn, *m_audition;
   ThemedSlider *m_decay;
   wxStaticText *m_decay_label, *m_info;
   ThemedButton *m_send, *m_automap, *m_random, *m_dice;
   WaveScope *m_scope;
   bool m_building;

   void setEngine(int e);
   void refreshVariantRow();
   void refreshMacros();
   void collect();                 // widgets -> params
   void rerender(bool full = true);
   void startPlayback();
   void stopPlayback();
   void onSend();
   void onAutomap();
   void onRandomise(bool anyEngine);      // generative: a musical random setting of the macros / variant / harmonics
   void writeSample(uint8_t sound, const WD::Params &p, const std::vector<uint16_t> &words, const WD::Result &r);
};

#endif
