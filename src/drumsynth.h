#ifndef __DRUMSYNTH_H__
#define __DRUMSYNTH_H__

// A small analogue-style drum voice in the manner of the old Syndrum / Syncussion pads: a pitched oscillator whose pitch
// sweeps downward, mixed with noise, with its own decays. Renders ONE hit (a one-shot), no looping.
// No wxWidgets dependency.

#include <stdint.h>
#include <vector>

namespace DS
{
   enum Type { T_KICK = 0, T_SNARE, T_TOM, T_SYNTOM, T_HAT, T_CLAP, T_PERC, T_808, T_COUNT };
   const int NUM_MACROS = 6;                 // PITCH, SWEEP, DECAY, NOISE, TONE, DRIVE (their meaning depends on the type)
   const int RATE = 44100;                   // rendering rate

   struct Params
   {
      Params();
      int type;
      float k[NUM_MACROS];                   // 0..1
      unsigned seed;                         // the noise: same seed, same hit
   };

   const char *typeName(int t);
   const char *macroLabel(int type, int index);
   void defaults(int type, Params &p);                       // a good starting point for the type
   void randomise(int type, unsigned seed, Params &p);       // a musical random hit of that type
   // one hit as -1..1 floats at RATE
   void render(const Params &p, std::vector<float> &out);
   // 12-bit offset-binary words (silence = 2048)
   void toWords(const std::vector<float> &d, std::vector<uint16_t> &w);
}

#endif
