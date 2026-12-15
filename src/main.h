#include "themedwidgets.h"
#ifndef __MAINH__
#define __MAINH__

//#include <wx/wupdlock.h>

#ifdef __WXMAC__
   #define MAIN_WINDOW_WIDTH 1265
   #define MAIN_WINDOW_HEIGHT 865
#else
   #define MAIN_WINDOW_WIDTH 1015
   #define MAIN_WINDOW_HEIGHT 705
#endif

#ifdef P2K_PERSONAL_DRUMS
#define VERSION_STR "Version 2.1 (personal build)"
#else
#define VERSION_STR "Version 2.0"
#endif


class MyThread;
class MyPanel;
class MIDI;
class Proph2000;
class MySoundParam;
class MyMapParam;
class MyPresetParam;
class Samples;
class MIDIKeyboardDlg;
class wxNotebookEvent;
class CfgDlg;
class Audio;
class About;
class WaveGen;
class SoundSelectionPanelImpl;
class SoundSelectionBar;
class wxNotebook;
class Logger;
class MyFrame;


// Define a new application type
class MyApp: public wxApp
{
public:
    bool OnInit();

private:
   MyFrame *frame;
};

// Define a new frame type
class MyFrame: public wxFrame
{
public:
    MyFrame(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize, long style = wxDEFAULT_FRAME_STYLE, const wxString& name = wxT("frame"));
   ~MyFrame();

   void transferStarted(void);
   void transferEnded(void);
   void enableTransfer2ProphetControls(bool flag);
   void setMemoryOverloaded(bool flag) { m_memory_overloaded = flag; };
   uint8_t getFontSize(void) const { return m_font_size; };
   void setFontSize(uint8_t size) { m_font_size = size; };
   void updateMenuState(Proph2000 *proph);
   void setMemoryMenu(bool expansion);
   void askMemoryIfFirstRun(void);

private:
   MyPanel *m_panel;
   wxMenuItem *m_online_update_menuitem;
   wxMenuBar* m_menubar;
   wxLogWindow *m_log_window;
   About *m_about;
   Logger *m_log;
   bool m_memory_overloaded;
   uint8_t m_font_size;

   void OnMIDIKeyboard(wxCommandEvent& event);
   void OnStereoMode(wxCommandEvent& event);
   void OnOnlineUpdate(wxCommandEvent& event);
   void OnExtendedMemory(wxCommandEvent& event);
   void OnShowLog(wxCommandEvent& event);
   void OnDiscard(wxCommandEvent& event);
   void OnTx2PC(wxCommandEvent& event);
   void OnTx2Prophet(wxCommandEvent& event);
   void OnShow440(wxCommandEvent& event);
   void OnGetParameter(wxCommandEvent& event);
   void OnUpdateAllParameter(wxCommandEvent& event);
   void OnLoad(wxCommandEvent& event);
   void OnSave(wxCommandEvent& event);
   void OnImportDisk(wxCommandEvent& event);
   void OnExportDisk(wxCommandEvent& event);
   void OnUndo(wxCommandEvent& event);
   void OnGenPresets(wxCommandEvent& event);
   void OnBlend(wxCommandEvent& event);
   void OnRecord(wxCommandEvent& event);
   void OnS440(wxCommandEvent& event);
   void OnScene(wxCommandEvent& event);
   void OnRxHandshake(wxCommandEvent& event);
   void OnNackResend(wxCommandEvent& event);
   void OnDrumSynth(wxCommandEvent& event);
   void OnRedo(wxCommandEvent& event);
   void OnUpdateUndo(wxUpdateUIEvent& event);
   void OnUpdateRedo(wxUpdateUIEvent& event);
   void OnCharHook(wxKeyEvent& event);
   void OnCompareFile(wxCommandEvent& event);
   void OnConfig(wxCommandEvent& event);
   void OnIntelligentLoopPoints(wxCommandEvent& event);
   void OnAbout(wxCommandEvent& event);
   void OnAbort(wxCommandEvent& event);
   void OnPanic(wxCommandEvent& event);
   void OnApplyParameterToAll(wxCommandEvent& event);
   void OnHelp(wxCommandEvent& event);
   void OnTextSize(wxCommandEvent& event);
   void OnAccessibility(wxCommandEvent& event);
   void OnGo(wxCommandEvent& event);
   void syncAccessibilityMenus(void);
   void OnDropFiles(wxDropFilesEvent &event);
#ifdef __WXMAC__
   void OnClose(wxCloseEvent &event);
#endif
   void OnSizeEvent(wxSizeEvent& event);  
   void OnZoom(wxCommandEvent& event);
   void OnSaveWindowTimer(wxTimerEvent& event);
public:
   bool exportBlankDisk(const wxString &path, bool extended_memory, std::string &msg);
   void devOpenDesigner();
   void devSample();
   void applyReceiveDefaults();
   void devAutomap();
   void refreshSendButton();
   void devAutomapMono();
   void devNudge();
   void devImport();
   bool exportBlankDiskRaw(const wxString &path, bool extended_memory, std::string &msg);
private:
   wxTimer m_save_timer;
   wxMenu *m_sizeMenu;
   bool m_firstRun;

    DECLARE_EVENT_TABLE()
};

class MyPanel : public wxScrolledWindow
{
public:
    MyPanel(wxFrame *frame, int x, int y, int w, int h, MyFrame *topframe, Logger *log);
    ~MyPanel();

   void handler(void);
   void transferFinished(bool closemidi);
   
   void saveConfig(void);

   void MIDIkeyboardDialog(void);

   void updateGUI(void);
   void setOnlineUpdateActive(bool flag);
   bool getOnlineUpdateActive(void) const { return m_onlineupdate_active; };
   void setExtendedMemory(bool flag);
   void setIntelligentLoopPoints(bool flag);

   void enableTransfer2ProphetControls(bool flag);
   
   void updateWaveView(void);
   void resetWaveViewZoom(void);

   void applyParameterToAll(bool flag);
   void OnDiscard(void);
   void devOpenDesigner(void);
   void devSample(void);
   void devAutomap(void);
   void refreshSendButton(bool enabled);
   void devAutomapMono(void);
   void devNudge(void);
   void devImport(void);
   bool exportCurrentDisk(const wxString &path, bool extended_memory, std::string &msg);
   bool exportBlankDisk(const wxString &path, bool extended_memory, std::string &msg);
   void OnTx2PC(void);
   void OnTx2Prophet(void);
   void OnGetParameter(void);
   void OnUpdateAllParameter(void);
   void OnLoad(void);
   void OnSave(void);
   void OnImportDisk(void);
   void OnExportDisk(void);
   void undo(void);
   void redo(void);
   bool canUndo(void) const;
   bool canRedo(void) const;
   void markDirty(bool d);
   bool isDirty(void) const { return m_dirty; }
   bool confirmLeave(void);          // false if the user cancels
   bool dropOnDrums(const wxArrayString &files);
   bool dropOnS440(const wxArrayString &files);
   void openSequencerDisk(const wxString &path);
   static bool show440Wanted(void);
   void setShow440(bool on);
   bool s440Busy(void);
   void abortS440(void);
   void dropOnSamples(const wxArrayString &files);
   void backupBeforeSend(void);
   void backup(const wxString &tag);
   void openGenPresets(void);
   void openDrumSynth(void);
   void beginUndoStep(std::function<void()> undoFn, std::function<void()> redoFn);
   bool deleteSelection(void);       // Backspace / Delete: removes what is selected on the current page
   bool renameSelection(void);       // Enter on the Samples page
   void openSampleEditor(uint8_t sound);
   void openBlend(void);
   void openEq(void);
   void openRecord(void);
   void openStudio440(void);
   void importDiskFile(const wxString &path);
   void OnConfig(void);
   void OnAbort(void);
   void panic(void);
   void OnCompareFile(void);
   void OnStereoMode(bool flag);
   
#ifdef __WXMAC__
   void refreshNotebook(void);
#endif

   void load(const char *filename);

   void activatePreset(uint8_t preset_u8);

   void activateSoundOnGui(uint8_t sound_u8);
   void activateMapOnGui(uint8_t map_u8);

   bool getTransferInProgress(void) const { return m_transfer_in_progress; };

   void transferStarted(void);
   void transferEnded(void);

   void setRXHandshake(bool flag);
   void setNackResend(bool flag);

   void OnSizeEvent(uint16_t w, uint16_t h);  
   wxString helpTopic(void);
   void selectMainTab(int n);
   void setMemoryExpansion(bool flag);
   void askMemory(void);
   double getZoom(void) const { return m_zoom; }
   double getUserScale(void) const { return m_user_scale; }
   void setUserScale(double s) { m_user_scale = s; }
   bool getFitMode(void) const { return m_fit_mode; }
   void setFitMode(bool f) { m_fit_mode = f; }
   wxSize getBaseSize(void) const { return m_orig_window_size; }

   void soundNoteBookChanged(uint8_t selection);

   DECLARE_EVENT_TABLE()
private:
   MyFrame *m_topframe;
   Logger *m_log;
   MIDI *m_midi;
   Audio *m_audio;
   Samples *m_samples;
   class DrumBuilder *m_drums;
   class Studio440Panel *m_s440;
   class Studio440Tab *m_s440tab;
   class Sequencer440 *m_seq;
   class UndoStack *m_undo;
   bool m_dirty;
   Proph2000 *m_proph;
   MyThread *m_thread;
   MySoundParam *m_sound_param;
   MyMapParam *m_map_param;
   MyPresetParam *m_preset_param;
   MIDIKeyboardDlg *m_midikeyboard;
   CfgDlg *m_cfg_dlg;
   WaveGen *m_wavegen;
   wxRadioBox *m_map_select;
   wxRadioBox *m_preset_select;
   SoundSelectionBar *m_sound_selection;
   wxNotebook *m_notebook;
   bool m_onlineupdate_active;
   bool m_transfer_in_progress;
   wxSize m_orig_window_size;
   wxSize m_normal_window_size;
   double m_zoom;
   double m_user_scale;
   bool m_fit_mode;
   bool m_handle_size_events;

   void initStereoModeDefaults(void);

   void OnGetParameter(wxCommandEvent& event);
   void OnMainNotebookChanged(wxNotebookEvent& event);
   void OnPresetChanged(wxNotebookEvent& event);
   void OnSoundTabChanged(wxCommandEvent& event);
   void OnIdle(wxIdleEvent &event);
   

   wxPanel *createSoundPanel(wxWindow *parent);
   wxPanel *createMapPanel(wxWindow *parent);
   wxPanel *createPresetPanel(wxWindow *parent);
   wxPanel *createSamplesPanel(wxWindow *parent);

};


#endif

