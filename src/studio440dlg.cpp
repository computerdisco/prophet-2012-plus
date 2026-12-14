#include "types.h"
#include <wx/wx.h>
#include <wx/filedlg.h>
#include <wx/dcbuffer.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <sys/time.h>
#include <stdarg.h>
#include <wx/dnd.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include "audiofile.h"
#include "p2000disk.h"
#include "floppyimage.h"
#include "seq440.h"
#include <algorithm>
#include <math.h>
#include <list>
#include <map>
#include <functional>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "audio.h"
#include "memory.h"
#include "midi.h"
#include "main.h"
#include "studio440dlg.h"
#include "s440widgets.h"
#include "samplehost.h"
#include "sampleeditor440.h"
#include "kitbuilder440.h"

extern "C"
{
   #include "samplerate.h"
}

static const unsigned RATES[3] = { 15625, 31250, 41667 };

// the real 440 sound disk new disk images are built on is remembered between runs
static wxString baseMemoryFile(void) { return wxStandardPaths::Get().GetUserDataDir() + wxT("/studio440base.txt"); }
static wxString rememberedBase(void)
{
   FILE *f = fopen(baseMemoryFile().mb_str(), "r"); if(!f) return wxString();
   char line[1024] = ""; if(!fgets(line, sizeof line, f)) line[0] = 0; fclose(f);
   wxString p = wxString::FromUTF8(line); p.Trim(); return wxFileExists(p) ? p : wxString();
}
static void rememberBase(const wxString &p) { FILE *f = fopen(baseMemoryFile().mb_str(), "w"); if(f) { fprintf(f, "%s\n", (const char *)p.mb_str(wxConvUTF8)); fclose(f); } }
// a copy of a file beside it before it is overwritten
static bool backupFile(const wxString &path, wxString &backup)
{
   wxFileName fn(path); wxDateTime now = wxDateTime::Now();
   backup = fn.GetPath() + wxFileName::GetPathSeparator() + fn.GetName() + wxT("-backup-") + now.Format(wxT("%Y%m%d-%H%M%S")) + wxT(".") + fn.GetExt();
   return wxCopyFile(path, backup, false);
}

// a plain record of what the Studio 440 tab sent and what the 440 answered, kept for diagnosis: ~/Library/Application Support/Prophet2012/studio440.log
static void s440log(const char *fmt, ...)
{
   static FILE *f = NULL; static bool tried = false;
   if(!f && !tried) { tried = true; wxString p = wxStandardPaths::Get().GetUserDataDir() + wxT("/studio440.log"); f = fopen(p.mb_str(), "w"); }
   if(!f) return;
   struct timeval tv; gettimeofday(&tv, NULL); struct tm tmv; time_t t = tv.tv_sec; localtime_r(&t, &tmv);
   fprintf(f, "%02d:%02d:%02d.%03d ", tmv.tm_hour, tmv.tm_min, tmv.tm_sec, (int)(tv.tv_usec / 1000));
   va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap); fputc('\n', f); fflush(f);
}

// the pads as a sample source for the EQ, Blend and Record windows
class PadHost440 : public SampleHost
{
public:
   explicit PadHost440(Studio440Panel *p) : m_p(p) {}
   int slotCount() const override { return 32; }
   uint32_t words(int slot) const override { return m_p->padComplete(slot + 1) ? (uint32_t)m_p->padData(slot + 1).size() : 0; }
   const uint16_t *data(int slot) const override { return m_p->padData(slot + 1).empty() ? NULL : &m_p->padData(slot + 1)[0]; }
   unsigned rate(int slot) const override { return m_p->padRate(slot + 1); }
   std::string name(int slot) const override { return std::string(m_p->padNameStd(slot + 1)); }
   int freeFor(int slot) const override { return m_p->padFreeFor(slot + 1); }
   bool put(int slot, const std::vector<uint16_t> &w, unsigned hz, const std::string &name) override { return m_p->editPut(slot + 1, w, hz, name); }
private:
   Studio440Panel *m_p;
};

Studio440Panel::Studio440Panel(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, MIDI *midi) :
   wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL),
   m_main(main), m_proph(proph), m_audio(audio), m_midi(midi), m_diskMode(false), m_dirty(false), m_compose(false), m_holdInfo(false), m_hostObj(NULL), m_kit(NULL), m_step(0), m_visitedEdit(false), m_outputDone(false), m_capacity(524288), m_cancel(false), m_busy(false), m_alive(std::make_shared<std::atomic<bool>>(true))
{
   SetBackgroundColour(Theme::PANEL);
   SetName(wxT("accent-red"));
   m_page[0] = m_page[1] = m_page[2] = NULL;
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   v->Add(new Header440(this, wxT("STUDIO 440")), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
   m_stepper = new Stepper440(this);
   v->Add(m_stepper, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);

   // ---- the kit: always in view, every step is about these pads ----
   m_pads = new PadGrid440(this);
   v->Add(m_pads, 0, wxEXPAND | wxLEFT | wxRIGHT, 12);
   m_map = new Map440(this);
   v->Add(m_map, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
   m_lcd = new Lcd440(this);
   v->Add(m_lcd, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, 8);

   auto key = [this](wxWindow *p, const wxString &label, int w, bool primary = false) { ThemedButton *b = new ThemedButton(p, wxID_ANY, label, wxDefaultPosition, wxSize(w, 36)); if(primary) b->SetName(wxT("accent-red")); return b; };
   auto help = [this](wxWindow *p, const wxString &t, int wrap) { wxStaticText *s = new wxStaticText(p, wxID_ANY, t); s->SetForegroundColour(Theme::mutedText()); s->Wrap(wrap); return s; };
   const int CARD_W = 470;

   // ================= step 1: LOAD SOUNDS =================
   {
      wxPanel *pg = m_page[0] = new wxPanel(this); pg->SetBackgroundColour(Theme::PANEL);
      wxBoxSizer *ps = new wxBoxSizer(wxVERTICAL);
      wxFlexGridSizer *grid = new wxFlexGridSizer(2, 14, 14); grid->AddGrowableCol(0); grid->AddGrowableCol(1);
      // live 440
      { Card440 *cd = new Card440(pg, wxT("FROM THE 440 OVER MIDI"), RED440); cd->SetMinSize(wxSize(CARD_W, -1)); wxBoxSizer *b = cd->body(); m_liveCard = b;
        wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL);
        m_scan = key(cd, wxT("FIND SOUNDS"), 130, true); m_fetch = key(cd, wxT("FETCH PAD"), 110); m_fetchAll = key(cd, wxT("FETCH ALL"), 110); m_stop = key(cd, wxT("STOP"), 80);
        r->Add(m_scan, 0, wxRIGHT, 8); r->Add(m_fetch, 0, wxRIGHT, 8); r->Add(m_fetchAll, 0, wxRIGHT, 8); r->Add(m_stop);
        b->Add(r, 0, wxBOTTOM, 8);
        b->Add(help(cd, wxT("Take the sounds out of a Studio 440. Connect its MIDI OUT A to your interface's input and the interface's output to its MIDI IN, same MIDI channel, sequencer stopped."), CARD_W - 40), 0, wxBOTTOM, 8);
        m_midiBtn = key(cd, wxT("MIDI PORTS"), 120); b->Add(m_midiBtn, 0, wxBOTTOM, 6);
        m_portsRow = new wxBoxSizer(wxHORIZONTAL);
        m_inCh = new wxChoice(cd, wxID_ANY); m_outCh = new wxChoice(cd, wxID_ANY);
        try
        {
           RtMidiIn *mi = m_midi->getMIDIInDevice(); RtMidiOut *mo = m_midi->getMIDIOutDevice();
           for(unsigned i = 0; mi && i < mi->getPortCount(); i++) m_inCh->Append(wxString::FromUTF8(mi->getPortName(i).c_str()));
           for(unsigned i = 0; mo && i < mo->getPortCount(); i++) m_outCh->Append(wxString::FromUTF8(mo->getPortName(i).c_str()));
        } catch(...) { }
        int ii = std::min<int>(m_midi->getInDeviceID(), (int)m_inCh->GetCount() - 1), oi = std::min<int>(m_midi->getOutDeviceID(), (int)m_outCh->GetCount() - 1);
        if(const char *pf = getenv("P2K_S440_PORT")) { for(unsigned i = 0; i < m_inCh->GetCount(); i++) if(m_inCh->GetString(i).Contains(wxString::FromUTF8(pf))) ii = i; for(unsigned i = 0; i < m_outCh->GetCount(); i++) if(m_outCh->GetString(i).Contains(wxString::FromUTF8(pf))) oi = i; }
        if(ii >= 0) m_inCh->SetSelection(ii); if(oi >= 0) m_outCh->SetSelection(oi);
        wxBoxSizer *pc = new wxBoxSizer(wxVERTICAL);
        pc->Add(caps(cd, wxT("MIDI IN")), 0, wxBOTTOM, 2); pc->Add(m_inCh, 0, wxEXPAND | wxBOTTOM, 6); pc->Add(caps(cd, wxT("MIDI OUT")), 0, wxBOTTOM, 2); pc->Add(m_outCh, 0, wxEXPAND);
        m_portsRow->Add(pc, 1, wxEXPAND); b->Add(m_portsRow, 0, wxEXPAND); b->Show(m_portsRow, false);
        m_inCh->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { applyPorts(); }); m_outCh->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { applyPorts(); });
        m_midiBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { bool on = !m_liveCard->IsShown(m_portsRow); m_liveCard->Show(m_portsRow, on); m_page[0]->Layout(); Layout(); FitInside(); });
        grid->Add(cd, 1, wxEXPAND); }
      // disk image
      { Card440 *cd = new Card440(pg, wxT("FROM A DISK IMAGE"), RED440); cd->SetMinSize(wxSize(CARD_W, -1)); wxBoxSizer *b = cd->body();
        m_open = key(cd, wxT("OPEN DISK IMAGE..."), 200, true); b->Add(m_open, 0, wxBOTTOM, 8);
        b->Add(help(cd, wxT("A Studio 440 sound disk (.hfe from your Gotek). Every sound on it appears on the pads with all of its settings. Or drop the file onto this window."), CARD_W - 40), 0);
        grid->Add(cd, 1, wxEXPAND); }
      // your files
      { Card440 *cd = new Card440(pg, wxT("FROM YOUR OWN FILES"), RED440); cd->SetMinSize(wxSize(CARD_W, -1)); wxBoxSizer *b = cd->body();
        m_import = key(cd, wxT("IMPORT FILES..."), 180, true); m_arrange = key(cd, wxT("AUTO-ARRANGE PADS"), 190);
        { wxBoxSizer *ir = new wxBoxSizer(wxHORIZONTAL); ir->Add(m_import, 0, wxRIGHT, 8); ir->Add(m_arrange, 0); b->Add(ir, 0, wxBOTTOM, 8); }
        wxBoxSizer *o = new wxBoxSizer(wxHORIZONTAL);
        m_rate = new wxChoice(cd, wxID_ANY); m_rate->Append(wxT("41.667 kHz")); m_rate->Append(wxT("31.25 kHz")); m_rate->Append(wxT("15.625 kHz")); m_rate->SetSelection(0);
        m_trim = new wxCheckBox(cd, wxID_ANY, wxT("Trim silence")); m_trim->SetValue(true); m_norm = new wxCheckBox(cd, wxID_ANY, wxT("Normalise")); m_norm->SetValue(true);
        o->Add(caps(cd, wxT("RATE")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6); o->Add(m_rate, 0, wxRIGHT, 14); o->Add(m_trim, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10); o->Add(m_norm, 0, wxALIGN_CENTER_VERTICAL);
        b->Add(o, 0, wxBOTTOM, 6);
        wxBoxSizer *o2 = new wxBoxSizer(wxHORIZONTAL);
        m_mem = new wxChoice(cd, wxID_ANY); m_mem->Append(wxT("512 KW (2-sided disk)")); m_mem->Append(wxT("256 KW (1-sided disk)")); m_mem->SetSelection(0);
        o2->Add(caps(cd, wxT("SOUND RAM")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6); o2->Add(m_mem, 0); b->Add(o2, 0, wxBOTTOM, 8);
        b->Add(help(cd, wxT("WAV or AIFF files. Pick several, or drag them onto the pads. Drag a pad onto another to move or swap them. The memory bar shows how much of the 440's sound memory they use."), CARD_W - 40), 0);
        grid->Add(cd, 1, wxEXPAND); }
      // the prophet
      { Card440 *cd = new Card440(pg, wxT("FROM THE PROPHET"), RED440); cd->SetMinSize(wxSize(CARD_W, -1)); wxBoxSizer *b = cd->body();
        m_fromProph = key(cd, wxT("COPY FROM PROPHET"), 200, true); b->Add(m_fromProph, 0, wxBOTTOM, 8);
        b->Add(help(cd, wxT("Copies the Prophet's samples onto pads 1 to 16, audio and rate unchanged. Dropping a Prophet 2000 disk image here does the same."), CARD_W - 40), 0);
        grid->Add(cd, 1, wxEXPAND); }
      ps->Add(grid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
      wxBoxSizer *nav = new wxBoxSizer(wxHORIZONTAL);
      m_clear = key(pg, wxT("CLEAR EVERYTHING"), 170); m_next0 = key(pg, wxT("NEXT: EDIT  >"), 190, true);
      nav->Add(m_clear, 0); nav->AddStretchSpacer(1); nav->Add(m_next0, 0);
      ps->Add(nav, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
      pg->SetSizer(ps); v->Add(pg, 0, wxEXPAND);
   }
   // ================= step 2: EDIT =================
   {
      wxPanel *pg = m_page[1] = new wxPanel(this); pg->SetBackgroundColour(Theme::PANEL);
      wxBoxSizer *ps = new wxBoxSizer(wxVERTICAL);
      m_kit = new KitBuilder440(pg, this);
      ps->Add(m_kit, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
      wxBoxSizer *nav = new wxBoxSizer(wxHORIZONTAL);
      m_back1 = key(pg, wxT("<  LOAD SOUNDS"), 170); m_next1 = key(pg, wxT("NEXT: SEND OR SAVE  >"), 230, true);
      nav->Add(m_back1, 0); nav->AddStretchSpacer(1); nav->Add(m_next1, 0);
      ps->Add(nav, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
      pg->SetSizer(ps); v->Add(pg, 0, wxEXPAND);
   }
   // ================= step 3: SEND OR SAVE =================
   {
      wxPanel *pg = m_page[2] = new wxPanel(this); pg->SetBackgroundColour(Theme::PANEL);
      wxBoxSizer *ps = new wxBoxSizer(wxVERTICAL);
      wxFlexGridSizer *grid = new wxFlexGridSizer(2, 14, 14); grid->AddGrowableCol(0); grid->AddGrowableCol(1);
      { Card440 *cd = new Card440(pg, wxT("TO THE 440 OVER MIDI"), RED440); cd->SetMinSize(wxSize(CARD_W, -1)); wxBoxSizer *b = cd->body();
        m_sendAudio = key(cd, wxT("SEND AUDIO TO 440"), 200, true); b->Add(m_sendAudio, 0, wxBOTTOM, 8);
        b->Add(help(cd, wxT("Audio only. Each pad goes to the 440's sample with the same number and REPLACES what is there. The 440 gives it default settings and the name MIDIdata."), CARD_W - 40), 0);
        grid->Add(cd, 1, wxEXPAND); }
      { Card440 *cd = new Card440(pg, wxT("TO A DISK FOR THE 440"), RED440); cd->SetMinSize(wxSize(CARD_W, -1)); wxBoxSizer *b = cd->body();
        m_saveKit = key(cd, wxT("NEW DISK IMAGE..."), 190, true); m_saveInto = key(cd, wxT("INTO AN IMAGE..."), 170);
        wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL); r->Add(m_saveKit, 0, wxRIGHT, 8); r->Add(m_saveInto, 0); b->Add(r, 0, wxBOTTOM, 8);
        b->Add(help(cd, wxT("NEW formats and writes a complete .hfe for the Gotek: you only choose its name. BLANK DISK saves an empty formatted disk for samples or for sequences. INTO AN IMAGE puts the kit into a disk image you pick, replacing its sounds (a backup copy is made first). Everything you set in Edit goes with it."), CARD_W - 40), 0, wxBOTTOM, 8);
        m_baseLabel = new wxStaticText(cd, wxID_ANY, wxEmptyString); m_baseLabel->Hide();
        m_baseBtn = key(cd, wxT("BLANK DISK..."), 190);
        b->Add(m_baseLabel, 0); b->Add(m_baseBtn, 0);
        grid->Add(cd, 1, wxEXPAND); }
      { Card440 *cd = new Card440(pg, wxT("TO THE PROPHET"), RED440); cd->SetMinSize(wxSize(CARD_W, -1)); wxBoxSizer *b = cd->body();
        m_dest = new wxChoice(cd, wxID_ANY);
        for(int i = 0; i < 16; i++) m_dest->Append(wxString::Format(wxT("Prophet sample %d%s"), i + 1, m_proph->getSampleWords((uint8_t)i) ? wxT("  (replace)") : wxT("  (empty)")));
        { int pick = 0; for(int i = 0; i < 16; i++) if(!m_proph->getSampleWords((uint8_t)i)) { pick = i; break; } m_dest->SetSelection(pick); }
        m_send = key(cd, wxT("SEND THIS PAD"), 150, true); m_allToProph = key(cd, wxT("ALL PADS"), 120);
        wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL); r->Add(m_dest, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8); r->Add(m_send, 0, wxRIGHT, 8); r->Add(m_allToProph, 0); b->Add(r, 0, wxEXPAND | wxBOTTOM, 8);
        b->Add(help(cd, wxT("Into the Prophet's sample slots at the rate chosen under Load sounds. ALL PADS uses the empty slots only. One undo step."), CARD_W - 40), 0);
        grid->Add(cd, 1, wxEXPAND); }
      { Card440 *cd = new Card440(pg, wxT("TO A FILE"), RED440); cd->SetMinSize(wxSize(CARD_W, -1)); wxBoxSizer *b = cd->body();
        m_save = key(cd, wxT("SAVE PAD AS WAV..."), 200); m_saveAllWav = key(cd, wxT("SAVE ALL PADS AS WAV..."), 230);
        { wxBoxSizer *wr = new wxBoxSizer(wxHORIZONTAL); wr->Add(m_save, 0, wxRIGHT, 8); wr->Add(m_saveAllWav, 0); b->Add(wr, 0, wxBOTTOM, 8); }
        b->Add(help(cd, wxT("The selected pad as a WAV file at its own sample rate."), CARD_W - 40), 0);
        grid->Add(cd, 1, wxEXPAND); }
      ps->Add(grid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
      wxBoxSizer *nav = new wxBoxSizer(wxHORIZONTAL);
      m_back2 = key(pg, wxT("<  EDIT"), 150); nav->Add(m_back2, 0); nav->AddStretchSpacer(1);
      ps->Add(nav, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
      pg->SetSizer(ps); v->Add(pg, 0, wxEXPAND);
   }

   // ---- behaviour ----
   m_stepper->onStep = [this](int i) {
      bool any = false; for(int k = 1; k <= 32; k++) if(m_slots[k].exists) any = true;
      if(i > 0 && !any) { m_holdInfo = false; setStatus(wxT("LOAD SOME SOUNDS FIRST")); setInfo(wxT("THEN EDIT THEM")); m_holdInfo = true; return; }
      showStep(i); };
   updateBaseLabel();
   m_next0->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_stepper->onStep(1); });
   m_next1->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { showStep(2); });
   m_back1->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { showStep(0); });
   m_back2->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { showStep(1); });
   m_sendAudio->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { audioOnlySend(); });
   m_saveKit->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { kitSaveAs(0); });
   m_saveInto->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { kitSaveAs(1); });
   m_baseBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { saveBlankDisk(); });
   m_open->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { openDisk(); });
   m_import->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { importDialog(); });
   m_arrange->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { arrangeKit(); });
   m_fromProph->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { fromProphet(); });
   m_allToProph->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { allToProphet(); });
   m_rate->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { rerate(); });
   m_mem->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { if(m_compose || !m_diskMode) { m_capacity = m_mem->GetSelection() == 1 ? 262144 : 524288; updateButtons(); } });
   m_map->onSelect = [this](int p) { selectPad(p); };
   m_pads->onDropFiles = [this](const wxArrayString &f, int pad) { dropFiles(f, pad); };
   m_clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { clearAll(); });
   m_scan->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { if(m_busy) return; leaveDisk(); startWork([this]() { scanWork(); }); });
   m_fetch->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { int s = selected(); if(s) { std::vector<int> v1(1, s); startWork([this, v1]() { fetchWork(v1); }); } });
   m_fetchAll->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { std::vector<int> v1; for(int s = 1; s <= 32; s++) if(m_slots[s].exists && !m_slots[s].complete) v1.push_back(s); startWork([this, v1]() { fetchWork(v1); }); });
   m_stop->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_cancel = true; });
   m_save->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { saveWav(); });
   m_saveAllWav->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { saveAllWav(); });
   m_send->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { sendToProphet(); });
   m_pads->onSelect = [this]() { selectPad(m_pads->selected()); };
   m_pads->onActivate = [this]() { hear(); };
   m_pads->onMove = [this](int a, int b) { movePad(a, b); };

   {
      wxBoxSizer *h = new wxBoxSizer(wxHORIZONTAL); h->AddStretchSpacer(1); h->Add(v, 0, wxTOP, 8); h->AddStretchSpacer(1);
      SetSizer(h);
   }
   SetScrollRate(0, 12);
   Bind(wxEVT_SIZE, [this](wxSizeEvent &e) { FitInside(); e.Skip(); });
   SetBackgroundColour(Theme::PANEL);
   Theme::apply(this);
   showStep(0);
}

// ---- the guided flow ----
void Studio440Panel::abortTransfer(void)
{
   if(!m_busy) return;
   m_cancel = true;
   for(int i = 0; i < 40 && m_busy; i++) wxMilliSleep(100);        // the worker sends the 440 a CANCEL and finishes
   if(m_busy) { send({ 0xF0, 0x7E, (unsigned char)(m_midi->getChannel() - 1), 0x7D, 0x00, 0xF7 }); wxMilliSleep(200); }
}

void Studio440Panel::showStep(int i)
{
   if(i < 0) i = 0; if(i > 2) i = 2;
   m_step = i; if(i == 1) m_visitedEdit = true;
   for(int k = 0; k < 3; k++) if(m_page[k]) m_page[k]->Show(k == i);
   m_holdInfo = false;
   updateButtons();
   if(m_page[i]) m_page[i]->Layout();
   Layout(); FitInside();
   if(i == 1 && m_kit) m_kit->refresh();
}

void Studio440Panel::updateStepper(void)
{
   bool any = false; for(int s = 1; s <= 32; s++) if(m_slots[s].exists) any = true;
   m_stepper->set(m_step, any, any && m_visitedEdit, m_outputDone, any, any);
}

void Studio440Panel::guide(void)
{
   int n = 0; for(int s = 1; s <= 32; s++) if(m_slots[s].exists) n++;
   int sel = selected();
   if(m_step == 0)
   {
      setStatus(wxT("1  LOAD SOUNDS"));
      setInfo(n ? wxString::Format(wxT("%d ON THE PADS. PICK ONE, OR NEXT"), n) : wxString(wxT("CHOOSE WHERE THEY COME FROM")));
   }
   else if(m_step == 1)
   {
      setStatus(wxT("2  EDIT"));
      setInfo(sel && m_slots[sel].complete ? wxString::Format(wxT("PAD %d %s"), sel, slotName(sel).Upper()) : wxString(wxT("CLICK A PAD THAT HOLDS A SOUND")));
   }
   else
   {
      setStatus(wxT("3  SEND OR SAVE"));
      setInfo(m_dirty ? wxT("YOU HAVE CHANGES NOT YET SAVED") : wxT("CHOOSE WHERE THE KIT GOES"));
   }
}

// after sounds have arrived: lead on to the edit step with a pad selected
void Studio440Panel::advanceAfterLoad(void)
{
   if(m_step != 0) return;
   int first = 0; for(int s = 1; s <= 32 && !first; s++) if(m_slots[s].complete) first = s;
   if(!first) return;
   if(!selected() || !m_slots[selected()].complete) m_pads->select(first);
   showStep(1);
}

void Studio440Panel::autoScan(void) { startWork([this]() { scanWork(); }); }

// use the chosen ports (the app stores MIDI devices by list position, which shifts when a device is plugged in or removed)
void Studio440Panel::applyPorts(void)
{
   if(m_busy) return;
   if(m_inCh->GetSelection() >= 0) m_midi->setInDeviceID((unsigned char)m_inCh->GetSelection());
   if(m_outCh->GetSelection() >= 0) m_midi->setOutDeviceID((unsigned char)m_outCh->GetSelection());
   m_midi->close(); m_midi->init();
   setInfo(m_midi->isMIDIopen() ? wxT("MIDI ready. Press FIND SAMPLES") : wxT("MIDI not open: check the ports above"));
}

Studio440Panel::~Studio440Panel()
{
   delete m_hostObj;
   *m_alive = false; m_cancel = true;
   if(m_thread.joinable()) m_thread.join();
   m_midi->setRawTap(nullptr);
}

// MIDI thread: assemble system exclusive messages (RtMidi usually hands them over whole)
void Studio440Panel::onBytes(const std::vector<unsigned char> &b)
{
   { char t[200] = ""; for(size_t i = 0; i < b.size() && i < 24; i++) snprintf(t + strlen(t), sizeof t - strlen(t), "%02x ", b[i]); s440log("recv %zu bytes: %s", b.size(), t); }
   if(getenv("P2K_S440_DEBUG")) { FILE *f = fopen("/tmp/s440.log", "a"); if(f) { fprintf(f, "rx %d:", (int)b.size()); for(size_t i = 0; i < b.size() && i < 24; i++) fprintf(f, " %02x", b[i]); fprintf(f, "\n"); fclose(f); } }
   std::lock_guard<std::mutex> lk(m_mx);
   for(unsigned char c : b)
   {
      if(c >= 0xF8) continue;
      if(c == 0xF0) m_cur.clear();
      m_cur.push_back(c);
      if(c == 0xF7) { if(m_q.size() < 4096) m_q.push_back(m_cur); m_cur.clear(); }
      if(m_cur.size() > 512) m_cur.clear();
   }
}

void Studio440Panel::flush(void) { std::lock_guard<std::mutex> lk(m_mx); m_q.clear(); m_cur.clear(); }

bool Studio440Panel::wait(std::vector<unsigned char> &m, int ms)
{
   for(; ms > 0 && !m_cancel; ms--)
   {
      { std::lock_guard<std::mutex> lk(m_mx); if(!m_q.empty()) { m = m_q.front(); m_q.pop_front(); return true; } }
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
   }
   return false;
}

void Studio440Panel::send(const std::vector<unsigned char> &m)
{
   if(m.size() < 8 || m[3] != 0x02) { char b[200] = ""; for(size_t i = 0; i < m.size() && i < 24; i++) snprintf(b + strlen(b), sizeof b - strlen(b), "%02x ", m[i]); s440log("send %zu bytes: %s", m.size(), b); }   // (data packets are logged by the caller)
   std::vector<unsigned char> c = m;
   if(m_midi->getMIDIOutDevice()) m_midi->getMIDIOutDevice()->sendMessage(&c);
}

void Studio440Panel::post(std::function<void()> fn)
{
   std::shared_ptr<std::atomic<bool>> alive = m_alive;
   wxTheApp->CallAfter([alive, fn]() { if(*alive) fn(); });
}

void Studio440Panel::startWork(std::function<void()> fn)
{
   m_holdInfo = false;
   if(m_busy) return;
   if(m_main->getTransferInProgress()) { setInfo(wxT("A Prophet transfer is running")); return; }
   if(m_thread.joinable()) m_thread.join();
   if(!m_midi->isMIDIopen()) applyPorts();
   if(!m_midi->isMIDIopen()) { setInfo(wxT("MIDI not open: check the ports above")); return; }
   m_cancel = false; m_busy = true; updateButtons();
   m_audio->stop();
   flush();
   m_midi->setRawTap([this](const std::vector<unsigned char> &b) { onBytes(b); });   // incoming MIDI belongs to this tab only while it works
   m_midi->setSendBlocked(true);                                                     // and nothing from the Prophet side may go out meanwhile
   m_thread = std::thread([this, fn]() { fn(); m_midi->setRawTap(nullptr); m_midi->setSendBlocked(false); m_busy = false; post([this]() { updateButtons(); }); });
}

// request a sample's header; the 440 answers with a dump header if the sample exists
bool Studio440Panel::header(int s, std::vector<unsigned char> &h)
{
   unsigned char ch = (unsigned char)(m_midi->getChannel() - 1);
   flush();
   send({ 0xF0, 0x7E, ch, 0x03, (unsigned char)(s & 0x7f), (unsigned char)((s >> 7) & 0x7f), 0xF7 });
   if(getenv("P2K_S440_DEBUG")) { FILE *f = fopen("/tmp/s440.log", "a"); if(f) { fprintf(f, "tx request %d ch %d open=%d\n", s, ch + 1, (int)m_midi->isMIDIopen()); fclose(f); } }
   // the 440 can take well over a second to answer, so wait up to 0.7 s and only accept the header of THIS sample (a late reply to an earlier request is cancelled)
   for(int waited = 0; waited < 700 && !m_cancel;)
   {
      std::vector<unsigned char> m;
      if(!wait(m, 100)) { waited += 100; continue; }
      if(m.size() >= 21 && m[1] == 0x7E && m[3] == 0x01)
      {
         int got = m[4] | (m[5] << 7);
         if(got == s) { h = m; return true; }
         send({ 0xF0, 0x7E, ch, 0x7D, 0x00, 0xF7 });
      }
   }
   return false;
}

void Studio440Panel::scanWork(void)
{
   s440log("FIND SOUNDS: asking slots 1-32");
   send({ 0xF0, 0x7E, (unsigned char)(m_midi->getChannel() - 1), 0x7D, 0x00, 0xF7 }); std::this_thread::sleep_for(std::chrono::milliseconds(300));   // end any half-finished transfer on the 440 first
   unsigned char ch = (unsigned char)(m_midi->getChannel() - 1);
   int found = 0;
   for(int s = 1; s <= 32 && !m_cancel; s++)
   {
      post([this, s]() { setBusy(true, wxString::Format(wxT("Asking about sample %d..."), s)); });
      std::vector<unsigned char> h;
      bool ok = header(s, h);
      Slot &sl = m_slots[s];
      if(ok)
      {
         int bits = h[6], period = h[7] | (h[8] << 7) | (h[9] << 14);
         sl.known = true; sl.exists = bits == 12 || bits > 0; sl.words = h[10] | (h[11] << 7) | (h[12] << 14);
         sl.hz = period ? (int)(1e9 / period + 0.5) : 0;
         sl.loopStart = h[13] | (h[14] << 7) | (h[15] << 14); sl.loopEnd = h[16] | (h[17] << 7) | (h[18] << 14); sl.loopType = h[19];
         found++;
         send({ 0xF0, 0x7E, ch, 0x7D, 0x00, 0xF7 });   // CANCEL: we only wanted the header
         std::this_thread::sleep_for(std::chrono::milliseconds(250));
      }
      else { sl.known = true; sl.exists = false; }
      post([this, s]() { refreshRow(s); });
   }
   post([this, found]() { setBusy(false, found ? wxString::Format(wxT("Found %d samples. Pick a pad: FETCH"), found) : wxString(wxT("No answer: cables, channel, disk?"))); });
}

// fetch one sample, piecing it together from repeated passes: every whole packet is kept, the rest asked for again
bool Studio440Panel::fetchOne(int s)
{
   Slot &sl = m_slots[s];
   unsigned char ch = (unsigned char)(m_midi->getChannel() - 1);
   int bytesPer = 2, wpp = 60, npk = 0;
   std::vector<unsigned char> have; std::vector<uint16_t> data;
   for(int pass = 1; pass <= 20 && !m_cancel; pass++)
   {
      std::vector<unsigned char> h;
      if(!header(s, h)) { post([this, s, pass]() { setBusy(true, wxString::Format(wxT("Sample %d: retry, pass %d"), s, pass)); }); continue; }
      if(data.empty())
      {
         int bits = h[6]; if(bits < 8 || bits > 16) return false;
         bytesPer = (bits + 6) / 7; wpp = 120 / bytesPer; npk = (sl.words + wpp - 1) / wpp;
         data.assign((size_t)npk * wpp, 2048); have.assign(npk, 0);
      }
      int bits = h[6];
      send({ 0xF0, 0x7E, ch, 0x7F, 0x00, 0xF7 });
      int idx = 0, tries = 0;
      while(idx < npk && !m_cancel)
      {
         std::vector<unsigned char> m;
         if(!wait(m, 1500)) { if(++tries > 2) break; continue; }
         if(m.size() < 7 || m[1] != 0x7E) continue;
         if(m[3] == 0x7D) break;
         if(m[3] != 0x02) continue;
         int pn = m[4]; while((idx & 127) != pn && idx < npk) idx++;
         if(idx >= npk) break;
         unsigned cs = 0x7E ^ m[2] ^ 2 ^ pn; for(int i = 5; i < 125 && i < (int)m.size(); i++) cs ^= m[i]; cs &= 0x7f;
         if(m.size() == 127 && cs == m[125] && !have[idx])
         {
            have[idx] = 1;
            for(int i = 0, w = 0; w < wpp; i += bytesPer, w++)
            {
               unsigned x = 0; for(int k = 0; k < bytesPer; k++) x = (x << 7) | m[5 + i + k];
               x = (x >> (bytesPer * 7 - bits)) & ((1u << bits) - 1);
               int sv = (int)x - (1 << (bits - 1));
               data[(size_t)idx * wpp + w] = (uint16_t)(2048 + (bits >= 12 ? (sv >> (bits - 12)) : (sv << (12 - bits))));
            }
         }
         send({ 0xF0, 0x7E, ch, 0x7F, (unsigned char)pn, 0xF7 });
         idx++; tries = 0;
         if((idx & 15) == 0) { int got = 0; for(int i = 0; i < npk; i++) got += have[i]; post([this, s, pass, got, npk]() { setBusy(true, wxString::Format(wxT("Sample %d pass %d  %d%%"), s, pass, got * 100 / npk)); }); }
      }
      if(idx < npk) { send({ 0xF0, 0x7E, ch, 0x7D, 0x00, 0xF7 }); std::this_thread::sleep_for(std::chrono::milliseconds(300)); }
      int miss = 0; for(int i = 0; i < npk; i++) if(!have[i]) miss++;
      if(!miss) { data.resize(sl.words); sl.data = data; sl.complete = true; return true; }
   }
   return false;
}

void Studio440Panel::fetchWork(const std::vector<int> &slots)
{
   int ok = 0;
   for(int s : slots)
   {
      if(m_cancel) break;
      post([this, s]() { setBusy(true, wxString::Format(wxT("Fetching sample %d..."), s)); });
      if(fetchOne(s)) ok++;
      post([this, s]() { refreshRow(s); });
   }
   post([this, ok, n = (int)slots.size()]() { setBusy(false, ok == n ? wxString::Format(wxT("Fetched %d sample%s."), ok, ok == 1 ? wxT("") : wxT("s")) : wxString::Format(wxT("Fetched %d of %d. FETCH again"), ok, n)); m_holdInfo = true; if(ok) advanceAfterLoad(); });
}

void Studio440Panel::refreshRow(int s)
{
   Slot &sl = m_slots[s];
   m_pads->setState(s, !sl.known ? 0 : !sl.exists ? 1 : sl.complete ? 3 : 2);
}

void Studio440Panel::setStatus(const wxString &t) { m_lcd->setLine(0, t); }
void Studio440Panel::setInfo(const wxString &t) { m_lcd->setLine(1, t); }

void Studio440Panel::refreshAll(void) { for(int s = 1; s <= 32; s++) refreshRow(s); }

void Studio440Panel::setBusy(bool b, const wxString &text) { setStatus(text); (void)b; }

int Studio440Panel::selected(void) const { return m_pads->selected(); }

void Studio440Panel::updateButtons(void)
{
   int s = selected(); bool busy = m_busy; bool ex = s && m_slots[s].exists, done = s && m_slots[s].complete;
   bool anyDone = false, anyPad = false, notFetched = false;
   for(int i = 1; i <= 32; i++) { if(m_slots[i].complete) anyDone = true; if(m_slots[i].exists) anyPad = true; if(m_slots[i].exists && !m_slots[i].complete) notFetched = true; }
   refreshMap();
   m_scan->Enable(!busy); m_stop->Enable(busy); m_fetch->Enable(!busy && ex && !done && !m_diskMode); m_fetchAll->Enable(!busy && notFetched && !m_diskMode);
   m_open->Enable(!busy); m_import->Enable(!busy); m_arrange->Enable(!busy && anyDone); m_fromProph->Enable(!busy); m_clear->Enable(!busy); m_mem->Enable(!busy && !m_diskMode);
   m_trim->Enable(!busy); m_norm->Enable(!busy); m_rate->Enable(!busy); m_midiBtn->Enable(!busy);
   m_next0->Enable(anyPad && !busy); m_next1->Enable(anyDone && !busy); m_back1->Enable(!busy); m_back2->Enable(!busy);
   m_sendAudio->Enable(!busy && anyDone); m_saveKit->Enable(!busy && anyDone); m_saveInto->Enable(!busy && anyDone); m_baseBtn->Enable(!busy); m_save->Enable(!busy && done); m_saveAllWav->Enable(!busy && anyDone); m_send->Enable(!busy && done); m_allToProph->Enable(!busy && anyDone);
   updateStepper();
   if(!busy && !m_holdInfo) guide();                    // the display says what this step is for, until a transfer leaves a message
}

bool Studio440Panel::confirmDiscard(void)
{
   if(!m_dirty) return true;
   return wxMessageBox(wxT("This has changes that are not saved. Discard them?"), wxT("Studio 440"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES;
}

// back to a fresh tab: forgets every pad, fetched sample, open disk and unsaved edit. Nothing on the real 440 is touched.
void Studio440Panel::clearAll(void)
{
   if(m_busy) return;
   if(!confirmDiscard()) return;
   clearHistory(); m_base = Disk440::Disk();
   m_audio->stop();
   m_dirty = false; m_compose = false; m_diskMode = false; m_disk = Disk440::Disk(); m_diskFile.clear(); m_capacity = m_mem->GetSelection() == 1 ? 262144 : 524288;
   for(int s = 1; s <= 32; s++) { m_slots[s] = Slot(); refreshRow(s); }
   m_pads->select(0);
   showParams(); updateButtons();
   setStatus(wxString::Format(wxT("Studio 440 PLUS  ch %d"), (int)m_midi->getChannel())); setInfo(wxT("Cleared. Press FIND SAMPLES"));
}

void Studio440Panel::leaveDisk(void)
{
   if(!m_diskMode && !m_compose) return;
   if(!confirmDiscard()) return;
   m_dirty = false; m_compose = false;
   m_diskMode = false; m_disk = Disk440::Disk();
   for(int s = 1; s <= 32; s++) { m_slots[s] = Slot(); refreshRow(s); }
   showParams(); updateButtons();
}

void Studio440Panel::openDisk(void)
{
   if(m_busy) return;
   if((m_diskMode || m_compose) && !confirmDiscard()) return;
   wxString path;
   if(const char *e = getenv("P2K_S440_DISK")) path = wxString::FromUTF8(e);   // developer aid: skip the file dialog
   else
   {
      wxFileDialog fd(this, wxT("Open a Studio 440 disk image"), wxEmptyString, wxEmptyString, wxT("Disk images (*.hfe;*.img;*.ima)|*.hfe;*.HFE;*.img;*.IMG;*.ima;*.IMA|All files|*.*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if(fd.ShowModal() != wxID_OK) return;
      path = fd.GetPath();
   }
   openDiskPath(path);
}

void Studio440Panel::openDiskPath(const wxString &path)
{
   if(m_busy) return;
   if((m_diskMode || m_compose) && m_dirty && !confirmDiscard()) return;
   {   // a Prophet 2000/2002 disk? load it on the Prophet side, then copy its samples to the pads
      std::vector<uint8_t> img; int sides = 0, bad = 0; std::string e2, what;
      if(Floppy::readImage(std::string(path.mb_str()), img, sides, bad, e2) && P2000Disk::isP2000(img, sides, what))
      {
         m_main->importDiskFile(path);
         fromProphet();
         return;
      }
   }
   Disk440::Disk d; std::string err;
   if(!Disk440::load(std::string(path.mb_str()), d, err)) { setStatus(wxT("Could not read that disk")); setInfo(wxString::FromUTF8(err.c_str())); return; }
   wxString base = wxFileName(path).GetName();
   if(!d.isSoundDisk())
   {
      if(d.type == 1) { setStatus(base); exportSequences(path); return; }
      setStatus(base); setInfo(wxString::FromUTF8(("A " + Disk440::typeName(d.type) + " disk: not read yet").c_str()));
      return;
   }
   m_audio->stop(); clearHistory(); m_base = Disk440::Disk();
   m_disk = d; m_diskMode = true; m_compose = false; m_diskFile = base; m_dirty = false;
   m_capacity = d.sides == 2 ? 524288 : 262144; m_mem->SetSelection(d.sides == 2 ? 0 : 1);
   int n = 0, first = 0;
   for(int s = 1; s <= 32; s++)
   {
      const Disk440::Sound &sn = d.sound[s - 1]; Slot sl; sl.known = true;
      if(sn.present && !sn.words.empty())
      {
         sl.exists = true; sl.complete = true; sl.data = sn.words; sl.words = (int)sn.words.size(); sl.hz = sn.hz; n++; if(!first) first = s;
         sl.loopStart = (int)(sn.a.loopStart - sn.firstWord); sl.loopEnd = (int)(sn.a.loopEnd - sn.firstWord);
      }
      m_slots[s] = sl; refreshRow(s);
   }
   if(first) m_pads->select(first);
   updateButtons();
   setStatus(base); setInfo(wxString::Format(wxT("%d SOUNDS, %s"), n, d.sides == 2 ? wxT("2-SIDED") : wxT("1-SIDED"))); m_holdInfo = true;
   advanceAfterLoad();
}




void Studio440Panel::saveDiskAs(void)
{
   if(!m_diskMode) return;
   wxFileDialog fd(this, wxT("Save the edited disk image as a new file"), wxFileName(wxString::FromUTF8(m_disk.srcPath.c_str())).GetPath(), m_diskFile + wxT("-edit.hfe"), wxT("HFE disk image (*.hfe)|*.hfe|Raw image (*.img)|*.img"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
   if(fd.ShowModal() != wxID_OK) return;
   std::string err;
   if(!Disk440::save(m_disk, std::string(fd.GetPath().mb_str()), err)) { setStatus(wxT("Could not save")); setInfo(wxString::FromUTF8(err.c_str())); return; }
   m_dirty = false; updateButtons();
   setStatus(wxFileName(fd.GetPath()).GetName()); setInfo(wxT("Saved. The original is unchanged."));
}

void Studio440Panel::revertDisk(void)
{
   if(!m_diskMode || !m_dirty) return;
   if(wxMessageBox(wxT("Throw away the unsaved edits to this disk?"), wxT("Studio 440"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
   Disk440::Disk d; std::string err;
   if(!Disk440::load(m_disk.srcPath, d, err)) { setInfo(wxString::FromUTF8(err.c_str())); return; }
   m_disk = d; m_dirty = false; showParams(); updateButtons(); loadEditValue(); setInfo(wxT("Edits reverted"));
}


wxString Studio440Panel::slotName(int s)
{
   if(m_diskMode) return wxString::FromUTF8(m_disk.sound[s - 1].name.c_str());
   if(!m_slots[s].name.empty()) return wxString::FromUTF8(m_slots[s].name.c_str());
   return wxString::Format(wxT("440 S%d"), s);
}

void Studio440Panel::refreshMap(void)
{
   if(m_kit) m_kit->refresh();
   std::vector<Map440::Seg> segs;
   for(int s = 1; s <= 32; s++) if(m_slots[s].exists && m_slots[s].words > 0) segs.push_back({ s, (unsigned)m_slots[s].words, slotName(s) });
   m_map->set(segs, m_capacity, selected());
}

// turn imported audio into the pad's sample: optional trim and normalise, resample to the chosen rate, 12 bit, and keep it inside the sound RAM
bool Studio440Panel::fillPad(int pad, const std::vector<uint16_t> &orig, unsigned origHz, const std::string &name, wxString &why, bool raw)
{
   static const unsigned T[3] = { 41667, 31250, 15625 };
   unsigned target = raw ? origHz : T[std::max(0, std::min(2, m_rate->GetSelection()))];       // raw: a copy from the Prophet keeps its audio and rate exactly
   std::vector<float> x(orig.size());
   for(size_t i = 0; i < x.size(); i++) x[i] = ((int)orig[i] - 2048) / 2048.0f;
   size_t a = 0, b = x.size();
   if(m_trim->GetValue() && !raw)
   {
      const float thr = 0.004f;
      while(a < b && fabsf(x[a]) < thr) a++;
      while(b > a && fabsf(x[b - 1]) < thr) b--;
      size_t margin = (size_t)(origHz * 0.006);
      a = a > margin ? a - margin : 0; b = std::min<size_t>(x.size(), b + margin);
   }
   if(b <= a + 16) { why = wxT("that file is silent"); return false; }
   std::vector<float> y(x.begin() + a, x.begin() + b);
   float pk = 1e-6f; for(float v : y) pk = std::max(pk, fabsf(v));
   if(raw) { }
   else if(m_norm->GetValue()) { float g = 0.97f / pk; for(float &v : y) v *= g; }
   else if(pk > 0.99f) { for(float &v : y) v = v / pk * 0.99f; }
   std::vector<float> o;
   if(fabs((double)origHz - target) > 200)
   {
      o.resize((size_t)(y.size() * (double)target / origHz) + 64);
      SRC_DATA sd; memset(&sd, 0, sizeof(sd)); sd.data_in = &y[0]; sd.data_out = &o[0]; sd.input_frames = (long)y.size(); sd.output_frames = (long)o.size(); sd.src_ratio = (double)target / origHz;
      src_simple(&sd, SRC_SINC_MEDIUM_QUALITY, 1); o.resize((size_t)sd.output_frames_gen);
   }
   else { o = y; target = origHz; }
   std::vector<uint16_t> w(o.size());
   for(size_t i = 0; i < o.size(); i++) { int v = 2048 + (int)floor(std::max(-1.0f, std::min(1.0f, o[i])) * 2047.0f + 0.5f); w[i] = (uint16_t)std::max(0, std::min(4095, v)); }
   unsigned usedOthers = 0; for(int i = 1; i <= 32; i++) if(i != pad && m_slots[i].exists) usedOthers += m_slots[i].words;
   unsigned freeW = m_capacity > usedOthers ? m_capacity - usedOthers : 0;
   if(w.size() > freeW) { why = wxString::Format(wxT("needs %.1f KW at this rate but only %.1f KW is free: try a lower rate or a shorter file"), w.size() / 1024.0, freeW / 1024.0); return false; }
   Slot sl; sl.known = true; sl.exists = true; sl.complete = true; sl.data = w; sl.words = (int)w.size(); sl.hz = (int)target; sl.name = name; sl.orig = orig; sl.origHz = origHz;
   if(m_slots[pad].prmSet)                                   // keep the settings made in the Kit Builder; only the sample lengths change
   {
      sl.prm = m_slots[pad].prm; sl.prmSet = true; uint32_t last = (uint32_t)w.size() - 1;
      for(Disk440::Sub *u : { &sl.prm.a, &sl.prm.b }) { u->start = 0; u->end = last; u->loopStart = 0; u->loopEnd = last; }
      sl.prm.name = name;
   }
   m_slots[pad] = sl;
   return true;
}

void Studio440Panel::importDialog(void)
{
   if(m_busy) return;
   wxFileDialog fd(this, wxT("Choose samples for the pads"), wxEmptyString, wxEmptyString, wxT("Audio files (*.wav;*.aif;*.aiff;*.aifc)|*.wav;*.WAV;*.aif;*.AIF;*.aiff;*.AIFF;*.aifc;*.AIFC|All files|*.*"), wxFD_OPEN | wxFD_MULTIPLE | wxFD_FILE_MUST_EXIST);
   if(fd.ShowModal() != wxID_OK) return;
   wxArrayString f; fd.GetPaths(f);
   importFiles(f, selected());
}

bool Studio440Panel::dropFiles(const wxArrayString &files, int pad)
{
   if(files.IsEmpty() || m_busy) return false;
   wxString l = files[0].Lower();
   if(l.EndsWith(wxT(".hfe")) || l.EndsWith(wxT(".img")) || l.EndsWith(wxT(".ima"))) { openDiskPath(files[0]); return true; }
   importFiles(files, pad);
   return true;
}

void Studio440Panel::importFiles(const wxArrayString &files, int startPad)
{
   if(m_busy || files.IsEmpty()) return;
   if(m_diskMode)
   {
      if(!confirmDiscard()) return;
      m_diskMode = false; m_disk = Disk440::Disk(); m_dirty = false; for(int s = 1; s <= 32; s++) { m_slots[s] = Slot(); refreshRow(s); }
      m_capacity = m_mem->GetSelection() == 1 ? 262144 : 524288;
   }
   m_audio->stop(); clearHistory();
   int pad = startPad >= 1 ? startPad : 1, done = 0, skipped = 0, firstPad = 0; wxString lastWhy;
   auto nextFree = [&](int from) { for(int k = 0; k < 32; k++) { int p = ((from - 1 + k) % 32) + 1; if(!m_slots[p].exists) return p; } return 0; };
   bool first = true;
   for(const wxString &f : files)
   {
      int p = (first && startPad >= 1 && m_slots[startPad].exists && m_compose) ? startPad : nextFree(pad);   // dropped on a used pad: replace it
      first = false;
      if(!p) { skipped++; lastWhy = wxT("all 32 pads are full"); continue; }
      wxString path = f, why;
      if(AudioFile::isAiff(f)) { path = AudioFile::toTempWav(f, why); if(path.empty()) { skipped++; lastWhy = why; continue; } }
      std::vector<uint16_t> w; unsigned hz = 0;
      if(!AudioFile::read(path, w, hz, why) || w.empty()) { skipped++; lastWhy = why.empty() ? wxString(wxT("could not read that file")) : why; continue; }
      wxString base = wxFileName(f).GetName().Upper();                 // the whole name is kept; only the disk carries 8 letters
      if(!fillPad(p, w, hz, std::string(base.mb_str()), why)) { skipped++; lastWhy = why; continue; }
      m_compose = true; m_dirty = true; done++; if(!firstPad) firstPad = p;
      pad = p % 32 + 1; refreshRow(p);
   }
   if(firstPad) m_pads->select(firstPad);
   updateButtons();
   setStatus(wxT("YOUR KIT"));
   if(skipped) setInfo(wxString::Format(wxT("%d ADDED, %d SKIPPED: %s"), done, skipped, lastWhy.Upper()));
   else setInfo(wxString::Format(wxT("%d SAMPLE%s ADDED"), done, done == 1 ? wxT("") : wxT("S")));
   m_holdInfo = true;
   if(done) advanceAfterLoad();
}

Disk440::Sound &Studio440Panel::soundParams(int pad)
{
   if(m_diskMode) return m_disk.sound[pad - 1];
   Slot &sl = m_slots[pad];
   if(!sl.prmSet)
   {
      int rate = sl.hz > 35000 ? 2 : sl.hz > 20000 ? 1 : 0;
      Disk440::initDefaults(sl.prm, sl.name.empty() ? std::string("MIDIdata") : sl.name, rate);
      uint32_t len = sl.words > 0 ? (uint32_t)sl.words - 1 : 0;
      sl.prm.a.end = sl.prm.b.end = len; sl.prm.a.loopEnd = sl.prm.b.loopEnd = len;
      if(!sl.name.empty()) sl.prm.name = sl.name;                         // initDefaults keeps 8 letters: the full name stays here, the disk takes the first 8
      sl.prmSet = true;
   }
   return sl.prm;
}

void Studio440Panel::selectPad(int p)
{
   m_holdInfo = false; m_pads->select(p);
   if(m_step == 0 && p >= 1 && p <= 32 && m_slots[p].complete && !m_busy) { showStep(1); return; }          // choosing a sound on the first step leads straight on to editing it
   updateButtons();
}

void Studio440Panel::setPadName(int pad, const std::string &name)
{
   if(pad < 1 || pad > 32) return;
   std::string n = name;
   if(m_diskMode) m_disk.sound[pad - 1].name = name.substr(0, 8);              // an opened disk holds 8 letters
   else { m_slots[pad].name = n; if(m_slots[pad].prmSet) m_slots[pad].prm.name = n; }
   m_dirty = true; updateButtons(); showParams();
}

// A sequence disk: the sequences it holds are listed and can be written as MIDI files (one per sequence, named with their place on the disk).
void Studio440Panel::exportSequences(const wxString &path)
{
   Seq440::Disk sd; std::string err;
   if(!Seq440::load(std::string(path.mb_str()), sd, err)) { setStatus(wxT("Could not read the sequences")); setInfo(wxString::FromUTF8(err.c_str())); m_holdInfo = true; return; }
   int n = 0; wxString list;
   for(auto &s : sd.seq) if(!s.empty)
   {
      n++; if(n <= 12) list += wxString::Format(wxT("  %02d  %s   %d bar%s, %d/%d, %.0f BPM, %zu events\n"), s.index, wxString::FromUTF8(s.name.c_str()), s.bars, s.bars == 1 ? wxT("") : wxT("s"), s.timeNum, s.timeDenom, s.bpm, s.events.size());
   }
   if(n > 12) list += wxString::Format(wxT("  ... and %d more\n"), n - 12);
   if(!n) { setStatus(wxFileName(path).GetName()); setInfo(wxT("A SEQUENCE DISK WITH NO SEQUENCES ON IT")); m_holdInfo = true; return; }
   setStatus(wxFileName(path).GetName()); setInfo(wxString::Format(wxT("SEQUENCE DISK: %d SEQUENCE%s"), n, n == 1 ? wxT("") : wxT("S"))); m_holdInfo = true;
   wxString dir; const char *envDir = getenv("P2K_S440_SEQDIR");
   if(envDir) dir = wxString::FromUTF8(envDir);
   else
   {
      wxString msg = wxString::Format(wxT("This is a Studio 440 SEQUENCE disk with %d sequence%s:\n\n%s\nOpen them in the Sequencer to play and edit, or write them as standard MIDI files for any music software?\n\nPad hits become drum notes on MIDI channel 10 (sound set B on channel 11): sound 1 is note 36 (C1), sound 2 is 37, and so on. MIDI notes you recorded keep their channels. Tempo, time signature and bars come across; pad pitch, pan and level are not written."), n, n == 1 ? wxT("") : wxT("s"), list);
      if(!sd.warnings.empty()) msg += wxT("\n\nNote: ") + wxString::FromUTF8(sd.warnings.c_str());
      wxMessageDialog q(this, msg, wxT("Sequence disk"), wxYES_NO | wxCANCEL | wxICON_QUESTION); q.SetYesNoCancelLabels(wxT("Open in the Sequencer"), wxT("Export MIDI files..."), wxT("Not now"));
      int ans = q.ShowModal(); if(ans == wxID_YES) { m_main->openSequencerDisk(path); return; } if(ans != wxID_NO) return;
      wxDirDialog dd(this, wxT("Choose a folder for the MIDI files"), wxFileName(path).GetPath(), wxDD_DEFAULT_STYLE | wxDD_NEW_DIR_BUTTON);
      if(dd.ShowModal() != wxID_OK) return;
      dir = dd.GetPath();
   }
   wxString stem = wxFileName(path).GetName(); int done = 0; wxString first;
   for(auto &s : sd.seq) if(!s.empty)
   {
      wxString fn = dir + wxFileName::GetPathSeparator() + wxString::Format(wxT("%s %02d %s.mid"), stem, s.index, wxString::FromUTF8(Seq440::safeName(s.name).c_str()));
      std::string e2; if(Seq440::writeMidi(s, std::string(fn.mb_str()), e2)) { done++; if(first.IsEmpty()) first = fn; }
   }
   setStatus(wxString::Format(wxT("%d MIDI FILE%s WRITTEN"), done, done == 1 ? wxT("") : wxT("S"))); setInfo(wxString::FromUTF8(dir.mb_str(wxConvUTF8)).Upper()); m_holdInfo = true;
}

// An empty formatted disk for the Gotek: SAMPLE (a sound disk with all 32 places free) or SEQUENCE (as the 440 formats a disk; it takes sequences from the first save).
void Studio440Panel::saveBlankDisk(void)
{
   if(m_busy) return;
   wxMessageDialog q(this, wxT("Which kind of blank disk?"), wxT("Blank disk"), wxYES_NO | wxCANCEL | wxICON_QUESTION);
   q.SetYesNoCancelLabels(wxT("SAMPLE DISK"), wxT("SEQUENCE DISK"), wxT("Cancel"));
   int a = q.ShowModal(); if(a != wxID_YES && a != wxID_NO) return;
   bool seq = a == wxID_NO;
   wxFileDialog sd(this, seq ? wxT("Save a blank sequence disk") : wxT("Save a blank sample disk"), wxEmptyString, seq ? wxT("BLANK SEQ.hfe") : wxT("BLANK SAMPLE.hfe"), wxT("HFE disk image (*.hfe)|*.hfe|Raw image (*.img)|*.img"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
   if(sd.ShowModal() != wxID_OK) return;
   Disk440::Disk b; std::string err; bool ok;
   // both kinds are the same disk, formatted with the file tables and its type left undecided: the 440 takes sounds or sequences on the first save and makes it that kind
   // (a disk already marked as sounds would warn "not empty"). This is the layout that saved on the 440 without complaint.
   Disk440::blankDisk(b); std::vector<Disk440::Sound> kit(32); std::string out(sd.GetPath().mb_str());
   ok = Disk440::buildDisk(b, kit.data(), out, err, true);
   if(ok) { std::vector<uint8_t> img; int sides = 0, bad = 0; ok = Floppy::readImage(out, img, sides, bad, err);
            if(ok) { uint8_t *d = &img[Floppy::secOffset(0, 0, sides, 5)]; d[24] = 0xFF; d[25] = 0xFF; memcpy(d + 58, "notnamed", 8); ok = Floppy::writeImage(out, img, sides, err); } }
   if(!ok) { setStatus(wxT("Could not save")); setInfo(wxString::FromUTF8(err.c_str())); }
   else { setStatus(wxFileName(sd.GetPath()).GetName()); setInfo(seq ? wxT("BLANK SEQ DISK SAVED") : wxT("BLANK SAMPLE DISK SAVED")); }
   m_holdInfo = true;
}

void Studio440Panel::updateBaseLabel(void)
{
   wxString b = rememberedBase();
   if(!m_base.img.empty()) b = wxString::FromUTF8(m_base.srcPath.c_str());
   m_baseLabel->SetLabel(b.IsEmpty() ? wxString(wxT("New disk images are built on a real 440 sound disk. You choose one the first time.")) : wxString(wxT("Built on: ")) + wxFileName(b).GetFullName());
}

// Saving the kit as a disk, two ways. 0: a NEW disk image (built on a real 440 sound disk that is remembered). 1: INTO an existing image you pick:
// its sounds are replaced by the kit, after a backup copy of the file is made beside it.
void Studio440Panel::kitSaveAs(int mode)
{
   if(m_busy) return;
   const char *envBase = getenv("P2K_S440_BASE"), *envOut = getenv("P2K_S440_OUT");        // developer aid: no dialogs
   Disk440::Disk base; std::string err;
   wxString outPath, basePath;
   bool overwrite = false;

   if(m_diskMode)                                                       // an opened disk: settings-only edits keep its layout exactly
   {
      if(mode == 0) { saveDiskAs(); return; }
      wxFileDialog fd(this, wxT("Write the edited disk into which image?"), wxFileName(wxString::FromUTF8(m_disk.srcPath.c_str())).GetPath(), wxFileName(wxString::FromUTF8(m_disk.srcPath.c_str())).GetFullName(), wxT("Disk images (*.hfe;*.img;*.ima)|*.hfe;*.HFE;*.img;*.IMG;*.ima;*.IMA|All files|*.*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if(fd.ShowModal() != wxID_OK) return;
      if(fd.GetPath() == wxString::FromUTF8(m_disk.srcPath.c_str()))
      {
         if(wxMessageBox(wxT("Write your changes into this disk image?\n\nA backup copy of the file is made first, beside it."), wxT("Into an image"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
         wxString bk; if(!backupFile(fd.GetPath(), bk)) { setStatus(wxT("Could not make a backup")); setInfo(wxT("Nothing was changed")); m_holdInfo = true; return; }
         if(!Disk440::save(m_disk, std::string(fd.GetPath().mb_str()), err, true)) { setStatus(wxT("Could not save")); setInfo(wxString::FromUTF8(err.c_str())); m_holdInfo = true; return; }
         m_dirty = false; updateButtons(); setStatus(wxFileName(fd.GetPath()).GetName()); setInfo(wxT("WRITTEN. BACKUP: ") + wxFileName(bk).GetFullName().Upper()); m_holdInfo = true; m_outputDone = true; updateStepper();
         return;
      }
      // another image: the opened disk becomes a kit and goes into that image
      if(!kitFromDisk()) return;
      basePath = fd.GetPath(); outPath = basePath; overwrite = true;
   }

   int count = 0; unsigned total = 0; for(int s = 1; s <= 32; s++) if(m_slots[s].complete) { count++; total += m_slots[s].words; }
   if(!count) { setInfo(wxT("No sounds on the pads yet")); return; }

   if(envBase && envOut) { basePath = wxString::FromUTF8(envBase); outPath = wxString::FromUTF8(envOut); }
   else if(mode == 1 && basePath.IsEmpty() && getenv("P2K_S440_INTO")) { basePath = wxString::FromUTF8(getenv("P2K_S440_INTO")); outPath = basePath; overwrite = true; }       // developer aid: no dialogs
   else if(mode == 1 && basePath.IsEmpty())
   {
      wxFileDialog fd(this, wxT("Which disk image should the kit be written into? Its sounds are replaced."), wxEmptyString, wxEmptyString, wxT("Disk images (*.hfe;*.img;*.ima)|*.hfe;*.HFE;*.img;*.IMG;*.ima;*.IMA|All files|*.*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if(fd.ShowModal() != wxID_OK) return;
      basePath = fd.GetPath(); outPath = basePath; overwrite = true;
   }
   else if(mode == 0)
   {
      if(!m_base.img.empty()) basePath = wxString::FromUTF8(m_base.srcPath.c_str());               // a disk that was turned into a kit
   }
   if(mode == 0 && !overwrite && !envBase && m_base.img.empty()) Disk440::blankDisk(base);             // a new disk is formatted by the app itself
   else if(mode == 0 && !overwrite && !m_base.img.empty() && !envBase) base = m_base;                  // a disk that was turned into a kit: it is already loaded
   else if(!Disk440::load(std::string(basePath.mb_str()), base, err) || !base.isSoundDisk()) { setStatus(wxT("Not usable as a base")); setInfo(err.empty() ? wxString(wxT("That is not a Studio 440 sound disk")) : wxString::FromUTF8(err.c_str())); m_holdInfo = true; return; }
   unsigned cap = Disk440::ramWords(base);
   if(total > cap) { setStatus(wxT("Kit too big for that disk")); setInfo(wxString::Format(wxT("%.1f KW NEEDED, %u KW ON A %d-SIDED DISK"), total / 1024.0, cap / 1024, base.sides)); m_holdInfo = true; return; }
   if(outPath.IsEmpty())
   {
      wxFileDialog sd(this, wxT("Save the kit as a new disk image"), basePath.IsEmpty() ? wxString() : wxFileName(basePath).GetPath(), wxT("MY KIT.hfe"), wxT("HFE disk image (*.hfe)|*.hfe|Raw image (*.img)|*.img"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
      if(sd.ShowModal() != wxID_OK) return;
      outPath = sd.GetPath();
   }
   wxString bk;
   if(overwrite)
   {
      if(!getenv("P2K_S440_INTO") && wxMessageBox(wxString::Format(wxT("Replace the sounds on \"%s\" with this kit (%d sound%s)?\n\nA backup copy of the file is made first, beside it."), wxFileName(outPath).GetFullName(), count, count == 1 ? wxT("") : wxT("s")), wxT("Into an image"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
      if(!backupFile(outPath, bk)) { setStatus(wxT("Could not make a backup")); setInfo(wxT("Nothing was changed")); m_holdInfo = true; return; }
   }
   std::vector<Disk440::Sound> kit(32);
   for(int s = 1; s <= 32; s++)
   {
      const Slot &sl = m_slots[s]; if(!sl.complete) continue;
      Disk440::Sound k = soundParams(s); k.words = sl.data; k.present = true; k.begin = 0; k.rate = sl.hz > 35000 ? 2 : sl.hz > 20000 ? 1 : 0;
      kit[s - 1] = k;
   }
   if(!Disk440::buildDisk(base, kit.data(), std::string(outPath.mb_str()), err, overwrite)) { setStatus(wxT("Could not save")); setInfo(wxString::FromUTF8(err.c_str())); m_holdInfo = true; return; }
   m_dirty = false; m_outputDone = true; updateBaseLabel(); updateButtons();
   setStatus(wxFileName(outPath).GetName());
   setInfo(overwrite ? wxT("WRITTEN. BACKUP: ") + wxFileName(bk).GetFullName().Upper() : wxString::Format(wxT("SAVED %d SOUNDS. LOAD IT FROM THE GOTEK"), count)); m_holdInfo = true;
}

void Studio440Panel::markEdited(void) { m_dirty = true; updateButtons(); showParams(); }

// ---- sending audio to the 440 (MIDI Sample Dump Standard; the 440 stores it under the pad's number with default settings) ----
bool Studio440Panel::sdsSend(int pad, wxString &why)
{
   const Slot &sl = m_slots[pad];
   const unsigned char ch = (unsigned char)(m_midi->getChannel() - 1);
   const unsigned n = (unsigned)sl.data.size(), period = (unsigned)(1e9 / (sl.hz ? sl.hz : 31250) + 0.5);
   if(!n) { why = wxT("nothing to send"); return false; }
   auto b7 = [](unsigned v, int k) { return (unsigned char)((v >> (7 * k)) & 0x7F); };
   std::vector<unsigned char> hd = { 0xF0, 0x7E, ch, 0x01, b7(pad, 0), b7(pad, 1), 12, b7(period, 0), b7(period, 1), b7(period, 2), b7(n, 0), b7(n, 1), b7(n, 2),
                                     b7(n - 1, 0), b7(n - 1, 1), b7(n - 1, 2), b7(n - 1, 0), b7(n - 1, 1), b7(n - 1, 2), 0x7F, 0xF7 };   // loop points equal = loop off
   s440log("SEND pad %d: %u words, %u Hz", pad, n, sl.hz);
   send({ 0xF0, 0x7E, ch, 0x7D, 0x00, 0xF7 }); std::this_thread::sleep_for(std::chrono::milliseconds(300));       // end any half-finished transfer on the 440 first
   flush(); send(hd);
   bool closed = false;
   // the 440 answers a header at once: ACK (go on), WAIT (it is preparing: wait for ACK) or CANCEL (it cannot take the sample)
   for(int waited = 0; waited < 2200 && !m_cancel;)
   {
      std::vector<unsigned char> m;
      if(!wait(m, 50)) { waited += 50; continue; }
      if(m.size() < 6 || m[1] != 0x7E) continue;
      if(m[3] == 0x7F) { closed = true; break; }
      if(m[3] == 0x7D) { why = wxT("the 440 refused it: its sample memory is probably full (delete a sound on the 440 first), or it is busy (sequencer stopped, no disk or edit screen)"); return false; }
      if(m[3] == 0x7C)
      {
         post([this, pad]() { setStatus(wxString::Format(wxT("440 is preparing pad %d..."), pad)); });
         bool got = false;
         for(int w2 = 0; w2 < 40000 && !m_cancel;) { std::vector<unsigned char> m2; if(!wait(m2, 50)) { w2 += 50; continue; } if(m2.size() >= 6 && m2[1] == 0x7E) { if(m2[3] == 0x7F) { got = true; break; } if(m2[3] == 0x7D) { why = wxT("the 440 cancelled the transfer"); return false; } } }
         if(!got) { why = wxT("the 440 did not become ready"); return false; }
         closed = true; break;
      }
   }
   if(m_cancel) { send({ 0xF0, 0x7E, ch, 0x7D, 0x00, 0xF7 }); why = wxT("stopped"); return false; }
   s440log("header answered: %s loop", closed ? "closed" : "OPEN (no answer within 2.2 s)");
   const unsigned npk = (n + 59) / 60;
   for(unsigned pk = 0; pk < npk && !m_cancel; pk++)
   {
      std::vector<unsigned char> p(127);
      p[0] = 0xF0; p[1] = 0x7E; p[2] = ch; p[3] = 0x02; p[4] = (unsigned char)(pk & 0x7F);
      unsigned char cs = 0x7E ^ ch ^ 0x02 ^ p[4];
      for(int i = 0; i < 60; i++)
      {
         unsigned idx = pk * 60 + i, w = idx < n ? sl.data[idx] : 2048, x = (w & 0xFFF) << 2;
         p[5 + 2 * i] = (unsigned char)((x >> 7) & 0x7F); p[6 + 2 * i] = (unsigned char)(x & 0x7F);
      }
      for(int i = 5; i < 125; i++) cs ^= p[i];
      p[125] = cs & 0x7F; p[126] = 0xF7;
      bool acked = false;
      for(int attempt = 0; attempt < 4 && !acked && !m_cancel; attempt++)
      {
         send(p);
         if(!closed) { std::this_thread::sleep_for(std::chrono::milliseconds(25)); acked = true; break; }
         for(int waited = 0; waited < 3000 && !m_cancel;)
         {
            std::vector<unsigned char> m;
            if(!wait(m, 20)) { waited += 20; continue; }
            if(m.size() < 6 || m[1] != 0x7E) continue;
            if(m[3] == 0x7F) { acked = true; break; }
            if(m[3] == 0x7E) break;                                     // NAK: send this packet again
            if(m[3] == 0x7D) { why = wxT("the 440 cancelled the transfer"); return false; }
         }
      }
      if(m_cancel) break;
      if(!acked) { s440log("NO ACK for packet %u of %u: giving up", pk + 1, npk); send({ 0xF0, 0x7E, ch, 0x7D, 0x00, 0xF7 }); why = wxString::Format(wxT("no answer from the 440 at packet %u of %u"), pk + 1, npk); return false; }
      if((pk & 7) == 0) post([this, pad, pk, npk]() { setStatus(wxString::Format(wxT("Sending pad %d  %u%%"), pad, pk * 100 / npk)); });
   }
   if(m_cancel) { send({ 0xF0, 0x7E, ch, 0x7D, 0x00, 0xF7 }); why = wxT("stopped"); return false; }
   return true;
}

void Studio440Panel::sendWork(const std::vector<int> &pads)
{
   int ok = 0; wxString lastWhy;
   for(int p : pads)
   {
      if(m_cancel) break;
      post([this, p]() { setStatus(wxString::Format(wxT("Sending pad %d to the 440..."), p)); });
      wxString why;
      if(sdsSend(p, why)) ok++; else { lastWhy = why; break; }
   }
   post([this, ok, n = (int)pads.size(), lastWhy]() { setStatus(ok == n ? wxString::Format(wxT("Sent %d pad%s to the 440"), ok, ok == 1 ? wxT("") : wxT("s")) : wxString::Format(wxT("Sent %d of %d"), ok, n)); setInfo(ok == n ? wxString(wxT("They are named MIDIdata on the 440")) : lastWhy); m_holdInfo = true; });
}

void Studio440Panel::audioOnlySend(void)
{
   if(m_busy) return;
   int s = selected(); std::vector<int> all; for(int i = 1; i <= 32; i++) if(m_slots[i].complete) all.push_back(i);
   if(all.empty()) return;
   wxString list; for(size_t i = 0; i < all.size() && i < 12; i++) list += wxString::Format(wxT("%s%d"), i ? wxT(", ") : wxT(""), all[i]); if(all.size() > 12) list += wxT(", ...");
   std::vector<int> pads;
   if(s && m_slots[s].complete && all.size() > 1)
   {
      wxMessageDialog d(this, wxString::Format(wxT("Send audio to the 440's samples under the same numbers?\n\nThis pad only: %d\nAll pads: %s\n\nWhatever the 440 holds in those numbers is REPLACED, and the new sounds get default settings and the name MIDIdata. The 440's sequencer must be stopped."), s, list), wxT("Send to the 440"), wxYES_NO | wxCANCEL | wxICON_QUESTION);
      d.SetYesNoCancelLabels(wxT("All pads"), wxT("This pad only"), wxT("Cancel"));
      int r = d.ShowModal();
      if(r == wxID_YES) pads = all; else if(r == wxID_NO) pads.push_back(s); else return;
   }
   else
   {
      int only = (s && m_slots[s].complete) ? s : all[0];
      if(wxMessageBox(wxString::Format(wxT("Send pad %d to the 440's sample %d?\n\nWhatever the 440 holds in sample %d is REPLACED, and the new sound gets default settings and the name MIDIdata. The 440's sequencer must be stopped."), only, only, only), wxT("Send to the 440"), wxOK | wxCANCEL | wxICON_QUESTION, this) != wxOK) return;
      pads.push_back(only);
   }
   startWork([this, pads]() { sendWork(pads); });
}

SampleHost *Studio440Panel::host(void) { if(!m_hostObj) m_hostObj = new PadHost440(this); return m_hostObj; }

std::string Studio440Panel::padNameStd(int pad) { return std::string(slotName(pad).mb_str()); }

int Studio440Panel::padFreeFor(int pad)
{
   unsigned others = 0; for(int i = 1; i <= 32; i++) if(i != pad && m_slots[i].exists) others += m_slots[i].words;
   return m_capacity > others ? (int)(m_capacity - others) : 0;
}

uint32_t Studio440Panel::padPoint(int pad, int field)
{
   if(!hasSound(pad)) return 0;
   Disk440::Sound &s = soundParams(pad); const Disk440::Sub &u = s.a; uint32_t base = m_diskMode ? s.firstWord : s.begin;
   uint32_t v = field == 0 ? u.start : field == 1 ? u.end : field == 2 ? u.loopStart : u.loopEnd;
   return v >= base ? v - base : 0;
}

void Studio440Panel::setPadPoint(int pad, int field, uint32_t rel, int sets)
{
   if(!hasSound(pad)) return;
   Disk440::Sound &s = soundParams(pad); uint32_t base = m_diskMode ? s.firstWord : s.begin;
   uint32_t top = m_slots[pad].words > 0 ? (uint32_t)m_slots[pad].words - 1 : 0; if(rel > top) rel = top;
   for(int k = 0; k < 2; k++)
   {
      if(!(sets == k || sets == 2)) continue;
      Disk440::Sub &u = k ? s.b : s.a;
      if(field == 0) u.start = base + rel; else if(field == 1) u.end = base + rel; else if(field == 2) u.loopStart = base + rel; else u.loopEnd = base + rel;
      Disk440::syncAddresses(u, 0);
   }
   markEdited();
}

bool Studio440Panel::padLoopOn(int pad) { return hasSound(pad) && (soundParams(pad).a.raw[18] & 0x80) != 0; }

void Studio440Panel::setPadLoopOn(int pad, bool on)
{
   if(!hasSound(pad)) return;
   Disk440::Sound &s = soundParams(pad);
   for(Disk440::Sub *u : { &s.a, &s.b }) u->raw[18] = (uint8_t)(on ? (u->raw[18] | 0x80) : (u->raw[18] & ~0x80));
   markEdited();
}

// editing audio changes the sounds themselves, which a settings-only disk save cannot store: the disk becomes a kit and its image is the base when saved
bool Studio440Panel::kitFromDisk(void)
{
   if(!m_diskMode) return true;
   if(wxMessageBox(wxT("Changing a sound's audio turns this disk into a kit. When you save it, the sounds are packed again onto a new disk image (the one you opened is used as the base and is never changed).\n\nContinue?"), wxT("Edit the audio"), wxOK | wxCANCEL | wxICON_QUESTION, this) != wxOK) return false;
   m_base = m_disk;
   for(int s = 1; s <= 32; s++)
   {
      Slot &sl = m_slots[s]; const Disk440::Sound &d = m_disk.sound[s - 1];
      if(!sl.complete) continue;
      Disk440::Sound p = d; p.words.clear(); uint32_t base = d.firstWord;
      auto rel = [&](uint32_t v) { return v >= base ? v - base : 0; };
      for(Disk440::Sub *u : { &p.a, &p.b }) { u->start = rel(u->start); u->end = rel(u->end); u->loopStart = rel(u->loopStart); u->loopEnd = rel(u->loopEnd); }
      p.begin = 0; p.finish = sl.words ? (uint32_t)sl.words - 1 : 0; p.firstWord = 0;
      sl.prm = p; sl.prmSet = true; sl.name = d.name;
   }
   m_diskMode = false; m_compose = true; m_diskFile = m_diskFile; clearHistory();
   return true;
}

bool Studio440Panel::editPut(int pad, const std::vector<uint16_t> &w, unsigned hz, const std::string &name, std::function<long(long)> mapPoint)
{
   if(pad < 1 || pad > 32 || w.empty() || m_busy) return false;
   if(m_diskMode && !kitFromDisk()) return false;
   unsigned others = 0; for(int i = 1; i <= 32; i++) if(i != pad && m_slots[i].exists) others += m_slots[i].words;
   if(w.size() > (m_capacity > others ? m_capacity - others : 0)) { setStatus(wxT("It does not fit")); setInfo(wxString::Format(wxT("%.1f KW needed, %.1f KW free"), w.size() / 1024.0, (m_capacity > others ? m_capacity - others : 0) / 1024.0)); m_holdInfo = true; return false; }
   soundParams(pad);                                                    // make sure the pad has its settings before the step is recorded
   EditStep st; st.pad = pad; st.before = m_slots[pad];
   Slot sl = m_slots[pad];
   long oldLen = (long)sl.data.size(), newLen = (long)w.size();
   sl.data = w; sl.words = (int)w.size(); sl.hz = (int)hz; if(!name.empty()) { sl.name = name; sl.prm.name = sl.name; }
   sl.known = sl.exists = sl.complete = true; sl.orig.clear(); sl.origHz = 0;
   for(Disk440::Sub *u : { &sl.prm.a, &sl.prm.b })
   {
      uint32_t *f[4] = { &u->start, &u->end, &u->loopStart, &u->loopEnd };
      for(int k = 0; k < 4; k++)
      {
         long v = (long)*f[k];
         if(oldLen != newLen || mapPoint) { long m = mapPoint ? mapPoint(v) : ((k == 1 && v >= oldLen - 1) ? newLen - 1 : v); v = std::max(0L, std::min(newLen - 1, m)); }
         *f[k] = (uint32_t)v;
      }
      if(u->end == 0 && newLen > 1 && oldLen == newLen) u->end = (uint32_t)newLen - 1;
      Disk440::syncAddresses(*u, 0);
   }
   sl.prm.finish = (uint32_t)newLen - 1;
   m_slots[pad] = sl;
   st.after = sl; m_undoSteps.push_back(st); if(m_undoSteps.size() > 40) m_undoSteps.erase(m_undoSteps.begin()); m_redoSteps.clear();
   m_dirty = true; refreshRow(pad);
   updateButtons(); showParams();
   return true;
}

bool Studio440Panel::movePad(int from, int to)
{
   if(m_busy || from < 1 || from > 32 || to < 1 || to > 32 || from == to || !m_slots[from].complete) return false;
   if(m_diskMode && !kitFromDisk()) return false;
   soundParams(from); if(m_slots[to].complete) soundParams(to);       // both keep their settings with them
   bool swap = m_slots[to].complete;
   EditStep st; st.pad = from; st.before = m_slots[from]; st.pad2 = to; st.before2 = m_slots[to];
   std::swap(m_slots[from], m_slots[to]);
   st.after = m_slots[from]; st.after2 = m_slots[to];
   m_undoSteps.push_back(st); if(m_undoSteps.size() > 40) m_undoSteps.erase(m_undoSteps.begin()); m_redoSteps.clear();
   if(!m_compose) m_compose = true;
   m_dirty = true; refreshRow(from); refreshRow(to); m_pads->select(to);
   updateButtons();
   setStatus(swap ? wxString::Format(wxT("PADS %d AND %d SWAPPED"), from, to) : wxString::Format(wxT("PAD %d MOVED TO %d"), from, to)); setInfo(wxT("UNDO IS ON THE WAVE TAB")); m_holdInfo = true;
   return true;
}

// What a sound is, from its name (the file name of a sample is usually the only clue): the order is kicks, snares, claps and rims, closed hats, open hats,
// toms, congas and other percussion, cymbals, then everything else. Inside a group the existing order is kept. Pads are packed from 1; undo puts them back.
static int drumKind(const wxString &name)
{
   wxString n = name.Upper(); for(size_t i = 0; i < n.length(); i++) if(!wxIsalnum(n[i])) n[i] = ' ';
   wxArrayString tok = wxSplit(n, ' ');
   auto has = [&](const char *const *pre, bool exactDigits) {
      for(size_t i = 0; i < tok.size(); i++) for(int k = 0; pre[k]; k++)
      {
         wxString p = wxString::FromAscii(pre[k]), t = tok[i];
         if(exactDigits) { if(t.StartsWith(p) && t.Mid(p.length()).IsNumber()) return true; if(t == p) return true; }
         else if(t.StartsWith(p)) return true;
      }
      return false; };
   auto contains = [&](const char *s) { return n.Contains(wxString::FromAscii(s)); };
   static const char *const kick[] = { "KICK", "KIK", "KCK", "BASSDRUM", "BASSDR", NULL }, *const kickX[] = { "BD", "KD", "BDRUM", NULL };
   static const char *const snare[] = { "SNARE", "SNR", NULL }, *const snareX[] = { "SD", "SN", NULL };
   static const char *const clap[] = { "CLAP", "CLP", "RIM", "SNAP", "STICK", "SIDESTICK", NULL }, *const clapX[] = { "CP", "RS", NULL };
   static const char *const hat[] = { "HAT", "HIHAT", "HIHT", "HH", "CHH", "OHH", "PHH", NULL }, *const hatX[] = { "CH", "OH", "PH", NULL };
   static const char *const tom[] = { "TOM", NULL }, *const tomX[] = { "LT", "MT", "HT", NULL };
   static const char *const perc[] = { "CONGA", "BONGO", "TIMB", "COWB", "CLAVE", "SHAKER", "TAMB", "PERC", "MARAC", "GUIRO", "AGOGO", "WOOD", "TRIANG", "CABASA", "CLAVES", "DJEMBE", "TABLA", "DUMBEK", "VIBRASLAP", NULL }, *const percX[] = { "CB", "CG", "CL", "MA", NULL };
   static const char *const cym[] = { "CRASH", "RIDE", "CYM", "SPLASH", "CHINA", "GONG", NULL }, *const cymX[] = { "CY", "RC", NULL };
   if(has(kick, false) || has(kickX, true)) return 0;
   if(has(snare, false) || has(snareX, true)) return 1;
   if(has(clap, false) || has(clapX, true)) return 2;
   if(has(hat, false) || has(hatX, true)) return (contains("OPEN") || has((const char *const[]){ "OHH", "OH", NULL }, true)) ? 4 : 3;
   if(has(tom, false) || has(tomX, true)) return 5;
   if(has(perc, false) || has(percX, true)) return 6;
   if(has(cym, false) || has(cymX, true)) return 7;
   return 8;
}

bool Studio440Panel::arrangeKit(void)
{
   if(m_busy) return false;
   int count = 0; for(int s = 1; s <= 32; s++) if(m_slots[s].complete) count++;
   if(m_diskMode && count && !kitFromDisk()) return false;
   if(count < 2) { setInfo(wxT("NEED TWO OR MORE SOUNDS TO ARRANGE")); m_holdInfo = true; return false; }
   for(int s = 1; s <= 32; s++) if(m_slots[s].complete) soundParams(s);              // settings travel with the sounds
   std::vector<std::pair<int, int>> order;                                           // (kind, pad)
   for(int s = 1; s <= 32; s++) if(m_slots[s].complete) order.push_back({ drumKind(slotName(s)), s });
   std::stable_sort(order.begin(), order.end(), [](const std::pair<int, int> &a, const std::pair<int, int> &b) { return a.first < b.first; });
   EditStep st; st.all0.assign(m_slots, m_slots + 33);
   std::vector<Slot> n(33); int k[9] = { 0 }; int p = 1;
   for(auto &o : order) { n[p++] = m_slots[o.second]; k[o.first]++; }
   for(int s = 1; s <= 32; s++) if(!m_slots[s].complete && m_slots[s].exists && p <= 32) n[p++] = m_slots[s];     // anything unfetched follows
   bool same = true; for(int s = 1; s <= 32; s++) if(n[s].data != m_slots[s].data || n[s].name != m_slots[s].name) same = false;
   if(same) { setInfo(wxT("ALREADY IN ORDER")); m_holdInfo = true; return true; }
   st.all1 = n; for(int s = 1; s <= 32; s++) m_slots[s] = n[s];
   m_undoSteps.push_back(st); if(m_undoSteps.size() > 40) m_undoSteps.erase(m_undoSteps.begin()); m_redoSteps.clear();
   m_compose = true; m_dirty = true; for(int s = 1; s <= 32; s++) refreshRow(s);
   m_pads->select(1); updateButtons();
   setStatus(wxT("PADS ARRANGED")); setInfo(wxString::Format(wxT("KICK %d SNARE %d CLAP %d HAT %d TOM %d PERC %d CYM %d OTHER %d"), k[0], k[1], k[2], k[3] + k[4], k[5], k[6], k[7], k[8])); m_holdInfo = true;
   return true;
}

bool Studio440Panel::undoEdit(void)
{
   if(m_undoSteps.empty() || m_busy) return false;
   EditStep st = m_undoSteps.back(); m_undoSteps.pop_back();
   if(!st.all0.empty()) { for(int i = 1; i <= 32; i++) { m_slots[i] = st.all0[i]; refreshRow(i); } m_redoSteps.push_back(st); m_dirty = true; updateButtons(); showParams(); return true; }
   m_slots[st.pad] = st.before; if(st.pad2) { m_slots[st.pad2] = st.before2; refreshRow(st.pad2); } m_redoSteps.push_back(st); m_dirty = true; refreshRow(st.pad); updateButtons(); showParams();
   return true;
}

bool Studio440Panel::redoEdit(void)
{
   if(m_redoSteps.empty() || m_busy) return false;
   EditStep st = m_redoSteps.back(); m_redoSteps.pop_back();
   if(!st.all1.empty()) { for(int i = 1; i <= 32; i++) { m_slots[i] = st.all1[i]; refreshRow(i); } m_undoSteps.push_back(st); m_dirty = true; updateButtons(); showParams(); return true; }
   m_slots[st.pad] = st.after; if(st.pad2) { m_slots[st.pad2] = st.after2; refreshRow(st.pad2); } m_undoSteps.push_back(st); m_dirty = true; refreshRow(st.pad); updateButtons(); showParams();
   return true;
}

void Studio440Panel::clearPad(void)
{
   int s = selected(); if(m_busy || !m_compose || !s || !m_slots[s].exists) return;
   m_audio->stop(); m_slots[s] = Slot(); m_dirty = true; refreshRow(s);
   updateButtons(); showParams(); setInfo(wxString::Format(wxT("Pad %d cleared"), s));
}

// the rate choice re-makes the selected imported pad from the original audio
void Studio440Panel::rerate(void)
{
   int s = selected(); if(m_busy || !m_compose || m_diskMode || !s || !m_slots[s].exists || m_slots[s].orig.empty()) return;
   std::vector<uint16_t> o = m_slots[s].orig; unsigned oh = m_slots[s].origHz; std::string nm = m_slots[s].name; wxString why;
   if(!fillPad(s, o, oh, nm, why)) { setInfo(why); return; }
   m_dirty = true; refreshRow(s); updateButtons(); showParams();
}

void Studio440Panel::refreshDest(void)
{
   int keep = m_dest->GetSelection();
   for(int i = 0; i < 16; i++) m_dest->SetString(i, wxString::Format(wxT("Prophet sample %d%s"), i + 1, m_proph->getSampleWords((uint8_t)i) ? wxT("  (replace)") : wxT("  (empty)")));
   if(keep >= 0) m_dest->SetSelection(keep);
}

void Studio440Panel::hear(void)
{
   int s = selected(); if(!s || !m_slots[s].complete) return;
   Slot &sl = m_slots[s];
   m_audio->stop();
   m_audio->setAudioData(&sl.data[0], (uint32_t)sl.data.size());
   m_audio->play(false, sl.hz);
}

static bool writeWav440(const wxString &path, const std::vector<uint16_t> &data, unsigned hz)
{
   FILE *f = fopen(path.mb_str(), "wb"); if(!f) return false;
   std::vector<int16_t> pcm(data.size()); for(size_t i = 0; i < pcm.size(); i++) pcm[i] = (int16_t)(((int)data[i] - 2048) * 16);
   uint32_t dl = (uint32_t)pcm.size() * 2, sr = hz, br = sr * 2, fmt = 16, riff = 36 + dl; uint16_t one = 1, two = 2, sixteen = 16;
   fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmt, 4, 1, f); fwrite(&one, 2, 1, f); fwrite(&one, 2, 1, f);
   fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&two, 2, 1, f); fwrite(&sixteen, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&dl, 4, 1, f);
   bool ok = pcm.empty() || fwrite(&pcm[0], 2, pcm.size(), f) == pcm.size(); fclose(f); return ok;
}

void Studio440Panel::saveWav(void)
{
   int s = selected(); if(!s || !m_slots[s].complete) return;
   Slot &sl = m_slots[s];
   wxFileDialog fd(this, wxT("Save the sample as a WAV file"), wxEmptyString, (m_diskMode || m_compose) ? wxString::Format(wxT("%02d %s.wav"), s, slotName(s)) : wxString::Format(wxT("440 sample %d.wav"), s), wxT("WAV files (*.wav)|*.wav"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
   if(fd.ShowModal() != wxID_OK) return;
   if(!writeWav440(fd.GetPath(), sl.data, (unsigned)sl.hz)) { wxMessageBox(wxT("Could not write the file."), wxT("Studio 440"), wxOK | wxICON_WARNING, this); return; }
   setInfo(wxT("Saved."));
}

// Every pad that holds a sound (read from a disk image, fetched from the 440, or imported), one WAV each at its own sample rate: "01 NAME.wav".
void Studio440Panel::saveAllWav(void)
{
   int count = 0; for(int s = 1; s <= 32; s++) if(m_slots[s].complete) count++;
   if(!count) { setInfo(wxT("NO SOUNDS TO SAVE")); m_holdInfo = true; return; }
   wxString folder;
   if(const char *env = getenv("P2K_S440_WAVDIR")) folder = wxString::FromUTF8(env);                       // developer aid: no dialogs
   else { wxDirDialog dd(this, wxT("Choose a folder for the WAV files (one per pad)"), wxEmptyString, wxDD_DEFAULT_STYLE | wxDD_NEW_DIR_BUTTON);
          if(dd.ShowModal() != wxID_OK) return; folder = dd.GetPath(); }
   auto fileFor = [&](int s) { wxString n = slotName(s); for(size_t i = 0; i < n.length(); i++) if(n[i] == '/' || n[i] == ':' || n[i] == '\\' || n[i] < 32) n[i] = '-'; n.Trim().Trim(false); if(n.IsEmpty()) n = wxT("sound");
                               return folder + wxFileName::GetPathSeparator() + wxString::Format(wxT("%02d %s.wav"), s, n); };
   int exist = 0; for(int s = 1; s <= 32; s++) if(m_slots[s].complete && wxFileExists(fileFor(s))) exist++;
   if(exist && !getenv("P2K_S440_WAVDIR") && wxMessageBox(wxString::Format(wxT("%d file%s with these names already exist%s in that folder. Replace %s?"), exist, exist == 1 ? wxT("") : wxT("s"), exist == 1 ? wxT("s") : wxT(""), exist == 1 ? wxT("it") : wxT("them")), wxT("Save all as WAV"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
   int done = 0, failed = 0;
   for(int s = 1; s <= 32; s++) if(m_slots[s].complete) { if(writeWav440(fileFor(s), m_slots[s].data, (unsigned)m_slots[s].hz)) done++; else failed++; }
   setStatus(wxString::Format(wxT("%d WAV FILE%s SAVED"), done, done == 1 ? wxT("") : wxT("S")));
   setInfo(failed ? wxString::Format(wxT("%d COULD NOT BE WRITTEN"), failed) : wxFileName(folder).GetFullName().Upper()); m_holdInfo = true;
   if(getenv("P2K_S440_WAVDIR")) fprintf(stderr, "save all wav: %d done, %d failed\n", done, failed);
}

// a pad's audio at the Prophet rate chosen in the Rate box, as 12-bit words
bool Studio440Panel::resampleForProphet(const Slot &sl, std::vector<uint16_t> &words, unsigned &hz)
{
   words = sl.data; int rsel = m_rate->GetSelection();
   unsigned target = rsel == 1 ? RATES[1] : rsel == 2 ? RATES[0] : RATES[2];
   if(fabs((double)sl.hz - target) > 200)
   {
      std::vector<float> x(words.size()); for(size_t i = 0; i < x.size(); i++) x[i] = ((int)words[i] - 2048) / 2048.0f;
      std::vector<float> o((size_t)(x.size() * (double)target / sl.hz) + 64);
      SRC_DATA sd; memset(&sd, 0, sizeof(sd)); sd.data_in = &x[0]; sd.data_out = &o[0]; sd.input_frames = (long)x.size(); sd.output_frames = (long)o.size(); sd.src_ratio = (double)target / sl.hz;
      src_simple(&sd, SRC_SINC_MEDIUM_QUALITY, 1); o.resize((size_t)sd.output_frames_gen);
      words.resize(o.size());
      for(size_t i = 0; i < o.size(); i++) { int w = 2048 + (int)floor(std::max(-1.0f, std::min(1.0f, o[i])) * 2047.0f + 0.5f); words[i] = (uint16_t)std::max(0, std::min(4095, w)); }
   }
   hz = target;
   if(words.size() > MAX_SAMPLE_WORDS_PER_MEMORY) words.resize(MAX_SAMPLE_WORDS_PER_MEMORY);
   return true;
}

// every pad that holds audio goes into the Prophet's empty sample slots, in order, as one undo step; what does not fit is left out
void Studio440Panel::allToProphet(void)
{
   if(m_busy) return;
   std::vector<int> pads; for(int i = 1; i <= 32; i++) if(m_slots[i].complete) pads.push_back(i);
   if(pads.empty()) return;
   int empty = 0; for(int i = 0; i < 16; i++) if(!m_proph->getSampleWords((uint8_t)i)) empty++;
   if(!empty) { setStatus(wxT("The Prophet has no empty sample slot")); setInfo(wxT("Delete a sample or use SEND TO PROPHET SLOT")); m_holdInfo = true; return; }
   if(wxMessageBox(wxString::Format(wxT("Put %d pad%s into the Prophet's empty sample slots (%d free)?\n\nNothing already in the Prophet is replaced. Pads that do not fit are left out. One undo step."), (int)pads.size(), pads.size() == 1 ? wxT("") : wxT("s"), empty), wxT("All to Prophet"), wxOK | wxCANCEL | wxICON_QUESTION, this) != wxOK) return;
   Proph2000 *p = m_proph;
   auto before = std::make_shared<std::vector<Proph2000::SampleBackup>>(), after = std::make_shared<std::vector<Proph2000::SampleBackup>>();
   for(int i = 0; i < 16; i++) before->push_back(p->backupSample((uint8_t)i));
   m_main->beginUndoStep([p, before]() { for(int i = 0; i < 16; i++) p->restoreSample((uint8_t)i, (*before)[i]); }, [p, after]() { if(after->size() == 16) for(int i = 0; i < 16; i++) p->restoreSample((uint8_t)i, (*after)[i]); });
   int put = 0, left = 0, dest = 0;
   for(int pad : pads)
   {
      while(dest < 16 && p->getSampleWords((uint8_t)dest)) dest++;
      if(dest >= 16) { left++; continue; }
      std::vector<uint16_t> words; unsigned hz = 0; resampleForProphet(m_slots[pad], words, hz);
      int bank = dest < 8 ? 0 : 1; int freeW = (int)Mem::bankCapacity(p) - (int)Mem::bankUsed(p, bank);
      if((int)words.size() > freeW) { left++; continue; }
      wxString nm = slotName(pad); if(nm.length() > 10) nm = nm.Left(10);
      p->setSampleName(nm.mb_str(), (uint8_t)dest); p->setSampleData((uint8_t)dest, &words[0], (uint32_t)words.size(), hz);
      put++; dest++;
   }
   for(int i = 0; i < 16; i++) after->push_back(p->backupSample((uint8_t)i));
   if(p->onParamsChanged) p->onParamsChanged();
   refreshDest();
   setStatus(wxString::Format(wxT("%d pad%s now on the Prophet"), put, put == 1 ? wxT("") : wxT("s")));
   setInfo(left ? wxString::Format(wxT("%d did not fit or had no slot"), left) : wxString(wxT("Cmd-Z undoes it"))); m_holdInfo = true;
}

// the Prophet's samples (1-16) become pads 1-16, audio and rate exactly as they are
void Studio440Panel::fromProphet(void)
{
   if(m_busy) return;
   if(!startKit()) return;
   clearHistory();
   int n = 0; wxString lastWhy;
   for(int i = 0; i < 16; i++)
   {
      uint32_t words = m_proph->getSampleWords((uint8_t)i); if(!words) continue;
      static const unsigned HZ[3] = { 15625, 31250, 41667 };
      unsigned hz = HZ[std::min(2, (int)m_proph->getSampleRate((uint8_t)i))];
      std::vector<uint16_t> w(m_proph->getSampleData((uint8_t)i), m_proph->getSampleData((uint8_t)i) + words);
      wxString nm = wxString::FromUTF8(m_proph->getSampleName((uint8_t)i)); nm = nm.Upper(); nm.Trim();
      wxString why;
      if(fillPad(i + 1, w, hz, std::string(nm.mb_str()), why, true)) { n++; refreshRow(i + 1); } else lastWhy = why;
   }
   m_compose = true; m_dirty = n > 0; m_holdInfo = false;
   int first = 0; for(int i = 1; i <= 32 && !first; i++) if(m_slots[i].exists) first = i;
   if(first) m_pads->select(first);
   updateButtons();
   setStatus(wxT("FROM THE PROPHET"));
   setInfo(n ? wxString::Format(wxT("%d sample%s copied to pads 1-16"), n, n == 1 ? wxT("") : wxT("s")) : (lastWhy.empty() ? wxString(wxT("The Prophet holds no samples")) : lastWhy)); m_holdInfo = true;
   if(n) advanceAfterLoad();
}

// before a kit is changed from outside the disk view: leave an open disk (asking about unsaved edits)
bool Studio440Panel::startKit(void)
{
   if(m_diskMode)
   {
      if(!confirmDiscard()) return false;
      m_diskMode = false; m_disk = Disk440::Disk(); m_dirty = false; for(int s = 1; s <= 32; s++) { m_slots[s] = Slot(); refreshRow(s); }
      m_capacity = m_mem->GetSelection() == 1 ? 262144 : 524288;
   }
   return true;
}

void Studio440Panel::sendToProphet(void)
{
   int s = selected(); if(!s || !m_slots[s].complete) return;
   Slot &sl = m_slots[s];
   int dest = std::max(0, m_dest->GetSelection());
   unsigned hz = sl.hz; std::vector<uint16_t> words = sl.data;
   int rsel = m_rate->GetSelection();
   unsigned target = rsel == 1 ? RATES[1] : rsel == 2 ? RATES[0] : RATES[2];
   if(fabs((double)sl.hz - target) > 200)
   {
      std::vector<float> x(words.size()); for(size_t i = 0; i < x.size(); i++) x[i] = ((int)words[i] - 2048) / 2048.0f;
      std::vector<float> o((size_t)(x.size() * (double)target / sl.hz) + 64);
      SRC_DATA sd; memset(&sd, 0, sizeof(sd)); sd.data_in = &x[0]; sd.data_out = &o[0]; sd.input_frames = (long)x.size(); sd.output_frames = (long)o.size(); sd.src_ratio = (double)target / sl.hz;
      src_simple(&sd, SRC_SINC_MEDIUM_QUALITY, 1); o.resize((size_t)sd.output_frames_gen);
      words.resize(o.size());
      for(size_t i = 0; i < o.size(); i++) { int w = 2048 + (int)floor(std::max(-1.0f, std::min(1.0f, o[i])) * 2047.0f + 0.5f); words[i] = (uint16_t)std::max(0, std::min(4095, w)); }
      hz = target;
   }
   else hz = target;
   if(words.size() > MAX_SAMPLE_WORDS_PER_MEMORY) words.resize(MAX_SAMPLE_WORDS_PER_MEMORY);
   int bank = dest < 8 ? 0 : 1;
   int freeW = (int)Mem::bankCapacity(m_proph) - (int)Mem::bankUsed(m_proph, bank) + (int)m_proph->getSampleWords((uint8_t)dest);
   if((int)words.size() > freeW)
   {
      wxMessageBox(wxString::Format(wxT("That sample is %.1f KW at this rate but Prophet sample %d's bank has %.1f KW free. Pick a lower rate, or another slot."), words.size() / 1024.0, dest + 1, freeW / 1024.0), wxT("Studio 440"), wxOK | wxICON_INFORMATION, this);
      return;
   }
   Proph2000 *p = m_proph; uint8_t d = (uint8_t)dest;
   auto before = std::make_shared<Proph2000::SampleBackup>(p->backupSample(d)), after = std::make_shared<Proph2000::SampleBackup>();
   m_main->beginUndoStep([p, d, before]() { p->restoreSample(d, *before); }, [p, d, after]() { p->restoreSample(d, *after); });
   wxString nm = slotName(s);
   if(nm.length() > 10) nm = nm.Left(10);
   p->setSampleName(nm.mb_str(), d);
   p->setSampleData(d, &words[0], (uint32_t)words.size(), hz);
   *after = p->backupSample(d);
   if(p->onParamsChanged) p->onParamsChanged();
   refreshDest();
   setInfo(wxString::Format(wxT("Now Prophet sample %d  (Cmd-Z undoes)"), dest + 1));
}
