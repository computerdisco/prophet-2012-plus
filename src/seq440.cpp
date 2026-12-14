#include "seq440.h"
#include "floppyimage.h"
#include <algorithm>
#include <map>
#include <set>
#include <stdio.h>
#include <string.h>

#include "seq440_sys.inc"

namespace Seq440
{
   static const int DENOM[8] = { 2, 4, 6, 8, 12, 16, 24, 32 };
   static const int DENOM_CLICKS[8] = { 48, 24, 16, 12, 8, 6, 4, 2 };           // clicks in one beat of that note length (24 to a quarter)

   static inline int be16(const uint8_t *p) { return (p[0] << 8) | p[1]; }

   // the 256-byte sixth sector of consecutive tracks forms a file: side 0 runs up from 'base0', the redundant copy on side 1 runs down from 'base1'
   static bool readSector5File(const std::vector<uint8_t> &img, int sides, int base0, int base1, int records, int lastBytes, std::vector<uint8_t> &out, int &fromSide)
   {
      for(int attempt = 0; attempt < 2; attempt++)
      {
         if(attempt == 1 && sides < 2) break;
         out.clear(); bool any = false;
         for(int r = 0; r < records; r++)
         {
            int track = attempt == 0 ? base0 + r : base1 - r;
            const uint8_t *p = &img[Floppy::secOffset(track, attempt, sides, 5)];
            int n = r == records - 1 ? lastBytes : 256;
            for(int i = 0; i < n; i++) { out.push_back(p[i]); if(p[i]) any = true; }
         }
         if(any) { fromSide = attempt; return true; }
      }
      return false;
   }

   // sequence memory block b: track b/5, sector (track + b%5) % 5 (the records are skewed by track); the redundant copy counts down from track 79 on side 1
   static bool readBlock(const std::vector<uint8_t> &img, int sides, int b, uint8_t *out)
   {
      int t0 = b / 5, m = b % 5;
      for(int side = 0; side < sides && side < 2; side++)
      {
         int track = side == 0 ? t0 : 79 - t0;
         const uint8_t *p = &img[Floppy::secOffset(track, side, sides, (track + m) % 5)];
         bool any = false; for(int i = 0; i < 1024; i++) if(p[i]) { any = true; break; }
         if(any) { memcpy(out, p, 1024); return true; }
      }
      memset(out, 0, 1024); return false;
   }

   static void parse(Sequence &s, const std::vector<uint8_t> &data)
   {
      size_t n = data.size() / 2, pos = 0;
      auto rd = [&](int &w) -> bool { if(pos >= n) return false; w = be16(&data[pos * 2]); pos++; return true; };
      Bar cur; bool haveBar = false; int click = 0; long barStart = 0;
      int w;
      while(rd(w))
      {
         int t = w & 0xF;
         if(t == 15) break;
         if(t == 8)
         {
            int w2; if(!rd(w2)) break;
            if(haveBar) barStart += cur.clicks;
            cur.number = w2; cur.numerator = (w >> 8) & 0xFF; int raw = (w >> 4) & 7; cur.denominator = DENOM[raw];
            cur.clicks = DENOM_CLICKS[raw] * cur.numerator; cur.startClick = barStart; haveBar = true; click = 0;
            s.barList.push_back(cur);
            continue;
         }
         if(t == 9) { click = w >> 4; continue; }
         if(t == 12 || t == 0 || t == 7 || t == 13 || t == 14) continue;
         if(t == 10 || t == 11) { int w2; rd(w2); continue; }
         Event e; e.bar = cur.number; e.click = click; e.absClick = barStart + click;
         if(t == 1 || t == 2)
         {
            int w2 = 0, w3 = 0; if(!rd(w2)) break; if(t == 1 && !rd(w3)) break;
            e.kind = t == 1 ? Event::PadOn : Event::PadOff;
            e.pad = w >> 13; e.sound = (w >> 8) & 0x1F; e.alt = (w >> 7) & 1; e.track = (w >> 4) & 7;
            e.pitch = (w2 >> 10) & 0x1F; e.pan = (w2 >> 5) & 0x1F; e.velocity = w2 & 0x1F; e.level = w3 & 0x1F;
            if(t == 2) e.velocity = 0;
            s.events.push_back(e); continue;
         }
         if(t == 3 || t == 4 || t == 5)
         {
            int w2; if(!rd(w2)) break;
            e.channel = (w >> 8) & 0xF; e.uart = (w >> 7) & 1; e.track = (w >> 4) & 7;
            e.d1 = (w2 >> 8) & 0x7F; e.d2 = w2 & 0x7F;
            if(t == 3) { e.kind = Event::NoteOn; e.status = 0x90 | e.channel; e.ndata = 2; }
            else if(t == 4) { e.kind = Event::NoteOff; e.status = 0x80 | e.channel; e.ndata = 2; }
            else
            {
               e.kind = Event::Other; int hi = (w >> 12) & 0xF;
               e.status = hi == 0xF ? 0xF0 | e.channel : (hi << 4) | e.channel;
               e.ndata = (w2 & 0x80) ? 1 : 2; if(e.ndata == 1) e.d1 = (w2 >> 8) & 0x7F;
               if(hi == 0xF) continue;                                              // system messages other than sysex: not kept
            }
            s.events.push_back(e); continue;
         }
         if(t == 6)
         {
            e.kind = Event::Sysex; e.track = (w >> 4) & 7; e.uart = (w >> 7) & 1; e.sysex.push_back(0xF0);
            int x; bool end = false;
            while(!end && rd(x))
            {
               int lo = x & 0xFF, hi = (x >> 8) & 0xFF;
               if(lo & 0x80) { if(hi & 0x7F) e.sysex.push_back((uint8_t)(hi & 0x7F)); e.sysex.push_back(0xF7); end = true; }
               else { e.sysex.push_back((uint8_t)(hi & 0x7F)); e.sysex.push_back((uint8_t)lo); }
            }
            s.events.push_back(e); continue;
         }
      }
      // the 440 closes a sequence with one more bar marker (no length) before the end marker: the length is where that marker starts
      s.totalClicks = !haveBar ? 0 : (s.bars > 0 && (int)s.barList.size() > s.bars) ? s.barList[s.bars].startClick : barStart + cur.clicks;
   }

   bool loadImage(const std::vector<uint8_t> &img, int sides, Disk &d, std::string &err)
   {
      const uint8_t *id = &img[Floppy::secOffset(0, 0, sides, 5)];
      if(memcmp(id, "(C)SEQUENTIAL-19860440", 22)) { err = "This is not a Studio 440 disk."; return false; }
      d.img = img; d.sides = sides; d.rev = be16(id + 22);
      if(be16(id + 24) != 1) { err = "This disk does not hold sequences."; return false; }
      d.seq.clear(); d.warnings.clear();
      std::vector<uint8_t> dir, list; int sdir = 0, slist = 0;
      if(!readSector5File(img, sides, 4, 75, 13, 128, dir, sdir)) { err = "The sequence directory could not be read."; return false; }
      if(!readSector5File(img, sides, 17, 62, 4, 32, list, slist)) { err = "The sequence memory list could not be read."; return false; }
      if(sdir) d.warnings += "The directory came from the backup copy. ";
      std::vector<int> chain(400);
      for(int i = 0; i < 400; i++) chain[i] = be16(&list[i * 2]);
      for(int q = 0; q < 99; q++)
      {
         const uint8_t *e = &dir[q * 32];
         Sequence s; s.index = q + 1;
         for(int i = 0; i < 8; i++) { uint8_t c = e[i]; s.name += (c >= 32 && c < 127) ? (char)c : ' '; }
         while(!s.name.empty() && s.name.back() == ' ') s.name.pop_back();
         s.startBlock = be16(e + 8); s.tempoUsecPerClick = be16(e + 10); s.timeNum = be16(e + 12); int raw = be16(e + 14);
         s.timeDenom = DENOM[raw & 7]; s.bars = be16(e + 16); s.blocksUsed = be16(e + 20);
         s.empty = be16(e + 22) == 0; s.repeatStart = be16(e + 24); s.repeatEnd = be16(e + 26); s.repeatCount = e[28];
         s.bpm = s.tempoUsecPerClick ? 2500000.0 / s.tempoUsecPerClick : 0;
         if(s.empty) { d.seq.push_back(s); continue; }
         std::vector<uint8_t> data; int b = s.startBlock, guard = 0; bool bad = false;
         while(b >= 0 && b < 400 && guard++ < 400)
         {
            uint8_t blk[1024]; if(!readBlock(img, sides, b, blk)) bad = true;
            data.insert(data.end(), blk, blk + 1024);
            int nx = chain[b]; if(nx == 0xFFFF) break; b = nx;
         }
         if(bad) { char t[96]; snprintf(t, sizeof t, "Sequence %d has unreadable blocks. ", q + 1); d.warnings += t; }
         parse(s, data);
         d.seq.push_back(s);
      }
      return true;
   }

   bool load(const std::string &path, Disk &d, std::string &err)
   {
      std::vector<uint8_t> img; int sides = 0, bad = 0;
      if(!Floppy::readImage(path, img, sides, bad, err)) return false;
      d = Disk(); d.srcPath = path;
      if(!loadImage(img, sides, d, err)) return false;
      if(bad) { char t[96]; snprintf(t, sizeof t, "%d sector(s) of the disk could not be read. ", bad); d.warnings += t; }
      return true;
   }

   std::string safeName(const std::string &n)
   {
      std::string o; for(char c : n) o += (c == '/' || c == ':' || c == '\\' || c < 32) ? '-' : c;
      while(!o.empty() && o.back() == ' ') o.pop_back();
      return o.empty() ? std::string("sequence") : o;
   }

   // ---- standard MIDI file ----
   static void vlq(std::vector<uint8_t> &o, uint32_t v)
   {
      uint8_t b[5]; int n = 0; b[n++] = v & 0x7F; while(v >>= 7) b[n++] = (uint8_t)((v & 0x7F) | 0x80);
      while(n) o.push_back(b[--n]);
   }
   static void put32(std::vector<uint8_t> &o, uint32_t v) { o.push_back(v >> 24); o.push_back(v >> 16); o.push_back(v >> 8); o.push_back(v); }
   static void put16(std::vector<uint8_t> &o, uint32_t v) { o.push_back(v >> 8); o.push_back(v); }

   struct TEv { long tick; int order; std::vector<uint8_t> bytes; };               // order: offs before ons at the same time
   static void emitTrack(std::vector<uint8_t> &file, std::vector<TEv> &ev, const std::string &name)
   {
      std::stable_sort(ev.begin(), ev.end(), [](const TEv &a, const TEv &b) { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });
      std::vector<uint8_t> t;
      vlq(t, 0); t.push_back(0xFF); t.push_back(0x03); vlq(t, (uint32_t)name.size()); t.insert(t.end(), name.begin(), name.end());
      long last = 0;
      for(auto &e : ev) { vlq(t, (uint32_t)(e.tick - last)); last = e.tick; t.insert(t.end(), e.bytes.begin(), e.bytes.end()); }
      vlq(t, 0); t.push_back(0xFF); t.push_back(0x2F); t.push_back(0);
      file.insert(file.end(), { 'M', 'T', 'r', 'k' }); put32(file, (uint32_t)t.size()); file.insert(file.end(), t.begin(), t.end());
   }

   bool writeMidi(const Sequence &s, const std::string &path, std::string &err, int baseNote)
   {
      const int SCALE = 4;                                                         // 24 clicks per quarter note -> 96 ticks per quarter note
      std::vector<uint8_t> file;
      std::map<int, std::vector<TEv>> tracks;                                       // 440 track number -> events
      std::vector<TEv> cond;
      { std::vector<uint8_t> m; uint32_t us = (uint32_t)s.tempoUsecPerClick * 24; if(!us) us = 500000;
        m = { 0xFF, 0x51, 0x03, (uint8_t)(us >> 16), (uint8_t)(us >> 8), (uint8_t)us }; cond.push_back({ 0, 0, m }); }
      int lastNum = 0, lastDen = 0;
      for(auto &b : s.barList)
         if(b.numerator != lastNum || b.denominator != lastDen)
         {
            int dd = 0; while((1 << dd) < b.denominator) dd++;
            cond.push_back({ b.startClick * SCALE, 0, { 0xFF, 0x58, 0x04, (uint8_t)b.numerator, (uint8_t)dd, 24, 8 } });
            lastNum = b.numerator; lastDen = b.denominator;
         }
      std::map<std::pair<int, int>, long> padOn;                                    // (track, ch*128+note) -> start tick, so every note gets an off
      auto closeAll = [&](long tick) {
         for(auto &kv : padOn) { int tr = kv.first.first, ch = kv.first.second >> 7, nt = kv.first.second & 127; tracks[tr].push_back({ tick, 0, { (uint8_t)(0x80 | ch), (uint8_t)nt, 0 } }); }
         padOn.clear(); };
      long endTick = 0;
      for(auto &e : s.events)
      {
         long tick = e.absClick * SCALE; endTick = std::max(endTick, tick);
         if(e.kind == Event::PadOn || e.kind == Event::PadOff)
         {
            int note = std::min(127, baseNote + e.sound), ch = e.alt ? 10 : 9; auto key = std::make_pair(e.track, ch * 128 + note);
            if(e.kind == Event::PadOn)
            {
               if(padOn.count(key)) tracks[e.track].push_back({ tick, 0, { (uint8_t)(0x80 | ch), (uint8_t)note, 0 } });
               int v = std::max(1, (e.velocity * 127 + 15) / 31);
               tracks[e.track].push_back({ tick, 1, { (uint8_t)(0x90 | ch), (uint8_t)note, (uint8_t)v } }); padOn[key] = tick;
            }
            else if(padOn.count(key)) { tracks[e.track].push_back({ tick, 0, { (uint8_t)(0x80 | ch), (uint8_t)note, 0 } }); padOn.erase(key); }
         }
         else if(e.kind == Event::NoteOn) tracks[e.track].push_back({ tick, 1, { (uint8_t)(0x90 | e.channel), (uint8_t)e.d1, (uint8_t)(e.d2 ? e.d2 : 1) } });
         else if(e.kind == Event::NoteOff) tracks[e.track].push_back({ tick, 0, { (uint8_t)(0x80 | e.channel), (uint8_t)e.d1, (uint8_t)e.d2 } });
         else if(e.kind == Event::Other)
         {
            std::vector<uint8_t> m = { (uint8_t)e.status, (uint8_t)e.d1 }; if(e.ndata == 2) m.push_back((uint8_t)e.d2);
            tracks[e.track].push_back({ tick, 1, m });
         }
         else if(e.kind == Event::Sysex && e.sysex.size() > 2)
         {
            std::vector<uint8_t> m = { 0xF0 }; std::vector<uint8_t> body(e.sysex.begin() + 1, e.sysex.end()); std::vector<uint8_t> len; vlq(len, (uint32_t)body.size());
            m.insert(m.end(), len.begin(), len.end()); m.insert(m.end(), body.begin(), body.end()); tracks[e.track].push_back({ tick, 1, m });
         }
      }
      closeAll(std::max(endTick + 12, s.totalClicks * SCALE));
      cond.push_back({ s.totalClicks * SCALE, 9, { 0xFF, 0x06, 0x03, 'e', 'n', 'd' } });   // a marker at the end so the length is kept
      file.insert(file.end(), { 'M', 'T', 'h', 'd' }); put32(file, 6); put16(file, 1); put16(file, (uint32_t)(1 + tracks.size())); put16(file, 24 * SCALE);
      emitTrack(file, cond, s.name.empty() ? std::string("sequence") : s.name);
      for(auto &kv : tracks) { char nm[32]; snprintf(nm, sizeof nm, "Track %d", kv.first + 1); emitTrack(file, kv.second, nm); }
      FILE *f = fopen(path.c_str(), "wb"); if(!f) { err = "Could not write the file."; return false; }
      bool ok = fwrite(file.data(), 1, file.size(), f) == file.size(); fclose(f);
      if(!ok) err = "Could not write the file.";
      return ok;
   }

   // ---- writing ----
   void layoutBars(Sequence &s)
   {
      s.barList.clear(); int rawd = 1; for(int i = 0; i < 8; i++) if(DENOM[i] == s.timeDenom) rawd = i;
      long start = 0;
      for(int b = 1; b <= s.bars; b++) { Bar br; br.number = b; br.numerator = s.timeNum; br.denominator = s.timeDenom; br.clicks = DENOM_CLICKS[rawd] * s.timeNum; br.startClick = start; start += br.clicks; s.barList.push_back(br); }
      { Bar br; br.number = s.bars + 1; br.numerator = s.timeNum; br.denominator = s.timeDenom; br.clicks = 0; br.startClick = start; s.barList.push_back(br); }
      s.totalClicks = start;
   }

   Sequence makeEmpty(int index, int bars, int num, int denom, double bpm, const std::string &name)
   {
      Sequence s; s.index = index; s.name = name.substr(0, 8); s.empty = false; s.bars = bars; s.timeNum = num; s.timeDenom = denom;
      s.bpm = bpm; s.tempoUsecPerClick = (int)(2500000.0 / bpm + 0.5); s.repeatStart = 1; s.repeatEnd = bars; s.repeatCount = 0xFF; layoutBars(s); return s;
   }

   std::vector<uint8_t> encode(const Sequence &s)
   {
      std::vector<uint16_t> w;
      int rawd = 1; for(int i = 0; i < 8; i++) if(DENOM[i] == s.timeDenom) rawd = i;
      const int clicksPerBar = DENOM_CLICKS[rawd] * s.timeNum;
      std::vector<const Event *> ev; for(auto &e : s.events) ev.push_back(&e);
      std::stable_sort(ev.begin(), ev.end(), [](const Event *a, const Event *b) { return a->absClick < b->absClick; });
      size_t k = 0;
      for(int bar = 1; bar <= s.bars + 1; bar++)
      {
         w.push_back((uint16_t)((s.timeNum << 8) | (rawd << 4) | 8)); w.push_back((uint16_t)bar); w.push_back(0x820C);
         long start = (long)(bar - 1) * clicksPerBar; int lastClick = 0;
         const long limit = bar > s.bars ? (1L << 40) : start + clicksPerBar;            // what follows the last bar marker (hits on the loop point) is kept too
         while(k < ev.size() && ev[k]->absClick < limit)
         {
            const Event &e = *ev[k++]; int click = (int)(e.absClick - start); if(click < 0) click = 0;
            if(click != lastClick) { w.push_back((uint16_t)((click << 4) | 9)); lastClick = click; }
            switch(e.kind)
            {
            case Event::PadOn:
               w.push_back((uint16_t)(((e.pad & 7) << 13) | ((e.sound & 31) << 8) | ((e.alt & 1) << 7) | ((e.track & 7) << 4) | 1));
               w.push_back((uint16_t)(((e.pitch & 31) << 10) | ((e.pan & 31) << 5) | (e.velocity & 31))); w.push_back((uint16_t)(e.level & 31)); break;
            case Event::PadOff:
               w.push_back((uint16_t)(((e.pad & 7) << 13) | ((e.sound & 31) << 8) | ((e.alt & 1) << 7) | ((e.track & 7) << 4) | 2));
               w.push_back((uint16_t)(((e.pitch & 31) << 10) | ((e.pan & 31) << 5))); break;
            case Event::NoteOn:
               w.push_back((uint16_t)(0x9000 | ((e.channel & 15) << 8) | ((e.uart & 1) << 7) | ((e.track & 7) << 4) | 3)); w.push_back((uint16_t)(((e.d1 & 127) << 8) | (e.d2 & 127))); break;
            case Event::NoteOff:
               w.push_back((uint16_t)(0x8000 | ((e.channel & 15) << 8) | ((e.uart & 1) << 7) | ((e.track & 7) << 4) | 4)); w.push_back((uint16_t)(((e.d1 & 127) << 8) | (e.d2 & 127))); break;
            case Event::Other:
            {
               int hi = (e.status >> 4) & 15;
               w.push_back((uint16_t)((hi << 12) | ((e.channel & 15) << 8) | ((e.uart & 1) << 7) | ((e.track & 7) << 4) | 5));
               w.push_back((uint16_t)(e.ndata == 1 ? (((e.d1 & 127) << 8) | 0x80) : (((e.d1 & 127) << 8) | (e.d2 & 127)))); break;
            }
            default: break;                                                            // system exclusive is not written back
            }
         }
      }
      w.push_back(0x000F);
      std::vector<uint8_t> out; for(uint16_t x : w) { out.push_back(x >> 8); out.push_back(x & 0xFF); }
      return out;
   }

   static void putBE16(uint8_t *p, int v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

   bool writeDisk(std::vector<Sequence> &seqs, const std::string &bankName, const std::string &outPath, std::string &err)
   {
      if(seqs.size() > 99) { err = "A disk holds 99 sequences at most."; return false; }
      const int sides = 2;
      std::vector<uint8_t> img(Floppy::imageSize(sides), 0);
      auto sec = [&](int track, int side, int sector) { return &img[Floppy::secOffset(track, side, sides, sector)]; };
      memcpy(sec(0, 0, 5), SEQ_T0S5, sizeof SEQ_T0S5);
      { uint8_t *d = sec(0, 0, 5); d[24] = 0; d[25] = 1; for(int i = 0; i < 8; i++) d[58 + i] = i < (int)bankName.size() ? (uint8_t)bankName[i] : ' '; }
      memcpy(sec(1, 0, 1), SEQ_T1S1, sizeof SEQ_T1S1); memcpy(sec(1, 0, 5), SEQ_T1S5, sizeof SEQ_T1S5);
      memcpy(sec(2, 0, 5), SEQ_T2S5, sizeof SEQ_T2S5); memcpy(sec(3, 0, 5), SEQ_T3S5, sizeof SEQ_T3S5);
      // sequences -> blocks
      std::vector<int> chain(400, 0xFFFF); int next = 0;
      std::vector<uint8_t> dir(3200, 0);
      auto setEntry = [&](int q, const char *name, int start, int tempo, int num, int rawd, int bars, int used, int status, int r0, int r1, int rc) {
         uint8_t *e = &dir[q * 32]; for(int i = 0; i < 8; i++) e[i] = name[i]; putBE16(e + 8, start); putBE16(e + 10, tempo); putBE16(e + 12, num); putBE16(e + 14, rawd);
         putBE16(e + 16, bars); putBE16(e + 20, used); putBE16(e + 22, status); putBE16(e + 24, r0); putBE16(e + 26, r1); e[28] = (uint8_t)rc; };
      std::vector<std::vector<uint8_t>> blocks(400);
      for(int q = 0; q < 99; q++)
      {
         if(q >= (int)seqs.size() || seqs[q].empty) { setEntry(q, "emptyseq", 0xFFFF, 0x58C7, 4, 1, 0, 0, 0, 0, 0, 0); continue; }
         Sequence &s = seqs[q]; s.index = q + 1; layoutBars(s);
         std::vector<uint8_t> data = encode(s); int nb = (int)((data.size() + 1023) / 1024); if(nb < 1) nb = 1;
         if(next + nb > 398) { err = "The sequences do not fit on one disk (sequence memory is full)."; return false; }
         data.resize((size_t)nb * 1024, 0);
         for(int i = 0; i < nb; i++) { blocks[next + i].assign(data.begin() + i * 1024, data.begin() + (i + 1) * 1024); chain[next + i] = i + 1 < nb ? next + i + 1 : 0xFFFF; }
         int rawd = 1; for(int i = 0; i < 8; i++) if(DENOM[i] == s.timeDenom) rawd = i;
         char nm[9]; snprintf(nm, sizeof nm, "%-8.8s", s.name.empty() ? "unnamed" : s.name.c_str());
         setEntry(q, nm, next, s.tempoUsecPerClick, s.timeNum, rawd, s.bars, nb, 0xFFFF, s.repeatStart ? s.repeatStart : 1, s.repeatEnd ? s.repeatEnd : s.bars, s.repeatCount);
         s.startBlock = next; s.blocksUsed = nb; next += nb;
      }
      for(int b = next; b < 400; b++) chain[b] = b + 1 < 400 ? b + 1 : 0xFFFF;     // the rest is one chain of free blocks
      setEntry(99, "null seq", next, 0x58C7, 4, 1, 0, 400 - next, 0xFFFF, 0, 0, 0);
      std::vector<uint8_t> list(800); for(int i = 0; i < 400; i++) putBE16(&list[i * 2], chain[i]);
      auto putFile = [&](const std::vector<uint8_t> &f, int base0, int base1, int records, int lastBytes) {
         for(int side = 0; side < 2; side++) for(int r = 0; r < records; r++)
         {
            int track = side == 0 ? base0 + r : base1 - r; int n = r == records - 1 ? lastBytes : 256;
            size_t from = (size_t)r * 256; for(int i = 0; i < n && from + i < f.size(); i++) sec(track, side, 5)[i] = f[from + i];
         } };
      putFile(dir, 4, 75, 13, 128); putFile(list, 17, 62, 4, 32);
      // song list: 12 songs, 4 records each; only the first record of a song has content
      for(int song = 0; song < 12; song++) for(int side = 0; side < 2; side++)
      {
         int track = side == 0 ? 21 + song * 4 : 58 - song * 4; uint8_t *p = sec(track, side, 5);
         if(song == 0) memcpy(p, SEQ_SONG_FIRST, sizeof SEQ_SONG_FIRST); else memcpy(p, SEQ_SONG_EMPTY, sizeof SEQ_SONG_EMPTY);
      }
      // data blocks: track b/5, sector skewed by the track; the second copy counts down from track 79 on side 1
      for(int b = 0; b < 400; b++)
      {
         if(blocks[b].empty()) continue; int t0 = b / 5, m = b % 5;
         memcpy(sec(t0, 0, (t0 + m) % 5), blocks[b].data(), 1024);
         int t1 = 79 - t0; memcpy(sec(t1, 1, (t1 + m) % 5), blocks[b].data(), 1024);
      }
      return Floppy::writeImage(outPath, img, sides, err);
   }
}
