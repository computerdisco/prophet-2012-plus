#ifndef __TRANSFERDLGH__
#define __TRANSFERDLGH__

#include <wx/wx.h>

// The "Transfer" window shown while the Prophet is sending or receiving: a wizard carries a sample cube along
// a Prophet keyboard, sets it down, it vanishes in a flash of magic, and he walks back for the next one.
// Drop-in replacement for wxProgressDialog (Update / Show / Hide); safe to call from the MIDI thread.
class TransferDlg : public wxDialog
{
public:
   TransferDlg();
   ~TransferDlg();

   bool Update(int percent, const wxString &msg = wxEmptyString);   // percent = how far through what is being sent right now
   void setSampleWeights(const unsigned *words16);                    // sample sizes, so the key row can show the whole transfer
   bool Show(bool show = true) override;
   static int scene();                    // 0 the wizard (the original), 1 a Macintosh Classic talking to a Prophet 2000
   static void setScene(int s);

private:
   enum Phase { P_PICKUP, P_WALK_FWD, P_PUTDOWN, P_POOF, P_WALK_BACK, P_APPEAR };

   wxCriticalSection m_cs;
   int m_percent;
   wxString m_msg;
   bool m_receiving;
   int m_slot;                 // sample being transferred (-1: not a sample message)
   unsigned m_weights[16];

   wxTimer m_timer;
   Phase m_phase;
   int m_t;            // ticks inside the phase
   double m_x;         // wizard x on the stage (forward direction)
   int m_tick;         // global tick (walk cycle, twinkle)

   void doShow(bool show);
   void OnTimer(wxTimerEvent &event);
   void OnPaint(wxPaintEvent &event);
   void reset(void);
};

#endif
