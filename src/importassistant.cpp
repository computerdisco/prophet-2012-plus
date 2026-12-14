#include "resample12.h"
#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/filename.h>
#include <wx/scrolwin.h>
#include <algorithm>
#include <math.h>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "wave.h"
#include "logger.h"
#include "memory.h"
#include "scan.h"
#include "audiofile.h"
#include "main.h"
#include "importassistant.h"

extern "C"
{
   #include "samplerate.h"
}

static wxString noteName(int n)
{
   static const char *nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
   return wxString::Format(wxT("%s%d"), wxString::FromUTF8(nm[((n % 12) + 12) % 12]), n / 12 - 2);
}

// ---------------------------------------------------------------- the two memory bars
class MemBars : public wxControl
{
public:
   MemBars(wxWindow *parent) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(560, 64), wxBORDER_NONE), m_cap(1)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(560, 64));
      for(int i = 0; i < 2; i++) m_old[i] = m_new[i] = 0;
      Bind(wxEVT_PAINT, &MemBars::OnPaint, this);
   }
   void set(unsigned cap, const unsigned *old, const unsigned *nw) { m_cap = std::max(1u, cap); for(int i = 0; i < 2; i++) { m_old[i] = old[i]; m_new[i] = nw[i]; } Refresh(false); }
private:
   unsigned m_cap, m_old[2], m_new[2];
   void OnPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      double W = GetClientSize().x, H = GetClientSize().y;
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
      gc->SetFont(Theme::baseFont(12, true), Theme::LEGEND);
      for(int b = 0; b < 2; b++)
      {
         double y = 4 + b * 30, x0 = 78, w = W - x0 - 150, h = 20;
         gc->DrawText(b == 0 ? wxT("BANK A") : wxT("BANK B"), 6, y + 1);
         gc->SetBrush(wxBrush(wxColour(0x1c, 0x1d, 0x22))); gc->DrawRectangle(x0, y, w, h);
         double ow = w * std::min(1.0, (double)m_old[b] / m_cap), nw = w * std::min(1.0, (double)m_new[b] / m_cap);
         bool over = (double)m_old[b] + m_new[b] > m_cap;
         gc->SetBrush(wxBrush(wxColour(0x5a, 0x60, 0x6c))); gc->DrawRectangle(x0, y, ow, h);
         gc->SetBrush(wxBrush(over ? wxColour(0xd0, 0x40, 0x34) : Theme::accentColour(Theme::ACCENT_TEAL)));
         gc->DrawRectangle(x0 + ow, y, std::min(nw, w - ow), h);
         wxString t = wxString::Format(wxT("%.1f / %.1f KW"), (m_old[b] + m_new[b]) / 1024.0, m_cap / 1024.0);
         gc->SetFont(Theme::baseFont(12, false), over ? wxColour(0xff, 0x7a, 0x6a) : wxColour(0xd8, 0xd8, 0xd8));
         gc->DrawText(t, x0 + w + 10, y + 1);
      }
      delete gc;
   }
};

// ---------------------------------------------------------------- the assistant
ImportAssistant::ImportAssistant(wxWindow *parent, MyPanel *main, Proph2000 *proph, Logger *log, const wxArrayString &files, int startSlot) :
   wxDialog(parent, wxID_ANY, wxT("Import multisample"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE),
   m_main(main), m_proph(proph), m_log(log), m_bars(NULL), m_status(NULL), m_head(NULL), m_match(NULL), m_map(NULL), m_import(NULL), m_fit(NULL), m_first_slot(0), m_done(false)
{
   SetBackgroundColour(Theme::PANEL);
   wxBusyCursor busy;
   for(size_t i = 0; i < files.GetCount() && m_items.size() < 16; i++)
   {
      Item it; it.path = files[i]; it.name = wxFileName(files[i]).GetName();
      load(it);
      m_items.push_back(it);
   }
   // pitch order: unknown pitches go last, the rest low to high (this is the order they will take on the keyboard)
   std::stable_sort(m_items.begin(), m_items.end(), [](const Item &a, const Item &b) {
      if(a.ok != b.ok) return a.ok; if((a.note < 0) != (b.note < 0)) return a.note >= 0; return a.note < b.note; });
   place(startSlot);
   build();
   refresh();
}

unsigned ImportAssistant::words(const Item &it, int rateIdx) const
{
   if(!it.origRate) return 0;
   return (unsigned)((double)it.orig.size() * rateHz(rateIdx) / it.origRate);
}

void ImportAssistant::load(Item &it)
{
   {
      Wave w(m_log);                                    // the old reader still supplies any loop points stored in the file
      if(w.load(it.path.mb_str(), Wave::WAVE_BOTH) && w.getSampleWords()) { it.loopType = (int)w.getLoopMode(); it.loopStart = w.getLoopStart(); it.loopEnd = w.getLoopEnd(); }
   }
   unsigned rate = 0; wxString whyNot;
   if(!AudioFile::read(it.path, it.orig, rate, whyNot)) { it.why = whyNot; return; }
   if(it.orig.size() > MAX_SAMPLE_WORDS_PER_MEMORY - 1) it.orig.resize(MAX_SAMPLE_WORDS_PER_MEMORY - 1);
   it.origRate = rate;
   it.ok = true;
   int cents; double hz; wxString why;
   if(Scan::detectPitch(&it.orig[0], (uint32_t)it.orig.size(), it.origRate, it.note, cents, hz, why)) it.note = std::max(12, std::min(120, it.note));
   else it.note = -1;
   it.sugg = Scan::suggestRate(&it.orig[0], (uint32_t)it.orig.size(), it.origRate, it.why);
   it.rate = it.sugg >= 0 ? it.sugg : 1;
   // never ask for a rate above what the file has
   while(it.rate > 0 && rateHz(it.rate) > it.origRate + 200) it.rate--;
}

// free slots first, starting in the bank of the selected slot, in pitch order
void ImportAssistant::place(int startSlot)
{
   int bank0 = std::max(0, std::min(1, startSlot / 8));
   std::vector<int> order;
   for(int bi = 0; bi < 2; bi++) { int b = bank0 ^ bi; for(int s = 0; s < 8; s++) if(!m_proph->getSampleWords((uint8_t)(b * 8 + s))) order.push_back(b * 8 + s); }
   for(int bi = 0; bi < 2; bi++) { int b = bank0 ^ bi; for(int s = 0; s < 8; s++) if(m_proph->getSampleWords((uint8_t)(b * 8 + s))) order.push_back(b * 8 + s); }
   for(size_t i = 0; i < m_items.size(); i++) m_items[i].slot = order[i];
}

void ImportAssistant::build(void)
{
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   m_head = new wxStaticText(this, wxID_ANY, wxString::Format(wxT("%d files. Check the pitch and rate of each, then import them all in one go."), (int)m_items.size()));
   m_head->SetFont(Theme::baseFont(14, true));
   v->Add(m_head, 0, wxALL, 14);
   m_bars = new MemBars(this);
   v->Add(m_bars, 0, wxLEFT | wxRIGHT | wxEXPAND, 14);

   wxScrolledWindow *sc = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxSize(640, 270));
   sc->SetScrollRate(0, 10); sc->SetBackgroundColour(Theme::PANEL);
   wxFlexGridSizer *g = new wxFlexGridSizer(5, 8, 12);
   g->AddGrowableCol(1);
   auto head = [&](const wxString &t) { wxStaticText *s = new wxStaticText(sc, wxID_ANY, t); s->SetForegroundColour(Theme::mutedText()); g->Add(s, 0, wxBOTTOM, 2); };
   head(wxT("Slot")); head(wxT("File")); head(wxT("Pitch")); head(wxT("Rate")); head(wxT("Size"));
   for(size_t i = 0; i < m_items.size(); i++)
   {
      Item &it = m_items[i];
      it.cSlot = new wxChoice(sc, wxID_ANY, wxDefaultPosition, wxSize(78, -1));
      for(int s = 0; s < 16; s++) it.cSlot->Append(wxString::Format(wxT("%d%s"), s + 1, m_proph->getSampleWords((uint8_t)s) ? wxT(" *") : wxT("")));
      it.cSlot->SetSelection(it.slot);
      it.lName = new wxStaticText(sc, wxID_ANY, it.ok ? it.name : it.name + wxT("  (cannot use: ") + it.why + wxT(")"), wxDefaultPosition, wxSize(220, -1), wxST_ELLIPSIZE_MIDDLE);
      it.cNote = new wxChoice(sc, wxID_ANY, wxDefaultPosition, wxSize(86, -1));
      it.cNote->Append(wxT("?"));
      for(int n = 12; n <= 120; n++) it.cNote->Append(noteName(n));
      it.cNote->SetSelection(it.note < 0 ? 0 : it.note - 11);
      it.cRate = new wxChoice(sc, wxID_ANY, wxDefaultPosition, wxSize(96, -1));
      it.cRate->Append(wxT("15.6 kHz")); it.cRate->Append(wxT("31.25 kHz")); it.cRate->Append(wxT("41.7 kHz"));
      it.cRate->SetSelection(it.rate);
      it.lSize = new wxStaticText(sc, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(70, -1));
      if(!it.ok) { it.cSlot->Disable(); it.cNote->Disable(); it.cRate->Disable(); }
      g->Add(it.cSlot, 0, wxALIGN_CENTER_VERTICAL); g->Add(it.lName, 1, wxALIGN_CENTER_VERTICAL | wxEXPAND);
      g->Add(it.cNote, 0, wxALIGN_CENTER_VERTICAL); g->Add(it.cRate, 0, wxALIGN_CENTER_VERTICAL); g->Add(it.lSize, 0, wxALIGN_CENTER_VERTICAL);
      auto upd = [this]() { refresh(); };
      it.cSlot->Bind(wxEVT_CHOICE, [this, &it, upd](wxCommandEvent &) { it.slot = it.cSlot->GetSelection(); upd(); });
      it.cNote->Bind(wxEVT_CHOICE, [this, &it, upd](wxCommandEvent &) { it.note = it.cNote->GetSelection() == 0 ? -1 : it.cNote->GetSelection() + 11; upd(); });
      it.cRate->Bind(wxEVT_CHOICE, [this, &it, upd](wxCommandEvent &) { it.rate = it.cRate->GetSelection(); upd(); });
      if(it.ok && it.sugg >= 0) it.cRate->SetToolTip(wxString::Format(wxT("Suggested: %s - %s."), it.sugg == 0 ? wxT("15.6 kHz") : (it.sugg == 1 ? wxT("31.25 kHz") : wxT("41.7 kHz")), it.why));
   }
   sc->SetSizer(g);
   v->Add(sc, 1, wxLEFT | wxRIGHT | wxTOP | wxEXPAND, 14);

   m_match = new wxCheckBox(this, wxID_ANY, wxT("Make every sample the same loudness"));
   m_match->SetValue(true);
   m_map = new wxCheckBox(this, wxID_ANY, wxT("Build the keyboard map from the pitches (Map 1, and Map 9 for bank B)"));
   m_map->SetValue(true);
   v->Add(m_match, 0, wxLEFT | wxTOP, 14);
   v->Add(m_map, 0, wxLEFT | wxTOP, 8);
   m_status = new wxStaticText(this, wxID_ANY, wxEmptyString);
   v->Add(m_status, 0, wxALL, 14);

   wxBoxSizer *b = new wxBoxSizer(wxHORIZONTAL);
   m_fit = new wxButton(this, wxID_ANY, wxT("Fit to memory"), wxDefaultPosition, wxSize(150, 32));
   m_fit->SetToolTip(wxT("Lowers the sample rate of the biggest samples until everything fits in its bank."));
   m_import = new wxButton(this, wxID_ANY, wxT("Import all"), wxDefaultPosition, wxSize(140, 32));
   wxButton *cancel = new wxButton(this, wxID_ANY, wxT("Cancel"), wxDefaultPosition, wxSize(110, 32));
   b->Add(m_fit, 0, wxRIGHT, 10); b->AddStretchSpacer(1); b->Add(m_import, 0, wxRIGHT, 10); b->Add(cancel, 0);
   v->Add(b, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 14);
   m_fit->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { fit(); });
   m_import->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { doImport(); });
   cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { EndModal(wxID_CANCEL); });
   SetSizerAndFit(v);
   Theme::apply(this);
   CentreOnParent();
}

// recalculates sizes and the two bars, and decides whether Import is allowed
void ImportAssistant::refresh(void)
{
   unsigned cap = Mem::bankCapacity(m_proph), nw[2] = { 0, 0 }, old[2] = { 0, 0 };
   bool replaced[16] = { false };
   bool dup = false, any = false;
   int seen[16] = { 0 };
   for(auto &it : m_items) if(it.ok) { replaced[it.slot] = true; if(seen[it.slot]++) dup = true; any = true; }
   for(int b = 0; b < 2; b++)
      for(int s = 0; s < 8; s++) if(!replaced[b * 8 + s]) old[b] += m_proph->getSampleWords((uint8_t)(b * 8 + s));
   for(auto &it : m_items)
   {
      if(!it.ok) { if(it.lSize) it.lSize->SetLabel(wxEmptyString); continue; }
      unsigned w = words(it, it.rate);
      nw[it.slot / 8] += w;
      it.lSize->SetLabel(wxString::Format(wxT("%.1f KW"), w / 1024.0));
      it.lName->SetForegroundColour(seen[it.slot] > 1 ? wxColour(0xff, 0x7a, 0x6a) : wxColour(0xe8, 0xe8, 0xe8));
   }
   m_bars->set(cap, old, nw);
   bool over = (old[0] + nw[0] > cap) || (old[1] + nw[1] > cap);
   wxString msg;
   if(!any) msg = wxT("None of these files could be read.");
   else if(dup) msg = wxT("Two files are going to the same slot. Give each file its own slot.");
   else if(over) msg = wxT("This does not fit. Press Fit to memory, lower a rate, or remove a file.");
   else msg = wxT("Everything fits. Slots marked * already hold a sample, which will be replaced.");
   m_status->SetLabel(msg);
   m_status->SetForegroundColour((dup || over || !any) ? wxColour(0xff, 0x7a, 0x6a) : wxColour(0x7a, 0xe0, 0xd8));
   m_import->Enable(any && !dup && !over);
   Layout();
}

// lower the rate of the biggest sample in an over-full bank until it fits
void ImportAssistant::fit(void)
{
   unsigned cap = Mem::bankCapacity(m_proph);
   for(int guard = 0; guard < 64; guard++)
   {
      unsigned old[2] = { 0, 0 }, nw[2] = { 0, 0 };
      bool replaced[16] = { false };
      for(auto &it : m_items) if(it.ok) replaced[it.slot] = true;
      for(int b = 0; b < 2; b++) for(int s = 0; s < 8; s++) if(!replaced[b * 8 + s]) old[b] += m_proph->getSampleWords((uint8_t)(b * 8 + s));
      for(auto &it : m_items) if(it.ok) nw[it.slot / 8] += words(it, it.rate);
      int badBank = -1;
      for(int b = 0; b < 2; b++) if(old[b] + nw[b] > cap) badBank = b;
      if(badBank < 0) break;
      Item *big = NULL;
      for(auto &it : m_items) if(it.ok && it.slot / 8 == badBank && it.rate > 0 && (!big || words(it, it.rate) > words(*big, big->rate))) big = &it;
      if(!big) break;                                   // everything already at the lowest rate
      big->rate--; big->cRate->SetSelection(big->rate);
   }
   refresh();
}

// 12-bit samples converted to the chosen rate, with the loudness handled by the caller
void ImportAssistant::convert(const Item &it, std::vector<uint16_t> &out) const
{
   const unsigned dest = rateHz(it.rate);
   if(dest == it.origRate) { out = it.orig; return; }
   resample12(&it.orig[0], it.orig.size(), (double)dest / it.origRate, MAX_SAMPLE_WORDS_PER_MEMORY - 1, out);
}

void ImportAssistant::doImport(void)
{
   wxBusyCursor busy;
   std::vector<std::vector<uint16_t>> data(m_items.size());
   int peakAll = 0;
   std::vector<int> peak(m_items.size(), 0);
   for(size_t i = 0; i < m_items.size(); i++)
   {
      if(!m_items[i].ok) continue;
      convert(m_items[i], data[i]);
      for(uint16_t x : data[i]) peak[i] = std::max(peak[i], std::abs((int)x - 2048));
      peakAll = std::max(peakAll, peak[i]);
   }
   // write them
   m_first_slot = -1;
   for(size_t i = 0; i < m_items.size(); i++)
   {
      Item &it = m_items[i];
      if(!it.ok || data[i].empty()) continue;
      int ref = m_match->GetValue() ? peak[i] : peakAll;               // same loudness: each to full scale; otherwise keep their balance
      if(ref > 0) { double sc = 2047.0 / ref; for(auto &x : data[i]) x = (uint16_t)std::max(0.0, std::min(4095.0, 2048.0 + ((int)x - 2048) * sc)); }
      const uint8_t slot = (uint8_t)it.slot;
      m_proph->setSampleName(it.name.mb_str(), slot);
      m_proph->setSampleData(slot, &data[i][0], (uint32_t)data[i].size(), rateHz(it.rate));
      if(it.note >= 0) m_proph->m_sound_param_as[slot].val_s.root_key = (uint8_t)it.note;
      // a loop stored in the file
      double ratio = (double)rateHz(it.rate) / it.origRate;
      m_proph->setReleaseLoopStart(slot, (uint32_t)(it.loopStart * ratio));
      m_proph->setReleaseLoopEnd(slot, (uint32_t)(it.loopEnd * ratio));
      switch(it.loopType)
      {
         case Wave::LOOP_BF: m_proph->setReleaseLoopActive(slot, true); m_proph->setReverseActive(slot, false); m_proph->setBfLoopActive(slot, true); break;
         case Wave::LOOP_NORMAL: m_proph->setReleaseLoopActive(slot, true); m_proph->setReverseActive(slot, false); m_proph->setBfLoopActive(slot, false); break;
         case Wave::LOOP_REVERSE: m_proph->setReleaseLoopActive(slot, true); m_proph->setReverseActive(slot, true); m_proph->setBfLoopActive(slot, false); break;
         default: break;
      }
      if(m_first_slot < 0 || slot < m_first_slot) m_first_slot = slot;
   }
   // the keyboard map: each bank's new sounds, in pitch order, each zone ending halfway to the next root
   if(m_map->GetValue())
      for(int b = 0; b < 2; b++)
      {
         std::vector<int> idx;
         for(size_t i = 0; i < m_items.size(); i++) if(m_items[i].ok && m_items[i].slot / 8 == b) idx.push_back((int)i);
         if(idx.empty()) continue;
         std::stable_sort(idx.begin(), idx.end(), [this](int x, int y) { int a = m_items[x].note < 0 ? 60 : m_items[x].note, c = m_items[y].note < 0 ? 60 : m_items[y].note; return a < c; });
         bool used[8] = { false };
         for(size_t k = 0; k < idx.size(); k++)
         {
            Item &it = m_items[idx[k]];
            int root = it.note < 0 ? 60 : it.note;
            int hi = (k + 1 < idx.size()) ? (root + (m_items[idx[k + 1]].note < 0 ? 60 : m_items[idx[k + 1]].note)) / 2 : std::max(root, KEYBOARD_C1_OFFSET + 60);
            auto &v = m_proph->m_sound_param_as[it.slot].val_s;
            v.transpose_map1 = 0; v.hi_key_map1 = (uint8_t)hi;
            used[it.slot % 8] = true;
         }
         for(int s = 0; s < 8; s++) if(!used[s]) m_proph->m_sound_param_as[b * 8 + s].val_s.transpose_map1 = SOUND_NOT_MAPPED_VALUE;
      }
   m_proph->updateParamBytesFromStruct();
   m_proph->updateStructsFromParamBytes();
   m_done = true;
   EndModal(wxID_OK);
}
