#include "types.h"
#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <algorithm>
#include <math.h>
#include <memory>
#include <complex>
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
#include "main.h"
#include "samplehost.h"
#include "eqdlg.h"

namespace
{
   const double PI = 3.14159265358979323846;

   struct Bi { double b0, b1, b2, a1, a2; double x1 = 0, x2 = 0, y1 = 0, y2 = 0; };

   // RBJ cookbook biquads
   Bi design(const EqDlg::Band &b, double rate)
   {
      double f = std::min(b.freq, rate * 0.45), w = 2 * PI * f / rate, cw = cos(w), sw = sin(w);
      double A = pow(10.0, b.gain / 40.0), q = std::max(0.1, b.q), al = sw / (2 * q);
      double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
      switch(b.type)
      {
         case 0: b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;                 // high-pass
         case 4: b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;                    // low-pass
         case 2: b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A; break;               // peak
         case 1:                                                                                                                         // low shelf
         {
            double t = 2 * sqrt(A) * al;
            b0 = A * ((A + 1) - (A - 1) * cw + t); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - t);
            a0 = (A + 1) + (A - 1) * cw + t; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - t; break;
         }
         default:                                                                                                                        // high shelf
         {
            double t = 2 * sqrt(A) * al;
            b0 = A * ((A + 1) + (A - 1) * cw + t); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - t);
            a0 = (A + 1) - (A - 1) * cw + t; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - t; break;
         }
      }
      Bi o; o.b0 = b0 / a0; o.b1 = b1 / a0; o.b2 = b2 / a0; o.a1 = a1 / a0; o.a2 = a2 / a0;
      return o;
   }

   bool active(const EqDlg::Band &b, double rate)
   {
      if(!b.on) return false;
      if(b.type == 4 && b.freq >= rate * 0.45) return false;             // a low-pass above what the sample can hold does nothing
      return true;
   }
}

void EqDlg::process(const std::vector<Band> &bands, double rate, std::vector<float> &x)
{
   for(const Band &b : bands)
   {
      if(!active(b, rate)) continue;
      Bi f = design(b, rate);
      for(size_t i = 0; i < x.size(); i++)
      {
         double in = x[i], out = f.b0 * in + f.b1 * f.x1 + f.b2 * f.x2 - f.a1 * f.y1 - f.a2 * f.y2;
         f.x2 = f.x1; f.x1 = in; f.y2 = f.y1; f.y1 = out;
         x[i] = (float)out;
      }
   }
}

double EqDlg::responseDb(const std::vector<Band> &bands, double rate, double hz)
{
   double db = 0, w = 2 * PI * hz / rate;
   std::complex<double> z1 = std::polar(1.0, -w), z2 = std::polar(1.0, -2 * w);
   for(const Band &b : bands)
   {
      if(!active(b, rate)) continue;
      Bi f = design(b, rate);
      std::complex<double> h = (f.b0 + f.b1 * z1 + f.b2 * z2) / (1.0 + f.a1 * z1 + f.a2 * z2);
      db += 20 * log10(std::max(1e-9, std::abs(h)));
   }
   return db;
}

// the response curve on the same black glass as every other graph in the app
class EqGraph : public wxControl
{
public:
   EqGraph(wxWindow *parent, const std::vector<EqDlg::Band> *bands, double rate) : wxControl(parent, wxID_ANY, wxDefaultPosition, wxSize(700, 190), wxBORDER_NONE), m_b(bands), m_rate(rate)
   {
      SetBackgroundStyle(wxBG_STYLE_PAINT); SetMinSize(wxSize(700, 190));
      Bind(wxEVT_PAINT, [this](wxPaintEvent &) { paint(); });
   }
private:
   const std::vector<EqDlg::Band> *m_b; double m_rate;
   void paint()
   {
      wxAutoBufferedPaintDC dc(this);
      wxGraphicsContext *gc = wxGraphicsContext::Create(dc);
      if(!gc) return;
      double W = GetClientSize().x, H = GetClientSize().y;
      gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(Theme::PANEL)); gc->DrawRectangle(0, 0, W, H);
      Scope::glass(gc, 0, 0, W, H, 6, 1);
      const double fmin = 20, fmax = 20000, range = 18;             // +-18 dB
      auto X = [&](double f) { return W * log(f / fmin) / log(fmax / fmin); };
      auto Y = [&](double db) { return H / 2 - db / range * (H / 2 - 6); };
      gc->SetFont(Theme::baseFont(11, false), Theme::mutedText());
      gc->SetPen(wxPen(wxColour(0x16, 0x52, 0x2c, 110), 1));
      static const double marks[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
      for(double m : marks)
      {
         gc->StrokeLine(X(m), 0, X(m), H);
         wxString t = m >= 1000 ? wxString::Format(wxT("%gk"), m / 1000) : wxString::Format(wxT("%g"), m);
         gc->DrawText(t, X(m) + 3, H - 17);
      }
      gc->SetPen(wxPen(wxColour(0x30, 0xff, 0x60, 90), 1)); gc->StrokeLine(0, Y(0), W, Y(0));
      for(int d : { -12, -6, 6, 12 }) gc->DrawText(wxString::Format(wxT("%+d"), d), 4, Y(d) - 14);
      // what the sample can hold: nothing above half its rate
      double nyq = m_rate / 2;
      if(nyq < fmax)
      {
         gc->SetPen(*wxTRANSPARENT_PEN); gc->SetBrush(wxBrush(wxColour(0, 0, 0, 120)));
         gc->DrawRectangle(X(nyq), 0, W - X(nyq), H);
         gc->SetFont(Theme::baseFont(11, false), wxColour(0xff, 0xc0, 0x60));
         gc->DrawText(wxT("above this the sample is silent"), std::max(4.0, X(nyq) - 190), 6);
      }
      wxGraphicsPath p = gc->CreatePath(); bool first = true;
      for(int x = 0; x <= (int)W; x += 2)
      {
         double f = fmin * pow(fmax / fmin, x / W);
         double db = std::max(-range * 1.5, std::min(range * 1.5, EqDlg::responseDb(*m_b, m_rate, std::min(f, m_rate * 0.499))));
         if(first) { p.MoveToPoint(x, Y(db)); first = false; } else p.AddLineToPoint(x, Y(db));
      }
      Scope::beam(gc, p, Scope::laser());
      delete gc;
   }
};

static double fmap(int v, double lo, double hi) { return lo * pow(hi / lo, v / 1000.0); }
static int finv(double f, double lo, double hi) { return (int)floor(1000.0 * log(f / lo) / log(hi / lo) + 0.5); }

EqDlg::~EqDlg() { if(m_ownHost) delete m_host; }

EqDlg::EqDlg(wxWindow *parent, MyPanel *main, Proph2000 *proph, Audio *audio, int sound, SampleHost *host) :
   wxDialog(parent, wxID_ANY, wxString::Format(wxT("EQ  -  sample %d"), sound + 1), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE),
   m_main(main), m_proph(proph), m_host(host ? host : new ProphHost(proph)), m_ownHost(host == NULL), m_audio(audio), m_sound(sound), m_rate(31250), m_applied(false)
{
   m_rate = m_host->rate(sound);
   SetBackgroundColour(Theme::PANEL);
   static const struct { const char *name; int type; double lo, hi, def; bool g, q; } S[6] = {
      { "LOW CUT", 0, 20, 500, 20, false, false },   { "LOW SHELF", 1, 40, 600, 120, true, false }, { "BAND 1", 2, 100, 3000, 400, true, true },
      { "BAND 2", 2, 500, 10000, 2500, true, true }, { "HIGH SHELF", 3, 2000, 14000, 6000, true, false }, { "HIGH CUT", 4, 3000, 20000, 20000, false, false } };
   m_bands.resize(6);
   for(int i = 0; i < 6; i++) { m_bands[i].type = S[i].type; m_bands[i].freq = S[i].def; m_bands[i].gain = 0; m_bands[i].q = 1.0; m_bands[i].on = false; }

   wxBoxSizer *v = new wxBoxSizer(wxVERTICAL);
   wxStaticText *intro = new wxStaticText(this, wxID_ANY, wxString::Format(wxT("Shape the tone of this sample. Hear it, compare with the original, and Apply when it sounds right. This sample is at %.3f kHz, so it holds nothing above %.1f kHz."), m_rate / 1000.0, m_rate / 2000.0));
   intro->SetForegroundColour(Theme::mutedText()); intro->Wrap(700);
   v->Add(intro, 0, wxALL, 14);
   m_graph = new EqGraph(this, &m_bands, m_rate);
   v->Add(m_graph, 0, wxLEFT | wxRIGHT, 14);

   wxBoxSizer *cols = new wxBoxSizer(wxHORIZONTAL);
   for(int i = 0; i < 6; i++)
   {
      wxBoxSizer *col = new wxBoxSizer(wxVERTICAL);
      wxStaticText *t = new wxStaticText(this, wxID_ANY, wxString::FromUTF8(S[i].name), wxDefaultPosition, wxSize(112, -1), wxALIGN_CENTRE_HORIZONTAL | wxST_NO_AUTORESIZE);
      col->Add(t, 0, wxALIGN_CENTER_HORIZONTAL | wxBOTTOM, 4);
      wxBoxSizer *sl = new wxBoxSizer(wxHORIZONTAL);
      auto mk = [&](ThemedSlider *&s, wxStaticText *&l, int val, int lo, int hi, const wxString &cap) {
         wxBoxSizer *c = new wxBoxSizer(wxVERTICAL);
         s = new ThemedSlider(this, wxID_ANY, val, lo, hi, wxDefaultPosition, wxSize(34, 120), wxSL_VERTICAL | wxSL_INVERSE);
         l = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(58, -1), wxALIGN_CENTRE_HORIZONTAL | wxST_NO_AUTORESIZE);
         wxStaticText *k = new wxStaticText(this, wxID_ANY, cap, wxDefaultPosition, wxSize(58, -1), wxALIGN_CENTRE_HORIZONTAL | wxST_NO_AUTORESIZE);
         k->SetForegroundColour(Theme::mutedText());
         c->Add(s, 0, wxALIGN_CENTER_HORIZONTAL); c->Add(l, 0, wxALIGN_CENTER_HORIZONTAL); c->Add(k, 0, wxALIGN_CENTER_HORIZONTAL);
         sl->Add(c, 0, wxLEFT | wxRIGHT, 2);
         s->Bind(wxEVT_SCROLL_THUMBTRACK, [this](wxScrollEvent &) { readSliders(); });
         s->Bind(wxEVT_SCROLL_CHANGED, [this](wxScrollEvent &) { readSliders(); });
      };
      m_g[i] = NULL; m_q[i] = NULL; m_gl[i] = NULL; m_ql[i] = NULL;
      mk(m_f[i], m_fl[i], finv(S[i].def, S[i].lo, S[i].hi), 0, 1000, wxT("FREQ"));
      if(S[i].g) mk(m_g[i], m_gl[i], 0, -150, 150, wxT("GAIN"));
      if(S[i].q) mk(m_q[i], m_ql[i], 52, 0, 100, wxT("Q"));
      col->Add(sl, 0, wxALIGN_CENTER_HORIZONTAL);
      cols->Add(col, 0, wxLEFT | wxRIGHT, 4);
   }
   v->Add(cols, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, 10);

   m_keep = new wxCheckBox(this, wxID_ANY, wxT("Keep it from clipping (turn the level down if the EQ makes it too loud)"));
   m_keep->SetValue(true);
   v->Add(m_keep, 0, wxALL, 14);

   wxBoxSizer *b = new wxBoxSizer(wxHORIZONTAL);
   ThemedButton *hearEq = new ThemedButton(this, wxID_ANY, wxT("HEAR WITH EQ"), wxDefaultPosition, wxSize(160, 36));
   ThemedButton *hearOrig = new ThemedButton(this, wxID_ANY, wxT("HEAR ORIGINAL"), wxDefaultPosition, wxSize(160, 36));
   ThemedButton *rst = new ThemedButton(this, wxID_ANY, wxT("RESET"), wxDefaultPosition, wxSize(100, 36));
   ThemedButton *go = new ThemedButton(this, wxID_ANY, wxT("APPLY"), wxDefaultPosition, wxSize(130, 36));
   go->SetName(wxT("accent-teal")); hearEq->SetName(wxT("accent-teal"));
   ThemedButton *cancel = new ThemedButton(this, wxID_ANY, wxT("CANCEL"), wxDefaultPosition, wxSize(110, 36));
   b->Add(hearEq, 0, wxRIGHT, 8); b->Add(hearOrig, 0, wxRIGHT, 8); b->Add(rst, 0, wxRIGHT, 8); b->AddStretchSpacer(1); b->Add(go, 0, wxRIGHT, 8); b->Add(cancel);
   v->Add(b, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 14);
   hearEq->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { play(true); });
   hearOrig->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { play(false); });
   rst->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { reset(); });
   go->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { apply(); });
   cancel->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { m_audio->stop(); EndModal(wxID_CANCEL); });
   Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) { m_audio->stop(); e.Skip(); });

   SetSizerAndFit(v);
   Theme::apply(this);
   CentreOnParent();
   if(getenv("P2K_EQ_DEMO")) { m_g[1]->SetValue(90); m_g[2]->SetValue(-100); m_g[3]->SetValue(70); m_f[5]->SetValue(600); m_f[0]->SetValue(300); }   // developer aid
   readSliders();
}

void EqDlg::readSliders(void)
{
   static const double lo[6] = { 20, 40, 100, 500, 2000, 3000 }, hi[6] = { 500, 600, 3000, 10000, 14000, 20000 };
   for(int i = 0; i < 6; i++)
   {
      Band &b = m_bands[i];
      b.freq = fmap(m_f[i]->GetValue(), lo[i], hi[i]);
      b.gain = m_g[i] ? m_g[i]->GetValue() / 10.0 : 0;
      b.q = m_q[i] ? 0.3 * pow(10.0, m_q[i]->GetValue() / 100.0) : (b.type == 2 ? 1.0 : 0.707);
      b.on = b.type == 0 ? b.freq > lo[i] * 1.03 : (b.type == 4 ? b.freq < hi[i] * 0.97 : fabs(b.gain) > 0.05);
   }
   labels();
   m_graph->Refresh(false);
}

void EqDlg::labels(void)
{
   for(int i = 0; i < 6; i++)
   {
      const Band &b = m_bands[i];
      m_fl[i]->SetLabel(b.type == 0 && !b.on ? wxString(wxT("off")) : (b.type == 4 && !b.on ? wxString(wxT("off")) : (b.freq >= 1000 ? wxString::Format(wxT("%.1f kHz"), b.freq / 1000) : wxString::Format(wxT("%.0f Hz"), b.freq))));
      if(m_gl[i]) m_gl[i]->SetLabel(wxString::Format(wxT("%+.1f dB"), b.gain));
      if(m_ql[i]) m_ql[i]->SetLabel(wxString::Format(wxT("%.2f"), b.q));
   }
}

void EqDlg::reset(void)
{
   static const double def[6] = { 20, 120, 400, 2500, 6000, 20000 }, lo[6] = { 20, 40, 100, 500, 2000, 3000 }, hi[6] = { 500, 600, 3000, 10000, 14000, 20000 };
   for(int i = 0; i < 6; i++) { m_f[i]->SetValue(finv(def[i], lo[i], hi[i])); if(m_g[i]) m_g[i]->SetValue(0); if(m_q[i]) m_q[i]->SetValue(52); }
   readSliders();
}

// the sample with the EQ applied, as 12-bit words
void EqDlg::render(std::vector<uint16_t> &out) const
{
   uint32_t n = m_host->words(m_sound);
   const uint16_t *p = m_host->data(m_sound);
   std::vector<float> x(n);
   for(uint32_t i = 0; i < n; i++) x[i] = ((int)p[i] - 2048) / 2048.0f;
   process(m_bands, m_rate, x);
   float pk = 1e-6f; for(float v : x) pk = std::max(pk, fabsf(v));
   if(m_keep->GetValue() && pk > 0.99f) for(float &v : x) v = v / pk * 0.99f;
   out.resize(n);
   for(uint32_t i = 0; i < n; i++) { int w = 2048 + (int)floor(x[i] * 2047.0f + 0.5f); out[i] = (uint16_t)std::max(0, std::min(4095, w)); }
}

void EqDlg::play(bool eq)
{
   uint32_t n = m_host->words(m_sound);
   if(!n) return;
   m_audio->stop();
   if(eq) { render(m_words); }
   else { const uint16_t *p = m_host->data(m_sound); m_words.assign(p, p + n); }
   m_audio->setAudioData(&m_words[0], n);
   m_audio->play(false, m_rate);
}

void EqDlg::apply(void)
{
   m_audio->stop();
   if(!m_host->prophet())                                   // a Studio 440 pad: the host keeps the undo
   {
      std::vector<uint16_t> out; render(out);
      if(!m_host->put(m_sound, out, m_rate, m_host->name(m_sound))) return;
      m_applied = true; EndModal(wxID_OK); return;
   }
   std::vector<uint8_t> slots; slots.push_back((uint8_t)m_sound);
   if(m_proph->getStereoMode()) slots.push_back((uint8_t)(m_sound < 8 ? m_sound + 8 : m_sound - 8));
   Proph2000 *p = m_proph;
   auto B = std::make_shared<std::vector<Proph2000::SampleBackup>>(), A = std::make_shared<std::vector<Proph2000::SampleBackup>>();
   for(uint8_t s : slots) B->push_back(p->backupSample(s));
   m_main->beginUndoStep([p, slots, B]() { for(size_t i = 0; i < slots.size(); i++) p->restoreSample(slots[i], (*B)[i]); },
                         [p, slots, A]() { for(size_t i = 0; i < slots.size(); i++) p->restoreSample(slots[i], (*A)[i]); });
   for(uint8_t s : slots)
   {
      uint32_t n = p->getSampleWords(s); uint16_t *d = p->getSampleData(s);
      std::vector<float> x(n);
      for(uint32_t i = 0; i < n; i++) x[i] = ((int)d[i] - 2048) / 2048.0f;
      process(m_bands, m_rate, x);
      float pk = 1e-6f; for(float v : x) pk = std::max(pk, fabsf(v));
      if(m_keep->GetValue() && pk > 0.99f) for(float &v : x) v = v / pk * 0.99f;
      for(uint32_t i = 0; i < n; i++) { int w = 2048 + (int)floor(x[i] * 2047.0f + 0.5f); d[i] = (uint16_t)std::max(0, std::min(4095, w)); }
   }
   for(uint8_t s : slots) A->push_back(p->backupSample(s));
   if(p->onParamsChanged) p->onParamsChanged();          // registers the undo step (the audio is not in the parameter snapshot)
   m_applied = true;
   EndModal(wxID_OK);
}
