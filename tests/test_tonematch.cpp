// Tone consistency across the Automap zones: spectral centroid (in harmonics) and "bright harmonics" count per zone.
#include "../src/wavedesign.h"
#include <stdio.h>
#include <math.h>
int main()
{
   for(int e = 0; e < WD::ENG_COUNT; e++)
   {
      printf("%-10s", WD::engineName(e));
      for(int z = 0; z < 5; z++)
      {
         WD::Params p; p.engine = e; p.note = 36 + z * 12 + 6; p.loopWords = 16384; p.sampleRate = 31250;
         WD::Result r; WD::render(p, r);
         float mag[32]; WD::spectrum(r, 32, mag);
         double num = 0, den = 0; int n10 = 0;
         for(int h = 1; h <= 32; h++) { num += h * mag[h - 1] * mag[h - 1]; den += mag[h - 1] * mag[h - 1]; if(mag[h - 1] > 0.1) n10++; }
         printf("  note %d: L=%3d centroid=%5.2f harm, %2d harmonics>10%%  |", p.note, r.cycleLen, num / den, n10);
      }
      printf("\n");
   }
}
