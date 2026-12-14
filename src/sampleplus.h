#ifndef __SAMPLEPLUSH__
#define __SAMPLEPLUSH__

#include <wx/wx.h>
#include <functional>
#include <vector>

class MyPanel;
class Proph2000;
class MySoundParam;
class GlanceCard;
class ZoneStrip;
class WavePreview;
class ThemedSlider;
class ThemedButton;

// The friendlier "Sample Configuration" page: a plain-language summary, pitch controls with pitch detection,
// and a visual of where the sound plays in each of its eight maps.
class SamplePlus : public wxPanel
{
public:
   SamplePlus(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, MySoundParam *owner, uint8_t sound);
   void setSound(uint8_t sound);
   void update(void);

private:
   MyPanel *m_topframe;
   Proph2000 *m_proph;
   MySoundParam *m_owner;
   uint8_t m_sound;
   bool m_busy;

   GlanceCard *m_glance;
   WavePreview *m_wave;
   wxChoice *m_root;
   wxStaticText *m_detect_text, *m_status, *m_rate;
   std::vector<std::function<void()>> m_pull_extra;
   wxStaticText *m_map_label[8];
   ZoneStrip *m_zone[8];
   wxSpinCtrl *m_vol[8];
   ThemedButton *m_map_btn[8];

   void commit(void);
   void detectPitch(void);
   template<class F> void forSoundAndPartner(F f);
};

#endif
