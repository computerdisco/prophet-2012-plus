#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <algorithm>
#include <math.h>
#include <memory>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "themedwidgets.h"
#include "themedbutton.h"
#include "theme.h"
#include "scope.h"
#include "audio.h"
#include "memory.h"
#include "main.h"
#include "samplehost.h"
#include "recorddlg.h"

extern "C"
{
   #include "samplerate.h"
}

static const unsigned RATES[3] = { 15625, 31250, 41667 };
static const int MAX_SECONDS = 60;

static int paCallback(const void *in, void *, unsigned long frames, const PaStreamCallbackTimeInfo *, PaStreamCallbackFlags, void *user)
{
   if(in) ((RecordDlg*)user)->feed((const float*)in, frames);
   return paContinue;
}

// the take drawn as a laser envelope, with a level meter along the bottom
class RecordView : public wxControl
{
public:
   RecordView(wxWindow *parent, RecordDlg *dlg) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(680, 200), wxBORDER_NONE), m_dlg(dlg), m_hold(0), m_level(0)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(680, 200));
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { paint(); });
   }
   void setLevel(float l) { m_level = std::max(l, m_level * 0.88f); m_hold = std::max(l, m_hold * 0.985f); Refresh(false); }
private:
   RecordDlg *m_dlg; float m_hold, m_level;
   void paint()
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      double W = GetClientSize().x, H = GetClientSize().y, mh = 16, wh = H - mh - 6;
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
      Scope::glass(gc, 0, 0, W, wh, 4, 16);
      unsigned n = m_dlg->frames();
      if(n > 8)
      {
         const std::vector<float> &b = m_dlg->buffer();
         double cy = wh / 2, amp = wh / 2 - 6;
         wxGraphicsPath top = gc->CreatePath(), bot = gc->CreatePath(), body = gc->CreatePath(); bool first = true;
         for(int x = 0; x < (int)W; x++)
         {
            unsigned i0 = (unsigned)((double)x * n / W), i1 = std::max(i0 + 1, (unsigned)((double)(x + 1) * n / W));
            float mn = 1, mx = -1; for(unsigned i = i0; i < i1 && i < n; i++) { mn = std::min(mn, b[i]); mx = std::max(mx, b[i]); }
            double ya = cy - std::min(1.0f, mx) * amp, yb = cy - std::max(-1.0f, mn) * amp; if(yb - ya < 1) yb = ya + 1;
            body.MoveToPoint(x + 0.5, ya); body.AddLineToPoint(x + 0.5, yb);
            if(first) { top.MoveToPoint(x + 0.5, ya); bot.MoveToPoint(x + 0.5, yb); first = false; } else { top.AddLineToPoint(x + 0.5, ya); bot.AddLineToPoint(x + 0.5, yb); }
         }
         gc->SetPen(wxPen(wxColour(0x20, 0xff, 0x50, 36), 1)); gc->StrokePath(body);
         Scope::beam(gc, top, Scope::laser()); Scope::beam(gc, bot, Scope::laser());
      }
      else
      {
         gc->SetFont(Theme::baseFont(13, false), wxColour(0x80, 0xa0, 0x88));
         wxString t = wxT("Press RECORD, make some noise, press STOP."); double tw, th; gc->GetTextExtent(t, &tw, &th);
         gc->DrawText(t, (W - tw) / 2, wh / 2 - th / 2);
      }
      // the meter: green, amber from -6 dB, red at the top
      double my = wh + 6;
      gc->SetBrush(wxBrush(wxColour(0x12, 0x14, 0x18))); gc->DrawRectangle(0, my, W, mh);
      auto pos = [&](float v) { double db = v > 0.0001f ? 20 * log10(v) : -60; return W * std::max(0.0, std::min(1.0, (db + 60) / 60)); };
      double w = pos(m_level);
      gc->SetBrush(wxBrush(wxColour(0x30, 0xc0, 0x60))); gc->DrawRectangle(0, my, std::min(w, pos(0.5f)), mh);
      if(w > pos(0.5f)) { gc->SetBrush(wxBrush(wxColour(0xe0, 0xb0, 0x30))); gc->DrawRectangle(pos(0.5f), my, std::min(w, pos(0.9f)) - pos(0.5f), mh); }
      if(w > pos(0.9f)) { gc->SetBrush(wxBrush(wxColour(0xe0, 0x30, 0x30))); gc->DrawRectangle(pos(0.9f), my, w - pos(0.9f), mh); }
      gc->SetBrush(wxBrush(wxColour(0xf0, 0xf0, 0xf0))); gc->DrawRectangle(pos(m_hold) - 1, my, 2, mh);
      gc->SetFont(Theme::baseFont(11, false), Theme::mutedText());
      gc->DrawText(wxT("-60"), 4, my + 1); gc->DrawText(wxT("-6"), pos(0.5f) - 8, my + 1); gc->DrawText(wxT("0 dB"), W - 34, my + 1);
      delete gc;
   }
};

RecordDlg::RecordDlg(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, int sound, SampleHost *host) :
   wxDialog(parent, wxID_ANY, wxT("Record a sample"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE),
   m_main(main), m_proph(proph), m_host(host ? host : new ProphHost(proph)), m_ownHost(host == NULL), m_audio(audio), m_sound(sound), m_kept(false), m_rec(false), m_stream(NULL), m_devRate(44100), m_chans(1), m_pick(0),
   m_n(0), m_peak(0), m_hz(31250), m_fits(false), m_timer(this)
{
   SetBackgroundColour(Theme::PANEL);
   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxStaticText *intro = new wxStaticText(this, wxID_ANY, wxT("Record from your audio interface straight into a sample slot. Pick the input, watch the level, record, then choose the Prophet's sample rate and keep it."));
   intro->SetForegroundColour(Theme::mutedText()); intro->Wrap(680);
   v->Add(intro, 0, wxALL, 14);

   wxFlexGridSizer *g = new wxFlexGridSizer(2, 8, 12); g->AddGrowableCol(1);
   auto row = [&](const wxString &l, wxWindow *w) { g->Add(new wxStaticText(this, wxID_ANY, l), 0, wxALIGN_CENTER_VERTICAL); g->Add(w, 1, wxEXPAND); };
   m_devChoice = new wxChoice(this, wxID_ANY);
   int defIn = Pa_GetDefaultInputDevice(), sel = 0;
   for(int i = 0; i < Pa_GetDeviceCount(); i++)
   {
      const PaDeviceInfo *di = Pa_GetDeviceInfo(i);
      if(!di || di->maxInputChannels < 1) continue;
      if(i == defIn) sel = (int)m_dev.size();
      m_dev.push_back(i);
      m_devChoice->Append(wxString::Format(wxT("%s  (%d in)"), wxString::FromUTF8(di->name), di->maxInputChannels));
   }
   if(!m_dev.empty()) m_devChoice->SetSelection(sel);
   row(wxT("Input device"), m_devChoice);
   m_chanChoice = new wxChoice(this, wxID_ANY);
   row(wxT("Input channel"), m_chanChoice);
   v->Add(g, 0, wxEXPAND | wxLEFT | wxRIGHT, 14);

   m_view = new RecordView(this, this);
   v->Add(m_view, 0, wxALL, 14);

   wxBoxSizer *rr = new wxBoxSizer(wxHORIZONTAL);
   m_recBtn = new ThemedButton(this, wxID_ANY, wxT("RECORD"), wxDefaultPosition, wxSize(150, 38));
   m_recBtn->SetName(wxT("accent-teal"));
   m_time = new wxStaticText(this, wxID_ANY, wxT("0.0 s"));
   rr->Add(m_recBtn, 0, wxRIGHT, 14); rr->Add(m_time, 0, wxALIGN_CENTER_VERTICAL);
   v->Add(rr, 0, wxLEFT | wxRIGHT | wxBOTTOM, 14);

   wxFlexGridSizer *g2 = new wxFlexGridSizer(2, 8, 12); g2->AddGrowableCol(1);
   auto row2 = [&](const wxString &l, wxWindow *w) { g2->Add(new wxStaticText(this, wxID_ANY, l), 0, wxALIGN_CENTER_VERTICAL); g2->Add(w, 1, wxEXPAND); };
   m_trim = new wxCheckBox(this, wxID_ANY, wxT("Trim the silence at the start and end")); m_trim->SetValue(true);
   m_norm = new wxCheckBox(this, wxID_ANY, wxT("Make it as loud as the Prophet can hold (normalise)")); m_norm->SetValue(true);
   row2(wxEmptyString, m_trim); row2(wxEmptyString, m_norm);
   m_rateChoice = new wxChoice(this, wxID_ANY);
   m_rateChoice->Append(wxT("15.625 kHz  (smallest)")); m_rateChoice->Append(wxT("31.25 kHz")); m_rateChoice->Append(wxT("41.667 kHz  (best quality)"));
   m_rateChoice->SetSelection(1);
   row2(wxT("Prophet sample rate"), m_rateChoice);
   m_destChoice = new wxChoice(this, wxID_ANY);
   int pick = -1;
   for(int s = 0; s < m_host->slotCount(); s++) if(!m_host->words(s)) { if(s == m_sound) pick = (int)m_dest.size(); m_dest.push_back(s); m_destChoice->Append(wxString::Format(wxT("Sample %d  (empty)"), s + 1)); }
   if(m_host->words(m_sound)) { m_dest.push_back(m_sound); m_destChoice->Append(wxString::Format(wxT("Replace sample %d"), m_sound + 1)); }
   m_destChoice->SetSelection(std::max(0, pick));
   row2(wxT("Put it in"), m_destChoice);
   m_name = new wxTextCtrl(this, wxID_ANY, wxT("REC 1")); m_name->SetMaxLength(10);
   row2(wxT("Name"), m_name);
   v->Add(g2, 0, wxEXPAND | wxLEFT | wxRIGHT, 14);

   m_info = new wxStaticText(this, wxID_ANY, wxEmptyString);
   m_info->SetMinSize(wxSize(680, 36));
   v->Add(m_info, 0, wxALL, 14);

   wxBoxSizer *b = new wxBoxSizer(wxHORIZONTAL);
   m_hear = new ThemedButton(this, wxID_ANY, wxT("HEAR IT"), wxDefaultPosition, wxSize(130, 36));
   m_keep = new ThemedButton(this, wxID_ANY, wxT("KEEP"), wxDefaultPosition, wxSize(130, 36));
   m_keep->SetName(wxT("accent-teal"));
   ThemedButton *cancel = new ThemedButton(this, wxID_ANY, wxT("CANCEL"), wxDefaultPosition, wxSize(110, 36));
   b->Add(m_hear, 0, wxRIGHT, 10); b->AddStretchSpacer(1); b->Add(m_keep, 0, wxRIGHT, 10); b->Add(cancel);
   v->Add(b, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 14);
   m_hear->Enable(false); m_keep->Enable(false);

   m_devChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { fillChannels(); });
   m_chanChoice->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { });
   m_recBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { toggle(); });
   auto redo = [this](wxCommandEvent &) { process(); };
   m_trim->Bind(wxEVT_CHECKBOX, redo); m_norm->Bind(wxEVT_CHECKBOX, redo); m_rateChoice->Bind(wxEVT_CHOICE, redo); m_destChoice->Bind(wxEVT_CHOICE, redo);
   m_hear->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { play(); });
   m_keep->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { commit(); });
   cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { closeStream(); m_audio->stop(); EndModal(wxID_CANCEL); });
   Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) { closeStream(); m_audio->stop(); e.Skip(); });
   Bind(wxEVT_TIMER, [this](wxTimerEvent &) { tick(); });

   fillChannels();
   SetSizerAndFit(v);
   Theme::apply(this);
   CentreOnParent();
   if(m_dev.empty()) { m_info->SetLabel(wxT("No audio input was found. Connect your interface and choose it in Options > Config.")); m_recBtn->Enable(false); }
   m_timer.Start(50);
}

RecordDlg::~RecordDlg() { closeStream(); if(m_ownHost) delete m_host; }

void RecordDlg::fillChannels(void)
{
   m_chanChoice->Clear();
   if(m_dev.empty() || m_devChoice->GetSelection() < 0) return;
   const PaDeviceInfo *di = Pa_GetDeviceInfo(m_dev[m_devChoice->GetSelection()]);
   int n = std::min(32, di ? di->maxInputChannels : 1);
   for(int i = 0; i < n; i++) m_chanChoice->Append(wxString::Format(wxT("Input %d"), i + 1));
   if(n >= 2) m_chanChoice->Append(wxT("Inputs 1 + 2 mixed"));
   m_chanChoice->SetSelection(0);
}

void RecordDlg::feed(const float *in, unsigned long frames)
{
   unsigned n = m_n.load(); const unsigned cap = (unsigned)m_buf.size();
   float pk = m_peak.load();
   for(unsigned long f = 0; f < frames && n < cap; f++)
   {
      float v = m_pick >= 0 ? in[f * m_chans + m_pick] : (in[f * m_chans] + in[f * m_chans + 1]) * 0.5f;
      m_buf[n++] = v; pk = std::max(pk, fabsf(v));
   }
   m_peak.store(pk); m_n.store(n);
}

bool RecordDlg::openStream(wxString &why)
{
   int di = m_dev[m_devChoice->GetSelection()];
   const PaDeviceInfo *info = Pa_GetDeviceInfo(di);
   if(!info) { why = wxT("that input is not available"); return false; }
   m_chans = std::max(1, std::min(info->maxInputChannels, 32));
   int sel = m_chanChoice->GetSelection();
   m_pick = (m_chans >= 2 && sel == m_chans) ? -1 : std::max(0, std::min(sel, m_chans - 1));
   m_devRate = info->defaultSampleRate > 1000 ? info->defaultSampleRate : 44100;
   PaStreamParameters ip; memset(&ip, 0, sizeof(ip));
   ip.device = di; ip.channelCount = m_chans; ip.sampleFormat = paFloat32; ip.suggestedLatency = info->defaultLowInputLatency; ip.hostApiSpecificStreamInfo = NULL;
   m_buf.assign((size_t)(MAX_SECONDS * m_devRate), 0.0f); m_n.store(0); m_peak.store(0);
   PaError e = Pa_OpenStream(&m_stream, &ip, NULL, m_devRate, 1024, paNoFlag, paCallback, this);
   if(e != paNoError) { m_stream = NULL; why = wxString::FromUTF8(Pa_GetErrorText(e)); return false; }
   e = Pa_StartStream(m_stream);
   if(e != paNoError) { Pa_CloseStream(m_stream); m_stream = NULL; why = wxString::FromUTF8(Pa_GetErrorText(e)); return false; }
   return true;
}

void RecordDlg::closeStream(void)
{
   if(m_stream) { Pa_StopStream(m_stream); Pa_CloseStream(m_stream); m_stream = NULL; }
   m_rec = false;
}

void RecordDlg::toggle(void)
{
   if(!m_rec)
   {
      m_audio->stop();
      wxString why;
      if(!openStream(why))
      {
         wxMessageBox(wxString::Format(wxT("Could not open the input: %s.\n\nIf macOS asked to use the microphone, allow it in System Settings > Privacy & Security > Microphone, then try again."), why), wxT("Record"), wxOK | wxICON_WARNING, this);
         return;
      }
      m_rec = true; m_recBtn->SetLabel(wxT("STOP"));
      m_hear->Enable(false); m_keep->Enable(false); m_devChoice->Enable(false); m_chanChoice->Enable(false);
   }
   else
   {
      closeStream();
      m_recBtn->SetLabel(wxT("RECORD")); m_devChoice->Enable(true); m_chanChoice->Enable(true);
      process();
   }
}

void RecordDlg::tick(void)
{
   m_view->setLevel(m_peak.exchange(0));
   if(m_rec)
   {
      unsigned n = m_n.load();
      m_time->SetLabel(wxString::Format(wxT("%.1f s"), n / m_devRate));
      if(n >= m_buf.size()) toggle();                                   // the longest take: stop
   }
}

// the take as the Prophet will hold it
void RecordDlg::process(void)
{
   m_words.clear(); m_fits = false; m_hear->Enable(false); m_keep->Enable(false);
   unsigned n = m_n.load();
   if(n < 64) { m_info->SetLabel(wxEmptyString); return; }
   size_t a = 0, b = n;
   if(m_trim->GetValue())
   {
      const float thr = 0.004f;
      while(a < b && fabsf(m_buf[a]) < thr) a++;
      while(b > a && fabsf(m_buf[b - 1]) < thr) b--;
      size_t margin = (size_t)(m_devRate * 0.006);
      a = a > margin ? a - margin : 0; b = std::min<size_t>(n, b + margin);
   }
   if(b <= a + 16) { m_info->SetLabel(wxT("That take is silent. Check the input and the level, then record again.")); return; }
   std::vector<float> x(m_buf.begin() + a, m_buf.begin() + b);
   float pk = 1e-6f; for(float v : x) pk = std::max(pk, fabsf(v));
   if(m_norm->GetValue()) { float g = 0.97f / pk; for(float &v : x) v *= g; }
   else if(pk > 0.99f) { for(float &v : x) v = v / pk * 0.99f; }
   m_hz = RATES[std::max(0, m_rateChoice->GetSelection())];
   std::vector<float> o((size_t)(x.size() * (double)m_hz / m_devRate) + 64);
   SRC_DATA sd; memset(&sd, 0, sizeof(sd));
   sd.data_in = &x[0]; sd.data_out = &o[0]; sd.input_frames = (long)x.size(); sd.output_frames = (long)o.size(); sd.src_ratio = (double)m_hz / m_devRate;
   src_simple(&sd, SRC_SINC_MEDIUM_QUALITY, 1);
   o.resize((size_t)sd.output_frames_gen);
   if(o.size() > MAX_SAMPLE_WORDS_PER_MEMORY) o.resize(MAX_SAMPLE_WORDS_PER_MEMORY);
   m_words.resize(o.size());
   for(size_t i = 0; i < o.size(); i++) { int w = 2048 + (int)floor(std::max(-1.0f, std::min(1.0f, o[i])) * 2047.0f + 0.5f); m_words[i] = (uint16_t)std::max(0, std::min(4095, w)); }

   int dest = m_dest.empty() ? m_sound : m_dest[std::max(0, m_destChoice->GetSelection())];
   int free = m_host->freeFor(dest);
   m_fits = (int)m_words.size() <= free;
   wxString msg = wxString::Format(wxT("The take is %.1f s. As a Prophet sample it is %.1f KW at %.3f kHz; that bank has %.1f KW free."), (b - a) / m_devRate, m_words.size() / 1024.0, m_hz / 1000.0, free / 1024.0);
   if(!m_fits) msg += wxT("\nIt does not fit. Pick a lower sample rate, trim more, or use the other bank.");
   m_info->SetLabel(msg);
   m_info->SetForegroundColour(m_fits ? Theme::mutedText() : wxColour(0xff, 0x70, 0x70));
   m_hear->Enable(true); m_keep->Enable(m_fits);
   Layout();
}

void RecordDlg::play(void)
{
   if(m_words.empty()) return;
   m_audio->stop();
   m_audio->setAudioData(&m_words[0], (uint32_t)m_words.size());
   m_audio->play(false, m_hz);
}

void RecordDlg::commit(void)
{
   if(!m_fits || m_words.empty() || m_dest.empty()) return;
   m_audio->stop();
   int dest = m_dest[std::max(0, m_destChoice->GetSelection())];
   if(!m_host->prophet())                                   // a Studio 440 pad: the host keeps the undo
   {
      if(!m_host->put(dest, m_words, m_hz, std::string(m_name->GetValue().mb_str()))) return;
      m_kept = true; closeStream(); EndModal(wxID_OK); return;
   }
   Proph2000 *p = m_proph; uint8_t d = (uint8_t)dest;
   auto before = std::make_shared<Proph2000::SampleBackup>(p->backupSample(d)), after = std::make_shared<Proph2000::SampleBackup>();
   m_main->beginUndoStep([p, d, before]() { p->restoreSample(d, *before); }, [p, d, after]() { p->restoreSample(d, *after); });
   p->setSampleName(m_name->GetValue().mb_str(), d);
   p->setSampleData(d, &m_words[0], (uint32_t)m_words.size(), m_hz);
   *after = p->backupSample(d);
   if(p->onParamsChanged) p->onParamsChanged();
   m_kept = true;
   closeStream();
   EndModal(wxID_OK);
}
