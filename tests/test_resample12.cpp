// Compares the old 12-bit rate conversion (words treated as plain shorts) with resample12 on synthesised drum hits.
#include "drumsynth.h"
#include "resample12.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <math.h>
static void oldWay(const std::vector<uint16_t> &in, double ratio, std::vector<uint16_t> &out)
{
   std::vector<float> x(in.size()), y((size_t)(in.size() * ratio) + 64);
   src_short_to_float_array((const short *)&in[0], &x[0], (int)in.size());
   SRC_DATA sd; memset(&sd, 0, sizeof(sd)); sd.data_in = &x[0]; sd.data_out = &y[0]; sd.input_frames = (long)in.size(); sd.output_frames = (long)y.size(); sd.src_ratio = ratio;
   src_simple(&sd, SRC_SINC_BEST_QUALITY, 1);
   out.resize((size_t)sd.output_frames_gen); src_float_to_short_array(&y[0], (short *)&out[0], (int)sd.output_frames_gen);
}
static void report(const char *what, const std::vector<uint16_t> &src, const std::vector<uint16_t> &o, double ratio)
{
   int bad = 0, worst = 0; for(uint16_t v : o) if(v > 4095) bad++;
   // how far the first 40 and last 40 samples are from the sound they were made from
   for(size_t k = 0; k < 40 && k < o.size(); k++) { size_t s = std::min(src.size() - 1, (size_t)(k / ratio)), e = std::min(src.size() - 1, (size_t)((o.size() - 1 - k) / ratio));
      int a = abs((int)(o[k] > 4095 ? (int)(int16_t)o[k] : o[k]) - (int)src[s]), b = abs((int)(o[o.size() - 1 - k] > 4095 ? (int)(int16_t)o[o.size() - 1 - k] : o[o.size() - 1 - k]) - (int)src[e]); worst = std::max(worst, std::max(a, b)); }
   printf("   %-4s out-of-range words %4d   worst error at the two ends %4d of +-2048\n", what, bad, worst);
}
int main()
{
   const int types[3] = { DS::T_SNARE, DS::T_SNARE, DS::T_HAT }, pads[3] = { 2, 3, 7 };
   for(int t = 0; t < 3; t++)
   {
      DS::Params p; DS::randomise(types[t], 8 * 31 + (unsigned)pads[t] * 977u, p);
      std::vector<float> d; DS::render(p, d); std::vector<uint16_t> w, a, b; DS::toWords(d, w);
      for(double to : { 31250.0, 15625.0 }) { double r = to / DS::RATE; oldWay(w, r, a); resample12(&w[0], w.size(), r, 1u << 20, b);
         int ba = 0, bb = 0; for(uint16_t v : a) ba += v > 4095; for(uint16_t v : b) bb += v > 4095;
         printf("pad %d %-5s %5.0f Hz: out-of-range (click) words  old %3d  new %d\n", pads[t] + 1, DS::typeName(types[t]), to, ba, bb); }
   }
   // a quiet, clean tone that starts and ends at silence: what each method adds at its two ends
   std::vector<uint16_t> s(44100 / 4), a, b;
   for(size_t i = 0; i < s.size(); i++) s[i] = (uint16_t)(2048 + (int)(300 * sin(6.2831853 * 200 * i / 44100.0)));
   for(int which = 0; which < 2; which++)
   {
      std::vector<uint16_t> &o = which ? b : a; if(which) resample12(&s[0], s.size(), 31250.0 / 44100, 1u << 20, o); else oldWay(s, 31250.0 / 44100, o);
      int first = 0, last = 0; for(size_t k = 0; k < 60; k++) { first = std::max(first, abs((int)(int16_t)o[k] - 2048)); last = std::max(last, abs((int)(int16_t)o[o.size() - 1 - k] - 2048)); }
      printf("%s: tone peaks at 300; loudest sample in the first 60 = %4d, in the last 60 = %4d\n", which ? "new" : "old", first, last);
   }
}
