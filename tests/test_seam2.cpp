#include "../src/wavedesign.h"
#include <stdio.h>
#include <math.h>
#include <algorithm>
int main(){
 for(int v=0;v<6;v++) for(int side=0;side<2;side++){ printf("P5 v%d side%d:",v,side);
  for(int z=0;z<5;z++){ WD::Params p; p.engine=0; p.variant=v; p.note=42+z*12; p.loopWords=16384; p.sampleRate=31250; p.width=0.5f; p.side=side;
   WD::Result r; WD::render(p,r); int n=r.data.size(); 
   double join=fabs(r.data[0]-r.data[n-1]); double mx=0; int L=r.cycleLen; for(int i=1;i<n;i++) mx=std::max(mx,(double)fabs(r.data[i]-r.data[i-1]));
   double avg=0; for(int i=n/2;i<n/2+L;i++) avg+=fabs(r.data[i]-r.data[i-1]); avg/=L;
   printf(" z%d join=%.3f avgstep=%.3f maxstep=%.3f |",z,join,avg,mx);}
  printf("\n");}
}
