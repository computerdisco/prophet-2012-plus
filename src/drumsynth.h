#ifndef __DRUMSYNTH_H__
#define __DRUMSYNTH_H__

// A small analogue-style drum voice in the manner of the old Syndrum / Syncussion pads: a pitched oscillator whose pitch
// sweeps downward, mixed with noise, with its own decays. Renders ONE hit (a one-shot), no looping.
// No wxWidgets dependency.

#include <stdint.h>
#include <vector>

namespace DS
{
   enum Type { T_KICK = 0, T_SNARE, T_TOM, T_SYNTOM, T_HAT, T_CLAP, T_PERC, T_808, T_RIM, T_COWBELL, T_CYMBAL, T_SHAKER, T_CONGA, T_COUNT };
   enum Style { ST_SYN = 0, ST_808, ST_909, ST_606, ST_DMX, ST_LINN, ST_COUNT };
   const int NUM_MACROS = 6;                 // PITCH, SWEEP, DECAY, NOISE, TONE, DRIVE (their meaning depends on the type)
   const int NUM_MODELS = 4;
   const int RATE = 44100;                   // rendering rate

   struct Params
   {
      Params();
      int type;
      float k[NUM_MACROS];                   // 0..1
      unsigned seed;                         // the noise: same seed, same hit
      int style;                             // ST_SYN, or the character of a drum machine
      int model;                             // SYN only: which of the NUM_MODELS voices of this type
   };

   const char *typeName(int t);
   const char *styleName(int s);
   const char *macroLabel(int type, int index);
   void defaults(int type, Params &p);                       // a good starting point for the type
   void randomise(int type, unsigned seed, Params &p);       // a musical random hit of that type
   // one hit as -1..1 floats at RATE
   void render(const Params &p, std::vector<float> &out);
   void renderVoice(const Params &p, std::vector<float> &out);        // SYN voices 1..3 (drumvoices.cpp)
   void renderMachine(const Params &p, std::vector<float> &out);      // the machine styles (drummachines.cpp)
   bool measuredVoices(const Params &p);                              // does this style and type have measured voices to switch between?
   void lowResolution(int style, std::vector<float> &d);
   // a whole kit of sixteen in one style; "roll" makes a different one each time
   void kitPad(int style, int pad, unsigned roll, Params &p);
   // 12-bit offset-binary words (silence = 2048)
   void toWords(const std::vector<float> &d, std::vector<uint16_t> &w);
}

#endif
