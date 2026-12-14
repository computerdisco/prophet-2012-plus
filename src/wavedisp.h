#ifndef __WAVEDISPH__
#define __WAVEDISPH__

#include <functional>

// Sample display with zoom (+ / - / fit buttons, wheel, pinch, overview bar) and draggable, labelled markers
// for the start / end point and the sustain and release loops.
class WaveDisp : public wxPanel
{
public:
   typedef enum { WAVEDISP_NOHIGHLIGHT, WAVEDISP_SAMPLERANGE, WAVEDISP_SUSTAINLOOP, WAVEDISP_RELEASELOOP } hightlighttype_te;
   typedef enum { M_START, M_END, M_SUS_START, M_SUS_END, M_REL_START, M_REL_END, M_COUNT } marker_te;

   WaveDisp(wxWindow *parent, wxWindowID id, const wxPoint& pos, const wxSize& size);
   ~WaveDisp();

   void render(void) { Refresh(false); }

   void setSampleWords(uint32_t samplewords);
   void setHighlightType(hightlighttype_te type);

   void setStartPoint(uint32_t startpoint);
   void setEndPoint(uint32_t endpoint);

   void setSustainLoopStart(uint32_t pos);
   void setSustainLoopEnd(uint32_t pos);
   void setDisplaySustainLoop(bool flag);

   void setReleaseLoopStart(uint32_t pos);
   void setReleaseLoopEnd(uint32_t pos);
   void setDisplayReleaseLoop(bool flag);

   void setSampleData(uint16_t *ptr) { m_sample_data_u16 = ptr; Refresh(false); };

   void zoomIn(void);
   void zoomOut(void);
   void resetZoom(void);

   // called while a marker is dragged: which marker, new position (in samples). Without a handler the markers are fixed.
   void setMarkerHandler(std::function<void(int, uint32_t)> h) { m_handler = h; }
   void applyMarker(int which, uint32_t v) { if(m_handler) m_handler(which, v); }
   std::function<void()> onFindLoop;                    // the FIND LOOP button
   void setNote(const wxString &s) { m_note = s; m_note_time = wxGetLocalTimeMillis(); Refresh(false); }

private:
   struct Flag { wxRect r; bool valid; };

   hightlighttype_te hightlighttype_e;
   uint16_t *m_sample_data_u16;
   uint32_t m_sample_words;
   uint32_t m_pos[M_COUNT];
   bool m_display_sustain_loop;
   bool m_display_release_loop;
   double m_zoom;                  // 1 = whole sample
   double m_view_start;            // first visible sample
   std::function<void(int, uint32_t)> m_handler;

   int m_drag;                     // marker being dragged, -1 none
   int m_hover;
   bool m_pan;
   double m_pan_anchor_start; int m_pan_anchor_x;
   bool m_ov_drag; double m_ov_grab;
   bool m_snap_zero;               // dragged markers snap to rising zero crossings
   bool m_seam;                    // show the loop seam (end joined to start) in an inset
   wxString m_note; wxLongLong m_note_time;
   uint32_t snapToZero(uint32_t v, double radius) const;

   double viewLen(void) const;
   void clampView(void);
   void zoomAt(double factor, double focus_sample);
   double sampleAtX(int x) const;
   int xOfSample(double s) const;
   bool markerActive(int m) const;
   wxRect flagRect(int m, wxGraphicsContext *gc) const;
   wxRect flagRectDC(int m) const;
   int hitMarker(const wxPoint &p) const;
   wxRect stripRect(void) const;
   wxRect btnRect(int i) const;      // 0 = minus, 1 = plus, 2 = fit, 3 = zero-crossing snap
   wxRect overviewRect(void) const;
   uint32_t clampValue(int m, double s) const;
   void updateCursor(const wxPoint &p);

   void OnPaint(wxPaintEvent &event);
   void OnSize(wxSizeEvent &event);
   void OnMouseWheel(wxMouseEvent &event);
   void OnMagnify(wxMouseEvent &event);
   void OnKeyEvent(wxKeyEvent &event);
   void OnLeftDown(wxMouseEvent &event);
   void OnLeftUp(wxMouseEvent &event);
   void OnMotion(wxMouseEvent &event);
   void OnCaptureLost(wxMouseCaptureLostEvent &event);
   void OnLeave(wxMouseEvent &event);
};

#endif
