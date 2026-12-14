#include "types.h"
#include <wx/wx.h>
#include <math.h>
#include <vector>
#include <complex>
#include <algorithm>
#include "scan.h"

namespace Scan
{
   bool detectPitch(const uint16_t *d, uint32_t words, unsigned rate, int &note, int &cents, double &hz, wxString &why)
   {
      if(!d || words < 2048 || !rate) { why = wxT("Nothing to analyse yet."); return false; }
      const int N = (int)std::min<uint32_t>(8192, words / 2);
      const uint32_t start = std::min(words - N - 1, words / 4);
      std::vector<double> v(N); double mean = 0;
      for(int i = 0; i < N; i++) { v[i] = (double)d[start + i]; mean += v[i]; }
      mean /= N; for(auto &x : v) x -= mean;
      const int lagMin = std::max(8, (int)(rate / 2500)), lagMax = std::min(N / 2, (int)(rate / 28));
      std::vector<double> ac(lagMax + 2, 0.0); double e0 = 0; for(int i = 0; i < N; i++) e0 += v[i] * v[i];
      if(e0 < 1.0) { why = wxT("The sample is silent."); return false; }
      for(int lag = lagMin - 1; lag <= lagMax + 1; lag++) { double s = 0; for(int i = 0; i + lag < N; i++) s += v[i] * v[i + lag]; ac[lag] = s / e0; }
      double best = 0; int bl = -1;
      for(int lag = lagMin; lag <= lagMax; lag++) if(ac[lag] > best && ac[lag] >= ac[lag - 1] && ac[lag] >= ac[lag + 1]) { best = ac[lag]; bl = lag; }
      if(bl < 0 || best < 0.3) { why = wxT("No clear pitch found (noise or drums?)."); return false; }
      for(int lag = lagMin; lag <= lagMax; lag++)        // prefer the shortest strong period: avoids picking a sub-octave
         if(ac[lag] > 0.9 * best && ac[lag] >= ac[lag - 1] && ac[lag] >= ac[lag + 1]) { bl = lag; break; }
      double y0 = ac[bl - 1], y1 = ac[bl], y2 = ac[bl + 1], den = (y0 - 2 * y1 + y2), off = den != 0 ? 0.5 * (y0 - y2) / den : 0;
      hz = rate / (bl + off);
      double midi = 69 + 12 * log2(hz / 440.0);
      note = (int)floor(midi + 0.5); cents = (int)floor((midi - note) * 100 + 0.5);
      return true;
   }

   static void fft(std::vector<std::complex<double>> &a)
   {
      const size_t n = a.size();
      for(size_t i = 1, j = 0; i < n; i++)
      {
         size_t bit = n >> 1;
         for(; j & bit; bit >>= 1) j ^= bit;
         j ^= bit;
         if(i < j) std::swap(a[i], a[j]);
      }
      for(size_t len = 2; len <= n; len <<= 1)
      {
         double ang = -2 * M_PI / (double)len;
         std::complex<double> wl(cos(ang), sin(ang));
         for(size_t i = 0; i < n; i += len)
         {
            std::complex<double> w(1);
            for(size_t k = 0; k < len / 2; k++)
            {
               std::complex<double> u = a[i + k], t = a[i + k + len / 2] * w;
               a[i + k] = u + t; a[i + k + len / 2] = u - t; w *= wl;
            }
         }
      }
   }

   double energyAbove(const uint16_t *d, uint32_t words, unsigned rate, double hz)
   {
      const int N = 2048;
      if(!d || words < (uint32_t)N * 2 || !rate) return -1;
      double above = 0, total = 0;
      const int windows = 12;
      for(int w = 0; w < windows; w++)
      {
         uint32_t start = (uint32_t)((double)(words - N) * w / (windows - 1));
         std::vector<std::complex<double>> a(N);
         double mean = 0; for(int i = 0; i < N; i++) mean += d[start + i]; mean /= N;
         for(int i = 0; i < N; i++) a[i] = ((double)d[start + i] - mean) * (0.5 - 0.5 * cos(2 * M_PI * i / (N - 1)));
         fft(a);
         for(int k = 1; k < N / 2; k++)
         {
            double p = std::norm(a[k]), f = (double)k * rate / N;
            total += p; if(f > hz) above += p;
         }
      }
      return total < 1.0 ? -1 : above / total;
   }

   int suggestRate(const uint16_t *d, uint32_t words, unsigned srcRate, wxString &reason)
   {
      static const unsigned rates[3] = { 15625, 31250, 41667 };
      const double THRESH = 0.003;                       // about -25 dB of the energy: inaudible once the rate is lower
      double a = energyAbove(d, words, srcRate, 7000.0);
      if(a < 0) { reason = wxEmptyString; return -1; }
      if(srcRate <= 15625 + 200 || a < THRESH) { reason = wxT("almost nothing above 7 kHz, so the lowest rate keeps the sound and uses the least memory"); return 0; }
      double b = energyAbove(d, words, srcRate, 14500.0);
      if(srcRate <= 31250 + 200 || (b >= 0 && b < THRESH)) { reason = wxT("there is content up to about 14 kHz, but little above it"); return 1; }
      reason = wxT("there is a lot of high-frequency content, so only the highest rate keeps it");
      (void)rates;
      return 2;
   }
}
