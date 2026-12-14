#include "disk440.h"
#include "floppyimage.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

namespace Disk440
{
   static uint32_t be32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
   static uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }

   std::string typeName(int type)
   {
      return type == 0 ? "sounds" : type == 1 ? "sequences" : type == 2 ? "programs" : type == 0xFFFF ? "formatted, empty" : "unknown";
   }

   static std::string cleanName(const uint8_t *p)
   {
      std::string s;
      for(int i = 0; i < 8; i++) s += (p[i] >= 32 && p[i] < 127) ? (char)p[i] : ' ';
      while(!s.empty() && s.back() == ' ') s.pop_back();
      return s;
   }

   static void readSub(const uint8_t *p, Sub &s)
   {
      s.start = be32(p); s.end = be32(p + 4); s.loopStart = be32(p + 8); s.loopEnd = be32(p + 12);
      memcpy(s.raw, p, 0x4A);
   }

   bool load(const std::string &path, Disk &d, std::string &err)
   {
      std::vector<uint8_t> img; int sides = 0, bad = 0;
      if(!Floppy::readImage(path, img, sides, bad, err)) return false;
      const uint8_t *id = &img[Floppy::secOffset(0, 0, sides, 5)];
      if(memcmp(id, "(C)SEQUENTIAL-19860440", 22)) { err = "This is not a Studio 440 disk."; return false; }
      d.img = img; d.srcPath = path;
      d.rev = be16(id + 22); d.type = be16(id + 24); d.sides = sides; d.badSectors = bad;
      d.name.clear();                                   // 440 disks carry no usable name (bytes 58+ are the DOS credit on many): the file name is used
      if(d.type != 0) return true;                       // only sound disks are decoded so far

      // sample RAM: up to 4 subfiles of 128K words, 192 records of 682 words + one of 128
      const int SUBWORDS = 131072;
      std::vector<int16_t> mem((size_t)sides * 2 * SUBWORDS, 0);
      struct SubLoc { int side, track; } locs[4] = { { 0, 2 }, { 0, 41 }, { 1, d.rev == 0 ? 2 : 0 }, { 1, d.rev == 0 ? 41 : 39 } };
      for(int s = 0; s < sides * 2; s++)
      {
         size_t wp = (size_t)s * SUBWORDS; int words = 0;
         for(int r = 0; r <= 192 && words < SUBWORDS; r++)
         {
            int n = r / 5, m = r % 5, sec = (n + m) % 5;
            const uint8_t *p = &img[Floppy::secOffset(locs[s].track + n, locs[s].side, sides, sec)];
            int cnt = r == 192 ? 128 : 682;
            for(int i = 0; i < cnt; i += 2, p += 3)
            {
               int a = ((p[1] & 0x0f) << 8) | p[0], b = ((p[1] >> 4) << 8) | p[2];
               mem[wp++] = (int16_t)(a >= 0x800 ? a - 0x1000 : a); mem[wp++] = (int16_t)(b >= 0x800 ? b - 0x1000 : b); words += 2;
            }
         }
      }

      static const int T[7] = { 0, 0, 0, 0, 0, 1, 1 }, S[7] = { 3, 4, 0, 1, 2, 4, 0 };
      static const int HZ[3] = { 15625, 31250, 41667 };
      for(int n = 0; n < 32; n++)
      {
         int g = n / 5, k = n % 5; const uint8_t *b = &img[Floppy::secOffset(T[g], 0, sides, S[g])] + k * 192;
         Sound &sn = d.sound[n];
         sn.blockOffset = (size_t)(b - &img[0]);
         sn.slot = n + 1; sn.status = b[24];
         sn.present = (b[24] & 0xC0) != 0;
         sn.name = cleanName(b); sn.begin = be32(b + 8); sn.finish = be32(b + 12);
         sn.rate = b[18] < 3 ? b[18] : 1; sn.hz = HZ[sn.rate];
         sn.midiChan = b[20]; sn.rootKey = b[21]; sn.highKey = b[22];
         readSub(b + 0x2C, sn.a); readSub(b + 0x2C + 0x4A, sn.b);
         if(!sn.present) continue;
         uint32_t from = sn.a.start < sn.begin ? sn.begin : sn.a.start, to = sn.a.end > sn.finish ? sn.finish : sn.a.end;   // the played part, kept inside the sample
         if(to < from) { from = sn.begin; to = sn.finish; }
         if(to < from || to >= mem.size()) { sn.present = false; continue; }
         sn.firstWord = from;
         sn.words.resize(to - from + 1);
         for(uint32_t i = from; i <= to; i++) { int v = mem[i] + 2048; sn.words[i - from] = (uint16_t)(v < 0 ? 0 : v > 4095 ? 4095 : v); }
      }
      return true;
   }

   const std::vector<ParamDef> &paramDefs()
   {
      static const std::vector<ParamDef> defs = {
         { "Root key (0-87)", 21, 0, 87, true }, { "Highest key (0-87)", 22, 0, 87, true },
         { "Fine tune (6.25 cent steps)", 22, -128, 127, false },
         { "Level", 32, 0, 255, false }, { "Level: velocity", 33, 0, 255, false },
         { "VCA attack rate", 23, 0, 255, false }, { "VCA sustain time", 26, 0, 255, false }, { "VCA release rate", 29, 0, 255, false },
         { "VCA attack: velocity", 25, 0, 255, false }, { "VCA time: velocity", 28, 0, 255, false }, { "VCA release: velocity", 31, 0, 255, false },
         { "Filter cutoff", 45, 0, 255, false }, { "Filter envelope amount", 43, 0, 255, false }, { "Filter envelope: velocity", 44, 0, 255, false },
         { "Filter attack rate", 34, 0, 255, false }, { "Filter sustain time", 37, 0, 255, false }, { "Filter release rate", 40, 0, 255, false },
         { "Bend depth", 47, 0, 255, false }, { "Bend rate", 48, 0, 255, false },
         { "Voice assignment", 20, 0, 255, false }, { "Pan vs pitch", 21, 0, 255, false }, { "Velocity start", 19, 0, 255, false },
      };
      return defs;
   }

   int getParam(const Sound &s, int set, int def)
   {
      const ParamDef &p = paramDefs()[def];
      if(p.common) return p.offset == 21 ? s.rootKey : s.highKey;
      uint8_t v = (set ? s.b : s.a).raw[p.offset];
      return p.minv < 0 ? (int)(int8_t)v : (int)v;
   }

   void setParam(Sound &s, int set, int def, int value)
   {
      const ParamDef &p = paramDefs()[def];
      if(value < p.minv) value = p.minv; if(value > p.maxv) value = p.maxv;
      if(p.common) { if(p.offset == 21) s.rootKey = (uint8_t)value; else s.highKey = (uint8_t)value; return; }
      (set ? s.b : s.a).raw[p.offset] = (uint8_t)(value & 0xFF);
   }

   bool save(const Disk &d, const std::string &outPath, std::string &err, bool allowOverwrite)
   {
      if(d.img.empty()) { err = "No disk is loaded."; return false; }
      if(outPath == d.srcPath && !allowOverwrite) { err = "Choose a new file name: the original disk image is never overwritten."; return false; }
      std::vector<uint8_t> img = d.img;
      for(int n = 0; n < 32; n++)
      {
         const Sound &s = d.sound[n];
         if(s.blockOffset == 0 || s.blockOffset + 192 > img.size()) continue;
         uint8_t *b = &img[s.blockOffset];
         for(int i = 0; i < 8; i++) b[i] = i < (int)s.name.size() ? (uint8_t)s.name[i] : (uint8_t)' ';
         b[20] = s.midiChan; b[21] = s.rootKey; b[22] = s.highKey;
         memcpy(b + 0x2C, s.a.raw, 0x4A); memcpy(b + 0x2C + 0x4A, s.b.raw, 0x4A);
      }
      return Floppy::writeImage(outPath, img, d.sides, err);
   }

   static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }

   unsigned ramWords(const Disk &base) { return (unsigned)base.sides * 2u * 131072u; }

   void initDefaults(Sound &s, const std::string &name, int rate)
   {
      static const int HZ[3] = { 15625, 31250, 41667 };
      s.name = name.substr(0, 8); s.rate = rate < 0 ? 0 : rate > 2 ? 2 : rate; s.hz = HZ[s.rate];
      s.midiChan = 0xFF; s.rootKey = 0x27; s.highKey = 0x2E; s.status = 0xC0; s.present = true;
      for(int k = 0; k < 2; k++)
      {
         Sub &u = k ? s.b : s.a;
         for(int i = 0; i < 0x4A; i++) u.raw[i] = 0;
         u.raw[18] = 0x10;                    // loop off, forwards, release loop
         u.raw[32] = 31;                      // VCA level: maximum
         u.raw[26] = 0xFF;                    // VCA sustain: gated
         u.raw[29] = 10;                      // VCA release
         u.raw[37] = 0xFF;                    // VCF sustain: gated
         u.raw[40] = 35;                      // VCF release (about 2 s)
         u.raw[45] = 99;                      // VCF cutoff: wide open
         u.start = 0; u.end = 0; u.loopStart = 0; u.loopEnd = 0;
      }
   }

   void recomputeVelList(Sub &s)
   {
      static const struct { int off, bit; } map[] = { { 50, 1 }, { 51, 2 }, { 42, 3 }, { 39, 4 }, { 44, 5 }, { 36, 6 }, { 31, 7 }, { 28, 8 }, { 33, 9 }, { 25, 10 } };
      unsigned v = (unsigned)((s.raw[16] << 8) | s.raw[17]) & 0xF801u;       // keep the start-velocity bit and anything unknown
      for(auto &e : map) if(s.raw[e.off]) v |= 1u << e.bit;
      s.raw[16] = (uint8_t)(v >> 8); s.raw[17] = (uint8_t)v;
   }

   void syncAddresses(Sub &s, uint32_t begin)
   {
      put32(s.raw, begin + s.start); put32(s.raw + 4, begin + s.end); put32(s.raw + 8, begin + s.loopStart); put32(s.raw + 12, begin + s.loopEnd);
   }

   #include "disk440_sys.inc"
   void blankDisk(Disk &d)
   {
      d = Disk();
      d.sides = 2; d.rev = 1; d.type = 0; d.img.assign(Floppy::imageSize(2), 0);
      auto put = [&](int t, int s, const uint8_t *p, size_t n) { memcpy(&d.img[Floppy::secOffset(t, 0, 2, s)], p, n); };
      put(0, 5, SYS_T0S5, sizeof SYS_T0S5); put(1, 1, SYS_T1S1, sizeof SYS_T1S1); put(1, 5, SYS_T1S5, sizeof SYS_T1S5);
      put(2, 5, SYS_T2S5, sizeof SYS_T2S5); put(3, 5, SYS_T3S5, sizeof SYS_T3S5);
      memset(&d.img[Floppy::secOffset(0, 0, 2, 5)] + 58, ' ', 8);
   }

   void blankFormatted(Disk &d)
   {
      d = Disk(); d.sides = 2; d.rev = 1; d.type = 0xFFFF; d.img.assign(Floppy::imageSize(2), 0);
      uint8_t *p = &d.img[Floppy::secOffset(0, 0, 2, 5)];
      memcpy(p, SYS_T0S5, sizeof SYS_T0S5 < 58 ? sizeof SYS_T0S5 : 58);
      p[24] = 0xFF; p[25] = 0xFF; memcpy(p + 58, "notnamed", 8);
   }

   bool buildDisk(const Disk &base, const Sound kit[32], const std::string &outPath, std::string &err, bool allowOverwrite)
   {
      if(base.img.empty() || !base.isSoundDisk()) { err = "Choose a Studio 440 sound disk as the base."; return false; }
      if(outPath == base.srcPath && !allowOverwrite) { err = "Choose a new file name: the base disk image is never overwritten."; return false; }
      const unsigned cap = ramWords(base);
      std::vector<uint8_t> img = base.img;
      std::vector<int16_t> mem(cap, 0);
      // addresses: sounds one after the other from word 0, in pad order
      uint32_t pos = 0;
      static const int T[7] = { 0, 0, 0, 0, 0, 1, 1 }, S[7] = { 3, 4, 0, 1, 2, 4, 0 };
      for(int n = 0; n < 32; n++)
      {
         const Sound &k = kit[n];
         int g = n / 5, q = n % 5; uint8_t *b = &img[Floppy::secOffset(T[g], 0, base.sides, S[g])] + q * 192;
         for(int i = 0; i < 192; i++) b[i] = 0;
         if(!k.present || k.words.empty())
         {
            memcpy(b, "deleted ", 8); put32(b + 12, 2); b[18] = 1; b[20] = 0xFF; b[24] = 0x00;   // an empty slot, as the 440 leaves it
            continue;
         }
         if(pos + k.words.size() > cap) { err = "The kit does not fit in the disk's sound RAM."; return false; }
         uint32_t begin = pos, finish = pos + (uint32_t)k.words.size() - 1;
         for(size_t i = 0; i < k.words.size(); i++) mem[begin + i] = (int16_t)((int)k.words[i] - 2048);
         pos += (uint32_t)k.words.size();
         for(int i = 0; i < 8; i++) b[i] = i < (int)k.name.size() ? (uint8_t)k.name[i] : (uint8_t)' ';
         put32(b + 8, begin); put32(b + 12, finish);
         b[18] = (uint8_t)(k.rate < 0 ? 0 : k.rate > 2 ? 2 : k.rate); b[20] = k.midiChan; b[21] = k.rootKey; b[22] = k.highKey; b[24] = 0xC0;
         for(int s2 = 0; s2 < 2; s2++)
         {
            Sub src = s2 ? k.b : k.a; uint32_t len = (uint32_t)k.words.size();
            uint32_t st = src.start, en = src.end ? src.end : len - 1, ls = src.loopStart, le = src.loopEnd ? src.loopEnd : len - 1;   // relative to the sound
            if(en >= len) en = len - 1;
            if(st > en) st = 0;
            if(le >= len) le = len - 1;
            if(ls > le) ls = 0;
            src.start = st; src.end = en; src.loopStart = ls; src.loopEnd = le;
            syncAddresses(src, begin); recomputeVelList(src);
            memcpy(b + 0x2C + s2 * 0x4A, src.raw, 0x4A);
         }
      }
      // sample data into the subfiles: 4 x 128K words (2 per side), 192 records of 682 words + one of 128
      const int SUBWORDS = 131072;
      struct SubLoc { int side, track; } locs[4] = { { 0, 2 }, { 0, 41 }, { 1, base.rev == 0 ? 2 : 0 }, { 1, base.rev == 0 ? 41 : 39 } };
      for(int sf = 0; sf < base.sides * 2; sf++)
      {
         size_t wp = (size_t)sf * SUBWORDS; int words = 0;
         for(int r = 0; r <= 192 && words < SUBWORDS; r++)
         {
            int n = r / 5, m = r % 5, sec = (n + m) % 5;
            uint8_t *p = &img[Floppy::secOffset(locs[sf].track + n, locs[sf].side, base.sides, sec)];
            int cnt = r == 192 ? 128 : 682;
            for(int i = 0; i < cnt; i += 2, p += 3)
            {
               unsigned a = (unsigned)mem[wp++] & 0xFFF, b2 = (unsigned)mem[wp++] & 0xFFF; words += 2;
               p[0] = (uint8_t)(a & 0xFF); p[1] = (uint8_t)(((a >> 8) & 0x0F) | ((b2 >> 8) << 4)); p[2] = (uint8_t)(b2 & 0xFF);
            }
         }
      }
      return Floppy::writeImage(outPath, img, base.sides, err);
   }

   std::string loopText(const Sub &s)
   {
      uint8_t t = s.raw[18];
      std::string r = (t & 0x80) ? ((t & 0x40) ? "loop, back and forth" : "loop, forward") : "no loop";
      if(t & 0x20) r += ", plays backwards";
      if(t & 0x80) r += (t & 0x10) ? ", release loop" : ", sustain loop";
      return r;
   }

   std::vector<std::string> describe(const Sound &s, int set)
   {
      const Sub &u = set ? s.b : s.a; const uint8_t *r = u.raw;
      std::vector<std::string> o; char t[160];
      uint8_t lt = r[18];
      snprintf(t, sizeof t, "PLAY    %d - %d", (int)(u.start - s.begin), (int)(u.end - s.begin)); o.push_back(t);
      snprintf(t, sizeof t, "LOOP    %d - %d", (int)(u.loopStart - s.begin), (int)(u.loopEnd - s.begin)); o.push_back(t);
      snprintf(t, sizeof t, "LOOP    %s%s%s%s", (lt & 0x80) ? "ON" : "OFF", (lt & 0x40) ? " PING-PONG" : "", (lt & 0x20) ? " REVERSE" : "", (lt & 0x80) ? ((lt & 0x10) ? " REL" : " SUS") : ""); o.push_back(t);
      snprintf(t, sizeof t, "TUNE    %+d  (%+.1f CENTS)", (int)(int8_t)r[22], (int8_t)r[22] * 6.25); o.push_back(t);
      snprintf(t, sizeof t, "LEVEL   %d   VEL %d", r[32], (int)(int8_t)r[33]); o.push_back(t);
      snprintf(t, sizeof t, "VCA     ATT %d  SUS %d  REL %d", r[23], r[26], r[29]); o.push_back(t);
      snprintf(t, sizeof t, "VCA VEL ATT %d  SUS %d  REL %d", (int)(int8_t)r[25], (int)(int8_t)r[28], (int)(int8_t)r[31]); o.push_back(t);
      snprintf(t, sizeof t, "VCF     CUT %d  ENV %d", r[45], r[43]); o.push_back(t);
      snprintf(t, sizeof t, "VCF     ATT %d  SUS %d  REL %d", r[34], r[37], r[40]); o.push_back(t);
      snprintf(t, sizeof t, "BEND    DEPTH %d  RATE %d", (int)(int8_t)r[47], r[48]); o.push_back(t);
      snprintf(t, sizeof t, "VOICE   %d  PAN/PITCH %d", r[20], (int)(int8_t)r[21]); o.push_back(t);
      return o;
   }
}
