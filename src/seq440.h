#ifndef __SEQ440_H__
#define __SEQ440_H__

// Studio 440 sequence disks (.hfe / raw): reads the sequences and writes them as standard MIDI files. No wxWidgets dependency.
// A sequence disk keeps three things in the 256-byte sixth sector of consecutive tracks (the sequence directory, the memory block list)
// and the sequence data itself in 1K blocks that the block list chains together. Time is in clicks, 24 to a quarter note.

#include <stdint.h>
#include <string>
#include <vector>

namespace Seq440
{
   struct Event
   {
      enum Kind { PadOn, PadOff, NoteOn, NoteOff, Other, Sysex } kind = PadOn;
      int bar = 1;                 // 1-based
      int click = 0;               // click within the bar (24 per quarter note)
      long absClick = 0;           // from the start of the sequence
      int track = 0;               // 440 track 0-7
      int pad = 0, sound = 0, alt = 0, pitch = 0, pan = 0, velocity = 0, level = 0;    // pad events: sound 0-31, alt = set B, 5-bit values
      int channel = 0, uart = 0, status = 0, d1 = 0, d2 = 0, ndata = 0;                 // MIDI events (velocity 0-127 in d2 for notes)
      std::vector<uint8_t> sysex;
   };

   struct Bar { int number = 1, numerator = 4, denominator = 4, clicks = 96; long startClick = 0; };

   struct Sequence
   {
      int index = 0;               // 1-based position in the directory
      std::string name;
      int startBlock = 0, tempoUsecPerClick = 0, bars = 0, blocksUsed = 0, repeatStart = 0, repeatEnd = 0, repeatCount = 0;
      bool empty = true;
      double bpm = 0;
      std::vector<Bar> barList;
      std::vector<Event> events;
      long totalClicks = 0;
      int timeNum = 4, timeDenom = 4;
   };

   struct Disk
   {
      std::string name;
      std::vector<Sequence> seq;
      std::vector<uint8_t> img; int sides = 2, rev = 1;
      std::string srcPath;
      std::string warnings;        // anything that did not read cleanly
   };

   bool load(const std::string &path, Disk &d, std::string &err);
   bool loadImage(const std::vector<uint8_t> &img, int sides, Disk &d, std::string &err);

   // A Format 1 MIDI file: tempo/time signature track, then one track per 440 track used (and one for MIDI channel events).
   // Pad hits become notes on channel 10 (set B on channel 11): note = baseNote + sound number (0-31).
   bool writeMidi(const Sequence &s, const std::string &path, std::string &err, int baseNote = 36);
   std::string safeName(const std::string &n);

   // ---- writing a sequence disk ----
   // Encodes one sequence into the 440's word stream (bar markers, time markers, events, end marker), as bytes (big-endian words).
   std::vector<uint8_t> encode(const Sequence &s);
   // Writes a complete, formatted two-sided SEQUENCE disk holding up to 99 sequences (their position in the list is their number on the 440).
   // Fills in bar lists, lengths and block counts of the sequences. Everything the 440 keeps twice (directory, block list, song list, data) is written to both sides.
   bool writeDisk(std::vector<Sequence> &seqs, const std::string &bankName, const std::string &outPath, std::string &err);
   Sequence makeEmpty(int index, int bars, int num, int denom, double bpm, const std::string &name);
   void layoutBars(Sequence &s);       // rebuilds barList and totalClicks from bars/num/denom
}

#endif
