#include "types.h"
#include <wx/wx.h>
#include <wx/html/htmlwin.h>
#include <wx/config.h>
#include <wx/filename.h>
#include <wx/mimetype.h>
#include <wx/splitter.h>
#include <map>
#include <vector>
#include "theme.h"
#include "help.h"

namespace
{
   wxString g_context;

   const char *MANUAL_URL = "https://www.manualslib.com/manual/999433/Sequential-Prophet-2000.html";

   // Tooltips. "Context/Label" entries are specific; plain "Label" entries are the fallback.
   // Manual section names in brackets are the chapter titles of the Prophet 2000 operation manual.
   const std::map<wxString, wxString> &tips()
   {
      static std::map<wxString, wxString> t;
      if(!t.empty()) return t;
      auto A = [&](const char *k, const char *v) { t[wxString::FromUTF8(k).Lower()] = wxString::FromUTF8(v); };

      // ---- Samples
      A("Waveform Gen", "Design a new waveform (Prophet 5, SH-101, FM, wavetable or spectral) and send it to the selected sample slot. Automap builds one for every key zone.");
      A("Send to Prophet", "Sends all samples, sounds, maps and presets to the sampler. It replaces what is in the Prophet's memory. [Manual: Using Disks / Sampling]");
      A("Clear memory", "Resets the editor to a blank, ready-to-use state. The Prophet itself is not changed until you send.");

      // ---- Loop editor (Sound Sampling and Looping)
      A("Start Address", "Where playback begins. Moving it later trims the front of the sample. [Manual: Sound Sampling and Looping]");
      A("End Address", "Where playback ends. Moving it earlier trims the tail. [Manual: Sound Sampling and Looping]");
      A("Sustain Loop Start", "First sample of the loop that repeats while the key is held. [Manual: Sound Sampling and Looping]");
      A("Sustain Loop End", "Last sample of the sustain loop. Set both loop points on rising zero crossings (ZERO X) to avoid clicks.");
      A("Release Loop Start", "First sample of the loop used after the key is released.");
      A("Release Loop End", "Last sample of the release loop.");
      A("Sustain Loop", "Turns the sustain loop on: the part between the sustain loop points repeats while the key is held.");
      A("Release Loop", "Turns the release loop on: a second loop that plays after the key is let go, so the tail can decay differently.");
      A("Reverse", "Plays the sample backwards.");
      A("Back/Forward", "Plays the loop forwards then backwards (an alternating loop). Handy for short, hard-to-loop sounds.");
      A("Play Mode", "Chooses which part you are editing in the display: the whole sample, the sustain loop or the release loop.");
      A("Sample Size", "Length of the sample in words.");
      A("Sample Rate", "The rate the sample was stored at: 15.6, 31.25 or 41.7 kHz. Higher is brighter but uses more memory. It cannot be changed here; re-import to change it.");
      A("Velocity Start", "How much playing harder moves the start point into the sample. Positive values skip the soft beginning on hard notes.");
      A("Tune", "Fine tuning table for this sample (0–22).");
      A("Root Key", "The key at which the sample plays at its recorded pitch. Everything else is transposed from here. [Manual: Keyboard Modes and Mapping]");
      A("Detect pitch", "Measures the sample and sets the root key (it also tells you how many cents sharp or flat it is).");
      A("Play Sample", "Plays the current sound through your computer's audio output so you can audition loops and edits.");

      // ---- Sample configuration (map table)
      A("Where this sound plays", "For each of the eight maps: the zone this sound covers, its root key (red dot) and its volume within that map. Mapping is where samples meet the keyboard. [Manual: Keyboard Modes and Mapping]");
      A("High Key", "The highest key this sound plays in the map. The zone starts just above the previous sound's high key.");
      A("Transpose", "Shifts the sound's pitch in this map, in semitones. Zero plays it at its original pitch from the root key.");
      A("Volume", "How loud the sound is in this map compared with the others (0–255).");

      // ---- Analogue (The Analog Synthesizer Parameters)
      A("Volume envelope/Attack", "How fast the volume rises when a key goes down. INST. is instant. [Manual: The Analog Synthesizer Parameters]");
      A("Volume envelope/Decay", "How fast the volume falls from its peak to the sustain level. INF holds the peak.");
      A("Volume envelope/Sustain", "The volume held while the key is down, after the decay.");
      A("Volume envelope/Release", "How fast the volume dies away after the key is let go.");
      A("Volume envelope/2nd release", "An alternative release rate for the volume envelope, used for a second stage of the tail.");
      A("Filter envelope/Attack", "How fast the filter opens when a key goes down.");
      A("Filter envelope/Decay", "How fast the filter closes from its peak to the sustain level.");
      A("Filter envelope/Sustain", "The filter level held while the key is down.");
      A("Filter envelope/Release", "How fast the filter closes after the key is let go.");
      A("Filter envelope/2nd release", "An alternative release rate for the filter envelope.");
      A("Cutoff", "The filter's cutoff frequency: lower is darker, higher is brighter.");
      A("Resonance", "Emphasis at the cutoff frequency; high values give a sharper, more vocal sound.");
      A("Env. Amt", "How far the filter envelope moves the cutoff.");
      A("Envelope amt", "How far the filter envelope moves the cutoff.");
      A("Envelope amount", "How far the filter envelope moves the cutoff.");
      A("KB Track", "How much the cutoff follows the keyboard: higher notes open the filter more.");
      A("Key tracking", "How much the cutoff follows the keyboard: higher notes open the filter more.");

      // ---- Maps (scaling of every sound in a map)
      A("Maps", "A map is a set of up to eight sounds spread over the keyboard. A preset plays a left map and a right map. Maps 1–8 use sounds 1–8 (left output), maps 9–G use sounds 9–16 (right output). [Manual: Keyboard Modes and Mapping]");
      A("Volume peak", "How much playing harder raises the peak volume.");
      A("Filter peak", "How much playing harder raises the peak of the filter envelope.");
      A("Sample start", "How much playing harder moves the sample start point.");
      A("Play the sounds in reverse", "Plays every sound in this map backwards.");
      A("Key map", "Click a sound to add it to the map. Drag the edge of a coloured zone to resize it. The red triangle is the key where the sound plays at its original pitch; drag it to retune the zone. [Manual: Build Keyboard Map]");

      // ---- Presets (Building Presets / Using the Performance Parameters)
      A("Left map", "The map played by the left half of the preset (and the left output). [Manual: Building Presets]");
      A("Right map", "The map played by the right half of the preset (and the right output).");
      A("Merge", "Both maps share the whole keyboard; notes alternate between them.");
      A("Split", "The left map plays below the split point and the right map from there upwards.");
      A("Layer", "Both maps play together on every key.");
      A("Transpose", "Shifts the whole preset up or down by up to an octave.");
      A("Switch at velocity", "In Velocity switch mode: playing harder than this triggers the right map instead of the left.");
      A("Pitch wheel range", "How far the pitch wheel bends, in steps.");
      A("Stacking on", "Plays several voices per key for a thicker sound, at the cost of polyphony.");
      A("Voices per key", "How many voices are stacked on each key.");
      A("Stack delay", "A small delay between the stacked voices.");
      A("Stack detune", "Detunes the stacked voices from one another for a chorus effect.");
      A("Dynamic voice allocation", "Off: the left and right sounds keep their own four voices each. On: voices are shared between the two sides as needed.");
      A("LFO speed", "How fast the low-frequency oscillator runs. [Manual: Using the Performance Parameters]");
      A("LFO amount", "How strong the LFO is before any wheel or velocity is applied.");
      A("LFO by velocity", "Makes the LFO depth respond to how hard you play.");
      A("Moves the pitch", "Whether the LFO bends the pitch (vibrato), and in which direction.");
      A("Moves the filter", "Whether the LFO moves the filter cutoff.");
      A("Moves the volume", "Whether the LFO moves the volume (tremolo).");
      A("Left channel", "MIDI channel used for the left map.");
      A("Right channel", "MIDI channel used for the right map.");
      A("MIDI mode", "How the Prophet responds to MIDI. 3A: everything on the base channel. 3B: left map on the left channel, right map on the right. Modes with a dot add voice expansion / overflow. [Manual: MIDI]");
      A("Arpeggiator on", "Turns the arpeggiator on for this preset.");
      A("Pattern", "The order in which the held notes are arpeggiated.");
      A("Octaves", "How many octaves the arpeggio spans.");
      A("Repeats", "How many times each note repeats.");
      A("Latch", "Keeps the arpeggio going after the keys are released (Auto Latch) or adds notes (Extend).");
      A("Speed", "The arpeggiator tempo.");
      A("Applies to", "Whether the arpeggiator covers the whole keyboard or only the part below or above its split point.");

      // ---- Controls available in several places
      A("Classic layout", "Switches to the original layout of this page. The data is the same.");
      A("Friendly layout", "Switches back to the new layout of this page.");
      A("Copy", "Copies this preset so you can paste it onto another.");
      A("Paste", "Pastes the copied preset over the current one.");
      A("MIDI to all", "Copies this preset's MIDI mode, channels and options to every other preset.");
      return t;
   }

   // ---- the Workflow Guide ------------------------------------------------------------------------------------
   struct Topic { const char *id; const char *title; const char *html; };

   const Topic *topics(size_t &n)
   {
      static const Topic T[] = {
         { "overview", "The workflow at a glance",
           "<h3>From a sound to a finished preset</h3>"
           "<p>The Prophet 2000 is built around one sequence, and so is this editor. The tabs run in the same order:</p>"
           "<ol>"
           "<li><b>Samples</b>: get sounds into the 16 sample slots (import a WAV, design one with the Waveform Gen, or load a disk image). Keep an eye on the two memory banks.</li>"
           "<li><b>Sounds, Loop Editor</b>: trim each sample and set its sustain and release loops.</li>"
           "<li><b>Sounds, Sample Configuration</b>: set the root key and say where each sound plays in each map.</li>"
           "<li><b>Sounds, Analogue Settings</b>: shape each sound's volume envelope and filter.</li>"
           "<li><b>Maps</b>: lay the sounds of a map across the keyboard and adjust the whole map together.</li>"
           "<li><b>Presets</b>: pick a left and a right map, choose how they share the keyboard, then set voices, modulation, MIDI and the arpeggiator.</li>"
           "<li><b>Transfer</b>: send everything to the Prophet, or save disk images.</li>"
           "</ol>"
           "<p>The original <i>Prophet 2000 operation manual</i> chapters to read alongside: Sound Sampling and Looping; Keyboard Modes and Mapping; The Analog Synthesizer Parameters; Building Presets; Using the Performance Parameters; Using Disks. Use <b>Help ▸ Open the Manual</b>.</p>" },
         { "samples", "1 · Samples",
           "<h3>Samples</h3>"
           "<p>Sixteen sample slots in two banks. Bank A (slots 1–8) plays through the left output and bank B (slots 9–16) through the right. A multisample must live inside one bank, so plan the memory: each bank is 128K words (256K with the memory expansion).</p>"
           "<ul><li>Click a row or a block in the memory map to select a sample, then Play, Delete, Import, Export or Waveform Gen.</li>"
           "<li>Double-click a row to rename it.</li>"
           "<li>Send to Prophet and Clear memory work on everything, so they are kept apart on the right.</li></ul>" },
         { "loop", "2 · Sounds: Loop Editor",
           "<h3>Looping a sample</h3>"
           "<p>A loop keeps a note sounding for as long as the key is held. Good loops start and end on the same point of the waveform.</p>"
           "<ul><li>Drag the coloured flags in the wave display: red start/end, amber sustain loop, green release loop.</li>"
           "<li>Leave <b>ZERO X</b> on: markers snap to rising zero crossings, which is the quickest way to avoid clicks.</li>"
           "<li>Zoom with the + and − buttons, the mouse wheel or a pinch; scroll with the bar underneath.</li>"
           "<li>Set the Play Mode to whole sample, sustain loop or release loop to see which region you are editing.</li></ul>"
           "<p>Manual: <i>Sound Sampling and Looping</i>.</p>" },
         { "sampleconfig", "2 · Sounds: Sample Configuration",
           "<h3>Root key and mapping</h3>"
           "<p>The <b>root key</b> is the key at which the sample plays at its recorded pitch; Detect pitch finds it for you. The right-hand card shows, for each of the eight maps, the zone this sound covers (teal keys), its root key (red dot) and its volume in that map.</p>"
           "<p>Manual: <i>Keyboard Modes and Mapping</i>. Use <b>Classic layout</b> for the original tables, including the raw addresses.</p>" },
         { "analogue", "2 · Sounds: Analogue Settings",
           "<h3>Shaping a sound</h3>"
           "<p>Each sound has its own volume envelope and filter, as on an analogue synthesizer. The graphs show the shape as you move the sliders.</p>"
           "<p><b>Link to</b> (right-hand column): choose other sounds and one slider move changes only that parameter on all of them, which is the quickest way to match the filter of a multisample.</p>"
           "<p>Manual: <i>The Analog Synthesizer Parameters</i>.</p>" },
         { "hex", "2 · Sounds: HEX",
           "<h3>The raw addresses</h3>"
           "<p>The 24-bit begin, start, end, finish and loop addresses of the sound, read-only. Click a value to copy it. The ruler shows where each address sits inside the sample's slot. Normally you never need this page, hence the warning.</p>" },
         { "maps", "3 · Maps",
           "<h3>Maps</h3>"
           "<p>A map is up to eight sounds spread over the keyboard. The key map at the bottom is where you place them: click a sound to add it, drag the zone edges, and drag the red triangle to set where it plays at its original pitch.</p>"
           "<p>The sliders above scale every sound in the map together. 100% leaves the sounds as set on the Sounds page. Sounds 1–8 can only be used in maps 1–8, sounds 9–16 in maps 9–G.</p>"
           "<p>Manual: <i>Keyboard Modes and Mapping</i>, <i>Build Keyboard Map</i>.</p>" },
         { "presets", "4 · Presets",
           "<h3>Presets</h3>"
           "<p>A preset picks a <b>left map</b> and a <b>right map</b>, then how they share the keyboard: Merge, Split, Right or Left only, Layer, a positional crossfade, a velocity switch or crossfade, or a mod wheel crossfade. Only the controls that matter for the chosen mode are shown.</p>"
           "<p>Further down: stacking voices, the LFO, MIDI channels and options, and the arpeggiator.</p>"
           "<p>Manual: <i>Building Presets</i> and <i>Using the Performance Parameters</i>.</p>" },
         { "sending", "5 · Sending to the Prophet",
           "<h3>Transfer</h3>"
           "<p>The editor works offline. <b>Send to Prophet</b> (or Transfer ▸ Transfer to Prophet) writes everything to the sampler and takes a few minutes while the wizard carries your samples across. With <b>Online update</b> on, parameter edits are sent as you make them.</p>" },
         { "disks", "6 · Disk images",
           "<h3>Disks and Gotek</h3>"
           "<p>File ▸ Export Disk Image writes a Prophet 2000 disk (HFE for a Gotek or HxC, or a raw image). Import reads one back. Blank \"null\" disks can be exported too.</p>"
           "<p>Manual: <i>Using Disks</i>.</p>" },
      };
      n = sizeof(T) / sizeof(T[0]);
      return T;
   }

   class GuideFrame : public wxFrame
   {
   public:
      GuideFrame(wxWindow *parent) : wxFrame(parent, wxID_ANY, wxT("Workflow Guide"), wxDefaultPosition, wxSize(860, 560))
      {
         SetBackgroundColour(Theme::PANEL);
         wxSplitterWindow *sp = new wxSplitterWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
         m_list = new wxListBox(sp, wxID_ANY);
         m_html = new wxHtmlWindow(sp, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxHW_SCROLLBAR_AUTO);
         m_html->SetBackgroundColour(wxColour(0x16, 0x16, 0x1a));
         size_t n; const Topic *T = topics(n);
         for(size_t i = 0; i < n; i++) m_list->Append(wxString::FromUTF8(T[i].title));
         sp->SplitVertically(m_list, m_html, 250);
         sp->SetMinimumPaneSize(160);
         wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
         s->Add(sp, 1, wxEXPAND);
         wxBoxSizer *bar = new wxBoxSizer(wxHORIZONTAL);
         wxButton *man = new wxButton(this, wxID_ANY, wxT("Open the Prophet 2000 manual"));
         bar->Add(man, 0, wxALL, 8);
         s->Add(bar, 0, wxEXPAND);
         SetSizer(s);
         m_list->Bind(wxEVT_LISTBOX, [this](wxCommandEvent &) { show(m_list->GetSelection()); });
         man->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { Help::openManual(this); });
         Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &) { Hide(); });
         Theme::apply(this);
         m_html->SetBackgroundColour(wxColour(0x16, 0x16, 0x1a));
         show(0); m_list->SetSelection(0);
      }
      void showTopic(const wxString &id)
      {
         size_t n; const Topic *T = topics(n);
         for(size_t i = 0; i < n; i++) if(id == wxString::FromUTF8(T[i].id)) { m_list->SetSelection((int)i); show((int)i); return; }
      }
   private:
      wxListBox *m_list; wxHtmlWindow *m_html;
      void show(int i)
      {
         size_t n; const Topic *T = topics(n);
         if(i < 0 || (size_t)i >= n) return;
         wxString html = wxT("<html><body bgcolor=\"#16161a\" text=\"#e4e4e6\" link=\"#3db0aa\"><font face=\"Helvetica\" size=\"3\"><h2><font color=\"#6a8fe0\">") + wxString::FromUTF8(T[i].title) + wxT("</font></h2>") + wxString::FromUTF8(T[i].html) + wxT("</font></body></html>");
         m_html->SetPage(html);
      }
   };
   GuideFrame *g_guide = NULL;
}

namespace Help
{
   wxString tipFor(const wxString &context, const wxString &label)
   {
      wxString l = label; l.Replace(wxT("&"), wxEmptyString); l.Trim().Trim(false); l = l.Lower();
      const auto &m = tips();
      if(!context.empty()) { auto it = m.find(context.Lower() + wxT("/") + l); if(it != m.end()) return it->second; }
      auto it = m.find(l);
      return it != m.end() ? it->second : wxString();
   }
   void setContext(const wxString &c) { g_context = c; }
   const wxString &context() { return g_context; }
   void attach(wxWindow *w, const wxString &label)
   {
      if(!w || w->GetToolTip()) return;
      wxString t = tipFor(g_context, label);
      if(!t.empty()) w->SetToolTip(t);
   }
   void showGuide(wxWindow *parent, const wxString &topic)
   {
      if(!g_guide) g_guide = new GuideFrame(parent);
      if(!topic.empty()) g_guide->showTopic(topic);
      g_guide->Show(); g_guide->Raise();
   }
   void openManual(wxWindow *)
   {
      wxString path = wxConfigBase::Get()->Read(wxT("/Help/ManualPath"), wxEmptyString);
      if(!path.empty() && wxFileName::FileExists(path)) { wxLaunchDefaultApplication(path); return; }
      wxLaunchDefaultBrowser(wxString::FromUTF8(MANUAL_URL));
   }
   void chooseManualFile(wxWindow *parent)
   {
      wxFileDialog dlg(parent, wxT("Choose your copy of the Prophet 2000 manual"), wxEmptyString, wxEmptyString, wxT("PDF files (*.pdf)|*.pdf"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if(dlg.ShowModal() == wxID_OK) { wxConfigBase::Get()->Write(wxT("/Help/ManualPath"), dlg.GetPath()); wxConfigBase::Get()->Flush(); }
   }
}
