// SoundFont reader: lists the samples of a .sf2 file, then (with "fuzz") reads thousands of damaged copies of it.
#include "types.h"
#include <list>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace std;
#include "soundfontsample.h"
#include "soundfont.h"
static unsigned rnd() { static unsigned s = 4321; s = s * 1664525u + 1013904223u; return s >> 8; }
int main(int argc, char **argv)
{
   { SoundFont sf; printf("load %d, %zu samples:", (int)sf.load(argv[1]), sf.getSampleList().size());
     for(const SoundFontSample &x : sf.getSampleList()) { unsigned long sum = 0; for(uint32_t i = 0; i < x.getLength(); i++) sum = sum * 31 + x.getSampleData()[i];
        printf("  [%s len %u loop %u-%u rate %u key %d sum %lu]", (const char *)x.getName(), x.getLength(), x.getLoopStart(), x.getLoopEnd(), x.getSampleRate(), (int)x.getRootKey(), sum % 100000); }
     printf("\n"); }
   if(argc > 2)
   {
      vector<uint8_t> seed; FILE *f = fopen(argv[1], "rb"); int c; while((c = fgetc(f)) != EOF) seed.push_back((uint8_t)c); fclose(f);
      for(int r = 0; r < 4000; r++)
      {
         vector<uint8_t> m = seed;
         if(r % 4 == 0) m.resize(rnd() % (m.size() + 1));
         else for(int i = 0, k = 1 + rnd() % 10; i < k; i++) { size_t at = (rnd() & 1) ? rnd() % m.size() : m.size() - 1 - rnd() % 200; m[at] = (rnd() & 1) ? (uint8_t)rnd() : 0xFF; }
         f = fopen("/tmp/fuzz.sf2", "wb"); if(!m.empty()) fwrite(&m[0], 1, m.size(), f); fclose(f);
         SoundFont sf; sf.load("/tmp/fuzz.sf2");
      }
      printf("4000 damaged SoundFonts read without a fault\n");
   }
}
