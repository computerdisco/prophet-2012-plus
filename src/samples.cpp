#include "types.h"


#include <wx/wx.h>
#include <wx/dirdlg.h>
#include <wx/filename.h>
#include <vector>
#include <functional>
#include <wx/string.h>
#include <wx/file.h>
#include <wx/spinctrl.h>
#include <memory>
#include <wx/tokenzr.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include "theme.h"

#include "GUILayout.h"
#include "samples.h"
#include "memory.h"
#include "main.h"
#include "stopwatch.h"
#include "proph2000.h"
#include "wave.h"
#include "loadsample.h"
#include "audio.h"
#include "wavegenconfig.h"
#include "wavegen.h"
#include "logger.h"
#include "sampleview.h"
#include "importassistant.h"
#include "wavedesigner.h"
#include "themedbutton.h"
#include "theme.h"
#include <wx/textdlg.h>



// the memory legend: a flat keycap-style badge with the text centred both ways
class MemBadge : public wxControl
{
public:
   std::function<void()> onClick;
   MemBadge(wxWindow *parent, const wxFont &f) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(210, 30), wxBORDER_NONE), m_font(f), m_col(Theme::accentColour(Theme::ACCENT_SLATE)), m_hover(false)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(210, 30));
      SetCursor(wxCursor(wxCURSOR_HAND));
      SetToolTip(wxT("Click to change the memory size (standard 256KW or the 512KW expansion)."));
      Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent &) { if(onClick) onClick(); });
      Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent &) { m_hover = true; Refresh(false); });
      Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) { m_hover = false; Refresh(false); });
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) {
         wxAutoBufferedPaintDC dc(this);
         wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
         if(!gc) return;
         double W = GetClientSize().x, H = GetClientSize().y;
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
         gc->SetBrush(wxBrush(m_hover ? m_col.ChangeLightness(112) : m_col)); gc->DrawRectangle(2, 1, W - 4, H - 2);
         if(m_hover) { gc->SetBrush(*wxTRANSPARENT_BRUSH); gc->SetPen(wxPen(wxColour(0xf4, 0xf4, 0xf0), 1)); gc->DrawRectangle(2.5, 1.5, W - 5, H - 3); }
         gc->SetFont(m_font, wxColour(0x10, 0x12, 0x16));
         double tw, th; gc->GetTextExtent(m_text, &tw, &th);
         gc->DrawText(m_text, (W - tw) / 2, (H - th) / 2);
         delete gc;
      });
   }
   void set(const wxString &t, const wxColour &c) { m_text = t; m_col = c; Refresh(false); }
private:
   wxFont m_font; wxColour m_col; wxString m_text; bool m_hover;
};

Samples::Samples(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, Audio *audio, WaveGen *wavegen, Logger *log) :
   SamplesPanel(parent),
   m_topframe(topframe), m_proph(proph), m_audio(audio), m_wavegen(wavegen), m_log(log), m_view(NULL), m_sel_label(NULL), m_mem_label(NULL), m_mem_badge(NULL), m_designer(NULL), m_send_btn(NULL)
{
//   uint8_t i;

#ifndef USE_PORT_AUDIO
   m_play_wave = NULL;
#endif
    
#ifdef __WXMAC__
    m_staticText1110->SetLabel("Bank A");
    m_staticText11101->SetLabel("Bank B");
#endif

   buildOverview();

   //updateGUI();

   m_load_smp_dlg = new LoadSampleDlg(this, wxDefaultPosition, 600, 500, m_topframe, m_proph, m_audio, m_log);

#if 0
   Wave myWave;
   if(myWave.load("a.wav"))
   {
      m_proph->setSampleData(0, myWave.getSampleData(), myWave.getSampleWords(), myWave.getSampleRate());
      updateGUI();
   }

#endif
}


// ---------------------------------------------------------------------------------------------
// Overview UI: memory map + table + one action bar, replacing the 16 rows of identical buttons.
// The generated per-sample controls stay alive (hidden): their data and event handlers are reused.
// ---------------------------------------------------------------------------------------------
void Samples::buildOverview(void)
{
   wxSizer *top = GetSizer();
   top->ShowItems(false);

   m_view = new SampleView(this);
   wxBoxSizer *col = new wxBoxSizer(wxVERTICAL);       // view + action bar: one column that stretches with the window
   col->Add(m_view, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 8);

   wxBoxSizer *bar = new wxBoxSizer(wxHORIZONTAL);
   wxFont lf(15, wxFONTFAMILY_SWISS, wxFONTSTYLE_ITALIC, wxFONTWEIGHT_BOLD, false, wxT("Avenir Next Condensed"));
   if(!lf.IsOk() || !lf.GetFaceName().Contains(wxT("Condensed")))
      lf = Theme::baseFont(13, true);
   m_sel_label = new wxStaticText(this, wxID_ANY, wxT("SAMPLE 1"), wxDefaultPosition, wxSize(80, -1));
   m_sel_label->SetFont(lf);
   m_sel_label->SetForegroundColour(Theme::LEGEND);
   bar->Add(m_sel_label, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);

   static const char *labels[5] = { "Play", "Delete", "Import", "Export", "Waveform Gen" };
   for(int k = 0; k < 5; k++)
   {
      m_act[k] = new ThemedButton(this, wxID_ANY, wxString::FromUTF8(labels[k]), wxDefaultPosition, wxSize(104, 30));
      bar->Add(m_act[k], 1, wxRIGHT, 8);
      m_act[k]->Bind(wxEVT_BUTTON, [this, k](wxCommandEvent &)
      {
         int s = m_view->selected();
         if(s < 0) return;
         switch(k)
         {
            case 0: play((uint8_t)s); break;
            case 1: deleteSound((uint8_t)s); break;
            case 2: load((uint8_t)s); break;
            case 3: save((uint8_t)s); break;
            case 4: generate((uint8_t)s); break;
         }
      });
   }
   // same gap between every button
   // same as Transfer > Transfer to Prophet (the menu item stays); the button follows the menu item's enabled state
   m_send_btn = new ThemedButton(this, wxID_ANY, wxT("Send to Prophet"), wxDefaultPosition, wxSize(104, 30));
   m_send_btn->Bind(wxEVT_BUTTON, [this](wxCommandEvent &)
   {
      wxMessageDialog dlg(this, wxT("Send everything to the Prophet?"), wxT("Send to Prophet"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION);
      dlg.SetExtendedMessage(wxT("All samples, sounds, maps and presets in the editor replace what is in the Prophet's memory.\nThe transfer takes a few minutes."));
      dlg.SetYesNoLabels(wxT("Send"), wxT("Cancel"));
      if(dlg.ShowModal() == wxID_YES)
         m_topframe->OnTx2Prophet();
   });
   bar->Add(m_send_btn, 1, wxRIGHT, 8);
   // reset the editor to a clean, blank state (same as File > Discard): all samples, sounds, maps and presets back to defaults
   ThemedButton *clear = new ThemedButton(this, wxID_ANY, wxT("Clear memory"), wxDefaultPosition, wxSize(104, 30));
   clear->Bind(wxEVT_BUTTON, [this](wxCommandEvent &)
   {
      wxMessageDialog dlg(this, wxT("Clear the sample memory?"), wxT("Clear memory"), wxYES_NO | wxNO_DEFAULT | wxICON_WARNING);
      dlg.SetExtendedMessage(wxT("All 16 samples, sounds, maps and presets in the editor are reset to a blank, ready-to-use state.\n\n"
                                 "The Prophet itself is not changed until you use Transfer > Transfer to Prophet."));
      dlg.SetYesNoLabels(wxT("Clear"), wxT("Cancel"));
      if(dlg.ShowModal() == wxID_YES)
         m_topframe->OnDiscard();
   });
   bar->Add(clear, 1, wxRIGHT, 8);
   if(getenv("P2K_EXPORT_ALL_DIR"))                                       // developer aid: export every sample into that folder a few seconds after start
   {
      wxTimer *tm = new wxTimer(this); Bind(wxEVT_TIMER, [this](wxTimerEvent &) { wxCommandEvent e; OnSaveAll(e); }, tm->GetId()); tm->StartOnce(6000);
   }
   ThemedButton *all = new ThemedButton(this, wxID_ANY, wxT("Export all"), wxDefaultPosition, wxSize(104, 30));
   all->SetToolTip(wxT("Save every sample as a WAV file, into a folder you choose. Works for samples loaded from a disk image or read from the Prophet."));
   all->Bind(wxEVT_BUTTON, [this](wxCommandEvent &e) { OnSaveAll(e); });
   bar->Add(all, 1);
   m_save_all = all;
   col->Add(bar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, 12);
   {
      wxBoxSizer *ms = new wxBoxSizer(wxHORIZONTAL);
      ms->AddSpacer(90);                              // lines the legend up with the first button (label width + gap)
      m_mem_badge = new MemBadge(this, lf);           // condensed italic caps, like the key legends
      m_mem_badge->onClick = [this]() { m_topframe->askMemory(); };   // click the legend to change the size
      ms->Add(m_mem_badge, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 14);
      m_mem_label = new wxStaticText(this, wxID_ANY, wxEmptyString);
      {
         { wxFont f2 = lf; f2.SetStyle(wxFONTSTYLE_NORMAL); f2.SetWeight(wxFONTWEIGHT_MEDIUM); m_mem_label->SetFont(f2); }
         m_mem_label->SetForegroundColour(Theme::mutedText());
      }
      ms->Add(m_mem_label, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 10);
      col->Add(ms, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);
   }
   top->Add(col, 1, wxALIGN_CENTER_HORIZONTAL);
   Bind(wxEVT_SIZE, [this, col](wxSizeEvent &e) {
      int w = std::max(620, std::min(1500, e.GetSize().GetWidth() - 24));
      col->SetMinSize(wxSize(w, -1));
      Layout();
      if(m_mem_badge && m_act[0])   // the legend is exactly two buttons wide (under Play and Delete)
      {
         int bw = 2 * m_act[0]->GetSize().GetWidth() + 8;
         if(m_mem_badge->GetMinSize().GetWidth() != bw) { m_mem_badge->SetMinSize(wxSize(bw, 30)); Layout(); }
      }
      if(m_save_all && m_chg_btn)   // Change memory is the same size as every other button
      {
         m_chg_btn->SetMinSize(wxSize(std::max(104, m_save_all->GetSize().GetWidth()), 30));
         Layout();
      }
      e.Skip();
   });

   m_view->onSelect = [this](int) { updateActions(); };
   m_view->onMove = [this](int a, int b) { moveSample(a, b); };
   m_view->onActivate = [this](int s)           // double click: an empty slot imports, a sample opens in the editor
   {
      if(!m_view->info(s).words) { load((uint8_t)s); return; }
      m_topframe->openSampleEditor((uint8_t)s);
   };
   updateActions();
   Layout();
}

void Samples::setSendEnabled(bool on)
{
   if(m_send_btn) m_send_btn->Enable(on);
}

void Samples::updateActions(void)
{
   if(!m_view || !m_sel_label) return;
   int s = m_view->selected();
   bool has = s >= 0;
   bool filled = has && m_view->info(s).words;
   m_sel_label->SetLabel(has ? wxString::Format(wxT("SAMPLE %d"), s + 1) : wxString(wxT("NO SAMPLE")));
   m_act[0]->Enable(filled);   // play
   m_act[1]->Enable(filled);   // delete
   m_act[2]->Enable(has);      // import
   m_act[3]->Enable(filled);   // export
   m_act[4]->Enable(has);      // generate
   // a button that is greyed out says why
   const wxString pick = wxT("Click a sample in the list first."), empty = wxT("This slot is empty: import or generate a sample first.");
   m_act[0]->SetToolTip(filled ? wxString(wxT("Play the selected sample.")) : (has ? empty : pick));
   m_act[1]->SetToolTip(filled ? wxString(wxT("Delete the selected sample (Backspace). Cmd-Z brings it back.")) : (has ? empty : pick));
   m_act[2]->SetToolTip(has ? wxString(wxT("Import sound files into the selected slot. Pick several to import a multisample.")) : pick);
   m_act[3]->SetToolTip(filled ? wxString(wxT("Save the selected sample as a WAV file.")) : (has ? empty : pick));
   m_act[4]->SetToolTip(has ? wxString(wxT("Design a new waveform for the selected slot.")) : pick);
}

void Samples::updateOverview(void)
{
   if(!m_view) return;
   std::vector<SampleView::Info> infos(16);
   for(int i = 0; i < 16; i++)
   {
      infos[i].words = m_proph->getSampleWords(i);
      infos[i].name = wxString::FromUTF8(m_proph->getSampleName(i));
      if(infos[i].words)
      {
         switch(m_proph->getSampleRate(i))
         {
            case Proph2000::SR_15625HZ: infos[i].rate_hz = 15625; break;
            case Proph2000::SR_31250HZ: infos[i].rate_hz = 31250; break;
            case Proph2000::SR_41667HZ: infos[i].rate_hz = 41667; break;
         }
      }
   }
   m_view->setData(infos, Mem::bankCapacity(m_proph));
   if(m_mem_label)
   {
      bool ext = m_proph->getExtendedMemory();
      m_mem_label->SetLabel(ext ? wxT("Two banks of 256K words each (banks A and B). Click the badge to change it.")
                                : wxT("Two banks of 128K words each (banks A and B). Click the badge to change it."));
      m_mem_badge->set(ext ? wxT("MEMORY  512KW  EXPANDED") : wxT("MEMORY  256KW  STANDARD"), ext ? Theme::accentColour(Theme::ACCENT_TEAL) : wxColour(0xd0, 0x8a, 0x2a));
      if(m_sel_label) { wxFont f2 = m_sel_label->GetFont(); f2.SetStyle(wxFONTSTYLE_NORMAL); f2.SetWeight(wxFONTWEIGHT_MEDIUM); m_mem_label->SetFont(f2); }
   }
   updateActions();
}

Samples::~Samples()
{
#ifndef USE_PORT_AUDIO
   if(m_play_wave)
   {
      delete m_play_wave;
   }
#endif
   delete m_load_smp_dlg;
}

void Samples::updateGUI(void)
{
   uint8_t i;
   wxString str;
   uint32_t t_u32;

   if(m_proph->getSampleName(0)[0] != 0)
   {
      m_sample_name1->SetValue(m_proph->getSampleName(0));
   }
   else
   {
      m_sample_name1->SetValue("");
   }

   if(m_proph->getSampleName(1)[0] != 0)
   {
      m_sample_name2->SetValue(m_proph->getSampleName(1));
   }
   else
   {
      m_sample_name2->SetValue("");
   }

   if(m_proph->getSampleName(2)[0] != 0)
   {
      m_sample_name3->SetValue(m_proph->getSampleName(2));
   }
   else
   {
      m_sample_name3->SetValue("");
   }

   if(m_proph->getSampleName(3)[0] != 0)
   {
      m_sample_name4->SetValue(m_proph->getSampleName(3));
   }
   else
   {
      m_sample_name4->SetValue("");
   }

   if(m_proph->getSampleName(4)[0] != 0)
   {
      m_sample_name5->SetValue(m_proph->getSampleName(4));
   }
   else
   {
      m_sample_name5->SetValue("");
   }

   if(m_proph->getSampleName(5)[0] != 0)
   {
      m_sample_name6->SetValue(m_proph->getSampleName(5));
   }
   else
   {
      m_sample_name6->SetValue("");
   }

   if(m_proph->getSampleName(6)[0] != 0)
   {
      m_sample_name7->SetValue(m_proph->getSampleName(6));
   }
   else
   {
      m_sample_name7->SetValue("");
   }

   if(m_proph->getSampleName(7)[0] != 0)
   {
      m_sample_name8->SetValue(m_proph->getSampleName(7));
   }
   else
   {
      m_sample_name8->SetValue("");
   }

   if(m_proph->getSampleName(8)[0] != 0)
   {
      m_sample_name9->SetValue(m_proph->getSampleName(8));
   }
   else
   {
      m_sample_name9->SetValue("");
   }

   if(m_proph->getSampleName(9)[0] != 0)
   {
      m_sample_name10->SetValue(m_proph->getSampleName(9));
   }
   else
   {
      m_sample_name10->SetValue("");
   }

   if(m_proph->getSampleName(10)[0] != 0)
   {
      m_sample_name11->SetValue(m_proph->getSampleName(10));
   }
   else
   {
      m_sample_name11->SetValue("");
   }

   if(m_proph->getSampleName(11)[0] != 0)
   {
      m_sample_name12->SetValue(m_proph->getSampleName(11));
   }
   else
   {
      m_sample_name12->SetValue("");
   }

   if(m_proph->getSampleName(12)[0] != 0)
   {
      m_sample_name13->SetValue(m_proph->getSampleName(12));
   }
   else
   {
      m_sample_name13->SetValue("");
   }

   if(m_proph->getSampleName(13)[0] != 0)
   {
      m_sample_name14->SetValue(m_proph->getSampleName(13));
   }
   else
   {
      m_sample_name14->SetValue("");
   }

   if(m_proph->getSampleName(14)[0] != 0)
   {
      m_sample_name15->SetValue(m_proph->getSampleName(14));
   }
   else
   {
      m_sample_name15->SetValue("");
   }

   if(m_proph->getSampleName(15)[0] != 0)
   {
      m_sample_name16->SetValue(m_proph->getSampleName(15));
   }
   else
   {
      m_sample_name16->SetValue("");
   }

   if(m_proph->getSampleWords(0) == 0)
   {
      m_sample_name1->Disable();
   }
   else
   {
      m_sample_name1->Enable();
   }

   if(m_proph->getSampleWords(1) == 0)
   {
      m_sample_name2->Disable();
   }
   else
   {
      m_sample_name2->Enable();
   }

   if(m_proph->getSampleWords(2) == 0)
   {
      m_sample_name3->Disable();
   }
   else
   {
      m_sample_name3->Enable();
   }

   if(m_proph->getSampleWords(3) == 0)
   {
      m_sample_name4->Disable();
   }
   else
   {
      m_sample_name4->Enable();
   }

   if(m_proph->getSampleWords(4) == 0)
   {
      m_sample_name5->Disable();
   }
   else
   {
      m_sample_name5->Enable();
   }

   if(m_proph->getSampleWords(5) == 0)
   {
      m_sample_name6->Disable();
   }
   else
   {
      m_sample_name6->Enable();
   }

   if(m_proph->getSampleWords(6) == 0)
   {
      m_sample_name7->Disable();
   }
   else
   {
      m_sample_name7->Enable();
   }

   if(m_proph->getSampleWords(7) == 0)
   {
      m_sample_name8->Disable();
   }
   else
   {
      m_sample_name8->Enable();
   }

   if(m_proph->getSampleWords(8) == 0)
   {
      m_sample_name9->Disable();
   }
   else
   {
      m_sample_name9->Enable();
   }

   if(m_proph->getSampleWords(9) == 0)
   {
      m_sample_name10->Disable();
   }
   else
   {
      m_sample_name10->Enable();
   }

   if(m_proph->getSampleWords(10) == 0)
   {
      m_sample_name11->Disable();
   }
   else
   {
      m_sample_name11->Enable();
   }

   if(m_proph->getSampleWords(11) == 0)
   {
      m_sample_name12->Disable();
   }
   else
   {
      m_sample_name12->Enable();
   }

   if(m_proph->getSampleWords(12) == 0)
   {
      m_sample_name13->Disable();
   }
   else
   {
      m_sample_name13->Enable();
   }

   if(m_proph->getSampleWords(13) == 0)
   {
      m_sample_name14->Disable();
   }
   else
   {
      m_sample_name14->Enable();
   }

   if(m_proph->getSampleWords(14) == 0)
   {
      m_sample_name15->Disable();
   }
   else
   {
      m_sample_name15->Enable();
   }

   if(m_proph->getSampleWords(15) == 0)
   {
      m_sample_name16->Disable();
   }
   else
   {
      m_sample_name16->Enable();
   }

   str.sprintf(wxT("%d"), m_proph->getSampleWords(0));
   m_sample_words1->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(1));
   m_sample_words2->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(2));
   m_sample_words3->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(3));
   m_sample_words4->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(4));
   m_sample_words5->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(5));
   m_sample_words6->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(6));
   m_sample_words7->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(7));
   m_sample_words8->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(8));
   m_sample_words9->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(9));
   m_sample_words10->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(10));
   m_sample_words11->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(11));
   m_sample_words12->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(12));
   m_sample_words13->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(13));
   m_sample_words14->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(14));
   m_sample_words15->SetValue(str);

   str.sprintf(wxT("%d"), m_proph->getSampleWords(15));
   m_sample_words16->SetValue(str);

   m_sample_rate1->SetValue(getSampleRateText(0));
   m_sample_rate2->SetValue(getSampleRateText(1));
   m_sample_rate3->SetValue(getSampleRateText(2));
   m_sample_rate4->SetValue(getSampleRateText(3));
   m_sample_rate5->SetValue(getSampleRateText(4));
   m_sample_rate6->SetValue(getSampleRateText(5));
   m_sample_rate7->SetValue(getSampleRateText(6));
   m_sample_rate8->SetValue(getSampleRateText(7));
   m_sample_rate9->SetValue(getSampleRateText(8));
   m_sample_rate10->SetValue(getSampleRateText(9));
   m_sample_rate11->SetValue(getSampleRateText(10));
   m_sample_rate12->SetValue(getSampleRateText(11));
   m_sample_rate13->SetValue(getSampleRateText(12));
   m_sample_rate14->SetValue(getSampleRateText(13));
   m_sample_rate15->SetValue(getSampleRateText(14));
   m_sample_rate16->SetValue(getSampleRateText(15));

   t_u32 = 0;
   uint16_t percentage;
   bool overloaded = false;

   for(i = 0; i < 8; i++)
   {
      t_u32 += m_proph->getSampleWords(i);
   }
   if(m_proph->getExtendedMemory())
   {
      percentage = (uint16_t)((t_u32 * 100) / (MAX_SAMPLE_BANK_WORDS_EXTENDED - 1));
   }
   else
   {
      percentage = (uint16_t)((t_u32 * 100) / (MAX_SAMPLE_BANK_WORDS_UNEXTENDED - 1));
   }
   m_a_memory_usage->SetValue(percentage);
   if(percentage > 100)
   {
      m_a_memory_usage_txt->SetBackgroundColour(wxColour(255, 0, 0));
      overloaded = true;
   }
   else
   {
      m_a_memory_usage_txt->SetBackgroundColour(wxColour(255, 255, 255));
   }
   str.sprintf(wxT("%d%%"), percentage);
   m_a_memory_usage_txt->SetValue(str);

   t_u32 = 0;
   for(i = 8; i < 16; i++)
   {
      t_u32 += m_proph->getSampleWords(i);
   }
   if(m_proph->getExtendedMemory())
   {
      percentage = (uint16_t)((t_u32 * 100) / (MAX_SAMPLE_BANK_WORDS_EXTENDED - 1));
   }
   else
   {
      percentage = (uint16_t)((t_u32 * 100) / (MAX_SAMPLE_BANK_WORDS_UNEXTENDED - 1));
   }
   m_b_memory_usage->SetValue(percentage);
   if(percentage > 100)
   {
      m_b_memory_usage_txt->SetBackgroundColour(wxColour(255, 0, 0));
      overloaded = true;
   }
   else
   {
      m_b_memory_usage_txt->SetBackgroundColour(wxColour(255, 255, 255));
   }
   str.sprintf(wxT("%d%%"), percentage);
   m_b_memory_usage_txt->SetValue(str);

   updateOverview();
   m_topframe->enableTransfer2ProphetControls(!overloaded);
}

wxString Samples::getSampleRateText(uint8_t sound)
{
   wxString str;
   if(m_proph->getSampleWords(sound))
   {
      switch(m_proph->getSampleRate(sound))
      {
         case Proph2000::SR_15625HZ:
            str = wxT("15.625kHz");
            break;
         case Proph2000::SR_31250HZ:
            str = wxT("31.250kHz");
            break;
         case Proph2000::SR_41667HZ:
            str = wxT("41.667kHz");
            break;
         default:
            str = wxT("INVALID");
            break;
      }
   }
   else
   {
      str = wxT("");
   }

   return str;
}

void Samples::play(uint8_t sound)
{
   if(m_proph->getSampleWords(sound))
   {
      uint32_t samplerate;

#ifndef USE_PORT_AUDIO
      if(m_play_wave)
      {
         delete m_play_wave;
      }
#endif

      switch(m_proph->getSampleRate(sound))
      {
         case Proph2000::SR_15625HZ:
            samplerate = 15625;
            break;
         case Proph2000::SR_31250HZ:
            samplerate = 31250;
            break;
         case Proph2000::SR_41667HZ:
            samplerate = 41667;
            break;
         default:
            samplerate = 41667;
            break;
      }

#ifndef USE_PORT_AUDIO
      m_play_wave = new Wave(m_proph->getSampleData(sound), m_proph->getSampleWords(sound), samplerate);
      PlaySound((LPCSTR)m_play_wave->getResourceData(), NULL, SND_MEMORY);
#endif
#ifdef USE_PORT_AUDIO
      if(m_proph->getStereoMode())
      {
         if(sound < 8)
         {
            m_audio->setStereoAudioData(m_proph->getSampleData(sound), m_proph->getSampleData(sound + 8), m_proph->getSampleWords(sound));
         }
         else
         {
            m_audio->setStereoAudioData(m_proph->getSampleData(sound - 8), m_proph->getSampleData(sound), m_proph->getSampleWords(sound));
         }
      }
      else
      {
         m_audio->setAudioData(m_proph->getSampleData(sound), m_proph->getSampleWords(sound));
      }
      m_audio->play(false, samplerate);
#endif
   }
}

void Samples::OnPlay1(wxCommandEvent &event)
{
   play(0);
}

void Samples::OnPlay2(wxCommandEvent &event)
{
   play(1);
}

void Samples::OnPlay3(wxCommandEvent &event)
{
   play(2);
}

void Samples::OnPlay4(wxCommandEvent &event)
{
   play(3);
}

void Samples::OnPlay5(wxCommandEvent &event)
{
   play(4);
}

void Samples::OnPlay6(wxCommandEvent &event)
{
   play(5);
}

void Samples::OnPlay7(wxCommandEvent &event)
{
   play(6);
}

void Samples::OnPlay8(wxCommandEvent &event)
{
   play(7);
}

void Samples::OnPlay9(wxCommandEvent &event)
{
   play(8);
}

void Samples::OnPlay10(wxCommandEvent &event)
{
   play(9);
}

void Samples::OnPlay11(wxCommandEvent &event)
{
   play(10);
}

void Samples::OnPlay12(wxCommandEvent &event)
{
   play(11);
}

void Samples::OnPlay13(wxCommandEvent &event)
{
   play(12);
}

void Samples::OnPlay14(wxCommandEvent &event)
{
   play(13);
}

void Samples::OnPlay15(wxCommandEvent &event)
{
   play(14);
}

void Samples::OnPlay16(wxCommandEvent &event)
{
   play(15);
}

void Samples::load(uint8_t sound)
{
   wxFileDialog fd(this, wxT("Choose sound files (pick several to import a multisample)"), wxEmptyString, wxEmptyString,
                   wxT("Sound files (*.wav;*.aif;*.aiff;*.sf2)|*.wav;*.WAV;*.aif;*.AIF;*.aiff;*.AIFF;*.aifc;*.sf2;*.SF2"), wxFD_OPEN | wxFD_MULTIPLE);
   if(fd.ShowModal() != wxID_OK) return;
   wxArrayString files; fd.GetPaths(files);
   importFiles(files, sound);
}

void Samples::devImport(void)
{
   if(const char *f = getenv("P2K_IMPORT_FILE"))
   {
      wxArrayString files; wxStringTokenizer tk(wxString::FromUTF8(f), wxT(":"));
      while(tk.HasMoreTokens()) files.Add(tk.GetNextToken());
      importFiles(files, 0);
   }
}

// one file: the detailed window (trim points, channel). Several: the multisample assistant.
void Samples::importFiles(const wxArrayString &files, uint8_t sound)
{
   if(files.IsEmpty()) return;
   int first = -1;
   if(files.GetCount() == 1 || m_proph->getStereoMode())
   {
      m_load_smp_dlg->show(sound, files[0]);
   }
   else
   {
      ImportAssistant dlg(this, m_topframe, m_proph, m_log, files, sound);
      dlg.ShowModal();
      if(dlg.done()) first = dlg.firstSlot();
   }
   updateGUI();
   m_topframe->resetWaveViewZoom();
   m_topframe->updateWaveView();
   m_topframe->updateGUI();
   if(first >= 0)
   {
      m_view->select(first);               // land on the first new sample, ready to edit
      updateActions();
   }
#ifdef __WXMAC__
    m_topframe->refreshNotebook();
#endif
}

void Samples::OnLoad1(wxCommandEvent &event)
{
   load(0);
}

void Samples::OnLoad2(wxCommandEvent &event)
{
   load(1);
}

void Samples::OnLoad3(wxCommandEvent &event)
{
   load(2);
}

void Samples::OnLoad4(wxCommandEvent &event)
{
   load(3);
}

void Samples::OnLoad5(wxCommandEvent &event)
{
   load(4);
}

void Samples::OnLoad6(wxCommandEvent &event)
{
   load(5);
}

void Samples::OnLoad7(wxCommandEvent &event)
{
   load(6);
}

void Samples::OnLoad8(wxCommandEvent &event)
{
   load(7);
}

void Samples::OnLoad9(wxCommandEvent &event)
{
   load(8);
}

void Samples::OnLoad10(wxCommandEvent &event)
{
   load(9);
}

void Samples::OnLoad11(wxCommandEvent &event)
{
   load(10);
}

void Samples::OnLoad12(wxCommandEvent &event)
{
   load(11);
}

void Samples::OnLoad13(wxCommandEvent &event)
{
   load(12);
}

void Samples::OnLoad14(wxCommandEvent &event)
{
   load(13);
}

void Samples::OnLoad15(wxCommandEvent &event)
{
   load(14);
}

void Samples::OnLoad16(wxCommandEvent &event)
{
   load(15);
}

void Samples::save(uint8_t sound)
{
   if(m_proph->getSampleWords(sound))
   {
      wxFileDialog outdialog(this,
                     wxT("Save wave file"),
                     wxEmptyString,
                     wxEmptyString,
                     wxT("Wave files (*.wav)|*.wav"),
                     wxFD_SAVE|wxFD_OVERWRITE_PROMPT);
      if (outdialog.ShowModal() == wxID_OK)
      {
         wxString filen = outdialog.GetPath();
         if(filen.find(wxT(".wav")) == wxString::npos)
         {
            filen += wxT(".wav");
         }

         if(!m_proph->saveWave(sound, filen.mb_str()))
         {
            wxMessageDialog edialog(this, wxT("Could not save wave file"), wxT("Error"));
            edialog.ShowModal();
         }
      }
   }
}

void Samples::OnSave1(wxCommandEvent &event)
{
   save(0);
}

void Samples::OnSave2(wxCommandEvent &event)
{
   save(1);
}

void Samples::OnSave3(wxCommandEvent &event)
{
   save(2);
}

void Samples::OnSave4(wxCommandEvent &event)
{
   save(3);
}

void Samples::OnSave5(wxCommandEvent &event)
{
   save(4);
}

void Samples::OnSave6(wxCommandEvent &event)
{
   save(5);
}

void Samples::OnSave7(wxCommandEvent &event)
{
   save(6);
}

void Samples::OnSave8(wxCommandEvent &event)
{
   save(7);
}

void Samples::OnSave9(wxCommandEvent &event)
{
   save(8);
}

void Samples::OnSave10(wxCommandEvent &event)
{
   save(9);
}

void Samples::OnSave11(wxCommandEvent &event)
{
   save(10);
}

void Samples::OnSave12(wxCommandEvent &event)
{
   save(11);
}

void Samples::OnSave13(wxCommandEvent &event)
{
   save(12);
}

void Samples::OnSave14(wxCommandEvent &event)
{
   save(13);
}

void Samples::OnSave15(wxCommandEvent &event)
{
   save(14);
}

void Samples::OnSave16(wxCommandEvent &event)
{
   save(15);
}

int Samples::selectedSlot(void) const { return m_view ? std::max(0, m_view->selected()) : 0; }

bool Samples::deleteSelected(void) { return m_view && m_view->selected() >= 0 && deleteSlot(m_view->selected()); }

bool Samples::renameSelected(void)
{
   int s = m_view ? m_view->selected() : -1;
   if(s < 0 || !m_view->info(s).words) return false;
   wxTextEntryDialog dlg(this, wxString::Format(wxT("Name of sample %d:"), s + 1), wxT("Rename sample"), wxString::FromUTF8(m_proph->getSampleName(s)));
   if(dlg.ShowModal() == wxID_OK)
   {
      m_proph->setSampleName(dlg.GetValue().mb_str(), s);
      updateGUI();
   }
   return true;
}

// drag a sample onto another slot: it moves there with its sound settings and loop points (a swap if the slot holds one). One undoable step.
// Maps and presets keep pointing at the slot NUMBERS, so a map that used sound 3 now plays whatever is in slot 3.
bool Samples::moveSample(int from, int to)
{
   if(from < 0 || from > 15 || to < 0 || to > 15 || from == to || !m_proph->getSampleWords((uint8_t)from)) return false;
   if(m_proph->getStereoMode()) { wxMessageBox(wxT("Stereo mode pairs the samples. Switch it off to rearrange them."), wxT("Move sample"), wxOK | wxICON_INFORMATION, this); return false; }
   // each bank must still have room after the exchange
   int bf = from < 8 ? 0 : 1, bt = to < 8 ? 0 : 1;
   if(bf != bt)
   {
      int wf = (int)m_proph->getSampleWords((uint8_t)from), wt = (int)m_proph->getSampleWords((uint8_t)to), cap = (int)Mem::bankCapacity(m_proph);
      if((int)Mem::bankUsed(m_proph, bf) - wf + wt > cap || (int)Mem::bankUsed(m_proph, bt) - wt + wf > cap)
      {
         wxMessageBox(wxT("That does not fit: the other bank has not got enough room for it."), wxT("Move sample"), wxOK | wxICON_INFORMATION, this);
         return false;
      }
   }
   Proph2000 *p = m_proph; uint8_t a = (uint8_t)from, b = (uint8_t)to;
   m_topframe->beginUndoStep([p, a, b]() { p->swapSamples(a, b, false); }, [p, a, b]() { p->swapSamples(a, b, false); });   // the settings come back with the undo snapshot; only the audio is exchanged here
   p->swapSamples(a, b, true);
   if(p->onParamsChanged) p->onParamsChanged();
   updateGUI();
   m_view->select(to);
   return true;
}

// deletes a sample (and its stereo partner), as one undoable step that brings the audio back
bool Samples::deleteSlot(int sound)
{
   if(sound < 0 || sound > 15 || !m_proph->getSampleWords((uint8_t)sound)) return false;
   std::vector<uint8_t> slots; slots.push_back((uint8_t)sound);
   if(m_proph->getStereoMode()) slots.push_back((uint8_t)(sound < 8 ? sound + 8 : sound - 8));
   auto backups = std::make_shared<std::vector<Proph2000::SampleBackup>>();
   for(uint8_t s : slots) backups->push_back(m_proph->backupSample(s));
   Proph2000 *p = m_proph;
   m_topframe->beginUndoStep(
      [p, slots, backups]() { for(size_t i = 0; i < slots.size(); i++) p->restoreSample(slots[i], (*backups)[i]); },
      [p, slots]() { for(uint8_t s : slots) { p->setSampleName("", s); p->deleteSample(s); } });
   deleteSound((uint8_t)sound);
   return true;
}

void Samples::deleteSound(uint8_t sound)
{
   if(m_proph->getStereoMode())
   {
      if(sound < 8)
      {
         m_proph->setSampleName("", sound);
         m_proph->deleteSample(sound);
         m_proph->setSampleName("", sound + 8);
         m_proph->deleteSample(sound + 8);
      }
      else
      {
         m_proph->setSampleName("", sound - 8);
         m_proph->deleteSample(sound - 8);
         m_proph->setSampleName("", sound);
         m_proph->deleteSample(sound);
      }
   }
   else
   {
      m_proph->setSampleName("", sound);
      m_proph->deleteSample(sound);
   }
   updateGUI();
   m_topframe->resetWaveViewZoom();
   m_topframe->updateWaveView();
#ifdef __WXMAC__
    m_topframe->refreshNotebook();
#endif
}

void Samples::OnDelete1(wxCommandEvent &event)
{
   deleteSound(0);
}

void Samples::OnDelete2(wxCommandEvent &event)
{
   deleteSound(1);
}

void Samples::OnDelete3(wxCommandEvent &event)
{
   deleteSound(2);
}

void Samples::OnDelete4(wxCommandEvent &event)
{
   deleteSound(3);
}

void Samples::OnDelete5(wxCommandEvent &event)
{
   deleteSound(4);
}

void Samples::OnDelete6(wxCommandEvent &event)
{
   deleteSound(5);
}

void Samples::OnDelete7(wxCommandEvent &event)
{
   deleteSound(6);
}

void Samples::OnDelete8(wxCommandEvent &event)
{
   deleteSound(7);
}

void Samples::OnDelete9(wxCommandEvent &event)
{
   deleteSound(8);
}

void Samples::OnDelete10(wxCommandEvent &event)
{
   deleteSound(9);
}

void Samples::OnDelete11(wxCommandEvent &event)
{
   deleteSound(10);
}

void Samples::OnDelete12(wxCommandEvent &event)
{
   deleteSound(11);
}

void Samples::OnDelete13(wxCommandEvent &event)
{
   deleteSound(12);
}

void Samples::OnDelete14(wxCommandEvent &event)
{
   deleteSound(13);
}

void Samples::OnDelete15(wxCommandEvent &event)
{
   deleteSound(14);
}

void Samples::OnDelete16(wxCommandEvent &event)
{
   deleteSound(15);
}

// Every sample as a WAV file in a folder you choose, named "01 NAME.wav" (also for samples that came from a disk image).
void Samples::OnSaveAll(wxCommandEvent &event)
{
   int count = 0; for(uint8_t i = 0; i < 16; i++) if(m_proph->getSampleWords(i)) count++;
   if(!count) { wxMessageBox(wxT("There are no samples to export yet."), wxT("Export all"), wxOK | wxICON_INFORMATION, this); return; }
   wxString folder;
   if(const char *env = getenv("P2K_EXPORT_ALL_DIR")) folder = wxString::FromUTF8(env);                 // developer aid: no dialogs
   else { wxDirDialog dd(this, wxT("Choose a folder for the WAV files (one per sample)"), wxEmptyString, wxDD_DEFAULT_STYLE | wxDD_NEW_DIR_BUTTON);
          if(dd.ShowModal() != wxID_OK) return; folder = dd.GetPath(); }
   auto fileFor = [&](uint8_t i) {
      wxString n = wxString::FromUTF8(m_proph->getSampleName(i)); for(size_t k = 0; k < n.length(); k++) if(n[k] == '/' || n[k] == ':' || n[k] == '\\' || n[k] < 32) n[k] = '-';
      n.Trim().Trim(false); if(n.IsEmpty()) n = wxT("sample");
      return folder + wxFileName::GetPathSeparator() + wxString::Format(wxT("%02d %s.wav"), i + 1, n); };
   int exist = 0; for(uint8_t i = 0; i < 16; i++) if(m_proph->getSampleWords(i) && wxFileExists(fileFor(i))) exist++;
   if(exist && !getenv("P2K_EXPORT_ALL_DIR") && wxMessageBox(wxString::Format(wxT("%d file%s with these names already exist%s in that folder. Replace %s?"), exist, exist == 1 ? wxT("") : wxT("s"), exist == 1 ? wxT("s") : wxT(""), exist == 1 ? wxT("it") : wxT("them")), wxT("Export all"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;
   int done = 0, failed = 0;
   for(uint8_t i = 0; i < 16; i++) if(m_proph->getSampleWords(i)) { if(m_proph->saveWave(i, fileFor(i).mb_str())) done++; else failed++; }
   if(getenv("P2K_EXPORT_ALL_DIR")) { fprintf(stderr, "export all: %d done, %d failed\n", done, failed); return; }
   wxMessageBox(failed ? wxString::Format(wxT("Exported %d sample%s; %d could not be written."), done, done == 1 ? wxT("") : wxT("s"), failed)
                       : wxString::Format(wxT("Exported %d sample%s as WAV files to:\n%s"), done, done == 1 ? wxT("") : wxT("s"), folder), wxT("Export all"), wxOK | (failed ? wxICON_WARNING : wxICON_INFORMATION), this);
}

void Samples::testAutomap(int start, int width, int zones, bool stereo)
{
   if(!m_designer) m_designer = new WaveDesigner(this, m_topframe, m_proph, m_audio, m_wavegen);
   m_designer->setSound(0);
   m_designer->runAutomap(start, width, zones, stereo, 0.6f);
   updateGUI();
}

void Samples::generate(uint8_t sound)
{
   if(!m_designer)
      m_designer = new WaveDesigner(this, m_topframe, m_proph, m_audio, m_wavegen);
   m_designer->setSound(sound);
   m_designer->ShowModal();
#ifdef __WXMAC__
    m_topframe->refreshNotebook();
#endif
}

void Samples::OnGenerate1(wxCommandEvent &event)
{
   generate(0);
}

void Samples::OnGenerate2(wxCommandEvent &event)
{
   generate(1);
}

void Samples::OnGenerate3(wxCommandEvent &event)
{
   generate(2);
}

void Samples::OnGenerate4(wxCommandEvent &event)
{
   generate(3);
}

void Samples::OnGenerate5(wxCommandEvent &event)
{
   generate(4);
}

void Samples::OnGenerate6(wxCommandEvent &event)
{
   generate(5);
}

void Samples::OnGenerate7(wxCommandEvent &event)
{
   generate(6);
}

void Samples::OnGenerate8(wxCommandEvent &event)
{
   generate(7);
}

void Samples::OnGenerate9(wxCommandEvent &event)
{
   generate(8);
}

void Samples::OnGenerate10(wxCommandEvent &event)
{
   generate(9);
}

void Samples::OnGenerate11(wxCommandEvent &event)
{
   generate(10);
}

void Samples::OnGenerate12(wxCommandEvent &event)
{
   generate(11);
}

void Samples::OnGenerate13(wxCommandEvent &event)
{
   generate(12);
}

void Samples::OnGenerate14(wxCommandEvent &event)
{
   generate(13);
}

void Samples::OnGenerate15(wxCommandEvent &event)
{
   generate(14);
}

void Samples::OnGenerate16(wxCommandEvent &event)
{
   generate(15);
}

void Samples::setSampleName(wxTextCtrl *ctrl, uint8_t sample_id)
{
   m_proph->setSampleName(ctrl->GetValue().char_str(), sample_id);
}

void Samples::OnNameChange1(wxCommandEvent& event)
{
   setSampleName(m_sample_name1, 0);   
}

void Samples::OnNameChange2(wxCommandEvent& event)
{
   setSampleName(m_sample_name2, 1);   
}

void Samples::OnNameChange3(wxCommandEvent& event)
{
   setSampleName(m_sample_name3, 2);   
}

void Samples::OnNameChange4(wxCommandEvent& event)
{
   setSampleName(m_sample_name4, 3);   
}

void Samples::OnNameChange5(wxCommandEvent& event)
{
   setSampleName(m_sample_name5, 4);   
}

void Samples::OnNameChange6(wxCommandEvent& event)
{
   setSampleName(m_sample_name6, 5);   
}

void Samples::OnNameChange7(wxCommandEvent& event)
{
   setSampleName(m_sample_name7, 6);   
}

void Samples::OnNameChange8(wxCommandEvent& event)
{
   setSampleName(m_sample_name8, 7);   
}

void Samples::OnNameChange9(wxCommandEvent& event)
{
   setSampleName(m_sample_name9, 8);   
}

void Samples::OnNameChange10(wxCommandEvent& event)
{
   setSampleName(m_sample_name10, 9);   
}

void Samples::OnNameChange11(wxCommandEvent& event)
{
   setSampleName(m_sample_name11, 10);   
}

void Samples::OnNameChange12(wxCommandEvent& event)
{
   setSampleName(m_sample_name12, 11);   
}

void Samples::OnNameChange13(wxCommandEvent& event)
{
   setSampleName(m_sample_name13, 12);   
}

void Samples::OnNameChange14(wxCommandEvent& event)
{
   setSampleName(m_sample_name14, 13);   
}

void Samples::OnNameChange15(wxCommandEvent& event)
{
   setSampleName(m_sample_name15, 14);   
}

void Samples::OnNameChange16(wxCommandEvent& event)
{
   setSampleName(m_sample_name16, 15);   
}



