#ifndef __KEYMAPVIEW_H__
#define __KEYMAPVIEW_H__

#include <wx/wx.h>
#include <functional>
#include <vector>

class Proph2000;

// Visual key mapping for one map: sound chips (click to add / select), coloured key zones above a piano
// (drag a zone edge to resize), and a red triangle on the key where each sound plays at its original pitch
// (drag it to retune the zone). Replaces the old right-click / left-click keyboard.
class KeyMapView : public wxControl
{
public:
   KeyMapView(wxWindow *parent, Proph2000 *proph, uint8_t map);
   void setMap(uint8_t map);
   bool removeSelected(void);                 // takes the selected sound out of the map
   wxSize DoGetBestSize() const wxOVERRIDE;
   bool AcceptsFocus() const wxOVERRIDE { return false; }

   std::function<void(int sound, bool final)> onChanged;   // data changed (final = mouse released / one-off edit)
   std::function<void(int sound)> onOpenSound;             // double click on a zone

private:
   Proph2000 *m_proph;
   uint8_t m_map;          // 0..15
   int m_sel;              // selected sound (0..15) or -1
   int m_drag;             // 0 none, 1 edge, 2 original-key triangle
   int m_drag_sound;
   int m_hover_chip;

   struct Zone { int sound; int lo, hi; };

   int half() const { return m_map / 8; }
   int field() const { return m_map % 8; }
   uint8_t &hiRef(int sound) const;
   uint8_t &transRef(int sound) const;
   bool mapped(int sound) const;
   int rootKey(int sound) const;
   int origKey(int sound) const;
   void zones(std::vector<Zone> &z) const;
   void setHi(int sound, int v);
   void setTrans(int sound, int v);
   void unmapSound(int sound);
   void addSound(int sound);
   void commit(int sound, bool final);

   // geometry
   double noteEdge(int note) const;          // left edge of a semitone slot; note in [36, 97]
   int noteAt(double x) const;
   wxRect chipRect(int i) const;
   int W() const;
   int pianoH() const;
   int infoY() const;
   wxRect bandRect() const;
   wxRect pianoRect() const;
   wxColour zoneColour(int sound) const;

   void onPaint(wxPaintEvent &);
   void onErase(wxEraseEvent &) {}
   void onMouse(wxMouseEvent &);
   void onCaptureLost(wxMouseCaptureLostEvent &) { m_drag = 0; Refresh(); }
   wxDECLARE_EVENT_TABLE();
};

#endif
