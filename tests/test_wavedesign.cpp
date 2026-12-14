// Standalone test of the waveform designer: renders every engine/variant, checks seam, range and timing.
#include "../src/wavedesign.h"
#include <stdio.h>
#include <math.h>
#include <chrono>
int main()
{
   int bad = 0;
   for(int e = 0; e < WD::ENG_COUNT; e++)
   {
      int nv = WD::variantCount(e); if(nv == 0) nv = 1;
      for(int v = 0; v < nv; v++)
      {
         for(int loop = 1; loop >= 0; loop--)
         {
            WD::Params p; p.engine = e; p.variant = v; p.loop = loop != 0;
            for(int k = 0; k < 5; k++) p.k[k] = 0.5f;
            p.k[5] = 0.2f;
            auto t0 = std::chrono::steady_clock::now();
            WD::Result r; WD::render(p, r);
            double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            double mx = 0; for(float x : r.data) if(fabsf(x) > mx) mx = fabsf(x);
            double seam = fabs(r.data[0] - r.data.back());
            double step = 0; for(size_t i = 1; i < r.data.size(); i++) step = fmax(step, fabs(r.data[i] - r.data[i - 1]));
            bool nan = false; for(float x : r.data) if(x != x) nan = true;
            printf("%-10s %-12s %-8s L=%d N=%d words=%zu peak=%.2f seamJump=%.3f maxStep=%.3f %.0fms %s\n", WD::engineName(e), e < 4 ? WD::variantName(e, v) : "bars", loop ? "loop" : "oneshot",
                   r.cycleLen, r.cycles, r.data.size(), mx, seam, step, ms, nan ? "NAN!" : "");
            if(nan || mx > 1.0) bad++;
         }
      }
   }
   printf("%s\n", bad ? "PROBLEMS" : "all ok");
   return bad;
}
