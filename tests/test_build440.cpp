// builds a disk from a base disk plus kit sounds (taken from another disk, edited), reloads it and compares audio + parameters
#include "../src/disk440.h"
#include <stdio.h>
int main(int argc, char **argv)
{
   Disk440::Disk base, src, out; std::string err;
   if(!Disk440::load(argv[1], base, err) || !Disk440::load(argv[2], src, err)) { printf("load: %s\n", err.c_str()); return 1; }
   Disk440::Sound kit[32];
   int n = 0;
   for(auto &s : src.sound) if(s.present && n < 32 && s.words.size() < 20000)
   {
      Disk440::Sound k; Disk440::initDefaults(k, s.name, s.rate); k.words = s.words; k.present = true;
      k.a.end = k.b.end = (uint32_t)k.words.size() - 1; k.a.loopEnd = k.b.loopEnd = k.a.end;
      k.a.raw[32] = k.b.raw[32] = 20 + n % 10; k.a.raw[44] = 40; k.b.raw[44] = 41;     // a level, a filter-envelope velocity amount (should set a velocity bit)
      kit[n++] = k;
   }
   if(!Disk440::buildDisk(base, kit, argv[3], err)) { printf("build: %s\n", err.c_str()); return 1; }
   if(!Disk440::load(argv[3], out, err)) { printf("reload: %s\n", err.c_str()); return 1; }
   int bad = 0, seen = 0;
   for(int i = 0; i < n; i++)
   {
      const Disk440::Sound &o = out.sound[i];
      bool same = o.present && o.words == kit[i].words && o.name == kit[i].name && o.a.raw[32] == kit[i].a.raw[32] && o.rootKey == 0x27;
      unsigned vl = (o.a.raw[16] << 8) | o.a.raw[17];
      printf("%2d %-8s words %zu audio%s level %d velList %04x begin %u\n", i + 1, o.name.c_str(), o.words.size(), same ? " OK" : " DIFFERENT", o.a.raw[32], vl, o.begin);
      seen++; if(!same) bad++;
   }
   for(int i = n; i < 32; i++) if(out.sound[i].present) { printf("slot %d should be empty\n", i + 1); bad++; }
   printf("%d sounds, %d problems\n", seen, bad);
   return bad != 0;
}
