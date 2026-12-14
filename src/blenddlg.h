#ifndef __BLENDDLG_H__
#define __BLENDDLG_H__

#include <wx/wx.h>
#include <vector>
#include <stdint.h>

class MyPanel;
class Proph2000;
class Audio;
class ThemedSlider;
class ThemedButton;
class SampleHost;

// Blend two samples into one new sound: mix them (with a balance), crossfade from the first into the second, or join them end to end.
// The result goes into a free slot (or replaces one of the two), at a sample rate you choose, as one undoable step.
class BlendDlg : public wxDialog
{
public:
   BlendDlg(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, int firstSound, SampleHost *host = NULL);   // host: the Studio 440 pads
   ~BlendDlg();
   bool done() const { return m_done; }

private:
   MyPanel *m_main;
   Proph2000 *m_proph;
   SampleHost *m_host; bool m_ownHost;
   Audio *m_audio;
   bool m_done, m_building;
   std::vector<int> m_loaded, m_destSlots;          // slot numbers behind the choice boxes
   wxChoice *m_a, *m_b, *m_mode, *m_rate, *m_dest;
   ThemedSlider *m_balance;
   wxStaticText *m_balLabel, *m_info;
   wxTextCtrl *m_name;
   ThemedButton *m_hear, *m_go;
   std::vector<uint16_t> m_words;
   unsigned m_outRate;
   bool m_fits;

   void refreshDest(void);
   void rebuild(void);
   void play(void);
   void commit(void);
   unsigned rateOf(int slot) const;
   void fetch(int slot, unsigned toRate, std::vector<float> &out) const;
   int bankFree(int destSlot) const;
};

#endif
