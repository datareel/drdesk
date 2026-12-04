// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: docframe.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 10/26/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- // 
// ------------- Program Description and Details ------------- // 
// ----------------------------------------------------------- // 
/*
This library is free software; you can redistribute it and/or
modify it under the terms of the GNU Lesser General Public
License as published by the Free Software Foundation; either
version 3 of the License, or (at your option) any later version.
 
This library is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public
License along with this library. If not, see
<https://www.gnu.org/licenses/>.

MDI document frame with a grid.
*/
// ----------------------------------------------------------- // 
#include "drdeskfw/docframe.h"
#include "drdeskfw/launch.h"

namespace drdeskfw {

BEGIN_EVENT_TABLE(DocFrame, wxMDIChildFrame)
  EVT_GRID_CELL_LEFT_DCLICK(DocFrame::OnCellLeftDClick)
  EVT_CLOSE(DocFrame::OnClose)
END_EVENT_TABLE()

DocFrame::DocFrame(wxMDIParentFrame *parent, const wxString &title,
		   const wxPoint &pos, const wxSize &size, long style) :
  wxMDIChildFrame(parent, wxID_ANY, title, pos, size, style)
{
  document_name = title;
  print_settings.document_name = title;
}

void DocFrame::InitDocument()
{
  grid = CreateGrid();
  LoadDocument();
  if(grid) grid->ApplyStyle();
}

void DocFrame::SetDocumentName(const wxString &name)
{
  document_name = name;
  print_settings.document_name = name;
  SetTitle(name);
}

GridWindow *DocFrame::CreateGrid()
{
  return new GridWindow(this);
}

void DocFrame::OnCellLeftDClick(wxGridEvent &event)
{
  OnCellDoubleClick(event.GetRow(), event.GetCol());
  event.Skip();
}

void DocFrame::OnCellDoubleClick(int row, int col)
{
  if(grid && grid->IsHyperlinkCell(row, col)) {
    LaunchURL(grid->GetCellValue(row, col), this);
  }
}

void DocFrame::OnClose(wxCloseEvent &event)
{
  if(event.CanVeto() && !CanCloseDocument()) {
    event.Veto();
    return;
  }
  event.Skip();
}

} // namespace drdeskfw
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
