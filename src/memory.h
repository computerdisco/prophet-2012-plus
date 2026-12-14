#ifndef __MEMORYH__
#define __MEMORYH__

#include <wx/wx.h>
#include <functional>

class Proph2000;

// Everything that depends on whether the sampler has the memory expansion goes through here:
// standard Prophet 2000: 256K words in two banks of 128K; with the 512KW expansion: two banks of 256K.
namespace Mem
{
   unsigned bankCapacity(const Proph2000 *p);          // usable words in one bank
   unsigned bankUsed(const Proph2000 *p, int bank);    // words used in bank 0 (A) or 1 (B)
   wxString describe(const Proph2000 *p);              // one line for the status text
   // asks which memory the sampler has; `apply(true)` = expansion fitted. Returns false if cancelled.
   bool ask(wxWindow *parent, bool current, std::function<void(bool)> apply);
}

#endif
