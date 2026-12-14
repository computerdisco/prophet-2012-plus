#ifndef __FLOPPYIMAGE_H__
#define __FLOPPYIMAGE_H__

// Generic 3.5" DD floppy image handling shared by all supported instruments:
// HxC .hfe (v1) <-> raw sector image (.img), IBM MFM encode/decode.
// No wxWidgets dependency.

#include <stdint.h>
#include <string>
#include <vector>

namespace Floppy
{
   // Sequential geometry: 80 tracks, 1 or 2 sides, per track 5 x 1024 byte sectors (R=0..4) + 1 x 256 byte sector (R=5).
   const int TRACKS = 80;
   const int SEC_LARGE = 1024;
   const int SEC_SMALL = 256;
   const int TRACK_BYTES = 5 * SEC_LARGE + SEC_SMALL;   // 5376

   // raw .img layout: cylinder interleaved, i.e. ((track * sides) + side) * TRACK_BYTES + sector offset
   inline size_t imageSize(int sides) { return (size_t)TRACKS * sides * TRACK_BYTES; }
   inline size_t secOffset(int track, int side, int sides, int sector)
   {
      return ((size_t)track * sides + side) * TRACK_BYTES + (sector < 5 ? (size_t)sector * SEC_LARGE : (size_t)5 * SEC_LARGE);
   }

   // Reads a .hfe or raw image. Returns false and fills err on failure.
   // 'bad_sectors' counts sectors whose CRC failed or were missing (they are zero filled).
   bool readImage(const std::string &path, std::vector<uint8_t> &img, int &sides, int &bad_sectors, std::string &err);

   // Writes img as .hfe (extension decides: .hfe -> HFE, anything else -> raw).
   bool writeImage(const std::string &path, const std::vector<uint8_t> &img, int sides, std::string &err);

   bool hfeToRaw(const std::vector<uint8_t> &hfe, std::vector<uint8_t> &img, int &sides, int &bad_sectors, std::string &err);
   bool rawToHfe(const std::vector<uint8_t> &img, int sides, std::vector<uint8_t> &hfe, std::string &err);
}

#endif
