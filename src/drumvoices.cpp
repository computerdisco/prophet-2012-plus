// The other voices of the SYN style. Voice 0 of each type is the original recipe (drumsynth.cpp); these three are built differently,
// so that a new kit, or RANDOMISE, changes the character of a drum and not only its tuning. The six controls keep their meaning.
#include "drumsynth.h"
#include <math.h>
#include <algorithm>

namespace DS
{
namespace
{
   const double TWO_PI = 6.283185307179586;
   float rnd(unsigned &s) { s = s * 1664525u + 1013904223u; return (float)((s >> 8) & 0xffffff) / 8388608.0f - 1.0f; }
   double ex(double t, double tau) { return exp(-t / std::max(1e-4, tau)); }
   double wave(double &ph, double hz) { ph += hz / RATE; ph -= floor(ph); return sin(TWO_PI * ph); }
   double square(double &ph, double hz) { ph += hz / RATE; ph -= floor(ph); return ph < 0.5 ? 1.0 : -1.0; }
   double triangle(double &ph, double hz) { ph += hz / RATE; ph -= floor(ph); return 4.0 * fabs(ph - 0.5) - 1.0; }
   struct LP { double z; LP() : z(0) {} double operator()(double x, double hz) { z += (1.0 - exp(-TWO_PI * std::min(hz, 18000.0) / RATE)) * (x - z); return z; } };
   // a resonant band-pass, for noise with a pitch to it
   struct BP { double l, b; BP() : l(0), b(0) {} double operator()(double x, double hz, double damp)
      { const double f = 2.0 * sin(3.14159265358979 * std::min(hz, 7000.0) / RATE); l += f * b; const double h = x - l - damp * b; b += f * h; return b; } };
}

void renderVoice(const Params &p, std::vector<float> &out)
{
   const float *k = p.k;
   const int m = p.model, ty = p.type;
   const double pitch = k[0], sweep = k[1], colour = k[4], noisy = k[3];
   double tau;
   switch(ty)
   {
      case T_KICK:   tau = (m == 1 ? 0.20 + 0.55 * k[2] : m == 2 ? 0.03 + 0.09 * k[2] : 0.06 + 0.22 * k[2]); break;
      case T_SNARE:  tau = (m == 1 ? 0.025 + 0.07 * k[2] : m == 2 ? 0.08 + 0.20 * k[2] : 0.05 + 0.13 * k[2]); break;
      case T_TOM: case T_SYNTOM: tau = (m == 2 ? 0.06 + 0.20 * k[2] : 0.08 + 0.35 * k[2]); break;
      case T_HAT:    tau = 0.008 + 0.30 * k[2] * k[2]; break;
      case T_CLAP:   tau = (m == 1 ? 0.012 + 0.05 * k[2] : m == 2 ? 0.10 + 0.25 * k[2] : 0.04 + 0.12 * k[2]); break;
      default:       tau = (m == 2 ? 0.08 + 0.35 * k[2] : 0.015 + 0.10 * k[2]); break;
   }
   const int N = (int)(std::min(1.9, 0.04 + tau * 5.0) * RATE);
   out.assign(N, 0.0f);
   unsigned seed = p.seed * 747796405u + 2891336453u;
   double a = 0, b = 0, c = 0, d = 0;
   LP lp1, lp2; BP bp1, bp2;

   for(int n = 0; n < N; n++)
   {
      const double t = (double)n / RATE, nz = rnd(seed);
      double v = 0;
      if(ty == T_KICK)
      {
         const double f0 = 36.0 + 55.0 * pitch;
         if(m == 1)                                                      // boom: a deep sine that sags slowly
            v = wave(a, f0 * (0.85 + (0.3 + 0.9 * sweep) * ex(t, 0.09))) * ex(t, tau) + 0.18 * colour * wave(b, f0 * 2.0) * ex(t, tau * 0.4);
         else if(m == 2)                                                 // knock: short, clipped and clicky
         {
            const double s = wave(a, f0 * 1.4 * (1.0 + (2.0 + 9.0 * sweep) * ex(t, 0.007)));
            v = tanh((2.0 + 6.0 * colour) * s) * ex(t, tau) + (nz - lp1(nz, 2500)) * ex(t, 0.004) * (0.3 + noisy);
         }
         else                                                            // FM thud
         {
            const double mod = wave(b, f0 * (1.5 + 2.0 * colour)) * (1.0 + 7.0 * sweep) * ex(t, 0.025);
            a += f0 * (1.0 + 1.5 * sweep * ex(t, 0.02)) / RATE;
            v = sin(TWO_PI * a + mod) * ex(t, tau) + lp1(nz, 900) * ex(t, 0.012) * noisy * 2.0;
         }
      }
      else if(ty == T_SNARE)
      {
         const double f0 = 150.0 + 190.0 * pitch;
         if(m == 1)                                                      // crack: almost all bright noise
         {
            const double hp = nz - lp1(nz, 1200.0 + 4000.0 * colour);
            v = hp * ex(t, tau) * (0.6 + noisy) + triangle(a, f0 * 1.9 * (1.0 + sweep * ex(t, 0.006))) * ex(t, 0.018) * 0.7;
         }
         else if(m == 2)                                                 // fat: a low shell and a dark, long rattle
            v = wave(a, f0 * 0.72 * (1.0 + 0.6 * sweep * ex(t, 0.03))) * ex(t, tau * 0.55)
              + lp2(lp1(nz, 2200.0 + 5000.0 * colour), 3000.0 + 6000.0 * colour) * ex(t, tau) * (0.5 + 1.6 * noisy);
         else                                                            // ring: two tuned tones and a resonant buzz
            v = (square(a, f0 * 1.31) * 0.3 + wave(b, f0 * 2.19)) * ex(t, tau * 0.6)
              + bp1(nz, 1800.0 + 4000.0 * colour, 0.25) * ex(t, tau) * (0.3 + noisy) * 0.6;
      }
      else if(ty == T_TOM || ty == T_SYNTOM)
      {
         const double f0 = (ty == T_TOM ? 75.0 + 220.0 * pitch : 90.0 + 420.0 * pitch);
         if(m == 1)                                                      // FM drum, from wooden to metallic with TONE
         {
            const double mod = wave(b, f0 * (1.41 + 2.1 * colour)) * (0.5 + 4.0 * sweep) * ex(t, tau * 0.4);
            a += f0 / RATE; v = sin(TWO_PI * a + mod) * ex(t, tau);
         }
         else if(m == 2)                                                 // zap: a long fall through several octaves
            v = square(a, f0 * 0.6 * (1.0 + (8.0 + 20.0 * sweep) * ex(t, 0.035 + 0.06 * sweep))) * ex(t, tau) * 0.6;
         else                                                            // skin: triangle with the drum's second mode and stick noise
            v = (triangle(a, f0 * (1.0 + 0.5 * sweep * ex(t, 0.05))) + 0.55 * wave(b, f0 * 1.59) * ex(t, tau * 0.3)) * ex(t, tau)
              + bp1(nz, f0 * 9.0, 0.6) * ex(t, 0.015) * (0.3 + noisy);
         if(m != 2) v += lp1(nz, 1500.0 + 4000.0 * colour) * ex(t, tau * 0.3) * noisy * 0.6;
      }
      else if(ty == T_HAT)
      {
         if(m == 1)                                                      // air: two bands of noise, no metal
            v = (bp1(nz, 4200.0 + 2000.0 * pitch, 0.5) + bp2(nz, 6500.0, 0.3 + 0.5 * (1 - colour)) + 0.4 * (nz - lp1(nz, 8000))) * ex(t, tau);
         else if(m == 2)                                                 // FM metal
         {
            const double f0 = 2400.0 + 2600.0 * pitch;
            a += f0 / RATE; v = sin(TWO_PI * a + (2.0 + 6.0 * sweep) * wave(b, f0 * 1.483)) + nz * noisy * 0.6;
            v = (v - lp1(v, 3000.0 + 5000.0 * colour)) * ex(t, tau);
         }
         else                                                            // ring-modulated squares: clangy
         {
            const double f0 = 380.0 + 500.0 * pitch;
            v = square(a, f0) * square(b, f0 * 3.71) * 0.7 + square(c, f0 * 2.23) * square(d, f0 * 5.07) * 0.5 + nz * noisy * 0.5;
            v = (v - lp1(v, 2500.0 + 6000.0 * colour)) * ex(t, tau);
         }
      }
      else if(ty == T_CLAP)
      {
         if(m == 1)                                                      // snap: two very tight clicks, bright
         {
            const double env = t < 0.004 + 0.008 * pitch ? ex(t, 0.002) : ex(t - 0.004 - 0.008 * pitch, tau);
            v = bp1(nz, 2200.0 + 2500.0 * colour, 0.35) * env;
         }
         else if(m == 2)                                                 // a crowd in a room: many ragged claps and a long tail
         {
            double env = 0; for(int i = 0; i < 7; i++) { const double at = i * (0.004 + 0.009 * pitch) + 0.0015 * ((i * 7) % 3); if(t >= at) env = std::max(env, ex(t - at, i == 6 ? tau : 0.006)); }
            v = lp1(bp1(nz, 900.0 + 900.0 * colour, 0.9), 5000) * env;
         }
         else                                                            // electronic: square-gated noise, buzzy
         {
            const double gate = t < 0.05 ? (fmod(t, 0.008 + 0.01 * pitch) < 0.004 ? 1.0 : 0.15) : 1.0;
            v = (nz - lp1(nz, 700.0 + 2500.0 * colour)) * gate * ex(t, tau);
         }
      }
      else                                                               // percussion
      {
         const double f0 = 260.0 + 1500.0 * pitch;
         if(m == 1)                                                      // wood block
            v = (wave(a, f0) + 0.4 * wave(b, f0 * 2.71) * ex(t, 0.008)) * ex(t, tau) + bp1(nz, f0 * 2.0, 0.4) * ex(t, 0.003);
         else if(m == 2)                                                 // bell
         {
            a += f0 / RATE; v = sin(TWO_PI * a + (1.0 + 3.0 * colour) * ex(t, tau * 0.5) * wave(b, f0 * (1.4 + sweep))) * ex(t, tau);
         }
         else                                                            // shaker grain
            v = bp1(nz, 3000.0 + 3500.0 * pitch, 0.2 + 0.6 * (1 - colour)) * std::min(1.0, t / (0.002 + 0.02 * sweep)) * ex(t, tau);
      }
      out[n] = (float)v;
   }
}
}
