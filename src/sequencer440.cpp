#include "types.h"
#include <wx/wx.h>
#include <wx/filedlg.h>
#include <wx/dcbuffer.h>
#include <wx/filename.h>
#include <wx/graphics.h>
#include <wx/spinctrl.h>
#include <algorithm>
#include <math.h>
#include <map>
#include <set>
#include <functional>
using namespace std;
#include "stopwatch.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "audio.h"
#include "main.h"
#include "studio440dlg.h"
#include "s440widgets.h"
#include "sequencer440.h"
#include <wx/menu.h>

static const int RES_CLICKS[6] = { 24, 12, 6, 3, 8, 4 };
static const double PLAY_HZ = 41667.0;

// ---------------------------------------------------------------- the grid
class SeqGrid440 : public wxScrolledCanvas
{
public:
   explicit SeqGrid440(wxWindow *p, Sequencer440 *o) : wxScrolledCanvas(p, wxID_ANY, wxDefaultPosition, wxSize(640, 360), wxHSCROLL | wxVSCROLL), m_o(o), m_down(false), m_paint(0), m_lastCell(-1), m_lastRow(-1)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(640, 300)); SetScrollRate(12, 12);
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { wxAutoBufferedPaintDC dc(this); DoPrepareDC(dc); paint(dc); });
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &e) { press(e, false); });
      Bind(wxEVT_RIGHT_DOWN, [this](wxMouseEvent &e) { press(e, true); });
      Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent &e) {                        // a double click: a half-velocity hit
         if(e.GetPosition().x < LABEL_W) { press(e, false); return; }
         int row; long cell; if(!locate(e, row, cell)) return;
         m_down = false; m_o->setHitVelocity(m_o->rows()[row], cell, 16); });
      Bind(wxEVT_LEFT_UP, [this](wxMouseEvent &) { m_down = false; if(HasCapture()) ReleaseMouse(); });
      Bind(wxEVT_MOUSE_CAPTURE_LOST, [this](wxMouseCaptureLostEvent &) { m_down = false; });
      Bind(wxEVT_MOTION, [this](wxMouseEvent &e) { if(m_down && e.LeftIsDown()) drag(e); });
   }
   void relayout(void)
   {
      Seq440::Sequence *s = m_o->cur(); long total = s ? s->totalClicks : 0;
      SetVirtualSize(LABEL_W + (int)(total * pxPerClick()) + 30, HDR_H + (int)m_o->rows().size() * ROW_H + 20); Refresh();
   }
   double pxPerClick(void) const { return 24.0 / m_o->resolutionClicks(); }
private:
   static const int LABEL_W = 176, HDR_H = 24, ROW_H = 28;
   Sequencer440 *m_o; bool m_down; int m_paint; long m_lastCell; int m_lastRow;

   bool locate(const wxMouseEvent &e, int &row, long &cell)
   {
      wxPoint p = CalcUnscrolledPosition(e.GetPosition()); Seq440::Sequence *s = m_o->cur(); if(!s) return false;
      if(p.x < LABEL_W || p.y < HDR_H) return false;
      row = (p.y - HDR_H) / ROW_H; if(row < 0 || row >= (int)m_o->rows().size()) return false;
      int res = m_o->resolutionClicks(); long click = (long)((p.x - LABEL_W) / pxPerClick());
      if(click < 0 || click >= s->totalClicks) return false;
      cell = (click / res) * res; return true;
   }
   void press(wxMouseEvent &e, bool right)
   {
      if(e.GetPosition().x < LABEL_W && e.GetPosition().y > HDR_H)                       // the row names: left-click hears the sound, right-click picks a file for it
      {
         wxPoint p = CalcUnscrolledPosition(e.GetPosition()); int r = (p.y - HDR_H) / ROW_H; if(r < 0 || r >= (int)m_o->rows().size()) return;
         int sound = m_o->rows()[r];
         if(!right) { m_o->auditionSound(sound); return; }
         wxMenu m; m.Append(1, wxString::Format(wxT("Hear sound %d"), sound + 1)); m.Append(2, wxString::Format(wxT("Use a WAV or AIFF file for sound %d..."), sound + 1));
         int ch = GetPopupMenuSelectionFromUser(m, e.GetPosition()); if(ch == 1) m_o->auditionSound(sound); else if(ch == 2) m_o->assignFile(sound); return;
      }
      int row; long cell; if(!locate(e, row, cell)) return;
      m_o->beginEdit();
      if(right || e.ControlDown()) { m_o->toggleHit(m_o->rows()[row], cell, true, 0); return; }
      Seq440::Sequence *s = m_o->cur(); bool exists = false; int res = m_o->resolutionClicks();
      for(auto &ev : s->events) if(ev.kind == Seq440::Event::PadOn && ev.sound == m_o->rows()[row] && ev.absClick >= cell && ev.absClick < cell + res) exists = true;
      m_paint = exists ? 2 : 1; m_lastCell = cell; m_lastRow = row; m_down = true; if(!HasCapture()) CaptureMouse();
      m_o->toggleHit(m_o->rows()[row], cell, false, m_paint);
   }
   void drag(wxMouseEvent &e)
   {
      int row; long cell; if(!locate(e, row, cell)) return;
      if(cell == m_lastCell && row == m_lastRow) return;
      m_lastCell = cell; m_lastRow = row; m_o->toggleHit(m_o->rows()[row], cell, false, m_paint);
   }
   void paint(wxDC &dc)
   {
      wxSize cs = GetClientSize(); wxPoint org = CalcUnscrolledPosition(wxPoint(0, 0)); wxSize vs = GetVirtualSize();
      int W = std::max(cs.x + org.x, vs.x), H = std::max(cs.y + org.y, vs.y);
      dc.SetBrush(wxBrush(wxColour(0x0c, 0x0c, 0x0e))); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRectangle(0, 0, W, H);
      Seq440::Sequence *s = m_o->cur();
      if(!s)
      {
         dc.SetTextForeground(wxColour(0x90, 0x90, 0x94)); dc.DrawText(wxT("Open a sequence disk, or make a NEW sequence."), org.x + 20, org.y + 20); return;
      }
      const std::vector<int> &rows = m_o->rows(); int res = m_o->resolutionClicks(); double ppc = pxPerClick();
      wxFont f = GetFont(); dc.SetFont(f);
      // lanes
      for(size_t r = 0; r < rows.size(); r++)
      {
         int y = HDR_H + (int)r * ROW_H;
         dc.SetBrush(wxBrush((r & 1) ? wxColour(0x16, 0x16, 0x18) : wxColour(0x1c, 0x1c, 0x1f))); dc.DrawRectangle(LABEL_W, y, W - LABEL_W, ROW_H);
      }
      // bar and beat lines, with the bar numbers
      for(auto &b : s->barList)
      {
         if(b.clicks == 0) continue;
         int x = LABEL_W + (int)(b.startClick * ppc);
         dc.SetPen(wxPen(wxColour(0xd0, 0x22, 0x1e), 2)); dc.DrawLine(x, 0, x, HDR_H + (int)rows.size() * ROW_H);
         dc.SetTextForeground(wxColour(0xf4, 0xf1, 0xe8)); dc.DrawText(wxString::Format(wxT("%d"), b.number), x + 4, 4);
         int beat = b.clicks / std::max(1, b.numerator);
         for(int k = 1; k < b.numerator; k++) { int bx = LABEL_W + (int)((b.startClick + k * beat) * ppc); dc.SetPen(wxPen(wxColour(0x58, 0x58, 0x5c), 1)); dc.DrawLine(bx, HDR_H, bx, HDR_H + (int)rows.size() * ROW_H); }
      }
      { int x = LABEL_W + (int)(s->totalClicks * ppc); dc.SetPen(wxPen(wxColour(0xd0, 0x22, 0x1e), 2)); dc.DrawLine(x, 0, x, HDR_H + (int)rows.size() * ROW_H); }
      // step cells
      dc.SetPen(wxPen(wxColour(0x2c, 0x2c, 0x30), 1));
      for(size_t r = 0; r < rows.size(); r++) for(long c = 0; c < s->totalClicks; c += res)
      {
         int x = LABEL_W + (int)(c * ppc); int y = HDR_H + (int)r * ROW_H;
         dc.SetBrush(wxBrush(wxColour(0x26, 0x26, 0x2a))); dc.DrawRectangle(x + 2, y + 3, (int)(res * ppc) - 3, ROW_H - 6);
      }
      // hits
      std::map<int, int> rowOf; for(size_t r = 0; r < rows.size(); r++) rowOf[rows[r]] = (int)r;
      dc.SetPen(*wxTRANSPARENT_PEN);
      for(auto &ev : s->events)
      {
         if(ev.kind != Seq440::Event::PadOn) continue; auto it = rowOf.find(ev.sound); if(it == rowOf.end()) continue;
         int x = LABEL_W + (int)(ev.absClick * ppc), y = HDR_H + it->second * ROW_H; double v = std::max(0.25, ev.velocity / 31.0);
         dc.SetBrush(wxBrush(wxColour((int)(0x60 + 0x9f * v), (int)(0x10 + 0x24 * v), (int)(0x0e + 0x20 * v))));
         bool onGrid = (ev.absClick % res) == 0; int w = onGrid ? (int)(res * ppc) - 3 : 5;
         dc.DrawRectangle(x + 2, y + 3, w, ROW_H - 6);
      }
      // the labels stay put while the grid scrolls
      for(size_t r = 0; r < rows.size(); r++)
      {
         int y = HDR_H + (int)r * ROW_H;
         dc.SetBrush(wxBrush(wxColour(0x08, 0x08, 0x09))); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRectangle(org.x, y, LABEL_W, ROW_H);
         bool have = m_o->hasSample(rows[r]);
         dc.SetTextForeground(have ? wxColour(0xf4, 0xf1, 0xe8) : wxColour(0x78, 0x78, 0x7c)); wxString t = wxString::Format(wxT("%02d  %s"), rows[r] + 1, m_o->soundName(rows[r])); dc.DrawText(t, org.x + 8, y + (ROW_H - dc.GetCharHeight()) / 2);
         dc.SetBrush(wxBrush(have ? wxColour(0xd0, 0x22, 0x1e) : wxColour(0x30, 0x30, 0x34))); dc.DrawCircle(org.x + LABEL_W - 12, y + ROW_H / 2, 4);
      }
      dc.SetBrush(wxBrush(wxColour(0x08, 0x08, 0x09))); dc.SetPen(*wxTRANSPARENT_PEN); dc.DrawRectangle(org.x, 0, LABEL_W, HDR_H);
      // the play position
      double pos = m_o->playPosition();
      if(pos >= 0) { int x = LABEL_W + (int)(pos * ppc); dc.SetPen(wxPen(wxColour(0xff, 0xf0, 0xe0), 2)); dc.DrawLine(x, 0, x, HDR_H + (int)rows.size() * ROW_H); }
   }
};

// ---------------------------------------------------------------- the panel
Sequencer440::Sequencer440(wxWindow *parent, MyPanel *main, Studio440Panel *s440, Audio *audio) :
   wxScrolledWindow(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL),
   m_main(main), m_s440(s440), m_audio(audio), m_cur(-1), m_dirty(false), m_bank("SEQ"), m_grid(NULL), m_lcd(NULL), m_playing(false), m_playStart(0), m_mixHz((unsigned)PLAY_HZ), m_mixClicks(0), m_loading(false)
{
   SetBackgroundColour(Theme::PANEL); SetName(wxT("accent-red")); SetScrollRate(0, 12);
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   v->Add(new Header440(this, wxT("SEQUENCER")), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
   m_lcd = new Lcd440(this); v->Add(m_lcd, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

   auto key = [this](wxWindow *p, const wxString &label, int w, bool primary = false) { ThemedButton *b = new ThemedButton(p, wxID_ANY, label, wxDefaultPosition, wxSize(w, 36)); if(primary) b->SetName(wxT("accent-red")); return b; };
   auto help = [this](wxWindow *p, const wxString &t, int wrap) { wxStaticText *s = new wxStaticText(p, wxID_ANY, t); s->SetForegroundColour(Theme::mutedText()); s->Wrap(wrap); return s; };

   wxBoxSizer *top = new wxBoxSizer(wxHORIZONTAL);
   { Card440 *cd = new Card440(this, wxT("SEQUENCES"), RED440); cd->SetMinSize(wxSize(300, -1)); wxBoxSizer *b = cd->body();
     m_list = new wxListBox(cd, wxID_ANY, wxDefaultPosition, wxSize(280, 150)); m_list->SetBackgroundColour(wxColour(0x10, 0x10, 0x12)); m_list->SetForegroundColour(wxColour(0xf4, 0xf1, 0xe8));
     b->Add(m_list, 1, wxEXPAND | wxBOTTOM, 8);
     m_new = key(cd, wxT("NEW"), 70, true); m_dup = key(cd, wxT("COPY"), 70); m_del = key(cd, wxT("DELETE"), 80);
     wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL); r->Add(m_new, 0, wxRIGHT, 6); r->Add(m_dup, 0, wxRIGHT, 6); r->Add(m_del, 0); b->Add(r, 0);
     top->Add(cd, 0, wxEXPAND | wxRIGHT, 12); }
   { Card440 *cd = new Card440(this, wxT("THIS SEQUENCE"), RED440); wxBoxSizer *b = cd->body();
     wxFlexGridSizer *g = new wxFlexGridSizer(2, 8, 10);
     m_name = new wxTextCtrl(cd, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(120, -1), wxTE_PROCESS_ENTER); m_name->SetMaxLength(8);
     m_bars = new wxSpinCtrl(cd, wxID_ANY, wxT("4"), wxDefaultPosition, wxSize(80, -1), wxSP_ARROW_KEYS, 1, 99, 4);
     m_tempo = new wxSpinCtrl(cd, wxID_ANY, wxT("120"), wxDefaultPosition, wxSize(90, -1), wxSP_ARROW_KEYS, 20, 300, 120);
     m_num = new wxSpinCtrl(cd, wxID_ANY, wxT("4"), wxDefaultPosition, wxSize(70, -1), wxSP_ARROW_KEYS, 1, 16, 4);
     m_denom = new wxChoice(cd, wxID_ANY); for(const char *d : { "2", "4", "8", "16", "32" }) m_denom->Append(wxString::FromAscii(d)); m_denom->SetSelection(1);
     m_res = new wxChoice(cd, wxID_ANY); for(const wxChar *d : { wxT("1/4"), wxT("1/8"), wxT("1/16"), wxT("1/32"), wxT("1/8 triplet"), wxT("1/16 triplet") }) m_res->Append(d); m_res->SetSelection(2);
     g->Add(caps(cd, wxT("NAME")), 0, wxALIGN_CENTER_VERTICAL); g->Add(m_name);
     g->Add(caps(cd, wxT("BARS")), 0, wxALIGN_CENTER_VERTICAL); g->Add(m_bars);
     g->Add(caps(cd, wxT("TEMPO BPM")), 0, wxALIGN_CENTER_VERTICAL); g->Add(m_tempo);
     wxBoxSizer *ts = new wxBoxSizer(wxHORIZONTAL); ts->Add(m_num, 0, wxRIGHT, 6); ts->Add(new wxStaticText(cd, wxID_ANY, wxT("/")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6); ts->Add(m_denom);
     g->Add(caps(cd, wxT("TIME")), 0, wxALIGN_CENTER_VERTICAL); g->Add(ts);
     g->Add(caps(cd, wxT("GRID")), 0, wxALIGN_CENTER_VERTICAL); g->Add(m_res);
     b->Add(g, 0, wxBOTTOM, 10);
     m_play = key(cd, wxT("PLAY"), 90, true); m_stop = key(cd, wxT("STOP"), 80); m_undoB = key(cd, wxT("UNDO"), 80); m_redoB = key(cd, wxT("REDO"), 80);
     wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL); r->Add(m_play, 0, wxRIGHT, 6); r->Add(m_stop, 0, wxRIGHT, 14); r->Add(m_undoB, 0, wxRIGHT, 6); r->Add(m_redoB, 0); b->Add(r, 0);
     top->Add(cd, 0, wxEXPAND | wxRIGHT, 12); }
   { Card440 *cd = new Card440(this, wxT("SOUNDS FOR PLAYBACK"), RED440); cd->SetMinSize(wxSize(300, -1)); wxBoxSizer *b = cd->body();
     m_kitText = new wxStaticText(cd, wxID_ANY, wxEmptyString); m_kitText->SetForegroundColour(wxColour(0xf4, 0xf1, 0xe8));
     m_loadSounds = key(cd, wxT("LOAD SOUND DISK..."), 200, true);
     b->Add(m_kitText, 0, wxBOTTOM, 8); b->Add(m_loadSounds, 0, wxBOTTOM, 8);
     b->Add(help(cd, wxT("The sequence plays the samples on the pads of SOUNDS AND KIT. Load a sound disk here, or fetch the sounds from the 440, and every row with a red dot plays its sample. Click a row name to hear it; right-click to use a WAV for it."), 270), 0);
     top->Add(cd, 0, wxEXPAND | wxRIGHT, 12); }
   { Card440 *cd = new Card440(this, wxT("DISK AND FILES"), RED440); cd->SetMinSize(wxSize(300, -1)); wxBoxSizer *b = cd->body();
     m_open = key(cd, wxT("OPEN DISK..."), 160, true); m_save = key(cd, wxT("SAVE DISK..."), 160); m_midi = key(cd, wxT("EXPORT MIDI..."), 160);
     m_clear = key(cd, wxT("CLEAR HITS"), 160); m_hide = key(cd, wxT("HIDE EMPTY ROWS"), 160);
     m_addRow = new wxChoice(cd, wxID_ANY);
     m_view = new wxChoice(cd, wxID_ANY); m_view->Append(wxT("Sounds in use")); for(int k = 1; k <= 4; k++) m_view->Append(wxString::Format(wxT("Bank %d  (sounds %d-%d)"), k, k * 8 - 7, k * 8)); m_view->SetSelection(0);
     b->Add(m_open, 0, wxBOTTOM, 6); b->Add(m_save, 0, wxBOTTOM, 6); b->Add(m_midi, 0, wxBOTTOM, 10);
     b->Add(caps(cd, wxT("SHOW")), 0, wxBOTTOM, 4); b->Add(m_view, 0, wxBOTTOM, 8);
     b->Add(caps(cd, wxT("ADD A ROW")), 0, wxBOTTOM, 4); b->Add(m_addRow, 0, wxBOTTOM, 6); b->Add(m_hide, 0, wxBOTTOM, 6); b->Add(m_clear, 0, wxBOTTOM, 8);
     b->Add(help(cd, wxT("SAVE DISK writes a sequence disk for the 440: on the 440 use Disk, Load sequences."), 270), 0);
     top->Add(cd, 0, wxEXPAND); }
   v->Add(top, 0, wxLEFT | wxRIGHT | wxBOTTOM, 12);
   m_grid = new SeqGrid440(this, this); v->Add(m_grid, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
   v->Add(help(this, wxT("Click a step to add a hit, click it again to remove it; drag to paint. Right-click (or Control-click) a hit to change how hard it is. Sounds are the pads of the Studio 440 tab, so you hear your own kit."), 900), 0, wxLEFT | wxRIGHT | wxBOTTOM, 14);
   SetSizer(v); FitInside();

   for(int i = 0; i < 32; i++) m_addRow->Append(wxString::Format(wxT("%02d  %s"), i + 1, soundName(i)));
   m_addRow->Insert(wxT("choose a sound..."), 0); m_addRow->SetSelection(0);
   Theme::oled(m_bars); Theme::oled(m_tempo); Theme::oled(m_num);

   m_timer.SetOwner(this);
   Bind(wxEVT_TIMER, [this](wxTimerEvent &) { if(m_playing) { m_grid->Refresh(false); } });
   m_list->Bind(wxEVT_LISTBOX, [this](wxCommandEvent &) { if(!m_loading) selectSeq(m_list->GetSelection()); });
   m_new->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { newSeq(); });
   m_dup->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { dupSeq(); });
   m_del->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { delSeq(); });
   m_open->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
      wxFileDialog fd(this, wxT("Open a Studio 440 sequence disk"), wxEmptyString, wxEmptyString, wxT("Disk images (*.hfe;*.img;*.ima)|*.hfe;*.HFE;*.img;*.IMG;*.ima;*.IMA|All files|*.*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if(fd.ShowModal() == wxID_OK) openDisk(fd.GetPath()); });
   m_loadSounds->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
      wxFileDialog fd(this, wxT("Open a Studio 440 SOUND disk for the sequence to play"), wxEmptyString, wxEmptyString, wxT("Disk images (*.hfe;*.img;*.ima)|*.hfe;*.HFE;*.img;*.IMG;*.ima;*.IMA|All files|*.*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
      if(fd.ShowModal() == wxID_OK) { m_s440->openDiskPath(fd.GetPath()); info(); m_grid->Refresh(); restartIfPlaying(); } });
   Bind(wxEVT_SHOW, [this](wxShowEvent &e) { if(e.IsShown()) { info(); if(m_grid) m_grid->Refresh(); } e.Skip(); });
   m_save->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { saveDisk(); });
   m_midi->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { exportMidi(); });
   m_play->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { play(); });
   m_stop->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { stopPlayback(); });
   m_undoB->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { undo(); });
   m_redoB->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { redo(); });
   m_clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { if(Seq440::Sequence *s = cur()) { beginEdit(); s->events.clear(); edited(); } });
   m_hide->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { refreshRows(false); m_grid->relayout(); });
   m_addRow->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { int i = m_addRow->GetSelection() - 1; if(i >= 0 && std::find(m_rows.begin(), m_rows.end(), i) == m_rows.end()) { m_rows.push_back(i); std::sort(m_rows.begin(), m_rows.end()); m_grid->relayout(); } m_addRow->SetSelection(0); });
   m_res->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { m_grid->relayout(); });
   m_view->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { refreshRows(true); m_grid->relayout(); updateButtons(); });
   m_name->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent &) { applyProps(); });
   m_name->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent &e) { applyProps(); e.Skip(); });
   m_bars->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent &) { applyProps(); });
   m_tempo->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent &) { applyProps(); });
   m_num->Bind(wxEVT_SPINCTRL, [this](wxSpinEvent &) { applyProps(); });
   m_denom->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { applyProps(); });
   refreshList(); refreshProps(); updateButtons(); info();
}

Sequencer440::~Sequencer440() { stopPlayback(); }

int Sequencer440::resolutionClicks(void) const { int i = m_res ? m_res->GetSelection() : 2; return RES_CLICKS[i < 0 || i > 5 ? 2 : i]; }

wxString Sequencer440::soundName(int sound) const
{
   if(m_s440 && m_s440->padComplete(sound + 1)) { std::string n = m_s440->padNameStd(sound + 1); if(!n.empty()) return wxString::FromUTF8(n.c_str()).Upper(); }
   return wxString::Format(wxT("SOUND %d"), sound + 1);
}

double Sequencer440::playPosition(void) const
{
   if(!m_playing || !m_mixClicks) return -1;
   double secs = (double)wxGetUTCTimeMillis().ToDouble() / 1000.0 - m_playStart, len = (double)m_mix.size() / m_mixHz;
   if(len <= 0) return -1; double p = fmod(secs, len); return p / len * m_mixClicks;
}

void Sequencer440::beginEdit(void)
{
   m_undo.push_back(m_seqs); if(m_undo.size() > 60) m_undo.erase(m_undo.begin()); m_redo.clear(); updateButtons();
}

void Sequencer440::edited(void)
{
   m_dirty = true; refreshList(); info(); m_grid->relayout(); updateButtons(); restartIfPlaying();
}

void Sequencer440::undo(void) { if(m_undo.empty()) return; m_redo.push_back(m_seqs); m_seqs = m_undo.back(); m_undo.pop_back(); if(m_cur >= (int)m_seqs.size()) m_cur = (int)m_seqs.size() - 1; refreshProps(); edited(); }
void Sequencer440::redo(void) { if(m_redo.empty()) return; m_undo.push_back(m_seqs); m_seqs = m_redo.back(); m_redo.pop_back(); refreshProps(); edited(); }

void Sequencer440::setHitVelocity(int sound, long cell, int velocity)
{
   Seq440::Sequence *s = cur(); if(!s) return; int res = resolutionClicks();
   bool found = false;
   for(auto &e : s->events) if(e.kind == Seq440::Event::PadOn && e.sound == sound && e.absClick >= cell && e.absClick < cell + res) { e.velocity = velocity; found = true; }
   if(!found) { toggleHit(sound, cell, false, 1); s = cur(); for(auto &e : s->events) if(e.kind == Seq440::Event::PadOn && e.sound == sound && e.absClick >= cell && e.absClick < cell + res) e.velocity = velocity; }
   edited();
}

void Sequencer440::toggleHit(int sound, long cell, bool velocityOnly, int paint)
{
   Seq440::Sequence *s = cur(); if(!s) return; int res = resolutionClicks();
   int found = -1;
   for(size_t i = 0; i < s->events.size(); i++) { auto &e = s->events[i]; if(e.kind == Seq440::Event::PadOn && e.sound == sound && e.absClick >= cell && e.absClick < cell + res) { found = (int)i; break; } }
   if(found >= 0)
   {
      if(velocityOnly) { int &v = s->events[found].velocity; v = v > 26 ? 18 : v > 14 ? 9 : 31; }
      else if(paint != 1)
      {
         Seq440::Event on = s->events[found]; s->events.erase(s->events.begin() + found);
         for(size_t i = 0; i < s->events.size(); i++) { auto &e = s->events[i]; if(e.kind == Seq440::Event::PadOff && e.sound == sound && e.track == on.track && e.absClick > on.absClick) { s->events.erase(s->events.begin() + i); break; } }
      }
   }
   else if(!velocityOnly && paint != 2)
   {
      long len = std::max(2, res * 3 / 4); if(cell + len > s->totalClicks) len = s->totalClicks - cell; if(len < 1) return;
      Seq440::Event on; on.kind = Seq440::Event::PadOn; on.absClick = cell; on.sound = sound; on.pad = sound & 7; on.velocity = 26; on.pitch = 16; on.pan = 16; on.level = 31; on.track = 0;
      Seq440::Event off = on; off.kind = Seq440::Event::PadOff; off.absClick = cell + len; off.velocity = 0;
      s->events.push_back(on); s->events.push_back(off);
   }
   else return;
   std::stable_sort(s->events.begin(), s->events.end(), [](const Seq440::Event &a, const Seq440::Event &b) { return a.absClick < b.absClick; });
   edited();
}

// ---- list and properties
void Sequencer440::refreshList(void)
{
   m_loading = true; m_list->Clear();
   for(size_t i = 0; i < m_seqs.size(); i++)
   {
      const auto &s = m_seqs[i];
      m_list->Append(s.empty ? wxString::Format(wxT("%02zu   (empty)"), i + 1) : wxString::Format(wxT("%02zu   %s   %d bar%s  %.0f BPM"), i + 1, wxString::FromUTF8(s.name.c_str()), s.bars, s.bars == 1 ? wxT("") : wxT("s"), s.bpm));
   }
   if(m_cur >= 0 && m_cur < (int)m_seqs.size()) m_list->SetSelection(m_cur);
   m_loading = false;
}

void Sequencer440::refreshProps(void)
{
   Seq440::Sequence *s = cur(); m_loading = true;
   m_name->Enable(s != NULL); m_bars->Enable(s != NULL); m_tempo->Enable(s != NULL); m_num->Enable(s != NULL); m_denom->Enable(s != NULL);
   if(s)
   {
      m_name->SetValue(wxString::FromUTF8(s->name.c_str())); m_bars->SetValue(s->bars); m_tempo->SetValue((int)(s->bpm + 0.5)); m_num->SetValue(s->timeNum);
      int di = 1; const int D[5] = { 2, 4, 8, 16, 32 }; for(int i = 0; i < 5; i++) if(D[i] == s->timeDenom) di = i; m_denom->SetSelection(di);
   }
   m_loading = false; refreshRows(true); m_grid->relayout(); info();
}

void Sequencer440::refreshRows(bool addUsed)
{
   Seq440::Sequence *s = cur(); std::set<int> used;
   if(m_view && m_view->GetSelection() > 0)                            // one bank: all eight pads, used or not
   {
      int bank = m_view->GetSelection() - 1; m_rows.clear(); for(int i = 0; i < 8; i++) m_rows.push_back(bank * 8 + i); return;
   }
   if(s) for(auto &e : s->events) if(e.kind == Seq440::Event::PadOn || e.kind == Seq440::Event::PadOff) used.insert(e.sound);
   if(addUsed) { std::set<int> all(m_rows.begin(), m_rows.end()); for(int u : used) all.insert(u); m_rows.assign(all.begin(), all.end()); if(m_rows.empty()) m_rows = { 0, 1, 2, 3, 4, 5, 6, 7 }; }
   else { m_rows.assign(used.begin(), used.end()); if(m_rows.empty()) m_rows = { 0, 1, 2, 3 }; }
}

bool Sequencer440::hasSample(int sound) const { return m_s440 && m_s440->padComplete(sound + 1); }
int Sequencer440::soundsLoaded(void) const { int n = 0; for(int i = 1; i <= 32; i++) if(m_s440 && m_s440->padComplete(i)) n++; return n; }

void Sequencer440::auditionSound(int sound)
{
   if(!hasSample(sound)) { m_lcd->setLine(1, wxString::Format(wxT("SOUND %d HAS NO SAMPLE: LOAD A SOUND DISK"), sound + 1)); return; }
   const std::vector<uint16_t> &w = m_s440->padData(sound + 1); if(w.empty()) return;
   if(m_playing) stopPlayback();
   m_audio->setAudioData(const_cast<uint16_t *>(&w[0]), (uint32_t)w.size()); m_audio->play(false, m_s440->padRate(sound + 1));
}

void Sequencer440::assignFile(int sound)
{
   wxFileDialog fd(this, wxString::Format(wxT("Choose a sample file for sound %d"), sound + 1), wxEmptyString, wxEmptyString, wxT("Audio files (*.wav;*.aif;*.aiff)|*.wav;*.WAV;*.aif;*.AIF;*.aiff;*.AIFF|All files|*.*"), wxFD_OPEN | wxFD_FILE_MUST_EXIST);
   if(fd.ShowModal() != wxID_OK) return;
   wxArrayString f; f.Add(fd.GetPath()); m_s440->importFiles(f, sound + 1); info(); m_grid->Refresh(); restartIfPlaying();
}

void Sequencer440::info(void)
{
   if(m_kitText) { int n = soundsLoaded(); m_kitText->SetLabel(n ? wxString::Format(wxT("%d OF 32 SOUNDS LOADED"), n) : wxString(wxT("NO SOUNDS LOADED YET"))); m_kitText->GetContainingSizer()->Layout(); }
   Seq440::Sequence *s = cur();
   if(!s) { m_lcd->setLine(0, m_diskFile.IsEmpty() ? wxString(wxT("NO SEQUENCE")) : m_diskFile.Upper()); m_lcd->setLine(1, wxT("OPEN A DISK OR MAKE A NEW SEQUENCE")); return; }
   m_lcd->setLine(0, wxString::Format(wxT("SEQ %02d  %s%s"), m_cur + 1, wxString::FromUTF8(s->name.c_str()).Upper(), m_dirty ? wxT("  *") : wxT("")));
   m_lcd->setLine(1, wxString::Format(wxT("%d BARS  %d/%d  %.0f BPM  %zu HITS%s"), s->bars, s->timeNum, s->timeDenom, s->bpm, s->events.size() / 2, m_playing ? wxT("  PLAYING") : wxT("")));
}

void Sequencer440::updateButtons(void)
{
   bool has = cur() != NULL; m_dup->Enable(has); m_del->Enable(has); m_play->Enable(has && !m_playing); m_stop->Enable(m_playing); m_save->Enable(!m_seqs.empty());
   m_midi->Enable(has); m_clear->Enable(has); m_hide->Enable(has && m_view->GetSelection() == 0); m_addRow->Enable(has && m_view->GetSelection() == 0); m_undoB->Enable(!m_undo.empty()); m_redoB->Enable(!m_redo.empty()); m_new->Enable(true);
}

void Sequencer440::selectSeq(int i)
{
   if(i < 0 || i >= (int)m_seqs.size()) return;
   m_cur = i; if(m_playing) stopPlayback();
   refreshProps(); updateButtons();
}

void Sequencer440::newSeq(void)
{
   int slot = -1; for(size_t i = 0; i < m_seqs.size(); i++) if(m_seqs[i].empty) { slot = (int)i; break; }
   if(slot < 0) { if(m_seqs.size() >= 99) { m_lcd->setLine(1, wxT("A DISK HOLDS 99 SEQUENCES")); return; } m_seqs.push_back(Seq440::Sequence()); slot = (int)m_seqs.size() - 1; }
   beginEdit();
   m_seqs[slot] = Seq440::makeEmpty(slot + 1, 4, 4, 4, 120, wxString::Format(wxT("seq %d"), slot + 1).mb_str().data());
   m_cur = slot; m_rows = { 0, 1, 2, 3, 4, 5, 6, 7 }; refreshProps(); edited();
}

void Sequencer440::dupSeq(void)
{
   Seq440::Sequence *s = cur(); if(!s) return;
   int slot = -1; for(size_t i = 0; i < m_seqs.size(); i++) if(m_seqs[i].empty) { slot = (int)i; break; }
   if(slot < 0) { if(m_seqs.size() >= 99) return; m_seqs.push_back(Seq440::Sequence()); slot = (int)m_seqs.size() - 1; }
   beginEdit(); Seq440::Sequence c = m_seqs[m_cur]; c.index = slot + 1; m_seqs[slot] = c; m_cur = slot; refreshProps(); edited();
}

void Sequencer440::delSeq(void)
{
   Seq440::Sequence *s = cur(); if(!s) return;
   if(wxMessageBox(wxString::Format(wxT("Delete sequence %d \"%s\"?\n\nUndo brings it back."), m_cur + 1, wxString::FromUTF8(s->name.c_str())), wxT("Delete sequence"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
   beginEdit(); stopPlayback(); m_seqs[m_cur] = Seq440::Sequence(); m_seqs[m_cur].index = m_cur + 1;
   while(!m_seqs.empty() && m_seqs.back().empty) m_seqs.pop_back();
   if(m_cur >= (int)m_seqs.size()) m_cur = (int)m_seqs.size() - 1;
   refreshProps(); edited();
}

void Sequencer440::applyProps(void)
{
   Seq440::Sequence *s = cur(); if(!s || m_loading) return;
   int bars = m_bars->GetValue(), bpm = m_tempo->GetValue(), num = m_num->GetValue(); const int D[5] = { 2, 4, 8, 16, 32 }; int den = D[std::max(0, std::min(4, m_denom->GetSelection()))];
   std::string nm = std::string(m_name->GetValue().mb_str(wxConvUTF8)).substr(0, 8);
   if(nm == s->name && bars == s->bars && bpm == (int)(s->bpm + 0.5) && num == s->timeNum && den == s->timeDenom) return;
   beginEdit();
   s->name = nm; s->bars = bars; s->bpm = bpm; s->tempoUsecPerClick = (int)(2500000.0 / bpm + 0.5); s->timeNum = num; s->timeDenom = den; s->repeatEnd = bars; if(s->repeatStart < 1) s->repeatStart = 1; if(s->repeatStart > bars) s->repeatStart = 1;
   Seq440::layoutBars(*s);
   s->events.erase(std::remove_if(s->events.begin(), s->events.end(), [s](const Seq440::Event &e) { return e.absClick >= s->totalClicks; }), s->events.end());
   edited();
}

// ---- playing: the whole sequence is mixed from the kit's samples (a little tone where a pad has none) and looped
void Sequencer440::renderMix(void)
{
   Seq440::Sequence *s = cur(); m_mix.clear(); m_mixClicks = 0; if(!s) return;
   const double hz = PLAY_HZ, spc = s->tempoUsecPerClick * 1e-6 * hz; long N = (long)(s->totalClicks * spc + 0.5); if(N < 100) return;
   std::vector<float> buf((size_t)N, 0.f);
   for(auto &e : s->events)
   {
      if(e.kind != Seq440::Event::PadOn) continue;
      long start = (long)(e.absClick * spc) % N; double gain = (e.velocity / 31.0) * (0.35 + 0.65 * e.level / 31.0);
      if(m_s440 && m_s440->padComplete(e.sound + 1))
      {
         const std::vector<uint16_t> &w = m_s440->padData(e.sound + 1); double ratio = (double)m_s440->padRate(e.sound + 1) / hz; long len = (long)(w.size() / ratio);
         for(long i = 0; i < len; i++)
         {
            double p = i * ratio; size_t k = (size_t)p; if(k + 1 >= w.size()) break; double fr = p - k;
            double x = ((w[k] * (1 - fr) + w[k + 1] * fr) - 2048.0) / 2048.0; buf[(size_t)((start + i) % N)] += (float)(x * gain);
         }
      }
      else
      {
         double f = 70.0 * pow(2.0, e.sound / 5.0); long len = (long)(hz * 0.09);
         for(long i = 0; i < len; i++) { double t = i / hz; buf[(size_t)((start + i) % N)] += (float)(sin(6.2831853 * f * t) * exp(-t * 38.0) * gain * 0.6); }
      }
   }
   m_mix.resize((size_t)N);
   for(long i = 0; i < N; i++) { double x = tanh(buf[(size_t)i] * 0.9); m_mix[(size_t)i] = (uint16_t)(2048 + (int)(x * 2000)); }
   m_mixHz = (unsigned)hz; m_mixClicks = s->totalClicks;
}

void Sequencer440::play(void)
{
   if(!cur()) return;
   renderMix(); if(m_mix.empty()) return;
   m_audio->setAudioData(&m_mix[0], (uint32_t)m_mix.size()); m_audio->play(true, m_mixHz);
   m_playing = true; m_playStart = (double)wxGetUTCTimeMillis().ToDouble() / 1000.0; m_timer.Start(40); updateButtons(); info();
}

void Sequencer440::restartIfPlaying(void)
{
   if(!m_playing) return;
   double pos = playPosition(); renderMix(); if(m_mix.empty()) { stopPlayback(); return; }
   m_audio->setAudioData(&m_mix[0], (uint32_t)m_mix.size()); m_audio->play(true, m_mixHz);
   uint32_t idx = pos > 0 && m_mixClicks ? (uint32_t)(pos / m_mixClicks * m_mix.size()) : 0; m_audio->setAudioOutIndex(idx % (uint32_t)m_mix.size());
   m_playStart = (double)wxGetUTCTimeMillis().ToDouble() / 1000.0 - (double)idx / m_mixHz;
}

void Sequencer440::stopPlayback(void)
{
   if(!m_playing) return;
   m_playing = false; m_timer.Stop(); m_audio->stop(); if(m_grid) m_grid->Refresh(); updateButtons(); info();
}

// ---- disks and files
bool Sequencer440::openDisk(const wxString &path)
{
   if(m_dirty && wxMessageBox(wxT("The sequences you have here have changes that are not saved to a disk. Open another disk anyway?"), wxT("Open disk"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return false;
   Seq440::Disk d; std::string err;
   if(!Seq440::load(std::string(path.mb_str()), d, err)) { m_lcd->setLine(0, wxT("COULD NOT READ THE DISK")); m_lcd->setLine(1, wxString::FromUTF8(err.c_str()).Upper()); return false; }
   stopPlayback(); m_undo.clear(); m_redo.clear();
   m_seqs = d.seq; while(!m_seqs.empty() && m_seqs.back().empty) m_seqs.pop_back();
   m_diskFile = wxFileName(path).GetName(); m_bank = std::string(m_diskFile.Left(8).mb_str());
   m_cur = -1; for(size_t i = 0; i < m_seqs.size(); i++) if(!m_seqs[i].empty) { m_cur = (int)i; break; }
   m_rows.clear(); m_dirty = false; refreshList(); refreshProps(); updateButtons();
   if(!d.warnings.empty()) m_lcd->setLine(1, wxString::FromUTF8(d.warnings.c_str()).Upper());
   if(m_main) m_main->selectMainTab(6);
   return true;
}

void Sequencer440::saveDisk(void)
{
   if(m_seqs.empty()) return;
   wxFileDialog sd(this, wxT("Save the sequences as a Studio 440 sequence disk"), wxEmptyString, (m_diskFile.IsEmpty() ? wxString(wxT("MY SEQUENCES")) : m_diskFile) + wxT(".hfe"), wxT("HFE disk image (*.hfe)|*.hfe|Raw image (*.img)|*.img"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
   if(sd.ShowModal() != wxID_OK) return;
   std::string err; std::vector<Seq440::Sequence> copy = m_seqs;
   if(!Seq440::writeDisk(copy, m_bank, std::string(sd.GetPath().mb_str()), err)) { m_lcd->setLine(0, wxT("COULD NOT SAVE")); m_lcd->setLine(1, wxString::FromUTF8(err.c_str()).Upper()); return; }
   m_seqs = copy; m_dirty = false; m_diskFile = wxFileName(sd.GetPath()).GetName(); refreshList(); info();
   m_lcd->setLine(0, wxString::Format(wxT("%s SAVED"), m_diskFile.Upper())); m_lcd->setLine(1, wxT("ON THE 440: DISK, LOAD SEQUENCES"));
}

void Sequencer440::exportMidi(void)
{
   Seq440::Sequence *s = cur(); if(!s) return;
   wxFileDialog sd(this, wxT("Save this sequence as a MIDI file"), wxEmptyString, wxString::FromUTF8(Seq440::safeName(s->name).c_str()) + wxT(".mid"), wxT("MIDI file (*.mid)|*.mid"), wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
   if(sd.ShowModal() != wxID_OK) return;
   std::string err; if(Seq440::writeMidi(*s, std::string(sd.GetPath().mb_str()), err)) m_lcd->setLine(1, wxT("MIDI FILE SAVED")); else m_lcd->setLine(1, wxString::FromUTF8(err.c_str()).Upper());
}
