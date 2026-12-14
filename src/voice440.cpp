#include "voice440.h"
#include <math.h>
#include <algorithm>

namespace Voice440
{
   static double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
   static int sbyte(uint8_t b) { return (int)(int8_t)b; }

   // rate setting (0-99, bigger = slower) to seconds: about 2 s at 35, 0.15 s at 10, instant at 0
   static double rateToSeconds(double r)
   {
      if(r <= 0.5) return 0.002;
      return clampd(2.0 * exp(0.1035 * (r - 35.0)), 0.002, 40.0);
   }

   struct Env
   {
      double attack, hold, release;            // seconds; hold < 0 = gated (until the key is up)
      // level 0..1 at time t, key released at tGate
      double at(double t, double tGate) const
      {
         double holdEnd = hold < 0 ? tGate : std::min(tGate, attack + hold);
         double peakT = attack;
         if(t < holdEnd)
            return t < peakT ? t / std::max(1e-6, peakT) : 1.0;
         double lvl = holdEnd < peakT ? holdEnd / std::max(1e-6, peakT) : 1.0;
         double tr = t - holdEnd;
         return lvl * exp(-tr * 6.9 / std::max(0.002, release));          // about -60 dB when the release time has passed
      }
   };

   static Env makeEnv(int attackRate, int sustain, int releaseRate, double pitchOctaves, double velNorm, int pitchTrackA, int velA, int pitchTrackS, int velS, int pitchTrackR, int velR)
   {
      auto eff = [&](double rate, int pt, int vv) { return rate + (pt * pitchOctaves) / 20.0 + (vv / 99.0) * velNorm * 12.0; };
      Env e; e.attack = rateToSeconds(eff(attackRate, pitchTrackA, velA));
      bool gated = (sustain & 0x80) != 0; int ts = sustain & 0x7F;
      e.hold = gated ? -1.0 : 0.008 * pow(1.04, ts);                    // sustain time 0 = about 8 ms, 127 = about a second
      (void)pitchTrackS; (void)velS;
      e.release = rateToSeconds(eff(releaseRate, pitchTrackR, velR));
      return e;
   }

   // two cascaded RBJ low-pass sections = a gentle four-pole low-pass
   struct LP
   {
      double b0, b1, b2, a1, a2, x1[2], x2[2], y1[2], y2[2];
      LP() { b0 = 1; b1 = b2 = a1 = a2 = 0; for(int i = 0; i < 2; i++) x1[i] = x2[i] = y1[i] = y2[i] = 0; }
      void set(double fc, double rate)
      {
         fc = clampd(fc, 20.0, rate * 0.45); double w = 2 * M_PI * fc / rate, c = cos(w), s = sin(w), q = 0.62, al = s / (2 * q);
         double a0 = 1 + al; b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
      }
      double run(double x)
      {
         for(int k = 0; k < 2; k++)
         {
            double y = b0 * x + b1 * x1[k] + b2 * x2[k] - a1 * y1[k] - a2 * y2[k];
            x2[k] = x1[k]; x1[k] = x; y2[k] = y1[k]; y1[k] = y; x = y;
         }
         return x;
      }
   };

   std::vector<uint16_t> render(const std::vector<uint16_t> &words, unsigned hz, const Disk440::Sound &s, const Options &o)
   {
      std::vector<uint16_t> out;
      if(words.size() < 2 || hz == 0) return out;
      const Disk440::Sub &u = o.set ? s.b : s.a; const uint8_t *r = u.raw;
      const double R = o.outRate;
      const int n = (int)words.size();

      // play range and loop, relative to the audio we hold (the first held word is the sound's play start)
      long first = 0, last = n - 1;
      uint8_t lt = r[18]; bool loopOn = (lt & 0x80) != 0, pingPong = (lt & 0x40) != 0, backwards = (lt & 0x20) != 0, relLoop = (lt & 0x10) != 0;
      long ls = (long)u.loopStart - (long)u.start, le = (long)u.loopEnd - (long)u.start;           // relative to the start of what we hold (the play start)
      ls = std::max(0L, std::min((long)n - 1, ls)); le = std::max(0L, std::min((long)n - 1, le));
      if(le <= ls + 8) loopOn = false;

      const int key = o.key >= 0 ? o.key : s.rootKey;
      const double vel = clampd(o.velocity / 127.0, 0.0, 1.0), velNorm = (o.velocity - 64) / 64.0;

      if(o.rawSample)
      {
         double inc = (double)hz / R; double pos = 0; out.reserve((size_t)(n / inc) + 8);
         while(pos < n - 1) { long i = (long)pos; double f = pos - i; double v = ((int)words[i] - 2048) * (1 - f) + ((int)words[i + 1] - 2048) * f; out.push_back((uint16_t)(2048 + (int)lround(clampd(v, -2047, 2047)))); pos += inc; }
         return out;
      }

      // envelopes
      const double octaves = (key - (int)s.rootKey) / 12.0;
      Env amp = makeEnv(r[23], r[26], r[29], octaves, velNorm, sbyte(r[24]), sbyte(r[25]), sbyte(r[27]), sbyte(r[28]), sbyte(r[30]), sbyte(r[31]));
      Env flt = makeEnv(r[34], r[37], r[40], octaves, velNorm, sbyte(r[35]), sbyte(r[36]), sbyte(r[38]), sbyte(r[39]), sbyte(r[41]), sbyte(r[42]));
      const double level = clampd(r[32], 0, 31) / 31.0;
      const double velLevel = clampd(sbyte(r[33]) / 99.0, -1.0, 1.0);                       // 0 = velocity does nothing, 1 = full velocity response
      const double gain = level * ((1.0 - fabs(velLevel)) + fabs(velLevel) * (velLevel > 0 ? vel : 1.0 - vel));
      const double cutoff = clampd(r[45], 0, 99), envAmt = clampd(r[43], 0, 99), envVel = sbyte(r[44]) / 99.0, cutTrack = sbyte(r[46]);
      const double tune = sbyte(r[22]) * 6.25 / 100.0;                                      // semitones
      const double bendDepth = sbyte(r[47]) / 99.0 * 12.0, bendTau = rateToSeconds(r[48]) * 0.5; const bool bendGated = r[52] != 0;

      const double total = std::min(14.0, o.gateSeconds + std::max(amp.release * 1.2, 0.3) + 0.1);
      const long N = (long)(total * R);
      out.assign((size_t)N, 2048);
      LP lp; double pos = 0; bool dir = !backwards; if(backwards) pos = n - 1;
      const double dt = 1.0 / R; const int BLOCK = 32;
      double fcNow = 20000;
      for(long i = 0; i < N; i++)
      {
         double t = i * dt;
         if((i % BLOCK) == 0)
         {
            double fe = flt.at(t, o.gateSeconds);
            double idx = cutoff + envAmt * (1.0 + envVel * velNorm) * fe * 0.6 + cutTrack * 0.0;
            idx = clampd(idx, 0, 99);
            double fc = 30.0 * pow(700.0, idx / 99.0);
            fc *= pow(2.0, octaves * clampd(cutTrack / 50.0, -2.0, 2.0));                 // 50 = the cutoff follows the key one to one
            fcNow = idx >= 98.5 && cutTrack == 0 ? 20000 : fc; lp.set(fcNow, R);
         }
         double tb = bendGated ? std::max(0.0, t - o.gateSeconds) : t;
         double bend = bendDepth * exp(-tb / std::max(0.005, bendTau));
         double semis = octaves * 12.0 + tune + bend;
         double inc = (double)hz / R * pow(2.0, semis / 12.0);
         // sample at pos with linear interpolation
         long ip = (long)pos; if(ip < 0) ip = 0; if(ip > n - 2) ip = n - 2; double f = pos - ip;
         double v = ((int)words[ip] - 2048) * (1 - f) + ((int)words[ip + 1] - 2048) * f;
         double a = amp.at(t, o.gateSeconds);
         bool released = t >= o.gateSeconds;
         double y = lp.run(v) * a * gain;
         out[(size_t)i] = (uint16_t)(2048 + (int)lround(clampd(y, -2047, 2047)));
         // advance with loop rules
         bool looping = loopOn && (!released || relLoop);
         if(dir) pos += inc; else pos -= inc;
         if(looping)
         {
            if(dir && pos >= le) { if(pingPong) { dir = false; pos = 2.0 * le - pos; } else pos = ls + (pos - le); }
            else if(!dir && pos <= ls) { if(pingPong) { dir = true; pos = 2.0 * ls - pos; } else pos = le - (ls - pos); }
         }
         if(pos >= n - 1 && dir) { pos = n - 1; if(!looping) { inc = 0; pos = n - 1; for(long k = i + 1; k < N; k++) out[(size_t)k] = 2048; break; } }
         if(pos <= 0 && !dir && !looping) { for(long k = i + 1; k < N; k++) out[(size_t)k] = 2048; break; }
      }
      (void)first; (void)last;
      return out;
   }
}
