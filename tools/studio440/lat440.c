#include <CoreMIDI/CoreMIDI.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/time.h>
static volatile int got = 0; static double tgot;
static double now(){ struct timeval t; gettimeofday(&t,0); return t.tv_sec*1000.0+t.tv_usec/1000.0; }
static void rd(const MIDIPacketList *pl, void *r, void *s){ if(!got){ got=1; tgot=now(); } }
static MIDIEndpointRef find(int out){ ItemCount c = out?MIDIGetNumberOfDestinations():MIDIGetNumberOfSources(); for(ItemCount i=0;i<c;i++){ MIDIEndpointRef e= out?MIDIGetDestination(i):MIDIGetSource(i); CFStringRef n=NULL; MIDIObjectGetStringProperty(e,kMIDIPropertyDisplayName,&n); char s[256]=""; if(n) CFStringGetCString(n,s,256,kCFStringEncodingUTF8); if(strstr(s,"UltraLite")) return e;} return 0; }
int main(int argc,char**argv){ int smp=atoi(argv[1]); MIDIClientRef c; MIDIClientCreate(CFSTR("lat"),NULL,NULL,&c); MIDIPortRef in,out; MIDIInputPortCreate(c,CFSTR("in"),rd,NULL,&in); MIDIOutputPortCreate(c,CFSTR("out"),&out);
 MIDIEndpointRef s=find(0),d=find(1); MIDIPortConnectSource(in,s,NULL);
 unsigned char req[7]={0xF0,0x7E,0,3,smp&0x7f,0,0xF7}; Byte pk[64]; MIDIPacketList*pl=(MIDIPacketList*)pk; MIDIPacket*p=MIDIPacketListInit(pl); MIDIPacketListAdd(pl,sizeof pk,p,0,7,req);
 double t0=now(); MIDISend(out,d,pl); for(int i=0;i<600&&!got;i++) usleep(10000);
 if(got) printf("sample %d: first reply after %.0f ms\n",smp,tgot-t0); else printf("sample %d: no reply in 6 s\n",smp);
 unsigned char cn[6]={0xF0,0x7E,0,0x7D,0,0xF7}; p=MIDIPacketListInit(pl); MIDIPacketListAdd(pl,sizeof pk,p,0,6,cn); MIDISend(out,d,pl); return 0; }
