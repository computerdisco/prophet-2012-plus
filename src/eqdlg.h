#ifndef __EQDLG_H__
#define __EQDLG_H__

#include <wx/wx.h>
#include <vector>
#include <stdint.h>

class MyPanel;
class Proph2000;
class Audio;
class ThemedSlider;
class ThemedButton;
class EqGraph;
class SampleHost;

// A six-band equaliser for the sample being edited: low cut, low shelf, two peaking bands, high shelf and high cut.
// Hear it (or the original) before you decide, then Apply: the sample itself is changed, as one undoable step.
class EqDlg : public wxDialog
{
public:
   EqDlg(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, int sound, SampleHost *host = NULL);   // host: the Studio 440 pads instead of the Prophet
   ~EqDlg();
   bool applied() const { return m_applied; }

   // the filter set, shared with the graph
   struct Band { int type; double freq, gain, q; bool on; };   // type: 0 high-pass, 1 low shelf, 2 peak, 3 high shelf, 4 low-pass
   static void process(const std::vector<Band> &bands, double rate, std::vector<float> &x);   // filters in place
   static double responseDb(const std::vector<Band> &bands, double rate, double hz);

private:
   MyPanel *m_main;
   Proph2000 *m_proph;
   SampleHost *m_host; bool m_ownHost;
   Audio *m_audio;
   int m_sound;
   unsigned m_rate;
   bool m_applied;
   std::vector<Band> m_bands;
   ThemedSlider *m_f[6], *m_g[6], *m_q[6];
   wxStaticText *m_fl[6], *m_gl[6], *m_ql[6];
   wxCheckBox *m_keep;
   EqGraph *m_graph;
   std::vector<uint16_t> m_words;

   void readSliders(void);
   void labels(void);
   void render(std::vector<uint16_t> &out) const;
   void play(bool eq);
   void apply(void);
   void reset(void);
};

#endif
