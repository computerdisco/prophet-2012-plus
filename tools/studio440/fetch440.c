// Studio 440 SDS fetch (read-only): requests ONE sample, ACKs each packet, writes a 16-bit mono WAV.
// Usage: ./fetch440 <channel 1-16> <sample 1-32> <out.wav>
#include <CoreMIDI/CoreMIDI.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#define QN 4096
static unsigned char q[QN][160]; static int ql[QN]; static volatile int qh = 0, qt = 0;
static unsigned char cur[256]; static int cn = 0;
static void rd(const MIDIPacketList *pl, void *ref, void *src)
{
   const MIDIPacket *p = &pl->packet[0];
   for(unsigned i = 0; i < pl->numPackets; i++)
   {
      for(int k = 0; k < p->length; k++)
      {
         unsigned char b = p->data[k]; if(b >= 0xF8) continue;
         if(b == 0xF0) cn = 0;
         if(cn < 256) cur[cn++] = b;
         if(b == 0xF7 && cn <= 160) { memcpy(q[qh % QN], cur, cn); ql[qh % QN] = cn; qh++; }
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
static MIDIPortRef out; static MIDIEndpointRef dst;
static void snd(const unsigned char *d, int n) { Byte pk[128]; MIDIPacketList *pl = (MIDIPacketList*)pk; MIDIPacket *p = MIDIPacketListInit(pl); MIDIPacketListAdd(pl, sizeof pk, p, 0, n, d); MIDISend(out, dst, pl); }
static void reply(int ch, int type, int pp) { unsigned char m[6] = { 0xF0, 0x7E, (unsigned char)(ch - 1), (unsigned char)type, (unsigned char)pp, 0xF7 }; snd(m, 6); }
static int waitmsg(int ms) { while(ms-- > 0) { if(qt < qh) return 1; usleep(1000); } return qt < qh; }
int main(int argc, char **argv)
{
   if(argc < 4) { printf("usage: fetch440 ch sample out.wav\n"); return 1; }
   int ch = atoi(argv[1]), smp = atoi(argv[2]);
   MIDIClientRef c; MIDIClientCreate(CFSTR("fetch440"), NULL, NULL, &c);
   MIDIPortRef in; MIDIInputPortCreate(c, CFSTR("in"), rd, NULL, &in); MIDIOutputPortCreate(c, CFSTR("out"), &out);
   MIDIEndpointRef s = find(0, "UltraLite"); dst = find(1, "UltraLite"); if(!s || !dst) { printf("UltraLite not found\n"); return 1; }
   MIDIPortConnectSource(in, s, NULL);
   int bits = 0, period = 0, len = 0, ls = 0, le = 0, ltype = 0; double rate = 0; short *pcm = NULL; unsigned char *have = NULL; int wpp = 0, bytesPer = 0, npk = 0;
   for(int pass = 1; pass <= 20; pass++)
   {
      while(qt < qh) qt++;
      unsigned char req[7] = { 0xF0, 0x7E, (unsigned char)(ch - 1), 0x03, (unsigned char)(smp & 0x7f), (unsigned char)((smp >> 7) & 0x7f), 0xF7 }; snd(req, 7);
      if(!waitmsg(3000)) { printf("pass %d: no reply\n", pass); continue; }
      unsigned char *h = q[qt % QN]; int hl = ql[qt % QN]; qt++;
      if(hl < 21 || h[3] != 1) { printf("not a header (len %d)\n", hl); return 3; }
      if(!pcm)
      {
         bits = h[6]; period = h[7] | (h[8] << 7) | (h[9] << 14); len = h[10] | (h[11] << 7) | (h[12] << 14);
         ls = h[13] | (h[14] << 7) | (h[15] << 14); le = h[16] | (h[17] << 7) | (h[18] << 14); ltype = h[19]; rate = 1e9 / period;
         bytesPer = (bits + 6) / 7; wpp = 120 / bytesPer; npk = (len + wpp - 1) / wpp;
         printf("sample %d: %d bits, %.0f Hz, %d words, loop %d..%d type %d, %d packets\n", smp, bits, rate, len, ls, le, ltype, npk);
         pcm = calloc(npk * wpp + 200, 2); have = calloc(npk + 2, 1);
      }
      reply(ch, 0x7F, 0);
      int idx = 0, tries = 0;
      while(idx < npk)
      {
         if(!waitmsg(1500)) { if(++tries > 2) break; continue; }
         unsigned char *m = q[qt % QN]; int ml = ql[qt % QN]; qt++;
         if(ml < 7 || m[1] != 0x7E) continue;
         if(m[3] == 0x7D) break;
         if(m[3] != 2) continue;
         int pn = m[4]; while((idx & 127) != pn && idx < npk) idx++;   // whole packets lost: skip ahead
         if(idx >= npk) break;
         unsigned cs = 0x7E ^ m[2] ^ 2 ^ pn; for(int i = 5; i < 125; i++) cs ^= m[i]; cs &= 0x7f;
         if(ml == 127 && cs == m[125])
         {
            if(!have[idx])
            {
               have[idx] = 1;
               for(int i = 0, w = 0; w < wpp; i += bytesPer, w++)
               {
                  unsigned v = 0; for(int k = 0; k < bytesPer; k++) v = (v << 7) | m[5 + i + k];
                  v = (v >> (bytesPer * 7 - bits)) & ((1u << bits) - 1); pcm[idx * wpp + w] = (short)(((int)v - (1 << (bits - 1))) << (16 - bits));
               }
            }
         }
         reply(ch, 0x7F, pn); idx++; tries = 0;
      }
      if(idx < npk) { unsigned char cn[6] = { 0xF0, 0x7E, (unsigned char)(ch - 1), 0x7D, 0, 0xF7 }; snd(cn, 6); usleep(300000); }
      int miss = 0; for(int i = 0; i < npk; i++) if(!have[i]) miss++;
      printf("pass %d: %d of %d packets missing\n", pass, miss, npk); fflush(stdout);
      if(!miss) break;
   }
   if(!pcm) return 2;
   int got = 0; for(int i = 0; i < npk; i++) got += have[i] ? wpp : 0; if(got > len) got = len;
   for(int i = 0; i < npk; i++) if(!have[i]) got = got; // missing stay silent
   int fullgot = got; got = len;
   printf("got %d of %d words\n", fullgot, len);
   FILE *f = fopen(argv[3], "wb"); unsigned dl = got * 2, sr = (unsigned)(rate + 0.5), br = sr * 2; unsigned short one = 1, two = 2, sixteen = 16; unsigned fmt = 16, riff = 36 + dl;
   fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmt, 4, 1, f); fwrite(&one, 2, 1, f); fwrite(&one, 2, 1, f); fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&two, 2, 1, f); fwrite(&sixteen, 2, 1, f);
   fwrite("data", 1, 4, f); fwrite(&dl, 4, 1, f); fwrite(pcm, 2, got, f); fclose(f);
   return fullgot < len;
}
