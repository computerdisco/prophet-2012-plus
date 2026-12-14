#ifndef __SAMPLEVIEW_H__
#define __SAMPLEVIEW_H__

#include <wx/wx.h>
#include <functional>
#include <vector>

// Overview of the sample memory: per bank a proportional memory map plus a compact table of the loaded samples.
// Selecting a sample (map or table) tells the owner, which then offers Play/Delete/Import/Export/Generate for it.
class SampleView : public wxControl
{
public:
   struct Info
   {
      Info() : words(0), rate_hz(0) {}
      unsigned words;       // 0 = empty slot
      wxString name;
      unsigned rate_hz;     // 15625, 31250, 41667
   };

   SampleView(wxWindow *parent, wxWindowID id = wxID_ANY);

   // bank_capacity_words: usable words per bank (128K or 256K)
   void setData(const std::vector<Info> &infos, unsigned bank_capacity_words);
   int selected() const { return m_selected; }
   void select(int sample);                      // 0..15, -1 = none
   const Info &info(int sample) const { return m_info[sample]; }

   std::function<void(int)> onSelect;            // selection changed
   std::function<void(int)> onActivate;          // double click: rename
   std::function<void(int, int)> onMove;         // a sample was dragged from one slot onto another (move, or swap if that slot holds one)
   wxSize DoGetBestSize() const wxOVERRIDE;
   bool AcceptsFocus() const wxOVERRIDE { return false; }

private:
   struct Layout;
   void onPaint(wxPaintEvent &);
   void onErase(wxEraseEvent &) {}
   void onMouse(wxMouseEvent &);
   void onMotion(wxMouseEvent &);
   void onUp(wxMouseEvent &);
   void onLost(wxMouseCaptureLostEvent &) { m_dragFrom = -1; m_dragging = false; Refresh(false); }
   int m_dragFrom = -1; bool m_dragging = false; wxPoint m_down, m_pos;
   void onSize(wxSizeEvent &);
   int secH() const;
   int m_mapH, m_rowH;
   int hitTest(const wxPoint &p) const;
   void layout(int bank, int &y_head, int &y_map, int &y_table) const;

   std::vector<Info> m_info;
   unsigned m_capacity;
   int m_selected;
   wxFont m_font_head, m_font_num, m_font_text, m_font_small;
   wxDECLARE_EVENT_TABLE();
};

#endif
