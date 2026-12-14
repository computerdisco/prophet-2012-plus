#ifndef __UNDOH__
#define __UNDOH__

#include <wx/wx.h>
#include <functional>
#include <vector>

class Proph2000;

// Undo / redo for the editable parameters (sounds, maps, presets). Edits that arrive close together (a slider drag) are one step.
// Sample audio is not part of it: delete and import ask first instead.
class UndoStack
{
public:
   explicit UndoStack(Proph2000 *proph);
   void changed(void);                 // called after every parameter edit
   void reset(void);                   // the current state becomes the starting point (after load / discard / receive)
   // the next change becomes its own step carrying extra work (restoring deleted audio on undo, deleting it again on redo)
   void beginStep(std::function<void()> undoFn, std::function<void()> redoFn);
   bool undo(void);
   bool redo(void);
   bool canUndo(void) const { return !m_undo.empty(); }
   bool canRedo(void) const { return !m_redo.empty(); }
   std::function<void()> onRestore;    // refresh the whole GUI
   std::function<void()> onChanged;    // an edit happened (dirty marker)

private:
   typedef std::vector<uint8_t> Snap;
   Proph2000 *m_proph;
   struct Extra { std::function<void()> undo, redo; };
   std::vector<Snap> m_undo, m_redo;
   std::vector<Extra> m_undoX, m_redoX;
   Extra m_pending;
   bool m_force;
   Snap m_cur;
   wxLongLong m_last;
   bool m_restoring;
   Snap take(void) const;
   void apply(const Snap &s);
};

#endif
