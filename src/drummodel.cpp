#include "drummodel.h"
#include <math.h>
#include <algorithm>

namespace DS
{
#ifdef P2K_PERSONAL_DRUMS
#include "drumdata.h"      // measured drum hits: personal build only, never published (see .gitignore)
#else
static const Model MODELS[1] = { { 255 } };    // the public build has none: the machine styles use their built-in recipes
#endif

const Model *findModel(int style, int type, int variant)
{
   const Model *first = 0;
   for(size_t i = 0; i < sizeof(MODELS) / sizeof(MODELS[0]); i++)
      if(MODELS[i].style == style && MODELS[i].type == type)
      {
         if(MODELS[i].variant == variant) return &MODELS[i];
         if(!first) first = &MODELS[i];
      }
   return first;
}

double frameTime(int f)
{
   static const double t[DM_FRAMES] = { 0.002, 0.007, 0.015, 0.030, 0.060, 0.120, 0.240, 0.450, 0.800, 1.400 };
   return t[f];
}

double bandHz(int b) { return 45.0 * pow(17000.0 / 45.0, (double)b / (DM_BANDS - 1)); }

// the value at time t of something measured at the frame centres
static double at(const double *v, double t)
{
   if(t <= frameTime(0)) return v[0];
   for(int f = 1; f < DM_FRAMES; f++)
      if(t <= frameTime(f)) { const double a = frameTime(f - 1), x = (t - a) / (frameTime(f) - a); return v[f - 1] + x * (v[f] - v[f - 1]); }
   return v[DM_FRAMES - 1] - (t - frameTime(DM_FRAMES - 1)) * 40.0;       // and beyond the last one it dies away
}

void renderModel(const Model &m, const Shape &sh, unsigned seed, int rate, std::vector<float> &out)
{
   const double TWO_PI = 6.283185307179586;
   const int N = (int)(std::max(0.025, std::min(2.0, m.ms10 * 0.01 * sh.stretch)) * rate);
   out.assign(N, 0.0f);
   if(N < 16) return;
   const int STEP = 32;                                          // envelopes are updated this often

   double tone[DM_PARTIALS][DM_FRAMES], noise[DM_BANDS][DM_FRAMES], bend[DM_FRAMES];
   for(int p = 0; p < DM_PARTIALS; p++) for(int f = 0; f < DM_FRAMES; f++) tone[p][f] = m.tone[p][f];
   for(int b = 0; b < DM_BANDS; b++) for(int f = 0; f < DM_FRAMES; f++) noise[b][f] = m.noise[b][f];
   for(int f = 0; f < DM_FRAMES; f++) bend[f] = m.bend[f] / 64.0;

   double ph[DM_PARTIALS] = { 0 };
   for(int p = 0; p < DM_PARTIALS; p++)
   {
      if(!m.hz[p]) continue;
      double gain = 0;
      for(int n = 0; n < N; n++)
      {
         const double t = (double)n / rate / sh.stretch;
         if(n % STEP == 0) { const double db = at(tone[p], t); gain = db <= -90 ? 0.0 : pow(10.0, db / 20.0); }
         const double b = 1.0 + (at(bend, t) - 1.0) * sh.sweep;
         ph[p] += m.hz[p] * sh.pitch * std::max(0.3, b) / rate; ph[p] -= floor(ph[p]);
         if(m.hz[p] * sh.pitch < rate * 0.45) out[n] += (float)(gain * sin(TWO_PI * ph[p]));
      }
   }
   unsigned s = seed * 747796405u + 2891336453u;
   std::vector<float> white(N);
   for(int n = 0; n < N; n++) { s = s * 1664525u + 1013904223u; white[n] = (float)((s >> 8) & 0xffffff) / 8388608.0f - 1.0f; }
   for(int b = 0; b < DM_BANDS; b++)
   {
      bool any = false; for(int f = 0; f < DM_FRAMES; f++) if(m.noise[b][f] > -80) any = true;
      const double hz = std::min(bandHz(b) * sqrt(sh.pitch), rate * 0.45);
      if(!any) continue;
      const double w = TWO_PI * hz / rate, q = 4.0, al = sin(w) / (2 * q), a0 = 1 + al, b0 = al / a0, a1 = -2 * cos(w) / a0, a2 = (1 - al) / a0;
      const double tilt = pow(sh.tilt, log(bandHz(b) / 1000.0) / log(2.0) * 0.5) * sh.noise;
      double x1 = 0, x2 = 0, y1 = 0, y2 = 0, gain = 0;
      for(int n = 0; n < N; n++)
      {
         if(n % STEP == 0) { const double db = at(noise[b], (double)n / rate / sh.stretch); gain = db <= -90 ? 0.0 : pow(10.0, db / 20.0) * tilt; }
         const double x = white[n], y = b0 * (x - x2) - a1 * y1 - a2 * y2;
         x2 = x1; x1 = x; y2 = y1; y1 = y;
         out[n] += (float)(gain * y);
      }
   }
}
}
