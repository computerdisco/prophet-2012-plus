#ifndef __RECORDDLG_H__
#define __RECORDDLG_H__

#include <wx/wx.h>
#include <vector>
#include <atomic>
#include <stdint.h>
#include <portaudio.h>

class MyPanel;
class Proph2000;
class Audio;
class ThemedButton;
class RecordView;
class SampleHost;

// Record from an audio input (your interface) straight into a sample slot: watch the level, record, then trim the silence,
// normalise, pick the Prophet's sample rate, hear the result as the Prophet will play it, and keep it (one undoable step).
class RecordDlg : public wxDialog
{
public:
   RecordDlg(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, int sound, SampleHost *host = NULL);   // host: the Studio 440 pads
   ~RecordDlg();
   bool kept() const { return m_kept; }

   // called from the audio thread
   void feed(const float *in, unsigned long frames);
   float peak() const { return m_peak.load(); }
   unsigned frames() const { return m_n.load(); }
   const std::vector<float> &buffer() const { return m_buf; }

private:
   MyPanel *m_main;
   Proph2000 *m_proph;
   SampleHost *m_host; bool m_ownHost;
   Audio *m_audio;
   int m_sound;
   bool m_kept, m_rec;
   PaStream *m_stream;
   double m_devRate;
   int m_chans, m_pick;                               // channels the device offers, which one (or -1: 1+2 mixed) to record
   std::vector<int> m_dev;                            // PortAudio device index behind each entry of the device choice
   std::vector<float> m_buf;                          // the take, mono, at the device's rate
   std::atomic<unsigned> m_n;
   std::atomic<float> m_peak;
   std::vector<int> m_dest;
   std::vector<uint16_t> m_words;                     // the processed take, as the Prophet will hold it
   unsigned m_hz;
   bool m_fits;

   wxChoice *m_devChoice, *m_chanChoice, *m_rateChoice, *m_destChoice;
   wxCheckBox *m_trim, *m_norm;
   wxTextCtrl *m_name;
   wxStaticText *m_time, *m_info;
   ThemedButton *m_recBtn, *m_hear, *m_keep;
   RecordView *m_view;
   wxTimer m_timer;

   void fillChannels(void);
   void toggle(void);
   bool openStream(wxString &why);
   void closeStream(void);
   void process(void);
   void play(void);
   void commit(void);
   void tick(void);
};

#endif
