#ifndef __RESAMPLE12_H__
#define __RESAMPLE12_H__

// Rate conversion of the Prophet's 12-bit offset-binary words (silence = 2048). The words must be centred on zero for the resampler: treated as
// plain numbers, silence looks like a large constant and the filter turns the start and end of every sound into a loud thump.

#include <stdint.h>
#include <string.h>
#include <math.h>
#include <vector>
extern "C"
{
   #include "samplerate.h"
}

inline void resample12(const uint16_t *in, size_t n, double ratio, size_t maxOut, std::vector<uint16_t> &out, int quality = SRC_SINC_BEST_QUALITY)
{
   out.clear(); if(!n) return;
   std::vector<float> x(n); for(size_t i = 0; i < n; i++) x[i] = ((int)in[i] - 2048) / 2048.0f;
   size_t room = (size_t)(n * ratio) + 64; if(room > maxOut) room = maxOut;
   std::vector<float> y(room);
   SRC_DATA sd; memset(&sd, 0, sizeof(sd));
   sd.data_in = &x[0]; sd.data_out = &y[0]; sd.input_frames = (long)n; sd.output_frames = (long)room; sd.src_ratio = ratio;
   src_simple(&sd, quality, 1);
   out.resize((size_t)sd.output_frames_gen);
   for(size_t i = 0; i < out.size(); i++) { int w = 2048 + (int)floor(y[i] * 2048.0f + 0.5f); out[i] = (uint16_t)(w < 0 ? 0 : w > 4095 ? 4095 : w); }
}

#endif
