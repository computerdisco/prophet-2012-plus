// Every drum voice in every style, and every kit: it must render something audible, the right length, the same each time.
#include "drumsynth.h"
#include <cstdio>
#include <cmath>
#include <cstdlib>
int main()
{
   int bad = 0, n = 0;
   for(int s = 0; s < DS::ST_COUNT; s++)
   {
      for(int t = 0; t < DS::T_COUNT; t++)
         for(int trial = 0; trial < 3; trial++)
         {
            DS::Params p; p.style = s; DS::defaults(t, p);
            if(trial) for(int i = 0; i < DS::NUM_MACROS; i++) p.k[i] = trial == 1 ? 0.0f : 1.0f;
            std::vector<float> a, b; DS::render(p, a); DS::render(p, b); n++;
            double e = 0; bool finite = true; for(float x : a) { e += (double)x * x; if(!std::isfinite(x) || fabsf(x) > 1.0001f) finite = false; }
            const double rms = a.empty() ? 0 : sqrt(e / a.size()), sec = (double)a.size() / DS::RATE;
            if(!finite || rms < 0.005 || sec < 0.02 || sec > 2.5 || a != b) { bad++; printf("BAD %s %s trial %d rms %.4f %.2f s\n", DS::styleName(s), DS::typeName(t), trial, rms, sec); }
         }
      for(int pad = 0; pad < 16; pad++) { DS::Params p; DS::kitPad(s, pad, 8, p); std::vector<float> a; DS::render(p, a); n++; if(a.size() < 500 || p.style != s) { bad++; printf("BAD kit %s pad %d\n", DS::styleName(s), pad); } }
   }
   for(int t = 0; t < DS::T_808; t++)
      for(int m = 0; m < DS::NUM_MODELS; m++)
         for(int trial = 0; trial < 3; trial++)
         {
            DS::Params p; DS::defaults(t, p); p.model = m;
            if(trial) for(int i = 0; i < DS::NUM_MACROS; i++) p.k[i] = trial == 1 ? 0.0f : 1.0f;
            std::vector<float> a; DS::render(p, a); n++;
            double e = 0; bool finite = true; for(float x : a) { e += (double)x * x; if(!std::isfinite(x) || fabsf(x) > 1.0001f) finite = false; }
            if(!finite || a.empty() || sqrt(e / a.size()) < 0.005) { bad++; printf("BAD %s voice %d trial %d\n", DS::typeName(t), m, trial); }
         }
   printf("%d of %d drum renders wrong\n", bad, n);
   return bad != 0;
}
