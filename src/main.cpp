#include <iostream>
#include <string>
#include <list>
#include <map>
using namespace std;

#ifndef __WXMAC__
    //#include <windows.h>
#endif

#include <stdio.h>

#include <wx/wx.h>
#include <wx/string.h>
#include <wx/file.h>
#include <wx/spinctrl.h>
#include <wx/notebook.h>
#include <wx/stdpaths.h>
#include <wx/wupdlock.h>
#include <wx/display.h>
#include <wx/config.h>
#include <wx/filename.h>
#include <wx/dir.h>
#include <wx/filefn.h>

#include "GUILayout.h"

#include "types.h"
#include "thread.h"
#include "main.h"
#include "undo.h"
#include "genpresets.h"
#include "blenddlg.h"
#include "eqdlg.h"
#include "audiofile.h"
#include "recorddlg.h"
#include "studio440dlg.h"
#include "sequencer440.h"
#include "studio440tab.h"
#include "kitbuilder440.h"
#include "drumbuilder.h"
#include "hexpanel.h"
#include "zoomhost.h"
#include "help.h"
#include "memory.h"
#include "transferdlg.h"
#include "MIDI.h"
#include "stopwatch.h"
#include "proph2000.h"
#include "soundparam.h"
#include "mapparam.h"
#include "presetparam.h"
#include "samples.h"
#include "cfgdlg.h"
#include "midikeyboarddlg.h"
#include "audio.h"
#include "about.h"
#include "wavegenconfig.h"
#include "wavegen.h"
#include "theme.h"
#include "soundselection.h"
#include "proph2000.h"
#include "logger.h"


IMPLEMENT_APP(MyApp)

#define WINDOW_TITLE wxT("Prophet 2012 Plus v2.1")


typedef enum
{
   GUI_IN_DEVICE = 0,
   GUI_OUT_DEVICE,
   GUI_CHANNEL,
   GUI_TX2PC,
   GUI_TX2PROPHET,
   GUI_LOAD,
   GUI_SAVE,
   GUI_MIDIKEYBOARD,
   GUI_ONLINEUPDATE,
   GUI_GETPARAMETER,
   GUI_UPDATE_ALL_PARAMETER,
   GUI_EXTENDEDRAM,
   GUI_DISCARD,
   GUI_SHOWLOG,
   GUI_MAIN_NOTEBOOK_CHANGED,
   GUI_CFG,
   GUI_PRESET_CHANGED,
   GUI_INTELLIGENT_LOOP_POINTS,
   GUI_ABOUT,
   GUI_ABORT,
   GUI_PANIC,
   GUI_MAP_CHANGED,
   GUI_SOUND_TAB_CHANGED,
   GUI_COMPAREFILE,
   GUI_APPLY_PARAMETER_TO_ALL,
   GUI_STEREO_MODE,
   GUI_ZOOM_IN,
   GUI_ZOOM_OUT,
   GUI_ZOOM_RESET,
   GUI_ZOOM_FIT,
   GUI_SIZE_1, GUI_SIZE_2, GUI_SIZE_3, GUI_SIZE_4,
   GUI_HIGH_CONTRAST, GUI_REDUCE_MOTION,
   GUI_GO_SAMPLES, GUI_GO_SOUNDS, GUI_GO_MAPS, GUI_GO_PRESETS, GUI_GO_DRUMS, GUI_GO_S440, GUI_GO_SEQ, GUI_SHOW440,
   GUI_HELP_GUIDE,
   GUI_HELP_MANUAL,
   GUI_HELP_MANUAL_FILE,
   GUI_IMPORT_DISK,
   GUI_EXPORT_DISK,
   GUI_UNDO,
   GUI_REDO,
   GUI_GENPRESETS,
   GUI_DRUMSYNTH,
   GUI_BLEND,
   GUI_RECORD,
   GUI_S440,
   GUI_RX_HANDSHAKE,
   GUI_NACK_RESEND,
   GUI_SCENE_WIZARD,
   GUI_SCENE_MACHINES
} GUI_ID_te;


BEGIN_EVENT_TABLE(MyFrame, wxFrame)
   EVT_MENU(GUI_MIDIKEYBOARD, MyFrame::OnMIDIKeyboard)
   EVT_MENU(GUI_ONLINEUPDATE, MyFrame::OnOnlineUpdate)
   EVT_MENU(GUI_STEREO_MODE, MyFrame::OnStereoMode)
   EVT_MENU(GUI_EXTENDEDRAM, MyFrame::OnExtendedMemory)
   EVT_MENU(GUI_INTELLIGENT_LOOP_POINTS, MyFrame::OnIntelligentLoopPoints)
   EVT_MENU(GUI_DISCARD, MyFrame::OnDiscard)
   EVT_MENU(GUI_TX2PC, MyFrame::OnTx2PC)
   EVT_MENU(GUI_TX2PROPHET, MyFrame::OnTx2Prophet)
   EVT_MENU(GUI_SHOW440, MyFrame::OnShow440)
   EVT_MENU(GUI_GETPARAMETER, MyFrame::OnGetParameter)
   EVT_MENU(GUI_UPDATE_ALL_PARAMETER, MyFrame::OnUpdateAllParameter)
   EVT_MENU(GUI_LOAD, MyFrame::OnLoad)
   EVT_MENU(GUI_SAVE, MyFrame::OnSave)
   EVT_MENU(GUI_COMPAREFILE, MyFrame::OnCompareFile)
   EVT_MENU(GUI_SHOWLOG, MyFrame::OnShowLog)
   EVT_MENU(GUI_CFG, MyFrame::OnConfig)
   EVT_MENU(GUI_ABOUT, MyFrame::OnAbout)
   EVT_MENU_RANGE(GUI_SIZE_1, GUI_SIZE_4, MyFrame::OnTextSize)
   EVT_MENU(GUI_HIGH_CONTRAST, MyFrame::OnAccessibility)
   EVT_MENU(GUI_REDUCE_MOTION, MyFrame::OnAccessibility)
   EVT_MENU_RANGE(GUI_GO_SAMPLES, GUI_GO_SEQ, MyFrame::OnGo)
   EVT_MENU(GUI_HELP_GUIDE, MyFrame::OnHelp)
   EVT_MENU(GUI_HELP_MANUAL, MyFrame::OnHelp)
   EVT_MENU(GUI_HELP_MANUAL_FILE, MyFrame::OnHelp)
   EVT_MENU(GUI_ABORT, MyFrame::OnAbort)
   EVT_MENU(GUI_PANIC, MyFrame::OnPanic)
   EVT_MENU(GUI_IMPORT_DISK, MyFrame::OnImportDisk)
   EVT_MENU(GUI_EXPORT_DISK, MyFrame::OnExportDisk)
   EVT_MENU(GUI_UNDO, MyFrame::OnUndo)
   EVT_MENU(GUI_GENPRESETS, MyFrame::OnGenPresets)
   EVT_MENU(GUI_DRUMSYNTH, MyFrame::OnDrumSynth)
   EVT_MENU(GUI_BLEND, MyFrame::OnBlend)
   EVT_MENU(GUI_RECORD, MyFrame::OnRecord)
   EVT_MENU(GUI_S440, MyFrame::OnS440)
   EVT_MENU(GUI_RX_HANDSHAKE, MyFrame::OnRxHandshake)
   EVT_MENU(GUI_NACK_RESEND, MyFrame::OnNackResend)
   EVT_MENU(GUI_SCENE_WIZARD, MyFrame::OnScene)
   EVT_MENU(GUI_SCENE_MACHINES, MyFrame::OnScene)
   EVT_MENU(GUI_REDO, MyFrame::OnRedo)
   EVT_UPDATE_UI(GUI_UNDO, MyFrame::OnUpdateUndo)
   EVT_UPDATE_UI(GUI_REDO, MyFrame::OnUpdateRedo)
   EVT_CHAR_HOOK(MyFrame::OnCharHook)
   EVT_MENU(GUI_ZOOM_IN, MyFrame::OnZoom)
   EVT_MENU(GUI_ZOOM_OUT, MyFrame::OnZoom)
   EVT_MENU(GUI_ZOOM_RESET, MyFrame::OnZoom)
   EVT_MENU(GUI_ZOOM_FIT, MyFrame::OnZoom)
   EVT_TIMER(wxID_ANY, MyFrame::OnSaveWindowTimer)
   EVT_MENU(GUI_APPLY_PARAMETER_TO_ALL, MyFrame::OnApplyParameterToAll)
   EVT_DROP_FILES(MyFrame::OnDropFiles)
   EVT_SIZE(MyFrame::OnSizeEvent)
#ifdef __WXMAC__
   EVT_CLOSE(MyFrame::OnClose)
#endif
END_EVENT_TABLE()

FILE *configfile;

wxString argfilename;

// `Main program' equivalent, creating windows and returning main app frame
bool MyApp::OnInit()
{
   // Idle events and UI-update events walk every control in the window each time they fire; the worker thread wakes the loop about 50 times a second,
   // which cost a fifth of a core doing nothing. Only the windows that ask for them (the main panel, which runs the MIDI handlers) get them now.
   wxIdleEvent::SetMode(wxIDLE_PROCESS_SPECIFIED);
   wxUpdateUIEvent::SetMode(wxUPDATE_UI_PROCESS_SPECIFIED);
   Theme::forceDarkAppearance();
   SetAppName(wxT("Prophet2012"));
   SetVendorName(wxT("Prophet2012"));
   if(argc == 2)
   {
      argfilename = argv[1];
      wxString lowerarg = argfilename.Lower();
      if(lowerarg.find(".p2k") == wxString::npos && !lowerarg.EndsWith(".hfe") && !lowerarg.EndsWith(".img") && !lowerarg.EndsWith(".ima"))
      {
         argfilename = "";
      }
   }

// wxSystemOptions::SetOption(wxT("msw.notebook.themed-background"), 0);
    // Create the main frame window
#ifdef __WXMAC__
   frame = new MyFrame((wxFrame *) NULL, wxID_ANY, WINDOW_TITLE, wxDefaultPosition, wxSize(MAIN_WINDOW_WIDTH, MAIN_WINDOW_HEIGHT), wxRESIZE_BORDER | wxMAXIMIZE_BOX | wxMINIMIZE_BOX | wxSYSTEM_MENU | wxCAPTION | wxCLOSE_BOX /*| wxCLIP_CHILDREN*/);
#else
   frame = new MyFrame((wxFrame *) NULL, wxID_ANY, WINDOW_TITLE, wxDefaultPosition, wxSize(MAIN_WINDOW_WIDTH, MAIN_WINDOW_HEIGHT), wxRESIZE_BORDER | wxMINIMIZE_BOX | wxSYSTEM_MENU | wxCAPTION | wxCLOSE_BOX /*| wxCLIP_CHILDREN*/);
#endif

    Theme::apply(frame);
    {
       // start as large as comfortably fits the screen (hi-res friendly), keeping the layout's aspect ratio
       wxRect area = wxDisplay(wxDisplay::GetFromWindow(frame) == wxNOT_FOUND ? 0 : wxDisplay::GetFromWindow(frame)).GetClientArea();
       double s = wxMin(area.width * 0.9 / MAIN_WINDOW_WIDTH, area.height * 0.9 / MAIN_WINDOW_HEIGHT);
       if(s > 2.0) s = 2.0;
       if(s > 1.0)
          frame->SetSize(wxSize((int)(MAIN_WINDOW_WIDTH * s), (int)(MAIN_WINDOW_HEIGHT * s)));
       frame->Centre(wxBOTH);

       // restore the last window geometry if it is still on a connected display
       wxConfigBase *cfg = wxConfigBase::Get();
       long x, y, w, h;
       if(cfg->Read(wxT("/Window/X"), &x) && cfg->Read(wxT("/Window/Y"), &y) &&
          cfg->Read(wxT("/Window/ClientW"), &w) && cfg->Read(wxT("/Window/ClientH"), &h) && w >= 300 && h >= 200)
       {
          if(wxDisplay::GetFromPoint(wxPoint(x + 40, y + 40)) != wxNOT_FOUND)
          {
             frame->SetClientSize(wxSize(w, h));
             frame->Move(x, y);
          }
       }
    }

    // Show the frame
    frame->Show(true);
    if(const char *out = getenv("P2K_EXPORT_NULL"))   // developer aid: write a blank (null) disk image and quit
    {
       wxString path = wxString::FromUTF8(out);
       std::string msg;
       bool ok = frame->exportBlankDisk(path, getenv("P2K_NULL_512") != NULL, msg);
       fprintf(stderr, "export null disk: %s (%s)\n", ok ? "ok" : "FAILED", msg.c_str());
       frame->CallAfter([]() { wxTheApp->ExitMainLoop(); });
    }
    if(getenv("P2K_AUTOMAP_SHOW"))   // developer aid: automap 5 mono zones and stay open
       frame->CallAfter([this]() { frame->devAutomapMono(); });
    if(const char *out = getenv("P2K_AUTOMAP_TEST"))   // developer aid: automap 5 octaves, export a disk image, quit
    {
       frame->devAutomap();
       std::string msg;
       bool ok = frame->exportBlankDiskRaw(wxString::FromUTF8(out), getenv("P2K_NULL_512") != NULL, msg);
       fprintf(stderr, "automap test export: %s (%s)\n", ok ? "ok" : "FAILED", msg.c_str());
       frame->CallAfter([]() { wxTheApp->ExitMainLoop(); });
    }
    if(const char *sp = getenv("P2K_SKULL_PNG"))   // developer aid: write a large skull picture and quit
    {
       fprintf(stderr, "skull preview: %s\n", HexPanel::saveSkullPreview(wxString::FromUTF8(sp)) ? "ok" : "FAILED");
       exit(0);
    }
    if(getenv("P2K_IMPORT_FILE"))   // developer aid: open the Import window with this file loaded
       frame->CallAfter([this]() { frame->devImport(); });
    if(getenv("P2K_NUDGE"))   // developer aid: move map sliders programmatically
       frame->CallAfter([this]() { frame->devNudge(); });
    if(getenv("P2K_DESIGNER"))   // developer aid: open the wave designer at start
       frame->CallAfter([this]() { frame->devOpenDesigner(); });
    if(const char *m = getenv("P2K_TRANSFER_DEMO"))   // developer aid: show the transfer window
    {
       TransferDlg *d = new TransferDlg();
       d->Update(35, wxString::FromUTF8(m));
       d->Show();
    }
    if(getenv("P2K_DEV_SAMPLE") || getenv("P2K_DEV_OPEN"))   // developer aid: put this file into sample 1 (as is, at 31.25 kHz); P2K_DEV_OPEN=eq|blend|record opens that window
       frame->CallAfter([this]() { frame->devSample(); });
    if(getenv("P2K_TRANSFER_RUN"))   // developer aid: play a fake transfer of eight samples in the Transfer window (for making a demo movie)
    {
       TransferDlg *d = new TransferDlg();
       static unsigned w[16] = { 20, 14, 30, 9, 24, 16, 12, 22, 0, 0, 0, 0, 0, 0, 0, 0 };
       d->setSampleWeights(w);
       d->Update(0, wxT("Sending sample #1 over MIDI... slow"));
       d->Show();
       wxTimer *t = new wxTimer();
       static int tick = 0;
       t->Bind(wxEVT_TIMER, [d, t](wxTimerEvent &) {
          const int per = 75;                              // 75 ticks of 40 ms = 3 s a sample
          int n = tick / per, within = tick % per;
          if(n >= 8) { d->Update(100, wxT("Sending sample #8 over MIDI... slow")); t->Stop(); return; }
          d->Update(within * 100 / (per - 1), wxString::Format(wxT("Sending sample #%d over MIDI... slow"), n + 1));
          tick++;
       });
       t->Start(40);
    }
    frame->CallAfter([this]() { frame->applyReceiveDefaults(); });
    frame->CallAfter([this]() { frame->askMemoryIfFirstRun(); });
    if(const char *h = getenv("P2K_HELP"))   // developer aid: open the Workflow Guide at a topic
       frame->CallAfter([this, h]() { Help::showGuide(frame, wxString::FromUTF8(h)); });
    if(getenv("P2K_ABOUT"))   // developer aid: open the About box at start
       frame->CallAfter([this]() { wxCommandEvent e(wxEVT_MENU, GUI_ABOUT); frame->GetEventHandler()->ProcessEvent(e); });

    SetTopWindow(frame);

    return true;
}




/* XPM */
static char *logo[] = {
/* columns rows colors chars-per-pixel */
"16 16 16 1",
"  c #040204",
". c #048284",
"X c #848284",
"o c #FCFAFC",
"O c #FC0204",
"+ c #BCBABC",
"@ c black",
"# c black",
"$ c black",
"% c black",
"& c black",
"* c black",
"= c black",
"- c black",
"; c black",
": c black",
/* pixels */
"..XXXXXXXXXX....",
"..Xooo+oo+oXX...",
"..Xooo+oo+oXoX..",
"..X++++++++    .",
"..XoXXOOOOOX+o .",
"..XoXXOOX+OO+o .",
"..X+++OO++OO++ .",
"..XoXXOOX+OO+o .",
"..XoXXOOOOOX+o .",
"..X+++OO++++++ .",
"..XoXXOOX+XX+o .",
"..XoXXOOX+XX+o .",
"..X+++++++++++ .",
"..Xooo+oo+oo+o .",
"..Xooo+oo+oo+o .",
"..             ."
};


// Settings live in the user's Application Support folder so they survive updates and rebuilds of the app bundle.
// (Older versions kept them inside the bundle: such a file is copied over once.)
static wxString configFilePath(void)
{
#ifdef __WXMAC__
   wxString dir = wxStandardPaths::Get().GetUserDataDir();
   wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
   wxString path = dir + wxT("/Prophet2012.cfg");
   if(!wxFileExists(path))
   {
      wxString old = wxStandardPaths::Get().GetExecutablePath();
      old = old.SubString(0, old.rfind("Contents/") + 8);
      old += "Resources/Prophet2012.cfg";
      if(wxFileExists(old))
         wxCopyFile(old, path);
   }
   return path;
#else
   return wxStandardPaths::Get().GetDataDir() + wxT("\\Prophet2012.cfg");
#endif
}

MyFrame::MyFrame(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos, 
                 const wxSize& size, long style, const wxString& name) :
   wxFrame(parent, id, title, pos, size, style, name), m_save_timer(this), m_sizeMenu(NULL), m_firstRun(false), m_memory_overloaded(false),
   m_panel(NULL),
#ifdef __WXMAC__
    m_font_size(12)
#else
    m_font_size(8)
#endif
{
   m_log_window = new wxLogWindow(this, wxT("Log"), false, false);
#if defined(DEBUG_VERSION) && !defined(BURT)
   m_log_window->Show();
#endif
   m_log = new Logger;

   m_log->log(VERSION_STR);

   wxIcon icon(logo);
   SetIcon(icon);
   SetStatusText(wxT("Prophet 2012 Plus - (c) Marius Goebel, Bertil; 2026 James Bell & Claude"));

   DragAcceptFiles(true);

   SetMinSize(wxSize(960, 680));            // the pages lay themselves out; below this they would have to be squeezed
//   SetMinSize(size);   

   wxString cfgfilename = configFilePath();

   configfile = fopen(cfgfilename.mb_str(), "r");
   m_firstRun = (configfile == NULL);

   if(configfile)
   {
      uint8_t t;
      if(fread(&t, 1, 1, configfile) == 1)
      {
         m_font_size = t;
      }
   }
   else
   {
      wxLogMessage("Could not read config file");
   }
   

   SetFont(wxFont(m_font_size, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));

   wxMenu *fileMenu = new wxMenu;
   fileMenu->Append(GUI_LOAD, wxT("&Load"));
   fileMenu->Append(GUI_SAVE, wxT("&Save"));
   fileMenu->AppendSeparator();
   fileMenu->Append(GUI_IMPORT_DISK, wxT("Import Disk Image..."));
   fileMenu->Append(GUI_EXPORT_DISK, wxT("Export Disk Image..."));
   fileMenu->AppendSeparator();
   fileMenu->Append(GUI_DISCARD, wxT("&Discard"));
   fileMenu->AppendSeparator();
#if defined(DEBUG_VERSION)
   fileMenu->Append(GUI_COMPAREFILE, wxT("&Compare with file"));
   fileMenu->AppendSeparator();
#endif
   fileMenu->Append(GUI_ABOUT, wxT("&About"));

   wxMenu *editMenu = new wxMenu;
   editMenu->Append(GUI_UNDO, wxT("&Undo\tCtrl-Z"), wxT("Undo the last change to sounds, maps or presets."));
   editMenu->Append(GUI_REDO, wxT("&Redo\tCtrl-Shift-Z"), wxT("Redo the change you just undid."));

   wxMenu *transferMenu = new wxMenu;
   transferMenu->Append(GUI_TX2PC, wxT("&Transfer to PC"));
   transferMenu->AppendSeparator();
   transferMenu->Append(GUI_TX2PROPHET, wxT("&Transfer to Prophet"));
   transferMenu->AppendSeparator();
   transferMenu->Append(GUI_S440, wxT("Studio &440 Samples..."), wxT("Get samples from a Studio 440 over MIDI and use them on the Prophet."));
   transferMenu->AppendSeparator();
#if defined(DEBUG_VERSION)
   transferMenu->Append(GUI_ABORT, wxT("&Abort"));
   transferMenu->AppendSeparator();
#endif
   transferMenu->Append(GUI_GETPARAMETER, wxT("&Get all parameter"));
   transferMenu->AppendSeparator();
   transferMenu->Append(GUI_UPDATE_ALL_PARAMETER, wxT("&Send all parameter"));
   transferMenu->AppendSeparator();
   transferMenu->Append(GUI_PANIC, wxT("&Send Panic"));
   transferMenu->AppendSeparator();
   transferMenu->AppendCheckItem(GUI_ONLINEUPDATE, wxT("Online"));   

   wxMenu *optionsMenu = new wxMenu;
   optionsMenu->AppendCheckItem(GUI_EXTENDEDRAM, wxT("512KW Memory Expansion Fitted"), wxT("Tick this if your Prophet 2000 has the memory expansion (banks of 256K words)."));
   optionsMenu->AppendCheckItem(GUI_INTELLIGENT_LOOP_POINTS, wxT("Intelligent Loop Points"));
   optionsMenu->AppendCheckItem(GUI_APPLY_PARAMETER_TO_ALL, wxT("Apply parameter changes to all"));
   optionsMenu->AppendCheckItem(GUI_STEREO_MODE, wxT("Stereo mode"));   
   optionsMenu->AppendCheckItem(GUI_RX_HANDSHAKE, wxT("Receive with handshake (slower, more reliable)"), wxT("The Prophet waits for the computer to acknowledge each packet when it sends samples. Try this if receiving keeps retrying."));
   optionsMenu->AppendCheckItem(GUI_NACK_RESEND, wxT("Piece samples together from several passes (experimental)"), wxT("When data packets arrive damaged, keep the good ones and fill the gaps from another pass, instead of restarting the sample each time. Needs handshake. Slower, but gets through."));
   optionsMenu->AppendSeparator();
   optionsMenu->AppendRadioItem(GUI_SCENE_WIZARD, wxT("Transfer animation: Wizard"), wxT("The wizard carrying sample cubes along the keyboard."));
   optionsMenu->AppendRadioItem(GUI_SCENE_MACHINES, wxT("Transfer animation: Macintosh Classic and Prophet 2000"), wxT("A Macintosh Classic sending sample cubes down a MIDI cable to a Prophet 2000."));
   optionsMenu->Check(TransferDlg::scene() == 1 ? GUI_SCENE_MACHINES : GUI_SCENE_WIZARD, true);
   optionsMenu->AppendSeparator();
   optionsMenu->Append(GUI_CFG, wxT("&Config"));  

   wxMenu *viewMenu = new wxMenu;
   viewMenu->Append(GUI_ZOOM_IN, wxT("Zoom &In\tCtrl-="));
   viewMenu->Append(GUI_ZOOM_OUT, wxT("Zoom &Out\tCtrl--"));
   viewMenu->Append(GUI_ZOOM_RESET, wxT("&Actual Size\tCtrl-0"));
   viewMenu->AppendCheckItem(GUI_ZOOM_FIT, wxT("Scale Everything to Fit Window"));
   viewMenu->AppendSeparator();
   {
      wxMenu *sizeMenu = new wxMenu;
      sizeMenu->AppendRadioItem(GUI_SIZE_1, wxT("Standard"));
      sizeMenu->AppendRadioItem(GUI_SIZE_2, wxT("Large"));
      sizeMenu->AppendRadioItem(GUI_SIZE_3, wxT("Larger"));
      sizeMenu->AppendRadioItem(GUI_SIZE_4, wxT("Largest"));
      viewMenu->AppendSubMenu(sizeMenu, wxT("Text && Controls Size"));
      m_sizeMenu = sizeMenu;
   }
   viewMenu->AppendCheckItem(GUI_SHOW440, wxT("Show Studio 440 Tab"), wxT("The Studio 440 is an extra: hide its tab if you do not own one."))->Check(MyPanel::show440Wanted());
   viewMenu->AppendCheckItem(GUI_HIGH_CONTRAST, wxT("High Contrast"));
   viewMenu->AppendCheckItem(GUI_REDUCE_MOTION, wxT("Reduce Motion (still pictures, no flicker)"));
   viewMenu->AppendSeparator();
   viewMenu->Append(GUI_MIDIKEYBOARD, wxT("MIDI Keyboard"));
   viewMenu->AppendSeparator();
   viewMenu->Append(GUI_SHOWLOG, wxT("Show Log"));

   m_menubar = new wxMenuBar( wxMB_DOCKABLE );
   wxMenu *goMenu = new wxMenu;
   goMenu->Append(GUI_GO_SAMPLES, wxT("1  Samples\tCtrl-1"));
   goMenu->Append(GUI_GO_SOUNDS, wxT("2  Sounds\tCtrl-2"));
   goMenu->Append(GUI_GO_MAPS, wxT("3  Maps\tCtrl-3"));
   goMenu->Append(GUI_GO_PRESETS, wxT("4  Presets\tCtrl-4"));
   goMenu->Append(GUI_GO_DRUMS, wxT("5  Drums\tCtrl-5"));
   goMenu->Append(GUI_GO_S440, wxT("6  Studio 440\tCtrl-6"));
   goMenu->Append(GUI_GO_SEQ, wxT("7  Studio 440 Sequencer\tCtrl-7"));

   wxMenu *helpMenu = new wxMenu;
   helpMenu->Append(GUI_HELP_GUIDE, wxT("&Workflow Guide\tF1"));
   helpMenu->AppendSeparator();
   helpMenu->Append(GUI_HELP_MANUAL, wxT("Open the Prophet 2000 &Manual"));
   helpMenu->Append(GUI_HELP_MANUAL_FILE, wxT("Choose my copy of the manual (PDF)..."));

   m_menubar->Append(fileMenu, wxT("&File"));
   m_menubar->Append(editMenu, wxT("&Edit"));
   {
      wxMenu *createMenu = new wxMenu;
      createMenu->Append(GUI_GENPRESETS, wxT("&Generative Presets...\tCtrl-G"), wxT("Design a Bass, Pad, Lead or Ambient sound with its samples, envelopes, map and preset."));
      createMenu->Append(GUI_RECORD, wxT("&Record a Sample...\tCtrl-R"), wxT("Record from your audio interface straight into a sample slot."));
      createMenu->Append(GUI_BLEND, wxT("&Blend Two Samples...\tCtrl-B"), wxT("Combine two samples into one new sound: mix, crossfade or join."));
      createMenu->Append(GUI_DRUMSYNTH, wxT("&Drum Synth (one hit)...\tCtrl-D"), wxT("Synthesise a single drum hit - kick, snare, tom, syn tom, hat, clap or percussion - and send it to a pad on the Drums tab."));
      m_menubar->Append(createMenu, wxT("&Create"));
   }
   m_menubar->Append(transferMenu, wxT("&Transfer"));
   m_menubar->Append(optionsMenu, wxT("&Options"));
   m_menubar->Append(goMenu, wxT("&Go"));
   m_menubar->Append(viewMenu, wxT("&View"));
   m_menubar->Append(helpMenu, wxT("&Help"));
   SetMenuBar(m_menubar);

#ifdef __WXMAC__
   m_panel = new MyPanel(this, pos.x, pos.y, size.GetWidth(), size.GetHeight()-20, this, m_log);
   m_menubar->Check(GUI_ZOOM_FIT, m_panel->getFitMode());
   syncAccessibilityMenus();
#else
   m_panel = new MyPanel(this, pos.x, pos.y, size.GetWidth(), size.GetHeight()-80, this, m_log);
#endif
   
   m_panel->setIntelligentLoopPoints(true);
   m_menubar->Check(GUI_INTELLIGENT_LOOP_POINTS, true);

   if(configfile)
   {
      uint8_t val;
      val = 0;
      fread(&val, 1, 1, configfile);
      if(val)
      {
         m_menubar->Check(GUI_ONLINEUPDATE, true);
         m_panel->setOnlineUpdateActive(true);
      }
      else
      {
         m_menubar->Check(GUI_ONLINEUPDATE, false);
         m_panel->setOnlineUpdateActive(false);
      }

      fread(&val, 1, 1, configfile);
      if(val)
      {
         m_menubar->Check(GUI_EXTENDEDRAM, true);
         m_panel->setExtendedMemory(true);
      }
      else
      {
         m_menubar->Check(GUI_EXTENDEDRAM, false);
         m_panel->setExtendedMemory(false);
      }

      fread(&val, 1, 1, configfile);
      if(val)
      {
         m_menubar->Check(GUI_INTELLIGENT_LOOP_POINTS, true);
         m_panel->setIntelligentLoopPoints(true);
      }
      else
      {
         m_menubar->Check(GUI_INTELLIGENT_LOOP_POINTS, false);
         m_panel->setIntelligentLoopPoints(false);
      }

      fread(&val, 1, 1, configfile);
      if(val)
      {
         m_panel->setRXHandshake(true);
         m_menubar->Check(GUI_RX_HANDSHAKE, true);
      }
      else
      {
         m_panel->setRXHandshake(false);
      }

      fclose(configfile);
   }

   this->CreateStatusBar();

   m_about = new About(this);

   if(argfilename != "")
   {
      wxString lowerarg = argfilename.Lower();
      if(lowerarg.EndsWith(".hfe") || lowerarg.EndsWith(".img") || lowerarg.EndsWith(".ima"))
         m_panel->importDiskFile(argfilename);
      else
         m_panel->load(argfilename.mb_str());
   }

   m_panel->updateGUI();
}

MyFrame::~MyFrame()
{
   delete m_log;
}


void MyFrame::updateMenuState(Proph2000 *proph)
{
   if(proph->getStereoMode())
   {
      m_menubar->Check(GUI_STEREO_MODE, true);
   }
   else
   {
      m_menubar->Check(GUI_STEREO_MODE, false);
   }
}



void MyFrame::OnDropFiles(wxDropFilesEvent &event)
{
   wxString f = event.m_files[0];
   wxArrayString dropped; for(int k = 0; k < event.GetNumberOfFiles(); k++) dropped.Add(event.GetFiles()[k]);
   if(m_panel->dropOnS440(dropped)) return;                                   // the Studio 440 tab takes audio files and disk images itself
   wxString lower = f.Lower();
   if(lower.EndsWith(wxT(".hfe")) || lower.EndsWith(wxT(".img")) || lower.EndsWith(wxT(".ima")))
      m_panel->importDiskFile(f);
   else if(lower.EndsWith(wxT(".wav")) || lower.EndsWith(wxT(".aif")) || lower.EndsWith(wxT(".aiff")) || lower.EndsWith(wxT(".aifc")))
   {
      if(!m_panel->dropOnDrums(dropped)) m_panel->dropOnSamples(dropped);       // the Drums tab fills pads; everywhere else it is a multisample import
   }
   else
      m_panel->load(event.m_files[0].mb_str());
}


void MyFrame::OnApplyParameterToAll(wxCommandEvent& event)
{
   m_panel->applyParameterToAll(event.IsChecked());
}

static const double SIZE_STEPS[4] = { 1.0, 1.2, 1.4, 1.7 };

void MyFrame::OnTextSize(wxCommandEvent& event)
{
   double s = SIZE_STEPS[std::max(0, std::min(3, event.GetId() - GUI_SIZE_1))];
   m_panel->setUserScale(s);
   wxConfigBase::Get()->Write(wxT("/Window/UserScale"), s); wxConfigBase::Get()->Flush();
   wxSize cs = GetClientSize(); m_panel->OnSizeEvent(cs.GetWidth(), cs.GetHeight());
}

void MyFrame::syncAccessibilityMenus(void)
{
   double s = m_panel->getUserScale();
   int best = 0; for(int i = 1; i < 4; i++) if(fabs(SIZE_STEPS[i] - s) < fabs(SIZE_STEPS[best] - s)) best = i;
   if(m_sizeMenu) m_sizeMenu->Check(GUI_SIZE_1 + best, true);
   m_menubar->Check(GUI_HIGH_CONTRAST, Theme::highContrast());
   m_menubar->Check(GUI_REDUCE_MOTION, Theme::reduceMotion());
}

void MyFrame::OnAccessibility(wxCommandEvent& event)
{
   wxConfigBase *c = wxConfigBase::Get();
   if(event.GetId() == GUI_HIGH_CONTRAST) { Theme::setHighContrast(event.IsChecked()); c->Write(wxT("/Access/HighContrast"), event.IsChecked()); }
   else { Theme::setReduceMotion(event.IsChecked()); c->Write(wxT("/Access/ReduceMotion"), event.IsChecked()); }
   c->Flush();
   Refresh(true);
   if(m_panel) { m_panel->updateGUI(); }
}

void MyFrame::OnGo(wxCommandEvent& event) { m_panel->selectMainTab(event.GetId() - GUI_GO_SAMPLES); }

void MyFrame::OnHelp(wxCommandEvent& event)
{
   if(event.GetId() == GUI_HELP_MANUAL) Help::openManual(this);
   else if(event.GetId() == GUI_HELP_MANUAL_FILE) Help::chooseManualFile(this);
   else Help::showGuide(this, m_panel->helpTopic());
}

static wxString show440File() { return wxStandardPaths::Get().GetUserDataDir() + wxT("/show440.txt"); }
bool MyPanel::show440Wanted(void) { FILE *f = fopen(show440File().mb_str(), "r"); if(!f) return true; int c = fgetc(f); fclose(f); return c != '0'; }
void MyPanel::setShow440(bool on)
{
   FILE *f = fopen(show440File().mb_str(), "w"); if(f) { fputc(on ? '1' : '0', f); fclose(f); }
   if(m_notebook) m_notebook->SetPageVisible(5, on);
}
void MyPanel::selectMainTab(int n) { if(m_notebook && n >= 0 && n < 7) { if((n == 5 || n == 6) && !m_notebook->IsPageVisible(5)) { m_notebook->SetPageVisible(5, true); setShow440(true); } if(n == 6) { m_notebook->SetSelection(5); if(m_s440tab) m_s440tab->showSub(1); } else m_notebook->SetSelection(n); } }
void MyPanel::openSequencerDisk(const wxString &path) { if(m_seq) m_seq->openDisk(path); }

wxString MyPanel::helpTopic(void)
{
   switch(m_notebook->GetSelection())
   {
      case 0: return wxT("samples");
      case 1: { static const wxChar *sub[4] = { wxT("loop"), wxT("sampleconfig"), wxT("analogue"), wxT("hex") }; int k = m_sound_param ? m_sound_param->subTab() : 0; return sub[std::max(0, std::min(3, k))]; }
      case 2: return wxT("maps");
      case 4: return wxT("drums");
      case 5: return wxT("samples");
      default: return wxT("presets");
   }
}

void MyFrame::OnAbout(wxCommandEvent& event)
{
   m_about->ShowModal();
}

void MyFrame::OnAbort(wxCommandEvent& event)
{
   m_panel->OnAbort();
}

void MyFrame::OnPanic(wxCommandEvent& event)
{
   m_panel->panic();
}


void MyFrame::OnMIDIKeyboard(wxCommandEvent& event)
{
   m_panel->MIDIkeyboardDialog();
}


void MyFrame::OnOnlineUpdate(wxCommandEvent& event)
{
   m_panel->setOnlineUpdateActive(event.IsChecked());
}


void MyFrame::OnStereoMode(wxCommandEvent& event)
{
   m_panel->OnStereoMode(event.IsChecked());
}

void MyFrame::OnExtendedMemory(wxCommandEvent& event)
{
   m_panel->setExtendedMemory(event.IsChecked());
}

void MyFrame::setMemoryMenu(bool expansion) { if(m_menubar) m_menubar->Check(GUI_EXTENDEDRAM, expansion); }

void MyFrame::askMemoryIfFirstRun(void)
{
   wxConfigBase *c = wxConfigBase::Get();
   if(!m_firstRun || c->ReadBool(wxT("/FirstRun/MemoryAsked"), false)) return;
   Mem::ask(this, false, [this](bool ext) { setMemoryMenu(ext); m_panel->setExtendedMemory(ext); });
   c->Write(wxT("/FirstRun/MemoryAsked"), true); c->Flush();
}


void MyFrame::OnIntelligentLoopPoints(wxCommandEvent& event)
{
   m_panel->setIntelligentLoopPoints(event.IsChecked());
}


void MyFrame::OnShowLog(wxCommandEvent& event)
{
   m_log_window->Show();
}

void MyFrame::OnDiscard(wxCommandEvent& event)
{
   m_panel->OnDiscard();
}


void MyFrame::OnTx2PC(wxCommandEvent& event)
{
   m_panel->OnTx2PC();
}


void MyFrame::OnShow440(wxCommandEvent &event) { m_panel->setShow440(event.IsChecked()); }

void MyFrame::OnTx2Prophet(wxCommandEvent& event)
{
   m_panel->OnTx2Prophet();
}


void MyFrame::OnGetParameter(wxCommandEvent& event)
{
   m_panel->OnGetParameter();
}

void MyFrame::OnUpdateAllParameter(wxCommandEvent& event)
{
   m_panel->OnUpdateAllParameter();
}

void MyFrame::transferStarted(void)
{
   SetStatusText(wxT("Transfer in Progress"));
   m_menubar->Enable(GUI_TX2PC, false);
   m_menubar->Enable(GUI_TX2PROPHET, false);
   m_menubar->Enable(GUI_GETPARAMETER, false);
   m_menubar->Enable(GUI_LOAD, false);
   m_menubar->Enable(GUI_SAVE, false);
   m_menubar->Enable(GUI_DISCARD, false);
   refreshSendButton();
}


void MyFrame::transferEnded(void)
{
   SetStatusText(wxT(""));
   m_menubar->Enable(GUI_TX2PC, true);
   if(!m_memory_overloaded)
   {
      m_menubar->Enable(GUI_TX2PROPHET, true);
   }
   m_menubar->Enable(GUI_GETPARAMETER, true);
   m_menubar->Enable(GUI_LOAD, true);
   m_menubar->Enable(GUI_SAVE, true);
   m_menubar->Enable(GUI_DISCARD, true);
   refreshSendButton();
}

void MyFrame::enableTransfer2ProphetControls(bool flag)
{
   m_menubar->Enable(GUI_TX2PROPHET, flag);
   refreshSendButton();
}

void MyFrame::OnLoad(wxCommandEvent& event)
{
   m_panel->OnLoad();
}

void MyFrame::OnCompareFile(wxCommandEvent& event)
{
   m_panel->OnCompareFile();
}


void MyFrame::OnSave(wxCommandEvent& event)
{
   m_panel->OnSave();
}

// Backspace / Delete remove the selection, Enter renames it - but never while you are typing in a field
void MyFrame::OnCharHook(wxKeyEvent &e)
{
   int k = e.GetKeyCode();
   if(!e.HasModifiers() && (k == WXK_BACK || k == WXK_DELETE || k == WXK_NUMPAD_DELETE || k == WXK_RETURN || k == WXK_NUMPAD_ENTER) && m_panel && !m_panel->getTransferInProgress())
   {
      wxWindow *f = wxWindow::FindFocus();
      bool typing = f && (wxDynamicCast(f, wxTextCtrl) || wxDynamicCast(f, wxComboBox) || wxDynamicCast(f, wxSpinCtrl) || wxDynamicCast(f, wxChoice) ||
                          wxDynamicCast(f, wxOwnerDrawnComboBox));
      if(!typing && f && f->GetParent() && (wxDynamicCast(f->GetParent(), wxSpinCtrl) || wxDynamicCast(f->GetParent(), wxComboBox))) typing = true;
      if(!typing)
      {
         bool handled = (k == WXK_RETURN || k == WXK_NUMPAD_ENTER) ? m_panel->renameSelection() : m_panel->deleteSelection();
         if(handled) return;
      }
   }
   e.Skip();
}

void MyFrame::OnUndo(wxCommandEvent&) { m_panel->undo(); }
void MyFrame::OnGenPresets(wxCommandEvent&) { m_panel->openGenPresets(); }
void MyFrame::OnBlend(wxCommandEvent&) { m_panel->openBlend(); }
void MyFrame::OnRecord(wxCommandEvent&) { m_panel->openRecord(); }
void MyFrame::OnS440(wxCommandEvent&) { m_panel->openStudio440(); }
void MyFrame::OnRxHandshake(wxCommandEvent &e) { m_panel->setRXHandshake(e.IsChecked()); }
void MyFrame::OnNackResend(wxCommandEvent &e) { m_panel->setNackResend(e.IsChecked()); }
// receiving is far more reliable with these two on, so they start on every time (untick them in Options if you ever want the plain behaviour)
void MyFrame::applyReceiveDefaults()
{
   m_panel->setRXHandshake(true); m_panel->setNackResend(true);
   m_menubar->Check(GUI_RX_HANDSHAKE, true); m_menubar->Check(GUI_NACK_RESEND, true);
}
void MyFrame::OnScene(wxCommandEvent &e)
{
   TransferDlg::setScene(e.GetId() == GUI_SCENE_MACHINES ? 1 : 0);
   // show the chosen scene for a moment so it can be judged
   TransferDlg *d = new TransferDlg();
   d->Update(40, wxT("Sending sample #3 over MIDI... slow"));
   d->Show();
   wxTimer *t = new wxTimer(); t->Bind(wxEVT_TIMER, [d, t](wxTimerEvent &) { d->Show(false); d->Destroy(); delete t; }); t->StartOnce(6000);
}
void MyFrame::OnDrumSynth(wxCommandEvent&) { m_panel->openDrumSynth(); }
void MyFrame::OnRedo(wxCommandEvent&) { m_panel->redo(); }
void MyFrame::OnUpdateUndo(wxUpdateUIEvent &e) { e.Enable(m_panel && m_panel->canUndo()); }
void MyFrame::OnUpdateRedo(wxUpdateUIEvent &e) { e.Enable(m_panel && m_panel->canRedo()); }

void MyFrame::OnImportDisk(wxCommandEvent& event)
{
   m_panel->OnImportDisk();
}

void MyFrame::OnExportDisk(wxCommandEvent& event)
{
   m_panel->OnExportDisk();
}

void MyFrame::OnConfig(wxCommandEvent& event)
{
   m_panel->OnConfig();
}


// ---- zoom commands and remembered window geometry ----
void MyFrame::OnZoom(wxCommandEvent& event)
{
   static const double steps[] = { 0.75, 0.9, 1.0, 1.15, 1.3, 1.5, 1.75, 2.0 };
   const int n = sizeof(steps) / sizeof(steps[0]);

   if(event.GetId() == GUI_ZOOM_FIT)
   {
      m_panel->setFitMode(event.IsChecked());
      wxConfigBase::Get()->Write(wxT("/Window/FitToWindow"), event.IsChecked()); wxConfigBase::Get()->Flush();
      wxSize cs = GetClientSize(); m_panel->OnSizeEvent(cs.GetWidth(), cs.GetHeight());
      return;
   }

   if(!m_panel->getFitMode())
   {
      // normal mode: zoom is a text/control size preference; the window size is untouched and the pages use the room they get
      double cur = m_panel->getUserScale(), target = 1.0;
      if(event.GetId() == GUI_ZOOM_IN) { target = steps[n - 1]; for(int i = n - 1; i >= 0; i--) if(steps[i] > cur + 0.01) target = steps[i]; }
      else if(event.GetId() == GUI_ZOOM_OUT) { target = steps[0]; for(int i = 0; i < n; i++) if(steps[i] < cur - 0.01) target = steps[i]; }
      m_panel->setUserScale(target);
      wxConfigBase::Get()->Write(wxT("/Window/UserScale"), target); wxConfigBase::Get()->Flush();
      wxSize cs = GetClientSize(); m_panel->OnSizeEvent(cs.GetWidth(), cs.GetHeight());
      return;
   }

   double cur = m_panel->getZoom();
   double target = 1.0;
   if(event.GetId() == GUI_ZOOM_IN)
   {
      target = steps[n - 1];
      for(int i = n - 1; i >= 0; i--) if(steps[i] > cur + 0.01) target = steps[i];
   }
   else if(event.GetId() == GUI_ZOOM_OUT)
   {
      target = steps[0];
      for(int i = 0; i < n; i++) if(steps[i] < cur - 0.01) target = steps[i];
   }

   wxSize base = m_panel->getBaseSize();
   wxSize want((int)(base.GetWidth() * target), (int)(base.GetHeight() * target));
   // never grow beyond the screen
   wxRect area = wxDisplay(wxDisplay::GetFromWindow(this) == wxNOT_FOUND ? 0 : wxDisplay::GetFromWindow(this)).GetClientArea();
   wxSize extra = GetSize() - GetClientSize();
   if(want.GetWidth() + extra.GetWidth() > area.width || want.GetHeight() + extra.GetHeight() > area.height)
   {
      double f = wxMin((double)(area.width - extra.GetWidth()) / want.GetWidth(), (double)(area.height - extra.GetHeight()) / want.GetHeight());
      want = wxSize((int)(want.GetWidth() * f), (int)(want.GetHeight() * f));
   }
   SetClientSize(want);
}

void MyFrame::OnSaveWindowTimer(wxTimerEvent&)
{
   if(IsMaximized() || IsFullScreen())
      return;
   wxConfigBase *cfg = wxConfigBase::Get();
   wxPoint p = GetPosition();
   wxSize s = GetClientSize();
   cfg->Write(wxT("/Window/X"), (long)p.x);
   cfg->Write(wxT("/Window/Y"), (long)p.y);
   cfg->Write(wxT("/Window/ClientW"), (long)s.GetWidth());
   cfg->Write(wxT("/Window/ClientH"), (long)s.GetHeight());
   cfg->Flush();
}

void MyFrame::OnSizeEvent(wxSizeEvent& event)
{
   //wxLogMessage("f:%dx%d", event.GetSize().GetWidth(), event.GetSize().GetHeight());

   if(m_save_timer.IsRunning() || IsShown())
      m_save_timer.Start(600, wxTIMER_ONE_SHOT);

   if(m_panel)
   {
      wxSize cs = GetClientSize();
      m_panel->OnSizeEvent(cs.GetWidth(), cs.GetHeight());
   }
}

#ifdef __WXMAC__
void MyFrame::OnClose(wxCloseEvent &event)
{
   if(event.CanVeto() && !m_panel->confirmLeave())     // unsaved changes: save, discard or cancel the quit
   {
      event.Veto();
      return;
   }
   if(m_panel->s440Busy())
   {
      if(wxMessageBox(wxT("A transfer to or from the Studio 440 is still running. Stop it safely and quit?\n\nThe 440 is told to cancel, so it is not left waiting."), wxT("Studio 440"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) { event.Veto(); return; }
      m_panel->abortS440();
   }
   m_panel->saveConfig();
   Destroy();
}
#endif


BEGIN_EVENT_TABLE(MyPanel, wxScrolledWindow)
   EVT_NOTEBOOK_PAGE_CHANGED(GUI_MAIN_NOTEBOOK_CHANGED, MyPanel::OnMainNotebookChanged)
   EVT_NOTEBOOK_PAGE_CHANGED(GUI_PRESET_CHANGED, MyPanel::OnPresetChanged)
   EVT_RADIOBOX(GUI_SOUND_TAB_CHANGED, MyPanel::OnSoundTabChanged)
   EVT_IDLE(MyPanel::OnIdle)
END_EVENT_TABLE()


MyPanel::MyPanel(wxFrame *frame, int x, int y, int w, int h, MyFrame *topframe,Logger *log) : 
wxScrolledWindow( frame, wxID_ANY, wxPoint(x, y), wxSize(w, h) ),
m_topframe(topframe), m_onlineupdate_active(false),
m_transfer_in_progress(false), m_sound_param(NULL), m_map_param(NULL), m_preset_param(NULL), m_samples(NULL), m_drums(NULL), m_s440(NULL), m_s440tab(NULL), m_seq(NULL), m_midikeyboard(NULL), 
m_sound_selection(NULL), m_undo(NULL), m_dirty(false), m_log(log), m_midi(NULL), m_proph(NULL), m_user_scale(1.0), m_fit_mode(false)
{
   SetExtraStyle(GetExtraStyle() | wxWS_EX_PROCESS_IDLE);                      // this panel runs the MIDI / protocol handlers from idle
   {
      wxConfigBase *c = wxConfigBase::Get();
      m_user_scale = c->ReadDouble(wxT("/Window/UserScale"), 1.2);      // Large by default: easier on the eyes
      if(m_user_scale < 0.7 || m_user_scale > 2.1) m_user_scale = 1.2;
      Theme::setHighContrast(c->ReadBool(wxT("/Access/HighContrast"), false));
      Theme::setReduceMotion(c->ReadBool(wxT("/Access/ReduceMotion"), false));
      m_fit_mode = c->ReadBool(wxT("/Window/FitToWindow"), false);
   }
//   uint8_t i;
   wxWindowUpdateLocker noUpdates(this);

   m_orig_window_size = wxSize(w, h);

   //SetVirtualSize(wxSize(w, h));

   m_midi = new MIDI(log);
   m_midi->loadConfig(configfile);
   {
      std::string cfg(configFilePath().mb_str()); size_t k = cfg.rfind("Prophet2012.cfg");
      if(k != std::string::npos) m_midi->usePortNameFile(cfg.substr(0, k) + "midiports.txt");
   }

   m_audio = new Audio();
   m_audio->loadConfig(configfile);
   {
      std::string cfg(configFilePath().mb_str()); size_t k = cfg.rfind("Prophet2012.cfg");
      if(k != std::string::npos) m_audio->usePortNameFile(cfg.substr(0, k) + "audiodevice.txt");
   }

   wxBoxSizer *vsizer = new wxBoxSizer( wxVERTICAL );

   m_proph = new Proph2000(m_midi, this, m_log);
   m_undo = new UndoStack(m_proph);
   m_proph->onParamsChanged = [this]() { if(m_undo) m_undo->changed(); };
   m_undo->onChanged = [this]() { markDirty(true); };
   m_undo->onRestore = [this]() { updateGUI(); };

   m_cfg_dlg = new CfgDlg(this, wxID_ANY, m_midi, m_proph, m_audio, m_topframe);

#ifdef __WXMAC__
   m_wavegen = new WaveGen(this, wxID_ANY, 0, m_proph, this, m_audio, wxDefaultPosition, wxSize(1024, 690 + 20), wxRESIZE_BORDER | wxMINIMIZE_BOX | wxMAXIMIZE_BOX | wxSYSTEM_MENU | wxCAPTION | wxCLOSE_BOX | wxCLIP_CHILDREN);
#else
   m_wavegen = new WaveGen(this, wxID_ANY, 0, m_proph, this, m_audio, wxDefaultPosition, wxSize(1024, 690), wxMINIMIZE_BOX | wxMAXIMIZE_BOX | wxSYSTEM_MENU | wxCAPTION | wxCLOSE_BOX | wxCLIP_CHILDREN);
#endif

   m_notebook = new wxNotebook(this, GUI_MAIN_NOTEBOOK_CHANGED, wxDefaultPosition, wxSize(w, h), wxNB_NOPAGETHEME, " Prophet2012 " );

   // m_notebook->SetBackgroundColour(wxColour(0,0,0));
   
   m_notebook->AddPage(createSamplesPanel(m_notebook), wxT(" Samples "));
   m_notebook->AddPage(createSoundPanel(m_notebook), wxT(" Sounds "));
   m_notebook->AddPage(createMapPanel(m_notebook), wxT(" Maps "));
   m_notebook->AddPage(createPresetPanel(m_notebook), wxT(" Presets "));
   m_drums = new DrumBuilder(m_notebook, this, m_proph, m_audio, m_log);
   m_notebook->AddPage(m_drums, wxT(" Drums "));
   m_s440tab = new Studio440Tab(m_notebook, this, m_proph, m_audio, m_midi);                 // the 440 tab has two sub-tabs: sounds and kit, and the sequencer
   m_s440 = m_s440tab->sounds(); m_seq = m_s440tab->seq();
   m_notebook->AddPage(m_s440tab, wxT(" Studio 440 "));
   // the workflow bar over the tabs, and the 440 as a quiet extra (it can be hidden entirely: View > Show Studio 440 Tab)
   m_notebook->SetWorkflow({ 1, 2, 3, 3, 3, 0 }, [this]() {
      wxMenu m; m.Append(GUI_TX2PROPHET, wxT("Transfer to Prophet")); m.Append(GUI_TX2PC, wxT("Transfer to PC"));
      m.Enable(GUI_TX2PROPHET, !getTransferInProgress()); m.Enable(GUI_TX2PC, !getTransferInProgress());
      m_topframe->PopupMenu(&m); });
   if(!show440Wanted()) m_notebook->SetPageVisible(5, false);
   if(const char *sq = getenv("P2K_SEQ_DISK")) { wxString p = wxString::FromUTF8(sq); m_seq->CallAfter([this, p]() { m_seq->openDisk(p); }); }   // developer aid
   if(getenv("P2K_S440_AUTOSCAN")) m_s440->CallAfter([this]() { m_s440->autoScan(); });
   Theme::onTerminateSignal([this]() { if(m_s440) m_s440->abortTransfer(); saveConfig(); exit(0); });   // a restart or kill while the 440 is mid-transfer: cancel it cleanly first
   if(const char *st = getenv("P2K_S440_STEP")) { int n = atoi(st); m_s440->CallAfter([this, n]() { m_s440->showStep(n); }); }   // developer aid (after the import)
   if(getenv("P2K_S440_KIT")) m_s440->CallAfter([this]() { m_s440->showStep(1); });
   if(getenv("P2K_S440_DISK")) m_s440->CallAfter([this]() { m_s440->openDisk(); });
   if(const char *im = getenv("P2K_S440_IMPORT")) { wxString all = wxString::FromUTF8(im); m_s440->CallAfter([this, all]() { wxArrayString f = wxSplit(all, ':'); m_s440->importFiles(f, getenv("P2K_S440_IMPORT_PAD") ? atoi(getenv("P2K_S440_IMPORT_PAD")) : 0); }); }   // developer aid
   if(const char *sp = getenv("P2K_S440_SENDPADS")) { wxString all = wxString::FromUTF8(sp); m_s440->CallAfter([this, all]() { std::vector<int> v; for(const wxString &t : wxSplit(all, ':')) v.push_back(atoi(t.mb_str())); m_s440->devSend(v); }); }   // developer aid: send these pads to the 440 without asking
   if(getenv("P2K_S440_WAVDIR")) m_s440->CallAfter([this]() { m_s440->saveAllWav(); });   // developer aid (after the import): write every pad as a WAV into that folder
   if(getenv("P2K_S440_SAVEKIT")) m_s440->CallAfter([this]() { m_s440->kitSaveAs(getenv("P2K_S440_INTO") ? 1 : 0); });   // developer aid (after the import)
   
   vsizer->Add(m_notebook);
   SetSizer(vsizer);

   if(const char *tab = getenv("P2K_TAB"))   // developer aid: start on a given tab (0-3)
      m_notebook->SetSelection(atoi(tab));
   if(const char *sub = getenv("P2K_SUBTAB"))   // developer aid: sub tab of the Sounds page (0-2)
      m_sound_param->setSubNotebook((uint8_t)atoi(sub));

   m_midikeyboard = new MIDIKeyboardDlg(wxT("MIDI Keyboard"), wxDefaultPosition, 1024, 240, this, m_midi, m_proph);

   if(configfile)
   {
      uint8_t val = 0;
      fread(&val, 1, 1, configfile);
      if(val)
      {
         m_midikeyboard->Show();
      }
      m_wavegen->loadConfig(configfile);
   }

   m_thread = new MyThread(m_proph, this, m_midi);
   m_thread->Create();
   m_thread->SetPriority(WXTHREAD_MAX_PRIORITY);
   m_thread->Run();

   m_normal_window_size = m_orig_window_size;
   m_zoom = 1.0;

#if 0
      m_proph->load("1.p2k");
      updateGUI();
      m_sound_param->resetWaveViewZoom();
      m_sound_param->updateWaveView();
#endif
}


MyPanel::~MyPanel()
{
//   uint8_t i;
#ifndef __WXMAC__
   saveConfig();
#endif

   m_thread->Delete();
   wxThread::Sleep(150);

   delete m_audio;

   delete m_sound_param;

   delete m_map_param;

   delete m_preset_param;

   delete m_cfg_dlg;

   delete m_samples;
   delete m_proph;

   if(m_midi->isMIDIopen())
   {
      m_midi->close();
   }

   delete m_midikeyboard;
   delete m_midi;
}

void MyPanel::saveConfig(void)
{
   wxString cfgfilename = configFilePath();
   
   configfile = fopen(cfgfilename.mb_str(), "w");
   if(configfile)
   {
      uint8_t val;
      
      val = m_topframe->getFontSize();
      fwrite(&val, 1, 1, configfile);
      
      m_midi->saveConfig(configfile);
      
      m_audio->saveConfig(configfile);
      
      if(m_midikeyboard->IsShown())
      {
         val = 1;
      }
      else
      {
         val = 0;
      }
      
      fwrite(&val, 1, 1, configfile);
      
      m_wavegen->saveConfig(configfile);
      
      if(m_onlineupdate_active)
      {
         val = 1;
      }
      else
      {
         val = 0;
      }
      
      fwrite(&val, 1, 1, configfile);
      
      if(m_proph->getExtendedMemory())
      {
         val = 1;
      }
      else
      {
         val = 0;
      }
      
      fwrite(&val, 1, 1, configfile);
      
      
      if(m_sound_param->getIntelligentLoopPoints())
      {
         val = 1;
      }
      else
      {
         val = 0;
      }
      
      fwrite(&val, 1, 1, configfile);
      
      if(m_proph->getRXHandshakeFlag())
      {
         val = 1;
      }
      else
      {
         val = 0;
      }
      
      fwrite(&val, 1, 1, configfile);
      
      fclose(configfile);
   }
   else
   {
      wxLogMessage("Could not save config file");
   }
}

void MyPanel::OnIdle(wxIdleEvent &event)
{
#ifdef __WXMAC__
   if(m_proph)
   {
      m_proph->handler();
   }
   handler();
   if(m_midi)
   {
      m_midi->handler();
   }
#endif
}


void MyPanel::applyParameterToAll(bool flag)
{
   m_sound_param->applyParameterToAll(flag);
}

void MyPanel::OnAbort(void)
{
   m_proph->abort();
}


// The window can be any size. Normally the UI keeps a fixed scale (a size preference) and every page lays itself out in
// the room it is given; "Scale Everything to Fit Window" brings back the old behaviour of zooming one fixed design.
void MyPanel::OnSizeEvent(uint16_t w, uint16_t h)
{
   if(w == 0 || h == 0 || !m_notebook)
      return;

   double scale;
   if(m_fit_mode)
   {
      double sx = (double)w / m_orig_window_size.GetWidth();
      double sy = (double)h / m_orig_window_size.GetHeight();
      scale = sx < sy ? sx : sy;
      if(scale < 0.5) scale = 0.5;
   }
   else
   {
      scale = m_user_scale;
   }

   wxSize logical((int)(w / scale + 0.5), (int)(h / scale + 0.5));
   SetSize(0, 0, w, h);
   Theme::setViewZoom(this, logical);
   m_notebook->SetSize(0, 0, logical.GetWidth(), logical.GetHeight());
   m_zoom = scale;
}


void MyPanel::activateSoundOnGui(uint8_t sound_u8)
{
   m_notebook->SetSelection(1);
   m_sound_param->activateSound(sound_u8);
   m_sound_selection->makeActive(sound_u8);
   m_proph->sendSelectRequest();
}

void MyPanel::activateMapOnGui(uint8_t map_u8)
{
   m_notebook->SetSelection(2);
   m_map_param->activateMap(map_u8);
   m_map_param->makeActive(map_u8);
   m_proph->sendSelectRequest();
}

void MyPanel::activatePreset(uint8_t preset_u8)
{
   m_preset_param->activatePreset(preset_u8);
   m_midikeyboard->activatePreset(preset_u8);

   if(m_onlineupdate_active)
   {
      if(!m_transfer_in_progress)
      {
         if(!m_midi->isMIDIopen())
         {
            m_midi->init();
         }   
         if(m_midi->isMIDIopen())
         {
            m_midi->sendProgramChange(preset_u8);
         }
      }
   }
   m_proph->sendSelectRequest();
}


void MyPanel::OnSoundTabChanged(wxCommandEvent& event)
{
   m_sound_param->activateSound(event.GetSelection());
   m_proph->sendSelectRequest();
}


wxPanel* MyPanel::createSoundPanel(wxWindow *parent)
{
   wxPanel *retval = new wxPanel(parent , wxID_ANY);
   wxBoxSizer *vsizer = new wxBoxSizer( wxVERTICAL );

   m_sound_param = new MySoundParam(retval, this, m_proph, 0, m_audio, m_wavegen, m_log);
   m_sound_selection = new SoundSelectionBar(retval, m_sound_param, m_proph);
   vsizer->Add(m_sound_selection, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 16);
   vsizer->Add(m_sound_param, 1, wxEXPAND);

   retval->SetSizer( vsizer );
   return retval;
}

wxPanel* MyPanel::createMapPanel(wxWindow *parent)
{
   wxPanel *retval;
   wxWindow *child_parent;
//   uint8_t i;
   wxString str;

	retval = new wxPanel(parent , wxID_ANY /*, wxDefaultPosition,wxSize(240, 320) */ );
   retval->SetName(wxT("accent-magenta"));      // the Maps page is magenta
   child_parent = retval;

   wxBoxSizer *vsizer = new wxBoxSizer( wxVERTICAL );
   // vsizer->AddSpacer(10); // Vertical offset of Child Panel

   wxBoxSizer *hsizer = new wxBoxSizer( wxHORIZONTAL );
   hsizer->AddSpacer(5); // Horizontal offset of Child Panel

   m_map_param = new MyMapParam(child_parent, this, m_proph, 0);
   hsizer->Add(m_map_param, 1, wxEXPAND);

   vsizer->Add(hsizer, 1, wxEXPAND);

   retval->SetSizer( vsizer );

   return retval;
}

wxPanel* MyPanel::createPresetPanel(wxWindow *parent)
{
   wxPanel *retval;
   wxWindow *child_parent;
//   uint8_t i;

	retval = new wxPanel(parent , wxID_ANY /*, wxDefaultPosition,wxSize(240, 320) */ );
   retval->SetName(wxT("accent-blue"));         // the Presets page is blue
   child_parent = retval;

   wxBoxSizer *vsizer = new wxBoxSizer( wxVERTICAL );


   wxBoxSizer *hsizer = new wxBoxSizer( wxHORIZONTAL );
   hsizer->AddSpacer(5);
   
   m_preset_param = new MyPresetParam(child_parent, this, m_proph, 0);
   hsizer->Add(m_preset_param, 1, wxEXPAND);


   vsizer->Add(hsizer, 1, wxEXPAND);
 //  vsizer->AddSpacer(10);

   retval->SetSizer( vsizer );

   return retval;
}

wxPanel* MyPanel::createSamplesPanel(wxWindow *parent)
{
   wxPanel *retval;
   wxWindow *child_parent;

	retval = new wxPanel(parent , wxID_ANY /*, wxDefaultPosition,wxSize(240, 320) */ );
   child_parent = retval;

   wxBoxSizer *vsizer = new wxBoxSizer( wxVERTICAL );
   vsizer->AddSpacer(10);

   wxBoxSizer *hsizer = new wxBoxSizer( wxHORIZONTAL );

   m_samples = new Samples(child_parent, this, m_proph, m_audio, m_wavegen, m_log);

   // the page fills the window; its own column stretches up to a sensible width and stays centred
   hsizer->Add(m_samples, 1, wxEXPAND);

   vsizer->Add(hsizer, 1, wxEXPAND);
//   vsizer->AddSpacer(10);

   retval->SetSizer( vsizer );

   return retval;
}

void MyPanel::enableTransfer2ProphetControls(bool flag)
{
   if(!m_transfer_in_progress)
   {
      if(flag)
      {
         m_topframe->enableTransfer2ProphetControls(true);
         m_topframe->setMemoryOverloaded(false);
      }
      else
      {
         m_topframe->enableTransfer2ProphetControls(false);
         m_topframe->setMemoryOverloaded(true);
      }
   }
}


void MyPanel::OnPresetChanged(wxNotebookEvent& event)
{
   if(getOnlineUpdateActive())
   {
      if(!m_transfer_in_progress)
      {
         if(!m_midi->isMIDIopen())
         {
            m_midi->init();
         }   
         if(m_midi->isMIDIopen())
         {
            m_midi->sendProgramChange(event.GetSelection());
         }
      }
   }
   m_proph->sendSelectRequest();
}


void MyPanel::setMemoryExpansion(bool flag) { m_topframe->setMemoryMenu(flag); setExtendedMemory(flag); }

void MyPanel::askMemory(void)
{
   Mem::ask(m_topframe, m_proph->getExtendedMemory(), [this](bool ext) { setMemoryExpansion(ext); });
}

void MyPanel::setExtendedMemory(bool flag) 
{ 
   if(flag)
   {
      wxLogMessage("Extended memory");
   }
   else
   {
      wxLogMessage("Standard memory");
   }
   if(!flag)      // the samples may no longer fit once the expansion is switched off
   {
      unsigned cap = (MAX_SAMPLE_BANK_WORDS_UNEXTENDED - 1);
      unsigned a = Mem::bankUsed(m_proph, 0), b = Mem::bankUsed(m_proph, 1);
      if(a > cap || b > cap)
         wxMessageBox(wxString::Format(wxT("With standard memory each bank holds %u K words, but bank %s uses %u K words.\nThe samples stay in the editor, but cannot be sent to the Prophet until they fit."), cap / 1024, a > cap ? wxT("A") : wxT("B"), (a > cap ? a : b) / 1024), wxT("Samples do not fit standard memory"), wxOK | wxICON_WARNING);
   }
   m_proph->setExtendedMemory(flag);
   m_sound_param->updateGUI();
   m_samples->updateGUI();
}


void MyPanel::setNackResend(bool flag)
{
   wxLogMessage(flag ? "Piece samples together from several passes: on" : "Piece samples together from several passes: off");
   m_proph->setNackResend(flag);
}

void MyPanel::setRXHandshake(bool flag)
{
   if(flag)
   {
      wxLogMessage("RX handshake active");
   }
   else
   {
      wxLogMessage("RX handshake inactive");
   }
   m_proph->setRXHandshakeFlag(flag);
}


void MyPanel::setIntelligentLoopPoints(bool flag)
{
   m_sound_param->setIntelligentLoopPoints(flag);
}


void MyPanel::setOnlineUpdateActive(bool flag)
{
   m_onlineupdate_active = flag;
   m_proph->sendSelectRequest();
}


void MyPanel::OnStereoMode(bool flag)
{
   m_proph->setStereoMode(flag);
   if(flag)
   {
      initStereoModeDefaults();
   }
   updateGUI();
}

void MyPanel::initStereoModeDefaults(void)
{
   uint8_t i;
   for(i = 0; i < 12; i++)
   {
      m_proph->m_preset_param_as[i].val_s.midi_mode = 3; // mode 3B
      m_proph->m_preset_param_as[i].val_s.keyboard_mode = 4; // layer mode
   }
   m_proph->updateParamBytesFromStruct();
}


void MyPanel::transferStarted(void)
{
   m_topframe->transferStarted();

   m_midikeyboard->setMIDIInhibit(true);
   m_transfer_in_progress = true;

   m_sound_param->transferStarted();

   m_map_param->transferStarted();

   m_preset_param->transferStarted();
}


void MyPanel::transferEnded(void)
{
//   uint8_t i;

   m_topframe->transferEnded();

   m_transfer_in_progress = false;
   
   m_midikeyboard->setMIDIInhibit(false);

   m_sound_param->transferEnded();

   m_map_param->transferEnded();

   m_preset_param->transferEnded();
}


void MyPanel::OnConfig(void)
{
   m_cfg_dlg->ShowModal();
   m_proph->sendSelectRequest();
}


void MyPanel::OnTx2PC(void)
{
   if(m_proph->transfer2PC())
   {
      transferStarted();
   } 
   m_proph->sendSelectRequest();
}


void MyPanel::openDrumSynth(void) { selectMainTab(4); if(m_drums) m_drums->synthNext(); }

void MyPanel::openEq(void)
{
   int s = m_sound_param ? m_sound_param->currentSound() : 0;
   if(!m_proph->getSampleWords((uint8_t)s)) { wxMessageBox(wxT("This sound has no sample yet. Import one first."), wxT("EQ"), wxOK | wxICON_INFORMATION, this); return; }
   EqDlg dlg(this, this, m_proph, m_audio, s);
   dlg.ShowModal();
   updateGUI();
}

void MyPanel::openBlend(void)
{
   BlendDlg dlg(this, this, m_proph, m_audio, m_sound_param ? m_sound_param->currentSound() : 0);
   dlg.ShowModal();
   updateGUI();
}

void MyPanel::openGenPresets(void)
{
   GenPresets dlg(this, this, m_proph, m_audio);
   dlg.ShowModal();
   updateGUI();
}

void MyPanel::beginUndoStep(std::function<void()> undoFn, std::function<void()> redoFn) { if(m_undo) m_undo->beginStep(undoFn, redoFn); }

// Samples page: the selected sample. Sounds page: the sound being edited. Maps page: the selected sound's zone.
bool MyPanel::deleteSelection(void)
{
   switch(m_notebook->GetSelection())
   {
      case 0: return m_samples && m_samples->deleteSelected();
      case 1: return m_samples && m_samples->deleteSlot(m_sound_param->currentSound());
      case 2: return m_map_param && m_map_param->removeSelected();
      default: return false;
   }
}

bool MyPanel::renameSelection(void) { return m_notebook->GetSelection() == 0 && m_samples && m_samples->renameSelected(); }

// the Loop Editor for one sample
void MyPanel::openSampleEditor(uint8_t sound)
{
   activateSoundOnGui(sound);
   m_sound_param->setSubNotebook(0);
}

void MyPanel::undo(void) { if(m_undo) m_undo->undo(); }
void MyPanel::redo(void) { if(m_undo) m_undo->redo(); }
bool MyPanel::canUndo(void) const { return m_undo && m_undo->canUndo(); }
bool MyPanel::canRedo(void) const { return m_undo && m_undo->canRedo(); }

void MyPanel::markDirty(bool d)
{
   m_dirty = d;
   wxString t = m_topframe->GetTitle();
   if(t.EndsWith(wxT(" \u2022"))) t.RemoveLast(2);
   if(d) t += wxT(" \u2022");
   if(t != m_topframe->GetTitle()) m_topframe->SetTitle(t);
}

// asks what to do with unsaved changes; false means the user changed their mind
bool MyPanel::confirmLeave(void)
{
   if(!m_dirty) return true;
   wxMessageDialog dlg(this, wxT("Save your changes first?"), wxT("Unsaved changes"), wxYES_NO | wxCANCEL | wxICON_QUESTION);
   dlg.SetExtendedMessage(wxT("Your sounds, maps and presets have changed since they were last saved to a file."));
   dlg.SetYesNoCancelLabels(wxT("Save..."), wxT("Don't save"), wxT("Cancel"));
   int r = dlg.ShowModal();
   if(r == wxID_CANCEL) return false;
   if(r == wxID_YES) { OnSave(); return !m_dirty; }
   return true;
}

// a copy of everything, taken just before it overwrites the Prophet's memory
void MyPanel::dropOnSamples(const wxArrayString &files)
{
   if(!m_samples || files.IsEmpty()) return;
   selectMainTab(0);
   m_samples->importFiles(files, (uint8_t)m_samples->selectedSlot());
}

bool MyPanel::s440Busy(void) { return m_s440 && m_s440->busy(); }
void MyPanel::abortS440(void) { if(m_s440) m_s440->abortTransfer(); }
bool MyPanel::dropOnS440(const wxArrayString &files) { return m_s440 && m_notebook->GetSelection() == 5 && m_s440->dropFiles(files); }
bool MyPanel::dropOnDrums(const wxArrayString &files) { return m_drums && m_notebook->GetSelection() == 4 && m_drums->dropFiles(files); }

void MyPanel::backupBeforeSend(void) { backup(wxT("Before-send")); }

void MyPanel::backup(const wxString &tag)
{
   wxString dir = wxStandardPaths::Get().GetUserDataDir() + wxFileName::GetPathSeparator() + wxT("Backups");
   if(!wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL)) return;
   wxString name = wxDateTime::Now().Format(tag + wxT("-%Y-%m-%d-%H%M%S.p2k"));
   if(m_proph->save((dir + wxFileName::GetPathSeparator() + name).mb_str()))
      m_log->log("backup saved: %s", (const char*)name.mb_str());
   wxArrayString files;
   wxDir::GetAllFiles(dir, &files, wxT("Before-*.p2k"), wxDIR_FILES);
   files.Sort();
   while(files.GetCount() > 20) { wxRemoveFile(files[0]); files.RemoveAt(0); }     // keep the latest 20
}

void MyPanel::OnTx2Prophet(void)
{
   backupBeforeSend();
   if(m_proph->transfer2Prophet())
   {
      transferStarted();
   }
   m_proph->sendSelectRequest();
}


void MyPanel::OnGetParameter(void)
{
   if(m_proph->transferParameter2PC())
   {
      transferStarted();
   }
   m_proph->sendSelectRequest();
}


void MyPanel::OnUpdateAllParameter(void)
{
   if(m_proph->transferParameter2Prophet())
   {
      transferStarted();
   }
   m_proph->sendSelectRequest();
}

void MyPanel::OnLoad(void)
{
   if(!confirmLeave()) return;
   m_sound_param->setUpdateLoopParamsActive(false); // to avoid unwanted GUI events

   wxString wildcards =
                 wxString::Format
                 (
                     wxT("Data files (*.p2k)|*.p2k"),
                     wxFileSelectorDefaultWildcardStr,
                     wxFileSelectorDefaultWildcardStr
                 );

   wxFileDialog indialog(this, wxT("Load Data File"),
                     wxEmptyString, wxEmptyString, wildcards,
                     wxFD_OPEN);

   if (indialog.ShowModal() == wxID_OK)
   {
      if(!m_proph->load(indialog.GetPath().mb_str()))
      {
         wxMessageDialog edialog(this, wxT("Could not load Data File"), wxT("Error"));
         edialog.ShowModal();
      }
      else
      {
         wxString str;
         str = WINDOW_TITLE;
         str += wxT(" - ");
         str += indialog.GetFilename();
         m_topframe->SetTitle(str);
         updateGUI();
         if(m_undo) m_undo->reset();
         markDirty(false);
         m_sound_param->resetWaveViewZoom();
         m_sound_param->updateWaveView();
      }
   }

   m_sound_param->setUpdateLoopParamsActive(true); // to avoid unwanted GUI events
   m_proph->sendSelectRequest();

   m_topframe->updateMenuState(m_proph);
   
#ifdef __WXMAC__
   refreshNotebook();
#endif
}

void MyPanel::importDiskFile(const wxString &path)
{
   m_sound_param->setUpdateLoopParamsActive(false); // to avoid unwanted GUI events
   std::string msg;
   if(!m_proph->importDisk(path.mb_str(), msg))
   {
      wxMessageDialog edialog(this, wxString::FromUTF8(msg.c_str()), wxT("Cannot import disk image"), wxOK | wxICON_ERROR);
      edialog.ShowModal();
   }
   else
   {
      wxString str = WINDOW_TITLE;
      str += wxT(" - ");
      str += wxFileName(path).GetFullName();
      m_topframe->SetTitle(str);
      updateGUI();
      if(m_undo) m_undo->reset();
      markDirty(false);
      m_sound_param->resetWaveViewZoom();
      m_sound_param->updateWaveView();
      wxMessageDialog idialog(this, wxString::FromUTF8(msg.c_str()), wxT("Disk image imported"), wxOK | wxICON_INFORMATION);
      idialog.ShowModal();
   }
   m_sound_param->setUpdateLoopParamsActive(true);
   m_proph->sendSelectRequest();
   m_topframe->updateMenuState(m_proph);
#ifdef __WXMAC__
   refreshNotebook();
#endif
}

void MyPanel::OnImportDisk(void)
{
   if(!confirmLeave()) return;
   wxFileDialog indialog(this, wxT("Import Prophet 2000/2002 Disk Image"), wxEmptyString, wxEmptyString,
                         wxT("Disk images (*.hfe;*.img;*.ima)|*.hfe;*.HFE;*.img;*.IMG;*.ima;*.IMA"), wxFD_OPEN);
   if(indialog.ShowModal() == wxID_OK)
      importDiskFile(indialog.GetPath());
}

void MyPanel::OnExportDisk(void)
{
   wxFileDialog outdialog(this, wxT("Export Prophet 2000/2002 Disk Image"), wxEmptyString, wxEmptyString,
                          wxT("HxC / Gotek image (*.hfe)|*.hfe|Raw disk image (*.img)|*.img"),
                          wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
   if(outdialog.ShowModal() == wxID_OK)
   {
      wxString filen = outdialog.GetPath();
      wxString lower = filen.Lower();
      if(!lower.EndsWith(wxT(".hfe")) && !lower.EndsWith(wxT(".img")))
         filen += (outdialog.GetFilterIndex() == 1) ? wxT(".img") : wxT(".hfe");
      std::string msg;
      bool ok = m_proph->exportDisk(filen.mb_str(), msg);
      wxMessageDialog rdialog(this, wxString::FromUTF8(msg.c_str()), ok ? wxT("Disk image saved") : wxT("Cannot save disk image"),
                              wxOK | (ok ? wxICON_INFORMATION : wxICON_ERROR));
      rdialog.ShowModal();
   }
   m_proph->sendSelectRequest();
}

#ifdef __WXMAC__
void MyPanel::refreshNotebook(void)
{
   uint8_t selected_nb = m_notebook->GetSelection();
   if(selected_nb)
   {
      m_notebook->SetSelection(0); // fix refresh bug
      m_notebook->SetSelection(selected_nb); // fix refresh bug
   }
   else
   {
      m_notebook->SetSelection(1); // fix refresh bug
      m_notebook->SetSelection(0); // fix refresh bug
   }   
}
#endif

void MyPanel::OnCompareFile(void)
{
   wxString wildcards =
                 wxString::Format
                 (
                     wxT("Data files (*.p2k)|*.p2k"),
                     wxFileSelectorDefaultWildcardStr,
                     wxFileSelectorDefaultWildcardStr
                 );

   wxFileDialog indialog(this, wxT("Compare Data File with memory content"),
                     wxEmptyString, wxEmptyString, wildcards,
                     wxFD_OPEN);

   if (indialog.ShowModal() == wxID_OK)
   {
      Proph2000 *ref = new Proph2000(m_log);
      ref->load(indialog.GetPath().mb_str());
      m_proph->doCompare(*ref);
      delete ref;
   }
}

void MyPanel::load(const char *filename)
{
   if(m_proph->load(filename))
   {
      wxString str;
      str = WINDOW_TITLE;
      str += wxT(" - ");
      str += filename;
      m_topframe->SetTitle(str);
      updateGUI();
      m_sound_param->resetWaveViewZoom();
      m_sound_param->updateWaveView();
   }
   m_proph->sendSelectRequest();
}

void MyPanel::OnSave(void)
{
   wxFileDialog outdialog(this,
                  wxT("Save Data File"),
                  wxEmptyString,
                  wxEmptyString,
                  wxT("Data Files (*.p2k)|*.p2k"),
                  wxFD_SAVE|wxFD_OVERWRITE_PROMPT);
   if (outdialog.ShowModal() == wxID_OK)
   {
      wxString filen = outdialog.GetPath();
      if(filen.find(wxT(".p2k")) == wxString::npos)
      {
         filen += wxT(".p2k");
      }
      if(m_proph->save(filen.mb_str()))
      {
         wxString str;
         str = WINDOW_TITLE;
         str += wxT(" - ");
         str += outdialog.GetFilename();
         m_topframe->SetTitle(str);
         markDirty(false);
      }
      else
      {
         wxMessageDialog edialog(this, wxT("Could not save Data File"), wxT("Error"));
         edialog.ShowModal();
      }
   }
   m_proph->sendSelectRequest();
}


void MyPanel::updateGUI(void)
{
   uint8_t i;

   m_cfg_dlg->updateGUI();

   if(m_sound_selection)
   {
      m_sound_selection->updateGUI();
      for(i = 0; i < 16; i++)
      {
         if(m_proph->getSampleWords(i))
         {
            m_sound_selection->setEmptySlot(i, false);
         }
         else
         {
            m_sound_selection->setEmptySlot(i, true);
         }
      }
   }

   if(m_sound_param)
   {
      m_sound_param->updateGUI();
   }

   if(m_map_param)
   {
      m_map_param->updateGUI();
   }

   if(m_preset_param)
   {
      m_preset_param->updateGUI();
   }
   
   if(m_samples)
   {
      m_samples->updateGUI();
   }
   if(m_midikeyboard)
   {
      m_midikeyboard->Refresh(true);
   }
}


void MyPanel::updateWaveView(void)
{
   m_sound_param->updateWaveView();
}

void MyPanel::resetWaveViewZoom(void)
{
   m_sound_param->resetWaveViewZoom();
}


void MyPanel::handler(void)
{
}


void MyPanel::transferFinished(bool closemidi)
{
   transferEnded();

   m_proph->updateStructsFromParamBytes();

   if(closemidi && m_midi->isMIDIopen())
   {
      m_midi->close();
      wxLogMessage("Closing MIDI IF");
   }
   switch(m_proph->getTransferError())
   {
      case Proph2000::TRX_NOERROR:
         break;
      case Proph2000::TRX_TIMEOUT:
         {
            wxMessageDialog edialog(this, wxT("Communication Timeout! Please check Settings and Cables!"), wxT("Timeout"));
            edialog.ShowModal();
         }
         break;
      case Proph2000::TRX_NO_RESPONSE:
         {
            wxMessageDialog edialog(this, wxT("Communication Problem! Please check Settings and Cables!"), wxT("No Response"));
            edialog.ShowModal();
         }
         break;
      default:
         break;
   }

   updateGUI();

   if(m_proph->getLastTransferJob() == Proph2000::PROPH_RX_SINGLE_SOUND_PARAM)
   {
      m_sound_param->updateWaveView();
   }

   m_samples->updateGUI();

#ifdef __WXMAC__
   refreshNotebook();
#endif
}


void MyPanel::MIDIkeyboardDialog(void)
{
   m_midikeyboard->Show();
}


bool MyPanel::exportBlankDisk(const wxString &path, bool extended_memory, std::string &msg)
{
   m_proph->clear();
   m_proph->setExtendedMemory(extended_memory);
   return m_proph->exportDisk(path.mb_str(), msg);
}

void MyPanel::devOpenDesigner(void) { if(m_samples) m_samples->openDesigner(0); }
void MyPanel::devAutomap(void) { if(m_samples) m_samples->testAutomap(36, 12, 5, true); }
void MyFrame::devOpenDesigner() { m_panel->devOpenDesigner(); }
void MyFrame::devSample() { m_panel->devSample(); }
void MyPanel::devSample(void)
{
   std::vector<uint16_t> w; unsigned r = 0; wxString why;
   if(getenv("P2K_DEV_SAMPLE") && AudioFile::read(wxString::FromUTF8(getenv("P2K_DEV_SAMPLE")), w, r, why))
   {
      if(w.size() > 60000) w.resize(60000);
      m_proph->setSampleData(0, &w[0], (uint32_t)w.size(), 31250); m_proph->setSampleName("DEVTEST", 0);
   }
   updateGUI();
   if(const char *mv = getenv("P2K_DEV_MOVE")) { int x = 0, y = 0; if(sscanf(mv, "%d:%d", &x, &y) == 2 && m_samples) m_samples->moveSample(x, y); }   // developer aid
   const char *o = getenv("P2K_DEV_OPEN");
   if(o && !strcmp(o, "eq")) openEq(); else if(o && !strcmp(o, "blend")) openBlend(); else if(o && !strcmp(o, "record")) openRecord(); else if(o && !strcmp(o, "s440")) openStudio440();
}
void MyFrame::devAutomap() { m_panel->devAutomap(); }
void MyFrame::refreshSendButton() { if(m_panel && m_menubar) m_panel->refreshSendButton(m_menubar->IsEnabled(GUI_TX2PROPHET)); }
void MyPanel::refreshSendButton(bool enabled) { if(m_samples) m_samples->setSendEnabled(enabled); }
void MyFrame::devAutomapMono() { m_panel->devAutomapMono(); }
void MyPanel::devAutomapMono(void) { if(m_samples) m_samples->testAutomap(36, 12, 5, false); }
void MyFrame::devNudge() { m_panel->devNudge(); }
void MyFrame::devImport() { m_panel->devImport(); }
void MyPanel::devImport(void) { if(m_samples) m_samples->devImport(); }
void MyPanel::devNudge(void) { if(m_map_param) m_map_param->devNudge(); }
bool MyFrame::exportBlankDiskRaw(const wxString &path, bool ext, std::string &msg) { return m_panel->exportCurrentDisk(path, ext, msg); }
bool MyPanel::exportCurrentDisk(const wxString &path, bool ext, std::string &msg) { m_proph->setExtendedMemory(ext); return m_proph->exportDisk(path.mb_str(), msg); }

bool MyFrame::exportBlankDisk(const wxString &path, bool extended_memory, std::string &msg)
{
   return m_panel->exportBlankDisk(path, extended_memory, msg);
}

void MyPanel::OnDiscard(void)
{
   m_topframe->SetTitle(WINDOW_TITLE);
   m_proph->clear();
   if(m_proph->getStereoMode())
   {
      initStereoModeDefaults();
   }
   updateGUI();
   if(m_undo) m_undo->reset();
   markDirty(false);
   m_sound_param->resetWaveViewZoom();
   m_sound_param->updateWaveView();
#ifdef __WXMAC__
   refreshNotebook();
#endif
}


void MyPanel::OnMainNotebookChanged(wxNotebookEvent& event)
{
   updateGUI();
   if(m_sound_param)
   {
      m_sound_param->stopPlayback();
   }
   if(m_notebook->GetSelection() == 5) { if(m_s440) m_s440->refreshDest(); return; }   // the Studio 440 tab does not talk to the Prophet
   m_proph->sendSelectRequest();
}


void MyPanel::soundNoteBookChanged(uint8_t selection)
{
   updateGUI();
   if(m_sound_param)
   {
      m_sound_param->setSubNotebook(selection);
   }
   m_proph->sendSelectRequest();
}


void MyPanel::panic(void)
{
   if(m_midi->init())
   {
//      uint8_t i;
/*      m_midi->sendController(123,0x7F);   Not supported */
      m_proph->sendPanic();
   }
}


void MyPanel::openStudio440(void)
{
   selectMainTab(5);
}

void MyPanel::openRecord(void)
{
   RecordDlg dlg(this, this, m_proph, m_audio, m_sound_param ? m_sound_param->currentSound() : 0);
   dlg.ShowModal();
   updateGUI();
}
