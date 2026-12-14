#ifndef __MAPPLUSH__
#define __MAPPLUSH__

#include <wx/wx.h>
#include <functional>
#include <vector>

class MyPanel;
class Proph2000;
class KeyMapView;
class EnvGraph;
class SoundLegend;
namespace Ui { class Card; class CardGrid; class SelectorBar; }

// The friendlier Maps page, built from the shared UI kit: a map selector, a card with the two envelope graphs (they stretch with
// the window), the scaling controls as cards that flow into columns, and the key map across the full width.
class MapPlus : public wxPanel
{
public:
   MapPlus(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, uint8_t map);
   void setMap(uint8_t map);
   bool removeSelected(void);
   void update(void);

private:
   MyPanel *m_topframe;
   Proph2000 *m_proph;
   uint8_t m_map;
   bool m_busy;

   std::vector<std::function<void()>> m_pull;
   Ui::SelectorBar *m_sel;
   Ui::CardGrid *m_grid;
   EnvGraph *m_vca, *m_vcf;
   SoundLegend *m_legend;
   wxStaticText *m_summary, *m_empty;
   KeyMapView *m_keymap;

   void build(void);
   void commit(void);
   void redrawGraphs(void);
   int usedSounds(void) const;
   bool soundUsed(int s) const;
};

#endif
