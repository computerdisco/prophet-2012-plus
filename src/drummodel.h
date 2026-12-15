#ifndef __DRUMMODEL_H__
#define __DRUMMODEL_H__

// A drum hit described by a few measurements: up to eight tones (their pitch drop and loudness over time) and the loudness of 24 bands
// of noise over time. tools/measure_drums.cpp takes these from drum-machine hits; the numbers are in drumdata.h. No audio is stored.
#include <stdint.h>
#include <vector>

namespace DS
{
   const int DM_PARTIALS = 8, DM_FRAMES = 10, DM_BANDS = 24;
   struct Model
   {
      uint8_t style, type, variant;                   // type: a DS::Type, or DM_OPEN_HAT
      uint8_t ms10;                                   // length in units of 10 ms
      uint16_t hz[DM_PARTIALS];                       // 0 = unused
      int8_t tone[DM_PARTIALS][DM_FRAMES];            // dB below the hit's peak
      uint8_t bend[DM_FRAMES];                        // pitch relative to where it settles, x 64
      int8_t noise[DM_BANDS][DM_FRAMES];              // dB
   };
   const int DM_OPEN_HAT = 100;
   const Model *findModel(int style, int type, int variant);
   double frameTime(int frame);                       // the centre of a frame, seconds
   double bandHz(int band);
   // pitch, sweep, stretch, noise level and brightness: all 1 gives the hit as measured
   struct Shape { double pitch, sweep, stretch, noise, tilt; };
   void renderModel(const Model &m, const Shape &s, unsigned seed, int rate, std::vector<float> &out);
}

#endif
