#ifndef __SCANH__
#define __SCANH__

#include <wx/wx.h>
#include <stdint.h>

// Quick looks at a sample's audio (12-bit values stored in 16-bit words, 2048 = silence)
namespace Scan
{
   // pitch by autocorrelation over a window in the middle of the sample. On failure `why` says why.
   bool detectPitch(const uint16_t *d, uint32_t words, unsigned rate, int &note, int &cents, double &hz, wxString &why);

   // share (0..1) of the sound's energy that lies above `hz`, averaged over several windows; -1 if silent/too short
   double energyAbove(const uint16_t *d, uint32_t words, unsigned rate, double hz);

   // the lowest of the Prophet's rates (15625 / 31250 / 41667) that keeps the sound's top end; `reason` explains it
   int suggestRate(const uint16_t *d, uint32_t words, unsigned srcRate, wxString &reason);
}

#endif
