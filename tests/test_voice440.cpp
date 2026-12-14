// renders a sound of a 440 disk the way the 440 voice simulator would, writes WAVs and prints a few numbers
#include "../src/voice440.h"
#include <stdio.h>
#include <math.h>
static void wav(const char *p, const std::vector<uint16_t> &w, unsigned r)
{
   FILE *f = fopen(p, "wb"); uint32_t n = (uint32_t)w.size() * 2, v;
   fwrite("RIFF", 1, 4, f); v = 36 + n; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); v = 16; fwrite(&v, 4, 1, f); uint16_t s = 1; fwrite(&s, 2, 1, f); fwrite(&s, 2, 1, f);
   v = r; fwrite(&v, 4, 1, f); v = r * 2; fwrite(&v, 4, 1, f); s = 2; fwrite(&s, 2, 1, f); s = 16; fwrite(&s, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&n, 4, 1, f);
   for(uint16_t x : w) { int16_t y = (int16_t)(((int)x - 2048) * 16); fwrite(&y, 2, 1, f); } fclose(f);
}
int main(int argc, char **argv)
{
   Disk440::Disk d; std::string err; if(!Disk440::load(argv[1], d, err)) { printf("%s\n", err.c_str()); return 1; }
   int slot = atoi(argv[2]) - 1; Disk440::Sound &s = d.sound[slot];
   printf("sound %s: %zu words %u Hz root %d\n", s.name.c_str(), s.words.size(), s.hz, s.rootKey);
   Voice440::Options o; o.gateSeconds = 0.8;
   auto a = Voice440::render(s.words, s.hz, s, o); wav("/tmp/v_root.wav", a, 44100);
   o.key = s.rootKey + 12; auto b = Voice440::render(s.words, s.hz, s, o); wav("/tmp/v_oct.wav", b, 44100);
   o.rawSample = true; o.key = -1; auto c = Voice440::render(s.words, s.hz, s, o); wav("/tmp/v_raw.wav", c, 44100);
   auto pk = [](const std::vector<uint16_t> &w) { int m = 0; for(uint16_t x : w) m = std::max(m, abs((int)x - 2048)); return m; };
   printf("root: %zu samples peak %d | octave up: %zu peak %d | raw: %zu peak %d\n", a.size(), pk(a), b.size(), pk(b), c.size(), pk(c));
   return 0;
}
