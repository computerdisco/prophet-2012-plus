#ifndef __DISK440_H__
#define __DISK440_H__

// Studio 440 sound disks (.hfe / raw images): a read-only reader. No wxWidgets dependency.
// A 440 sound disk is the whole sound RAM: 32 sound parameter blocks plus up to 4 x 128K words of 12-bit sample data.

#include <stdint.h>
#include <string>
#include <vector>

namespace Disk440
{
   struct Sub                                   // one of the two parameter sets (A / B) of a sound
   {
      uint32_t start = 0, end = 0, loopStart = 0, loopEnd = 0;   // word addresses in the 512K-word sample RAM
      uint8_t raw[0x4A];
      Sub() { for(int i = 0; i < 0x4A; i++) raw[i] = 0; }
   };

   struct Sound
   {
      int slot = 0;                             // 1..32
      bool present = false;                     // holds a sample
      std::string name;
      int rate = 1, hz = 31250;                 // 0 = 16k, 1 = 31k, 2 = 42k
      uint8_t midiChan = 0, rootKey = 0, highKey = 0, status = 0;
      uint32_t begin = 0, finish = 0;
      Sub a, b;
      std::vector<uint16_t> words;              // the played part (set A start..end), 12 bit unsigned, 2048 = silence
      uint32_t firstWord = 0;                   // where words[0] sits in sample RAM
      size_t blockOffset = 0;                   // where this sound's 192-byte parameter block sits in the raw disk image
   };

   struct Disk
   {
      std::string name;
      int rev = 0, type = 0, sides = 1, badSectors = 0;       // type: 0 sounds, 1 sequences, 2 programs, 0xFFFF empty
      Sound sound[32];
      std::vector<uint8_t> img;                 // the raw image as read (parameters are patched into a copy of it when saving)
      std::string srcPath;
      bool isSoundDisk() const { return type == 0; }
   };

   bool load(const std::string &path, Disk &d, std::string &err);

   // Saves the disk, with the (edited) sound parameters, to a NEW file (.hfe or raw). The original file is never touched.
   bool save(const Disk &d, const std::string &outPath, std::string &err, bool allowOverwrite = false);   // allowOverwrite: the caller has made a backup and been told to replace the file

   // Editable sound parameters (the 440's raw numbers; set 0 = A, 1 = B).
   struct ParamDef { const char *label; int offset; int minv, maxv; bool common; };   // common: byte lives in the common block, not per set
   const std::vector<ParamDef> &paramDefs();
   int getParam(const Sound &s, int set, int def);
   void setParam(Sound &s, int set, int def, int value);

   // ---- building disks (the Kit Builder) ----
   // A new sound with the 440's own defaults (full level, filter wide open, gated sustains, ...). 'rate' 0 = 16k, 1 = 31k, 2 = 42k.
   void initDefaults(Sound &s, const std::string &name, int rate);
   // Keeps the velocity bitmap of a set in step with its velocity amounts (the 440's edit routines do the same); start-velocity bit untouched.
   void recomputeVelList(Sub &s);
   // Writes start/end/loop (stored RELATIVE to the sound's first word in the kit) into raw[0..15] as absolute addresses for a sound beginning at 'begin'.
   void syncAddresses(Sub &s, uint32_t begin);
   // Builds a new sound disk image from a kit: 'base' is any real 440 sound disk with the same number of sides (its descriptor and layout are reused,
   // all its sounds are replaced). Sounds are packed one after the other from the start of sample RAM, in pad order. The base file is never changed.
   bool buildDisk(const Disk &base, const Sound kit[32], const std::string &outPath, std::string &err, bool allowOverwrite = false);
   // A blank, formatted two-sided sound disk (no sounds): a complete base for buildDisk, so no disk file has to be found first.
   void blankDisk(Disk &d);
   // A freshly formatted, empty two-sided disk exactly as the 440 formats one (no type yet): the 440 makes it a sequence disk the first time one is saved on it.
   void blankFormatted(Disk &d);
   unsigned ramWords(const Disk &base);                         // sample RAM of a disk with that many sides

   // Plain-text lines describing one parameter set of a sound (for display).
   std::vector<std::string> describe(const Sound &s, int set /*0 = A, 1 = B*/);
   std::string loopText(const Sub &s);
   std::string typeName(int type);
}

#endif
