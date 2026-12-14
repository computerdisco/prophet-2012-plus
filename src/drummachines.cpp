// The drum-machine styles of the drum synth: 808, 909, 606, DMX and LinnDrum. These are synthesised to have the character of each
// machine; no recordings of the originals are used. The DMX and LinnDrum played samples, so their voices are aimed at an acoustic
// drum and then put through the same kind of low-resolution playback.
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
   struct LP { double z; LP() : z(0) {} double operator()(double x, double hz) { z += (1.0 - exp(-TWO_PI * hz / RATE)) * (x - z); return z; } };
   struct HP { LP a, b; double operator()(double x, double hz) { double y = x - a(x, hz); return y - b(y, hz); } };
}

// one hit, -1..1, before drive and levelling
void renderMachine(const Params &p, std::vector<float> &out)
{
   const int st = p.style, ty = p.type == T_808 ? T_KICK : p.type;
   const float *k = p.k;
   const bool sampled = st == ST_DMX || st == ST_LINN;
   const double pm = pow(2.0, (k[0] - 0.5) * 1.6), sw = 2.0 * k[1], dm = pow(5.0, k[2] - 0.5), nm = 2.0 * k[3], tm = pow(3.0, k[4] - 0.5);
   auto pick = [&](double a808, double a909, double a606, double dmx, double linn)
   { return st == ST_909 ? a909 : st == ST_606 ? a606 : st == ST_DMX ? dmx : st == ST_LINN ? linn : a808; };
   unsigned seed = p.seed * 747796405u + 2891336453u;
   double tau = 0.1;                                            // the main decay, which also sets the length
   switch(ty)
   {
      case T_KICK:    tau = pick(0.42, 0.17, 0.09, 0.11, 0.09); break;
      case T_SNARE:   tau = pick(0.11, 0.14, 0.08, 0.13, 0.11); break;
      case T_TOM: case T_SYNTOM: tau = pick(0.20, 0.17, 0.11, 0.18, 0.16); break;
      case T_HAT:     tau = pick(0.035, 0.040, 0.025, 0.035, 0.030); break;
      case T_CLAP:    tau = pick(0.09, 0.11, 0.07, 0.10, 0.08); break;
      case T_RIM:     tau = 0.012; break;
      case T_COWBELL: tau = pick(0.12, 0.10, 0.08, 0.09, 0.11); break;
      case T_CYMBAL:  tau = pick(0.50, 0.55, 0.35, 0.50, 0.55); break;
      case T_SHAKER:  tau = pick(0.022, 0.03, 0.02, 0.06, 0.05); break;
      case T_CONGA:   tau = 0.09; break;
      default:        tau = 0.08; break;
   }
   tau *= dm;
   if(ty == T_HAT) tau = 0.008 + tau * (k[2] > 0.65f ? 6.0 : 1.0);    // open hat
   const int N = (int)(std::min(2.2, 0.03 + tau * (ty == T_KICK ? 4.5 : 5.0) + (ty == T_CLAP ? 0.03 : 0.0)) * RATE);
   out.assign(N, 0.0f);

   double ph = 0, ph2 = 0, sq[6] = { 0, 0, 0, 0, 0, 0 };
   LP lp1, lp2; HP hp1;
   static const double metal808[6] = { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };       // the 808's six square oscillators
   static const double metal606[6] = { 245.0, 306.0, 365.0, 415.0, 437.0, 619.0 };

   for(int n = 0; n < N; n++)
   {
      const double t = (double)n / RATE, nz = rnd(seed);
      double v = 0;
      auto osc = [&](double &phase, double hz) { phase += hz / RATE; phase -= floor(phase); return sin(TWO_PI * phase); };
      auto metal = [&](double mult)
      {
         const double *f = st == ST_606 ? metal606 : metal808; double s = 0;
         for(int o = 0; o < 6; o++) { sq[o] += f[o] * mult * pm / RATE; sq[o] -= floor(sq[o]); s += sq[o] < 0.5 ? 1.0 : -1.0; }
         return s / 6.0;
      };
      switch(ty)
      {
         case T_KICK:
         {
            const double f0 = pick(49, 52, 62, 58, 55) * pm, top = 1.0 + pick(1.6, 4.5, 2.2, 1.8, 1.4) * sw;
            const double f = f0 * (1.0 + (top - 1.0) * ex(t, pick(0.012, 0.028, 0.016, 0.018, 0.016)));
            v = osc(ph, f) * ex(t, tau);
            if(st == ST_909) v = tanh(1.8 * tm * v);
            if(sampled) v += 0.25 * osc(ph2, f * 2.3) * ex(t, 0.025);
            v += lp1(nz, pick(2500, 6000, 4000, 3500, 3000) * tm) * ex(t, 0.003) * pick(0.25, 0.9, 0.5, 0.8, 0.7) * nm;
         } break;
         case T_SNARE:
         {
            const double a = pick(180, 185, 200, 190, 200) * pm, bend = 1.0 + (st == ST_909 ? 0.35 : 0.12) * sw * ex(t, 0.012);
            v = (osc(ph, a * bend) + 0.6 * osc(ph2, a * (sampled ? 1.6 : 1.83) * bend)) * ex(t, tau * pick(0.45, 0.5, 0.35, 0.6, 0.6));
            const double noise = hp1(lp1(nz, pick(9000, 11000, 10000, 6500, 7500) * tm), pick(1500, 900, 2200, 500, 700));
            v = v * pick(0.7, 0.8, 0.5, 0.8, 0.8) + noise * ex(t, tau) * pick(0.8, 1.1, 1.0, 1.0, 0.9) * nm;
         } break;
         case T_TOM: case T_SYNTOM: case T_CONGA:
         {
            const double f0 = (ty == T_CONGA ? 250.0 : pick(120, 125, 150, 135, 130)) * pm;
            const double top = 1.0 + (ty == T_CONGA ? 0.1 : pick(0.35, 0.9, 0.6, 0.4, 0.3)) * sw;
            v = osc(ph, f0 * (1.0 + (top - 1.0) * ex(t, 0.035))) * ex(t, tau);
            if(sampled) v += 0.35 * osc(ph2, f0 * 1.58) * ex(t, tau * 0.4);
            v += lp1(nz, 3000 * tm) * ex(t, 0.02) * pick(0.08, 0.35, 0.15, 0.5, 0.45) * nm;
         } break;
         case T_HAT: case T_CYMBAL:
         {
            const bool cym = ty == T_CYMBAL;
            double x;
            if(sampled) x = 0.75 * nz + 0.35 * metal(cym ? 5.3 : 8.1);
            else if(st == ST_909) x = 0.55 * metal(cym ? 2.1 : 2.8) + 0.6 * nz * nm;
            else x = metal(st == ST_606 ? 1.5 : 1.0) + 0.12 * nz * nm;
            v = hp1(x, (cym ? 3500.0 : pick(7000, 7500, 8000, 6000, 6500)) * tm);
            if(sampled) v = lp1(v, 11000);
            v *= cym ? ex(t, tau) * 0.8 + ex(t, tau * 0.12) * 0.5 : ex(t, tau);
         } break;
         case T_CLAP:
         {
            double env = 0; const double gap = 0.008 + 0.006 * k[1];
            for(int b = 0; b < 3; b++) if(t >= b * gap && t < (b + 1) * gap) env = ex(t - b * gap, 0.003);
            if(t >= 3 * gap) env = ex(t - 3 * gap, tau);
            v = hp1(lp1(nz, pick(2200, 2800, 2500, 3000, 2600) * tm), 600) * env;
         } break;
         case T_RIM:
            v = (osc(ph, pick(1667, 1700, 1800, 900, 1000) * pm) + 0.7 * osc(ph2, pick(455, 480, 520, 380, 420) * pm)) * ex(t, tau);
            v += hp1(nz, 2000) * ex(t, 0.002) * (sampled ? 0.9 : 0.3) * nm;
            break;
         case T_COWBELL:
         {
            ph += 540.0 * pm / RATE; ph -= floor(ph); ph2 += 800.0 * pm / RATE; ph2 -= floor(ph2);
            const double s = (ph < 0.5 ? 0.5 : -0.5) + (ph2 < 0.5 ? 0.5 : -0.5);
            v = lp1(hp1(s, 420), 2600 * tm) * (0.6 * ex(t, tau) + 0.4 * ex(t, 0.012));
         } break;
         case T_SHAKER:
            v = hp1(nz, (sampled ? 4500 : 5500) * tm) * ex(t, tau) * std::min(1.0, t / (sampled ? 0.015 : 0.004));
            if(sampled) v += 0.15 * hp1.a(metal(9.0), 9000) * ex(t, tau);
            break;
         default:
            v = osc(ph, 600.0 * pm) * ex(t, tau); break;
      }
      out[n] = (float)v;
   }
}

// the sampled machines: a lower playback rate and about eight bits of companded resolution
void lowResolution(int style, std::vector<float> &d)
{
   if(style != ST_DMX && style != ST_LINN) return;
   const double step = (style == ST_DMX ? 24000.0 : 28000.0) / RATE, mu = 255.0;
   double phase = 1.0; float held = 0;
   for(size_t i = 0; i < d.size(); i++)
   {
      phase += step;
      if(phase >= 1.0)
      {
         phase -= 1.0;
         const double x = std::max(-1.0f, std::min(1.0f, d[i])), s = x < 0 ? -1.0 : 1.0;
         const double c = floor(log(1.0 + mu * fabs(x)) / log(1.0 + mu) * 127.0 + 0.5) / 127.0;
         held = (float)(s * (pow(1.0 + mu, c) - 1.0) / mu);
      }
      d[i] = held;
   }
}
}
