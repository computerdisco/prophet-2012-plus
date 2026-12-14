#ifndef __KITBUILDER440_H__
#define __KITBUILDER440_H__

#include <wx/wx.h>
#include <wx/notebook.h>
#include <wx/spinctrl.h>
#include <vector>

class Studio440Panel;
class ThemedButton;
class ThemedSlider;
class ThemedToggleButton;
class SampleEditor440;
class Oled440;

// Step 2 of the Studio 440 tab, EDIT: the selected pad's waveform and every setting the 440 has for it, in sub-tabs
// (Wave, Sample, Amplifier, Filter, Pitch, Voice), for both parameter sets (normal and ALT PARAMS).
class KitBuilder440 : public wxPanel
{
public:
   KitBuilder440(wxWindow *parent, Studio440Panel *owner);
   void refresh(void);                                   // follow the pads and the selection
private:
   struct Cell { ThemedSlider *sl; Oled440 *val; ThemedToggleButton *gate; int off, kind, lo, hi; };   // kind: 0 plain, 1 signed amount, 2 time with gate
   Studio440Panel *m_owner;
   SampleEditor440 *m_editor;
   wxNotebook *m_book;
   wxStaticText *m_title, *m_hint;
   wxChoice *m_set;
   wxTextCtrl *m_name;
   wxSpinCtrl *m_root, *m_high, *m_loopStart, *m_loopEnd, *m_playStart, *m_playEnd, *m_midiCh;
   wxStaticText *m_rootName, *m_highName;
   ThemedToggleButton *m_loopOn, *m_loopBi, *m_loopBack, *m_loopRel, *m_bendGate;
   wxChoice *m_voice, *m_midiOut;
   ThemedButton *m_copy, *m_revert, *m_remove;
   std::vector<Cell> m_cells;
   bool m_loading, m_noReload;

   int setSel(void) const { return m_set->GetSelection(); }            // 0 = A, 1 = B, 2 = both (linked)
   void load(void);
   void enableAll(bool on);
   void writeByte(int off, int v);
   void setField(int field, uint32_t v);                               // 0 start, 1 end, 2 loop start, 3 loop end (relative words)
   uint32_t getField(int field) const;
   void changed(void);
   Cell &addCell(wxWindow *parent, wxSizer *into, int off, int kind, int lo, int hi, const wxString &accent, bool gate = false);
};

#endif
