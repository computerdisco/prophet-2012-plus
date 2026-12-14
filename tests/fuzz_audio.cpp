// Robustness test of the WAV/AIFF reader with damaged files: fuzz_audio seed.wav [...]. Build with the sanitizers and wx base.
#include "audiofile.h"
#include <cstdio>
#include <cstdlib>
static unsigned rnd() { static unsigned s = 999; s = s * 1664525u + 1013904223u; return s >> 8; }
int main(int argc, char **argv)
{
   long done = 0;
   for(int a = 1; a < argc; a++)
   {
      std::vector<uint8_t> seed; FILE *f = fopen(argv[a], "rb"); if(!f) continue; int c; while((c = fgetc(f)) != EOF) seed.push_back((uint8_t)c); fclose(f);
      for(int r = 0; r < 3000; r++)
      {
         std::vector<uint8_t> m = seed;
         if(r % 4 == 0) m.resize(rnd() % (m.size() + 1));
         else for(int i = 0, k = 1 + rnd() % 12; i < k && !m.empty(); i++) m[rnd() % (m.size() < 80 ? m.size() : 80)] = (rnd() & 1) ? (uint8_t)rnd() : 0xFF;   // the headers
         const char *ext = (r % 5 == 0) ? "aif" : "wav";
         if(r % 5 == 0 && m.size() > 12) { memcpy(&m[0], "FORM", 4); memcpy(&m[8], (r % 2) ? "AIFF" : "AIFC", 4); memcpy(&m[12], "COMM", 4); if(m.size() > 60) memcpy(&m[38], "SSND", 4); }
         char path[64]; snprintf(path, sizeof path, "/tmp/fuzz_audio.%s", ext);
         f = fopen(path, "wb"); if(!m.empty()) fwrite(&m[0], 1, m.size(), f); fclose(f);
         std::vector<uint16_t> w; unsigned rate = 0; wxString why; AudioFile::read(wxString::FromUTF8(path), w, rate, why); done++;
      }
   }
   printf("%ld damaged audio files read without a fault\n", done);
}
