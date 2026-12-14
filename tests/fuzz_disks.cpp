// Robustness test: feeds damaged disk images to every reader. Build with -fsanitize=address,undefined; any crash or memory fault is a bug.
//   fuzz_disks seed.hfe [more.hfe ...]
#include "floppyimage.h"
#include "disk440.h"
#include "seq440.h"
#include "p2000disk.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
static unsigned rnd() { static unsigned s = 12345; s = s * 1664525u + 1013904223u; return s >> 8; }
static void readAll(const std::string &path)
{
   std::vector<uint8_t> img; int sides = 0, bad = 0; std::string e, what;
   if(Floppy::readImage(path, img, sides, bad, e))
   {
      if(P2000Disk::isP2000(img, sides, what)) { P2000Disk::Disk d; P2000Disk::fromImage(img, sides, d, e); }
   }
   Disk440::Disk s; if(Disk440::load(path, s, e)) for(auto &x : s.sound) if(x.present) { Disk440::describe(x, 0); Disk440::describe(x, 1); }
   Seq440::Disk q; if(Seq440::load(path, q, e)) for(auto &x : q.seq) if(!x.empty) { Seq440::writeMidi(x, "/dev/null", e); Seq440::encode(x); }
}
static std::vector<uint8_t> slurp(const char *p) { std::vector<uint8_t> v; FILE *f = fopen(p, "rb"); if(!f) return v; int c; while((c = fgetc(f)) != EOF) v.push_back((uint8_t)c); fclose(f); return v; }
int main(int argc, char **argv)
{
   int rounds = getenv("ROUNDS") ? atoi(getenv("ROUNDS")) : 150; long done = 0;
   for(int a = 1; a < argc; a++)
   {
      std::vector<uint8_t> seed = slurp(argv[a]); if(seed.empty()) continue;
      // the image as raw sectors too, so that the logical formats get damaged directly and not only the flux encoding
      std::vector<uint8_t> raw; int sides = 0, bad = 0; std::string e; Floppy::readImage(argv[a], raw, sides, bad, e);
      for(int r = 0; r < rounds; r++)
      {
         bool useRaw = r % 3 != 0 && !raw.empty(); std::vector<uint8_t> m = useRaw ? raw : seed;
         switch(rnd() % 5)
         {
            case 0: m.resize(rnd() % (m.size() + 1)); break;                                           // cut short
            case 1: for(int i = 0; i < 2000; i++) m[rnd() % m.size()] = (uint8_t)rnd(); break;       // scattered damage
            case 2: { size_t at = rnd() % m.size(); for(size_t i = at; i < m.size() && i < at + 60000; i++) m[i] = (uint8_t)rnd(); } break;
            case 3: for(int i = 0; i < 4000; i++) m[rnd() % (m.size() < 40000 ? m.size() : 40000)] = (rnd() & 1) ? 0xFF : 0x00; break;   // headers, directories
            default: for(size_t i = 0; i < m.size(); i += 1 + rnd() % 97) m[i] ^= (uint8_t)rnd(); break;
         }
         if(useRaw && m.size() != raw.size() && rnd() % 2) m.resize(raw.size(), 0);
         std::string path = std::string("/tmp/fuzz_case") + (useRaw ? ".img" : ".hfe");
         FILE *f = fopen(path.c_str(), "wb"); if(!m.empty()) fwrite(m.data(), 1, m.size(), f); fclose(f);
         readAll(path); done++;
      }
      printf("seed %d ok\n", a); fflush(stdout);
   }
   printf("%ld damaged images read without a fault\n", done);
}
