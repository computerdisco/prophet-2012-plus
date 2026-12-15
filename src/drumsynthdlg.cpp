#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <random>
#include <algorithm>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "audio.h"
#include "scope.h"
#include "drumsynthdlg.h"

// the laser scope of the whole hit
class DrumScope : public wxControl
{
public:
   DrumScope(wxWindow *parent, const std::vector<float> *data) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(720, 190), wxBORDER_NONE), m_d(data)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(720, 190));
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) {
         wxAutoBufferedPaintDC dc(this);
         wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
         if(!gc) return;
         double W = GetClientSize().x, H = GetClientSize().y;
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
         Scope::glass(gc, 0, 0, W, H, 4, 16);
         if(m_d && m_d->size() > 8)
         {
            double cy = H / 2, amp = H / 2 - 8;
            wxGraphicsPath top = gc->CreatePath(), bot = gc->CreatePath(), body = gc->CreatePath();
            int n = (int)m_d->size(); bool first = true;
            for(int x = 0; x < (int)W; x++)
            {
               int i0 = (int)((double)x * n / W), i1 = std::max(i0 + 1, (int)((double)(x + 1) * n / W));
               float mn = 1, mx = -1; for(int i = i0; i < i1 && i < n; i++) { mn = std::min(mn, (*m_d)[i]); mx = std::max(mx, (*m_d)[i]); }
               double ya = cy - mx * amp, yb = cy - mn * amp; if(yb - ya < 1) yb = ya + 1;
               body.MoveToPoint(x + 0.5, ya); body.AddLineToPoint(x + 0.5, yb);
               if(first) { top.MoveToPoint(x + 0.5, ya); bot.MoveToPoint(x + 0.5, yb); first = false; } else { top.AddLineToPoint(x + 0.5, ya); bot.AddLineToPoint(x + 0.5, yb); }
            }
            gc->SetPen(wxPen(wxColour(0x20, 0xff, 0x50, 36), 1)); gc->StrokePath(body);
            Scope::beam(gc, top, Scope::laser()); Scope::beam(gc, bot, Scope::laser());
            gc->SetFont(Theme::baseFont(11, false), Theme::mutedText());
            gc->DrawText(wxString::Format(wxT("%.2f s"), (double)n / DS::RATE), 8, H - 20);
         }
         delete gc;
      });
   }
private:
   const std::vector<float> *m_d;
};

DrumSynthDlg::DrumSynthDlg(wxWindow *parent, Audio *audio, int pad, const DS::Params *start) :
   wxDialog(parent, wxID_ANY, wxString::Format(wxT("Synthesise a drum hit  -  pad %d"), pad + 1), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE),
   m_audio(audio), m_pad(pad), m_accepted(false), m_building(true), m_roll(1)
{
   SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxBoxSizer *styles = new wxBoxSizer(wxHORIZONTAL);
   for(int s = 0; s < DS::ST_COUNT; s++)
   {
      m_style[s] = new ThemedToggleButton(this, wxID_ANY, wxString::FromUTF8(DS::styleName(s)), wxDefaultPosition, wxSize(98, 30));
      styles->Add(m_style[s], 0, wxRIGHT, 8);
      m_style[s]->Bind(wxEVT_TOGGLEBUTTON, [this, s](wxCommandEvent &) { m_p.style = s; setType(m_p.type, false); });
   }
   v->Add(styles, 0, wxLEFT | wxRIGHT | wxTOP, 14);
   wxGridSizer *row = new wxGridSizer(0, 7, 8, 8);
   for(int t = 0; t < DS::T_COUNT; t++)
   {
      m_type[t] = new ThemedToggleButton(this, wxID_ANY, wxString::FromUTF8(DS::typeName(t)), wxDefaultPosition, wxSize(98, 34));
      row->Add(m_type[t], 0);
      m_type[t]->Bind(wxEVT_TOGGLEBUTTON, [this, t](wxCommandEvent &) { setType(t, false); });
   }
   v->Add(row, 0, wxALL, 14);
   m_scope = new DrumScope(this, &m_data);
   v->Add(m_scope, 0, wxLEFT | wxRIGHT, 14);

   wxBoxSizer *sl = new wxBoxSizer(wxHORIZONTAL);
   for(int i = 0; i < DS::NUM_MACROS; i++)
   {
      wxBoxSizer *col = new wxBoxSizer(wxVERTICAL);
      m_macro[i] = new ThemedSlider(this, wxID_ANY, 50, 0, 100, wxDefaultPosition, wxSize(56, 140), wxSL_VERTICAL | wxSL_INVERSE | wxSL_LABELS);
      m_macro_label[i] = new wxStaticText(this, wxID_ANY, wxT("-"), wxDefaultPosition, wxSize(110, -1), wxALIGN_CENTRE_HORIZONTAL | wxST_NO_AUTORESIZE);
      col->Add(m_macro[i], 0, wxALIGN_CENTER_HORIZONTAL); col->Add(m_macro_label[i], 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 4);
      sl->Add(col, 1, wxALL, 4);
      m_macro[i]->Bind(wxEVT_SCROLL_CHANGED, [this](wxScrollEvent &) { if(!m_building) rerender(true); });
      m_macro[i]->Bind(wxEVT_SCROLL_THUMBRELEASE, [this](wxScrollEvent &) { if(!m_building) rerender(true); });
   }
   v->Add(sl, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 14);
   m_info = new wxStaticText(this, wxID_ANY, wxEmptyString);
   v->Add(m_info, 0, wxALL, 14);

   wxBoxSizer *b = new wxBoxSizer(wxHORIZONTAL);
   ThemedButton *hear = new ThemedButton(this, wxID_ANY, wxT("HEAR IT"), wxDefaultPosition, wxSize(130, 38));
   ThemedButton *rnd = new ThemedButton(this, wxID_ANY, wxT("RANDOMISE"), wxDefaultPosition, wxSize(150, 38));
   rnd->SetToolTip(wxT("A new random hit of this kind. Press again for another."));
   ThemedButton *send = new ThemedButton(this, wxID_ANY, wxString::Format(wxT("SEND TO PAD %d"), pad + 1), wxDefaultPosition, wxSize(190, 38));
   ThemedButton *close = new ThemedButton(this, wxID_ANY, wxT("CLOSE"), wxDefaultPosition, wxSize(110, 38));
   m_voice = new ThemedButton(this, wxID_ANY, wxT("VOICE 1 OF 4"), wxDefaultPosition, wxSize(150, 38));
   m_voice->SetToolTip(wxT("Steps through four differently built voices of this drum (SYN style)."));
   m_voice->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { if(m_p.style != DS::ST_SYN) { if(DS::measuredVoices(m_p)) { m_p.model = (m_p.model + 1) % 2; show(); } }
      else if(m_p.type < DS::T_808) { m_p.model = (m_p.model + 1) % DS::NUM_MODELS; show(); } });
   b->Add(hear, 0, wxRIGHT, 10); b->Add(m_voice, 0, wxRIGHT, 10); b->Add(rnd, 0, wxRIGHT, 10); b->AddStretchSpacer(1); b->Add(send, 0, wxRIGHT, 10); b->Add(close);
   v->Add(b, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 14);
   hear->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { play(); });
   rnd->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { setType(m_p.type, true); });
   send->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_audio->stop(); m_accepted = true; EndModal(wxID_OK); });
   close->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_audio->stop(); EndModal(wxID_CANCEL); });
   Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) { m_audio->stop(); e.Skip(); });
   SetSizerAndFit(v);
   Theme::apply(this);
   CentreOnParent();
   m_building = false;
   if(start) { m_p = *start; show(); }
   else setType(DS::T_KICK, false);
}

void DrumSynthDlg::refreshLabels(void)
{
   for(int i = 0; i < DS::NUM_MACROS; i++) m_macro_label[i]->SetLabel(wxString::FromUTF8(DS::macroLabel(m_p.type, i)));
}

void DrumSynthDlg::setType(int type, bool randomise)
{
   if(randomise) DS::randomise(type, ++m_roll + (unsigned)wxGetLocalTimeMillis().GetLo(), m_p); else { const int keep = type == m_p.type ? m_p.model : 0; DS::defaults(type, m_p); m_p.model = keep; }
   m_p.type = type;
   show();
}

// puts m_p on the controls, then draws and plays it
void DrumSynthDlg::show(void)
{
   m_building = true;
   for(int t = 0; t < DS::T_COUNT; t++) m_type[t]->SetValue(t == m_p.type);
   for(int s = 0; s < DS::ST_COUNT; s++) m_style[s]->SetValue(s == m_p.style);
   for(int i = 0; i < DS::NUM_MACROS; i++) m_macro[i]->SetValue((int)(m_p.k[i] * 100 + 0.5f));
   refreshLabels();
   const bool voices = m_p.style == DS::ST_SYN && m_p.type < DS::T_808;
   const bool two = DS::measuredVoices(m_p);
   m_voice->Enable(voices || two);
   m_voice->SetLabel(two ? wxString::Format(wxT("VOICE %d OF 2"), m_p.model % 2 + 1) :
      voices ? wxString::Format(wxT("VOICE %d OF %d"), m_p.model + 1, DS::NUM_MODELS) : wxString(wxT("ONE VOICE")));
   m_building = false;
   rerender(true);
}

void DrumSynthDlg::collect(void) { for(int i = 0; i < DS::NUM_MACROS; i++)
   if(m_macro[i]->GetValue() != (int)(m_p.k[i] * 100 + 0.5f)) m_p.k[i] = m_macro[i]->GetValue() / 100.0f; }   // untouched sliders keep their exact value

void DrumSynthDlg::rerender(bool audition)
{
   collect();
   DS::render(m_p, m_data);
   DS::toWords(m_data, m_words);
   m_name = wxString::Format(wxT("%s %s %03u"), wxString::FromUTF8(DS::styleName(m_p.style)), wxString::FromUTF8(DS::typeName(m_p.type)), m_p.seed % 1000);
   m_info->SetLabel(wxString::Format(wxT("%s: %.2f s, %d words at 44.1 kHz. The Drums tab picks the Prophet rate and trims the tail to fit memory when you build the kit."), wxString::FromUTF8(DS::typeName(m_p.type)), (double)m_data.size() / DS::RATE, (int)m_data.size()));
   m_info->Wrap(720);
   m_scope->Refresh();
   if(audition) play();
}

void DrumSynthDlg::play(void)
{
   if(m_words.empty()) return;
   m_audio->stop();
   m_audio->setAudioData(&m_words[0], (uint32_t)m_words.size());
   m_audio->play(false, DS::RATE);
}
