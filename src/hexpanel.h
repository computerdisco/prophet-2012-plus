#ifndef __HEXPANELH__
#define __HEXPANELH__

#include <wx/wx.h>
#include <wx/graphics.h>

class Proph2000;

// "HEX": the raw 24-bit sample addresses of a sound, presented as a cursed grimoire page.
// Read-only; click a value to copy it.
class HexPanel : public wxPanel
{
public:
   HexPanel(wxWindow *parent, Proph2000 *proph, uint8_t sound);
   void setSound(uint8_t sound) { m_sound = sound; Refresh(false); }
   void update(void) { Refresh(false); }
   static bool saveSkullPreview(const wxString &path);      // developer aid: a large, clean picture of the skull

private:
   Proph2000 *m_proph;
   uint8_t m_sound;
   int m_hover, m_flash;
   wxTimer m_timer;

   struct Row { int idx; wxRect r; };
   wxRect rowRect(int i) const;
   int hit(const wxPoint &p) const;
   uint32_t address(int i) const;

   void paintPage(wxGraphicsContext *gc, bool text, double W, double H, double tt);
   void OnPaint(wxPaintEvent &e);
   void OnMotion(wxMouseEvent &e);
   void OnLeave(wxMouseEvent &e);
   void OnLeftDown(wxMouseEvent &e);
   void OnTimer(wxTimerEvent &e);
};

// "Sample at a glance": what the sound is, in plain words, plus where it sits in memory.
class GlanceCard : public wxPanel
{
public:
   GlanceCard(wxWindow *parent, Proph2000 *proph, uint8_t sound);
   void setSound(uint8_t sound) { m_sound = sound; Refresh(false); }
   void update(void) { Refresh(false); }
   static bool saveSkullPreview(const wxString &path);      // developer aid: a large, clean picture of the skull

private:
   Proph2000 *m_proph;
   uint8_t m_sound;
   void OnPaint(wxPaintEvent &e);
};

#endif
