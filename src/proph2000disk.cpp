// Prophet 2000/2002 floppy disk image import/export for the editor model (Proph2000).
#include <wx/wx.h>
#include <string>
#include <vector>
#include <list>
#include <map>
using namespace std;
#include "types.h"
#include "logger.h"
#include "midi.h"
#include "stopwatch.h"
#include "proph2000.h"
#include "floppyimage.h"
#include "p2000disk.h"

static bool hasHfeExt(const char *name)
{
   size_t n = strlen(name);
   return n > 4 && (strcmp(name + n - 4, ".hfe") == 0 || strcmp(name + n - 4, ".HFE") == 0);
}

bool Proph2000::importDisk(const char *filename, string &msg)
{
   vector<uint8_t> img;
   int imgsides = 0, bad = 0;
   string err;
   if(!Floppy::readImage(filename, img, imgsides, bad, err))
   {
      msg = err;
      return false;
   }
   P2000Disk::Disk d;
   if(!P2000Disk::fromImage(img, imgsides, d, err))
   {
      msg = err;
      return false;
   }

   m_log->log("importDisk %s: %d side(s) of sample memory, version %02x", filename, d.sides, d.version);

   clear();
   m_extended_memory = (d.sides == 2);

   for(int i = 0; i < 16; i++)
   {
      memcpy(m_sound_param_as[i].bytes_au8, d.sound[i], SOUND_PARAM_BYTES);
      memcpy(m_map_param_as[i].bytes_au8, d.map[i], MAP_PARAM_BYTES);
   }
   for(int i = 0; i < 12; i++)
      memcpy(m_preset_param_as[i].bytes_au8, d.preset[i], PRESET_PARAM_BYTES);

   int used = 0, skipped = 0;
   uint32_t total_words = 0;
   for(int i = 0; i < 16; i++)
   {
      const uint8_t *s = d.sound[i];
      if(!s[P2000Disk::SAMSTAT])
         continue;
      uint32_t beg = P2000Disk::getAddr(s, P2000Disk::SBEG);
      uint32_t fin = P2000Disk::getAddr(s, P2000Disk::SFIN);
      size_t base = (d.sides == 2 && i >= 8) ? d.halfWords() : 0;   // 512KW disks store addresses relative to the half
      size_t words = (size_t)fin - beg + 1;
      if(fin < beg || base + beg + words > d.mem.size() || words > MAX_SAMPLE_WORDS_PER_MEMORY)
      {
         m_log->log("importDisk: sound %d has invalid sample range %06x-%06x, skipped", i + 1, beg, fin);
         m_sound_param_as[i].bytes_au8[P2000Disk::SAMSTAT] = 0;
         skipped++;
         continue;
      }
      for(size_t k = 0; k < words; k++)
         m_sampledata_au16[i][k] = (uint16_t)((d.mem[base + beg + k] + 2048) & 0xfff);   // signed 12 bit -> offset binary
      m_sample_length_words_au32[i] = (uint32_t)(words - 1);
      total_words += (uint32_t)words;
      used++;
   }

   updateParamBytesFromStruct();   // fill the 7-bit MIDI representation first, remapMemory() starts from it
   remapMemory();

   const char *slash = strrchr(filename, '/');
   string base = slash ? slash + 1 : filename;
   size_t dot = base.rfind('.');
   if(dot != string::npos) base = base.substr(0, dot);
   for(int i = 0; i < 16; i++)
      if(m_sound_param_as[i].val_s.sample_status)
         snprintf(m_samplename_au8[i], MAX_SAMPLE_NAME_LEN, "%s %d", base.c_str(), i + 1);

   char buf[256];
   snprintf(buf, sizeof(buf), "Imported %d sample(s) (%u KW) from a %s Prophet 2000/2002 disk.%s%s",
            used, total_words / 1024, d.sides == 2 ? "512KW (double sided)" : "256KW (single sided)",
            skipped ? " Some samples had invalid addresses and were skipped." : "",
            bad ? " Some disk sectors were unreadable." : "");
   msg = buf;
   return true;
}

bool Proph2000::exportDisk(const char *filename, string &msg)
{
   remapMemory();   // pack the samples and make addresses consistent

   P2000Disk::Disk d;
   d.sides = m_extended_memory ? 2 : 1;
   d.version = 0x30;
   d.mem.assign(d.memWords(), 0);
   const size_t half = d.halfWords();

   for(int i = 0; i < 16; i++)
   {
      memcpy(d.sound[i], m_sound_param_as[i].bytes_au8, SOUND_PARAM_BYTES);
      memcpy(d.map[i], m_map_param_as[i].bytes_au8, MAP_PARAM_BYTES);
   }
   for(int i = 0; i < 12; i++)
      memcpy(d.preset[i], m_preset_param_as[i].bytes_au8, PRESET_PARAM_BYTES);

   static const int addr_offs[8] = { P2000Disk::SBEG, P2000Disk::START, P2000Disk::SUST, P2000Disk::SUSEND,
                                     P2000Disk::SRELST, P2000Disk::SREND, P2000Disk::SEND, P2000Disk::SFIN };
   int used = 0;
   for(int i = 0; i < 16; i++)
   {
      if(!m_sound_param_as[i].val_s.sample_status)
      {
         // unused sound: reserve its own 16K-word slot, like the Prophet does on real disks
         // (256KW disks use absolute addresses, 512KW disks addresses relative to the half)
         uint32_t slot = (uint32_t)(i % 8) * 0x4000 + ((d.sides == 1 && i >= 8) ? (uint32_t)half : 0);
         static const int same[6] = { P2000Disk::SBEG, P2000Disk::START, P2000Disk::SUST, P2000Disk::SUSEND, P2000Disk::SRELST, P2000Disk::SREND };
         for(int a = 0; a < 6; a++) P2000Disk::setAddr(d.sound[i], same[a], slot);
         P2000Disk::setAddr(d.sound[i], P2000Disk::SEND, slot + 0x3ff);
         P2000Disk::setAddr(d.sound[i], P2000Disk::SFIN, slot + 0x3fff);
         continue;
      }

      uint32_t beg = P2000Disk::getAddr(d.sound[i], P2000Disk::SBEG);
      uint32_t fin = P2000Disk::getAddr(d.sound[i], P2000Disk::SFIN);
      size_t words = (size_t)fin - beg + 1;
      size_t part_end = (i < 8) ? half : 2 * half;
      if(fin < beg || (size_t)beg + words > part_end || words > MAX_SAMPLE_WORDS_PER_MEMORY)
      {
         char buf[200];
         snprintf(buf, sizeof(buf), "Sound %d does not fit into the %s sample memory of the disk. Reduce the amount of sample data in bank %c.",
                  i + 1, d.sides == 2 ? "512KW" : "256KW", i < 8 ? 'A' : 'B');
         msg = buf;
         return false;
      }
      for(size_t k = 0; k < words; k++)   // note: words not received from MIDI keep the silence fill from clear()
         d.mem[beg + k] = (int16_t)((int)(m_sampledata_au16[i][k] & 0xfff) - 2048);
      if(d.sides == 2 && i >= 8)   // 512KW disks: addresses relative to the half
         for(int a = 0; a < 8; a++)
            P2000Disk::setAddr(d.sound[i], addr_offs[a], P2000Disk::getAddr(d.sound[i], addr_offs[a]) - (uint32_t)half);
      used++;
   }

   vector<uint8_t> img;
   string err;
   int imgsides = hasHfeExt(filename) ? 2 : d.sides;   // HFE: both heads like the existing disk collection
   if(!P2000Disk::toImage(d, imgsides, img, err) || !Floppy::writeImage(filename, img, imgsides, err))
   {
      msg = err;
      return false;
   }
   char buf[200];
   snprintf(buf, sizeof(buf), "Saved %d sample(s) as a %s Prophet 2000/2002 disk image.", used, d.sides == 2 ? "512KW (double sided)" : "256KW (single sided)");
   msg = buf;
   return true;
}
