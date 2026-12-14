#include "types.h"
#include <wx/wx.h>
#include <algorithm>
#include "theme.h"
#include "zoomhost.h"

ZoomHost::ZoomHost(wxWindow *parent, double minScale, double maxScale) :
   wxPanel(parent, wxID_ANY), m_content(NULL), m_base(1, 1), m_minScale(minScale), m_maxScale(maxScale), m_scale(1.0)
{
   Bind(wxEVT_SIZE, &ZoomHost::OnSize, this);
}

void ZoomHost::setContent(wxWindow *content, const wxSize &base)
{
   m_content = content;
   content->Layout();
   m_base = (base == wxDefaultSize) ? content->GetBestSize() : base;
   if(m_base.x < 1) m_base.x = 1;
   if(m_base.y < 1) m_base.y = 1;
   SetMinSize(wxSize(100, 100));
   wxSize cs = GetSize();
   if(cs.x > 0 && cs.y > 0) relayout(cs.x, cs.y);
}

void ZoomHost::OnSize(wxSizeEvent &e)
{
   relayout(e.GetSize().x, e.GetSize().y);
   e.Skip();
}

void ZoomHost::relayout(int w, int h)
{
   if(!m_content || w <= 0 || h <= 0) return;
   double sx = (double)w / m_base.x, sy = (double)h / m_base.y;
   m_scale = std::max(m_minScale, std::min(m_maxScale, std::min(sx, sy)));
   wxSize logical((int)(w / m_scale + 0.5), (int)(h / m_scale + 0.5));
   Theme::setViewZoom(this, logical);                     // everything inside is drawn at m_scale
   int ox = std::max(0, (logical.x - m_base.x) / 2), oy = std::max(0, (logical.y - m_base.y) / 2);
   if(oy > 24) oy = 24 + (oy - 24) / 3;                    // sit nearer the top than the middle
   m_content->SetSize(ox, oy, m_base.x, m_base.y);
}

void ZoomHost::remeasureLater(wxWindow *page)
{
   page->CallAfter([page]() {
      wxSizer *outer = page->GetSizer(); if(!outer) return;
      for(int pass = 0; pass < 2; pass++)
      {
         outer->Layout();
         for(wxSizerItem *it : outer->GetChildren()) if(wxWindow *w = it->GetWindow())
         {
            int right = 0;
            for(wxWindow *ch : w->GetChildren()) if(ch->IsShown()) right = std::max(right, ch->GetRect().GetRight() + 1);
            if(w->GetSizer()) right = std::max(right, w->GetSizer()->CalcMin().x);
            if(right > 0) w->SetMinSize(wxSize(right + 8, -1));
         }
      }
      outer->Layout();
      if(ZoomHost *host = dynamic_cast<ZoomHost *>(page->GetParent()))
      {
         wxSize need = outer->CalcMin(), now = page->GetSize();
         for(wxWindow *ch : page->GetChildren()) if(ch->IsShown()) need.x = std::max(need.x, ch->GetRect().GetRight() + 9);      // including anything placed by hand, outside the sizer
         host->setContent(page, wxSize(std::max(need.x, now.x), std::max(need.y, now.y)));
      }
   });
}
