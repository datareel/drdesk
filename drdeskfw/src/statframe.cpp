// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: statframe.cpp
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

Status window frame.
*/
// ----------------------------------------------------------- // 
#include "drdeskfw/statframe.h"

namespace drdeskfw {

BEGIN_EVENT_TABLE(StatusFrame, wxFrame)
  EVT_CLOSE(StatusFrame::OnCloseWindow)
END_EVENT_TABLE()

StatusFrame::StatusFrame(wxWindow *parent, const wxString &title,
			 const wxFont *font, const wxPoint &pos,
			 const wxSize &size) :
  wxFrame(parent, wxID_ANY, title, pos, size,
	  wxDEFAULT_FRAME_STYLE|wxFRAME_FLOAT_ON_PARENT)
{
  // Use the parent frame's icon
  wxTopLevelWindow *tlw = parent ?
    wxDynamicCast(wxGetTopLevelParent(parent), wxTopLevelWindow) : nullptr;
  if(tlw) SetIcons(tlw->GetIcons());
  status_win = new wxTextCtrl(this, wxID_ANY, "", wxDefaultPosition,
			      wxDefaultSize, wxTE_MULTILINE|wxTE_READONLY);
  if(font) status_win->SetFont(*font);
  Show(false);
}

// Event handlers
void StatusFrame::OnCloseWindow(wxCloseEvent &event)
// Define the behaviour for the frame closing. The status window is
// hidden, not destroyed, unless the application is closing it.
{
  if(!event.CanVeto()) {
    Destroy();
    return;
  }
  Show(false);
}

void StatusFrame::WriteMessage(const wxString &message)
{
  *(status_win) << "\n" << message;
}

void StatusFrame::Clear()
{
  status_win->Clear();
}

} // namespace drdeskfw
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
