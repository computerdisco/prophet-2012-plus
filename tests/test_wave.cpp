// The sample loader used by the Load window: prints what it reads; with "fuzz", reads thousands of damaged copies.
#include "types.h"
#include <cstdio>
#include "wave.h"
#include "logger.h"
#include <cstdlib>
#include <cstring>
#include <vector>
static unsigned rnd() { static unsigned s = 77; s = s * 1664525u + 1013904223u; return s >> 8; }
int main(int argc, char **argv)
{
   Logger *log = NULL;
   bool fuzz = argc > 1 && !strcmp(argv[1], "fuzz");
   for(int a = fuzz ? 2 : 1; a < argc; a++)
   {
      if(!fuzz)
      {
         for(int m = 0; m < 3; m++)
         {
            Wave w(log); bool ok = w.load(argv[a], (Wave::channel_mode_te)m); unsigned long sum = 0;
            for(uint32_t i = 0; i < w.getSampleWords(); i++) sum = sum * 31 + w.getSampleData()[i];
            printf("%s ch%d ok=%d words=%u rate=%u loop=%d %u-%u sum=%lu\n", strrchr(argv[a], '/') + 1, m, ok, w.getSampleWords(), w.getSampleRate(), (int)w.getLoopMode(), w.getLoopStart(), w.getLoopEnd(), sum % 1000000);
         }
         continue;
      }
      std::vector<uint8_t> seed; FILE *f = fopen(argv[a], "rb"); int c; while((c = fgetc(f)) != EOF) seed.push_back((uint8_t)c); fclose(f);
      for(int r = 0; r < 2000; r++)
      {
         std::vector<uint8_t> m = seed;
         if(r % 4 == 0) m.resize(rnd() % (m.size() + 1));
         else for(int i = 0, k = 1 + rnd() % 10; i < k; i++) { size_t at = (rnd() & 1) ? rnd() % 60 : m.size() - 1 - rnd() % 68; m[at] = (rnd() & 1) ? (uint8_t)rnd() : 0xFF; }
         f = fopen("/tmp/fuzz_wave.wav", "wb"); if(!m.empty()) fwrite(&m[0], 1, m.size(), f); fclose(f);
         Wave w(log); w.load("/tmp/fuzz_wave.wav", (Wave::channel_mode_te)(r % 3));
      }
      printf("2000 damaged copies of %s read without a fault\n", strrchr(argv[a], '/') + 1);
   }
}
