// Round trip: read a sequence disk, write its sequences to a new disk, read that back and compare every event.
#include "seq440.h"
#include <cstdio>
int main(int c, char **v)
{
   Seq440::Disk a, b; std::string err;
   if(!Seq440::load(v[1], a, err)) { printf("load FAIL %s\n", err.c_str()); return 1; }
   std::vector<Seq440::Sequence> seqs; for(auto &s : a.seq) seqs.push_back(s);
   while(!seqs.empty() && seqs.back().empty) seqs.pop_back();
   if(!Seq440::writeDisk(seqs, "RT TEST", v[2], err)) { printf("write FAIL %s\n", err.c_str()); return 1; }
   if(!Seq440::load(v[2], b, err)) { printf("reload FAIL %s\n", err.c_str()); return 1; }
   int bad = 0;
   for(size_t q = 0; q < seqs.size(); q++)
   {
      const auto &x = a.seq[q], &y = b.seq[q];
      if(x.empty != y.empty || x.events.size() != y.events.size() || x.bars != y.bars || x.tempoUsecPerClick != y.tempoUsecPerClick) { printf("seq %zu differs: events %zu vs %zu bars %d/%d\n", q + 1, x.events.size(), y.events.size(), x.bars, y.bars); bad++; continue; }
      for(size_t i = 0; i < x.events.size(); i++)
      {
         const auto &p = x.events[i], &r = y.events[i];
         if(p.kind != r.kind || p.absClick != r.absClick || p.sound != r.sound || p.alt != r.alt || p.pad != r.pad || p.pitch != r.pitch || p.pan != r.pan || p.velocity != r.velocity || p.level != r.level || p.track != r.track || p.d1 != r.d1 || p.d2 != r.d2 || p.channel != r.channel) { printf("seq %zu event %zu differs\n", q + 1, i); bad++; break; }
      }
   }
   printf("%zu sequences compared, %d differ; warnings: '%s'\n", seqs.size(), bad, b.warnings.c_str());
   return bad;
}
