#include "wavedesign.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <algorithm>

namespace WD
{

static const double PI2 = 6.283185307179586;
static const int TS = 4096;                    // band-limited table size

Params::Params() : engine(ENG_P5), variant(0), note(48), sampleRate(31250), loop(true), loopWords(16384), decaySeconds(1.5f), width(0), side(0)
{
   k[0] = 0.7f; k[1] = 0.4f; k[2] = 0.0f; k[3] = 0.25f; k[4] = 0.5f; k[5] = 0.0f;
   presetBars(0, bars);
}

double noteHz(int note) { return 440.0 * pow(2.0, (note - 69) / 12.0); }

void noteName(int note, char *buf, int len)
{
   static const char *n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
   snprintf(buf, len, "%s%d", n[note % 12], note / 12 - 2);   // Prophet naming: C1 = key 36, C3 (middle C) = 60
}

const char *engineName(int e)
{
   static const char *n[ENG_COUNT] = { "PROPHET 5", "SH-101", "FM", "WAVETABLE", "SPECTRAL" };
   return n[e];
}

const char *macroLabel(int e, int i)
{
   static const char *l[ENG_COUNT][NUM_MACROS] = {
      { "BRIGHTNESS", "SHAPE", "SYNC", "DETUNE", "OSC B MIX", "DRIVE" },
      { "BRIGHTNESS", "PULSE MIX", "PWM", "SUB OSC", "NOISE", "DRIVE" },
      { "INDEX", "RATIO", "FEEDBACK", "SWEEP", "MOD 2", "DRIVE" },
      { "POSITION", "BRIGHTNESS", "SCAN", "UNISON", "PHASE", "DRIVE" },
      { "TILT", "PHASE", "SHIMMER", "CHORUS", "ODD / EVEN", "DRIVE" } };
   return l[e][i];
}

int variantCount(int e)
{
   static const int c[ENG_COUNT] = { 4, 3, 4, 5, 0 };
   return c[e];
}

const char *variantName(int e, int v)
{
   static const char *p5[4] = { "SAW", "PULSE", "TRIANGLE", "SAW + PULSE" };
   static const char *sh[3] = { "SAW", "SQUARE", "SAW + SUB" };
   static const char *fm[4] = { "2 OP", "3 OP STACK", "2 MODS", "METAL" };
   static const char *wt[5] = { "DIGITAL", "VOX", "GLASS", "ORGAN", "PULSE MORPH" };
   switch(e)
   {
      case ENG_P5: return p5[v];
      case ENG_SH101: return sh[v];
      case ENG_FM: return fm[v];
      case ENG_WAVETABLE: return wt[v];
   }
   return "";
}

// ---------------------------------------------------------------------------------------------
// spectral presets
// ---------------------------------------------------------------------------------------------
int presetCount() { return 7; }
const char *presetName(int i)
{
   static const char *n[7] = { "SAW", "HOLLOW", "ORGAN", "REED", "VOWEL AH", "GLASS", "CHOIR" };
   return n[i];
}

void presetBars(int pr, float *b)
{
   for(int h = 1; h <= NUM_BARS; h++)
   {
      float a = 0;
      switch(pr)
      {
         case 0: a = 1.0f / h; break;                                              // saw
         case 1: a = (h & 1) ? 1.0f / h : 0; break;                                // square / hollow
         case 2: a = (h == 1) ? 1.0f : (h == 2) ? 0.8f : (h == 3) ? 0.6f : (h == 4) ? 0.5f : (h == 6) ? 0.35f : (h == 8) ? 0.3f : 0; break; // drawbars
         case 3: a = (h & 1) ? 1.0f / powf((float)h, 0.8f) : 0.08f / h; break;     // clarinet-like
         case 4: a = (1.0f / h) * (0.25f + 1.4f * expf(-powf((h - 5) / 2.2f, 2)) + 0.9f * expf(-powf((h - 9) / 2.0f, 2))); break;   // AH-ish
         case 5: a = (h == 1 || h == 2 || h == 3 || h == 5 || h == 7 || h == 11 || h == 13 || h == 17 || h == 19) ? 1.0f / powf((float)h, 0.5f) : 0; break;
         case 6: a = (1.0f / h) * (0.2f + expf(-powf((h - 3) / 1.5f, 2)) + 0.6f * expf(-powf((h - 10) / 3.0f, 2))); break;
      }
      b[h - 1] = a;
   }
   float m = 0;
   for(int i = 0; i < NUM_BARS; i++) if(b[i] > m) m = b[i];
   if(m > 0) for(int i = 0; i < NUM_BARS; i++) b[i] /= m;
}

// ---------------------------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------------------------
struct Table
{
   std::vector<float> t;
   Table() : t(TS + 1, 0.0f) {}
   float read(double phase) const            // phase in cycles
   {
      phase -= floor(phase);
      double x = phase * TS;
      int i = (int)x;
      float f = (float)(x - i);
      return t[i] * (1 - f) + t[i + 1] * f;
   }
};

// sin lookup
struct SinLut
{
   float s[TS + 1];
   SinLut() { for(int i = 0; i <= TS; i++) s[i] = (float)sin(PI2 * i / TS); }
   inline float at(double cyc) const
   {
      cyc -= floor(cyc);
      double x = cyc * TS; int i = (int)x; float f = (float)(x - i);
      return s[i] * (1 - f) + s[i + 1] * f;
   }
};
static const SinLut &lut() { static SinLut l; return l; }

static void fromHarmonics(Table &T, const float *a, int H)
{
   for(int i = 0; i <= TS; i++) T.t[i] = 0;
   for(int h = 1; h <= H; h++)
   {
      if(a[h - 1] == 0) continue;
      for(int i = 0; i < TS; i++)
         T.t[i] += a[h - 1] * lut().at((double)h * i / TS);
   }
   T.t[TS] = T.t[0];
   float m = 0;
   for(int i = 0; i < TS; i++) m = std::max(m, fabsf(T.t[i]));
   if(m > 0) for(int i = 0; i <= TS; i++) T.t[i] /= m;
}

// low-pass shape on the harmonic series: brightness 0..1 -> cut-off harmonic
static float rolloff(int h, float bright, int H)
{
   float hc = 1.5f + bright * bright * (float)H;
   float x = h / hc;
   return 1.0f / sqrtf(1.0f + x * x * x * x);
}

struct Ctx
{
   int L, N, total;       // samples per cycle, cycles, samples
   int H;                 // harmonics that stay below Nyquist
   double sr;
   const Params *p;
};

// ---------------------------------------------------------------------------------------------
// engines: all produce out[0..total) periodic over the loop
// ---------------------------------------------------------------------------------------------
static inline double ph(const Ctx &c, int n, double ratio) { return ratio * (double)n / c.L; }
static inline double lfo(const Ctx &c, int n) { return 0.5 - 0.5 * cos(PI2 * (double)n / c.total); }  // 0 -> 1 -> 0 over the loop

// quantise a frequency ratio so that it is a whole number of cycles per loop
static inline double q(const Ctx &c, double r) { double v = floor(r * c.N + 0.5) / c.N; return v < 1.0 / c.N ? 1.0 / c.N : v; }

// Detune of a second (or third) voice. A seamless loop only allows a whole number of extra cycles, and at the usual loop lengths one cycle is
// about 25 cents, so whole cycles alone made the control on-or-off. The whole cycles carry the coarse part; the remainder is a slow swing of the
// phase that is back where it started at the loop point, so the loop stays seamless and the control is continuous.
struct Detune { double extra, swing; };                  // extra cycles per cycle of the main voice; swing of the phase, in cycles
static Detune detune(const Ctx &c, float k, double maxCents)
{
   Detune d = { 0.0, 0.0 };
   if(k <= 0.001f) return d;
   double cents = k * maxCents, perCycle = 1731.234 / c.N;                    // cents for one extra cycle per loop
   int whole = (int)floor(cents / perCycle + 0.5);
   d.extra = (double)whole / c.N;
   d.swing = (pow(2.0, (cents - whole * perCycle) / 1200.0) - 1.0) * c.N / PI2;
   return d;
}
// phase, in cycles, of a voice detuned upwards (dir +1) or downwards (dir -1)
static inline double phD(const Ctx &c, int n, const Detune &d, int dir) { return (double)n / c.L * (1.0 + dir * d.extra) + dir * d.swing * sin(PI2 * (double)n / c.total); }

static void skewTri(Table &T, float p, int H)           // asymmetric triangle, p=0 -> saw
{
   std::vector<float> a(H);
   for(int h = 1; h <= H; h++)
   {
      float pp = std::max(p, 0.003f);
      a[h - 1] = sinf(3.14159265f * h * pp) / ((float)h * h * pp * (1 - pp));
   }
   fromHarmonics(T, a.data(), H);
}

static void pulseTbl(Table &T, float w, int H)
{
   std::vector<float> a(H);
   for(int h = 1; h <= H; h++) a[h - 1] = sinf(3.14159265f * h * w) / h;
   fromHarmonics(T, a.data(), H);
}

static void shape(std::vector<float> &a, float bright, int H)
{
   for(int h = 1; h <= H; h++) a[h - 1] *= rolloff(h, bright, H);
}

static void engP5(const Ctx &c, std::vector<float> &out)
{
   const Params &p = *c.p;
   int H = c.H;
   // oscillator A
   Table A, B;
   {
      std::vector<float> a(H);
      if(p.variant == 0 || p.variant == 3)     // saw (k1 skews it towards a triangle)
      {
         Table t0; skewTri(t0, 0.5f * p.k[1] * (p.variant == 0 ? 1.0f : 0.0f), H);
         // rebuild harmonics with brightness
         for(int h = 1; h <= H; h++)
         {
            float pp = std::max(0.5f * p.k[1] * (p.variant == 0 ? 1.0f : 0.0f), 0.003f);
            a[h - 1] = sinf(3.14159265f * h * pp) / ((float)h * h * pp * (1 - pp));
         }
      }
      else if(p.variant == 1)                  // pulse
      {
         float w = 0.5f - 0.46f * p.k[1];
         for(int h = 1; h <= H; h++) a[h - 1] = sinf(3.14159265f * h * w) / h;
      }
      else                                      // triangle -> sine
      {
         for(int h = 1; h <= H; h++) a[h - 1] = (h & 1) ? ((((h - 1) / 2) & 1) ? -1.0f : 1.0f) / (h * h) : 0.0f;
         for(int h = 1; h <= H; h++) a[h - 1] = fabsf(a[h - 1]) * ((((h - 1) / 2) & 1) ? 1.0f : 1.0f);
         a[0] += p.k[1] * 0.7f;
      }
      shape(a, p.k[0], H);
      fromHarmonics(A, a.data(), H);
   }
   // oscillator B: pulse (variant 3: saw), detuned and/or hard-synced to A
   {
      std::vector<float> a(H);
      if(p.variant == 3) for(int h = 1; h <= H; h++) a[h - 1] = 1.0f / h;
      else { float w = 0.5f - 0.3f * p.k[1]; for(int h = 1; h <= H; h++) a[h - 1] = sinf(3.14159265f * h * w) / h; }
      shape(a, p.k[0], H);
      fromHarmonics(B, a.data(), H);
   }
   Detune dB = detune(c, p.k[3], 35.0);
   double mix = p.k[4];
   double sync = p.k[2];
   double rs = 1.0 + sync * 4.0;
   for(int n = 0; n < c.total; n++)
   {
      float a = A.read(ph(c, n, 1.0));
      double pb;
      if(sync > 0.01)
      {
         double cyc = fmod((double)n, (double)c.L) / c.L;         // phase inside the master cycle
         pb = cyc * rs;
      }
      else pb = phD(c, n, dB, 1);
      float b = B.read(pb);
      out[n] = a + (float)mix * b;
   }
}

static void engSH(const Ctx &c, std::vector<float> &out)
{
   const Params &p = *c.p;
   int H = c.H;
   Table S;
   {
      std::vector<float> a(H);
      for(int h = 1; h <= H; h++) a[h - 1] = 1.0f / h;
      shape(a, p.k[0], H);
      fromHarmonics(S, a.data(), H);
   }
   // sub oscillator (square, one octave down => needs an even number of cycles per loop)
   Table SQ;
   {
      std::vector<float> a(H);
      for(int h = 1; h <= H; h++) a[h - 1] = (h & 1) ? 1.0f / h : 0.0f;
      shape(a, p.k[0] * 0.6f, H);
      fromHarmonics(SQ, a.data(), H);
   }
   // noise: random, then circularly smoothed so the loop has no seam
   std::vector<float> noise(c.total);
   unsigned seed = 12345;
   for(int n = 0; n < c.total; n++) { seed = seed * 1664525u + 1013904223u; noise[n] = ((seed >> 8) & 0xffff) / 32768.0f - 1.0f; }
   int sm = 2 + (int)((1.0f - p.k[0]) * 10);
   std::vector<float> nf(c.total);
   for(int n = 0; n < c.total; n++)
   {
      float s = 0;
      for(int k2 = 0; k2 < sm; k2++) s += noise[(n + k2) % c.total];
      nf[n] = s / sm;
   }
   float pulseMix = p.k[1], pwm = p.k[2], subLvl = p.k[3], nz = p.k[4];
   if(p.variant == 1) pulseMix = 1.0f;
   // the sub oscillator doubles the period of the loop (reads an octave low), so only SAW + SUB has it by default;
   // on the other variants it comes in once the slider is raised above its resting position
   float sub = (p.variant == 2) ? std::max(subLvl, 0.5f) : std::max(0.0f, (subLvl - 0.3f) / 0.7f);
   for(int n = 0; n < c.total; n++)
   {
      double x = ph(c, n, 1.0);
      float saw = S.read(x);
      double w = 0.5 - 0.42 * pwm * lfo(c, n);               // PWM sweep once per loop
      float pulse = saw - S.read(x - w);                       // difference of two saws
      float v = (1 - pulseMix) * saw + pulseMix * pulse * 0.9f;
      v += sub * 0.8f * SQ.read(ph(c, n, 0.5));
      v += nz * 0.6f * nf[n];
      out[n] = v;
   }
}

static void engFM(const Ctx &c, std::vector<float> &out)
{
   const Params &p = *c.p;
   static const double ratios[9] = { 0.5, 1, 2, 3, 4, 5, 6, 7, 8 };
   int ri = (int)(p.k[1] * 8.99f);
   double rm = ratios[ri];
   if(p.variant == 3) rm = rm * 1.0 + 0.5 * (c.N > 8 ? 1 : 0) + (p.k[1] > 0.5f ? 0.0 : 0.0);   // metal: offset ratio
   double rmq = q(c, rm);
   double rm2 = q(c, p.variant == 3 ? rm * 1.41 : rm * 2.0);
   float idx = powf(p.k[0], 1.5f) * 8.0f;
   float fb = p.k[2] * 1.0f;
   float idx2 = p.k[4] * 5.0f;
   const int OS = 4;                                           // oversampling against aliasing
   std::vector<float> hi((size_t)c.total * OS);
   float prev = 0;
   // two passes over the loop: the feedback path carries state, so the first pass settles it and
   // the second pass (the one we keep) starts exactly where the loop ends -> no click at the join
   for(int n = 0; n < 3 * c.total * OS; n++)
   {
      int nn = n % (c.total * OS);
      double t = (double)nn / OS;
      double s = (double)(nn / OS) / c.total;
      float sweep = 1.0f - p.k[3] * (float)(0.5 - 0.5 * cos(PI2 * (double)nn / (c.total * OS)));  // index sweep over the loop
      float I = idx * sweep;
      double cyc = t / c.L;
      float m1 = lut().at(cyc * rmq + fb * prev);
      prev = m1;
      float y;
      switch(p.variant)
      {
         case 1: { float m2 = lut().at(cyc * rm2); float m1b = lut().at(cyc * rmq + idx2 * 0.4f * m2 + fb * prev); y = lut().at(cyc + I * m1b); } break;
         case 2: { float m2 = lut().at(cyc * rm2); y = lut().at(cyc + I * m1 + idx2 * 0.5f * m2); } break;
         default: y = lut().at(cyc + I * m1 + idx2 * 0.15f * lut().at(cyc * rm2)); break;
      }
      (void)s;
      hi[nn] = y;
   }
   for(int n = 0; n < c.total; n++)                            // circular decimation (4-tap triangle)
   {
      float v = 0;
      static const float w[7] = { 1, 2, 3, 4, 3, 2, 1 };
      for(int k2 = 0; k2 < 7; k2++)
      {
         long idxh = (long)n * OS + k2 - 3 + 0;
         idxh = ((idxh % (long)hi.size()) + hi.size()) % hi.size();
         v += w[k2] * hi[idxh];
      }
      out[n] = v / 16.0f;
   }
}

// ----- wavetable --------------------------------------------------------------------------------
static void wtFrame(int table, float pos, double f0, int H, float *a)
{
   for(int h = 1; h <= H; h++) a[h - 1] = 0;
   switch(table)
   {
      case 0:   // digital sweep: sine -> saw -> hollow square -> bright comb
      {
         float x = pos * 3.0f; int seg = (int)x; float f = x - seg; if(seg > 2) { seg = 2; f = 1; }
         for(int h = 1; h <= H; h++)
         {
            float sine = (h == 1) ? 1.0f : 0.0f, saw = 1.0f / h, sq = (h & 1) ? 1.0f / h : 0.0f, comb = ((h % 3) == 1) ? 1.4f / powf((float)h, 0.7f) : 0.15f / h;
            float A0 = (seg == 0) ? sine : (seg == 1) ? saw : sq;
            float A1 = (seg == 0) ? saw : (seg == 1) ? sq : comb;
            a[h - 1] = A0 * (1 - f) + A1 * f;
         }
      } break;
      case 1:   // vox: vowel formants positioned in Hz, so they stay put when the note changes
      {
         static const double F[5][3] = { {730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240} };
         float x = pos * 4.0f; int s = (int)x; float f = x - s; if(s > 3) { s = 3; f = 1; }
         for(int h = 1; h <= H; h++)
         {
            double hz = h * f0;
            double v = 0;
            for(int k = 0; k < 3; k++)
            {
               double fa = F[s][k], fb2 = F[s + 1][k];
               double fc = fa * (1 - f) + fb2 * f;
               double bw = 90 + 0.08 * fc;
               v += (k == 0 ? 1.0 : (k == 1 ? 0.6 : 0.3)) * exp(-pow((hz - fc) / bw, 2));
            }
            a[h - 1] = (float)((v + 0.015) / pow((double)h, 0.6));
         }
      } break;
      case 2:   // glass: more and more bell partials appear
      {
         static const int part[11] = { 1, 2, 3, 5, 7, 9, 12, 16, 20, 24, 29 };
         int n = 2 + (int)(pos * 9.0f);
         for(int i = 0; i < 11; i++)
            if(part[i] <= H) a[part[i] - 1] = (i < n ? 1.0f : 0.0f) / powf((float)(i + 1), 0.55f);
      } break;
      case 3:   // organ drawbars -> reed
      {
         static const int dr[8] = { 1, 2, 3, 4, 6, 8, 10, 12 };
         for(int i = 0; i < 8; i++) if(dr[i] <= H) a[dr[i] - 1] = 1.0f - 0.9f * fabsf(pos - i / 7.0f) * 1.2f > 0 ? (1.0f - 0.9f * fabsf(pos - i / 7.0f)) : 0.1f;
         for(int h = 1; h <= H; h++) if(h & 1) a[h - 1] += pos * 0.8f / h;
      } break;
      default:  // pulse morph
      {
         float w = 0.5f - 0.47f * pos;
         for(int h = 1; h <= H; h++) a[h - 1] = sinf(3.14159265f * h * w) / h;
      } break;
   }
}

static void engWT(const Ctx &c, std::vector<float> &out)
{
   const Params &p = *c.p;
   int H = c.H;
   int voices = p.k[3] > 0.01f ? 3 : 1;
   Detune dt = detune(c, p.k[3], 30.0);
   double f0 = c.sr / c.L;
   // random but fixed phases for the PHASE macro
   std::vector<float> phi(H);
   unsigned seed = 777;
   for(int h = 0; h < H; h++) { seed = seed * 1664525u + 1013904223u; phi[h] = ((seed >> 8) & 0xffff) / 65536.0f * p.k[4]; }
   const int STEP = 8;                       // frame update interval (samples): table morph is slow anyway
   std::vector<float> a(H);
   std::vector<float> acc(c.total, 0.0f);
   for(int n0 = 0; n0 < c.total; n0 += STEP)
   {
      float pos = p.k[0] + p.k[2] * 0.5f * (float)lfo(c, n0);
      if(pos > 1) pos = 1;
      wtFrame(p.variant, pos, f0, H, a.data());
      shape(a, p.k[1], H);
      for(int n = n0; n < std::min(n0 + STEP, c.total); n++)
         for(int v = 0; v < voices; v++)
         {
            double cyc = v == 0 ? ph(c, n, 1.0) : phD(c, n, dt, v == 1 ? 1 : -1);
            float s = 0;
            for(int h = 1; h <= H; h++)
               if(a[h - 1] != 0) s += a[h - 1] * lut().at(cyc * h + phi[h - 1]);
            acc[n] += s * (v == 0 ? 1.0f : 0.7f);
         }
   }
   out = acc;
}

static void engSpec(const Ctx &c, std::vector<float> &out)
{
   const Params &p = *c.p;
   int H = std::min(c.H, (int)NUM_BARS);
   int voices = p.k[3] > 0.01f ? 3 : 1;
   Detune dt = detune(c, p.k[3], 30.0);
   std::vector<float> a(H), phi(H), lp(H);
   unsigned seed = 4242;
   for(int h = 0; h < H; h++)
   {
      seed = seed * 1664525u + 1013904223u; phi[h] = ((seed >> 8) & 0xffff) / 65536.0f * p.k[1];
      seed = seed * 1664525u + 1013904223u; lp[h] = ((seed >> 8) & 0xffff) / 65536.0f;
      float tilt = powf((float)(h + 1), (0.5f - p.k[0]) * 1.6f);          // 0.5 = unchanged, <0.5 darker, >0.5 brighter
      float oe = ((h + 1) & 1) ? 1.0f - std::max(0.0f, (0.5f - p.k[4]) * 2.0f) : 1.0f - std::max(0.0f, (p.k[4] - 0.5f) * 2.0f);
      a[h] = p.bars[h] * tilt * oe;
   }
   out.assign(c.total, 0.0f);
   for(int n = 0; n < c.total; n++)
   {
      double sh = 0.5 - 0.5 * cos(PI2 * (double)n / c.total);
      for(int v = 0; v < voices; v++)
      {
         double cyc = v == 0 ? ph(c, n, 1.0) : phD(c, n, dt, v == 1 ? 1 : -1);
         float s = 0;
         for(int h = 1; h <= H; h++)
         {
            float am = a[h - 1];
            if(am == 0) continue;
            // shimmer: every harmonic breathes once per loop, with its own phase
            am *= 1.0f - p.k[2] * 0.9f * (float)(0.5 - 0.5 * cos(PI2 * (sh * 0 + (double)n / c.total) + PI2 * lp[h - 1]));
            s += am * lut().at(cyc * h + phi[h - 1]);
         }
         out[n] += s * (v == 0 ? 1.0f : 0.7f);
      }
   }
}

// ---------------------------------------------------------------------------------------------
// Right channel of a stereo pair: same sound, but the oscillators drift apart in a different way,
// so the two banks do not just play identical copies. 'width' decides how far.
static Params rightChannel(const Params &in)
{
   Params p = in;
   float w = in.width;
   auto up = [&](int i, float d) { p.k[i] = std::min(1.0f, std::max(0.0f, p.k[i] + d)); };
   switch(p.engine)
   {
      case ENG_P5:        up(3, 0.40f * w); up(2, 0.10f * w); break;        // detune, a little sync
      case ENG_SH101:     up(2, 0.30f * w); up(3, 0.10f * w); break;        // PWM, sub
      case ENG_FM:        up(2, 0.20f * w); up(4, 0.25f * w); break;        // feedback, second modulator
      case ENG_WAVETABLE: up(3, 0.40f * w); up(4, 0.35f * w); up(2, 0.15f * w); break;   // unison detune, phase, scan
      default:            up(3, 0.40f * w); up(1, 0.30f * w); up(2, 0.15f * w); break;   // detune, phase, shimmer
   }
   return p;
}

void render(const Params &pin, Result &r)
{
   Params pe = (pin.side == 1 && pin.width > 0.0f) ? rightChannel(pin) : pin;
   const Params &p = pe;
   Ctx c;
   c.p = &p;
   c.sr = p.sampleRate;
   double f = noteHz(p.note);
   c.L = (int)floor(c.sr / f + 0.5);
   if(c.L < 24) c.L = 24;
   r.hz = c.sr / c.L;
   r.centsError = 1200.0 * log(r.hz / f) / log(2.0);
   int wanted = p.loop ? p.loopWords : (int)(p.decaySeconds * p.sampleRate);
   c.N = std::max(2, (int)floor((double)wanted / c.L + 0.5));
   if(c.N & 1) c.N++;                                           // even: allows a sub octave
   c.total = c.N * c.L;
   c.H = std::max(2, (int)(c.L / 2 / 1.3) - 1);                 // headroom for detuned / synced oscillators
   r.cycleLen = c.L; r.cycles = c.N;

   std::vector<float> o(c.total, 0.0f);
   switch(p.engine)
   {
      case ENG_P5: engP5(c, o); break;
      case ENG_SH101: engSH(c, o); break;
      case ENG_FM: engFM(c, o); break;
      case ENG_WAVETABLE: engWT(c, o); break;
      default: engSpec(c, o); break;
   }

   // DC removal (cyclic mean keeps the loop seamless), drive, normalise
   double mean = 0;
   for(int n = 0; n < c.total; n++) mean += o[n];
   mean /= c.total;
   float peak = 1e-9f;
   for(int n = 0; n < c.total; n++) { o[n] -= (float)mean; peak = std::max(peak, fabsf(o[n])); }
   float g = 1.0f + 7.0f * p.k[5];
   float norm = tanhf(g);
   for(int n = 0; n < c.total; n++) o[n] = (p.k[5] > 0.001f) ? tanhf(g * o[n] / peak) / norm : o[n] / peak;
   peak = 1e-9f;
   for(int n = 0; n < c.total; n++) peak = std::max(peak, fabsf(o[n]));
   for(int n = 0; n < c.total; n++) o[n] = o[n] / peak * 0.97f;

   if(p.loop && c.total > 16)
   {
      // seam guard: the join (last sample -> first sample) must not be a bigger step than the steps
      // around it. If it is, spread a small correction over the first few dozen samples with a smooth fade.
      const int T = c.total;
      double m = 0;                                                    // largest step next to the join
      for(int i = 1; i <= c.L && i < T / 2; i++)                      // a whole cycle either side: a real edge of the
      {                                                                // waveform may sit exactly on the join
         m = std::max(m, (double)fabsf(o[T - i] - o[T - i - 1]));
         m = std::max(m, (double)fabsf(o[i] - o[i - 1]));
      }
      double wrap = o[0] - o[T - 1];
      if(fabs(wrap) > 1.15 * m + 0.01)
      {
         double slope = o[T - 1] - o[T - 2];
         if(slope > m) slope = m; if(slope < -m) slope = -m;
         double jump = o[0] - (o[T - 1] + slope);
         int K = std::min(48, c.L / 2);
         for(int i = 0; i < K; i++)
            o[i] -= (float)(jump * (0.5 + 0.5 * cos(3.14159265358979 * i / K)));   // 1 -> 0
      }
   }

   {  // the seam correction can push a few samples past full scale (they would clip in the 12-bit conversion)
      float pk2 = 0;
      for(int n = 0; n < c.total; n++) pk2 = std::max(pk2, fabsf(o[n]));
      if(pk2 > 0.97f) for(int n = 0; n < c.total; n++) o[n] *= 0.97f / pk2;
   }

   if(!p.loop)   // one-shot: attack, exponential decay, fade out
   {
      double tau = std::max(0.05, (double)p.decaySeconds / 4.0);
      for(int n = 0; n < c.total; n++)
      {
         double t = (double)n / p.sampleRate;
         double env = exp(-t / tau);
         double att = std::min(1.0, t / 0.004);
         double rel = std::min(1.0, (double)(c.total - n) / (0.01 * p.sampleRate));
         o[n] *= (float)(env * att * rel);
      }
   }
   r.data.swap(o);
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

void spectrum(const Result &r, int count, float *mag)
{
   int L = r.cycleLen;
   float mx = 1e-9f;
   for(int h = 1; h <= count; h++)
   {
      double re = 0, im = 0;
      if(r.data.size() >= (size_t)L && h < L / 2)
         for(int n = 0; n < L; n++) { re += r.data[n] * cos(PI2 * h * n / L); im += r.data[n] * sin(PI2 * h * n / L); }
      mag[h - 1] = (float)sqrt(re * re + im * im);
      mx = std::max(mx, mag[h - 1]);
   }
   for(int h = 0; h < count; h++) mag[h] /= mx;
}

}
