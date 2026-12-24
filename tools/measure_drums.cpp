// Measures the hits that tools/cut_hits.py cut from our own drum-machine recordings and writes src/drumdata.h (see src/drummodel.h). No audio is copied: only pitches and loudness figures.
//   measure_drums <folder of cut hits> src/drumdata.h
// Build: c++ -std=c++17 -O2 -Isrc tools/measure_drums.cpp -o measure_drums      (with an empty src/drumdata.h the first time)
#include "drumsynth.h"
#include "drummodel.cpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
using namespace DS;
static const int SR = 44100;

static bool readWav(const std::string &path, std::vector<float> &out)
{
   FILE *f = fopen(path.c_str(), "rb"); if(!f) return false;
   std::vector<uint8_t> b; uint8_t t[65536]; size_t n; while((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n); fclose(f);
   if(b.size() < 44 || memcmp(&b[8], "WAVE", 4)) return false;
   auto u16 = [&](size_t p) { return (unsigned)b[p] | (b[p + 1] << 8); }; auto u32 = [&](size_t p) { return u16(p) | (u16(p + 2) << 16); };
   unsigned tag = 0, ch = 0, rate = 0, bits = 0; std::vector<float> x;
   for(size_t p = 12; p + 8 <= b.size();)
   {
      size_t len = u32(p + 4), body = p + 8;
      if(!memcmp(&b[p], "fmt ", 4)) { tag = u16(body); ch = u16(body + 2); rate = u32(body + 4); bits = u16(body + 14); if(tag == 0xFFFE) tag = u16(body + 24); }
      else if(!memcmp(&b[p], "data", 4) && ch && bits)
      {
         const size_t bytes = bits / 8, frames = std::min<size_t>(std::min<size_t>(len, b.size() - body) / (bytes * ch), rate * 6);
         for(size_t i = 0; i < frames; i++)
         {
            double m = 0;
            for(unsigned c = 0; c < ch; c++)
            {
               const uint8_t *q = &b[body + (i * ch + c) * bytes]; double v = 0;
               if(tag == 3) { float z; memcpy(&z, q, 4); v = z; }
               else if(bits == 16) v = (int16_t)(q[0] | (q[1] << 8)) / 32768.0;
               else if(bits == 24) v = (int32_t)(((uint32_t)q[0] << 8) | ((uint32_t)q[1] << 16) | ((uint32_t)q[2] << 24)) / 2147483648.0;
               else v = (int32_t)u32((size_t)(q - &b[0])) / 2147483648.0;
               m += v;
            }
            x.push_back((float)(m / ch));
         }
         break;
      }
      p = body + len + (len & 1);
   }
   if(x.size() < 64 || rate < 8000) return false;
   out.clear();
   for(double pos = 0; pos + 1 < x.size(); pos += (double)rate / SR) { size_t i = (size_t)pos; out.push_back((float)(x[i] + (pos - i) * (x[i + 1] - x[i]))); }
   float pk = 1e-9f; for(float v : out) pk = std::max(pk, fabsf(v));
   size_t start = 0; while(start < out.size() && fabsf(out[start]) < pk * 0.04f) start++;
   out.erase(out.begin(), out.begin() + (start > 20 ? start - 20 : 0));
   for(float &v : out) v /= pk;
   return out.size() > 64;
}
// seconds until the sound has fallen 40 dB for good
static double decayTime(const std::vector<float> &d)
{
   size_t last = 0; for(size_t i = 0; i < d.size(); i++) if(fabsf(d[i]) > 0.01f) last = i;
   return (double)last / SR;
}
static void frameEdges(int f, size_t &a, size_t &b)
{
   const double lo = f == 0 ? 0 : 0.5 * (frameTime(f - 1) + frameTime(f)), hi = f == DM_FRAMES - 1 ? 1.8 : 0.5 * (frameTime(f) + frameTime(f + 1));
   a = (size_t)(lo * SR); b = (size_t)(hi * SR);
}
// energy in each band during each frame
static void bands(const std::vector<float> &d, double e[DM_BANDS][DM_FRAMES])
{
   for(int k = 0; k < DM_BANDS; k++)
   {
      const double w = 2 * M_PI * bandHz(k) / SR, al = sin(w) / 8.0, a0 = 1 + al, b0 = al / a0, a1 = -2 * cos(w) / a0, a2 = (1 - al) / a0;
      std::vector<float> y(d.size()); double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
      for(size_t n = 0; n < d.size(); n++) { const double x = d[n], v = b0 * (x - x2) - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = v; y[n] = (float)v; }
      for(int f = 0; f < DM_FRAMES; f++)
      {
         size_t a, b; frameEdges(f, a, b); double s = 0; for(size_t n = a; n < b && n < y.size(); n++) s += (double)y[n] * y[n];
         e[k][f] = s / std::max<size_t>(1, b - a);
      }
   }
}
// the strongest steady tones in the first fifth of a second
static std::vector<double> tones(const std::vector<float> &d, int most, double top, double needed)
{
   const int N = 16384; std::vector<double> re(N, 0), im(N, 0);
   const size_t L = std::min<size_t>(d.size(), SR / 5);
   for(size_t i = 0; i < L && i < (size_t)N; i++) re[i] = d[i] * (0.5 - 0.5 * cos(2 * M_PI * i / (std::min<size_t>(L, N) - 1)));
   for(int i = 1, j = 0; i < N; i++) { int bit = N >> 1; for(; j & bit; bit >>= 1) j ^= bit; j |= bit; if(i < j) std::swap(re[i], re[j]); }
   for(int len = 2; len <= N; len <<= 1) for(int i = 0; i < N; i += len) for(int k = 0; k < len / 2; k++)
   { const double c = cos(-2 * M_PI * k / len), s = sin(-2 * M_PI * k / len), xr = re[i + k + len / 2] * c - im[i + k + len / 2] * s, xi = re[i + k + len / 2] * s + im[i + k + len / 2] * c;
     re[i + k + len / 2] = re[i + k] - xr; im[i + k + len / 2] = im[i + k] - xi; re[i + k] += xr; im[i + k] += xi; }
   std::vector<double> m(N / 2); double peak = 1e-12; for(int i = 0; i < N / 2; i++) { m[i] = sqrt(re[i] * re[i] + im[i] * im[i]); peak = std::max(peak, m[i]); }
   std::vector<std::pair<double, double>> found;
   for(int i = 12; i < N / 2 - 40; i++)
   {
      if((double)i * SR / N > top || m[i] < peak * 0.07) continue;
      bool isMax = true; for(int j = i - 8; j <= i + 8; j++) if(j >= 0 && m[j] > m[i]) isMax = false;
      if(!isMax) continue;
      std::vector<double> around(m.begin() + std::max(0, i - 60), m.begin() + std::min(N / 2, i + 60)); std::nth_element(around.begin(), around.begin() + around.size() / 2, around.end());
      if(m[i] > around[around.size() / 2] * needed) found.push_back({ m[i], (double)i * SR / N });
   }
   std::sort(found.rbegin(), found.rend());
   std::vector<double> hz; for(auto &p : found) if((int)hz.size() < most) hz.push_back(p.second);
   return hz;
}
// how the pitch of the lowest tone falls, from the spacing of its zero crossings
static void pitchFall(const std::vector<float> &d, double settle, double out[DM_FRAMES])
{
   std::vector<float> y(d.size()); double z1 = 0, z2 = 0; const double c = 1 - exp(-2 * M_PI * settle * 2.5 / SR);
   for(size_t i = 0; i < d.size(); i++) { z1 += c * (d[i] - z1); z2 += c * (z1 - z2); y[i] = (float)z2; }
   std::vector<std::pair<double, double>> f; double last = -1;
   for(size_t i = 1; i < y.size(); i++) if(y[i - 1] <= 0 && y[i] > 0) { const double t = (i - 1 + (-y[i - 1]) / (y[i] - y[i - 1])) / SR; if(last >= 0) f.push_back({ 0.5 * (t + last), 1.0 / (t - last) }); last = t; }
   double prev = 1.0;
   for(int k = DM_FRAMES - 1; k >= 0; k--)
   {
      double best = 1e9, v = 0; for(auto &p : f) if(fabs(p.first - frameTime(k)) < best) { best = fabs(p.first - frameTime(k)); v = p.second; }
      if(best < 0.02 + frameTime(k) * 0.3 && v > settle * 0.7 && v < settle * 3.9) prev = v / settle;
      out[k] = prev;
   }
}
static int8_t toDb(double amp) { if(amp < 3e-5) return -100; return (int8_t)std::max(-100.0, std::min(40.0, floor(20 * log10(amp) + 0.5))); }

static Model measure(const std::vector<std::vector<float>> &hits, int type)
{
   const std::vector<float> &d = hits[0];                       // the typical hit gives the tones, all of them the noise
   Model m; memset(&m, 0, sizeof m);
   m.ms10 = (uint8_t)std::max(3.0, std::min(200.0, decayTime(d) * 100 + 3));
   const bool drum = type == T_KICK || type == T_TOM || type == T_CONGA, metal = type == T_HAT || type == DM_OPEN_HAT || type == T_CYMBAL;
   const bool noisy = type == T_CLAP || type == T_SHAKER;
   std::vector<double> hz;
   if(!noisy) hz = tones(d, metal ? 8 : drum ? 4 : 5, metal ? 16000 : 6000, metal ? 5.0 : 4.0);
   for(int f = 0; f < DM_FRAMES; f++) m.bend[f] = 64;
   double fall[DM_FRAMES]; for(int f = 0; f < DM_FRAMES; f++) fall[f] = 1;
   if(drum && !hz.empty())
   {
      double low = hz[0]; for(double h : hz) if(h < low && h > 30) low = h;
      pitchFall(d, low, fall);
      for(int f = 0; f < DM_FRAMES; f++) m.bend[f] = (uint8_t)std::max(20.0, std::min(255.0, fall[f] * 64 + 0.5));
   }
   // the loudness of each tone over time: multiply by the tone's own (falling) frequency and average
   for(size_t p = 0; p < DM_PARTIALS; p++) for(int f = 0; f < DM_FRAMES; f++) m.tone[p][f] = -100;
   for(size_t p = 0; p < hz.size(); p++)
   {
      m.hz[p] = (uint16_t)(hz[p] + 0.5);
      std::vector<double> ph(d.size()); double a = 0; const double *fp = fall;
      for(size_t n = 0; n < d.size(); n++)
      {
         const double t = (double)n / SR; double b = fp[0];
         for(int f = 1; f < DM_FRAMES; f++) { if(t <= frameTime(f - 1)) break; const double x = std::min(1.0, (t - frameTime(f - 1)) / (frameTime(f) - frameTime(f - 1))); b = fp[f - 1] + x * (fp[f] - fp[f - 1]); }
         a += hz[p] * b / SR; ph[n] = 2 * M_PI * a;
      }
      for(int f = 0; f < DM_FRAMES; f++)
      {
         size_t lo, hi; frameEdges(f, lo, hi);
         const size_t need = (size_t)(SR * 2.0 / hz[p]);
         if(hi - lo < need) { const size_t mid = (lo + hi) / 2; lo = mid > need / 2 ? mid - need / 2 : 0; hi = lo + need; }
         if(lo >= d.size()) continue;
         double s = 0, c = 0, ww = 0;
         for(size_t n = lo; n < hi && n < d.size(); n++) { const double w = 0.5 - 0.5 * cos(2 * M_PI * (n - lo + 0.5) / (hi - lo)); s += w * d[n] * sin(ph[n]); c += w * d[n] * cos(ph[n]); ww += w; }
         if(ww > 0) m.tone[p][f] = toDb(2 * sqrt(s * s + c * c) / ww);
      }
   }
   // noise: whatever the tones do not account for, found by building it, measuring it again and correcting
   static double want[DM_BANDS][DM_FRAMES], have[DM_BANDS][DM_FRAMES], e[DM_BANDS][DM_FRAMES], toneOnly[DM_BANDS][DM_FRAMES];
   memset(want, 0, sizeof want);
   for(auto &h : hits) { bands(h, e); for(int b = 0; b < DM_BANDS; b++) for(int f = 0; f < DM_FRAMES; f++) want[b][f] += e[b][f] / hits.size(); }
   Shape flat = { 1, 1, 1, 1, 1 };
   for(int b = 0; b < DM_BANDS; b++) for(int f = 0; f < DM_FRAMES; f++) m.noise[b][f] = -100;
   std::vector<float> y; renderModel(m, flat, 1, SR, y); bands(y, toneOnly);
   double gain[DM_BANDS][DM_FRAMES];
   for(int b = 0; b < DM_BANDS; b++) for(int f = 0; f < DM_FRAMES; f++)
   {
      want[b][f] = std::max(0.0, want[b][f] - toneOnly[b][f]);
      gain[b][f] = want[b][f] > 1e-9 ? 2.0 * sqrt(want[b][f]) * sqrt(bandHz(9) / bandHz(b)) * 3.0 : 0.0;
   }
   for(int it = 0; it < 6; it++)
   {
      for(int b = 0; b < DM_BANDS; b++) for(int f = 0; f < DM_FRAMES; f++) m.noise[b][f] = toDb(gain[b][f]);
      Model only = m; memset(only.hz, 0, sizeof only.hz);
      renderModel(only, flat, 7u + it, SR, y); bands(y, have);
      for(int b = 0; b < DM_BANDS; b++) for(int f = 0; f < DM_FRAMES; f++)
         if(gain[b][f] > 0 && have[b][f] > 1e-12) gain[b][f] *= std::max(0.25, std::min(4.0, pow(want[b][f] / have[b][f], 0.45)));
   }
   return m;
}

// which recorded hit is which drum (numbers as tools/cut_hits.py writes them); "other" is the second voice of the VOICE button, -1 if none
struct Pick { int style, type; const char *folder; int hit, other; };
int main(int argc, char **argv)
{
   if(argc < 3) { printf("measure_drums <folder of cut hits> <output.h>\n"); return 2; }
   const std::string root = argv[1];
   static const Pick P[] = {
      { ST_808, T_KICK, "808", 2, 4 }, { ST_808, T_SNARE, "808", 8, 10 }, { ST_808, T_TOM, "808", 14, 12 }, { ST_808, T_CONGA, "808", 32, 30 },
      { ST_808, T_RIM, "808", 18, 36 }, { ST_808, T_CLAP, "808", 20, -1 }, { ST_808, T_SHAKER, "808", 38, -1 }, { ST_808, T_COWBELL, "808", 22, -1 },
      { ST_808, T_CYMBAL, "808", 24, -1 }, { ST_808, DM_OPEN_HAT, "808", 26, -1 }, { ST_808, T_HAT, "808", 28, -1 },
      { ST_909, T_KICK, "909", 2, 4 }, { ST_909, T_SNARE, "909", 8, 10 }, { ST_909, T_TOM, "909", 22, 20 }, { ST_909, T_RIM, "909", 40, -1 },
      { ST_909, T_CLAP, "909", 26, -1 }, { ST_909, T_HAT, "909", 28, -1 }, { ST_909, DM_OPEN_HAT, "909", 30, -1 }, { ST_909, T_CYMBAL, "909", 32, 38 },
      { ST_606, T_KICK, "606", 0, -1 }, { ST_606, T_SNARE, "606", 2, -1 }, { ST_606, T_TOM, "606", 6, 4 }, { ST_606, T_HAT, "606", 10, -1 },
      { ST_606, DM_OPEN_HAT, "606", 12, -1 }, { ST_606, T_CYMBAL, "606", 8, -1 },
      { ST_DMX, T_KICK, "dmx", 2, 0 }, { ST_DMX, T_SNARE, "dmx", 6, 8 }, { ST_DMX, T_HAT, "dmx", 12, -1 }, { ST_DMX, DM_OPEN_HAT, "dmx", 14, -1 },
      { ST_DMX, T_TOM, "dmx", 24, 22 }, { ST_DMX, T_CYMBAL, "dmx", 32, 28 }, { ST_DMX, T_RIM, "dmx", 34, -1 }, { ST_DMX, T_SHAKER, "dmx", 40, -1 },
      { ST_DMX, T_CLAP, "dmx", 44, -1 },
      { ST_LINN, T_KICK, "linn", 0, -1 }, { ST_LINN, T_SNARE, "linn", 2, -1 }, { ST_LINN, T_HAT, "linn", 6, -1 }, { ST_LINN, DM_OPEN_HAT, "linn", 4, -1 },
      { ST_LINN, T_TOM, "linn", 8, -1 }, { ST_LINN, T_CONGA, "linn", 16, -1 }, { ST_LINN, T_CLAP, "linn", 12, -1 }, { ST_LINN, T_COWBELL, "linn", 14, -1 },
      { ST_LINN, T_SHAKER, "linn", 20, -1 }, { ST_LINN, T_CYMBAL, "linn", 22, 24 },
   };
   std::vector<Model> all;
   for(const Pick &p : P)
      for(int v = 0; v < 2; v++)
      {
         const int n = v ? p.other : p.hit;
         if(n < 0) continue;
         std::vector<std::vector<float>> group;
         for(int twin = 0; twin < 2; twin++)                   // every sound was recorded twice
         {
            char name[32]; snprintf(name, sizeof name, "%02d.wav", n + twin);
            std::vector<float> d; if(readWav(root + "/" + p.folder + "/" + name, d)) group.push_back(d);
         }
         if(group.empty()) { printf("missing %s hit %d\n", p.folder, n); return 1; }
         Model m = measure(group, p.type); m.style = (uint8_t)p.style; m.type = (uint8_t)p.type; m.variant = (uint8_t)v; all.push_back(m);
      }
   FILE *o = fopen(argv[2], "w"); if(!o) return 1;
   fprintf(o, "// Written by tools/measure_drums.cpp: pitches and loudness figures of drum-machine hits. Not audio.\nstatic const Model MODELS[] = {\n");
   for(const Model &m : all)
   {
      fprintf(o, "{%d,%d,%d,%d,{", m.style, m.type, m.variant, m.ms10);
      for(int p = 0; p < DM_PARTIALS; p++) fprintf(o, "%d,", m.hz[p]);
      fprintf(o, "},{"); for(int p = 0; p < DM_PARTIALS; p++) { fprintf(o, "{"); for(int f = 0; f < DM_FRAMES; f++) fprintf(o, "%d,", m.tone[p][f]); fprintf(o, "},"); }
      fprintf(o, "},{"); for(int f = 0; f < DM_FRAMES; f++) fprintf(o, "%d,", m.bend[f]);
      fprintf(o, "},{"); for(int b = 0; b < DM_BANDS; b++) { fprintf(o, "{"); for(int f = 0; f < DM_FRAMES; f++) fprintf(o, "%d,", m.noise[b][f]); fprintf(o, "},"); }
      fprintf(o, "}},\n");
   }
   fprintf(o, "};\n"); fclose(o);
   printf("%zu voices written\n", all.size());
}
