// read-only Studio 440 disk lister (prototype)
#include "../src/floppyimage.h"
#include <stdio.h>
#include <string.h>
static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
int main(int argc, char **argv)
{
   std::vector<uint8_t> img; int sides = 0, bad = 0; std::string err;
   if(!Floppy::readImage(argv[1], img, sides, bad, err)) { printf("cannot read: %s\n", err.c_str()); return 1; }
   const uint8_t *id = &img[Floppy::secOffset(0, 0, sides, 5)];
   if(memcmp(id, "(C)SEQUENTIAL-19860440", 22)) { printf("not a 440 disk\n"); return 1; }
   int rev = be16(id + 22), type = be16(id + 24);
   char nm[9]; memcpy(nm, id + 58, 8); nm[8] = 0; for(int i = 0; i < 8; i++) if(nm[i] < 32 || nm[i] > 126) nm[i] = '.';
   printf("sides %d  rev %d  type %s  disk name '%s'  bad sectors %d\n", sides, rev, type == 0 ? "SOUNDS" : (type == 1 ? "SEQUENCES" : (type == 2 ? "PROGRAMS" : "uncommitted")), nm, bad);
   if(type != 0) return 0;
   static const int T[7] = { 0, 0, 0, 0, 0, 1, 1 }, S[7] = { 3, 4, 0, 1, 2, 4, 0 };
   static const char *rates[3] = { "15.6k", "31.25k", "41.7k" };
   for(int s = 0; s < 32; s++)
   {
      int g = s / 5, k = s % 5; const uint8_t *b = &img[Floppy::secOffset(T[g], 0, sides, S[g])] + k * 192;
      int status = b[24]; if(!(status & 0x40) && !(status & 0x80)) { continue; }
      char name[9]; memcpy(name, b, 8); name[8] = 0; for(int i = 0; i < 8; i++) if(name[i] < 32 || name[i] > 126) name[i] = '.';
      uint32_t begin = be32(b + 8), fin = be32(b + 12); int rate = b[18];
      const uint8_t *s0 = b + 0x2C, *s1 = b + 0x2C + 0x4A;
      printf("%2d '%s' status %02x  rate %s  root %d  begin %6u finish %6u  A:start %6u end %6u loop %6u..%6u type %02x | B:start %6u end %6u\n",
             s + 1, name, status, rate < 3 ? rates[rate] : "?", b[21], begin, fin, be32(s0), be32(s0 + 4), be32(s0 + 8), be32(s0 + 12), s0[18], be32(s1), be32(s1 + 4));
   }
   return 0;
}
