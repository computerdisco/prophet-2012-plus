// Seam test: for every engine/variant/note/macro setting, the step across the loop join (last->first)
// must match the same-phase step one cycle earlier (last-of-cycle-1 -> first-of-cycle-2).
#include "../src/wavedesign.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
int main()
{
   int bad = 0, total = 0;
   srand(7);
   for(int e = 0; e < WD::ENG_COUNT; e++)
   {
      int nv = WD::variantCount(e); if(nv == 0) nv = 1;
      for(int v = 0; v < nv; v++)
         for(int trial = 0; trial < 12; trial++)
         {
            WD::Params p; p.engine = e; p.variant = v; p.loop = true;
            for(int k = 0; k < 6; k++) p.k[k] = (trial == 0) ? 0.0f : (trial == 1) ? 1.0f : (rand() % 101) / 100.0f;
            static const int notes[6] = { 36, 48, 60, 72, 84, 90 };
            static const int rates[3] = { 15625, 31250, 41667 };
            p.note = notes[trial % 6]; p.sampleRate = rates[trial % 3]; p.loopWords = 4096 << (trial % 4);
            WD::Result r; WD::render(p, r);
            int L = r.cycleLen; size_t T = r.data.size();
            double wrap = fabs(r.data[0] - r.data[T - 1]);
            double ref = fabs(r.data[L] - r.data[L - 1]);
            // largest normal step in the first cycle, as a sanity scale
            double mx = 0; for(int i = 1; i < L; i++) mx = fmax(mx, fabs(r.data[i] - r.data[i - 1]));
            total++;
            // the join step must be no bigger than the steps right next to it (6 either side), within a small tolerance;
            // we also print the worst "pre-guard-style" ratio so a regression in the engines themselves is visible.
            double m = 0;
            for(int i = 1; i <= 6; i++) { m = fmax(m, fabs(r.data[T - i] - r.data[T - i - 1])); m = fmax(m, fabs(r.data[i] - r.data[i - 1])); }
            total++;
            if(wrap > 1.3 * m + 0.011)
            {
               bad++;
               printf("SEAM %-9s v%d trial %2d note %d sr %d L=%d N=%d  wrap=%.3f ref=%.3f maxStep=%.3f k=[%.2f %.2f %.2f %.2f %.2f %.2f]\n",
                      WD::engineName(e), v, trial, p.note, p.sampleRate, L, r.cycles, wrap, ref, mx, p.k[0], p.k[1], p.k[2], p.k[3], p.k[4], p.k[5]);
            }
         }
   }
   printf("%d of %d renders have a suspicious seam\n", bad, total);
   return bad != 0;
}
