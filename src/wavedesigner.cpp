#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <list>
#include <map>
using namespace std;
#include <random>
#include "wavedesigner.h"
#include "scope.h"
#include "theme.h"
#include "themedwidgets.h"
#include "stopwatch.h"
#include "proph2000.h"
#include "main.h"
#include "audio.h"
#include "wavegenconfig.h"
#include "wavegen.h"

// ---------------------------------------------------------------------------------------------
// scope: waveform on top, harmonic bars below (editable with the mouse for the spectral engine)
// ---------------------------------------------------------------------------------------------
class WaveScope : public wxControl
{
public:
   WaveScope(wxWindow *parent, WD::Params *p, const WD::Result *r)
      : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(920, 250), wxBORDER_NONE), m_p(p), m_r(r)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT);
      SetMinSize(wxSize(920, 250));
      Bind(wxEVT_PAINT, &WaveScope::onPaint, this);
      Bind(wxEVT_LEFT_DOWN, &WaveScope::onMouse, this);
      Bind(wxEVT_MOTION, &WaveScope::onMouse, this);
      Bind(wxEVT_LEFT_UP, [this](wxMouseEvent &) { if(HasCapture()) { ReleaseMouse(); if(onBarsReleased) onBarsReleased(); } });
   }
   std::function<void()> onBarsChanged, onBarsReleased;

private:
   WD::Params *m_p;
   const WD::Result *m_r;
   static const int WAVE_H = 150;

   wxRect barArea() const { return wxRect(10, WAVE_H + 30, GetClientSize().x - 20, GetClientSize().y - WAVE_H - 38); }

   void onMouse(wxMouseEvent &e)
   {
      if(m_p->engine != WD::ENG_SPECTRAL) return;
      if(e.LeftDown()) { if(!HasCapture()) CaptureMouse(); }
      if(!(e.LeftIsDown())) return;
      wxRect a = barArea();
      int h = (e.GetPosition().x - a.x) * WD::NUM_BARS / a.width;
      if(h < 0 || h >= WD::NUM_BARS) return;
      float v = 1.0f - (float)(e.GetPosition().y - a.y) / a.height;
      m_p->bars[h] = v < 0 ? 0 : (v > 1 ? 1 : v);
      Refresh();
      if(onBarsChanged) onBarsChanged();
   }

   void onPaint(wxPaintEvent &)
   {
      wxAutoBufferedPaintDC dc(this);
      dc.SetBackground(wxBrush(Theme::PANEL));
      dc.Clear();
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      wxSize cs = GetClientSize();
      wxColour teal = Theme::accentColour(Theme::ACCENT_TEAL);

      // waveform
      Scope::glass(gc, 10, 6, cs.x - 20, WAVE_H, 4, 12);                         // the same laser-scope look as every other graph
      gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0x1c, 0x44, 0x2a), 1)); gc->DrawRectangle(10, 6, cs.x - 20, WAVE_H);
      gc->SetPen(wxPen(wxColour(0x2a, 0xd0, 0x5a, 110), 1));
      gc->StrokeLine(10, 6 + WAVE_H / 2, cs.x - 10, 6 + WAVE_H / 2);
      if(m_r && !m_r->data.empty())
      {
         int L = m_r->cycleLen, cycles = 2;
         int count = std::min((int)m_r->data.size(), L * cycles);
         wxGraphicsPath path = gc->CreatePath();
         double w = cs.x - 24;
         for(int i = 0; i < count; i++)
         {
            double x = 12 + w * i / (count - 1);
            double y = 6 + WAVE_H / 2.0 - m_r->data[i] * (WAVE_H / 2.0 - 8);
            if(i == 0) path.MoveToPoint(x, y); else path.AddLineToPoint(x, y);
         }
         Scope::beam(gc, path, Scope::laser());
         gc->SetFont(wxFont(12, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL), Theme::mutedText());
         gc->DrawText(wxString::Format(wxT("%d samples per cycle  ·  2 cycles shown"), L), 16, 10);
      }

      // spectrum
      wxRect a = barArea();
      float mag[WD::NUM_BARS];
      bool spectral = m_p->engine == WD::ENG_SPECTRAL;
      if(spectral) for(int i = 0; i < WD::NUM_BARS; i++) mag[i] = m_p->bars[i];
      else if(m_r) WD::spectrum(*m_r, WD::NUM_BARS, mag);
      else for(int i = 0; i < WD::NUM_BARS; i++) mag[i] = 0;
      double bw = (double)a.width / WD::NUM_BARS;
      wxColour barc = spectral ? wxColour(0x30, 0xff, 0x60) : wxColour(0x1f, 0xb8, 0x48);
      for(int i = 0; i < WD::NUM_BARS; i++)
      {
         double hgt = mag[i] * a.height;
         gc->SetPen(*wxTRANSPARENT_PEN);
         gc->SetBrush(wxBrush(wxColour(0x1c, 0x1c, 0x20)));
         gc->DrawRectangle(a.x + i * bw + 1, a.y, bw - 2, a.height);
         gc->SetBrush(wxBrush(barc));
         gc->DrawRectangle(a.x + i * bw + 1, a.y + a.height - hgt, bw - 2, hgt);
      }
      gc->SetFont(wxFont(12, wxFONTFAMILY_SWISS, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL), Theme::mutedText());
      gc->DrawText(spectral ? wxT("HARMONICS 1–32  ·  click or drag to draw") : wxT("HARMONICS 1–32"), 14, WAVE_H + 12);
      delete gc;
   }
};

// ---------------------------------------------------------------------------------------------
WaveDesigner::WaveDesigner(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, WaveGen *classic)
   : wxDialog(parent, wxID_ANY, wxT("Wave Designer"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE),
     m_main(main), m_proph(proph), m_audio(audio), m_classic(classic), m_sound(0), m_building(true)
{
   SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);

   // --- engines
   wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
   for(int e = 0; e < WD::ENG_COUNT; e++)
   {
      m_eng[e] = new ThemedToggleButton(this, ID_ENG + e, wxString::FromUTF8(WD::engineName(e)), wxDefaultPosition, wxSize(150, 36));
      row->Add(m_eng[e], 0, wxRIGHT, 6);
      m_eng[e]->Bind(wxEVT_TOGGLEBUTTON, [this, e](wxCommandEvent &) { setEngine(e); });
   }
   row->AddStretchSpacer(1);
   ThemedButton *classic_btn = new ThemedButton(this, wxID_ANY, wxT("Classic..."), wxDefaultPosition, wxSize(120, 36));
   classic_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { stopPlayback(); EndModal(wxID_CANCEL); if(m_classic) { m_classic->setSound(m_sound); m_classic->ShowModal(); } });
   row->Add(classic_btn, 0);
   top->Add(row, 0, wxEXPAND | wxALL, 14);

   // --- variants / presets
   row = new wxBoxSizer(wxHORIZONTAL);
   for(int i = 0; i < 8; i++)
   {
      m_var[i] = new ThemedToggleButton(this, ID_VAR + i, wxT("-"), wxDefaultPosition, wxSize(116, 30));
      row->Add(m_var[i], 0, wxRIGHT, 6);
      m_var[i]->Bind(wxEVT_TOGGLEBUTTON, [this, i](wxCommandEvent &)
      {
         if(m_p.engine == WD::ENG_SPECTRAL) WD::presetBars(i, m_p.bars); else m_p.variant = i;
         refreshVariantRow();
         rerender();
      });
   }
   top->Add(row, 0, wxLEFT | wxRIGHT | wxBOTTOM, 14);

   // --- scope
   m_scope = new WaveScope(this, &m_p, &m_r);
   m_scope->onBarsChanged = [this]() { rerender(false); };
   m_scope->onBarsReleased = [this]() { rerender(true); };
   top->Add(m_scope, 0, wxALIGN_CENTER_HORIZONTAL | wxLEFT | wxRIGHT, 14);

   // --- macro sliders
   row = new wxBoxSizer(wxHORIZONTAL);
   for(int i = 0; i < WD::NUM_MACROS; i++)
   {
      wxBoxSizer *col = new wxBoxSizer(wxVERTICAL);
      m_macro[i] = new ThemedSlider(this, wxID_ANY, 0, 0, 100, wxDefaultPosition, wxSize(130, 118), wxSL_VERTICAL | wxSL_INVERSE | wxSL_LABELS);
      m_macro_label[i] = new wxStaticText(this, wxID_ANY, wxT("-"), wxDefaultPosition, wxSize(130, -1), wxALIGN_CENTER_HORIZONTAL);
      col->Add(m_macro[i], 0, wxALIGN_CENTER_HORIZONTAL);
      col->Add(m_macro_label[i], 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 4);
      row->Add(col, 0, wxLEFT | wxRIGHT, 8);
      m_macro[i]->Bind(wxEVT_SCROLL_THUMBTRACK, [this](wxScrollEvent &) { rerender(false); });
      m_macro[i]->Bind(wxEVT_SCROLL_CHANGED, [this](wxScrollEvent &) { rerender(); });
   }
   row->AddStretchSpacer(1);
   // options on the right of the sliders
   wxFlexGridSizer *opt = new wxFlexGridSizer(2, 8, 12);
   auto addRow = [&](const wxString &label, wxWindow *w)
   {
      wxStaticText *t = new wxStaticText(this, wxID_ANY, label);
      opt->Add(t, 0, wxALIGN_CENTER_VERTICAL | wxALIGN_RIGHT);
      opt->Add(w, 0, wxALIGN_CENTER_VERTICAL);
   };
   auto addRowSizer = [&](const wxString &label, wxSizer *sz)
   {
      wxStaticText *t = new wxStaticText(this, wxID_ANY, label);
      opt->Add(t, 0, wxALIGN_CENTER_VERTICAL | wxALIGN_RIGHT);
      opt->Add(sz, 0, wxALIGN_CENTER_VERTICAL);
   };
   m_note = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(190, -1));
   for(int n = 24; n <= 96; n++)
   {
      char nm[16]; WD::noteName(n, nm, sizeof(nm));
      m_note->Append(wxString::Format(wxT("%s   %.1f Hz"), wxString::FromUTF8(nm), WD::noteHz(n)));
   }
   m_note->SetSelection(48 - 24);
   addRow(wxT("Note"), m_note);
   m_rate = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(190, -1));
   m_rate->Append(wxT("15.6 kHz")); m_rate->Append(wxT("31.25 kHz")); m_rate->Append(wxT("41.7 kHz"));
   m_rate->SetSelection(1);
   addRow(wxT("Sample rate"), m_rate);
   m_length = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(190, -1));
   const char *lens[5] = { "4 KW  (0.13 s)", "8 KW", "16 KW", "32 KW", "64 KW" };
   for(int i = 0; i < 5; i++) m_length->Append(wxString::FromUTF8(lens[i]));
   m_length->SetSelection(2);
   addRow(wxT("Loop length"), m_length);
   wxBoxSizer *modeRow = new wxBoxSizer(wxHORIZONTAL);
   m_loop_btn = new ThemedToggleButton(this, ID_MODE, wxT("LOOP"), wxDefaultPosition, wxSize(92, 30));
   m_shot_btn = new ThemedToggleButton(this, ID_MODE + 1, wxT("ONE-SHOT"), wxDefaultPosition, wxSize(92, 30));
   m_loop_btn->SetValue(true);
   modeRow->Add(m_loop_btn, 0, wxRIGHT, 6); modeRow->Add(m_shot_btn);
   addRowSizer(wxT("Result"), modeRow);
   m_decay = new ThemedSlider(this, wxID_ANY, 150, 20, 400, wxDefaultPosition, wxSize(150, 36), wxSL_HORIZONTAL);
   m_decay_label = new wxStaticText(this, wxID_ANY, wxT("Decay"));
   opt->Add(m_decay_label, 0, wxALIGN_CENTER_VERTICAL | wxALIGN_RIGHT);
   opt->Add(m_decay, 0, wxALIGN_CENTER_VERTICAL);
   row->Add(opt, 0, wxLEFT, 14);
   top->Add(row, 0, wxEXPAND | wxALL, 14);

   m_note->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { rerender(); });
   m_rate->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { rerender(); });
   m_length->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { rerender(); });
   m_loop_btn->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) { m_loop_btn->SetValue(true); m_shot_btn->SetValue(false); rerender(); });
   m_shot_btn->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) { m_shot_btn->SetValue(true); m_loop_btn->SetValue(false); rerender(); });
   m_decay->Bind(wxEVT_SCROLL_THUMBTRACK, [this](wxScrollEvent &) { rerender(false); });
   m_decay->Bind(wxEVT_SCROLL_CHANGED, [this](wxScrollEvent &) { rerender(); });

   // --- info + buttons
   m_info = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(900, -1));
   top->Add(m_info, 0, wxLEFT | wxRIGHT, 16);
   row = new wxBoxSizer(wxHORIZONTAL);
   m_audition = new ThemedToggleButton(this, wxID_ANY, wxT("AUDITION"), wxDefaultPosition, wxSize(150, 38));
   m_audition->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) { if(m_audition->GetValue()) startPlayback(); else stopPlayback(); });
   row->Add(m_audition, 0, wxRIGHT, 10);
   m_random = new ThemedButton(this, wxID_ANY, wxT("RANDOMISE"), wxDefaultPosition, wxSize(150, 38));
   m_random->SetToolTip(wxT("A new random setting of this engine's controls. Press again for another. If you hear one you like, keep it with Send."));
   m_random->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { onRandomise(false); });
   row->Add(m_random, 0, wxRIGHT, 10);
   m_dice = new ThemedButton(this, wxID_ANY, wxT("DICE: ANY ENGINE"), wxDefaultPosition, wxSize(190, 38));
   m_dice->SetToolTip(wxT("Random engine, variant and settings all at once."));
   m_dice->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { onRandomise(true); });
   row->Add(m_dice, 0, wxRIGHT, 10);
   m_automap = new ThemedButton(this, wxID_ANY, wxT("AUTOMAP KEYBOARD..."), wxDefaultPosition, wxSize(210, 38));
   m_automap->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { onAutomap(); });
   row->Add(m_automap, 0, wxRIGHT, 10);
   row->AddStretchSpacer(1);
   m_send = new ThemedButton(this, wxID_ANY, wxT("SEND TO SAMPLE 1"), wxDefaultPosition, wxSize(210, 38));
   m_send->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { onSend(); });
   row->Add(m_send, 0, wxRIGHT, 10);
   ThemedButton *close = new ThemedButton(this, wxID_CANCEL, wxT("CLOSE"), wxDefaultPosition, wxSize(110, 38));
   close->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { stopPlayback(); EndModal(wxID_CANCEL); });
   row->Add(close);
   top->Add(row, 0, wxEXPAND | wxALL, 14);

   SetSizer(top);
   Fit();
   CentreOnParent();
   Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) { stopPlayback(); e.Skip(); });

   m_building = false;
   setEngine(WD::ENG_P5);
}

WaveDesigner::~WaveDesigner() {}

void WaveDesigner::setSound(uint8_t sound)
{
   m_sound = sound;
   m_send->SetLabel(wxString::Format(wxT("SEND TO SAMPLE %d"), sound + 1));
   SetTitle(wxString::Format(wxT("Wave Designer  -  Sample %d"), sound + 1));
}

void WaveDesigner::setEngine(int e)
{
   m_p.engine = e;
   m_p.variant = 0;
   // defaults per engine
   static const float def[WD::ENG_COUNT][WD::NUM_MACROS] = {
      { 0.70f, 0.30f, 0.00f, 0.25f, 0.50f, 0.00f },     // Prophet 5
      { 0.75f, 0.30f, 0.30f, 0.40f, 0.10f, 0.00f },     // SH-101
      { 0.45f, 0.20f, 0.10f, 0.00f, 0.00f, 0.00f },     // FM
      { 0.20f, 0.80f, 0.40f, 0.25f, 0.00f, 0.00f },     // Wavetable
      { 0.50f, 0.00f, 0.00f, 0.25f, 0.50f, 0.00f } };   // Spectral
   for(int i = 0; i < WD::NUM_MACROS; i++) m_p.k[i] = def[e][i];
   if(e == WD::ENG_SPECTRAL) WD::presetBars(2, m_p.bars);
   for(int i = 0; i < WD::ENG_COUNT; i++) m_eng[i]->SetValue(i == e);
   refreshVariantRow();
   refreshMacros();
   rerender();
}

void WaveDesigner::refreshVariantRow()
{
   bool spec = m_p.engine == WD::ENG_SPECTRAL;
   int n = spec ? WD::presetCount() : WD::variantCount(m_p.engine);
   for(int i = 0; i < 8; i++)
   {
      if(i < n)
      {
         m_var[i]->SetLabel(wxString::FromUTF8(spec ? WD::presetName(i) : WD::variantName(m_p.engine, i)));
         m_var[i]->SetValue(!spec && i == m_p.variant);
         m_var[i]->Show();
      }
      else m_var[i]->Hide();
   }
   Layout();
}

void WaveDesigner::refreshMacros()
{
   m_building = true;
   for(int i = 0; i < WD::NUM_MACROS; i++)
   {
      m_macro[i]->SetValue((int)(m_p.k[i] * 100 + 0.5f));
      m_macro_label[i]->SetLabel(wxString::FromUTF8(WD::macroLabel(m_p.engine, i)));
   }
   m_building = false;
}

void WaveDesigner::collect()
{
   for(int i = 0; i < WD::NUM_MACROS; i++) m_p.k[i] = m_macro[i]->GetValue() / 100.0f;
   m_p.note = 24 + m_note->GetSelection();
   static const int rates[3] = { 15625, 31250, 41667 };
   m_p.sampleRate = rates[m_rate->GetSelection() < 0 ? 1 : m_rate->GetSelection()];
   m_p.loopWords = 4096 << (m_length->GetSelection() < 0 ? 2 : m_length->GetSelection());
   m_p.loop = m_loop_btn->GetValue();
   m_p.decaySeconds = m_decay->GetValue() / 100.0f;
}

void WaveDesigner::rerender(bool full)
{
   if(m_building) return;
   collect();
   if(!full)
   {
      // while a control is being dragged: short preview render, just redraw the scope (no audio restart)
      WD::Params q = m_p;
      q.loopWords = 1024;
      q.decaySeconds = std::min(q.decaySeconds, 0.12f);
      WD::render(q, m_r);
      m_scope->Refresh();
      return;
   }
   bool shot = !m_p.loop;
   m_decay->Show(shot); m_decay_label->Show(shot);
   m_length->Enable(!shot);
   WD::render(m_p, m_r);
   WD::toWords(m_r.data, m_words);
   char nm[16]; WD::noteName(m_p.note, nm, sizeof(nm));
   m_info->SetLabel(wxString::Format(wxT("%d samples per cycle  ×  %d cycles  =  %d words (%.2f s)   ·   plays at %.1f Hz, %+.1f cents from %s%s"),
                    m_r.cycleLen, m_r.cycles, (int)m_r.data.size(), (double)m_r.data.size() / m_p.sampleRate, m_r.hz, m_r.centsError, wxString::FromUTF8(nm),
                    m_p.loop ? wxT("   ·   seamless loop") : wxT("")));
   m_scope->Refresh();
   if(m_audition->GetValue()) startPlayback();
}

// Generative: macros land in musical ranges (no extreme settings that give silence or noise), a random variant,
// and for the spectral engine a random but smooth harmonic shape. It plays straight away if Audition is on.
void WaveDesigner::onRandomise(bool anyEngine)
{
   static std::mt19937 rng((unsigned)std::random_device{}());
   auto U = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
   if(anyEngine) setEngine((int)(rng() % WD::ENG_COUNT));
   int vc = WD::variantCount(m_p.engine);
   if(vc > 0) m_p.variant = (int)(rng() % vc);
   for(int i = 0; i < 5; i++) m_p.k[i] = U(0.08f, 0.92f);
   m_p.k[5] = (rng() % 3 == 0) ? U(0.05f, 0.35f) : 0.0f;                 // drive only now and then
   if(m_p.engine == WD::ENG_SPECTRAL)
   {
      WD::presetBars((int)(rng() % WD::presetCount()), m_p.bars);
      float prev = 1.0f;
      for(int h = 0; h < WD::NUM_BARS; h++)
      {
         float v = m_p.bars[h] * U(0.35f, 1.5f);
         v = 0.55f * v + 0.45f * prev;                                    // smoothed, so it stays a sound and not noise
         m_p.bars[h] = std::min(1.0f, std::max(0.0f, v)); prev = m_p.bars[h];
      }
   }
   refreshVariantRow();
   refreshMacros();
   rerender();
}

void WaveDesigner::startPlayback()
{
   if(m_words.empty()) return;
   m_audio->setAudioData(&m_words[0], (uint32_t)m_words.size());
   m_audio->play(m_p.loop, m_p.sampleRate);
}

void WaveDesigner::stopPlayback()
{
   m_audition->SetValue(false);
   m_audio->stop();
}

void WaveDesigner::writeSample(uint8_t sound, const WD::Params &p, const std::vector<uint16_t> &words, const WD::Result &r)
{
   uint32_t n = (uint32_t)words.size();
   char nm[16]; WD::noteName(p.note, nm, sizeof(nm));
   wxString name = wxString::FromUTF8(WD::engineName(p.engine));
   if(p.engine != WD::ENG_SPECTRAL) name += wxT(" ") + wxString::FromUTF8(WD::variantName(p.engine, p.variant));
   name += wxT(" ") + wxString::FromUTF8(nm);
   m_proph->setSampleName(name.mb_str(), sound);
   m_proph->setSampleData(sound, const_cast<uint16_t*>(&words[0]), n, p.sampleRate);
   m_proph->m_sound_param_as[sound].val_s.root_key = (uint8_t)p.note;
   // a usable envelope: the default release of 1 is almost instant (a click when the key is let go, and the
   // map's envelope scaling then has nothing to scale). 0 = instant ... 62 = very slow, factory brass uses 10.
   {
      uint8_t rel = p.loop ? 16 : 8;
      m_proph->m_sound_param_as[sound].val_s.amp_release_rate = rel;
      m_proph->m_sound_param_as[sound].val_s.filt_release_rate = rel;
   }
   if(p.loop)
   {
      m_proph->m_sound_param_as[sound].val_s.sample_status |= 0x03;      // sustain loop + release loop
      m_proph->setSustainLoopStart(sound, 0);
      m_proph->setSustainLoopEnd(sound, n - 1);
      m_proph->setReleaseLoopStart(sound, 0);
      m_proph->setReleaseLoopEnd(sound, n - 1);
   }
   (void)r;
}

void WaveDesigner::onSend()
{
   stopPlayback();
   rerender();
   if(m_words.empty()) return;
   writeSample(m_sound, m_p, m_words, m_r);
   m_proph->updateStructsFromParamBytes();
   m_main->updateGUI();
   m_main->resetWaveViewZoom();
   m_main->updateWaveView();
   EndModal(wxID_OK);
}

// Automap: one sample per key zone, rendered at the zone's centre pitch, in consecutive slots of this bank,
// with the high keys set in Map 1 so the whole keyboard is covered.
void WaveDesigner::onAutomap()
{
   stopPlayback();
   collect();
   const int bank_first = (m_sound / 8) * 8;
   const int slots = bank_first + 8 - m_sound;                  // slots from here to the end of this bank
   wxDialog dlg(this, wxID_ANY, wxT("Automap keyboard"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE);
   dlg.SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxFlexGridSizer *g = new wxFlexGridSizer(2, 10, 14);
   wxChoice *cStart = new wxChoice(&dlg, wxID_ANY, wxDefaultPosition, wxSize(170, -1));
   static const int starts[4] = { 24, 36, 48, 60 };
   for(int i = 0; i < 4; i++) { char nm[16]; WD::noteName(starts[i], nm, sizeof(nm)); cStart->Append(wxString::FromUTF8(nm)); }
   cStart->SetSelection(1);
   wxChoice *cWidth = new wxChoice(&dlg, wxID_ANY, wxDefaultPosition, wxSize(170, -1));
   cWidth->Append(wxT("1 octave (12 keys)")); cWidth->Append(wxT("half octave (6 keys)")); cWidth->Append(wxT("2 octaves (24 keys)")); cWidth->Append(wxT("a third (4 keys)"));
   cWidth->SetSelection(0);
   wxChoice *cZones = new wxChoice(&dlg, wxID_ANY, wxDefaultPosition, wxSize(170, -1));
   for(int z = 1; z <= slots; z++) cZones->Append(wxString::Format(wxT("%d"), z));
   cZones->SetSelection(std::min(5, slots) - 1);
   ThemedCheckBox *cStereo = new ThemedCheckBox(&dlg, wxID_ANY, wxT("Stereo: bank A = left output, bank B = right"), wxDefaultPosition, wxSize(330, 24), 0);
   ThemedSlider *sWidth = new ThemedSlider(&dlg, wxID_ANY, 50, 0, 100, wxDefaultPosition, wxSize(170, 40), wxSL_HORIZONTAL | wxSL_LABELS);
   auto row = [&](const wxString &l, wxWindow *w) { g->Add(new wxStaticText(&dlg, wxID_ANY, l), 0, wxALIGN_CENTER_VERTICAL | wxALIGN_RIGHT); g->Add(w); };
   row(wxT("Lowest zone starts at"), cStart);
   row(wxT("Zone width (spread)"), cWidth);
   row(wxT("Number of zones"), cZones);
   row(wxT("Stereo"), cStereo);
   row(wxT("Stereo width"), sWidth);
   v->Add(g, 0, wxALL, 18);
   wxStaticText *note = new wxStaticText(&dlg, wxID_ANY, wxString::Format(wxT("Samples go into slots %d onward (this bank, up to slot %d).\nMap 1 of this bank is replaced; the root key of each zone is its centre.\nStereo makes a left/right pair per zone (slot n and n+8) and sets preset 1 to play Map 1 on the left and Map 9 on the right."), m_sound + 1, bank_first + 8), wxDefaultPosition, wxSize(420, -1));
   v->Add(note, 0, wxLEFT | wxRIGHT, 18);
   wxBoxSizer *b = new wxBoxSizer(wxHORIZONTAL);
   ThemedButton *ok = new ThemedButton(&dlg, wxID_OK, wxT("GENERATE"), wxDefaultPosition, wxSize(140, 34));
   ThemedButton *cancel = new ThemedButton(&dlg, wxID_CANCEL, wxT("CANCEL"), wxDefaultPosition, wxSize(110, 34));
   ok->Bind(wxEVT_BUTTON, [&dlg](wxCommandEvent &) { dlg.EndModal(wxID_OK); });
   cancel->Bind(wxEVT_BUTTON, [&dlg](wxCommandEvent &) { dlg.EndModal(wxID_CANCEL); });
   b->AddStretchSpacer(1); b->Add(ok, 0, wxRIGHT, 10); b->Add(cancel);
   v->Add(b, 0, wxEXPAND | wxALL, 18);
   dlg.SetSizer(v); dlg.Fit(); dlg.CentreOnParent();
   if(dlg.ShowModal() != wxID_OK) return;

   static const int widths[4] = { 12, 6, 24, 4 };
   runAutomap(starts[cStart->GetSelection()], widths[cWidth->GetSelection()], cZones->GetSelection() + 1, cStereo->GetValue(), sWidth->GetValue() / 100.0f);
   EndModal(wxID_OK);
}

void WaveDesigner::runAutomap(int start, int width, int zones, bool stereo, float stereoWidth)
{
   stopPlayback();
   collect();
   const int bank_first = stereo ? 0 : (m_sound / 8) * 8;
   const int first = stereo ? (m_sound % 8) : m_sound;          // first slot (stereo: slot within bank A, partner is +8)
   const unsigned capacity = (m_proph->getExtendedMemory() ? 256u * 1024u : 128u * 1024u) - 1u;
   unsigned each = (unsigned)(capacity * 0.96) / zones;           // memory budget per zone (each bank gets one sample per zone)
   int want = m_p.loop ? m_p.loopWords : (int)(m_p.decaySeconds * m_p.sampleRate);
   int words_each = std::min((int)each, want);

   wxBusyCursor busy;
   for(int z = 0; z < zones; z++)
   {
      WD::Params q = m_p;
      q.note = start + z * width + width / 2;                       // zone centre
      if(q.note > 120) q.note = 120;
      q.loopWords = words_each;
      q.decaySeconds = (float)words_each / q.sampleRate;
      q.width = stereoWidth;
      int hi = start + (z + 1) * width - 1;
      if(z == zones - 1) hi = std::max(hi, KEYBOARD_C1_OFFSET + 60);   // last zone reaches the top of the keyboard
      for(int side = 0; side < (stereo ? 2 : 1); side++)
      {
         q.side = side;
         WD::Result r; WD::render(q, r);
         std::vector<uint16_t> w; WD::toWords(r.data, w);
         uint8_t sound = (uint8_t)(first + z + 8 * side + (stereo ? 0 : 0));
         writeSample(sound, q, w, r);
         m_proph->m_sound_param_as[sound].val_s.transpose_map1 = 0;       // plays at its root pitch
         m_proph->m_sound_param_as[sound].val_s.hi_key_map1 = (uint8_t)hi;
      }
   }
   const int nbanks = stereo ? 2 : 1;
   for(int b = 0; b < nbanks; b++)                                      // sounds not part of the new layout leave Map 1 (Map 9 for bank B)
      for(int s = 0; s < 8; s++)
      {
         int snd = (stereo ? 0 : bank_first) + b * 8 + s;
         if(s < first || s >= first + zones)
            m_proph->m_sound_param_as[snd].val_s.transpose_map1 = SOUND_NOT_MAPPED_VALUE;
      }
   if(stereo)
   {
      // preset 1: left output plays Map 1 (half A), right output plays Map 9 (half B), layered, strict left/right
      if(!m_proph->getStereoMode()) m_proph->setStereoMode(true);
      auto &pr = m_proph->m_preset_param_as[0].val_s;
      pr.left_x_map_number = 0;  pr.left_x_map_side = 0;
      pr.right_y_map_number = 0; pr.right_y_map_side = 1;
      pr.keyboard_mode = 4;      // layer
      pr.midi_mode = 3;          // mode 3B
      pr.dyn_alloc = 0;          // dynamic allocation off: A strictly left, B strictly right
   }
   m_proph->updateParamBytesFromStruct();     // struct -> raw bytes first, otherwise the refresh below would undo the mapping
   m_proph->updateStructsFromParamBytes();
   m_main->updateGUI();
   m_main->resetWaveViewZoom();
   m_main->updateWaveView();
}
