#ifndef __ANALOGUEPLUSH__
#define __ANALOGUEPLUSH__

#include <wx/wx.h>
#include <functional>
#include <vector>

class MyPanel;
class Proph2000;
class MySoundParam;
class EnvDisp;
namespace Ui { class Chip; }

// The friendlier "Analogue Settings" page: the two envelopes with their graphs, the filter, velocity response,
// and the linked-editing chips, laid out as cards in the same fixed order as the sampler's own signal path.
class AnaloguePlus : public wxPanel
{
public:
   AnaloguePlus(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, MySoundParam *owner, uint8_t sound);
   void setSound(uint8_t sound);
   void update(void);
   void refreshLinks(void);

private:
   MyPanel *m_topframe;
   Proph2000 *m_proph;
   MySoundParam *m_owner;
   uint8_t m_sound;
   bool m_busy;
   std::vector<std::function<void()>> m_pull;
   EnvDisp *m_vca, *m_vcf;
   Ui::Chip *m_chip[16];
   wxStaticText *m_link_note;

   void commit(void);
   template<class F> void forSoundAndPartner(F f);
};

#endif
