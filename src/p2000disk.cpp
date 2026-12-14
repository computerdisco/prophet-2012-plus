#include "p2000disk.h"
#include "floppyimage.h"
#include <string.h>

namespace P2000Disk
{

using namespace Floppy;

void Disk::memset_all()
{
   memset(sound, 0, sizeof(sound));
   memset(preset, 0, sizeof(preset));
   memset(map, 0, sizeof(map));
}

uint32_t getAddr(const uint8_t *s, int off)
{
   return ((uint32_t)s[off] << 16) | ((uint32_t)s[off + 1] << 8) | s[off + 2];
}

void setAddr(uint8_t *s, int off, uint32_t v)
{
   s[off] = (uint8_t)(v >> 16);
   s[off + 1] = (uint8_t)(v >> 8);
   s[off + 2] = (uint8_t)v;
}

static const char COPYRIGHT[] = "(C)SEQUENTIAL1985";   // 17 chars
static const int ID_SIZE = 0x1d;
static const int PRESET_A = 0x0000, MAP_A = 0x011a;

// chunk geometry: 128K samples need 193 sectors -> 39 tracks per chunk
static const int CHUNK_SECTORS = (CHUNK_SAMPLES + SAMPLES_PER_SECTOR - 1) / SAMPLES_PER_SECTOR;
static const int CHUNK_TRACKS = (CHUNK_SECTORS + 4) / 5;

struct ChunkLoc { int track, side; };

// chunk order in sample memory: half A (side 0, side 1), half B (side 0, side 1); chunks on missing sides are skipped
static int chunkLocs(int sides, ChunkLoc *loc)
{
   int n = 0;
   const ChunkLoc all[4] = { {1, 0}, {1, 1}, {1 + CHUNK_TRACKS, 0}, {1 + CHUNK_TRACKS, 1} };
   for(int j = 0; j < 4; j++)
      if(all[j].side < sides)
         loc[n++] = all[j];
   return n;
}

// translate sector index within a sample track (cyclic shift by relative track number)
static int sampSector(int reltrack, int s) { return (reltrack + s) % 5; }

bool isP2000(const std::vector<uint8_t> &img, int imgsides, std::string &what)
{
   const uint8_t *id = &img[secOffset(0, 0, imgsides, 5)];
   if(memcmp(id, COPYRIGHT, 17) == 0 && memcmp(id + 0x11, "2000", 4) == 0)
      return true;
   bool allzero = true;
   for(int i = 0; i < ID_SIZE; i++) if(id[i]) allzero = false;
   if(allzero)
      what = "blank / unformatted Prophet disk (no floppy ID)";
   else if(memcmp(id, "(C)SEQUENTIAL-198", 17) == 0)
      what = "a Sequential Studio 440 disk (different format, not supported yet)";
   else
      what = "not a Prophet 2000/2002 disk (unknown floppy ID)";
   return false;
}

bool fromImage(const std::vector<uint8_t> &img, int imgsides, Disk &d, std::string &err)
{
   if(img.size() != imageSize(imgsides))
   {
      err = "bad image size";
      return false;
   }
   std::string what;
   if(!isP2000(img, imgsides, what))
   {
      err = what;
      return false;
   }
   const uint8_t *id = &img[secOffset(0, 0, imgsides, 5)];
   d = Disk();
   d.sides = id[0x15] + 1;
   if(d.sides > imgsides || d.sides > 2) d.sides = imgsides;   // never trust the ID beyond the container
   d.version = id[0x16];

   for(int half = 0; half < 2; half++)
   {
      const uint8_t *s0 = &img[secOffset(0, 0, imgsides, half)];
      for(int i = 0; i < 8; i++)
         memcpy(d.sound[half * 8 + i], s0 + i * SOUND_SIZE, SOUND_SIZE);
      const uint8_t *s2 = &img[secOffset(0, 0, imgsides, 2 + half)];
      for(int i = 0; i < 6; i++)
         memcpy(d.preset[half * 6 + i], s2 + PRESET_A + i * PRESET_SIZE, PRESET_SIZE);
      for(int i = 0; i < 8; i++)
         memcpy(d.map[half * 8 + i], s2 + MAP_A + i * MAP_SIZE, MAP_SIZE);
   }

   ChunkLoc loc[4];
   int nchunks = chunkLocs(d.sides, loc);
   d.mem.assign(d.memWords(), 0);
   size_t wp = 0;
   for(int j = 0; j < nchunks; j++)
   {
      int count = 0;
      for(int n = 0; n < CHUNK_TRACKS && count < CHUNK_SAMPLES; n++)
         for(int m = 0; m < 5 && count < CHUNK_SAMPLES; m++)
         {
            const uint8_t *p = &img[secOffset(loc[j].track + n, loc[j].side, imgsides, sampSector(n, m))];
            for(int i = 0; i < SAMPLES_PER_SECTOR && count < CHUNK_SAMPLES; i += 2, p += 3)
            {
               int s0 = ((p[1] & 0x0f) << 8) | p[0];
               int s1 = ((p[1] >> 4) << 8) | p[2];
               d.mem[wp++] = (int16_t)(s0 >= 0x800 ? s0 - 0x1000 : s0);
               d.mem[wp++] = (int16_t)(s1 >= 0x800 ? s1 - 0x1000 : s1);
               count += 2;
            }
         }
   }
   return true;
}

bool toImage(const Disk &d, int imgsides, std::vector<uint8_t> &img, std::string &err)
{
   if(imgsides < d.sides || (imgsides != 1 && imgsides != 2))
   {
      err = "image has fewer sides than the sample memory needs";
      return false;
   }
   if(d.mem.size() != d.memWords())
   {
      err = "internal: sample memory size mismatch";
      return false;
   }
   img.assign(imageSize(imgsides), 0);

   uint8_t *id = &img[secOffset(0, 0, imgsides, 5)];
   memcpy(id, COPYRIGHT, 17);
   memcpy(id + 0x11, "2000", 4);
   id[0x15] = (uint8_t)(d.sides - 1);
   id[0x16] = d.version;
   id[0x1a] = 0;
   id[0x1b] = 0xfb;   // sample memory status "used" for both halves
   id[0x1c] = 0xfb;

   for(int half = 0; half < 2; half++)
   {
      uint8_t *s0 = &img[secOffset(0, 0, imgsides, half)];
      for(int i = 0; i < 8; i++)
         memcpy(s0 + i * SOUND_SIZE, d.sound[half * 8 + i], SOUND_SIZE);
      uint8_t *s2 = &img[secOffset(0, 0, imgsides, 2 + half)];
      for(int i = 0; i < 6; i++)
         memcpy(s2 + PRESET_A + i * PRESET_SIZE, d.preset[half * 6 + i], PRESET_SIZE);
      for(int i = 0; i < 8; i++)
         memcpy(s2 + MAP_A + i * MAP_SIZE, d.map[half * 8 + i], MAP_SIZE);
   }

   ChunkLoc loc[4];
   int nchunks = chunkLocs(d.sides, loc);
   size_t rp = 0;
   for(int j = 0; j < nchunks; j++)
   {
      int count = 0;
      for(int n = 0; n < CHUNK_TRACKS && count < CHUNK_SAMPLES; n++)
         for(int m = 0; m < 5 && count < CHUNK_SAMPLES; m++)
         {
            uint8_t *p = &img[secOffset(loc[j].track + n, loc[j].side, imgsides, sampSector(n, m))];
            for(int i = 0; i < SAMPLES_PER_SECTOR && count < CHUNK_SAMPLES; i += 2, p += 3)
            {
               int s0 = d.mem[rp++] & 0xfff;
               int s1 = d.mem[rp++] & 0xfff;
               p[0] = (uint8_t)(s0 & 0xff);
               p[1] = (uint8_t)(((s1 >> 8) << 4) | (s0 >> 8));
               p[2] = (uint8_t)(s1 & 0xff);
               count += 2;
            }
         }
   }
   return true;
}

}
