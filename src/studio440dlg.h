#ifndef __STUDIO440DLG_H__
#define __STUDIO440DLG_H__

#include <wx/wx.h>
#include <wx/scrolwin.h>
#include <wx/listctrl.h>
#include <wx/spinctrl.h>
#include <vector>
#include <deque>
#include <mutex>
#include <thread>
#include <atomic>
#include <memory>
#include <stdint.h>
#include "disk440.h"

class MyPanel;
class Proph2000;
class Audio;
class MIDI;
class ThemedButton;
class Lcd440;
class PadGrid440;
class Stepper440;
class KitBuilder440;
class Map440;
class SampleEditor440;
class SampleHost;
class PadHost440;

// The Studio 440 tab: Studio 440 over MIDI: list its sample slots (1-32), fetch them with the standard MIDI Sample Dump (repeating passes until every packet is
// whole), hear them, save them as WAV, or put them into a Prophet sample slot.
class Studio440Panel : public wxScrolledWindow
{
public:
   Studio440Panel(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, MIDI *midi);
   ~Studio440Panel();
   void refreshDest(void);                            // the Prophet slot list (empty/replace), when the tab is shown
   void autoScan(void);
   void openDisk(void);                               // choose a disk image and show its sounds
   void openDiskPath(const wxString &path);
   bool dropFiles(const wxArrayString &files, int pad = 0);   // audio files go onto pads, a disk image is opened
   void importFiles(const wxArrayString &files, int startPad);
   void saveAllWav(void);                                            // every pad with a sound, one WAV file each, into a folder
   void importDialog(void);
   void relayout(void) { Layout(); FitInside(); }
   bool busy(void) const { return m_busy; }
   void abortTransfer(void);                          // stop a running transfer safely: the 440 is told to cancel, not left waiting
   void showStep(int i);                              // 0 load sounds, 1 edit, 2 send or save
   int step(void) const { return m_step; }
   bool isDirty(void) const { return m_dirty; }
   void clearPad(void);
   void revertDisk(void);
   Disk440::Sound &soundParams(int pad);              // the 440 parameters of a pad (the disk's own block in disk mode)
   bool hasSound(int pad) const { return pad >= 1 && pad <= 32 && m_slots[pad].exists; }
   bool padComplete(int pad) const { return pad >= 1 && pad <= 32 && m_slots[pad].complete; }
   int padWords(int pad) const { return m_slots[pad].words; }
   int padHz(int pad) const { return m_slots[pad].hz; }
   bool diskMode(void) const { return m_diskMode; }
   bool kitMode(void) const { return m_compose; }
   const Disk440::Disk &disk(void) const { return m_disk; }
   int selectedPad(void) const { return selected(); }
   void selectPad(int p);
   void setPadName(int pad, const std::string &name);
   void audioOnlySend(void);
   unsigned capacityWords(void) const { return m_capacity; }
   void devSend(const std::vector<int> &pads) { startWork([this, pads]() { sendWork(pads); }); }   // developer aid: no dialog
   // ---- for the sample editor ----
   SampleHost *host(void);                                           // the pads as a sample source for EQ, Blend and Record
   Audio *audio(void) const { return m_audio; }
   std::string padNameStd(int pad);
   int padFreeFor(int pad);
   const std::vector<uint16_t> &padData(int pad) const { return m_slots[pad].data; }
   unsigned padRate(int pad) const { return (unsigned)m_slots[pad].hz; }
   uint32_t padPoint(int pad, int field);                            // 0 play start, 1 play end, 2 loop start, 3 loop end: words from the first word
   void setPadPoint(int pad, int field, uint32_t rel, int sets = 2); // sets: 0 = A, 1 = B, 2 = both
   bool padLoopOn(int pad);
   void setPadLoopOn(int pad, bool on);
   bool editPut(int pad, const std::vector<uint16_t> &w, unsigned hz, const std::string &name, std::function<long(long)> mapPoint = nullptr);   // an edit of a pad's audio, undoable
   bool arrangeKit(void);                                            // General-MIDI-style order by name: kicks, snares, claps, hats, toms, percussion, cymbals, the rest
   bool movePad(int from, int to);                                   // drag a sound to another pad (a swap if that one holds a sound)
   bool undoEdit(void);
   bool redoEdit(void);
   bool canUndoEdit(void) const { return !m_undoSteps.empty(); }
   bool canRedoEdit(void) const { return !m_redoSteps.empty(); }
   bool kitFromDisk(void);                                           // editing audio turns an open disk into a kit (saved by re-packing on the disk as base)
   void markEdited(void);                             // parameter edit made elsewhere (Kit Builder)
   void kitSaveAs(int mode = 0);                      // 0: a NEW disk image; 1: write into an EXISTING image (a backup copy is made first)

private:
   struct Slot { bool known = false, exists = false, complete = false; int words = 0, hz = 0, loopStart = 0, loopEnd = 0, loopType = 127; std::vector<uint16_t> data; std::string name; std::vector<uint16_t> orig; unsigned origHz = 0; Disk440::Sound prm; bool prmSet = false; };
   MyPanel *m_main; Proph2000 *m_proph; Audio *m_audio; MIDI *m_midi;
   Slot m_slots[33];
   PadGrid440 *m_pads;
   wxChoice *m_rate, *m_dest, *m_inCh, *m_outCh;
   void applyPorts(void);
   Lcd440 *m_lcd;
   ThemedButton *m_open, *m_clear, *m_saveKit, *m_saveInto, *m_baseBtn, *m_next0, *m_next1, *m_back1, *m_back2, *m_midiBtn;
   Stepper440 *m_stepper; KitBuilder440 *m_kit; wxPanel *m_page[3]; int m_step; bool m_visitedEdit, m_outputDone;
   wxSizer *m_portsRow; wxSizer *m_liveCard;
   void updateStepper(void);
   void guide(void);
   void advanceAfterLoad(void);
   bool m_dirty, m_compose, m_holdInfo;
   struct EditStep { int pad = 0; Slot before, after; int pad2 = 0; Slot before2, after2; std::vector<Slot> all0, all1; };   // all0/all1: the whole kit before/after (auto-arrange)
   std::vector<EditStep> m_undoSteps, m_redoSteps;
   PadHost440 *m_hostObj;
   Disk440::Disk m_base;                                             // the disk a kit was made from (used as the base when saved)
   void clearHistory(void) { m_undoSteps.clear(); m_redoSteps.clear(); }
   Map440 *m_map;
   wxChoice *m_mem;
   wxCheckBox *m_trim, *m_norm;
   ThemedButton *m_import, *m_clearPad, *m_arrange;
   unsigned m_capacity;
   void refreshMap(void);
   bool sdsSend(int pad, wxString &why);
   void sendWork(const std::vector<int> &pads);
   ThemedButton *m_sendAudio;
   void rerate(void);
   bool fillPad(int pad, const std::vector<uint16_t> &orig, unsigned origHz, const std::string &name, wxString &why, bool raw = false);
   void fromProphet(void);
   void allToProphet(void);
   bool resampleForProphet(const Slot &sl, std::vector<uint16_t> &words, unsigned &hz);
   bool startKit(void);
   ThemedButton *m_fromProph, *m_allToProph;
   wxString slotName(int s);
   void loadEditValue(void) {}
   void saveDiskAs(void);
   void updateBaseLabel(void);
   void saveBlankDisk(void);                                            // every pad with a sound, one WAV file each, into a folder
   void exportSequences(const wxString &path);                       // a sequence disk: its sequences as standard MIDI files
   wxStaticText *m_baseLabel;
   bool confirmDiscard(void);
   Disk440::Disk m_disk;
   bool m_diskMode;
   wxString m_diskFile;
   void leaveDisk(void);
   void clearAll(void);
   void showParams(void) {}
   ThemedButton *m_scan, *m_fetch, *m_fetchAll, *m_save, *m_saveAllWav, *m_send, *m_stop;
   std::mutex m_mx; std::deque<std::vector<unsigned char>> m_q; std::vector<unsigned char> m_cur;
   std::thread m_thread; std::atomic<bool> m_cancel, m_busy;
   std::shared_ptr<std::atomic<bool>> m_alive;

   void onBytes(const std::vector<unsigned char> &b);
   void flush(void);
   bool wait(std::vector<unsigned char> &m, int ms);
   void send(const std::vector<unsigned char> &m);
   bool header(int s, std::vector<unsigned char> &h);
   void scanWork(void);
   void fetchWork(const std::vector<int> &slots);
   bool fetchOne(int s);
   void startWork(std::function<void()> fn);
   void post(std::function<void()> fn);
   void refreshRow(int s);
   void setStatus(const wxString &t);
   void setInfo(const wxString &t);
   void refreshAll(void);
   void setBusy(bool b, const wxString &text);
   int selected(void) const;
   void updateButtons(void);
   void hear(void);
   void saveWav(void);
   void sendToProphet(void);
};

#endif
