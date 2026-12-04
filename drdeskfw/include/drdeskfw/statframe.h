// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: statframe.h
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 10/26/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- // 
// ---------- Include File Description and Details  ---------- // 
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

Status window: a floating frame with a read only text window that an
application writes progress and error messages to. Closing it hides it.
Based on StatusFrame in the Encrypted Password Database GUI.
*/
// ----------------------------------------------------------- // 
#ifndef __DRDESKFW_STATFRAME_HPP__
#define __DRDESKFW_STATFRAME_HPP__

#include "drdeskfw/wx_incs.h"

namespace drdeskfw {

class StatusFrame : public wxFrame
{
public:
  // The frame floats on parent and starts hidden
  StatusFrame(wxWindow *parent, const wxString &title,
	      const wxFont *font = nullptr,
	      const wxPoint &pos = wxPoint(50, 50),
	      const wxSize &size = wxSize(350, 320));

public: // Event handlers
  void OnCloseWindow(wxCloseEvent &event);

public: // Helper functions
  // Append a line. Call from the main thread; worker threads use
  // drdeskfw::PostText() with GetTextWindow().
  void WriteMessage(const wxString &message);
  void Clear();
  wxTextCtrl *GetTextWindow() { return status_win; }

private:
  wxTextCtrl *status_win; // Status window

private:
  // Any class wishing to process wxWidgets events must use this macro
  DECLARE_EVENT_TABLE()
};

} // namespace drdeskfw

#endif // __DRDESKFW_STATFRAME_HPP__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
