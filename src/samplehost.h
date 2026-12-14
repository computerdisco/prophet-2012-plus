#ifndef __SAMPLEHOST_H__
#define __SAMPLEHOST_H__

#include <vector>
#include <string>
#include <stdint.h>

class Proph2000;

// Where an editing tool (EQ, Blend, Record) finds its samples and puts the result: the Prophet's sixteen sample slots or the Studio 440's 32 pads.
class SampleHost
{
public:
   virtual ~SampleHost() {}
   virtual int slotCount() const = 0;                                    // 16 on the Prophet, 32 on the 440
   virtual uint32_t words(int slot) const = 0;                           // 0 = empty
   virtual const uint16_t *data(int slot) const = 0;                     // 12 bit words, 2048 = silence
   virtual unsigned rate(int slot) const = 0;                            // Hz
   virtual std::string name(int slot) const = 0;
   virtual int freeFor(int slot) const = 0;                              // words the slot could hold (what it holds now counts as free)
   virtual bool put(int slot, const std::vector<uint16_t> &w, unsigned hz, const std::string &name) = 0;   // one undoable step
   virtual bool prophet() const { return false; }                        // the Prophet keeps its own undo, stereo pairs and sound settings
};

// the Prophet's sample memory (reads only: the Prophet dialogs commit through their own undo code)
class ProphHost : public SampleHost
{
public:
   explicit ProphHost(Proph2000 *p) : m_p(p) {}
   int slotCount() const override { return 16; }
   uint32_t words(int slot) const override;
   const uint16_t *data(int slot) const override;
   unsigned rate(int slot) const override;
   std::string name(int slot) const override;
   int freeFor(int slot) const override;
   bool put(int, const std::vector<uint16_t> &, unsigned, const std::string &) override { return false; }
   bool prophet() const override { return true; }
private:
   Proph2000 *m_p;
};

#endif
