#ifndef __IMPORTASSISTANTH__
#define __IMPORTASSISTANTH__

#include <wx/wx.h>
#include <vector>
#include <stdint.h>

class MyPanel;
class Proph2000;
class Logger;
class MemBars;

// Imports several sound files at once as a multisample: finds each file's pitch, suggests the cheapest sample rate that
// keeps its top end, places the files in free slots in pitch order, shows what it costs in each bank, can squeeze the lot
// into memory, and can build the keyboard map from the pitches.
class ImportAssistant : public wxDialog
{
public:
   ImportAssistant(wxWindow *parent, MyPanel *main, Proph2000 *proph, Logger *log, const wxArrayString &files, int startSlot);
   int firstSlot() const { return m_first_slot; }
   bool done() const { return m_done; }

private:
   struct Item
   {
      wxString path, name, why;
      std::vector<uint16_t> orig;             // 12-bit values (2048 = silence), mono
      unsigned origRate = 0;
      int note = -1;                          // -1: pitch not found
      int rate = 0;                           // 0..2 -> 15.6 / 31.25 / 41.7 kHz
      int sugg = -1;
      int slot = 0;
      int loopType = 3;                       // Wave::loop_mode_te
      uint32_t loopStart = 0, loopEnd = 0;
      bool ok = false;
      wxChoice *cSlot = NULL, *cNote = NULL, *cRate = NULL;
      wxStaticText *lName = NULL, *lSize = NULL;
   };
   MyPanel *m_main;
   Proph2000 *m_proph;
   Logger *m_log;
   std::vector<Item> m_items;
   MemBars *m_bars;
   wxStaticText *m_status, *m_head;
   wxCheckBox *m_match, *m_map;
   wxButton *m_import, *m_fit;
   int m_first_slot;
   bool m_done;
   static unsigned rateHz(int idx) { return idx == 0 ? 15625 : (idx == 1 ? 31250 : 41667); }
   unsigned words(const Item &it, int rateIdx) const;
   void load(Item &it);
   void place(int startSlot);
   void build(void);
   void refresh(void);
   void fit(void);
   void doImport(void);
   void convert(const Item &it, std::vector<uint16_t> &out) const;
};

#endif
