// Standalone test: decode a P2000 disk, dump params + sample memory (as 16-bit signed LE for comparison) and re-encode.
#include "../src/floppyimage.h"
#include "../src/p2000disk.h"
#include <stdio.h>
#include <string.h>
int main(int argc, char **argv)
{
   std::vector<uint8_t> img; int sides = 0, bad = 0; std::string err;
   if(!Floppy::readImage(argv[1], img, sides, bad, err)) { printf("read: %s\n", err.c_str()); return 1; }
   P2000Disk::Disk d;
   if(!P2000Disk::fromImage(img, sides, d, err)) { printf("decode: %s\n", err.c_str()); return 2; }
   printf("memsides=%d ver=%02x words=%zu\n", d.sides, d.version, d.mem.size());
   for(int i = 0; i < 16; i++)
      printf("sound %2d: beg=%06x start=%06x end=%06x fin=%06x samstat=%02x\n", i + 1,
             P2000Disk::getAddr(d.sound[i], P2000Disk::SBEG), P2000Disk::getAddr(d.sound[i], P2000Disk::START),
             P2000Disk::getAddr(d.sound[i], P2000Disk::SEND), P2000Disk::getAddr(d.sound[i], P2000Disk::SFIN), d.sound[i][P2000Disk::SAMSTAT]);
   if(argc > 2) { FILE *f = fopen(argv[2], "wb"); for(size_t i = 0; i < d.mem.size(); i++) { int16_t v = (int16_t)(d.mem[i] << 4); fwrite(&v, 2, 1, f); } fclose(f); }
   std::vector<uint8_t> img2;
   if(!P2000Disk::toImage(d, sides, img2, err)) { printf("encode: %s\n", err.c_str()); return 3; }
   P2000Disk::Disk d2;
   if(!P2000Disk::fromImage(img2, sides, d2, err)) { printf("re-decode: %s\n", err.c_str()); return 4; }
   bool same = d.mem == d2.mem && !memcmp(d.sound, d2.sound, sizeof(d.sound)) && !memcmp(d.preset, d2.preset, sizeof(d.preset)) && !memcmp(d.map, d2.map, sizeof(d.map)) && d.sides == d2.sides;
   printf("re-encode round trip: %s\n", same ? "OK" : "MISMATCH");
   return same ? 0 : 5;
}
