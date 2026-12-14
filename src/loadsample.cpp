#include "resample12.h"
#include "types.h"


#include <wx/wx.h>
#include <wx/string.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/spinctrl.h>
#include "GUILayout.h"
#include "wave.h"
#include "audiofile.h"
#include "themedbutton.h"
#include "loadsample.h"
#include "main.h"
#include "stopwatch.h"
#include "proph2000.h"
#include "wavedisp.h"
#include "audio.h"
#include "soundfontsample.h"
#include "soundfont.h"
#include "logger.h"
#include "memory.h"
#include "scan.h"

#define ZERO_CROSSING_RANGE_DELTA 10


extern "C" 
{
   #include "samplerate.h"
};


LoadSampleDlg::LoadSampleDlg(wxWindow* parent, const wxPoint& pos, int w, int h, MyPanel *topframe, Proph2000 *proph, Audio *audio,
                             Logger *log) :
   LoadSampleDialog(parent),
   m_topframe(topframe), m_proph(proph), m_sample_id(0), m_sample_words(0), m_sample_rate(0),
   m_play_wave(NULL), m_sample_data_orig_l_au16(NULL), m_sample_data_orig_r_au16(NULL), m_sample_words_orig(0), m_sample_rate_orig(0), m_old_start_point(0), m_old_end_point(0),
   m_audio(audio), m_loop_start(0), m_loop_end(2), m_root_key(255), m_log(log)
{
   m_sample_data_l_au16 = new(uint16_t[MAX_SAMPLE_WORDS_PER_MEMORY]);
   m_sample_data_r_au16 = new(uint16_t[MAX_SAMPLE_WORDS_PER_MEMORY]);
   m_wave_disp->setSampleData(m_sample_data_l_au16);
   m_soundfont = new SoundFont();

   m_src_channel->Disable();
   m_selected_sound->Disable();
   m_rootkey_txt->Disable();

   // Prophet preview: hear the original and the three sample rates one after the other, to pick the cheapest one that still sounds right
   {
      wxSizer *old = m_panel46->GetSizer();
      m_panel46->SetSizer(NULL, false);
      wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
      v->Add(old, 0, wxEXPAND);
      wxBoxSizer *r = new wxBoxSizer(wxHORIZONTAL);
      r->Add(new wxStaticText(m_panel46, wxID_ANY, wxT("Prophet preview:")), 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 8);
      static const wxChar *names[4] = { wxT("Original"), wxT("15.6 kHz"), wxT("31.25 kHz"), wxT("41.7 kHz") };
      static const wxChar *tips[4] = { wxT("The file as it came, before it is made 12-bit at a Prophet rate."), wxT("As the Prophet will hold it at 15.625 kHz: smallest, duller."),
                                       wxT("As the Prophet will hold it at 31.25 kHz."), wxT("As the Prophet will hold it at 41.667 kHz: biggest, brightest.") };
      for(int i = 0; i < 4; i++)
      {
         ThemedButton *b = new ThemedButton(m_panel46, wxID_ANY, names[i], wxDefaultPosition, wxSize(i == 0 ? 76 : 86, 28));
         b->SetToolTip(tips[i]);
         b->Bind(wxEVT_BUTTON, [this, i](wxCommandEvent &) { playAs(i); });
         r->Add(b, 0, wxRIGHT, 6);
      }
      v->Add(r, 0, wxTOP | wxBOTTOM, 4);
      m_panel46->SetSizer(v);
      m_panel46->Layout();
      v->Fit(m_panel46);
   }
}

// plays the part between START and END either as it came, or made into 12-bit words at one of the Prophet's rates
void LoadSampleDlg::playAs(int mode)
{
   if(!m_sample_words || !m_sample_data_orig_l_au16 || !m_sample_words_orig || !m_sample_rate || !m_sample_rate_orig) return;
   double t0 = (double)m_start_point->GetValue() / m_sample_words, t1 = (double)m_end_point->GetValue() / m_sample_words;
   uint32_t a = (uint32_t)(t0 * m_sample_words_orig), b = std::min<uint32_t>(m_sample_words_orig, (uint32_t)(t1 * m_sample_words_orig));
   if(b <= a + 8) return;
   m_audio->stop();
   if(mode == 0)
   {
      m_preview.assign(m_sample_data_orig_l_au16 + a, m_sample_data_orig_l_au16 + b);
      m_audio->setAudioData(&m_preview[0], (uint32_t)m_preview.size());
      m_audio->play(false, m_sample_rate_orig);
      return;
   }
   static const unsigned R[3] = { 15625, 31250, 41667 };
   unsigned rate = R[mode - 1];
   std::vector<float> in(b - a), o((size_t)((b - a) * (double)rate / m_sample_rate_orig) + 64);
   for(uint32_t i = a; i < b; i++) in[i - a] = ((int)m_sample_data_orig_l_au16[i] - 2048) / 2048.0f;
   SRC_DATA sd; memset(&sd, 0, sizeof(sd));
   sd.data_in = &in[0]; sd.data_out = &o[0]; sd.input_frames = (long)in.size(); sd.output_frames = (long)o.size(); sd.src_ratio = (double)rate / m_sample_rate_orig;
   src_simple(&sd, SRC_SINC_BEST_QUALITY, 1);
   o.resize((size_t)sd.output_frames_gen);
   m_preview.resize(o.size());
   for(size_t i = 0; i < o.size(); i++) { int w = 2048 + (int)floor(std::max(-1.0f, std::min(1.0f, o[i])) * 2047.0f + 0.5f); m_preview[i] = (uint16_t)std::max(0, std::min(4095, w)); }
   m_audio->setAudioData(&m_preview[0], (uint32_t)m_preview.size());
   m_audio->play(false, rate);
}


LoadSampleDlg::~LoadSampleDlg()
{
   delete m_soundfont;
   delete[] m_sample_data_l_au16;
   delete[] m_sample_data_r_au16;
   if(m_play_wave)
   {
      delete m_play_wave;
   }
   if(m_sample_data_orig_l_au16)
   {
      delete[] m_sample_data_orig_l_au16;
   }
   if(m_sample_data_orig_r_au16)
   {
      delete[] m_sample_data_orig_r_au16;
   }
}

void LoadSampleDlg::wavMode(void)
{
   if(m_proph->getStereoMode())
   {
      m_src_channel->Disable();
   }
   else
   {
      m_src_channel->Enable();
   }
   m_selected_sound->Disable();
   m_rootkey_txt->Disable();
   m_root_key = 255;
}

void LoadSampleDlg::soundFontMode(void)
{
   m_src_channel->Disable();
   m_selected_sound->Enable();
   m_rootkey_txt->Enable();
}



void LoadSampleDlg::show(uint8_t sample_id, const wxString &preload)
{
   wxString title;
   m_sample_id = sample_id;
   title.sprintf(wxT("Import Sample %d"), sample_id + 1);
   SetTitle(title);
   if(m_proph->getStereoMode())
   {
      m_src_channel->Hide();
   }
   else
   {
      m_src_channel->Show();
   }
   if(const char *f = getenv("P2K_IMPORT_FILE")) { if(preload.empty()) { openFile(wxString::FromUTF8(f)); } }
   if(!preload.empty()) openFile(preload);
   ShowModal();
}

// reads a WAV (or SoundFont) into the window: waveform, pitch, memory cost and suggested rate
void LoadSampleDlg::openFile(const wxString &path)
{
   m_wave_filename = path;
   wxString s = path; s.LowerCase();
   if(AudioFile::isAiff(path))                                   // AIFF: read through a plain WAV copy
   {
      wxString why, tmp = AudioFile::toTempWav(path, why);
      if(tmp.empty()) { wxMessageBox(wxString::Format(wxT("Could not read \"%s\": %s."), wxFileName(path).GetFullName(), why), wxT("Import"), wxOK | wxICON_WARNING, this); return; }
      m_wave_filename = tmp; s = tmp.Lower();
   }
   if(s.find(wxT(".wav")) != wxString::npos)
   {
      m_samplename = wxFileName(path).GetName() + wxT(".wav");
      loadWave(m_wave_filename);
      wavMode();
      detectRoot();
   }
   else
   {
      loadSoundFont(m_wave_filename);
      soundFontMode();
   }
   m_wave_disp->resetZoom();
   m_wave_disp->Refresh(true);
   m_old_end_point = m_sample_words;
   updateAdvice();
}


void LoadSampleDlg::OnLoad(wxCommandEvent &event)
{
   wxString wildcards = wxT("Sound files (*.wav;*.aif;*.aiff;*.aifc;*.sf2)|*.wav;*.WAV;*.aif;*.AIF;*.aiff;*.AIFF;*.aifc;*.sf2;*.SF2");
   wxFileDialog indialog(this, wxT("Load sound file"), wxEmptyString, wxEmptyString, wildcards, wxFD_OPEN);
   if (indialog.ShowModal() == wxID_OK)
      openFile(indialog.GetPath());
}


void LoadSampleDlg::loadSoundFont(const wxString &filename)
{
   m_soundfont->load(filename.mb_str());

   list<SoundFontSample>::const_iterator myItr = m_soundfont->getSampleList().begin();
   m_selected_sound->Clear();
   while(myItr != m_soundfont->getSampleList().end())
   {
      m_selected_sound->AppendString((*myItr).getName());
      ++myItr;
   }

   m_selected_sound->SetSelection(0);

   if(m_soundfont->getSampleList().size())
   {
      makeSoundFontActive(0);
   }
}


void LoadSampleDlg::OnSoundChange(wxCommandEvent &event)
{
   makeSoundFontActive(m_selected_sound->GetSelection());
}

void LoadSampleDlg::makeSoundFontActive(int sound)
{
   uint32_t i;
   if(sound < 0 || sound >= (int)m_soundfont->getSampleList().size()) return;
   list<SoundFontSample>::const_iterator myItr = m_soundfont->getSampleList().begin();
   for(i = 0; i < (uint32_t)sound; i++)
   {
      ++myItr;
   }

   m_sample_words_orig = (*myItr).getLength();
   m_sample_rate_orig = (*myItr).getSampleRate();

   if(m_sample_words_orig > MAX_SAMPLE_WORDS_PER_MEMORY)
   {
      m_sample_words_orig = MAX_SAMPLE_WORDS_PER_MEMORY;
   }

   if(m_sample_words_orig)
   {
      if(m_sample_data_orig_l_au16)
      {
         delete[] m_sample_data_orig_l_au16;
      }

      m_sample_data_orig_l_au16 = new(uint16_t[m_sample_words_orig]);
      for(i = 0; i < m_sample_words_orig; i++)
      {
         m_sample_data_orig_l_au16[i] = (uint16_t)(*myItr).getSampleData()[i];
      }

      if(m_proph->getStereoMode())
      {
         // sound fonts currently only imported in mono!
         if(m_sample_data_orig_r_au16)
         {
            delete[] m_sample_data_orig_r_au16;
         }

         m_sample_data_orig_r_au16 = new(uint16_t[m_sample_words_orig]);
         for(i = 0; i < m_sample_words_orig; i++)
         {
            m_sample_data_orig_r_au16[i] = (uint16_t)(*myItr).getSampleData()[i];
         }
      }
   }

   m_loop_start = (*myItr).getLoopStart();
   m_loop_end = (*myItr).getLoopEnd();
   m_root_key = (*myItr).getRootKey() + 12;

   if(m_root_key != 255)
   {
      m_rootkey_txt->SetValue(getNote(m_root_key));
   }
   else
   {
      m_rootkey_txt->SetValue("");
   }

   m_samplename = (*myItr).getName();

   convertSampleRate(m_sample_data_orig_l_au16, m_sample_data_l_au16);
}


wxString LoadSampleDlg::getNote(uint8_t number_u8)
{
   wxString retval;
   wxString t;

   switch(number_u8 % 12)
   {
      case 0:
         retval = wxT("C");
         break;
      case 1:
         retval = wxT("C#");
         break;
      case 2:
         retval = wxT("D");
         break;
      case 3:
         retval = wxT("D#");
         break;
      case 4:
         retval = wxT("E");
         break;
      case 5:
         retval = wxT("F");
         break;
      case 6:
         retval = wxT("F#");
         break;
      case 7:
         retval = wxT("G");
         break;
      case 8:
         retval = wxT("G#");
         break;
      case 9:
         retval = wxT("A");
         break;
      case 10:
         retval = wxT("A#");
         break;
      case 11:
         retval = wxT("B");
         break;
   }

   t.sprintf(wxT("%d"), (number_u8 - 24) / 12);
   retval += t;

   return retval;
}

void LoadSampleDlg::loadWave(const wxString &filename)
{
   Wave myWave(m_log);
   Wave::channel_mode_te channel_mode_e;

   if(m_proph->getStereoMode())
   {
      channel_mode_e = Wave::WAVE_LEFT;
   }
   else
   {
      switch(m_src_channel->GetSelection())
      {
         case 0:
            channel_mode_e = Wave::WAVE_BOTH;
            break;
         case 1:
            channel_mode_e = Wave::WAVE_LEFT;
            break;
         case 2:
            channel_mode_e = Wave::WAVE_RIGHT;
            break;
         default:
            channel_mode_e = Wave::WAVE_BOTH;
            break;
      }
   }

   if(myWave.load(filename.mb_str(), channel_mode_e))
   {
      uint32_t i;

      m_sample_words_orig = myWave.getSampleWords();
      m_sample_rate_orig = myWave.getSampleRate();
      m_loop_type = myWave.getLoopMode();

      if(m_sample_words_orig > MAX_SAMPLE_WORDS_PER_MEMORY)
      {
         m_sample_words_orig = MAX_SAMPLE_WORDS_PER_MEMORY;
      }

      if(m_sample_words_orig)
      {
         if(m_sample_data_orig_l_au16)
         {
            delete[] m_sample_data_orig_l_au16;
         }

         m_sample_data_orig_l_au16 = new(uint16_t[m_sample_words_orig]);
         for(i = 0; i < m_sample_words_orig; i++)
         {
            m_sample_data_orig_l_au16[i] = (uint16_t)myWave.getSampleData()[i];
         }
      }

      m_loop_start = myWave.getLoopStart();
      m_loop_end = myWave.getLoopEnd();

      convertSampleRate(m_sample_data_orig_l_au16, m_sample_data_l_au16);

      if(m_proph->getStereoMode())
      {
         if(myWave.load(filename.mb_str(), Wave::WAVE_RIGHT))
         {
            if(m_sample_words_orig)
            {
               if(m_sample_data_orig_r_au16)
               {
                  delete[] m_sample_data_orig_r_au16;
               }

               m_sample_data_orig_r_au16 = new(uint16_t[m_sample_words_orig]);
               for(i = 0; i < m_sample_words_orig; i++)
               {
                  m_sample_data_orig_r_au16[i] = (uint16_t)myWave.getSampleData()[i];
               }
            }
         }
         convertSampleRate(m_sample_data_orig_r_au16, m_sample_data_r_au16);
      }
   }
   else
   {
      m_wave_filename = wxT("");
      wxMessageBox(wxT("That sound file could not be read. It may be damaged or compressed; try saving it as a plain WAV or AIFF."), wxT("Load sound"), wxOK | wxICON_WARNING, this);
   }
}


static wxString noteName(int n)
{
   static const char *nm[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
   return wxString::Format(wxT("%s%d"), wxString::FromUTF8(nm[((n % 12) + 12) % 12]), n / 12 - 2);
}

void LoadSampleDlg::detectRoot(void)
{
   if(!m_sample_data_orig_l_au16 || !m_sample_words_orig) return;
   int n, cents; double hz; wxString why;
   if(Scan::detectPitch(m_sample_data_orig_l_au16, m_sample_words_orig, m_sample_rate_orig, n, cents, hz, why))
   {
      m_root_key = (uint8_t)std::max(12, std::min(120, n));
      m_rootkey_txt->SetValue(noteName(m_root_key) + wxT("  (auto)"));
   }
   else
   {
      m_root_key = 255;
      m_rootkey_txt->SetValue(wxT("not found"));
   }
}

// what this import will cost in sampler memory, whether it fits, and which of the Prophet's three rates it really needs
void LoadSampleDlg::updateAdvice(void)
{
   if(!m_sample_words_orig || !m_sample_rate)
   {
      m_cost_info->SetLabel(wxT("Load a sound file to see what it will cost in sampler memory."));
      m_advice_info->SetLabel(wxEmptyString);
      return;
   }
   const uint32_t words = std::max<uint32_t>(0, (uint32_t)(m_end_point->GetValue() - m_start_point->GetValue()));
   const unsigned cap = Mem::bankCapacity(m_proph);
   auto kw = [](double w) { return wxString::Format(wxT("%.1f KW"), w / 1024.0); };
   // free space in the bank (or both banks, in stereo) once this slot's old sample is replaced
   auto freeAfter = [&](int slot) -> long {
      int bank = slot / 8;
      return (long)cap - ((long)Mem::bankUsed(m_proph, bank) - (long)m_proph->getSampleWords((uint8_t)slot)) - (long)words;
   };
   long left = freeAfter(m_sample_id);
   if(m_proph->getStereoMode()) left = std::min(left, freeAfter(m_sample_id < 8 ? m_sample_id + 8 : m_sample_id - 8));
   wxString bankName = m_proph->getStereoMode() ? wxString(wxT("the banks")) : wxString::Format(wxT("Bank %c"), m_sample_id < 8 ? wxT('A') : wxT('B'));
   wxString l1 = wxString::Format(wxT("This sample takes %s at %.3f kHz. "), kw(words), m_sample_rate / 1000.0);
   if(left >= 0) l1 += wxString::Format(wxT("%s will have %s free after it."), bankName, kw(left));
   else          l1 += wxString::Format(wxT("It does NOT fit: %s is over by %s. Use a lower rate or trim it."), bankName, kw(-left));
   m_cost_info->SetLabel(l1); m_cost_info->Wrap(540);
   m_cost_info->SetForegroundColour(left >= 0 ? wxColour(0xd8, 0xd8, 0xd8) : wxColour(0xff, 0x6a, 0x5a));

   wxString l2 = wxString::Format(wxT("Size at each rate:  15.6 kHz %s   |   31.25 kHz %s   |   41.7 kHz %s"),
      kw((double)words * 15625 / m_sample_rate), kw((double)words * 31250 / m_sample_rate), kw((double)words * 41667 / m_sample_rate));
   if(m_wave_filename != wxT("") && m_wave_filename.Lower().EndsWith(wxT(".wav")))
   {
      wxString why;
      int r = Scan::suggestRate(m_sample_data_orig_l_au16, m_sample_words_orig, m_sample_rate_orig, why);
      static const char *names[3] = { "15.6 kHz", "31.25 kHz", "41.7 kHz" };
      if(r >= 0)
      {
         l2 += wxString::Format(wxT("\nSuggested: %s - %s."), wxString::FromUTF8(names[r]), why);
         int cur = m_dest_sample_rate->GetSelection();
         if(cur > r) l2 += wxString::Format(wxT(" Choosing it would save %s."), kw((double)words * (m_sample_rate - (r == 0 ? 15625 : 31250)) / m_sample_rate));
      }
   }
   m_advice_info->SetLabel(l2); m_advice_info->Wrap(540);
   m_advice_info->SetForegroundColour(wxColour(0x9a, 0xa4, 0xb4));
   Layout();
   if(GetSizer()) { GetSizer()->Fit(this); }
}

void LoadSampleDlg::OnPlay(wxCommandEvent &event)
{
   if(m_sample_words)
   {
#if 0
      if(m_play_wave)
      {
         delete m_play_wave;
      }
      m_play_wave = new Wave(m_sample_data_l_au16 + (m_start_point->GetValue() * 2), (m_end_point->GetValue() - m_start_point->GetValue()), m_sample_rate);
#endif
      if(m_proph->getStereoMode())
      {
         m_audio->setStereoAudioData(m_sample_data_l_au16 + (m_start_point->GetValue() * 2), m_sample_data_r_au16 + (m_start_point->GetValue() * 2), (m_end_point->GetValue() - m_start_point->GetValue()));
      }
      else
      {
         m_audio->setAudioData(m_sample_data_l_au16 + (m_start_point->GetValue() * 2), (m_end_point->GetValue() - m_start_point->GetValue()));
      }

      m_audio->play(false, m_sample_rate);
      //PlaySound((LPCSTR)m_play_wave->getResourceData(), NULL, SND_MEMORY);
   }
}


void LoadSampleDlg::normalize(void)
{
   uint32_t i;
   int16_t t;
   int16_t min;
   int16_t max;
   float scale;
   
   min = 0;
   max = 0;

   for(i = 0; i + 4 < m_sample_words; i++)     // (words - 4) wraps round for a file of 1-3 words
   {
      t = m_sample_data_l_au16[i] - (4096 / 2);
      if(t < min)
      {
         min = t;
      }
      if(t > max)
      {
         max = t;
      }
      if(m_proph->getStereoMode())
      {
         t = m_sample_data_r_au16[i] - (4096 / 2);
         if(t < min)
         {
            min = t;
         }
         if(t > max)
         {
            max = t;
         }
      }
   }

   //wxLogMessage("min:%d max:%d", min, max);
   min = -min;
   if(min > max)
   {
      max = min;
   }
   if(max)
   {
      scale = ((float)4095 / 2) / (float)max;
      //wxLogMessage("normalize scale: %f", scale);
      for(i = 0; i < m_sample_words; i++)
      {
         t = m_sample_data_l_au16[i] - (4096 / 2);
         t = t * scale;
         m_sample_data_l_au16[i] = t + (4096 / 2);
         if(m_proph->getStereoMode())
         {
            t = m_sample_data_r_au16[i] - (4096 / 2);
            t = t * scale;
            m_sample_data_r_au16[i] = t + (4096 / 2);
         }
      }
   }
}


void LoadSampleDlg::convertSampleRate(uint16_t *sample_data_orig_pau16, uint16_t *sample_dest_data_pau16)
{
   uint32_t i;
   float *indata;
   float *outdata;
   wxString str;

   if(m_sample_words_orig)
   {
      SRC_DATA src;

      switch(m_dest_sample_rate->GetSelection())
      {
         case 0:
            m_sample_rate = 15625;
            break;
         case 1:
            m_sample_rate = 31250;
            break;
         case 2:
            m_sample_rate = 41667;
            break;
         default:
            m_sample_rate = 41667;
            break;
      }

      str.sprintf(wxT("%d Hz"), m_sample_rate_orig);
      m_sample_rate_orig_txt->SetValue(str);

      m_loop_out_start = m_loop_start;
      m_loop_out_end = m_loop_end;

      if(m_sample_rate != m_sample_rate_orig)
      {
         double ratio = (double)m_sample_rate / (double)m_sample_rate_orig;

         m_loop_out_start = (uint32_t)((double)m_loop_out_start * ratio);
         m_loop_out_end = (uint32_t)((double)m_loop_out_end * ratio);

         std::vector<uint16_t> conv;
         resample12(sample_data_orig_pau16, m_sample_words_orig, ratio, MAX_SAMPLE_WORDS_PER_MEMORY - 1, conv);
         m_sample_words = (uint32_t)conv.size();
         if(!conv.empty()) memcpy(sample_dest_data_pau16, &conv[0], conv.size() * sizeof(uint16_t));
      }
      else
      {
         m_sample_words = m_sample_words_orig;

         if(m_sample_words >= MAX_SAMPLE_WORDS_PER_MEMORY)
         {
            m_sample_words = (MAX_SAMPLE_WORDS_PER_MEMORY - 1);
         }

         for(i = 0; i < m_sample_words; i++)
         {
            sample_dest_data_pau16[i] = (uint16_t)sample_data_orig_pau16[i];
         }
      }
#if 1
      m_start_point->SetRange(0, m_sample_words);
#else
      m_start_point->SetMax(m_sample_words);
      m_start_point->SetMin(0);
#endif
#if 1
      m_end_point->SetRange(0, m_sample_words);
#else
      m_end_point->SetMax(m_sample_words);
      m_end_point->SetMin(0);
#endif
      m_start_point->SetValue(0);
      m_end_point->SetValue(m_sample_words);

      str.sprintf(wxT("%d"), m_end_point->GetValue() - m_start_point->GetValue());
      m_sample_words_txt->SetValue(str);

      normalize();

      m_wave_disp->setSampleWords(m_sample_words);

      m_wave_disp->setStartPoint(m_start_point->GetValue());
      m_wave_disp->setEndPoint(m_end_point->GetValue());
      m_wave_disp->Refresh(true);
   }
}


void LoadSampleDlg::OnImport(wxCommandEvent &event)
{
   if(m_proph->getStereoMode())
   {
      if(m_sample_id < 8)
      {
         importSampleToSlot(m_sample_id, m_sample_data_l_au16);
         importSampleToSlot(m_sample_id + 8, m_sample_data_r_au16);
      }
      else
      {
         importSampleToSlot(m_sample_id - 8, m_sample_data_l_au16);
         importSampleToSlot(m_sample_id, m_sample_data_r_au16);
      }
   }
   else
   {
      importSampleToSlot(m_sample_id, m_sample_data_l_au16);
   }
   
   Close();
}


void LoadSampleDlg::importSampleToSlot(uint8_t sample_id, uint16_t *sample_data_pau16)
{
#if 0
   uint16_t *p;
   uint32_t i;
   int16_t t;
   float scale;
#endif

   int16_t min;
   int16_t max;

   min = 0;
   max = 0;
   uint32_t words;

   words = (m_end_point->GetValue() - m_start_point->GetValue());

   if(words > 0)
   {
      if(m_root_key != 255)
      {
         m_proph->m_sound_param_as[sample_id].val_s.root_key = m_root_key;
         m_proph->updateParamBytesFromStruct();
      }

      m_proph->setSampleName(m_samplename.char_str(), sample_id);

      m_proph->setSampleData(sample_id, sample_data_pau16 + (m_start_point->GetValue() * 2), words, m_sample_rate);

      m_proph->setReleaseLoopStart(sample_id, m_loop_out_start);
      m_proph->setReleaseLoopEnd(sample_id, m_loop_out_end);

      switch(m_loop_type)
      {
         case Wave::LOOP_BF:
            m_proph->setReleaseLoopActive(sample_id, true);
            m_proph->setReverseActive(sample_id, false);
            m_proph->setBfLoopActive(sample_id, true);
            break;
         case Wave::LOOP_NORMAL:
            m_proph->setReleaseLoopActive(sample_id, true);
            m_proph->setReverseActive(sample_id, false);
            m_proph->setBfLoopActive(sample_id, false);
            break;
         case Wave::LOOP_REVERSE:
            m_proph->setReleaseLoopActive(sample_id, true);
            m_proph->setReverseActive(sample_id, true);
            m_proph->setBfLoopActive(sample_id, false);
            break;
         case Wave::LOOP_UNDEF:
            break;
         default:
            break;
      }

#if 0
      // normalize
      p = m_proph->getSampleData(sample_id);

      for(i = 0; i < (words - 4); i++)
      {
         t = p[i] - (4096 / 2);
         if(t < min)
         {
            min = t;
         }
         if(t > max)
         {
            max = t;
         }
      }
      min = -min;
      if(min > max)
      {
         max = min;
      }
      if(max)
      {
         scale = ((float)4095 / 2) / (float)max;
         for(i = 0; i < words; i++)
         {
            t = p[i] - (4096 / 2);
            t = t * scale;
            p[i] = t + (4096 / 2);
         }
      }
#endif
   }
}


void LoadSampleDlg::OnCancel(wxCommandEvent &event)
{
   Close();
}


void LoadSampleDlg::OnDestSampleRate(wxCommandEvent &event)
{
   convertSampleRate(m_sample_data_orig_l_au16, m_sample_data_l_au16);
   if(m_proph->getStereoMode())
   {
      convertSampleRate(m_sample_data_orig_r_au16, m_sample_data_r_au16);
   }
   updateAdvice();
}


void LoadSampleDlg::OnChannelSelect(wxCommandEvent &event)
{
   if(m_wave_filename != "")
   {
      loadWave(m_wave_filename);
      detectRoot();
      m_wave_disp->Refresh(true);
      updateAdvice();
   }
}


void LoadSampleDlg::OnStartPoint(wxSpinEvent &event)
{
   wxString str;

   if( (((int32_t)m_old_start_point - (int32_t)m_start_point->GetValue()) <= 10) && (((int32_t)m_old_start_point - (int32_t)m_start_point->GetValue()) >= -10))
   {
      uint32_t t = m_start_point->GetValue();

      if(((int32_t)m_old_start_point - (int32_t)m_start_point->GetValue()) < 0)
      {
         while(((m_sample_data_l_au16[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (m_sample_data_l_au16[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && ((int32_t)t < (m_end_point->GetValue() - 1)))
         {
            t++;
         }
      }
      else
      {
         while(((m_sample_data_l_au16[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (m_sample_data_l_au16[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t > 0))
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

   m_wave_disp->setStartPoint(m_start_point->GetValue());

   m_wave_disp->Refresh(true);

   m_old_start_point = m_start_point->GetValue();
   updateAdvice();
}


void LoadSampleDlg::OnEndPoint(wxSpinEvent &event)
{
   wxString str;

   if( (((int32_t)m_old_end_point - (int32_t)m_end_point->GetValue()) <= 10) && (((int32_t)m_old_end_point - (int32_t)m_end_point->GetValue()) >= -10))
   {
      uint32_t t = m_end_point->GetValue() - 1;

      if(((int32_t)m_old_end_point - (int32_t)m_end_point->GetValue()) < 0)
      {
         while(((m_sample_data_l_au16[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (m_sample_data_l_au16[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && (t < (m_sample_words - 1)))
         {
            t++;
         }
      }
      else
      {
         while(((m_sample_data_l_au16[t] >= ((4096 / 2) + ZERO_CROSSING_RANGE_DELTA)) || (m_sample_data_l_au16[t] <= ((4096 / 2) - ZERO_CROSSING_RANGE_DELTA)))  && ((int32_t)t > (m_start_point->GetValue() + 1)))
         {
            t--;
         }
      }

      m_end_point->SetValue(t);
   }

   if(m_end_point->GetValue() <= m_start_point->GetValue())
   {
      m_end_point->SetValue(m_start_point->GetValue() + 1);
   }

   //m_start_point->SetMax(m_end_point->GetValue() - 1);

   str.sprintf(wxT("%d"), m_end_point->GetValue() - m_start_point->GetValue());
   m_sample_words_txt->SetValue(str);
   
   m_wave_disp->setEndPoint(m_end_point->GetValue());

   m_wave_disp->Refresh(true);

   m_old_end_point = m_end_point->GetValue();
   updateAdvice();
}

