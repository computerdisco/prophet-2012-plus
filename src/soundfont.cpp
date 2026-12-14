#include "types.h"
#include <list>
#include <vector>
using namespace std;
#include "soundfontsample.h"
#include "soundfont.h"
#include <stdio.h>
#include <string.h>

// SoundFont 2 reader. Every size and position comes from the file, so every one is checked against the file before it is used:
// a damaged or truncated .sf2 gives fewer samples (or none), never a crash.

static const size_t MAX_FILE = 512u * 1024 * 1024;         // far beyond anything the Prophet could use
static const uint32_t MAX_WORDS = 8u * 1000 * 1000;        // one sample

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

bool SoundFont::load(const char *filename)
{
   m_samples.clear();
   FILE *f = fopen(filename, "rb"); if(!f) return false;
   fseek(f, 0, SEEK_END); long total = ftell(f); fseek(f, 0, SEEK_SET);
   if(total < 12 || (size_t)total > MAX_FILE) { fclose(f); return false; }
   vector<uint8_t> b((size_t)total);
   size_t got = fread(&b[0], 1, b.size(), f); fclose(f); b.resize(got);
   if(b.size() < 12 || memcmp(&b[0], "RIFF", 4) != 0 || memcmp(&b[8], "sfbk", 4) != 0) return false;

   size_t smpl = 0, smplLen = 0, shdr = 0, shdrLen = 0;
   for(size_t pos = 12; pos + 8 <= b.size();)                                  // the top chunks: LIST INFO / sdta / pdta
   {
      size_t len = rd32(&b[pos + 4]), body = pos + 8, end = len > b.size() - body ? b.size() : body + len;
      if(!memcmp(&b[pos], "LIST", 4) && end - body >= 4)
         for(size_t p = body + 4; p + 8 <= end;)                               // what is inside the list
         {
            size_t n = rd32(&b[p + 4]), d = p + 8, avail = n > end - d ? end - d : n;
            if(!memcmp(&b[p], "smpl", 4)) { smpl = d; smplLen = avail; }
            else if(!memcmp(&b[p], "shdr", 4)) { shdr = d; shdrLen = avail; }
            if(n >= end - d) break;
            p = d + n + (n & 1);
         }
      if(len >= b.size() - body) break;
      pos = body + len + (len & 1);
   }
   if(!smpl || !shdr) return true;                                             // a SoundFont with no samples in it

   const size_t words = smplLen / 2;
   for(size_t r = shdr; r + 46 <= shdr + shdrLen; r += 46)                     // one 46-byte header per sample
   {
      const uint8_t *h = &b[r];
      uint32_t start = rd32(h + 20), stop = rd32(h + 24), loopStart = rd32(h + 28), loopEnd = rd32(h + 32), rate = rd32(h + 36);
      uint8_t rootKey = h[40]; int8_t tune = (int8_t)h[41]; uint16_t type = rd16(h + 44);
      if(type & 0x8000) continue;                                             // held in the sound card's ROM, not in the file
      if(start >= stop || stop > words || stop - start > MAX_WORDS) continue;  // includes the empty end-of-list record
      const uint32_t len = stop - start;
      loopStart = loopStart >= start && loopStart <= stop ? loopStart - start : 0;
      loopEnd = loopEnd >= start && loopEnd <= stop ? loopEnd - start : len;
      if(loopEnd < loopStart) loopStart = 0;
      if(rate < 1000 || rate > 400000) rate = 44100;
      vector<uint16_t> sd(len);
      for(uint32_t i = 0; i < len; i++) sd[i] = (uint16_t)((int16_t)rd16(&b[smpl + ((size_t)start + i) * 2]) / 16 + 2048);   // 12-bit and unsigned
      uint8_t name[20]; memcpy(name, h, 20); name[19] = 0;
      SoundFontSample sample(len, loopStart, loopEnd, rate, &sd[0], name, tune, rootKey);
      m_samples.push_back(sample);
   }
   return true;
}
