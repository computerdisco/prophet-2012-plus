#ifndef __DRUMBUILDERH__
#define __DRUMBUILDERH__

#include "drumsynth.h"
#include <wx/wx.h>
#include <vector>
#include <stdint.h>

class MyPanel;
class Proph2000;
class Audio;
class Logger;
class DrumPad;
class DrumMem;
class ThemedButton;

// The Drums tab: sixteen pads. Point it at a folder (or drop files) and it builds a single-hit drum kit across the sixteen samples:
// each hit on its own key (pads 1-8 in bank A -> Map 1, pads 9-16 in bank B -> Map 9), one-shot, no loops, joined by a Split preset.
class DrumBuilder : public wxPanel
{
public:
   DrumBuilder(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, Logger *log);
   bool dropFiles(const wxArrayString &files);        // fills pads in order; true if it took them

   struct Pad
   {
      wxString path, name;
      std::vector<uint16_t> orig;                     // trimmed 12-bit audio (2048 = silence)
      unsigned origRate = 0;
      int sugg = 1;                                   // suggested rate index 0..2
      std::vector<float> peaks;                       // for the mini picture
      bool synth = false;                             // made by the drum synth: SYNTH reopens these settings
      DS::Params sp;
      bool loaded() const { return !orig.empty(); }
   };
   static int keyOfPad(int i) { return 36 + i; }      // C1 upwards (the single-hit layout)
   int keyFor(int i) const { return layout() == 0 ? 36 + i : 36 + (i % 8); }     // layers: pad i and pad i+8 share a key
   int layout() const;                                // 0: 16 hits split, 1: 8 hits x soft/hard (velocity switch), 2: velocity crossfade
   const Pad &pad(int i) const { return m_pad[i]; }
   void padClicked(int i);                              // asks: synth or sound file
   void padChooseFile(int i);
   void padCleared(int i);
   void padPreview(int i);
   void padFile(int i, const wxString &path);
   void padSwap(int a, int b);
   void synthNext(void);                                // the synth window for the first empty pad
   void padSynth(int i);                                // opens the drum synthesiser for this pad
   void padData(int i, const std::vector<uint16_t> &words, unsigned rate, const wxString &name, const DS::Params *synth = NULL);

private:
   MyPanel *m_main;
   Proph2000 *m_proph;
   Audio *m_audio;
   Logger *m_log;
   Pad m_pad[16];
   DrumPad *m_view[16];
   DrumMem *m_mem;
   wxStaticText *m_status;
   wxChoice *m_quality, *m_length, *m_preset, *m_layout;
   wxCheckBox *m_trim, *m_match;
   wxTextCtrl *m_kit_name;
   ThemedButton *m_build;
   float m_maxSecBank[2];
   float m_maxSec;                                    // length cap actually used (after the fit)
   int m_rate[16];                                    // chosen rate per pad (0..2)

   wxString m_lastWhy;                                // why the last file was refused
   bool loadPad(int i, const wxString &path);
   void chooseFolder(void);
   void loadFolder(const wxString &dir);
   void loadLayered(const wxArrayString &files);      // groups files into drums with a soft and a hard layer
   void chooseFiles(void);
   void sortByType(void);
   void synthKit(int style);                          // fills every pad with a synthesised hit
   void clearAll(void);
   void plan(void);                                   // rates and the length cap that make everything fit; updates the bars
   unsigned wordsFor(int i) const;
   void build(void);
   void convert(int i, std::vector<uint16_t> &out) const;
   void refreshAll(void);
};

#endif
