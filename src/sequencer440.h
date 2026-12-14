#ifndef __SEQUENCER440_H__
#define __SEQUENCER440_H__

// The Sequencer tab: the 440's sequences as a drum grid you can play and edit, saved back to a sequence disk the 440 loads (or as MIDI files).
// Sounds come from the pads of the Studio 440 tab, so what you hear is your own kit.

#include <wx/wx.h>
#include <wx/scrolwin.h>
#include <vector>
#include <string>
#include <memory>
#include "seq440.h"

class MyPanel;
class Audio;
class Studio440Panel;
class Lcd440;
class ThemedButton;

class SeqGrid440;

class Sequencer440 : public wxScrolledWindow
{
public:
   Sequencer440(wxWindow *parent, MyPanel *main, Studio440Panel *s440, Audio *audio);
   ~Sequencer440();
   bool openDisk(const wxString &path);                         // a 440 sequence disk (.hfe/.img)
   bool isDirty(void) const { return m_dirty; }
   void stopPlayback(void);

   // used by the grid
   Seq440::Sequence *cur(void) { return m_cur >= 0 && m_cur < (int)m_seqs.size() && !m_seqs[m_cur].empty ? &m_seqs[m_cur] : NULL; }
   int resolutionClicks(void) const;
   const std::vector<int> &rows(void) const { return m_rows; }
   wxString soundName(int sound) const;
   void setHitVelocity(int sound, long cell, int velocity);               // makes the hit if it is not there; 5-bit velocity
   void toggleHit(int sound, long click, bool velocityOnly, int paint);   // paint: 0 toggle, 1 set on, 2 set off
   void beginEdit(void);                                                  // one undo step
   void edited(void);
   double playPosition(void) const;
   bool hasSample(int sound) const;                                       // does this sound have a sample on the pads
   int soundsLoaded(void) const;
   void auditionSound(int sound);                                         // play the sample of one row
   void assignFile(int sound);                                            // load a WAV/AIFF onto this sound                                       // in clicks, -1 when stopped

private:
   MyPanel *m_main; Studio440Panel *m_s440; Audio *m_audio;
   std::vector<Seq440::Sequence> m_seqs; int m_cur; bool m_dirty; std::string m_bank; wxString m_diskFile;
   std::vector<int> m_rows;                                     // sounds shown as rows (0-31), ascending
   std::vector<std::vector<Seq440::Sequence>> m_undo, m_redo;
   SeqGrid440 *m_grid; Lcd440 *m_lcd; wxListBox *m_list; wxTextCtrl *m_name; wxSpinCtrl *m_bars, *m_tempo, *m_num; wxChoice *m_denom, *m_res, *m_addRow, *m_view;
   ThemedButton *m_loadSounds; wxStaticText *m_kitText;
   ThemedButton *m_play, *m_stop, *m_new, *m_dup, *m_del, *m_open, *m_save, *m_midi, *m_undoB, *m_redoB, *m_clear, *m_hide;
   wxTimer m_timer; bool m_playing; double m_playStart; std::vector<uint16_t> m_mix; unsigned m_mixHz; long m_mixClicks;
   bool m_loading;

   void refreshList(void); void refreshProps(void); void refreshRows(bool addUsed); void info(void);
   void selectSeq(int i); void newSeq(void); void dupSeq(void); void delSeq(void);
   void play(void); void renderMix(void); void restartIfPlaying(void);
   void saveDisk(void); void exportMidi(void);
   void undo(void); void redo(void); void updateButtons(void);
   void applyProps(void);
};

#endif
