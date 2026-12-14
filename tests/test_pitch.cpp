// True pitch per zone (autocorrelation) for every engine/variant, vs the wanted note.
#include "../src/wavedesign.h"
#include <stdio.h>
#include <math.h>
int main()
{
   for(int e = 0; e < WD::ENG_COUNT; e++)
   for(int v = 0; v < 6; v++)
   {
      printf("%-9s v%d:", WD::engineName(e), v);
      for(int z = 0; z < 5; z++)
      {
         WD::Params p; p.engine = e; p.variant = v; p.note = 42 + z * 12; p.loopWords = 16384; p.sampleRate = 31250;
         WD::Result r; WD::render(p, r);
         int n = r.data.size(), best = 0; double bv = -1e9;
         int maxlag = std::min(n / 2, 4 * r.cycleLen * 2 + 2);
         // energy-normalised autocorrelation, pick first lag reaching >=0.9 of max
         double e0 = 0; for(int i = 0; i < n; i++) e0 += r.data[i] * r.data[i];
         std::vector<double> ac(maxlag + 1);
         for(int lag = 1; lag <= maxlag; lag++) { double s = 0; for(int i = 0; i < n; i++) s += r.data[i] * r.data[(i + lag) % n]; ac[lag] = s / e0; if(ac[lag] > bv) { bv = ac[lag]; best = lag; } }
         int start = 1; while(start < maxlag && ac[start] > 0) start++;
         bv = -1e9; for(int lag = start; lag <= maxlag; lag++) if(ac[lag] > bv) { bv = ac[lag]; best = lag; }
         for(int lag = start; lag < maxlag; lag++) if(ac[lag] >= 0.9 * bv && ac[lag] >= ac[lag-1] && ac[lag] >= ac[lag+1]) { best = lag; break; }
         printf(" %d:L%d/p%d(%.2f)", p.note, r.cycleLen, best, (double)best / r.cycleLen);
      }
      printf("\n");
   }
}
