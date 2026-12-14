#ifndef __WAVEDESIGN_H__
#define __WAVEDESIGN_H__

// Waveform designer DSP: renders looping (or one-shot) 12-bit samples for the Prophet 2000/2002.
// Everything is built from exact whole cycles, so a loop is seamless by construction.
// No wxWidgets dependency.

#include <stdint.h>
#include <vector>

namespace WD
{
   enum Engine { ENG_P5 = 0, ENG_SH101, ENG_FM, ENG_WAVETABLE, ENG_SPECTRAL, ENG_COUNT };
   const int NUM_MACROS = 6;      // 5 engine specific + Drive
   const int NUM_BARS = 32;       // spectral harmonics

   struct Params
   {
      Params();
      int engine;
      int variant;
      float k[NUM_MACROS];        // macro values 0..1 (k[5] = Drive)
      int note;                   // MIDI note number of the result (= root key on the Prophet)
      int sampleRate;             // 15625 / 31250 / 41667
      bool loop;                  // true: seamless loop, false: one-shot with decay
      int loopWords;              // wanted length of the loop in words (rounded to whole cycles)
      float decaySeconds;         // one-shot length
      float bars[NUM_BARS];       // harmonic amplitudes for the spectral engine
      float width;                // stereo width 0..1: how different the right-channel rendering is
      int side;                   // 0 = left / mono, 1 = right channel rendering
   };

   struct Result
   {
      Result() : cycleLen(0), cycles(0), hz(0), centsError(0) {}
      std::vector<float> data;    // -1..1, one loop (or the one-shot)
      int cycleLen;               // samples per cycle
      int cycles;                 // cycles in the sample
      double hz;                  // actual pitch of the result
      double centsError;          // deviation from the wanted note
   };

   void render(const Params &p, Result &r);
   // 12-bit offset binary words as used by Proph2000 (silence = 2048)
   void toWords(const std::vector<float> &data, std::vector<uint16_t> &words);
   // magnitude (0..1) of the first 'count' harmonics of the first cycle
   void spectrum(const Result &r, int count, float *mag);

   const char *engineName(int e);
   const char *macroLabel(int engine, int index);
   int variantCount(int engine);
   const char *variantName(int engine, int v);
   void presetBars(int preset, float *bars32);      // spectral presets
   int presetCount();
   const char *presetName(int preset);
   double noteHz(int note);
   void noteName(int note, char *buf, int len);
}

#endif
