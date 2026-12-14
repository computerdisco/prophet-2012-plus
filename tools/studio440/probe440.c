// Studio 440 SDS probe (read-only): sends ONE Sample Dump Standard "dump request" to the UltraLite MIDI out and listens for a dump header.
// Usage: ./probe440 <channel 1-16> <sample 1-32> [seconds]
// It sends nothing but the request and, if a header arrives, a CANCEL (F0 7E ch 7D 00 F7) so the 440 stops without sending the whole sample.
#include <CoreMIDI/CoreMIDI.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static unsigned char buf[512]; static int n = 0, got = 0; static unsigned char hdr[32]; static int hlen = 0;
static void rd(const MIDIPacketList *pl, void *ref, void *src)
{
   const MIDIPacket *p = &pl->packet[0];
   for(unsigned i = 0; i < pl->numPackets; i++)
   {
      for(int k = 0; k < p->length; k++)
      {
         unsigned char b = p->data[k]; if(b == 0xF8 || b == 0xFE) continue;
         if(b == 0xF0) n = 0;
         if(n < (int)sizeof buf) buf[n++] = b;
         if(b == 0xF7) { got++; if(!hlen && n >= 5 && buf[1] == 0x7e && buf[3] == 0x01) { hlen = n < 32 ? n : 32; memcpy(hdr, buf, hlen); } }
      }
      p = MIDIPacketNext(p);
   }
}
static MIDIEndpointRef find(int out, const char *key)
{
   ItemCount c = out ? MIDIGetNumberOfDestinations() : MIDIGetNumberOfSources();
   for(ItemCount i = 0; i < c; i++)
   {
      MIDIEndpointRef e = out ? MIDIGetDestination(i) : MIDIGetSource(i); CFStringRef nm = NULL; MIDIObjectGetStringProperty(e, kMIDIPropertyDisplayName, &nm);
      char s[256] = ""; if(nm) CFStringGetCString(nm, s, 256, kCFStringEncodingUTF8); if(strstr(s, key)) return e;
   }
   return 0;
}
int main(int argc, char **argv)
{
   int ch = argc > 1 ? atoi(argv[1]) : 1, smp = argc > 2 ? atoi(argv[2]) : 1, secs = argc > 3 ? atoi(argv[3]) : 4;
   MIDIClientRef c; MIDIClientCreate(CFSTR("probe440"), NULL, NULL, &c);
   MIDIPortRef in, out; MIDIInputPortCreate(c, CFSTR("in"), rd, NULL, &in); MIDIOutputPortCreate(c, CFSTR("out"), &out);
   MIDIEndpointRef s = find(0, "UltraLite"), d = find(1, "UltraLite");
   if(!s || !d) { printf("UltraLite MIDI ports not found\n"); return 1; }
   MIDIPortConnectSource(in, s, NULL);
   unsigned char req[7] = { 0xF0, 0x7E, (unsigned char)(ch - 1), 0x03, (unsigned char)(smp & 0x7f), (unsigned char)((smp >> 7) & 0x7f), 0xF7 };
   // SDS dump request: F0 7E <ch> 03 <sample LSB> <sample MSB> F7 (sample number is 14 bit, LSB first)
   Byte pk[64]; MIDIPacketList *pl = (MIDIPacketList*)pk; MIDIPacket *p = MIDIPacketListInit(pl); MIDIPacketListAdd(pl, sizeof pk, p, 0, 7, req);
   MIDISend(out, d, pl);
   printf("sent SDS dump request: channel %d, sample %d; listening %d s\n", ch, smp, secs); fflush(stdout);
   sleep(secs);
   if(hlen)
   {
      printf("DUMP HEADER:"); for(int i = 0; i < hlen; i++) printf(" %02x", hdr[i]); printf("\n");
      if(hlen >= 17) printf("  bits %d, period %d ns, length %d words, loop %d..%d, type %d\n", hdr[5], hdr[6] | (hdr[7] << 7) | (hdr[8] << 14),
                            hdr[9] | (hdr[10] << 7) | (hdr[11] << 14), hdr[12] | (hdr[13] << 7) | (hdr[14] << 14), hdr[15] | (hdr[16] << 7) | (hdr[17] << 14), hdr[18]);
      unsigned char cancel[6] = { 0xF0, 0x7E, (unsigned char)(ch - 1), 0x7D, 0x00, 0xF7 };
      p = MIDIPacketListInit(pl); MIDIPacketListAdd(pl, sizeof pk, p, 0, 6, cancel); MIDISend(out, d, pl);
      printf("sent CANCEL so the 440 stops; messages seen: %d\n", got);
   }
   else printf("no dump header (messages seen: %d). Check cables, the 440's IN: channel, that the sequencer is stopped, and the sample exists.\n", got);
   return 0;
}
