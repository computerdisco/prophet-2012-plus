#ifndef __P2000DISK_H__
#define __P2000DISK_H__

// Sequential Prophet 2000/2002 floppy format (raw image <-> parameters + sample memory).
// Format knowledge: Klaus Michael Indlekofer's p2000floppy documentation/tools
// (http://sourceforge.net/projects/p2000floppy) - credit, thanks! This is an independent implementation.
// No wxWidgets dependency.

#include <stdint.h>
#include <string>
#include <vector>

namespace P2000Disk
{
   const int SOUND_SIZE = 0x4c;    // bytes per SOUND parameter block on disk
   const int PRESET_SIZE = 0x2f;
   const int MAP_SIZE = 0x16;
   const int SOUNDS = 16, PRESETS = 12, MAPS = 16;
   const int SAMPLES_PER_SECTOR = 0x2aa;     // 682 12-bit samples in a 1024 byte sector (3 bytes per 2 samples)
   const int CHUNK_SAMPLES = 128 * 1024;

   struct Disk
   {
      Disk() : sides(1), version(0x30) { memset_all(); }
      int sides;                          // 1 = 256KW sample memory, 2 = 512KW (from floppy ID)
      uint8_t version;                    // floppy ID version byte (0x10 = 1.0, 0x30 = 3.0)
      uint8_t sound[SOUNDS][SOUND_SIZE];
      uint8_t preset[PRESETS][PRESET_SIZE];
      uint8_t map[MAPS][MAP_SIZE];
      std::vector<int16_t> mem;           // signed 12-bit samples, 128K words per half-chunk: size = sides * 256K / ... see memWords()
      size_t memWords() const { return (size_t)sides * 2 * CHUNK_SAMPLES; }
      size_t halfWords() const { return (size_t)sides * CHUNK_SAMPLES; }   // size of "half" A or B
      void memset_all();
   };

   // true if the raw image carries a Prophet 2000/2002 floppy ID. 'what' describes other disk types.
   bool isP2000(const std::vector<uint8_t> &img, int imgsides, std::string &what);

   bool fromImage(const std::vector<uint8_t> &img, int imgsides, Disk &disk, std::string &err);
   bool toImage(const Disk &disk, int imgsides, std::vector<uint8_t> &img, std::string &err);

   // sound parameter helpers (24 bit big endian sample addresses at fixed offsets)
   enum { SBEG = 0x14, START = 0x17, SUST = 0x1a, SUSEND = 0x1d, SRELST = 0x20, SREND = 0x23, SEND = 0x26, SFIN = 0x29, SAMSTAT = 0x2c };
   uint32_t getAddr(const uint8_t *sound, int off);
   void setAddr(uint8_t *sound, int off, uint32_t v);
}

#endif
