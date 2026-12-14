#include "types.h"
#include <wx/wx.h>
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
#include "audio.h"
#include "midi.h"
#include "main.h"
#include "disk440.h"
#include "studio440dlg.h"
#include "s440widgets.h"
#include "sampleeditor440.h"
#include "kitbuilder440.h"

static wxString keyName(int key)
{
   static const char *N[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
   int midi = key + 21;                                    // key 0 is the lowest piano key, A0; middle C is called C3 on the Sequential machines
   return wxString::Format(wxT("%s%d"), wxString::FromUTF8(N[midi % 12]), midi / 12 - 2);
}

// a keycap slider with its number beside it
KitBuilder440::Cell &KitBuilder440::addCell(wxWindow *parent, wxSizer *into, int off, int kind, int lo, int hi, const wxString &accent, bool gate)
{
   Cell c; c.off = off; c.kind = kind; c.lo = lo; c.hi = hi; c.gate = NULL;
   wxBoxSizer *h = new wxBoxSizer(wxHORIZONTAL);
   c.sl = new ThemedSlider(parent, wxID_ANY, lo, lo, hi, wxDefaultPosition, wxSize(128, 26)); c.sl->SetName(accent);
   c.val = new Oled440(parent, wxSize(64, 32), 3); c.val->SetLabel(wxT("0"));
   h->Add(c.sl, 0, wxALIGN_CENTER_VERTICAL); h->Add(c.val, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 6);
   into->Add(h, 0, wxALIGN_CENTER_VERTICAL | wxALL, 3);
   m_cells.push_back(c);
   return m_cells.back();
}

KitBuilder440::KitBuilder440(wxWindow *parent, Studio440Panel *owner) :
   wxPanel(parent, wxID_ANY), m_owner(owner), m_editor(NULL), m_loading(false), m_noReload(false)
{
   SetBackgroundColour(Theme::PANEL);
   SetName(wxT("accent-red"));
   m_cells.reserve(64);                                      // cells are referenced while building: never reallocate
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);

   // ---- which pad, which set ----
   wxBoxSizer *top = new wxBoxSizer(wxHORIZONTAL);
   m_title = new wxStaticText(this, wxID_ANY, wxT("PAD"));
   wxFont tf = m_title->GetFont(); tf.SetPointSize(tf.GetPointSize() + 4); tf.SetWeight(wxFONTWEIGHT_BOLD); tf.SetStyle(wxFONTSTYLE_ITALIC); m_title->SetFont(tf); m_title->SetForegroundColour(wxColour(0xff, 0x4a, 0x3c));
   top->Add(m_title, 1, wxALIGN_CENTER_VERTICAL);
   m_revert = new ThemedButton(this, wxID_ANY, wxT("REVERT EDITS"), wxDefaultPosition, wxSize(140, 32));
   m_remove = new ThemedButton(this, wxID_ANY, wxT("REMOVE PAD"), wxDefaultPosition, wxSize(130, 32));
   top->Add(m_remove, 0, wxRIGHT, 8); top->Add(m_revert, 0);
   v->Add(top, 0, wxEXPAND | wxBOTTOM, 6);
   wxBoxSizer *r2 = new wxBoxSizer(wxHORIZONTAL);
   r2->Add(caps(this, wxT("NAME")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
   m_name = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(130, -1), wxTE_PROCESS_ENTER); 
   r2->Add(m_name, 0, wxRIGHT, 26);
   r2->Add(caps(this, wxT("EDITING")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
   m_set = new wxChoice(this, wxID_ANY); m_set->Append(wxT("Set A  (normal)")); m_set->Append(wxT("Set B  (ALT PARAMS)")); m_set->Append(wxT("Both sets together")); m_set->SetSelection(2);
   r2->Add(m_set, 0, wxRIGHT, 10);
   m_copy = new ThemedButton(this, wxID_ANY, wxT("COPY A TO B"), wxDefaultPosition, wxSize(140, 32)); r2->Add(m_copy, 0, wxRIGHT, 20);
   m_hint = new wxStaticText(this, wxID_ANY, wxEmptyString); m_hint->SetForegroundColour(Theme::mutedText()); r2->Add(m_hint, 1, wxALIGN_CENTER_VERTICAL);
   v->Add(r2, 0, wxEXPAND | wxBOTTOM, 10);

   m_book = new wxNotebook(this, wxID_ANY); m_book->SetName(wxT("accent-red"));
   auto newPage = [&](const wxString &label) { wxPanel *pg = new wxPanel(m_book); pg->SetBackgroundColour(Theme::PANEL); pg->SetName(wxT("accent-red")); wxBoxSizer *s = new wxBoxSizer(wxVERTICAL); pg->SetSizer(s); m_book->AddPage(pg, label); return pg; };

   // ---- WAVE ----
   { wxPanel *pg = newPage(wxT(" Wave ")); m_editor = new SampleEditor440(pg, m_owner); pg->GetSizer()->Add(m_editor, 0, wxEXPAND | wxALL, 8); }

   // ---- SAMPLE ----
   { wxPanel *pg = newPage(wxT(" Sample ")); Card440 *cd = new Card440(pg, wxEmptyString, RED440); wxBoxSizer *b = cd->body();
     wxFlexGridSizer *g = new wxFlexGridSizer(4, 6, 10);
     g->Add(caps(cd, wxT("ROOT KEY")), 0, wxALIGN_CENTER_VERTICAL); m_root = new wxSpinCtrl(cd, wxID_ANY, wxT("0"), wxDefaultPosition, wxSize(86, -1), wxSP_ARROW_KEYS, 0, 87, 0); g->Add(m_root);
     m_rootName = new wxStaticText(cd, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(40, -1)); m_rootName->SetForegroundColour(Theme::LEGEND); g->Add(m_rootName, 0, wxALIGN_CENTER_VERTICAL); g->AddSpacer(1);
     g->Add(caps(cd, wxT("HIGHEST KEY")), 0, wxALIGN_CENTER_VERTICAL); m_high = new wxSpinCtrl(cd, wxID_ANY, wxT("0"), wxDefaultPosition, wxSize(86, -1), wxSP_ARROW_KEYS, 0, 87, 0); g->Add(m_high);
     m_highName = new wxStaticText(cd, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(40, -1)); m_highName->SetForegroundColour(Theme::LEGEND); g->Add(m_highName, 0, wxALIGN_CENTER_VERTICAL); g->AddSpacer(1);
     b->Add(g, 0, wxBOTTOM, 10);
     wxBoxSizer *t = new wxBoxSizer(wxHORIZONTAL); t->Add(caps(cd, wxT("FINE TUNE")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10); addCell(cd, t, 22, 1, -64, 63, wxT("accent-red")); b->Add(t, 0, wxBOTTOM, 10);
     wxBoxSizer *lp = new wxBoxSizer(wxHORIZONTAL);
     m_loopOn = new ThemedToggleButton(cd, wxID_ANY, wxT("LOOP"), wxDefaultPosition, wxSize(66, 30)); m_loopBi = new ThemedToggleButton(cd, wxID_ANY, wxT("PING-PONG"), wxDefaultPosition, wxSize(96, 30));
     m_loopBack = new ThemedToggleButton(cd, wxID_ANY, wxT("REVERSE"), wxDefaultPosition, wxSize(82, 30)); m_loopRel = new ThemedToggleButton(cd, wxID_ANY, wxT("RELEASE"), wxDefaultPosition, wxSize(82, 30));
     for(ThemedToggleButton *tb : { m_loopOn, m_loopBi, m_loopBack, m_loopRel }) lp->Add(tb, 0, wxRIGHT, 4);
     b->Add(lp, 0, wxBOTTOM, 10);
     wxFlexGridSizer *pts = new wxFlexGridSizer(4, 6, 10);
     auto pt = [&](const wxString &l, wxSpinCtrl *&s) { pts->Add(caps(cd, l), 0, wxALIGN_CENTER_VERTICAL); s = new wxSpinCtrl(cd, wxID_ANY, wxT("0"), wxDefaultPosition, wxSize(96, -1), wxSP_ARROW_KEYS, 0, 524287, 0); pts->Add(s); };
     pt(wxT("PLAY START"), m_playStart); pt(wxT("PLAY END"), m_playEnd); pt(wxT("LOOP START"), m_loopStart); pt(wxT("LOOP END"), m_loopEnd);
     b->Add(pts, 0);
     pg->GetSizer()->Add(cd, 0, wxEXPAND | wxALL, 8); }

   // ---- the envelope pages: rows ATTACK / SUSTAIN / RELEASE, columns VALUE, PITCH TRACK, VELOCITY ----
   struct Line { const char *name; int a, b, c; int kind; int hi; };
   auto envelope = [&](wxPanel *pg, const std::vector<Line> &lines) -> Card440 *
   {
      Card440 *cd = new Card440(pg, wxEmptyString, RED440); wxBoxSizer *b = cd->body();
      wxFlexGridSizer *g = new wxFlexGridSizer(4, 2, 10);
      g->AddSpacer(1); g->Add(caps(cd, wxT("VALUE")), 0, wxALIGN_CENTER); g->Add(caps(cd, wxT("PITCH TRACK")), 0, wxALIGN_CENTER); g->Add(caps(cd, wxT("VELOCITY")), 0, wxALIGN_CENTER);
      for(const Line &l : lines)
      {
         wxBoxSizer *lab = new wxBoxSizer(wxVERTICAL); lab->Add(caps(cd, wxString::FromUTF8(l.name), false), 0, wxALIGN_LEFT);
         ThemedToggleButton *gt = NULL;
         if(l.kind == 2) { gt = new ThemedToggleButton(cd, wxID_ANY, wxT("GATED"), wxDefaultPosition, wxSize(66, 22)); lab->Add(gt, 0, wxTOP, 2); }
         g->Add(lab, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
         int offs[3] = { l.a, l.b, l.c };
         for(int k = 0; k < 3; k++)
         {
            if(offs[k] < 0) { g->AddSpacer(1); continue; }
            wxBoxSizer *h = new wxBoxSizer(wxHORIZONTAL);
            int kind = k == 0 ? (l.kind == 1 ? 1 : l.kind == 2 ? 2 : 0) : 1;
            int lo = kind == 1 ? -99 : 0, hi = k == 0 ? l.hi : 99;
            Cell &cc = addCell(cd, h, offs[k], kind, lo, hi, wxT("accent-red"));
            if(k == 0 && gt) cc.gate = gt;
            g->Add(h, 0, wxALIGN_CENTER);
         }
      }
      b->Add(g, 0);
      pg->GetSizer()->Add(cd, 0, wxEXPAND | wxALL, 8);
      return cd;
   };
   envelope(newPage(wxT(" Amplifier ")), { { "LEVEL", 32, -1, 33, 0, 31 }, { "ATTACK", 23, 24, 25, 0, 99 }, { "SUSTAIN", 26, 27, 28, 2, 127 }, { "RELEASE", 29, 30, 31, 0, 99 } });
   envelope(newPage(wxT(" Filter ")), { { "CUTOFF", 45, 46, -1, 0, 99 }, { "ENVELOPE", 43, -1, 44, 0, 99 }, { "ATTACK", 34, 35, 36, 0, 99 }, { "SUSTAIN", 37, 38, 39, 2, 127 }, { "RELEASE", 40, 41, 42, 0, 99 } });
   { wxPanel *pg = newPage(wxT(" Pitch ")); Card440 *cd = envelope(pg, { { "DEPTH", 47, -1, 50, 1, 99 }, { "RATE", 48, 49, 51, 0, 99 } });
     m_bendGate = new ThemedToggleButton(cd, wxID_ANY, wxT("GATED"), wxDefaultPosition, wxSize(80, 26)); cd->body()->Add(m_bendGate, 0, wxTOP, 6); }
   // ---- VOICE ----
   { wxPanel *pg = newPage(wxT(" Voice ")); Card440 *cd = new Card440(pg, wxEmptyString, RED440); wxBoxSizer *b = cd->body();
     wxFlexGridSizer *g = new wxFlexGridSizer(2, 6, 10);
     g->Add(caps(cd, wxT("VOICE")), 0, wxALIGN_CENTER_VERTICAL); m_voice = new wxChoice(cd, wxID_ANY); m_voice->Append(wxT("Dynamic")); for(int i = 1; i <= 8; i++) m_voice->Append(wxString::Format(wxT("Fixed voice %d"), i)); m_voice->SetSelection(0); g->Add(m_voice);
     g->Add(caps(cd, wxT("PAN FOLLOWS PITCH")), 0, wxALIGN_CENTER_VERTICAL); { wxBoxSizer *h = new wxBoxSizer(wxHORIZONTAL); addCell(cd, h, 21, 1, -99, 99, wxT("accent-red")); g->Add(h); }
     g->Add(caps(cd, wxT("TRIG-IN RELEASE MOD")), 0, wxALIGN_CENTER_VERTICAL); { wxBoxSizer *h = new wxBoxSizer(wxHORIZONTAL); addCell(cd, h, 53, 1, -99, 99, wxT("accent-red")); g->Add(h); }
     g->Add(caps(cd, wxT("MIDI OUT")), 0, wxALIGN_CENTER_VERTICAL);
     { wxBoxSizer *h = new wxBoxSizer(wxHORIZONTAL); m_midiOut = new wxChoice(cd, wxID_ANY); m_midiOut->Append(wxT("Off")); m_midiOut->Append(wxT("Out A")); m_midiOut->Append(wxT("Out B")); m_midiOut->SetSelection(0);
       m_midiCh = new wxSpinCtrl(cd, wxID_ANY, wxT("1"), wxDefaultPosition, wxSize(80, -1), wxSP_ARROW_KEYS, 1, 16, 1); h->Add(m_midiOut, 0, wxRIGHT, 8); h->Add(caps(cd, wxT("CH")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6); h->Add(m_midiCh); g->Add(h); }
     b->Add(g, 0);
     pg->GetSizer()->Add(cd, 0, wxEXPAND | wxALL, 8); }
   m_book->SetMinSize(wxSize(900, 560));
   v->Add(m_book, 0, wxEXPAND);
   SetSizer(v);
   Theme::apply(this);

   // ---- behaviour ----
   m_set->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { load(); });
   m_copy->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) {
      int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return;
      Disk440::Sound &s = m_owner->soundParams(p); s.b = s.a; m_owner->markEdited(); load(); });
   m_remove->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_owner->clearPad(); });
   m_revert->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_owner->revertDisk(); });
   m_name->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent &) { int p = m_owner->selectedPad(); if(m_owner->hasSound(p)) m_owner->setPadName(p, std::string(m_name->GetValue().mb_str())); });
   m_name->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent &e) { int p = m_owner->selectedPad(); if(!m_loading && m_owner->hasSound(p) && m_name->GetValue() != wxString::FromUTF8(m_owner->soundParams(p).name.c_str())) m_owner->setPadName(p, std::string(m_name->GetValue().mb_str())); e.Skip(); });

   auto spinWrite = [this](wxSpinCtrl *s, std::function<void(Disk440::Sound &, int)> fn) {
      auto h = [this, s, fn](wxCommandEvent &) { if(m_loading) return; int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return; fn(m_owner->soundParams(p), s->GetValue()); changed(); };
      s->Bind(wxEVT_SPINCTRL, h); s->Bind(wxEVT_TEXT, h); };
   spinWrite(m_root, [this](Disk440::Sound &s, int v) { s.rootKey = (uint8_t)v; m_rootName->SetLabel(keyName(v)); });
   spinWrite(m_high, [this](Disk440::Sound &s, int v) { s.highKey = (uint8_t)v; m_highName->SetLabel(keyName(v)); });
   spinWrite(m_playStart, [this](Disk440::Sound &, int v) { setField(0, (uint32_t)v); });
   spinWrite(m_playEnd, [this](Disk440::Sound &, int v) { setField(1, (uint32_t)v); });
   spinWrite(m_loopStart, [this](Disk440::Sound &, int v) { setField(2, (uint32_t)v); });
   spinWrite(m_loopEnd, [this](Disk440::Sound &, int v) { setField(3, (uint32_t)v); });
   auto loopBits = [this]() {
      if(m_loading) return; int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return;
      int t = (m_loopOn->GetValue() ? 0x80 : 0) | (m_loopBi->GetValue() ? 0x40 : 0) | (m_loopBack->GetValue() ? 0x20 : 0) | (m_loopRel->GetValue() ? 0x10 : 0);
      writeByte(18, t); changed(); };
   for(ThemedToggleButton *c : { m_loopOn, m_loopBi, m_loopBack, m_loopRel }) c->Bind(wxEVT_TOGGLEBUTTON, [loopBits](wxCommandEvent &) { loopBits(); });
   m_bendGate->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) { if(m_loading) return; int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return; writeByte(52, m_bendGate->GetValue() ? 1 : 0); changed(); });
   m_voice->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { if(m_loading) return; int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return; int k = m_voice->GetSelection(); writeByte(20, k ? (1 << (k - 1)) : 0); changed(); });
   auto midiOut = [this]() {
      if(m_loading) return; int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return; int o = m_midiOut->GetSelection();
      m_owner->soundParams(p).midiChan = o == 0 ? 0xFF : (uint8_t)((o == 2 ? 0x10 : 0) | ((m_midiCh->GetValue() - 1) & 0x0F)); changed(); };
   m_midiOut->Bind(wxEVT_CHOICE, [midiOut](wxCommandEvent &) { midiOut(); });
   m_midiCh->Bind(wxEVT_SPINCTRL, [midiOut](wxCommandEvent &) { midiOut(); });
   for(size_t i = 0; i < m_cells.size(); i++)
   {
      Cell &c = m_cells[i];
      auto write = [this, i]() {
         Cell &cc = m_cells[i]; int v = cc.sl->GetValue(); cc.val->SetLabel(wxString::Format(wxT("%d"), v));
         if(m_loading) return; int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return;
         if(cc.kind == 2) v = (v & 0x7F) | ((cc.gate && cc.gate->GetValue()) ? 0x80 : 0);
         writeByte(cc.off, v); changed(); };
      c.sl->Bind(wxEVT_SCROLL_THUMBTRACK, [write](wxScrollEvent &) { write(); });
      c.sl->Bind(wxEVT_SCROLL_CHANGED, [write](wxScrollEvent &) { write(); });
      if(c.gate) c.gate->Bind(wxEVT_TOGGLEBUTTON, [write](wxCommandEvent &) { write(); });
   }
   enableAll(false);
}

void KitBuilder440::enableAll(bool on)
{
   for(wxWindow *w : std::vector<wxWindow *>{ m_set, m_name, m_root, m_high, m_loopStart, m_loopEnd, m_playStart, m_playEnd, m_midiCh, m_loopOn, m_loopBi, m_loopBack, m_loopRel, m_bendGate, m_voice, m_midiOut, m_copy, m_remove }) w->Enable(on);
   for(Cell &c : m_cells) { c.sl->Enable(on); if(c.gate) c.gate->Enable(on); }
}

// a byte of the current set(s)
void KitBuilder440::writeByte(int off, int v)
{
   int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return;
   Disk440::Sound &s = m_owner->soundParams(p); uint8_t b = (uint8_t)(v & 0xFF);
   if(setSel() == 0 || setSel() == 2) s.a.raw[off] = b;
   if(setSel() == 1 || setSel() == 2) s.b.raw[off] = b;
}

// start / end / loop points, kept relative to the sound's first word (the disk model holds them absolute: begin is subtracted)
void KitBuilder440::setField(int field, uint32_t v)
{
   int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return;
   Disk440::Sound &s = m_owner->soundParams(p);
   uint32_t base = s.begin;
   for(int k = 0; k < 2; k++)
   {
      if(!(setSel() == k || setSel() == 2)) continue;
      Disk440::Sub &u = k ? s.b : s.a; uint32_t abs = base + v;
      if(field == 0) u.start = abs; else if(field == 1) u.end = abs; else if(field == 2) u.loopStart = abs; else u.loopEnd = abs;
      Disk440::syncAddresses(u, 0);                              // the fields are already absolute addresses in the disk model; relative (begin 0) in a new kit
      u.raw[0] = u.raw[0];
   }
}

uint32_t KitBuilder440::getField(int field) const
{
   int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return 0;
   Disk440::Sound &s = m_owner->soundParams(p); const Disk440::Sub &u = (setSel() == 1) ? s.b : s.a;
   uint32_t v = field == 0 ? u.start : field == 1 ? u.end : field == 2 ? u.loopStart : u.loopEnd;
   return v >= s.begin ? v - s.begin : 0;
}

void KitBuilder440::changed(void)
{
   int p = m_owner->selectedPad(); if(!m_owner->hasSound(p)) return;
   Disk440::Sound &s = m_owner->soundParams(p);
   Disk440::recomputeVelList(s.a); Disk440::recomputeVelList(s.b);
   m_noReload = true; m_owner->markEdited(); m_noReload = false;     // do not rewrite the boxes the user is typing in
}

// show the selected pad's settings
void KitBuilder440::load(void)
{
   int p = m_owner->selectedPad();
   bool has = m_owner->hasSound(p);
   m_title->SetLabel(has ? wxString::Format(wxT("PAD %d   %s"), p, wxString::FromUTF8(m_owner->soundParams(p).name.c_str()).Upper()) : wxString(wxT("NO PAD SELECTED")));
   m_hint->SetLabel(has ? wxString::Format(wxT("%.2f KW   %.3f kHz"), m_owner->padWords(p) / 1024.0, m_owner->padHz(p) / 1000.0) : wxString(wxT("Click a pad that holds a sound.")));
   m_revert->Show(m_owner->diskMode() && m_owner->isDirty());
   if(m_book->IsShown() != has) { m_book->Show(has); Layout(); m_owner->relayout(); }
   if(!has) { enableAll(false); return; }
   m_loading = true; enableAll(true);
   Disk440::Sound &s = m_owner->soundParams(p); const Disk440::Sub &u = (setSel() == 1) ? s.b : s.a; const uint8_t *r = u.raw;
   m_name->SetValue(wxString::FromUTF8(s.name.c_str()));
   m_root->SetValue(s.rootKey); m_rootName->SetLabel(keyName(s.rootKey)); m_high->SetValue(s.highKey); m_highName->SetLabel(keyName(s.highKey));
   int len = m_owner->padWords(p); if(len < 1) len = 1;
   for(wxSpinCtrl *c : { m_playStart, m_playEnd, m_loopStart, m_loopEnd }) c->SetRange(0, len - 1);
   m_playStart->SetValue(std::min<uint32_t>(getField(0), len - 1)); m_playEnd->SetValue(std::min<uint32_t>(getField(1), len - 1));
   m_loopStart->SetValue(std::min<uint32_t>(getField(2), len - 1)); m_loopEnd->SetValue(std::min<uint32_t>(getField(3), len - 1));
   m_loopOn->SetValue((r[18] & 0x80) != 0); m_loopBi->SetValue((r[18] & 0x40) != 0); m_loopBack->SetValue((r[18] & 0x20) != 0); m_loopRel->SetValue((r[18] & 0x10) != 0);
   m_bendGate->SetValue(r[52] != 0);
   int v = r[20], k = 0; for(int i = 0; i < 8; i++) if(v == (1 << i)) k = i + 1; m_voice->SetSelection(k);
   if(s.midiChan & 0x80) { m_midiOut->SetSelection(0); m_midiCh->SetValue(1); } else { m_midiOut->SetSelection((s.midiChan & 0x10) ? 2 : 1); m_midiCh->SetValue((s.midiChan & 0x0F) + 1); }
   for(Cell &c : m_cells)
   {
      uint8_t b = r[c.off]; int val = c.kind == 2 ? (b & 0x7F) : c.kind == 1 ? (int)(int8_t)b : (int)b;
      c.sl->SetValue(std::max(c.lo, std::min(c.hi, val))); c.val->SetLabel(wxString::Format(wxT("%d"), val));
      if(c.gate) c.gate->SetValue((b & 0x80) != 0);
   }
   m_loading = false;
}

void KitBuilder440::refresh(void)
{
   if(m_editor) m_editor->refresh();
   if(!m_loading && !m_noReload) load();
   Layout();
}
