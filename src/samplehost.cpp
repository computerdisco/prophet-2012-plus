#include "types.h"
#include <wx/wx.h>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "memory.h"
#include "samplehost.h"

uint32_t ProphHost::words(int slot) const { return m_p->getSampleWords((uint8_t)slot); }
const uint16_t *ProphHost::data(int slot) const { return m_p->getSampleData((uint8_t)slot); }
unsigned ProphHost::rate(int slot) const
{
   switch(m_p->getSampleRate((uint8_t)slot)) { case Proph2000::SR_15625HZ: return 15625; case Proph2000::SR_31250HZ: return 31250; default: return 41667; }
}
std::string ProphHost::name(int slot) const { return std::string(m_p->getSampleName((uint8_t)slot)); }
int ProphHost::freeFor(int slot) const
{
   int bank = slot < 8 ? 0 : 1;
   return (int)Mem::bankCapacity(m_p) - (int)Mem::bankUsed(m_p, bank) + (int)m_p->getSampleWords((uint8_t)slot);
}
