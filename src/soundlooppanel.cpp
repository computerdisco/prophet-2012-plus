#include "types.h"


#include <wx/wx.h>
#include <wx/string.h>
#include <wx/file.h>
#include <wx/spinctrl.h>
#include <wx/notebook.h>
#include <wx/tglbtn.h>
#include <wx/sound.h>

extern "C" 
{
   #include "types.h"
   #include "wavegenconfig.h"
   #include "synthengine.h"
   #include "dco.h"
   #include "dadsr.h"
};

#include "GUILayout.h"
#include "main.h"
#include "stopwatch.h"
#include "proph2000.h"
#include "soundparam.h"
#include <list>
#include <memory>
#include <algorithm>
#include <cmath>
#include <map>
using namespace std;
#include "clickarea.h"
#include "keyboard.h"
#include "soundkeyboard.h"
#include "wavedisp.h"
#include "wave.h"
#include "soundcopydlg.h"
#include "loadsample.h"
#include "audio.h"
#include "wavegen.h"
#include "soundsamplepanel.h"
#include "soundsynthpanel.h"
#include "soundlooppanel.h"
#include "ui.h"
#include "themedwidgets.h"

#define ZERO_CROSSING_RANGE_DELTA 10
#define MOVE_POINTS_BIG_STEPS_TICKS 2000



SoundLoopPanelImpl::SoundLoopPanelImpl(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, uint8_t sound_u8, MySoundParam *panel) :
   SoundLoopPanel(parent),
   m_topframe(topframe), m_proph(proph), m_sound_u8(sound_u8), m_old_start_point(0), m_old_end_point(0),
   m_old_sustainloop_start(0), m_old_sustainloop_end(0),
   m_old_releaseloop_start(0), m_old_releaseloop_end(0),
   m_panel(panel), m_update_loop_params_active(true), m_update_gui_inhibit(false)
{
   // tidy the nudge keys (<< < > >>): identical size and even spacing in every address group
   if(wxSizer *grid = m_panel811->GetSizer())
   {
      const wxSizerItemList &cells = grid->GetChildren();
      for(wxSizerItemList::compatibility_iterator c = cells.GetFirst(); c; c = c->GetNext())
         if(ThemedButton *tb = dynamic_cast<ThemedButton*>(c->GetData()->GetWindow()))
         {
            wxString l = tb->GetLabel();
            if(l == wxT("<") || l == wxT("<<") || l == wxT(">") || l == wxT(">>"))
            {
               tb->SetMinSize(wxSize(32, 26));
               c->GetData()->SetFlag(wxALL | wxALIGN_CENTER_VERTICAL);
               c->GetData()->SetBorder(2);
            }
         }
      grid->Layout();
   }

   activateSound(0);
   
#ifdef __WXMAC__ // 130205
   m_wave_selection->SetMinSize(wxSize(125, -1));
   m_velocity_start_point->SetMinSize(wxSize(255, -1));
   m_tune_table->ToggleWindowStyle(wxBORDER_SUNKEN);
   m_velocity_start_point->ToggleWindowStyle(wxBORDER_SUNKEN);
#endif
   
   m_wave_disp->setSampleData(m_proph->getSampleData(m_sound_u8));

   m_wave_selection->AppendString(wxT("whole sample"));
   m_wave_selection->AppendString(wxT("sustain loop"));
   m_wave_selection->AppendString(wxT("release loop"));
   m_wave_selection->SetSelection(0);
   m_wave_disp->setHighlightType(WaveDisp::WAVEDISP_SAMPLERANGE);

   // dragging a flag in the wave display edits the same fields as the spin boxes
   m_wave_disp->setMarkerHandler([this](int which, uint32_t v) {
      wxSpinCtrl *c = NULL;
      switch(which)
      {
         case WaveDisp::M_START: c = m_start_point; break;
         case WaveDisp::M_END: c = m_end_point; break;
         case WaveDisp::M_SUS_START: c = m_sustainloop_start; break;
         case WaveDisp::M_SUS_END: c = m_sustainloop_end; break;
         case WaveDisp::M_REL_START: c = m_releaseloop_start; break;
         case WaveDisp::M_REL_END: c = m_releaseloop_end; break;
      }
      if(!c || (uint32_t)c->GetValue() == v) return;
      c->SetValue((int)v);
      wxSpinEvent ev(wxEVT_SPINCTRL, c->GetId());
      switch(which)
      {
         case WaveDisp::M_START: OnStartPoint(ev); break;
         case WaveDisp::M_END: OnEndPoint(ev); break;
         case WaveDisp::M_SUS_START: OnSustainLoopStart(ev); break;
         case WaveDisp::M_SUS_END: OnSustainLoopEnd(ev); break;
         case WaveDisp::M_REL_START: OnReleaseLoopStart(ev); break;
         case WaveDisp::M_REL_END: OnReleaseLoopEnd(ev); break;
      }
   });

   m_wave_disp->onFindLoop = [this]() { findLoop(); };

   updateGUI();

   buildCards();
}


// The generated layout is a fixed 970-pixel arrangement. This regroups the same controls into cards on the shared UI kit:
// the waveform across the top, then Sample area / Sustain loop / Release loop, and playback.
void SoundLoopPanelImpl::buildCards(void)
{
   Ui::CardGrid *grid = new Ui::CardGrid(this, 330, 3);
   wxSizer *old = GetSizer();

   auto rowFor = [](Ui::Card *card, wxStaticText *lab, const wxString &text, wxSpinCtrl *spin, wxButton *b[4], int labW) {
      lab->Reparent(card); lab->SetLabel(text); lab->SetMinSize(wxSize(labW, -1));
      spin->Reparent(card); spin->SetMinSize(wxSize(116, 30));
      wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL);
      r->Add(lab, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, Ui::S2);
      r->Add(spin, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, Ui::S2);
      for(int i = 0; i < 4; i++) { b[i]->Reparent(card); b[i]->SetMinSize(wxSize(28, 28)); r->Add(b[i], 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 3); }
      card->body()->Add(r, 0, wxBOTTOM, Ui::S2);
   };
   auto readout = [](Ui::Card *card, wxStaticText *lab, const wxString &text, wxWindow *w, int labW = 92) {
      lab->Reparent(card); lab->SetLabel(text); lab->SetMinSize(wxSize(labW, -1));
      w->Reparent(card);
      if(w->GetMinSize().GetWidth() < 116 && (dynamic_cast<wxTextCtrl*>(w) || dynamic_cast<wxOwnerDrawnComboBox*>(w))) w->SetMinSize(wxSize(116, 30));   // value boxes line up with the address boxes
      wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL);
      r->Add(lab, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, Ui::S2);
      r->Add(w, 0, wxALIGN_CENTER_VERTICAL);
      card->body()->Add(r, 0, wxBOTTOM, Ui::S2);
   };
   auto check = [](Ui::Card *card, wxCheckBox *cb, const wxString &text) {
      cb->Reparent(card); cb->SetLabel(text);
      card->body()->Add(cb, 0, wxBOTTOM, Ui::S2);
   };

   // ---- the waveform, full width
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Waveform"), false, true, Theme::ACCENT_TEAL);
      m_wavedisp_panel->Reparent(card);
      m_wavedisp_panel->SetMaxSize(wxDefaultSize);
      m_wavedisp_panel->SetMinSize(wxSize(300, 205));
      m_wave_disp->SetMinSize(wxSize(300, 190));
      card->body()->Add(m_wavedisp_panel, 1, wxEXPAND);
      card->finish(); grid->add(card, Ui::CardGrid::FULL);
   }
   // ---- column 0: the sample's own range, and how it plays
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Sample area"), false, true, Theme::ACCENT_TEAL);
      wxButton *s[4] = { m_button23, m_button33, m_button43, m_button53 }, *e[4] = { m_button221, m_button321, m_button421, m_button521 };
      rowFor(card, m_staticText6022, wxT("Start address"), m_start_point, s, 92);
      rowFor(card, m_staticText60211, wxT("End address"), m_end_point, e, 92);
      readout(card, m_staticText6151, wxT("Sample size"), m_sample_words_txt);
      readout(card, m_staticText1192, wxT("Sample rate"), m_sample_rate);
      card->finish(); grid->add(card, 0);
   }
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Playback"), false, true, Theme::ACCENT_TEAL);
      m_play_button->Reparent(card); m_play_button->SetMinSize(wxSize(150, 32));
      card->body()->Add(m_play_button, 0, wxBOTTOM, Ui::S3);
      readout(card, m_staticText280, wxT("Play mode"), m_wave_selection);
      readout(card, m_staticText6221, wxT("Velocity start"), m_velocity_start_point);
      readout(card, m_staticText6241, wxT("Tune"), m_tune_table);
      m_staticText1194->Hide();
      card->finish(); grid->add(card, 0);
   }
   // ---- column 1: the sustain loop
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Sustain loop"), false, true, Theme::ACCENT_TEAL);
      check(card, m_sust_loop_ena, wxT("Sustain loop on"));
      wxButton *s[4] = { m_button212, m_button313, m_button413, m_button513 }, *e[4] = { m_button21111, m_button3121, m_button4121, m_button5121 };
      rowFor(card, m_staticText6032, wxT("Start"), m_sustainloop_start, s, 50);
      rowFor(card, m_staticText60311, wxT("End"), m_sustainloop_end, e, 50);
      card->finish(); grid->add(card, 1);
   }
   // ---- column 1: editing the audio itself
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Edit sample"), false, true, Theme::ACCENT_TEAL);
      wxStaticText *hint = new wxStaticText(card, wxID_ANY, wxT("Changes the sample itself. Undo brings it back."));
      hint->SetForegroundColour(Theme::mutedText());
      card->body()->Add(hint, 0, wxBOTTOM, Ui::S2);
      wxGridSizer *r = new wxGridSizer(0, 2, 8, 8);          // two across: always fits the card
      struct Btn { const wxChar *name; int op; const wxChar *tip; };
      static const Btn btns[] = {
         { wxT("Reverse"), 0, wxT("Plays the sample backwards. The start, end and loop points are mirrored with it.") },
         { wxT("Trim"), 5, wxT("Cuts the sample down to the Start and End flags and frees the memory. With the flags at the ends it trims the silence instead.") },
         { wxT("Normalise"), 1, wxT("Makes the loudest point as loud as the Prophet can store, so the sample uses its full 12 bits.") },
         { wxT("Gain..."), 2, wxT("Makes the sample louder or quieter by a number of dB.") },
         { wxT("EQ..."), 4, wxT("Shape the tone: low cut, shelves, two peaking bands, high cut. Hear it first, then apply.") },
         { wxT("Blend..."), 3, wxT("Combines this sample with another into a new sound: mix, crossfade or join.") },
         { wxT("Record..."), 6, wxT("Record from your audio interface straight into a sample slot.") } };
      for(const Btn &bt : btns)
      {
         ThemedButton *b = new ThemedButton(card, wxID_ANY, bt.name, wxDefaultPosition, wxSize(110, 30));
         b->SetToolTip(bt.tip);
         int op = bt.op;
         b->Bind(wxEVT_BUTTON, [this, op](wxCommandEvent &) { if(op == 3) m_topframe->openBlend(); else if(op == 4) m_topframe->openEq(); else if(op == 6) m_topframe->openRecord(); else editSample(op); });
         r->Add(b, 1, wxEXPAND);
      }
      card->body()->Add(r, 0, wxEXPAND | wxBOTTOM, Ui::S2);
      card->finish(); grid->add(card, 1);
   }
   // ---- column 2: the release loop
   {
      Ui::Card *card = new Ui::Card(grid, wxT("Release loop"), false, true, Theme::ACCENT_TEAL);
      check(card, m_release_loop_ena, wxT("Release loop on"));
      check(card, m_forward_loop_ena, wxT("Back and forth"));
      check(card, m_reverse_ena, wxT("Reverse"));
      wxButton *s[4] = { m_button2113, m_button3112, m_button4112, m_button5112 }, *e[4] = { m_button21121, m_button31111, m_button41111, m_button51111 };
      rowFor(card, m_staticText6042, wxT("Start"), m_releaseloop_start, s, 50);
      rowFor(card, m_staticText60411, wxT("End"), m_releaseloop_end, e, 50);
      card->finish(); grid->add(card, 2);
   }
   m_panel811->Hide(); m_panel155->Hide();
   wxBoxSizer *root = new wxBoxSizer(wxVERTICAL);
   root->Add(grid, 1, wxEXPAND);
   SetSizer(root, true);
   (void)old;
   Layout();
   // the numbers read like the Studio 440's display: lit dot-matrix (click one to type)
   for(wxWindow *w : std::vector<wxWindow *>{ m_start_point, m_end_point, m_sustainloop_start, m_sustainloop_end, m_releaseloop_start, m_releaseloop_end, m_sample_words_txt, m_sample_rate })
      Theme::oled(w);
}

// reverse / normalise / gain: edits the audio of this sound (and its stereo partner) as one undoable step
void SoundLoopPanelImpl::editSample(int op)
{
   struct Pts { uint32_t v[6]; };
   std::vector<uint8_t> slots; slots.push_back(m_sound_u8);
   if(m_proph->getStereoMode()) slots.push_back((uint8_t)(m_sound_u8 < 8 ? m_sound_u8 + 8 : m_sound_u8 - 8));
   if(!m_proph->getSampleWords(m_sound_u8)) { wxMessageBox(wxT("This sound has no sample yet. Import one first."), wxT("Edit sample"), wxOK | wxICON_INFORMATION, this); return; }
   double gain = 1.0;
   if(op == 1 || op == 2)
   {
      int peak = 0;
      for(uint8_t s : slots) { uint16_t *p = m_proph->getSampleData(s); for(uint32_t i = 0, n = m_proph->getSampleWords(s); i < n; i++) peak = std::max(peak, std::abs((int)p[i] - 2048)); }
      if(op == 1)
      {
         if(peak < 4) { wxMessageBox(wxT("This sample is silent, so there is nothing to normalise."), wxT("Normalise"), wxOK | wxICON_INFORMATION, this); return; }
         gain = 2046.0 / peak;
         if(gain < 1.005 && gain > 0.995) { wxMessageBox(wxT("This sample is already as loud as it can be."), wxT("Normalise"), wxOK | wxICON_INFORMATION, this); return; }
      }
      else
      {
         wxString s = wxGetTextFromUser(wxString::Format(wxT("Change the level by how many dB? (for example 3 or -6)\nPeak now: %.1f dB below full scale. Anything over full scale is clipped."),
                                                       peak > 0 ? -20.0 * log10(peak / 2047.0) : 0.0), wxT("Gain"), wxT("3"), this);
         double db; if(s.empty() || !s.ToDouble(&db) || db == 0) return;
         gain = pow(10.0, db / 20.0);
      }
   }
   struct Cut { uint32_t a, b; };
   std::vector<Cut> cuts;
   if(op == 5)
   {
      for(uint8_t sl : slots)
      {
         uint32_t W = m_proph->getSampleWords(sl), a = m_proph->getStartPoint(sl), b = std::min(W, m_proph->getEndPoint(sl));
         if(a == 0 && b >= W)                                                    // the flags are at the ends: trim the silence instead
         {
            uint16_t *p = m_proph->getSampleData(sl); const int thr = 6;           // about -50 dB
            uint32_t lo = 0, hi = W;
            while(lo < W && std::abs((int)p[lo] - 2048) <= thr) lo++;
            while(hi > lo && std::abs((int)p[hi - 1] - 2048) <= thr) hi--;
            uint32_t margin = 64;
            a = lo > margin ? lo - margin : 0; b = std::min(W, hi + margin);
         }
         cuts.push_back({ a, b });
      }
      bool nothing = true; for(size_t i = 0; i < slots.size(); i++) if(cuts[i].b > cuts[i].a + 1 && cuts[i].b - cuts[i].a < m_proph->getSampleWords(slots[i])) nothing = false;
      if(nothing) { wxMessageBox(wxT("There is nothing to trim. Move the START and END flags in to the part you want to keep, then press Trim."), wxT("Trim"), wxOK | wxICON_INFORMATION, this); return; }
   }
   auto grab = [this, slots](std::vector<Proph2000::SampleBackup> &b, std::vector<Pts> &pt)
   {
      b.clear(); pt.clear();
      for(uint8_t s : slots)
      {
         b.push_back(m_proph->backupSample(s));
         Pts p = { { m_proph->getStartPoint(s), m_proph->getEndPoint(s), m_proph->getSustainLoopStart(s), m_proph->getSustainLoopEnd(s), m_proph->getReleaseLoopStart(s), m_proph->getReleaseLoopEnd(s) } };
         pt.push_back(p);
      }
   };
   std::vector<Proph2000::SampleBackup> before, after; std::vector<Pts> ptBefore, ptAfter;
   grab(before, ptBefore);
   auto B = std::make_shared<std::vector<Proph2000::SampleBackup>>(before), A = std::make_shared<std::vector<Proph2000::SampleBackup>>();
   auto PB = std::make_shared<std::vector<Pts>>(ptBefore), PA = std::make_shared<std::vector<Pts>>();
   Proph2000 *pr = m_proph; SoundLoopPanelImpl *self = this; uint8_t cur = m_sound_u8;
   auto apply = [pr, self, slots, cur](const std::vector<Proph2000::SampleBackup> &b, const std::vector<Pts> &pt)
   {
      for(size_t i = 0; i < slots.size(); i++)
      {
         pr->restoreSample(slots[i], b[i]);
         pr->setStartPoint(slots[i], pt[i].v[0]); pr->setEndPoint(slots[i], pt[i].v[1]);
         pr->setSustainLoopStart(slots[i], pt[i].v[2]); pr->setSustainLoopEnd(slots[i], pt[i].v[3]);
         pr->setReleaseLoopStart(slots[i], pt[i].v[4]); pr->setReleaseLoopEnd(slots[i], pt[i].v[5]);
      }
      self->activateSound(cur);
      self->Refresh();
   };
   m_topframe->beginUndoStep([apply, B, PB]() { apply(*B, *PB); }, [apply, A, PA]() { apply(*A, *PA); });   // before the edit: the next change becomes this step
   for(uint8_t s : slots)
   {
      uint16_t *p = m_proph->getSampleData(s); uint32_t W = m_proph->getSampleWords(s);
      if(op == 5)
      {
         size_t k = std::find(slots.begin(), slots.end(), s) - slots.begin();
         uint32_t a = cuts[k].a, b = cuts[k].b;
         if(b <= a + 1 || b - a >= W) continue;
         uint32_t ss = m_proph->getSustainLoopStart(s), se = m_proph->getSustainLoopEnd(s), rs = m_proph->getReleaseLoopStart(s), re = m_proph->getReleaseLoopEnd(s);
         uint8_t status = m_proph->m_sound_param_as[s].val_s.sample_status;
         unsigned hz = m_proph->getSampleRate(s) == Proph2000::SR_15625HZ ? 15625 : (m_proph->getSampleRate(s) == Proph2000::SR_31250HZ ? 31250 : 41667);
         std::vector<uint16_t> keep(p + a, p + b);
         uint32_t nw = b - a;
         m_proph->setSampleData(s, &keep[0], nw, hz);
         m_proph->m_sound_param_as[s].val_s.sample_status = status;             // loop switches stay as they were
         auto sh = [a, nw](uint32_t x) { return x > a ? std::min(x - a, nw - 1) : 0u; };
         m_proph->setSustainLoopStart(s, sh(ss)); m_proph->setSustainLoopEnd(s, std::max(sh(se), sh(ss) + 1 < nw ? sh(ss) + 1 : sh(se)));
         m_proph->setReleaseLoopStart(s, sh(rs)); m_proph->setReleaseLoopEnd(s, std::max(sh(re), sh(rs) + 1 < nw ? sh(rs) + 1 : sh(re)));
         continue;
      }
      if(op == 0)
      {
         std::reverse(p, p + W);
         uint32_t a = m_proph->getStartPoint(s), b = m_proph->getEndPoint(s), ss = m_proph->getSustainLoopStart(s), se = m_proph->getSustainLoopEnd(s), rs = m_proph->getReleaseLoopStart(s), re = m_proph->getReleaseLoopEnd(s);
         auto mir = [W](uint32_t x) { return x > W ? 0u : W - x; };
         m_proph->setStartPoint(s, mir(b)); m_proph->setEndPoint(s, mir(a));
         m_proph->setSustainLoopStart(s, mir(se)); m_proph->setSustainLoopEnd(s, mir(ss));
         m_proph->setReleaseLoopStart(s, mir(re)); m_proph->setReleaseLoopEnd(s, mir(rs));
      }
      else for(uint32_t i = 0; i < W; i++) { double v = 2048.0 + ((int)p[i] - 2048) * gain; p[i] = (uint16_t)std::max(0.0, std::min(4095.0, floor(v + 0.5))); }
   }
   grab(after, ptAfter);
   *A = after; *PA = ptAfter;
   if(m_proph->onParamsChanged) m_proph->onParamsChanged();   // registers the step even when only the audio changed
   activateSound(m_sound_u8);
   m_wave_disp->Refresh();
}

SoundLoopPanelImpl::~SoundLoopPanelImpl()
{
}


void SoundLoopPanelImpl::OnPlay(wxCommandEvent& event)
{
   m_panel->OnPlay(event);
}

wxToggleButton* SoundLoopPanelImpl::getPlayButton(void)
{
   return m_play_button;
}

void SoundLoopPanelImpl::activateSound(uint8_t sound_u8)
{
   m_sound_u8 = sound_u8;
   
   m_update_loop_params_active = false;

   m_wave_disp->setSampleData(m_proph->getSampleData(m_sound_u8));

#if 1
    m_end_point->SetRange(0, m_end_point->GetMax());
    m_sustainloop_end->SetRange(0, m_sustainloop_end->GetMax());
    m_releaseloop_end->SetRange(0, m_releaseloop_end->GetMax());
    m_start_point->SetRange(m_start_point->GetMin(), MAX_SAMPLE_BANK_WORDS_EXTENDED);
    m_end_point->SetRange(m_end_point->GetMin(), MAX_SAMPLE_BANK_WORDS_EXTENDED);
    m_sustainloop_start->SetRange(m_sustainloop_start->GetMin(), MAX_SAMPLE_BANK_WORDS_EXTENDED);
    m_sustainloop_end->SetRange(m_sustainloop_end->GetMin(), MAX_SAMPLE_BANK_WORDS_EXTENDED);
    m_releaseloop_start->SetRange(m_releaseloop_start->GetMin(), MAX_SAMPLE_BANK_WORDS_EXTENDED);
    m_releaseloop_end->SetRange(m_releaseloop_end->GetMin(),  MAX_SAMPLE_BANK_WORDS_EXTENDED);
#else
   m_end_point->SetMin(0);
   m_sustainloop_end->SetMin(0);
   m_releaseloop_end->SetMin(0);
   m_start_point->SetMax(MAX_SAMPLE_BANK_WORDS_EXTENDED);
   m_end_point->SetMax(MAX_SAMPLE_BANK_WORDS_EXTENDED);
   m_sustainloop_start->SetMax(MAX_SAMPLE_BANK_WORDS_EXTENDED);
   m_sustainloop_end->SetMax(MAX_SAMPLE_BANK_WORDS_EXTENDED);
   m_releaseloop_start->SetMax(MAX_SAMPLE_BANK_WORDS_EXTENDED);
   m_releaseloop_end->SetMax(MAX_SAMPLE_BANK_WORDS_EXTENDED);
#endif
   m_start_point->SetValue(m_proph->getStartPoint(m_sound_u8));
   m_end_point->SetValue(m_proph->getEndPoint(m_sound_u8));

   m_sustainloop_start->SetValue(m_proph->getSustainLoopStart(m_sound_u8));
   m_sustainloop_end->SetValue(m_proph->getSustainLoopEnd(m_sound_u8));

   m_releaseloop_start->SetValue(m_proph->getReleaseLoopStart(m_sound_u8));
   m_releaseloop_end->SetValue(m_proph->getReleaseLoopEnd(m_sound_u8));

#if 1
   m_end_point->SetRange(m_start_point->GetValue() + 1, m_end_point->GetMax());
   m_sustainloop_end->SetRange(m_sustainloop_start->GetValue() + 1, m_sustainloop_end->GetMax());
   m_releaseloop_end->SetRange(m_releaseloop_start->GetValue() + 1, m_releaseloop_end->GetMax());
#else
   m_end_point->SetMin(m_start_point->GetValue() + 1);
   m_sustainloop_end->SetMin(m_sustainloop_start->GetValue() + 1);
   m_releaseloop_end->SetMin(m_releaseloop_start->GetValue() + 1);
#endif
    
   updateWaveView();
   updateGUI();

   m_update_loop_params_active = true;
}

void SoundLoopPanelImpl::OnWaveGen(wxCommandEvent& event)
{
	m_panel->OnWaveGen(event);
}


void SoundLoopPanelImpl::OnImport(wxCommandEvent& event)
{
	m_panel->OnImport(event);
}


void SoundLoopPanelImpl::OnExport(wxCommandEvent& event)
{
	m_panel->OnExport(event);
}


void SoundLoopPanelImpl::OnPurge(wxCommandEvent& event)
{
	m_panel->OnPurge(event);
}

void SoundLoopPanelImpl::resetWaveViewZoom(void)
{
   m_wave_disp->resetZoom();
   m_wave_disp->render();
}

void SoundLoopPanelImpl::updateWaveView(void)
{
   m_start_point->SetValue(m_proph->getStartPoint(m_sound_u8));
   m_end_point->SetValue(m_proph->getEndPoint(m_sound_u8));

   m_sustainloop_start->SetValue(m_proph->getSustainLoopStart(m_sound_u8));
   m_sustainloop_end->SetValue(m_proph->getSustainLoopEnd(m_sound_u8));

   m_releaseloop_start->SetValue(m_proph->getReleaseLoopStart(m_sound_u8));
   m_releaseloop_end->SetValue(m_proph->getReleaseLoopEnd(m_sound_u8));

   m_wave_disp->setStartPoint(m_proph->getStartPoint(m_sound_u8));
   m_wave_disp->setEndPoint(m_proph->getEndPoint(m_sound_u8));
   m_wave_disp->setSampleWords(m_proph->getSampleWords(m_sound_u8));

   m_wave_disp->setSustainLoopStart(m_proph->getSustainLoopStart(m_sound_u8));
   m_wave_disp->setSustainLoopEnd(m_proph->getSustainLoopEnd(m_sound_u8));
   m_wave_disp->setDisplaySustainLoop(m_proph->sustainLoopEnabled(m_sound_u8));

   m_wave_disp->setReleaseLoopStart(m_proph->getReleaseLoopStart(m_sound_u8));
   m_wave_disp->setReleaseLoopEnd(m_proph->getReleaseLoopEnd(m_sound_u8));
   m_wave_disp->setDisplayReleaseLoop(m_proph->releaseLoopEnabled(m_sound_u8));

   m_wave_disp->Refresh(true);
}

void SoundLoopPanelImpl::OnWaveSelection(wxCommandEvent& event)
{
   m_panel->stopPlayback();
   switch(m_wave_selection->GetSelection())
   {
      case 0:
         m_wave_disp->setHighlightType(WaveDisp::WAVEDISP_SAMPLERANGE);
         break;
      case 1:
         m_wave_disp->setHighlightType(WaveDisp::WAVEDISP_SUSTAINLOOP);
         break;
      case 2:
         m_wave_disp->setHighlightType(WaveDisp::WAVEDISP_RELEASELOOP);
         break;
      default:
         break;
   }
}

void SoundLoopPanelImpl::updateGUI(void)
{
   wxString str;

   if(!m_update_gui_inhibit)
   {
      str.sprintf(wxT("%d"), m_proph->getSampleWords(m_sound_u8));
      m_sample_words_txt->SetValue(str);

#if 1
      m_start_point->SetRange(m_start_point->GetMin(), m_proph->getSampleWords(m_sound_u8));
      m_end_point->SetRange(m_end_point->GetMin(), m_proph->getSampleWords(m_sound_u8));
#else
      m_start_point->SetMax(m_proph->getSampleWords(m_sound_u8));
      m_end_point->SetMax(m_proph->getSampleWords(m_sound_u8));      
#endif
      
#if 0
      m_sustainloop_start->SetMax(m_proph->getSampleWords(m_sound_u8));
      m_sustainloop_end->SetMax(m_proph->getSampleWords(m_sound_u8));

      m_releaseloop_start->SetMax(m_proph->getSampleWords(m_sound_u8));
      m_releaseloop_end->SetMax(m_proph->getSampleWords(m_sound_u8));
#endif
      if(m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status & 0x01)
      {
         m_sust_loop_ena->SetValue(true);
         m_forward_loop_ena->Disable();
         m_forward_loop_ena->SetValue(false);
      }
      else
      {
         m_sust_loop_ena->SetValue(false);
         m_forward_loop_ena->Enable();
      }
      if(m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status & 0x02)
      {
         m_release_loop_ena->SetValue(true);
      }
      else
      {
         m_release_loop_ena->SetValue(false);
      }
      if(m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status & 0x04)
      {
         m_forward_loop_ena->SetValue(true);
         m_sust_loop_ena->Disable();
         m_sust_loop_ena->SetValue(false);
      }
      else
      {
         m_forward_loop_ena->SetValue(false);
         m_sust_loop_ena->Enable();
      }
      if(m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status & 0x08)
      {
         m_reverse_ena->SetValue(true);
      }
      else
      {
         m_reverse_ena->SetValue(false);
      }

      m_velocity_start_point->SetValue((int16_t)m_proph->m_sound_param_as[m_sound_u8].val_s.velocity_start_point - 0x80);

      m_tune_table->SetValue(m_proph->m_sound_param_as[m_sound_u8].val_s.tune_table);

      switch(m_proph->m_sound_param_as[m_sound_u8].val_s.sample_rate)
      {
         case 0:
            m_sample_rate->SetValue(wxT("31.250kHz"));
            break;
         case 1:
            m_sample_rate->SetValue(wxT("41.667kHz"));
            break;
         case 0xff:
            m_sample_rate->SetValue(wxT("15.625kHz"));
            break;
         default:
            m_sample_rate->SetValue(wxT("invalid"));
            break;
      }
   }
}


void SoundLoopPanelImpl::OnSustLoopChange(wxCommandEvent& event)
{
   if(m_sust_loop_ena->GetValue())
   {
      m_forward_loop_ena->SetValue(false);
      m_forward_loop_ena->Disable();
   }
   else
   {
      m_forward_loop_ena->Enable();
   }
   OnCheckboxChange(event);
   m_wave_disp->setDisplaySustainLoop(m_proph->sustainLoopEnabled(m_sound_u8));
   m_wave_disp->setDisplayReleaseLoop(m_proph->releaseLoopEnabled(m_sound_u8));
}

void SoundLoopPanelImpl::OnForwardLoopChange(wxCommandEvent& event)
{
   if(m_forward_loop_ena->GetValue())
   {
      m_sust_loop_ena->SetValue(false);
      m_sust_loop_ena->Disable();
   }
   else
   {
      m_sust_loop_ena->Enable();
   }

   OnCheckboxChange(event);
   m_wave_disp->setDisplaySustainLoop(m_proph->sustainLoopEnabled(m_sound_u8));
   m_wave_disp->setDisplayReleaseLoop(m_proph->releaseLoopEnabled(m_sound_u8));
}


void SoundLoopPanelImpl::OnCheckboxChange(wxCommandEvent& event)
{
   if(m_sust_loop_ena->GetValue())
   {
      m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status |= 0x01;
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.sample_status |= 0x01;
         }
         else
         {
            m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.sample_status |= 0x01;
         }
      }
   }
   else
   {
      m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status &= ~0x01;
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.sample_status &= ~0x01;
         }
         else
         {
            m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.sample_status &= ~0x01;
         }
      }
   }
   if(m_release_loop_ena->GetValue())
   {
      m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status |= 0x02;
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.sample_status |= 0x02;
         }
         else
         {
            m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.sample_status |= 0x02;
         }
      }
   }
   else
   {
      m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status &= ~0x02;
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.sample_status &= ~0x02;
         }
         else
         {
            m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.sample_status &= ~0x02;
         }
      }
   }
   if(m_forward_loop_ena->GetValue())
   {
      m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status |= 0x04;
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.sample_status |= 0x04;
         }
         else
         {
            m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.sample_status |= 0x04;
         }
      }
   }
   else
   {
      m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status &= ~0x04;
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.sample_status &= ~0x04;
         }
         else
         {
            m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.sample_status &= ~0x04;
         }
      }
   }
   if(m_reverse_ena->GetValue())
   {
      m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status |= 0x08;
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.sample_status |= 0x08;
         }
         else
         {
            m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.sample_status |= 0x08;
         }
      }
   }
   else
   {
      m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status &= ~0x08;
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.sample_status &= ~0x08;
         }
         else
         {
            m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.sample_status &= ~0x08;
         }
      }
   }

   m_proph->updateParamBytesFromStruct();
   updateGUI();
   if(m_topframe->getOnlineUpdateActive())
   {
      if(m_proph->transferSoundParam2Proph(m_sound_u8))
      {
         m_topframe->transferStarted();
      }
   }

   if(m_panel->getAsyncPlayActiveFlag())
   {
      m_panel->startPlayback();
   }
}


void SoundLoopPanelImpl::OnSliderChange(wxScrollEvent &event)
{
//   uint16_t t;
   m_proph->m_sound_param_as[m_sound_u8].val_s.tune_table = m_tune_table->GetValue();
   m_proph->m_sound_param_as[m_sound_u8].val_s.velocity_start_point = m_velocity_start_point->GetValue() + 0x80;

   if(m_proph->getStereoMode())
   {
      if(m_sound_u8 < 8)
      {
         m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.tune_table = m_tune_table->GetValue();
         m_proph->m_sound_param_as[m_sound_u8 + 8].val_s.velocity_start_point = m_velocity_start_point->GetValue() + 0x80;
      }
      else
      {
         m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.tune_table = m_tune_table->GetValue();
         m_proph->m_sound_param_as[m_sound_u8 - 8].val_s.velocity_start_point = m_velocity_start_point->GetValue() + 0x80;
      }
   }

   m_proph->updateParamBytesFromStruct();
   updateGUI();
   if(m_topframe->getOnlineUpdateActive())
   {
      if(m_proph->transferSoundParam2Proph(m_sound_u8))
      {
         m_topframe->transferStarted();
      }
   }
}


void SoundLoopPanelImpl::OnLoad(wxCommandEvent& event)
{
	m_panel->OnLoad(event);
}


void SoundLoopPanelImpl::OnSave(wxCommandEvent& event)
{
	m_panel->OnSave(event);
}


void SoundLoopPanelImpl::updateLoopParameters(void)
{
   m_update_gui_inhibit = true;
   if(m_update_loop_params_active)
   {
#if 1
      for(int i = 0; i < 2; i++)
      {
         // check loop point constraints and correct if required
         if(m_end_point->GetValue() <= m_sustainloop_start->GetValue())
         {
            m_sustainloop_start->SetValue(m_end_point->GetValue() - 1);
         }
         if(m_end_point->GetValue() <= m_sustainloop_end->GetValue())
         {
            m_sustainloop_end->SetValue(m_end_point->GetValue() - 1);
         }
         if(m_sustainloop_end->GetValue() <= m_sustainloop_start->GetValue())
         {
            m_sustainloop_start->SetValue(m_sustainloop_end->GetValue() - 1);
         }

         if(m_end_point->GetValue() <= m_releaseloop_start->GetValue())
         {
            m_releaseloop_start->SetValue(m_end_point->GetValue() - 1);
         }
         if(m_end_point->GetValue() <= m_releaseloop_end->GetValue())
         {
            m_releaseloop_end->SetValue(m_end_point->GetValue() - 1);
         }
         if(m_releaseloop_end->GetValue() <= m_releaseloop_start->GetValue())
         {
            m_releaseloop_start->SetValue(m_releaseloop_end->GetValue() - 1);
         }

         if(m_sustainloop_start->GetValue() <= m_start_point->GetValue())
         {
            m_sustainloop_start->SetValue(m_start_point->GetValue() + 1);
         }
         if(m_releaseloop_start->GetValue() <= m_start_point->GetValue())
         {
            m_releaseloop_start->SetValue(m_start_point->GetValue() + 1);
         }
         if(m_releaseloop_end->GetValue() <= m_sustainloop_end->GetValue())
         {
            //m_releaseloop_end->SetValue(m_sustainloop_end->GetValue() + 1);
            m_sustainloop_end->SetValue(m_releaseloop_end->GetValue() - 1);
         }
      }
#endif


      m_wave_disp->setStartPoint(m_start_point->GetValue());
      m_proph->setStartPoint(m_sound_u8, m_start_point->GetValue());
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->setStartPoint(m_sound_u8 + 8, m_start_point->GetValue());
         }
         else
         {
            m_proph->setStartPoint(m_sound_u8 - 8, m_start_point->GetValue());
         }
      }

      m_wave_disp->setEndPoint(m_end_point->GetValue());
      m_proph->setEndPoint(m_sound_u8, m_end_point->GetValue());
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->setEndPoint(m_sound_u8 + 8, m_end_point->GetValue());
         }
         else
         {
            m_proph->setEndPoint(m_sound_u8 - 8, m_end_point->GetValue());
         }
      }

      m_wave_disp->setSustainLoopStart(m_sustainloop_start->GetValue());
      m_proph->setSustainLoopStart(m_sound_u8, m_sustainloop_start->GetValue());
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->setSustainLoopStart(m_sound_u8 + 8, m_sustainloop_start->GetValue());
         }
         else
         {
            m_proph->setSustainLoopStart(m_sound_u8 - 8, m_sustainloop_start->GetValue());
         }
      }
      m_wave_disp->setSustainLoopEnd(m_sustainloop_end->GetValue());
      m_proph->setSustainLoopEnd(m_sound_u8, m_sustainloop_end->GetValue());
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->setSustainLoopEnd(m_sound_u8 + 8, m_sustainloop_end->GetValue());
         }
         else
         {
            m_proph->setSustainLoopEnd(m_sound_u8 - 8, m_sustainloop_end->GetValue());
         }
      }

      m_wave_disp->setReleaseLoopStart(m_releaseloop_start->GetValue());
      m_proph->setReleaseLoopStart(m_sound_u8, m_releaseloop_start->GetValue());
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->setReleaseLoopStart(m_sound_u8 + 8, m_releaseloop_start->GetValue());
         }
         else
         {
            m_proph->setReleaseLoopStart(m_sound_u8 - 8, m_releaseloop_start->GetValue());
         }
      }
      m_wave_disp->setReleaseLoopEnd(m_releaseloop_end->GetValue());
      m_proph->setReleaseLoopEnd(m_sound_u8, m_releaseloop_end->GetValue());
      if(m_proph->getStereoMode())
      {
         if(m_sound_u8 < 8)
         {
            m_proph->setReleaseLoopEnd(m_sound_u8 + 8, m_releaseloop_end->GetValue());
         }
         else
         {
            m_proph->setReleaseLoopEnd(m_sound_u8 - 8, m_releaseloop_end->GetValue());
         }
      }

      m_wave_disp->Refresh(true);

      if(m_panel->getAsyncPlayActiveFlag())
      {
         m_panel->startPlayback();
      }

      if(m_topframe->getOnlineUpdateActive())
      {
         if(m_proph->transferSoundParam2Proph(m_sound_u8))
         {
            m_topframe->transferStarted();
         }
      }
   }
   m_update_gui_inhibit = false;
   updateGUI();
}

uint16_t SoundLoopPanelImpl::getWaveSelection(void) const
{
   return m_wave_selection->GetSelection();
}

void SoundLoopPanelImpl::OnStartPoint(wxSpinEvent &event)
{
   wxString str;
   if(m_update_loop_params_active)
   {
#if 1
      m_end_point->SetRange(m_start_point->GetValue() + 1, m_end_point->GetMax());
#else
      m_end_point->SetMin(m_start_point->GetValue() + 1);
#endif
   }

   if(m_old_start_point != m_start_point->GetValue())
   {
      if( (((int32_t)m_old_start_point - (int32_t)m_start_point->GetValue()) <= 10) && (((int32_t)m_old_start_point - (int32_t)m_start_point->GetValue()) >= -10))
      {
         uint32_t t = m_start_point->GetValue();
         uint16_t *p;
         p = m_proph->getSampleData(m_sound_u8);
         if(((int32_t)m_old_start_point - (int32_t)m_start_point->GetValue()) < 0)
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && ((int32_t)t < (m_end_point->GetValue() - 1)))
            {
               t++;
            }
         }
         else
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t > 0))
            {
               t--;
            }
         }

         m_start_point->SetValue(t);
      }

      if(m_start_point->GetValue() >= m_end_point->GetValue())
      {
         m_start_point->SetValue(m_end_point->GetValue() - 1);
      }

      //m_end_point->SetMin(m_start_point->GetValue() + 1);

      str.sprintf(wxT("%d"), m_end_point->GetValue() - m_start_point->GetValue());
      m_sample_words_txt->SetValue(str);

      updateLoopParameters();

      m_old_start_point = m_start_point->GetValue();
   }
}


void SoundLoopPanelImpl::OnEndPoint(wxSpinEvent &event)
{
   wxString str;

   if(m_update_loop_params_active)
   {
#if 1
      m_end_point->SetRange(m_start_point->GetValue() + 1, m_end_point->GetMax());
#else
      m_end_point->SetMin(m_start_point->GetValue() + 1);
#endif
   }

   if(m_sustainloop_end->GetMin() <= m_end_point->GetValue())
   {
#if 1
      m_sustainloop_end->SetRange(m_end_point->GetValue(), m_sustainloop_end->GetMax());
#else
      m_sustainloop_end->SetMin(m_end_point->GetValue());
#endif
   }

   if(m_old_end_point != m_end_point->GetValue())
   {
#if 0
      if( (((int32_t)m_old_end_point - (int32_t)m_end_point->GetValue()) <= 10) && (((int32_t)m_old_end_point - (int32_t)m_end_point->GetValue()) >= -10))
      {
         uint32_t t = m_end_point->GetValue() - 1;
         uint16_t *p;
         p = m_proph->getSampleData(m_sound_u8);

         if(((int32_t)m_old_end_point - (int32_t)m_end_point->GetValue()) < 0)
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t < (m_proph->getSampleWords(m_sound_u8) - 1)))
            {
               t++;
            }
         }
         else
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t > (m_start_point->GetValue() + 1)))
            {
               t--;
            }
         }

         m_end_point->SetValue(t);
      }
#endif

      if(m_end_point->GetValue() <= m_start_point->GetValue())
      {
         m_end_point->SetValue(m_start_point->GetValue() + 1);
      }

      //m_start_point->SetMax(m_end_point->GetValue() - 1);

      str.sprintf(wxT("%d"), m_end_point->GetValue() - m_start_point->GetValue());
      m_sample_words_txt->SetValue(str);

      updateLoopParameters();
         
      m_old_end_point = m_end_point->GetValue();
   }
}


void SoundLoopPanelImpl::OnSustainLoopStart(wxSpinEvent &event)
{
   wxString str;
   if(m_update_loop_params_active)
   {
#if 1
      m_sustainloop_end->SetRange(m_sustainloop_start->GetValue() + 1, m_sustainloop_end->GetMax());
#else
      m_sustainloop_end->SetMin(m_sustainloop_start->GetValue() + 1);
#endif
   }
   if(m_old_sustainloop_start != m_sustainloop_start->GetValue())
   {
#if 0
      if( (((int32_t)m_old_sustainloop_start - (int32_t)m_sustainloop_start->GetValue()) <= 10) && (((int32_t)m_old_sustainloop_start - (int32_t)m_sustainloop_start->GetValue()) >= -10))
      {
         uint32_t t = m_sustainloop_start->GetValue();
         uint16_t *p;
         p = m_proph->getSampleData(m_sound_u8);
         if(((int32_t)m_old_sustainloop_start - (int32_t)m_sustainloop_start->GetValue()) < 0)
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t < (m_sustainloop_end->GetValue() - 1)))
            {
               t++;
            }
         }
         else
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t > 0))
            {
               t--;
            }
         }

         m_sustainloop_start->SetValue(t);
      }
#endif
      if(m_sustainloop_start->GetValue() >= m_sustainloop_end->GetValue())
      {
         m_sustainloop_start->SetValue(m_sustainloop_end->GetValue() - 1);
      }

      updateLoopParameters();

      m_old_sustainloop_start = m_sustainloop_start->GetValue();
   }
}


void SoundLoopPanelImpl::OnMoveStartPointForward1(wxCommandEvent& event)
{
   moveStartPointForward();
}

void SoundLoopPanelImpl::OnMoveStartPointForward10(wxCommandEvent& event)
{
   m_start_point->SetValue(m_start_point->GetValue() + MOVE_POINTS_BIG_STEPS_TICKS);
   moveStartPointForward();
}

void SoundLoopPanelImpl::OnMoveStartPointBackward1(wxCommandEvent& event)
{
   moveStartPointBackward();
}

void SoundLoopPanelImpl::OnMoveStartPointBackward10(wxCommandEvent& event)
{
   int32_t t = m_start_point->GetValue();
   t -= MOVE_POINTS_BIG_STEPS_TICKS;
   if(t < 0)
   {
      t = 0;
   }
   m_start_point->SetValue(t);
   moveStartPointBackward();
}

void SoundLoopPanelImpl::OnMoveEndPointBackward1(wxCommandEvent& event)
{
   moveEndPointBackward();
}

void SoundLoopPanelImpl::OnMoveEndPointBackward10(wxCommandEvent& event)
{
   int32_t t = m_end_point->GetValue();
   t -= MOVE_POINTS_BIG_STEPS_TICKS;
   if(t < 0)
   {
      t = 0;
   }
   m_end_point->SetValue(t);
   moveEndPointBackward();
}

void SoundLoopPanelImpl::OnMoveEndPointForward1(wxCommandEvent& event)
{
   moveEndPointForward();
}

void SoundLoopPanelImpl::OnMoveEndPointForward10(wxCommandEvent& event)
{
   m_end_point->SetValue(m_end_point->GetValue() + MOVE_POINTS_BIG_STEPS_TICKS);
   moveEndPointForward();
}

void SoundLoopPanelImpl::OnMoveSustainStartPointForward1(wxCommandEvent& event)
{
   moveSustainStartPointForward();
}

void SoundLoopPanelImpl::OnMoveSustainStartPointForward10(wxCommandEvent& event)
{
   m_sustainloop_start->SetValue(m_sustainloop_start->GetValue() + MOVE_POINTS_BIG_STEPS_TICKS);
   moveSustainStartPointForward();
}

void SoundLoopPanelImpl::moveSustainStartPointForward(void)
{
   uint32_t t = m_sustainloop_start->GetValue();
   uint16_t *p;
   p = m_proph->getSampleData(m_sound_u8);

   t++;

   while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && ((int32_t)t < (m_sustainloop_end->GetValue() - 1)))
   {
      t++;
   }

   m_sustainloop_start->SetValue(t);

   if(m_sustainloop_start->GetValue() >= m_sustainloop_end->GetValue())
   {
      m_sustainloop_start->SetValue(m_sustainloop_end->GetValue() - 1);
   }

   updateLoopParameters();

   m_old_sustainloop_start = m_sustainloop_start->GetValue();
}

void SoundLoopPanelImpl::OnMoveSustainStartPointBackward1(wxCommandEvent& event)
{
   moveSustainStartPointBackward();
}

void SoundLoopPanelImpl::OnMoveSustainStartPointBackward10(wxCommandEvent& event)
{
   int32_t t = m_sustainloop_start->GetValue();
   t -= MOVE_POINTS_BIG_STEPS_TICKS;
   if(t < 0)
   {
      t = 0;
   }
   m_sustainloop_start->SetValue(t);
   moveSustainStartPointBackward();
}

void SoundLoopPanelImpl::moveSustainStartPointBackward(void)
{
   int32_t t = m_sustainloop_start->GetValue();
   uint16_t *p;
   p = m_proph->getSampleData(m_sound_u8);

   t--;
   if(t < 0)
   {
      t = 0;
   }

   while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t > 1))
   {
      t--;
   }

   m_sustainloop_start->SetValue(t);

   if(m_sustainloop_start->GetValue() >= m_sustainloop_end->GetValue())
   {
      m_sustainloop_start->SetValue(m_sustainloop_end->GetValue() - 1);
   }

   updateLoopParameters();

   m_old_sustainloop_start = m_sustainloop_start->GetValue();

}

void SoundLoopPanelImpl::OnMoveSustainEndPointForward1(wxCommandEvent& event)
{
   moveSustainEndPointForward();
}

void SoundLoopPanelImpl::OnMoveSustainEndPointForward10(wxCommandEvent& event)
{
   m_sustainloop_end->SetValue(m_sustainloop_end->GetValue() + MOVE_POINTS_BIG_STEPS_TICKS);
   moveSustainEndPointForward();
}

void SoundLoopPanelImpl::moveSustainEndPointForward(void)
{
   uint32_t t = m_sustainloop_end->GetValue();
   uint16_t *p;
   p = m_proph->getSampleData(m_sound_u8);

   t+=2;

   if(m_panel->getIntelligentLoopPoints())
   {
      int32_t t2;
      int32_t t3;
      
      bool fertig = false;
      t2 = ((int32_t)p[m_sustainloop_start->GetValue()] - (4096 / 2)) + ((int32_t)p[m_sustainloop_start->GetValue() + 3] - (4096 / 2));

      do
      {
         while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t < (m_proph->getSampleWords(m_sound_u8) - 1)))
         {
            t++;
         }

         t3 = ((int32_t)p[t] - (4096 / 2)) + ((int32_t)p[t + 3] - (4096 / 2));
         if(t2 > 0)
         {
            if(t3 > 0)
            {
               fertig = true;
            }
            else
            {
               t++;
            }
         }
         else
         {
            if(t3 <= 0)
            {
               fertig = true;
            }
            else
            {
               t++;
            }
         }
         if(t >= (m_proph->getSampleWords(m_sound_u8) - 1))
         {
            fertig = true;
         }
      }
      while(!fertig);

   }
   else
   {
      while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t < (m_proph->getSampleWords(m_sound_u8) - 1)))
      {
         t++;
      }
   }

   t--;

   m_sustainloop_end->SetValue(t);

   if(m_sustainloop_end->GetValue() <= m_sustainloop_start->GetValue())
   {
      m_sustainloop_end->SetValue(m_sustainloop_start->GetValue() + 1);
   }
   
   updateLoopParameters();
   
   m_old_sustainloop_end = m_sustainloop_end->GetValue();
}

void SoundLoopPanelImpl::OnMoveSustainEndPointBackward1(wxCommandEvent& event)
{
   moveSustainEndPointBackward();
}

void SoundLoopPanelImpl::OnMoveSustainEndPointBackward10(wxCommandEvent& event)
{
   int32_t t = m_sustainloop_end->GetValue();
   t -= MOVE_POINTS_BIG_STEPS_TICKS;
   if(t < 0)
   {
      t = 0;
   }
   m_sustainloop_end->SetValue(t);
   moveSustainEndPointBackward();
}

void SoundLoopPanelImpl::moveSustainEndPointBackward(void)
{
   int32_t t = m_sustainloop_end->GetValue();
   uint16_t *p;
   p = m_proph->getSampleData(m_sound_u8);

   t--;
   if(t < 0)
   {
      t = 0;
   }

   if(m_panel->getIntelligentLoopPoints())
   {
      int32_t t2;
      int32_t t3;
      
      bool fertig = false;
      t2 = ((int32_t)p[m_sustainloop_start->GetValue()] - (4096 / 2)) + ((int32_t)p[m_sustainloop_start->GetValue() + 3] - (4096 / 2));

      do
      {
         while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t > (m_sustainloop_start->GetValue() + 1)))
         {
            t--;
         }

         t3 = ((int32_t)p[t] - (4096 / 2)) + ((int32_t)p[t + 3] - (4096 / 2));
         if(t2 > 0)
         {
            if(t3 > 0)
            {
               fertig = true;
            }
            else
            {
               t--;
            }
         }
         else
         {
            if(t3 <= 0)
            {
               fertig = true;
            }
            else
            {
               t--;
            }
         }
         if(t <= (m_sustainloop_start->GetValue() + 1))
         {
            fertig = true;
         }
      }
      while(!fertig);

   }
   else
   {
      while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t > (m_sustainloop_start->GetValue() + 1)))
      {
         t--;
      }
   }

   t--;

   m_sustainloop_end->SetValue(t);

   if(m_sustainloop_end->GetValue() <= m_sustainloop_start->GetValue())
   {
      m_sustainloop_end->SetValue(m_sustainloop_start->GetValue() + 1);
   }
   
   updateLoopParameters();
   
   m_old_sustainloop_end = m_sustainloop_end->GetValue();
}

void SoundLoopPanelImpl::OnMoveReleaseStartPointForward1(wxCommandEvent& event)
{
   moveReleaseStartPointForward();
}

void SoundLoopPanelImpl::OnMoveReleaseStartPointForward10(wxCommandEvent& event)
{
   m_releaseloop_start->SetValue(m_releaseloop_start->GetValue() + MOVE_POINTS_BIG_STEPS_TICKS);
   moveReleaseStartPointForward();
}

void SoundLoopPanelImpl::moveReleaseStartPointForward(void)
{
   uint32_t t = m_releaseloop_start->GetValue();
   uint16_t *p;
   uint32_t cnt = 0;
   p = m_proph->getSampleData(m_sound_u8);
   t++;

   if(m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status & 0x04)
   {
      // bf loop
      bool fertig = false;

      while(((p[t + 1] - p[t]) == 0) && ((int32_t)t < (m_releaseloop_end->GetValue() - 1)))
      {
         t++;
      }

      if((p[t + 1] - p[t]) > 1)
      {
         while(!fertig && ((int32_t)t < (m_releaseloop_end->GetValue() - 1)))
         {
            t++;
            if((p[t + 1] - p[t]) < 0)
            {
               fertig = true;
            }
         }
      }
      else
      {
         while(!fertig && ((int32_t)t < (m_releaseloop_end->GetValue() - 1)))
         {
            t++;
            if((p[t + 1] - p[t]) > 0)
            {
               fertig = true;
            }
         }
      }
   }
   else
   {
      while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && ((int32_t)t < (m_releaseloop_end->GetValue() - 1)))
      {
         t++;
      }
   }

   m_releaseloop_start->SetValue(t);
   if(m_releaseloop_start->GetValue() >= m_releaseloop_end->GetValue())
   {
      m_releaseloop_start->SetValue(m_releaseloop_end->GetValue() - 1);
   }

   updateLoopParameters();

   m_old_releaseloop_start = m_releaseloop_start->GetValue();
}

void SoundLoopPanelImpl::OnMoveReleaseStartPointBackward1(wxCommandEvent& event)
{
   moveReleaseStartPointBackward();
}

void SoundLoopPanelImpl::OnMoveReleaseStartPointBackward10(wxCommandEvent& event)
{
   int32_t t = m_releaseloop_start->GetValue();
   t -= MOVE_POINTS_BIG_STEPS_TICKS;
   if(t < 0)
   {
      t = 0;
   }
   m_releaseloop_start->SetValue(t);
   moveReleaseStartPointBackward();
}

void SoundLoopPanelImpl::moveReleaseStartPointBackward(void)
{
   int32_t t = m_releaseloop_start->GetValue();
   uint16_t *p;
   uint32_t cnt = 0;
   p = m_proph->getSampleData(m_sound_u8);

   t--;
   if(t < 0)
   {
      t = 0;
   }
   if(m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status & 0x04)
   {
      // bf loop
      bool fertig = false;

      while(((p[t + 1] - p[t]) == 0) && ((int32_t)t > 1))
      {
         t--;
      }

      if((p[t + 1] - p[t]) > 1)
      {
         while(!fertig && ((int32_t)t > 1))
         {
            t--;
            if((p[t + 1] - p[t]) < 0)
            {
               fertig = true;
            }
         }
      }
      else
      {
         while(!fertig && ((int32_t)t > 1))
         {
            t--;
            if((p[t + 1] - p[t]) > 0)
            {
               fertig = true;
            }
         }
      }   
   }
   else
   {
      while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t > 1))
      {
         t--;
      }
   }
   m_releaseloop_start->SetValue(t);
   if(m_releaseloop_start->GetValue() >= m_releaseloop_end->GetValue())
   {
      m_releaseloop_start->SetValue(m_releaseloop_end->GetValue() - 1);
   }

   updateLoopParameters();

   m_old_releaseloop_start = m_releaseloop_start->GetValue();
}

void SoundLoopPanelImpl::OnMoveReleaseEndPointForward1(wxCommandEvent& event)
{
   moveReleaseEndPointForward();
}

void SoundLoopPanelImpl::OnMoveReleaseEndPointForward10(wxCommandEvent& event)
{
   m_releaseloop_end->SetValue(m_releaseloop_end->GetValue() + MOVE_POINTS_BIG_STEPS_TICKS);
   moveReleaseEndPointForward();
}

void SoundLoopPanelImpl::moveReleaseEndPointForward(void)
{
   uint32_t t = m_releaseloop_end->GetValue();
   uint16_t *p;
   uint32_t cnt = 0;
   p = m_proph->getSampleData(m_sound_u8);
   t += 2;

   if(m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status & 0x04)
   {
      while( (((p[t - 1] < p[t]) && (p[t + 1] > p[t]) || ((p[t - 1] > p[t]) && (p[t + 1] < p[t])) || (cnt < 20))) && (t < (m_proph->getSampleWords(m_sound_u8) - 1)))
      {
         cnt++;
         t++;
      }
      t++;
   }
   else
   {
      if(m_panel->getIntelligentLoopPoints())
      {
         int32_t t2;
         int32_t t3;
         
         bool fertig = false;
         t2 = ((int32_t)p[m_releaseloop_start->GetValue()] - (4096 / 2)) + ((int32_t)p[m_releaseloop_start->GetValue() + 3] - (4096 / 2));

         do
         {
            while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t < (m_proph->getSampleWords(m_sound_u8) - 1)))
            {
               t++;
            }

            t3 = ((int32_t)p[t] - (4096 / 2)) + ((int32_t)p[t + 3] - (4096 / 2));
            if(t2 > 0)
            {
               if(t3 > 0)
               {
                  fertig = true;
               }
               else
               {
                  t++;
               }
            }
            else
            {
               if(t3 <= 0)
               {
                  fertig = true;
               }
               else
               {
                  t++;
               }
            }
            if(t >= (m_proph->getSampleWords(m_sound_u8) - 1))
            {
               fertig = true;
            }
         }
         while(!fertig);

      }
      else
      {
         while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t < (m_proph->getSampleWords(m_sound_u8) - 1)))
         {
            t++;
         }
      }
   }

   t--;

   m_releaseloop_end->SetValue(t);

   if(m_releaseloop_end->GetValue() <= m_releaseloop_start->GetValue())
   {
      m_releaseloop_end->SetValue(m_releaseloop_start->GetValue() + 1);
   }
   
   updateLoopParameters();
   
   m_old_releaseloop_end = m_releaseloop_end->GetValue();
}

void SoundLoopPanelImpl::OnMoveReleaseEndPointBackward1(wxCommandEvent& event)
{
   moveReleaseEndPointBackward();
}

void SoundLoopPanelImpl::OnMoveReleaseEndPointBackward10(wxCommandEvent& event)
{
   int32_t t = m_releaseloop_end->GetValue();
   t -= MOVE_POINTS_BIG_STEPS_TICKS;
   if(t < 0)
   {
      t = 0;
   }
   m_releaseloop_end->SetValue(t);
   moveReleaseEndPointBackward();
}

void SoundLoopPanelImpl::moveReleaseEndPointBackward(void)
{
   int32_t t = m_releaseloop_end->GetValue();
   uint16_t *p;
   uint32_t cnt = 0;
   p = m_proph->getSampleData(m_sound_u8);

   t--;
   if(t < 0)
   {
      t = 0;
   }

   if(m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status & 0x04)
   {
      while( (((p[t - 1] < p[t]) && (p[t + 1] > p[t]) || ((p[t - 1] > p[t]) && (p[t + 1] < p[t])) || (cnt < 20))) && (t > (m_releaseloop_start->GetValue() + 1)))
      {
         t--;
         cnt++;
      }
      t++;
   }
   else
   {
      if(m_panel->getIntelligentLoopPoints())
      {
         int32_t t2;
         int32_t t3;
         
         bool fertig = false;
         t2 = ((int32_t)p[m_releaseloop_start->GetValue()] - (4096 / 2)) + ((int32_t)p[m_releaseloop_start->GetValue() + 3] - (4096 / 2));

         do
         {
            while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t > (m_releaseloop_start->GetValue() + 1)))
            {
               t--;
            }

            t3 = ((int32_t)p[t] - (4096 / 2)) + ((int32_t)p[t + 3] - (4096 / 2));
            if(t2 > 0)
            {
               if(t3 > 0)
               {
                  fertig = true;
               }
               else
               {
                  t--;
               }
            }
            else
            {
               if(t3 <= 0)
               {
                  fertig = true;
               }
               else
               {
                  t--;
               }
            }
            if(t <= (m_releaseloop_start->GetValue() + 1))
            {
               fertig = true;
            }
         }
         while(!fertig);

      }
      else
      {
         while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t > (m_releaseloop_start->GetValue() + 1)))
         {
            t--;
         }
      }
   }
   t--;

   m_releaseloop_end->SetValue(t);
   
   if(m_releaseloop_end->GetValue() <= m_releaseloop_start->GetValue())
   {
      m_releaseloop_end->SetValue(m_releaseloop_start->GetValue() + 1);
   }
   
   updateLoopParameters();
   
   m_old_releaseloop_end = m_releaseloop_end->GetValue();
}


void SoundLoopPanelImpl::moveEndPointBackward(void)
{
   wxString str;

   int32_t t = m_end_point->GetValue();
   uint16_t *p;
   p = m_proph->getSampleData(m_sound_u8);

   t--;
   if(t < 5)
   {
      t = 5;
   }

   while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t > (m_start_point->GetValue() + 4)))
   {
      t--;
   }

   m_end_point->SetValue(t);

   if(m_end_point->GetValue() <= m_start_point->GetValue())
   {
      m_end_point->SetValue(m_start_point->GetValue() + 1);
   }

   //m_start_point->SetMax(m_end_point->GetValue() - 1);

   str.sprintf(wxT("%d"), m_end_point->GetValue() - m_start_point->GetValue());
   m_sample_words_txt->SetValue(str);

   updateLoopParameters();
      
   m_old_end_point = m_end_point->GetValue();
}

void SoundLoopPanelImpl::moveStartPointForward(void)
{
   wxString str;

   uint32_t t = m_start_point->GetValue();
   uint16_t *p;
   p = m_proph->getSampleData(m_sound_u8);
   t++;

   while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && ((int32_t)t < (m_end_point->GetValue() - 1)))
   {
      t++;
   }

   m_start_point->SetValue(t);

   if(m_start_point->GetValue() >= m_end_point->GetValue())
   {
      m_start_point->SetValue(m_end_point->GetValue() - 1);
   }

   //m_end_point->SetMin(m_start_point->GetValue() + 1);

   str.sprintf(wxT("%d"), m_end_point->GetValue() - m_start_point->GetValue());
   m_sample_words_txt->SetValue(str);

   updateLoopParameters();

   m_old_start_point = m_start_point->GetValue();
} 

void SoundLoopPanelImpl::moveEndPointForward(void)
{
   wxString str;

   uint32_t t = m_end_point->GetValue();
   uint16_t *p;
   p = m_proph->getSampleData(m_sound_u8);
   t++;

   while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t < (m_proph->getSampleWords(m_sound_u8) - 1)))
   {
      t++;
   }

   m_end_point->SetValue(t);

   if(m_end_point->GetValue() <= m_start_point->GetValue())
   {
      m_end_point->SetValue(m_start_point->GetValue() + 1);
   }

   //m_start_point->SetMax(m_end_point->GetValue() - 1);

   str.sprintf(wxT("%d"), m_end_point->GetValue() - m_start_point->GetValue());
   m_sample_words_txt->SetValue(str);

   updateLoopParameters();
      
   m_old_end_point = m_end_point->GetValue();
} 


void SoundLoopPanelImpl::moveStartPointBackward(void)
{
   wxString str;

   int32_t t = m_start_point->GetValue();
   uint16_t *p;
   p = m_proph->getSampleData(m_sound_u8);
   t--;

   if(t < 0)
   {
      t = 0;
   }

   while( ((p[t - 1] < (4096 / 2)) && (p[t] < (4096 / 2)) || ((p[t - 1] > (4096 / 2)) && (p[t] > (4096 / 2)))) && (t > 1))
   {
      t--;
   }


   m_start_point->SetValue(t);

   //m_end_point->SetMin(m_start_point->GetValue() + 1);

   str.sprintf(wxT("%d"), m_end_point->GetValue() - m_start_point->GetValue());
   m_sample_words_txt->SetValue(str);

   updateLoopParameters();

   m_old_start_point = m_start_point->GetValue();
} 


void SoundLoopPanelImpl::OnSustainLoopEnd(wxSpinEvent &event)
{
   if(m_update_loop_params_active)
   {
#if 1
      m_sustainloop_end->SetRange(m_sustainloop_start->GetValue() + 1, m_sustainloop_end->GetMax());
#else
      m_sustainloop_end->SetMin(m_sustainloop_start->GetValue() + 1);
#endif
   }

   if(m_old_sustainloop_end != m_sustainloop_end->GetValue())
   {
#if 0
      if( (((int32_t)m_old_sustainloop_end - (int32_t)m_sustainloop_end->GetValue()) <= 10) && (((int32_t)m_old_sustainloop_end - (int32_t)m_sustainloop_end->GetValue()) >= -10))
      {
         uint32_t t = m_sustainloop_end->GetValue() - 1;
         uint16_t *p;
         p = m_proph->getSampleData(m_sound_u8);

         if(((int32_t)m_old_sustainloop_end - (int32_t)m_sustainloop_end->GetValue()) < 0)
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t < (m_proph->getSampleWords(m_sound_u8) - 1)))
            {
               t++;
            }
         }
         else
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t > (m_sustainloop_start->GetValue() + 1)))
            {
               t--;
            }
         }

         m_sustainloop_end->SetValue(t);
      }
#endif
      if(m_sustainloop_end->GetValue() <= m_sustainloop_start->GetValue())
      {
         m_sustainloop_end->SetValue(m_sustainloop_start->GetValue() + 1);
      }
      
      updateLoopParameters();
      
      m_old_sustainloop_end = m_sustainloop_end->GetValue();
   }
}


void SoundLoopPanelImpl::OnReleaseLoopStart(wxSpinEvent &event)
{
   wxString str;
   if(m_update_loop_params_active)
   {
#if 1
      m_releaseloop_end->SetRange(m_releaseloop_start->GetValue() + 1, m_releaseloop_end->GetMax());
#else
      m_releaseloop_end->SetMin(m_releaseloop_start->GetValue() + 1);
#endif
   }
   if(m_old_releaseloop_start != m_releaseloop_start->GetValue())
   {
#if 0
      if( (((int32_t)m_old_releaseloop_start - (int32_t)m_releaseloop_start->GetValue()) <= 10) && (((int32_t)m_old_releaseloop_start - (int32_t)m_releaseloop_start->GetValue()) >= -10))
      {
         uint32_t t = m_releaseloop_start->GetValue();
         uint16_t *p;
         p = m_proph->getSampleData(m_sound_u8);
         if(((int32_t)m_old_releaseloop_start - (int32_t)m_releaseloop_start->GetValue()) < 0)
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t < (m_releaseloop_end->GetValue() - 1)))
            {
               t++;
            }
         }
         else
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t > 0))
            {
               t--;
            }
         }

         m_releaseloop_start->SetValue(t);
      }
#endif

      if(m_releaseloop_start->GetValue() >= m_releaseloop_end->GetValue())
      {
         m_releaseloop_start->SetValue(m_releaseloop_end->GetValue() - 1);
      }

      updateLoopParameters();

      m_old_releaseloop_start = m_releaseloop_start->GetValue();
   }
}


void SoundLoopPanelImpl::OnReleaseLoopEnd(wxSpinEvent &event)
{
   if(m_update_loop_params_active)
   {
#if 1
      m_releaseloop_end->SetRange(m_releaseloop_start->GetValue() + 1, m_releaseloop_end->GetMax());
      m_sustainloop_end->SetRange(m_sustainloop_end->GetMin(), m_releaseloop_end->GetValue() - 1);
#else
      m_releaseloop_end->SetMin(m_releaseloop_start->GetValue() + 1);
      m_sustainloop_end->SetMax(m_releaseloop_end->GetValue() - 1);
#endif
   }
   //if(m_old_releaseloop_end != m_releaseloop_end->GetValue())
   {
#if 0
      if( (((int32_t)m_old_releaseloop_end - (int32_t)m_releaseloop_end->GetValue()) <= 10) && (((int32_t)m_old_releaseloop_end - (int32_t)m_releaseloop_end->GetValue()) >= -10))
      {
         uint32_t t = m_releaseloop_end->GetValue() - 1;
         uint16_t *p;
         p = m_proph->getSampleData(m_sound_u8);

         if(((int32_t)m_old_releaseloop_end - (int32_t)m_releaseloop_end->GetValue()) < 0)
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t < (m_proph->getSampleWords(m_sound_u8) - 1)))
            {
               t++;
            }
         }
         else
         {
            while(((p[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (p[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t > (m_releaseloop_start->GetValue() + 1)))
            {
               t--;
            }
         }

         m_releaseloop_end->SetValue(t);
      }
#endif

      if(m_releaseloop_end->GetValue() <= m_releaseloop_start->GetValue())
      {
         m_releaseloop_end->SetValue(m_releaseloop_start->GetValue() + 1);
      }
      
      updateLoopParameters();
      
      m_old_releaseloop_end = m_releaseloop_end->GetValue();
   }
}


void SoundLoopPanelImpl::transferStarted(void)
{
#if 0
   m_menu->Enable(GUI_GETSOUND, false);
   m_menu->Enable(GUI_LOAD_SOUND, false);
   m_menu->Enable(GUI_SAVE_SOUND, false);
   m_menu->Enable(GUI_COPY, false);
   m_menu->Enable(GUI_DELETE, false);

   m_play_button->Disable();
#endif
}

void SoundLoopPanelImpl::transferEnded(void)
{
#if 0
   m_menu->Enable(GUI_GETSOUND, true);
   m_menu->Enable(GUI_LOAD_SOUND, true);
   m_menu->Enable(GUI_SAVE_SOUND, true);
   m_menu->Enable(GUI_COPY, true);
   m_menu->Enable(GUI_DELETE, true);
   if(m_proph->getSampleWords(m_sound_u8))
   {
      m_play_button->Enable();
   }
#endif
}

void SoundLoopPanelImpl::OnCopy(wxCommandEvent& event)
{
   m_panel->OnCopy(event);
}


void SoundLoopPanelImpl::OnCopyParamToAll(wxCommandEvent& event)
{
   m_panel->OnCopyParamToAll(event);
}

void SoundLoopPanelImpl::OnGetSound(wxCommandEvent& event)
{
   m_panel->OnGetSound(event);
}

void SoundLoopPanelImpl::OnGetSoundParam(wxCommandEvent& event)
{
   m_panel->OnGetSoundParam(event);
}

void SoundLoopPanelImpl::OnDeleteSound(wxCommandEvent& event)
{
   m_panel->OnDeleteSound(event);
}



// Find the best sustain loop: start on a rising zero crossing, then look for a later rising zero crossing where the waveform just
// before and just after matches the start's neighbourhood (so the join is smooth), preferring longer loops.
void SoundLoopPanelImpl::findLoop(void)
{
   const uint16_t *d = m_proph->getSampleData(m_sound_u8);
   const uint32_t words = m_proph->getSampleWords(m_sound_u8);
   const uint32_t lo = m_proph->getStartPoint(m_sound_u8), hi = std::min<uint32_t>(m_proph->getEndPoint(m_sound_u8), words);
   if(!d || hi < lo + 1500) { m_wave_disp->setNote(wxT("The sample is too short to loop.")); return; }
   const int W = 160;                                          // samples compared on each side of a point
   auto rising = [&](uint32_t i) { return d[i - 1] <= 2048 && d[i] > 2048; };
   // start: the current sustain start if it is inside the sample, otherwise about a third of the way in
   uint32_t s0 = m_proph->getSustainLoopStart(m_sound_u8);
   if(s0 <= lo + W || s0 >= hi - 1200) s0 = lo + (hi - lo) / 3;
   uint32_t S = 0; uint32_t bestd = 0xffffffff;
   for(uint32_t i = std::max<uint32_t>(lo + W, s0 > 400 ? s0 - 400 : 0); i < std::min<uint32_t>(hi - 1200, s0 + 400); i++)
      if(rising(i) && (uint32_t)abs((int)i - (int)s0) < bestd) { bestd = abs((int)i - (int)s0); S = i; }
   if(!S) { m_wave_disp->setNote(wxT("No clean starting point found near the middle of the sample.")); return; }
   double rms = 0; for(uint32_t i = S; i < S + 2 * W; i++) { double v = (double)d[i] - 2048.0; rms += v * v; } rms = sqrt(rms / (2 * W)) + 1.0;
   const uint32_t minLen = std::max<uint32_t>(1024, (hi - S) / 8);
   double best = 1e300; uint32_t E = 0;
   for(uint32_t e = S + minLen; e + W < hi; e++)
   {
      if(!rising(e)) continue;
      double sc = 0;
      for(int k = -W; k < W; k++) { double a = (double)d[S + k] - (double)d[e + k]; sc += a * a; }
      sc /= (2.0 * W);
      sc *= 1.0 - 0.25 * (double)(e - S) / (double)(hi - S);   // prefer longer loops
      if(sc < best) { best = sc; E = e; }
   }
   if(!E) { m_wave_disp->setNote(wxT("No loop found: the sample has no later point that matches its start.")); return; }
   int quality = std::max(0, std::min(100, (int)floor(100.0 * (1.0 - sqrt(best) / (rms * 1.5)) + 0.5)));
   m_wave_disp->applyMarker(WaveDisp::M_SUS_START, S);
   m_wave_disp->applyMarker(WaveDisp::M_SUS_END, E);
   m_proph->m_sound_param_as[m_sound_u8].val_s.sample_status |= 0x01;          // switch the sustain loop on
   m_proph->updateParamBytesFromStruct();
   m_topframe->updateGUI();
   m_wave_disp->setNote(wxString::Format(wxT("Loop set: %u words, %d%% match. Check SEAM, then play it."), (unsigned)(E - S), quality));
}
