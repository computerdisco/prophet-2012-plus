// The drum-machine styles of the drum synth. No recordings of the originals are used: every hit is synthesised, from the measured tones
// and noise of each machine (drummodel.h). The hand-made recipes below cover only the drums a machine never had.
#include "drumsynth.h"
#include "drummodel.h"
#include <math.h>
#include <algorithm>

namespace DS
{
namespace
{
   const double TWO_PI = 6.283185307179586, PI_ = 3.14159265358979;
   float rnd(unsigned &s) { s = s * 1664525u + 1013904223u; return (float)((s >> 8) & 0xffffff) / 8388608.0f - 1.0f; }
   double ex(double t, double tau) { return exp(-t / std::max(1e-4, tau)); }
   double sine(double &ph, double hz) { ph += hz / RATE; ph -= floor(ph); return sin(TWO_PI * ph); }
   double tri(double &ph, double hz) { ph += hz / RATE; ph -= floor(ph); return 4.0 * fabs(ph - 0.5) - 1.0; }
   struct LP { double z; LP() : z(0) {} double operator()(double x, double hz) { z += (1.0 - exp(-TWO_PI * std::min(hz, 19000.0) / RATE)) * (x - z); return z; } };
   struct HP { LP a, b; double operator()(double x, double hz) { double y = x - a(x, hz); return y - b(y, hz); } };
   // resonant band-pass (trapezoidal state variable filter: stable at any frequency)
   struct BP { double s1, s2; BP() : s1(0), s2(0) {}
      double operator()(double x, double hz, double q)
      { const double g = tan(PI_ * std::min(hz, 18000.0) / RATE), k = 1.0 / q, a = 1.0 / (1.0 + g * (g + k));
        const double v1 = a * (s1 + g * (x - s2)), v2 = s2 + g * v1; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; return v1 * k; } };
   // a plate of metal: many partials that are not harmonically related, the high ones dying first
   struct Metal
   {
      enum { N = 56 };
      double ph[N], step[N], amp[N], fall[N], level[N];
      void set(unsigned seed, double lo, double hi, double tau, double mult)
      {
         for(int i = 0; i < N; i++)
         {
            const double a = rnd(seed) * 0.5 + 0.5, b = rnd(seed) * 0.5 + 0.5, hz = lo * pow(hi / lo, a) * mult;
            ph[i] = rnd(seed); step[i] = TWO_PI * std::min(hz, 19000.0) / RATE; amp[i] = 0.3 + 0.7 * b; level[i] = 1.0;
            fall[i] = exp(-1.0 / (RATE * std::max(1e-3, tau * (1.25 - 0.7 * a))));
         }
      }
      double next() { double s = 0; for(int i = 0; i < N; i++) { ph[i] += step[i]; s += amp[i] * level[i] * sin(ph[i]); level[i] *= fall[i]; } return s / 9.0; }
   };
   // the early reflections of a small room
   void room(std::vector<float> &d, double amount)
   {
      static const int tap[6] = { 317, 521, 797, 1103, 1499, 1987 };
      static const double g[6] = { 0.55, -0.42, 0.36, -0.28, 0.22, -0.16 };
      const std::vector<float> dry = d; d.resize(d.size() + 2400, 0.0f);
      LP soft;
      for(size_t i = 0; i < d.size(); i++)
      {
         double w = 0; for(int t = 0; t < 6; t++) if(i >= (size_t)tap[t] && i - tap[t] < dry.size()) w += g[t] * dry[i - tap[t]];
         d[i] += (float)(soft(w, 4500) * amount);
      }
   }
}

bool measuredVoices(const Params &p)
{
   const int ty = p.type == T_808 ? T_KICK : p.type == T_SYNTOM ? T_TOM : p.type == T_PERC ? T_CONGA : p.type;
   return p.style != ST_SYN && findModel(p.style, ty, 1) && findModel(p.style, ty, 1)->variant == 1;
}

// one hit, before drive and levelling
void renderMachine(const Params &p, std::vector<float> &out)
{
   const int st = p.style, ty = p.type == T_808 ? T_KICK : p.type == T_SYNTOM ? T_TOM : p.type == T_PERC ? T_CONGA : p.type;
   const float *k = p.k;
   const bool open = ty == T_HAT && k[2] > 0.65f;
   if(const Model *m = findModel(st, open ? DM_OPEN_HAT : ty, p.model & 1))
   {
      const Shape s = { pow(2.0, (k[0] - 0.5) * 1.6), 2.0 * k[1], pow(5.0, k[2] - (open ? 0.8 : 0.5)), 0.25 + 1.5 * k[3], pow(3.0, k[4] - 0.5) };
      renderModel(*m, s, p.seed, RATE, out);
      return;
   }
   const bool sampled = st == ST_DMX || st == ST_LINN, linn = st == ST_LINN;
   const double pm = pow(2.0, (k[0] - 0.5) * 1.6), sw = 2.0 * k[1], dm = pow(5.0, k[2] - 0.5), nm = 2.0 * k[3], tm = pow(3.0, k[4] - 0.5);
   auto pick = [&](double a808, double a909, double a606, double dmx, double lin)
   { return st == ST_909 ? a909 : st == ST_606 ? a606 : st == ST_DMX ? dmx : st == ST_LINN ? lin : a808; };
   unsigned seed = p.seed * 747796405u + 2891336453u;

   double tau = 0.08;                                           // the main decay (-40 dB is about 4.6 times this)
   switch(ty)
   {
      case T_KICK:    tau = pick(0.11, 0.045, 0.042, 0.075, 0.065); break;
      case T_SNARE:   tau = pick(0.034, 0.064, 0.050, 0.085, 0.070); break;
      case T_TOM:     tau = pick(0.072, 0.085, 0.085, 0.13, 0.11); break;
      case T_HAT:     tau = pick(0.017, 0.023, 0.018, 0.022, 0.018); break;
      case T_CLAP:    tau = pick(0.11, 0.15, 0.06, 0.09, 0.075); break;
      case T_RIM:     tau = pick(0.008, 0.010, 0.007, 0.018, 0.015); break;
      case T_COWBELL: tau = pick(0.09, 0.08, 0.05, 0.08, 0.10); break;
      case T_CYMBAL:  tau = pick(0.36, 0.19, 0.19, 0.32, 0.36); break;
      case T_SHAKER:  tau = pick(0.012, 0.02, 0.012, 0.05, 0.04); break;
      default:        tau = pick(0.055, 0.06, 0.05, 0.07, 0.07); break;
   }
   tau *= dm;
   if(ty == T_HAT && k[2] > 0.65f) tau *= 4.2;                  // open hat
   const int N = (int)(std::min(1.9, 0.02 + tau * (ty == T_CYMBAL ? 4.2 : 5.0) + (ty == T_CLAP ? 0.04 : 0.0)) * RATE);
   out.assign(N, 0.0f);

   double a = 0, b = 0, c = 0, d = 0, sq[6] = { 0, 0, 0, 0, 0, 0 };
   LP lp1, lp2; HP hp1; BP bp1, bp2;
   static const double sq808[6] = { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };
   static const double sq606[6] = { 245.0, 306.0, 365.0, 415.0, 437.0, 619.0 };
   Metal metal;
   const bool cym = ty == T_CYMBAL, crash = cym && k[0] < 0.42f;
   if((ty == T_HAT || cym) && (sampled || st == ST_909))
   {
      const unsigned which = st * 131u + (cym ? (crash ? 7u : 3u) : 1u);    // the metal belongs to the machine; it does not change from hit to hit
      metal.set(which, !cym ? pick(0, 4500, 0, 3200, 3800) : crash ? 3000 : pick(0, 6000, 0, 2500, 2800),
                       !cym ? pick(0, 13000, 0, 11000, 12000) : crash ? 11000 : pick(0, 13000, 0, 9000, 10000),
                       tau * 4.0, pm);
   }

   for(int n = 0; n < N; n++)
   {
      const double t = (double)n / RATE, nz = rnd(seed);
      double v = 0;
      auto squares = [&](const double *f)
      {
         double s = 0; for(int o = 0; o < 6; o++) { sq[o] += f[o] * pm / RATE; sq[o] -= floor(sq[o]); s += sq[o] < 0.5 ? 1.0 : -1.0; }
         return s / 6.0;
      };
      switch(ty)
      {
         case T_KICK:
            if(sampled)                                          // a real bass drum: the head drops in pitch, the beater slaps
            {
               const double f = (linn ? 56.0 : 60.0) * pm * (1.0 + 0.9 * sw * ex(t, 0.015));
               v = sine(a, f) * ex(t, tau) + 0.45 * sine(b, f * 1.59) * ex(t, tau * 0.45) + 0.25 * sine(c, f * 2.3) * ex(t, tau * 0.25)
                 + bp1(nz, (linn ? 2600.0 : 3600.0) * tm, 0.9) * ex(t, 0.006) * 1.6 * nm + lp1(nz, 400) * ex(t, 0.03) * 0.8;
            }
            else if(st == ST_909)                                // a hard sweep from high up into a short, driven tone
            {
               const double f = 57.0 * pm * (1.0 + (1.2 + 3.0 * sw) * ex(t, 0.018));
               const double env = t < 0.04 ? 1.0 : ex(t - 0.04, tau * 0.8);
               v = tanh(2.2 * tm * sine(a, f)) * env + lp1(nz, 7000 * tm) * ex(t, 0.0035) * 0.9 * nm;
            }
            else if(st == ST_606)                                // small and dry: a low note with a second one above it
               v = sine(a, 61.0 * pm * (1.0 + 0.6 * sw * ex(t, 0.008))) * ex(t, tau) + 0.3 * sine(b, 131.0 * pm) * ex(t, tau * 0.6) + nz * ex(t, 0.0015) * 0.15 * nm;
            else                                                 // 808: one long, pure, low sine
            {
               const double f = 51.0 * pm * (1.0 + 1.6 * sw * ex(t, 0.006) + 0.06 * ex(t, 0.12));
               v = tanh(1.3 * tm * sine(a, f)) * ex(t, tau) + lp1(nz, 3000) * ex(t, 0.002) * 0.2 * nm;
            }
            break;
         case T_SNARE:
            if(sampled)                                          // shell modes and snare wires
            {
               const double f = (linn ? 196.0 : 182.0) * pm, bend = 1.0 + 0.12 * sw * ex(t, 0.012);
               v = (sine(a, f * bend) * ex(t, tau * 0.55) + 0.6 * sine(b, f * 1.51 * bend) * ex(t, tau * 0.4) + 0.4 * sine(c, f * 2.29) * ex(t, tau * 0.25)) * 0.6;
               const double wires = bp1(nz, 1900.0 * tm, 0.6) + 0.8 * bp2(nz, (linn ? 6200.0 : 4800.0) * tm, 0.8);
               v += wires * (0.6 * ex(t, tau) + 0.7 * ex(t, 0.012)) * 1.3 * nm;
            }
            else if(st == ST_909)                                // two short tones under a lot of bright noise
            {
               const double bend = 1.0 + 0.25 * sw * ex(t, 0.01);
               v = 0.55 * (tri(a, 183.0 * pm * bend) * ex(t, 0.030) + tri(b, 264.0 * pm * bend) * ex(t, 0.022));
               v += lp1(hp1(nz, 1300 * tm), 8500) * (ex(t, tau) * 0.75 + ex(t, 0.012) * 0.5) * 1.1 * nm;
            }
            else if(st == ST_606)                                // thin: a tone near 200 Hz and a narrow band of hiss
               v = 0.6 * sine(a, 198.0 * pm) * ex(t, 0.022) + (0.6 * bp1(nz, 4300 * tm, 1.3) + bp2(nz, 2900 * tm, 1.3)) * ex(t, tau) * 1.6 * nm;
            else                                                 // 808: two ringing tones, a soft mid-range rattle
               v = 0.75 * sine(a, 173.0 * pm) * ex(t, tau) + 0.45 * sine(b, 336.0 * pm) * ex(t, tau * 0.7)
                 + bp1(nz, 4200 * tm, 0.8) * ex(t, tau * 1.1) * 1.3 * nm + 0.45 * hp1(nz, 5500) * ex(t, tau) * nm;
            break;
         case T_TOM: case T_CONGA:
         {
            const bool conga = ty == T_CONGA;
            if(sampled)
            {
               const double f = (conga ? 250.0 : linn ? 128.0 : 118.0) * pm * (1.0 + 0.18 * sw * ex(t, 0.04));
               v = sine(a, f) * ex(t, tau) + 0.5 * sine(b, f * 1.59) * ex(t, tau * 0.45) + 0.3 * sine(c, f * 2.14) * ex(t, tau * 0.3) + 0.2 * sine(d, f * 2.65) * ex(t, tau * 0.2)
                 + bp1(nz, f * 12.0 * tm, 0.7) * ex(t, 0.012) * 1.2 * nm;
            }
            else if(st == ST_909)
            {
               const double f = (conga ? 260.0 : 125.0) * pm * (1.0 + 0.6 * sw * ex(t, 0.035));
               v = tri(a, f) * ex(t, tau) + 0.2 * sine(b, f * 1.5) * ex(t, tau * 0.4) + lp1(nz, 5000 * tm) * ex(t, 0.025) * 0.45 * nm;
            }
            else if(st == ST_606)
            {
               const double f = (conga ? 290.0 : 137.0) * pm * (1.0 + 0.25 * sw * ex(t, 0.02));
               v = sine(a, f) * ex(t, tau) + 0.4 * sine(b, f * 3.34) * ex(t, tau * 0.3) + 0.35 * sine(c, f * 1.56) * ex(t, tau * 0.5);
            }
            else
            {
               const double f = (conga ? 264.0 : 125.0) * pm * (1.0 + (conga ? 0.04 : 0.22) * sw * ex(t, 0.03));
               v = sine(a, f) * ex(t, tau) + 0.12 * sine(b, f * 3.1) * ex(t, tau * 0.3) + (conga ? 0.0 : lp1(lp2(nz, 900), 900) * ex(t, tau * 0.8) * 1.2 * nm);
            }
         } break;
         case T_HAT: case T_CYMBAL:
            if(sampled || st == ST_909)                          // real metal
            {
               v = metal.next() + nz * (cym ? 0.10 : 0.30) * ex(t, tau) * nm;
               v = hp1(v, (cym ? (crash ? 2500.0 : 4000.0) : pick(0, 6000, 0, 3500, 4500)) * tm);
               v *= cym ? 0.65 * ex(t, tau) + 0.35 * ex(t, 0.02) : ex(t, tau) * std::min(1.0, t / 0.0015);
            }
            else                                                 // 808 and 606: six square waves through narrow bands
            {
               const double x = squares(st == ST_606 ? sq606 : sq808);
               const double f1 = (st == ST_606 ? (cym ? 6700.0 : 8600.0) : (cym ? 6100.0 : 7300.0)) * tm;
               v = bp1(x, f1, cym ? 4.0 : 2.5) + 0.7 * bp2(x, f1 * (cym ? 1.17 : 1.35), 3.0);
               v = hp1(v, (st == ST_606 ? 4500.0 : 3500.0) * tm) + nz * 0.02 * nm;
               v *= cym ? 0.55 * ex(t, tau) + 0.45 * ex(t, tau * 0.25) : ex(t, tau);
            }
            break;
         case T_CLAP:
         {
            double env = 0; const double gap = pick(0.010, 0.009, 0.007, 0.011, 0.013) * (0.6 + 0.8 * k[1]);
            for(int i = 0; i < 3; i++) if(t >= i * gap && t < (i + 1) * gap) env = ex(t - i * gap, 0.004);
            if(t >= 3 * gap) env = ex(t - 3 * gap, tau) * 0.8 + ex(t - 3 * gap, 0.008) * 0.2;
            const double f = pick(1100, 1200, 1900, 1300, 1150) * pm * tm;
            v = (bp1(nz, f, st == ST_606 ? 1.0 : 2.2) + (sampled ? 0.5 * bp2(nz, f * 2.4, 1.0) : 0.0)) * env;
         } break;
         case T_RIM:
            if(sampled) v = (sine(a, 395.0 * pm) * 0.6 + sine(b, 1040.0 * pm) + 0.7 * sine(c, 1730.0 * pm)) * ex(t, tau) + hp1(nz, 2500) * ex(t, 0.003) * 1.5 * nm;
            else v = (tri(a, pick(1667, 1750, 2100, 0, 0) * pm) + 0.6 * sine(b, pick(455, 500, 600, 0, 0) * pm)) * ex(t, tau) + hp1(nz, 3000) * ex(t, 0.001) * 0.4 * nm;
            break;
         case T_COWBELL:
         {
            a += pick(559, 570, 720, 565, 590) * pm / RATE; a -= floor(a); b += pick(844, 855, 1080, 830, 880) * pm / RATE; b -= floor(b);
            const double s = (a < 0.5 ? 0.5 : -0.5) + (b < 0.5 ? 0.5 : -0.5);
            v = (sampled ? bp1(s, 1100 * tm, 1.2) + 0.5 * bp2(s, 2900 * tm, 3.0) : bp1(s, 850 * tm, st == ST_606 ? 6.0 : 2.5))
              * (0.55 * ex(t, tau) + 0.45 * ex(t, 0.014));
         } break;
         case T_SHAKER:
            v = bp1(nz, (sampled ? 6500.0 : 8500.0) * tm, sampled ? 1.0 : 1.8) * ex(t, tau) * std::min(1.0, t / (sampled ? 0.018 : 0.004));
            break;
         default:
            v = sine(a, 600.0 * pm) * ex(t, tau); break;
      }
      out[n] = (float)v;
   }
   if(st == ST_909 && (ty == T_HAT || cym))                       // the 909 played its metal from 6-bit memory (levelled first, so the tail survives)
   {
      float peak = 1e-6f; for(float x : out) peak = std::max(peak, fabsf(x));
      for(float &x : out) x = (float)(floor(x / peak * 48.0 + 0.5) / 48.0);
   }
   if(sampled)
   {
      float peak = 1e-6f; for(float x : out) peak = std::max(peak, fabsf(x));
      const double push = st == ST_DMX ? 1.8 : 1.15;              // the DMX hits harder, the LinnDrum is more open
      for(float &x : out) x = (float)(tanh(push * x / peak) / tanh(push));
      if(ty != T_HAT && ty != T_SHAKER) room(out, ty == T_KICK ? 0.16 : linn ? 0.42 : 0.30);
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
