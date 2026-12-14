// read-only: extract the samples of a Studio 440 sound disk to WAV (prototype)
#include "../src/floppyimage.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static void wav(const char *path, const std::vector<int16_t> &d, int rate)
{
   FILE *f = fopen(path, "wb"); uint32_t n = (uint32_t)d.size() * 2;
   auto w32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
   fwrite("RIFF", 1, 4, f); w32(36 + n); fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(1); w32(rate); w32(rate * 2); w16(2); w16(16); fwrite("data", 1, 4, f); w32(n);
   fwrite(d.data(), 2, d.size(), f); fclose(f);
}
int main(int argc, char **argv)
{
   std::vector<uint8_t> img; int sides = 0, bad = 0; std::string err;
   if(!Floppy::readImage(argv[1], img, sides, bad, err)) { printf("cannot read: %s\n", err.c_str()); return 1; }
   const uint8_t *id = &img[Floppy::secOffset(0, 0, sides, 5)];
   if(memcmp(id, "(C)SEQUENTIAL-19860440", 22) || be16(id + 24) != 0) { printf("not a 440 sound disk\n"); return 1; }
   int rev = be16(id + 22);
   // sample memory: up to 4 subfiles of 128K words
   std::vector<int16_t> mem; mem.assign((size_t)sides * 2 * 131072, 0);
   struct Sub { int side, track; } subs[4] = { { 0, 2 }, { 0, 41 }, { 1, rev == 0 ? 2 : 0 }, { 1, rev == 0 ? 41 : 39 } };
   int nsub = sides * 2;
   for(int s = 0; s < nsub; s++)
   {
      size_t wp = (size_t)s * 131072; int words = 0;
      for(int r = 0; r <= 192 && words < 131072; r++)
      {
         int n = r / 5, m = r % 5, sec = (n + m) % 5;
         const uint8_t *p = &img[Floppy::secOffset(subs[s].track + n, subs[s].side, sides, sec)];
         int cnt = r == 192 ? 128 : 682;
         for(int i = 0; i < cnt; i += 2, p += 3)
         {
            int a = ((p[1] & 0x0f) << 8) | p[0], b = ((p[1] >> 4) << 8) | p[2];
            mem[wp++] = (int16_t)(a >= 0x800 ? a - 0x1000 : a); mem[wp++] = (int16_t)(b >= 0x800 ? b - 0x1000 : b); words += 2;
         }
      }
   }
   static const int T[7] = { 0, 0, 0, 0, 0, 1, 1 }, S[7] = { 3, 4, 0, 1, 2, 4, 0 }; static const int RATE[3] = { 15625, 31250, 41667 };
   for(int s = 0; s < 32; s++)
   {
      int g = s / 5, k = s % 5; const uint8_t *b = &img[Floppy::secOffset(T[g], 0, sides, S[g])] + k * 192;
      if(!(b[24] & 0xC0)) continue;
      uint32_t begin = be32(b + 8), fin = be32(b + 12); int rate = b[18] < 3 ? b[18] : 1;
      if(fin < begin || fin >= mem.size()) continue;
      std::vector<int16_t> d; int peak = 0; for(uint32_t i = begin; i <= fin; i++) { int v = mem[i]; d.push_back((int16_t)(v * 16)); if(abs(v) > peak) peak = abs(v); }
      char name[9]; memcpy(name, b, 8); name[8] = 0; for(int i = 0; i < 8; i++) if(name[i] < 33 || name[i] > 126) name[i] = '_';
      char path[256]; snprintf(path, sizeof path, "%s/%02d_%s.wav", argv[2], s + 1, name); wav(path, d, RATE[rate]);
      // coarse energy envelope in 12 slices
      printf("%2d %-8s %6zu words peak %4d of 2047 |", s + 1, name, d.size(), peak);
      for(int sl = 0; sl < 12; sl++) { size_t a0 = d.size() * sl / 12, a1 = d.size() * (sl + 1) / 12; double e = 0; for(size_t i = a0; i < a1; i++) e += (double)d[i] * d[i]; e = a1 > a0 ? sqrt(e / (a1 - a0)) / 16.0 : 0; printf(" %4.0f", e); }
      printf("\n");
   }
   return 0;
}
