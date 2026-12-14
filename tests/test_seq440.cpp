// Reads a Studio 440 sequence disk, lists its sequences and writes each as a MIDI file: test_seq440 disk.hfe [outdir]
#include "seq440.h"
#include <cstdio>
int main(int c, char **v)
{
   if(c < 2) { puts("usage: test_seq440 disk.hfe [outdir]"); return 1; }
   Seq440::Disk d; std::string err;
   if(!Seq440::load(v[1], d, err)) { printf("FAIL: %s\n", err.c_str()); return 1; }
   printf("warnings: %s\n", d.warnings.c_str());
   for(auto &s : d.seq)
   {
      if(s.empty) continue;
      printf("seq %2d '%s' start blk %d, %d bars %d/%d, %.1f BPM, %d blocks, events %zu, bars parsed %zu, clicks %ld\n", s.index, s.name.c_str(), s.startBlock, s.bars, s.timeNum, s.timeDenom, s.bpm, s.blocksUsed, s.events.size(), s.barList.size(), s.totalClicks);
      int n = 0; for(auto &e : s.events) { if(n++ > 25) break; if(e.kind == Seq440::Event::PadOn || e.kind == Seq440::Event::PadOff) printf("  bar %d click %2d trk %d %s pad %d sound %2d%s pitch %d pan %d vel %d\n", e.bar, e.click, e.track, e.kind == Seq440::Event::PadOn ? "ON " : "OFF", e.pad, e.sound, e.alt ? "B" : "A", e.pitch, e.pan, e.velocity); else printf("  bar %d click %2d trk %d MIDI kind %d st %02x %d %d\n", e.bar, e.click, e.track, (int)e.kind, e.status, e.d1, e.d2); }
      if(c > 2) { std::string p = std::string(v[2]) + "/" + Seq440::safeName(s.name) + ".mid"; if(Seq440::writeMidi(s, p, err)) printf("  wrote %s\n", p.c_str()); else printf("  midi FAIL %s\n", err.c_str()); }
   }
}
