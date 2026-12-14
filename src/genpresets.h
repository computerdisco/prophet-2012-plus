#ifndef __GENPRESETSH__
#define __GENPRESETSH__

#include <wx/wx.h>
#include <vector>
#include "wavedesign.h"

class MyPanel;
class Proph2000;
class Audio;

// Generative presets: pick Bass, Pad, Lead or Ambient and the app designs a whole instrument for the Prophet - the samples (the pads
// evolve slowly over their loop), their envelopes and filter, a keyboard map and a preset - different every time you press Generate.
// Hear it, press Generate again if you want another, and Keep it when you like it.
class GenPresets : public wxDialog
{
public:
   GenPresets(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio);
   ~GenPresets();
   bool kept() const { return m_kept; }

private:
   enum Cat { C_BASS = 0, C_PAD, C_LEAD, C_AMBIENT, C_COUNT };
   struct Zone { WD::Params p; WD::Result r; std::vector<uint16_t> words; int hi; };
   struct Analogue
   {
      int aAtt, aDec, aSus, aRel, aRel2;            // volume envelope (rates 0..63, sustain 0..255)
      int fAtt, fDec, fSus, fRel, fRel2;            // filter envelope
      int cutoff, reson, envAmt, keyTrack;          // filter (0..255, env amount -127..127)
      int velVol, velFilt, velAtt;                  // velocity response (-127..127)
   };
   MyPanel *m_main;
   Proph2000 *m_proph;
   Audio *m_audio;
   bool m_kept;
   int m_cat;
   float m_evolve;
   unsigned m_seed;
   std::vector<Zone> m_zones;
   Analogue m_a;
   wxString m_name;
   class ThemedToggleButton *m_cat_btn[C_COUNT];
   class ThemedSlider *m_evolve_slider;
   wxChoice *m_slot;
   wxStaticText *m_title, *m_info;
   class ThemedToggleButton *m_hear;
   class ThemedButton *m_keep;

   void generate(void);
   void refreshInfo(void);
   void hear(void);
   void stop(void);
   unsigned freeWords(int bank) const;
   void keep(void);
   void keepQuiet(void);
   void keepImpl(bool say);
   void writeSample(uint8_t sound, const Zone &z);
};

#endif
