#ifndef __VOICE440_H__
#define __VOICE440_H__

// An approximation of how a Studio 440 would play a sound with its settings: sample playback at pitch with loop, pitch envelope, low-pass filter with
// its own envelope and key tracking, and the amplifier envelope. It is for auditioning before a disk is made, not a copy of the 440's circuits:
// the real time and cutoff scales of the 440 are not published in numbers, so those are estimated (about 2 s for release rate 35, cutoff 99 = wide open).
// No wxWidgets dependency.

#include "disk440.h"
#include <vector>
#include <stdint.h>

namespace Voice440
{
   struct Options
   {
      int key = -1;               // 0-87; -1 = the sound's root key
      int velocity = 100;         // 1-127
      double gateSeconds = 1.0;   // how long the key is held
      int set = 0;                // 0 = A, 1 = B (ALT PARAMS)
      unsigned outRate = 44100;
      bool rawSample = false;     // play the stored sample plainly (no filter, envelopes or pitch)
   };
   // words: the sound's audio (12 bit, 2048 = silence) at 'hz'. 'begin' is the sound's first address (the Sub fields are absolute: begin is subtracted).
   // Returns 12-bit words at outRate.
   std::vector<uint16_t> render(const std::vector<uint16_t> &words, unsigned hz, const Disk440::Sound &sound, const Options &o);
}

#endif
