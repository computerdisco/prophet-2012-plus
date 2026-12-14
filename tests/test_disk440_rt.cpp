// round trip: load a 440 disk, save it unchanged, load the copy: sample and parameter data must be identical; then edit one value and check only it changes
#include "../src/disk440.h"
#include "../src/floppyimage.h"
#include <stdio.h>
int main(int argc, char **argv)
{
   Disk440::Disk a, b, c; std::string err;
   if(!Disk440::load(argv[1], a, err)) { printf("load: %s\n", err.c_str()); return 1; }
   if(!Disk440::save(a, argv[2], err)) { printf("save: %s\n", err.c_str()); return 1; }
   if(!Disk440::load(argv[2], b, err)) { printf("reload: %s\n", err.c_str()); return 1; }
   printf("unchanged raw image identical: %s\n", a.img == b.img ? "YES" : "NO");
   int diff = 0; for(size_t i = 0; i < a.img.size() && i < b.img.size(); i++) if(a.img[i] != b.img[i]) diff++;
   printf("  differing bytes %d of %zu\n", diff, a.img.size());
   int slot = 0; for(int i = 0; i < 32; i++) if(a.sound[i].present) { slot = i; break; }
   Disk440::Disk e = a; Disk440::setParam(e.sound[slot], 0, 3, 77); e.sound[slot].name = "EDITED";
   Disk440::save(e, std::string(argv[2]) + ".edit.hfe", err);
   Disk440::load(std::string(argv[2]) + ".edit.hfe", c, err);
   printf("edited slot %d: level %d (was %d) name '%s' | set B level %d (untouched)\n", slot + 1, Disk440::getParam(c.sound[slot], 0, 3), Disk440::getParam(a.sound[slot], 0, 3), c.sound[slot].name.c_str(), Disk440::getParam(c.sound[slot], 1, 3));
   bool audioSame = true; for(int i = 0; i < 32; i++) if(a.sound[i].words != c.sound[i].words) audioSame = false;
   printf("audio identical after edit: %s\n", audioSame ? "YES" : "NO");
   diff = 0; for(size_t i = 0; i < a.img.size(); i++) if(a.img[i] != c.img[i]) diff++;
   printf("bytes changed by the edit: %d\n", diff);
   return 0;
}
