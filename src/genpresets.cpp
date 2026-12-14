#include "types.h"
#include <wx/wx.h>
#include <random>
#include <algorithm>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "audio.h"
#include "memory.h"
#include "main.h"
#include "presetplus.h"
#include "ui.h"
#include "genpresets.h"

namespace
{
   const char *CAT_NAME[4] = { "BASS", "PAD", "LEAD", "AMBIENT" };
   const char *CAT_BLURB[4] = {
      "A low, solid bass: saw and sub with a filter that snaps open and closes.",
      "A slow, evolving pad: the tone drifts and shifts across the loop; it fades in and rings out.",
      "A cutting lead: detuned saws with a bright, snappy filter.",
      "An ambient wash: shimmering harmonics that breathe over a long loop, very slow in and out." };
   const char *ADJ[4][8] = {
      { "Rubber", "Concrete", "Deep", "Velvet", "Iron", "Smoke", "Low", "Heavy" },
      { "Glass", "Slow", "Velvet", "Moon", "Silk", "Drifting", "Warm", "Violet" },
      { "Neon", "Razor", "Sharp", "Solar", "Wire", "Hot", "Bright", "Fire" },
      { "Far", "Cold", "Deep", "Pale", "Distant", "Silent", "Still", "Hollow" } };
   const char *NOUN[4][8] = {
      { "Floor", "Sub", "Tide", "Roots", "Engine", "Ground", "Thump", "Pulse" },
      { "Drift", "Aurora", "Tide", "Garden", "Fog", "Bloom", "Sea", "Haze" },
      { "Wire", "Orbit", "Blade", "Signal", "Arc", "Star", "Edge", "Flare" },
      { "Field", "Weather", "Light", "Water", "Space", "Night", "Glass", "Air" } };
   int pick(std::mt19937 &g, int lo, int hi) { return lo + (int)(g() % (unsigned)(hi - lo + 1)); }
   float U(std::mt19937 &g, float a, float b) { return std::uniform_real_distribution<float>(a, b)(g); }
}

GenPresets::GenPresets(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio) :
   wxDialog(parent, wxID_ANY, wxT("Generative presets"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE),
   m_main(main), m_proph(proph), m_audio(audio), m_kept(false), m_cat(C_PAD), m_evolve(0.7f), m_seed(0)
{
   SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxStaticText *intro = new wxStaticText(this, wxID_ANY, wxT("Choose a kind of sound. The app designs the samples, the filter and envelopes, a keyboard map and a preset - different every time."));
   intro->Wrap(620);
   v->Add(intro, 0, wxALL, 16);

   wxBoxSizer *cats = new wxBoxSizer(wxHORIZONTAL);
   for(int c = 0; c < C_COUNT; c++)
   {
      m_cat_btn[c] = new ThemedToggleButton(this, wxID_ANY, wxString::FromUTF8(CAT_NAME[c]), wxDefaultPosition, wxSize(140, 44));
      m_cat_btn[c]->SetValue(c == m_cat);
      cats->Add(m_cat_btn[c], 0, wxRIGHT, 10);
      m_cat_btn[c]->Bind(wxEVT_TOGGLEBUTTON, [this, c](wxCommandEvent &) {
         m_cat = c; for(int i = 0; i < C_COUNT; i++) m_cat_btn[i]->SetValue(i == c);
         stop(); generate();
      });
   }
   v->Add(cats, 0, wxLEFT | wxRIGHT, 16);

   wxBoxSizer *ev = new wxBoxSizer(wxHORIZONTAL);
   ev->Add(new wxStaticText(this, wxID_ANY, wxT("How much it evolves")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
   m_evolve_slider = new ThemedSlider(this, wxID_ANY, 70, 0, 100, wxDefaultPosition, wxSize(240, 40), wxSL_HORIZONTAL | wxSL_LABELS);
   ev->Add(m_evolve_slider, 0, wxALIGN_CENTER_VERTICAL);
   v->Add(ev, 0, wxALL, 16);
   m_evolve_slider->Bind(wxEVT_SCROLL_CHANGED, [this](wxScrollEvent &) { m_evolve = m_evolve_slider->GetValue() / 100.0f; stop(); generate(); });

   m_title = new wxStaticText(this, wxID_ANY, wxEmptyString);
   m_title->SetFont(Theme::baseFont(20, true));
   v->Add(m_title, 0, wxLEFT | wxRIGHT, 16);
   m_info = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(640, 100));
   v->Add(m_info, 0, wxALL, 16);

   wxBoxSizer *where = new wxBoxSizer(wxHORIZONTAL);
   where->Add(new wxStaticText(this, wxID_ANY, wxT("Keep it as preset")), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
   m_slot = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxSize(210, -1));
   int firstFree = 0; bool found = false;
   for(int i = 0; i < 12; i++)
   {
      wxString nm = PresetNames::get(i);
      m_slot->Append(wxString::Format(wxT("%d%s"), i + 1, nm.empty() ? wxT("") : (wxT("  -  ") + nm)));
      if(!found && nm.empty()) { firstFree = i; found = true; }
   }
   m_slot->SetSelection(firstFree);
   where->Add(m_slot, 0, wxALIGN_CENTER_VERTICAL);
   v->Add(where, 0, wxLEFT | wxRIGHT | wxBOTTOM, 16);

   wxBoxSizer *b = new wxBoxSizer(wxHORIZONTAL);
   ThemedButton *gen = new ThemedButton(this, wxID_ANY, wxT("GENERATE ANOTHER"), wxDefaultPosition, wxSize(200, 40));
   m_hear = new ThemedToggleButton(this, wxID_ANY, wxT("HEAR IT"), wxDefaultPosition, wxSize(140, 40));
   m_keep = new ThemedButton(this, wxID_ANY, wxT("KEEP"), wxDefaultPosition, wxSize(130, 40));
   ThemedButton *close = new ThemedButton(this, wxID_ANY, wxT("CLOSE"), wxDefaultPosition, wxSize(110, 40));
   b->Add(gen, 0, wxRIGHT, 10); b->Add(m_hear, 0, wxRIGHT, 10); b->AddStretchSpacer(1); b->Add(m_keep, 0, wxRIGHT, 10); b->Add(close, 0);
   v->Add(b, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 16);
   gen->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { stop(); generate(); if(m_hear->GetValue()) hear(); });
   m_hear->Bind(wxEVT_TOGGLEBUTTON, [this](wxCommandEvent &) { if(m_hear->GetValue()) hear(); else stop(); });
   m_keep->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { stop(); keep(); });
   close->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { stop(); EndModal(m_kept ? wxID_OK : wxID_CANCEL); });
   Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) { stop(); e.Skip(); });
   SetSizerAndFit(v);
   Theme::apply(this);
   CentreOnParent();
   generate();
   if(const char *k = getenv("P2K_GEN_KEEP"))       // developer aid: generate the listed kinds (e.g. 0123 = bass, pad, lead, ambient), keep each, and close
      CallAfter([this, k]() {
         for(const char *c = k; *c; c++) { if(*c >= '0' && *c <= '3') { m_cat = *c - '0'; generate(); int slot = (int)(c - k); if(slot < 12) m_slot->SetSelection(slot); m_kept = false; keepQuiet(); } }
         EndModal(wxID_OK);
      });
}

GenPresets::~GenPresets() {}

void GenPresets::stop(void) { m_hear->SetValue(false); if(m_audio) m_audio->stop(); }

void GenPresets::hear(void)
{
   if(m_zones.empty()) return;
   Zone &z = m_zones[0];
   m_audio->setAudioData(&z.words[0], (uint32_t)z.words.size());
   m_audio->play(true, z.p.sampleRate);
}

// free sample memory in a bank (words)
unsigned GenPresets::freeWords(int bank) const
{
   unsigned cap = Mem::bankCapacity(m_proph), used = Mem::bankUsed(m_proph, bank);
   return used >= cap ? 0 : cap - used;
}

// designs one instrument: samples, envelopes and filter, with the randomness seeded so "Generate another" really is another
void GenPresets::generate(void)
{
   wxBusyCursor busy;
   std::random_device rd; m_seed = rd();
   std::mt19937 g(m_seed);
   const int cat = m_cat;
   const float ev = m_evolve;
   m_zones.clear();

   // memory: use at most ~85% of what is free in the better bank, shrinking the loops if it would not fit
   unsigned room = std::max(freeWords(0), freeWords(1));
   unsigned want[4] = { 12000, 44000, 14000, 60000 };
   float scale = std::min(1.0f, (float)(room * 0.85) / (float)want[cat]);
   if(scale < 0.12f) { m_info->SetLabel(wxT("There is not enough free sample memory in either bank. Delete a sample or clear a bank first.")); m_title->SetLabel(wxEmptyString); m_keep->Disable(); Layout(); return; }
   m_keep->Enable();

   struct ZSpec { int root, hi; };
   ZSpec zs[2]; int nz = 2;
   Analogue a{};
   WD::Params base;
   switch(cat)
   {
      case C_BASS:
      {
         zs[0] = { 36, 47 }; zs[1] = { 48, 96 };
         base.engine = (g() & 1) ? WD::ENG_SH101 : WD::ENG_P5;
         base.variant = base.engine == WD::ENG_SH101 ? pick(g, 0, 2) : pick(g, 0, 3);
         base.k[0] = U(g, 0.25f, 0.55f); base.k[1] = U(g, 0.2f, 0.6f); base.k[2] = U(g, 0.1f, 0.4f + 0.3f * ev); base.k[3] = U(g, 0.5f, 0.9f); base.k[4] = U(g, 0.0f, 0.3f);
         base.k[5] = U(g, 0.0f, 0.3f); base.sampleRate = 15625; base.loopWords = (int)(6000 * scale);
         a = { 0, 63, 255, pick(g, 8, 18), 1,  0, pick(g, 14, 32), pick(g, 20, 70), 10, 1,
               pick(g, 70, 110), pick(g, 20, 70), pick(g, 30, 90), pick(g, 80, 140), 25, 10, 0 };
      } break;
      case C_PAD:
      {
         zs[0] = { 48, 62 }; zs[1] = { 72, 96 };
         int e = pick(g, 0, 2);
         base.engine = WD::ENG_WAVETABLE; base.variant = e == 0 ? 2 : (e == 1 ? 1 : 4);          // glass / vox / pulse morph
         base.k[0] = U(g, 0.2f, 0.7f); base.k[1] = U(g, 0.3f, 0.8f); base.k[2] = 0.3f + 0.65f * ev; base.k[3] = U(g, 0.3f, 0.7f); base.k[4] = U(g, 0.0f, 0.5f);
         base.k[5] = 0; base.sampleRate = 15625; base.loopWords = (int)(22000 * scale);
         a = { pick(g, 26, 44), 63, 255, pick(g, 30, 50), pick(g, 38, 58),  pick(g, 20, 42), pick(g, 44, 62), pick(g, 120, 210), pick(g, 30, 50), 30,
               pick(g, 110, 170), pick(g, 10, 45), pick(g, 20, 70), pick(g, 110, 200), 0, 0, pick(g, -10, 10) };
      } break;
      case C_LEAD:
      {
         zs[0] = { 60, 71 }; zs[1] = { 84, 96 };
         base.engine = (g() & 1) ? WD::ENG_P5 : WD::ENG_SH101;
         base.variant = base.engine == WD::ENG_P5 ? 3 : pick(g, 0, 1);
         base.k[0] = U(g, 0.5f, 0.85f); base.k[1] = U(g, 0.2f, 0.6f); base.k[2] = U(g, 0.0f, 0.3f + 0.4f * ev); base.k[3] = U(g, 0.2f, 0.55f); base.k[4] = U(g, 0.3f, 0.7f);
         base.k[5] = U(g, 0.0f, 0.25f); base.sampleRate = 31250; base.loopWords = (int)(7000 * scale);
         a = { pick(g, 0, 3), 63, 255, pick(g, 10, 16), 1,  0, pick(g, 20, 35), pick(g, 100, 160), 12, 1,
               pick(g, 120, 180), pick(g, 30, 90), pick(g, 40, 80), pick(g, 80, 130), 30, 20, pick(g, -10, 0) };
      } break;
      default:   // ambient
      {
         zs[0] = { 48, 62 }; zs[1] = { 72, 96 };
         base.engine = WD::ENG_SPECTRAL;
         base.k[0] = U(g, 0.35f, 0.6f); base.k[1] = U(g, 0.2f, 0.9f); base.k[2] = 0.35f + 0.6f * ev; base.k[3] = U(g, 0.35f, 0.8f); base.k[4] = U(g, 0.3f, 0.7f);
         base.k[5] = 0; base.sampleRate = 15625; base.loopWords = (int)(30000 * scale);
         WD::presetBars(pick(g, 4, 6), base.bars);                                           // vowel, glass or choir
         for(int h = 0; h < WD::NUM_BARS; h++) base.bars[h] = std::min(1.0f, base.bars[h] * U(g, 0.6f, 1.25f));
         a = { pick(g, 40, 56), 63, 255, pick(g, 50, 61), pick(g, 52, 62),  pick(g, 34, 52), pick(g, 50, 62), pick(g, 90, 170), pick(g, 46, 60), 40,
               pick(g, 90, 150), pick(g, 10, 40), pick(g, -30, 50), pick(g, 60, 140), 0, 0, 0 };
      } break;
   }
   base.loop = true;
   base.loopWords = std::max(2048, base.loopWords);
   m_a = a;
   for(int i = 0; i < nz; i++)
   {
      Zone z; z.p = base; z.p.note = zs[i].root; z.hi = zs[i].hi;
      if(cat == C_PAD || cat == C_AMBIENT) { z.p.k[2] = std::min(1.0f, base.k[2] + 0.06f * i); z.p.k[3] = std::min(1.0f, base.k[3] + 0.08f * i); }
      WD::render(z.p, z.r);
      WD::toWords(z.r.data, z.words);
      m_zones.push_back(z);
   }
   m_name = wxString::Format(wxT("%s %s"), wxString::FromUTF8(ADJ[cat][g() & 7]), wxString::FromUTF8(NOUN[cat][g() & 7]));
   refreshInfo();
}

void GenPresets::refreshInfo(void)
{
   unsigned total = 0; for(auto &z : m_zones) total += (unsigned)z.words.size();
   m_title->SetLabel(m_name);
   wxString eng = wxString::FromUTF8(WD::engineName(m_zones[0].p.engine));
   if(m_zones[0].p.engine != WD::ENG_SPECTRAL) eng += wxT(" ") + wxString::FromUTF8(WD::variantName(m_zones[0].p.engine, m_zones[0].p.variant));
   m_info->SetLabel(wxString::FromUTF8(CAT_BLURB[m_cat]) + wxString::Format(wxT("\n\n%d samples (%s), %.1f KW in all, loops of %.1f s at %.1f kHz.\nVolume attack %d, release %d.  Filter cutoff %d, resonance %d."),
      (int)m_zones.size(), eng, total / 1024.0, (double)m_zones[0].words.size() / m_zones[0].p.sampleRate, m_zones[0].p.sampleRate / 1000.0, m_a.aAtt, m_a.aRel, m_a.cutoff / 2, m_a.reson / 2));
   m_info->Wrap(640);
   Layout();
}

void GenPresets::writeSample(uint8_t sound, const Zone &z)
{
   uint32_t n = (uint32_t)z.words.size();
   char nm[16]; WD::noteName(z.p.note, nm, sizeof(nm));
   wxString name = m_name.Upper() + wxT(" ") + wxString::FromUTF8(nm);
   m_proph->setSampleName(name.mb_str(), sound);
   m_proph->setSampleData(sound, const_cast<uint16_t*>(&z.words[0]), n, z.p.sampleRate);
   auto &v = m_proph->m_sound_param_as[sound].val_s;
   v.root_key = (uint8_t)z.p.note;
   v.sample_status |= 0x03;                                  // sustain loop + release loop over the whole (seamless) sample
   m_proph->setSustainLoopStart(sound, 0); m_proph->setSustainLoopEnd(sound, n - 1);
   m_proph->setReleaseLoopStart(sound, 0); m_proph->setReleaseLoopEnd(sound, n - 1);
   const Analogue &a = m_a;
   auto clamp = [](int x, int lo, int hi) { return (uint8_t)std::max(lo, std::min(hi, x)); };
   v.amp_attack_rate = clamp(a.aAtt, 0, 62); v.amp_decay_rate = clamp(a.aDec, 1, 63); v.amp_sustain_level = clamp(a.aSus, 0, 255);
   v.amp_release_rate = clamp(a.aRel, 1, 63); v.amp_2nd_release_rate = clamp(a.aRel2, 1, 63);
   v.filt_attack_rate = clamp(a.fAtt, 0, 62); v.filt_decay_rate = clamp(a.fDec, 1, 63); v.filt_sustain_level = clamp(a.fSus, 0, 255);
   v.filt_release_rate = clamp(a.fRel, 1, 63); v.filt_2nd_release_rate = clamp(a.fRel2, 1, 63);
   unsigned t = (unsigned)(clamp(a.cutoff, 0, 255) * 128 + 127); v.filt_cutoff[1] = t & 0xff; v.filt_cutoff[0] = (t & 0xff00) >> 8;
   t = (unsigned)(clamp(a.reson, 0, 255) * 64 + 63); v.filt_resonance[1] = t & 0xff; v.filt_resonance[0] = (t & 0xff00) >> 8;
   v.filt_env_amount = (uint8_t)(std::max(-127, std::min(127, a.envAmt)) + 0x80);
   v.filt_key_tracking = clamp(a.keyTrack, 0, 255);
   v.amp_peak_vel_sensitivity = (uint8_t)(std::max(-127, std::min(127, a.velVol)) + 0x80);
   v.filt_peak_vel_sensitivity = (uint8_t)(std::max(-127, std::min(127, a.velFilt)) + 0x80);
   v.attack_vel_sensitivity = (uint8_t)(std::max(-127, std::min(127, a.velAtt)) + 0x80);
}

// writes the samples into free slots of one bank, builds a keyboard map for them, and sets the chosen preset to play it
void GenPresets::keep(void) { keepImpl(true); }
void GenPresets::keepQuiet(void) { keepImpl(false); }

void GenPresets::keepImpl(bool say)
{
   if(m_zones.empty()) return;
   unsigned need = 0; for(auto &z : m_zones) need += (unsigned)z.words.size();
   // a bank with room and enough empty slots, bank A first
   int bank = -1;
   for(int b = 0; b < 2 && bank < 0; b++)
   {
      int empty = 0; for(int s = 0; s < 8; s++) if(!m_proph->getSampleWords((uint8_t)(b * 8 + s))) empty++;
      if(freeWords(b) >= need && empty >= (int)m_zones.size()) bank = b;
   }
   if(bank < 0)
   {
      wxMessageBox(wxT("There is no bank with enough free memory and empty slots for this sound. Delete a sample or press Generate again for a smaller one."), wxT("No room"), wxOK | wxICON_INFORMATION, this);
      return;
   }
   // a map of that bank that nothing uses yet
   int f = -1;
   for(int m = 0; m < 8 && f < 0; m++)
   {
      bool used = false;
      for(int s = 0; s < 8; s++) if((&m_proph->m_sound_param_as[bank * 8 + s].val_s.transpose_map1)[m] != SOUND_NOT_MAPPED_VALUE) used = true;
      if(!used) f = m;
   }
   if(f < 0) { wxMessageBox(wxT("Every map of that bank already has sounds in it. Free one first."), wxT("No free map"), wxOK | wxICON_INFORMATION, this); return; }

   std::vector<int> slots;
   for(int s = 0; s < 8 && slots.size() < m_zones.size(); s++) if(!m_proph->getSampleWords((uint8_t)(bank * 8 + s))) slots.push_back(bank * 8 + s);
   for(size_t i = 0; i < m_zones.size(); i++)
   {
      writeSample((uint8_t)slots[i], m_zones[i]);
      auto &v = m_proph->m_sound_param_as[slots[i]].val_s;
      (&v.transpose_map1)[f] = 0;                                       // plays at its root pitch
      (&v.hi_key_map1)[f] = (uint8_t)m_zones[i].hi;
      (&v.relative_mix_map1)[f] = 255;
   }
   const int p = m_slot->GetSelection();
   auto &pr = m_proph->m_preset_param_as[p].val_s;
   pr.left_x_map_number = (uint8_t)f; pr.left_x_map_side = (uint8_t)bank;
   pr.keyboard_mode = 3;                                                // left map only
   PresetNames::set(p, m_name);
   m_proph->updateParamBytesFromStruct();
   m_proph->updateStructsFromParamBytes();
   m_main->updateGUI();
   m_main->resetWaveViewZoom();
   m_main->updateWaveView();
   m_kept = true;
   if(say) wxMessageBox(wxString::Format(wxT("Kept as preset %d, \"%s\": samples in slots %d-%d (bank %c), keyboard map %c.\n\nPress Generate again for another sound, or Close."),
                p + 1, m_name, slots.front() + 1, slots.back() + 1, bank ? wxT('B') : wxT('A'), wxT("123456789ABCDEFG")[f + bank * 8]), wxT("Kept"), wxOK | wxICON_INFORMATION, this);
   // the slot list shows the new name; next free slot is offered
   for(int i = 0; i < 12; i++) { wxString nm = PresetNames::get(i); m_slot->SetString(i, wxString::Format(wxT("%d%s"), i + 1, nm.empty() ? wxT("") : (wxT("  -  ") + nm))); }
}
