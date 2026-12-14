#ifndef __PRESETPLUSH__
#define __PRESETPLUSH__

#include <wx/wx.h>
#include <functional>
#include <vector>

class MyPanel;
class Proph2000;
class ThemedButton;
class ThemedSlider;
class ModeTile;
class SplitStrip;
namespace Ui { class Card; class CardGrid; class SelectorBar; }

namespace PresetNames { wxString get(int preset); void set(int preset, const wxString &name); }

// The friendlier Presets page, built from the shared UI kit: a selector bar, a name / summary strip, and a grid of cards
// (Sounds, Keyboard, Voices, Modulation, MIDI, Arpeggiator) that flows into one, two or three columns with the window.
class PresetPlus : public wxPanel
{
public:
   PresetPlus(wxWindow *parent, MyPanel *topframe, Proph2000 *proph, uint8_t preset);
   void setPreset(uint8_t preset);
   void update(void);

private:
   MyPanel *m_topframe;
   Proph2000 *m_proph;
   uint8_t m_preset;
   bool m_busy;

   std::vector<std::function<void()>> m_pull;          // each control's "show the data" function
   wxTextCtrl *m_name;
   wxStaticText *m_summary;
   Ui::SelectorBar *m_sel;
   Ui::CardGrid *m_grid;
   ModeTile *m_mode[9];
   wxStaticText *m_mode_text;
   SplitStrip *m_split, *m_arp_split;
   Ui::Card *m_cardSounds, *m_cardKeys, *m_cardVoices, *m_cardMod, *m_cardMidi, *m_cardArp;
   wxSizer *m_leftBox, *m_rightBox, *m_splitBox, *m_velBox;
   int m_wrapW;

   void commit(void);
   void build(void);
   void relayoutCards(void);
   wxString summaryText(void) const;
   void copyPreset(void);
   void pastePreset(void);
   void copyMidiToAll(void);
};

#endif
