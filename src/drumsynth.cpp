#include "drumsynth.h"
#include <math.h>
#include <algorithm>
#include <stdlib.h>

namespace DS
{
static const double TWO_PI = 6.283185307179586;

Params::Params() : type(T_KICK), seed(1), style(ST_SYN), model(0) { for(int i = 0; i < NUM_MACROS; i++) k[i] = 0.5f; }

const char *typeName(int t)
{
   static const char *n[T_COUNT] = { "KICK", "SNARE", "TOM", "SYN TOM", "HAT", "CLAP", "PERC", "808 KICK", "RIM", "COWBELL", "CYMBAL", "SHAKER", "CONGA" };
   return n[t];
}

const char *styleName(int s)
{
   static const char *n[ST_COUNT] = { "SYN", "808", "909", "606", "DMX", "LINN" };
   return n[s];
}

const char *macroLabel(int t, int i)
{
   static const char *l[T_COUNT][NUM_MACROS] = {
      { "PITCH", "SWEEP", "DECAY", "CLICK", "TONE", "DRIVE" },
      { "PITCH", "SNAP", "BODY", "NOISE", "BRIGHT", "DRIVE" },
      { "PITCH", "SWEEP", "DECAY", "NOISE", "TONE", "DRIVE" },
      { "PITCH", "SWEEP", "DECAY", "NOISE", "TONE", "DRIVE" },
      { "PITCH", "METAL", "DECAY", "NOISE", "BRIGHT", "DRIVE" },
      { "SPREAD", "TAIL", "DECAY", "NOISE", "TONE", "DRIVE" },
      { "PITCH", "RATIO", "DECAY", "NOISE", "TONE", "DRIVE" },
      { "PITCH", "PUNCH", "DECAY", "CLICK", "TONE", "DRIVE" },
      { "PITCH", "-", "DECAY", "CLICK", "TONE", "DRIVE" },
      { "PITCH", "-", "DECAY", "-", "TONE", "DRIVE" },
      { "PITCH", "-", "DECAY", "NOISE", "BRIGHT", "DRIVE" },
      { "PITCH", "-", "DECAY", "-", "BRIGHT", "DRIVE" },
      { "PITCH", "SWEEP", "DECAY", "NOISE", "TONE", "DRIVE" } };
   return l[t][i];
}

void defaults(int t, Params &p)
{
   static const float d[T_COUNT][NUM_MACROS] = {
      { 0.35f, 0.55f, 0.50f, 0.25f, 0.30f, 0.20f },     // kick
      { 0.40f, 0.60f, 0.35f, 0.65f, 0.60f, 0.15f },     // snare
      { 0.40f, 0.35f, 0.50f, 0.10f, 0.30f, 0.10f },     // tom
      { 0.45f, 0.80f, 0.55f, 0.20f, 0.40f, 0.30f },     // syn tom
      { 0.50f, 0.60f, 0.20f, 0.55f, 0.70f, 0.10f },     // hat
      { 0.50f, 0.50f, 0.40f, 0.80f, 0.50f, 0.10f },     // clap
      { 0.50f, 0.40f, 0.35f, 0.10f, 0.40f, 0.10f },     // perc
      { 0.30f, 0.55f, 0.55f, 0.20f, 0.25f, 0.20f },     // 808 kick
      { 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.10f },     // rim, cowbell, cymbal, shaker, conga
      { 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.10f },
      { 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.10f },
      { 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.10f },
      { 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.10f } };
   p.type = t;
   p.model = 0;
   for(int i = 0; i < NUM_MACROS; i++) p.k[i] = p.style == ST_SYN ? d[t][i] : (i == 5 ? 0.1f : 0.5f);      // machines: the middle is the machine itself
}

static float urand(unsigned &s) { s = s * 1664525u + 1013904223u; return (float)((s >> 8) & 0xffffff) / 8388608.0f - 1.0f; }

void randomise(int t, unsigned seed, Params &p)
{
   unsigned s = seed * 2654435761u + 12345u;
   auto U = [&](float a, float b) { return a + (b - a) * (urand(s) * 0.5f + 0.5f); };
   defaults(t, p);
   p.seed = seed;
   if(p.style == ST_SYN && t < T_808) p.model = (int)U(0.0f, 3.999f);
   if(p.style != ST_SYN || t >= T_RIM)                      // stay close to the machine
   {
      for(int i = 0; i < 5; i++) p.k[i] = U(0.28f, 0.72f);
      if(t == T_HAT) p.k[2] = U(0.3f, 0.55f);
      return;
   }
   switch(t)
   {
      case T_KICK:   p.k[0] = U(0.15f, 0.6f); p.k[1] = U(0.3f, 0.9f); p.k[2] = U(0.25f, 0.8f); p.k[3] = U(0.0f, 0.6f); p.k[4] = U(0.1f, 0.7f); p.k[5] = U(0.0f, 0.5f); break;
      case T_SNARE:  p.k[0] = U(0.2f, 0.7f); p.k[1] = U(0.3f, 0.9f); p.k[2] = U(0.2f, 0.7f); p.k[3] = U(0.4f, 0.9f); p.k[4] = U(0.3f, 0.9f); p.k[5] = U(0.0f, 0.4f); break;
      case T_TOM:    p.k[0] = U(0.15f, 0.85f); p.k[1] = U(0.2f, 0.7f); p.k[2] = U(0.3f, 0.8f); p.k[3] = U(0.0f, 0.3f); p.k[4] = U(0.1f, 0.6f); p.k[5] = U(0.0f, 0.3f); break;
      case T_SYNTOM: p.k[0] = U(0.15f, 0.9f); p.k[1] = U(0.55f, 1.0f); p.k[2] = U(0.3f, 0.8f); p.k[3] = U(0.0f, 0.5f); p.k[4] = U(0.1f, 0.9f); p.k[5] = U(0.0f, 0.6f); break;
      case T_HAT:    p.k[0] = U(0.2f, 0.8f); p.k[1] = U(0.3f, 0.9f); p.k[2] = U(0.05f, 0.9f); p.k[3] = U(0.3f, 0.8f); p.k[4] = U(0.4f, 0.95f); p.k[5] = U(0.0f, 0.3f); break;
      case T_CLAP:   p.k[0] = U(0.2f, 0.8f); p.k[1] = U(0.3f, 0.8f); p.k[2] = U(0.2f, 0.7f); p.k[3] = U(0.6f, 1.0f); p.k[4] = U(0.2f, 0.8f); p.k[5] = U(0.0f, 0.3f); break;
      case T_808:    p.k[0] = U(0.1f, 0.65f); p.k[1] = U(0.3f, 0.85f); p.k[2] = U(0.3f, 0.95f); p.k[3] = U(0.0f, 0.5f); p.k[4] = U(0.05f, 0.6f); p.k[5] = U(0.0f, 0.5f); break;
      default:       p.k[0] = U(0.1f, 0.9f); p.k[1] = U(0.1f, 0.9f); p.k[2] = U(0.15f, 0.7f); p.k[3] = U(0.0f, 0.4f); p.k[4] = U(0.1f, 0.9f); p.k[5] = U(0.0f, 0.3f); break;
   }
}

namespace
{
   struct OnePole   // simple filters on the noise
   {
      double z = 0;
      float lp(float x, double a) { z += a * (x - z); return (float)z; }
   };
   inline double expEnv(double t, double tau) { return exp(-t / std::max(1e-4, tau)); }
}

// drive, a short attack ramp, a fade at the very end, and the level
static void finish(double d, std::vector<float> &out)
{
   const int N = (int)out.size(); const double sr = RATE;
   double drive = 1.0 + 8.0 * d * d;
   float peak = 1e-6f;
   for(int n = 0; n < N; n++) { out[n] = (float)tanh(drive * out[n]); peak = std::max(peak, fabsf(out[n])); }
   int a = std::min(N / 4, (int)(sr * 0.0008));
   for(int n = 0; n < a; n++) out[n] *= (float)n / std::max(1, a);
   int f = std::min(N / 3, (int)(sr * 0.02));
   for(int n = 0; n < f; n++) out[N - 1 - n] *= (float)n / std::max(1, f);
   for(int n = 0; n < N; n++) out[n] = out[n] / peak * 0.95f;
}

void render(const Params &p, std::vector<float> &out)
{
   unsigned seed = p.seed * 747796405u + 2891336453u;
   const double sr = RATE;
   const float *k = p.k;
   if(p.style != ST_SYN || p.type >= T_RIM)                 // the new voices borrow the 808's when the style is SYN
   {
      Params q = p; if(q.style == ST_SYN) q.style = ST_808;
      renderMachine(q, out);
      finish(k[5], out);
      lowResolution(q.style, out);
      return;
   }
   if(p.model > 0 && p.type < T_808)
   {
      renderVoice(p, out);
      finish(k[5], out);
      return;
   }
   double len = 0.5;
   switch(p.type)
   {
      case T_KICK:   len = 0.12 + 0.9 * k[2]; break;
      case T_SNARE:  len = 0.15 + 0.5 * k[2]; break;
      case T_TOM:    len = 0.15 + 0.8 * k[2]; break;
      case T_SYNTOM: len = 0.2 + 0.9 * k[2]; break;
      case T_808:    len = 0.25 + 1.6 * k[2]; break;
      case T_HAT:    len = 0.04 + 0.9 * k[2] * k[2]; break;
      case T_CLAP:   len = 0.12 + 0.45 * k[2]; break;
      default:       len = 0.12 + 0.7 * k[2]; break;
   }
   const int N = (int)(len * sr);
   out.assign(N, 0.0f);
   double phase = 0, ph2 = 0;
   OnePole nlp, nhp;

   if(p.type == T_HAT)
   {
      // six square oscillators at inharmonic ratios (the classic metallic recipe) plus noise, high-passed
      static const double ratio[6] = { 1.0, 1.4471, 1.6170, 1.9265, 2.5028, 2.6637 };
      double base = 180.0 + 520.0 * k[0], ph[6] = { 0, 0, 0, 0, 0, 0 };
      double metal = 0.4 + 0.6 * k[1];
      double tau = 0.012 + 0.28 * k[2] * k[2] + 0.03 * k[2];
      for(int n = 0; n < N; n++)
      {
         double t = n / sr, s = 0;
         for(int o = 0; o < 6; o++) { ph[o] += base * ratio[o] / sr; if(ph[o] > 1) ph[o] -= 1; s += ph[o] < 0.5 ? 1.0 : -1.0; }
         double noise = urand(seed);
         double x = s / 6.0 * metal + noise * (0.15 + 0.85 * k[3]);
         double hp = x - nhp.lp((float)x, 0.04 + 0.5 * (1.0 - k[4]));       // high-pass by subtraction: BRIGHT lowers the corner
         out[n] = (float)(hp * expEnv(t, tau));
      }
   }
   else if(p.type == T_CLAP)
   {
      // a few quick bursts, then a tail, all band-passed noise
      double spread = 0.006 + 0.016 * k[0], tail = 0.03 + 0.25 * k[1], cut = 0.08 + 0.5 * k[4];
      OnePole b1, b2;
      for(int n = 0; n < N; n++)
      {
         double t = n / sr, env = 0;
         for(int b = 0; b < 4; b++) { double tb = t - b * spread; if(tb >= 0) env += expEnv(tb, 0.0035) * 0.8; }
         double tt = t - 4 * spread; if(tt >= 0) env += expEnv(tt, tail);
         double x = urand(seed);
         double bp = b1.lp((float)x, cut) - b2.lp((float)x, cut * 0.25);
         out[n] = (float)(bp * env * (0.3 + 0.7 * (0.3 + 0.7 * k[3])));
      }
   }
   else
   {
      // pitched voice with a downward sweep, plus noise
      double f0, startMul, tauP, tauA, noiseMix, clickMix = 0, noiseTau, f2mul = 0, f2mix = 0;
      switch(p.type)
      {
         case T_KICK:   f0 = 38.0 + 60.0 * k[0]; startMul = 1.0 + 7.0 * k[1]; tauP = 0.012 + 0.02 * k[1]; tauA = 0.05 + 0.4 * k[2]; noiseMix = 0; clickMix = k[3]; noiseTau = 0.004; break;
         // the 808 bass drum: a sine from the bridged-T resonator, a quick pitch drop (PUNCH) that settles into a slow droop, a long smooth decay, a soft click
         case T_808:    f0 = 34.0 + 46.0 * k[0]; startMul = 1.0 + 4.5 * k[1]; tauP = 0.008 + 0.028 * k[1]; tauA = 0.07 + 0.75 * k[2] * k[2] + 0.1 * k[2]; noiseMix = 0; clickMix = 0.7 * k[3]; noiseTau = 0.003; break;
         case T_SNARE:  f0 = 140.0 + 140.0 * k[0]; startMul = 1.0 + 0.9 * k[1]; tauP = 0.02; tauA = 0.02 + 0.09 * k[2]; noiseMix = 0.25 + 1.0 * k[3]; noiseTau = 0.04 + 0.2 * k[2]; f2mul = 1.8; f2mix = 0.5; break;
         case T_TOM:    f0 = 70.0 + 230.0 * k[0]; startMul = 1.0 + 2.5 * k[1]; tauP = 0.02 + 0.03 * k[1]; tauA = 0.06 + 0.35 * k[2]; noiseMix = 0.6 * k[3]; noiseTau = 0.02; break;
         case T_SYNTOM: f0 = 90.0 + 320.0 * k[0]; startMul = 1.0 + 11.0 * k[1]; tauP = 0.03 + 0.05 * k[1]; tauA = 0.08 + 0.45 * k[2]; noiseMix = 0.7 * k[3]; noiseTau = 0.025; break;
         default:       f0 = 200.0 + 1400.0 * k[0]; startMul = 1.0 + 0.4 * k[1]; tauP = 0.02; tauA = 0.03 + 0.2 * k[2]; noiseMix = 0.5 * k[3]; noiseTau = 0.012; f2mul = 1.5 + 1.5 * k[1]; f2mix = 0.7; break;
      }
      double shape = k[4];                                   // sine toward a harder, squarer tone
      double nCut = 0.1 + 0.8 * (p.type == T_SNARE ? k[4] : 0.5);
      for(int n = 0; n < N; n++)
      {
         double t = n / sr;
         double f = f0 * (1.0 + (startMul - 1.0) * expEnv(t, tauP));
         if(p.type == T_808) f *= 1.0 + 0.10 * expEnv(t, 0.18);              // the slow droop of the resonator
         phase += f / sr; if(phase > 1) phase -= 1;
         double s = sin(TWO_PI * phase);
         if(p.type == T_808) s = tanh((1.0 + 3.0 * shape) * s) / tanh(1.0 + 3.0 * shape);   // TONE: from a pure sine to a fatter, rounder wave
         else if(shape > 0.02) s = (1.0 - shape) * s + shape * tanh(3.0 * s * (1.0 + 2.0 * shape));
         double v = s * expEnv(t, tauA);
         if(f2mix > 0) { ph2 += f * f2mul / sr; if(ph2 > 1) ph2 -= 1; v += f2mix * sin(TWO_PI * ph2) * expEnv(t, tauA * 0.7); v *= 0.8; }
         double nz = urand(seed);
         if(p.type == T_SNARE) nz = nz - nlp.lp((float)nz, 0.5 - 0.45 * nCut);               // brighter noise for a brighter snare
         else if(nCut != 0.5) nz = nlp.lp((float)nz, 0.6);
         v += nz * noiseMix * expEnv(t, noiseTau);
         if(clickMix > 0) v += urand(seed) * clickMix * 0.8 * expEnv(t, 0.0025);              // the beater
         out[n] = (float)v;
      }
   }
   finish(k[5], out);
}

void toWords(const std::vector<float> &d, std::vector<uint16_t> &w)
{
   w.resize(d.size());
   for(size_t i = 0; i < d.size(); i++)
   {
      int v = 2048 + (int)floor(d[i] * 2040.0f + 0.5f);
      if(v < 0) v = 0; if(v > 4095) v = 4095;
      w[i] = (uint16_t)v;
   }
}

// the sixteen pads of a kit. SYN is the original synth kit; the machines share one layout.
void kitPad(int style, int pad, unsigned roll, Params &p)
{
   static const int syn[16] = { T_KICK, T_KICK, T_SNARE, T_SNARE, T_CLAP, T_PERC, T_HAT, T_HAT,
                                T_HAT, T_TOM, T_TOM, T_SYNTOM, T_SYNTOM, T_PERC, T_PERC, T_SYNTOM };
   static const int mac[16] = { T_KICK, T_KICK, T_SNARE, T_SNARE, T_RIM, T_CLAP, T_HAT, T_HAT,
                                T_HAT, T_TOM, T_TOM, T_TOM, T_CYMBAL, T_COWBELL, T_CONGA, T_SHAKER };
   p = Params(); p.style = style;
   const int t = style == ST_SYN ? syn[pad] : mac[pad];
   randomise(t, roll * 31 + (unsigned)pad * 977u, p);
   if(style == ST_SYN)
   {
      int twin = 0; for(int i = 0; i < pad; i++) if(syn[i] == t) twin++;       // drums of one type get different voices,
      p.model = (int)((roll / 7 + t + twin) % NUM_MODELS);                      // and each new kit moves them all on
      if(pad == 6) p.k[2] = 0.08f;                              // closed hat: short
      if(pad == 8) p.k[2] = 0.75f;                              // open hat: long
      if(pad == 9 || pad == 10) p.k[0] = 0.25f + 0.3f * (pad - 9);
      return;
   }
   if(pad == 13 && (style == ST_909 || style == ST_606)) { p = Params(); p.style = style; randomise(T_CYMBAL, roll * 31 + 977u * pad, p); p.k[0] = 0.3f; }   // no cowbell there: a crash
   if(pad == 1) { p.k[0] -= 0.18f; p.k[2] += 0.22f; }           // a second kick: lower and longer
   if(pad == 3) { p.k[0] += 0.22f; p.k[4] += 0.12f; }           // a second snare: higher and brighter
   if(pad == 6) p.k[2] = 0.45f;                                 // closed, pedal and open hat
   if(pad == 7) p.k[2] = 0.62f;
   if(pad == 8) p.k[2] = 0.85f;
   if(pad >= 9 && pad <= 11) p.k[0] = 0.18f + 0.32f * (pad - 9);  // low, middle and high tom
}

}
