#include "types.h"
#include <wx/wx.h>
#include <list>
#include <map>
using namespace std;
#include "stopwatch.h"
#include "proph2000.h"
#include "undo.h"

UndoStack::UndoStack(Proph2000 *proph) : m_proph(proph), m_last(0), m_restoring(false), m_force(false) { m_cur = take(); }

UndoStack::Snap UndoStack::take(void) const
{
   Snap s;
   s.reserve(sizeof(m_proph->m_sound_param_as) + sizeof(m_proph->m_map_param_as) + sizeof(m_proph->m_preset_param_as));
   s.insert(s.end(), (const uint8_t*)m_proph->m_sound_param_as, (const uint8_t*)m_proph->m_sound_param_as + sizeof(m_proph->m_sound_param_as));
   s.insert(s.end(), (const uint8_t*)m_proph->m_map_param_as, (const uint8_t*)m_proph->m_map_param_as + sizeof(m_proph->m_map_param_as));
   s.insert(s.end(), (const uint8_t*)m_proph->m_preset_param_as, (const uint8_t*)m_proph->m_preset_param_as + sizeof(m_proph->m_preset_param_as));
   return s;
}

void UndoStack::apply(const Snap &s)
{
   const uint8_t *p = &s[0];
   memcpy(m_proph->m_sound_param_as, p, sizeof(m_proph->m_sound_param_as)); p += sizeof(m_proph->m_sound_param_as);
   memcpy(m_proph->m_map_param_as, p, sizeof(m_proph->m_map_param_as)); p += sizeof(m_proph->m_map_param_as);
   memcpy(m_proph->m_preset_param_as, p, sizeof(m_proph->m_preset_param_as));
   m_restoring = true;
   m_proph->updateParamBytesFromStruct();
   m_restoring = false;
}

void UndoStack::changed(void)
{
   if(m_restoring) return;
   Snap now = take();
   if(now == m_cur && !m_force) return;      // (a forced step is kept even when only sample audio changed)
   wxLongLong t = wxGetLocalTimeMillis();
   if(m_force || m_undo.empty() || (t - m_last) > 700)         // a new step, unless it follows straight on from the last edit (a drag)
   {
      m_undo.push_back(m_cur); m_undoX.push_back(m_pending);
      m_pending = Extra(); m_force = false;
      if(m_undo.size() > 200) { m_undo.erase(m_undo.begin()); m_undoX.erase(m_undoX.begin()); }
   }
   m_last = t;
   m_cur = now;
   m_redo.clear(); m_redoX.clear();
   if(onChanged) onChanged();
}

void UndoStack::reset(void)
{
   m_undo.clear(); m_redo.clear(); m_undoX.clear(); m_redoX.clear(); m_pending = Extra(); m_force = false; m_cur = take(); m_last = 0;
}

void UndoStack::beginStep(std::function<void()> undoFn, std::function<void()> redoFn)
{
   m_pending.undo = undoFn; m_pending.redo = redoFn; m_force = true;
}

bool UndoStack::undo(void)
{
   if(m_undo.empty()) return false;
   m_redo.push_back(m_cur);
   m_cur = m_undo.back(); m_undo.pop_back();
   Extra x = m_undoX.back(); m_undoX.pop_back(); m_redoX.push_back(x);
   m_last = 0;
   apply(m_cur);
   if(x.undo) { m_restoring = true; x.undo(); m_restoring = false; }
   if(onRestore) onRestore();
   if(onChanged) onChanged();
   return true;
}

bool UndoStack::redo(void)
{
   if(m_redo.empty()) return false;
   m_undo.push_back(m_cur);
   m_cur = m_redo.back(); m_redo.pop_back();
   Extra x = m_redoX.back(); m_redoX.pop_back(); m_undoX.push_back(x);
   m_last = 0;
   apply(m_cur);
   if(x.redo) { m_restoring = true; x.redo(); m_restoring = false; }
   if(onRestore) onRestore();
   if(onChanged) onChanged();
   return true;
}
