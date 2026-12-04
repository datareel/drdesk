// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: statpanel.h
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

Progress panel: a dialog with a progress gauge, a message window and
a Close button that also tells the running operation to stop. Based on
StatusPanel in the Encrypted Password Database GUI.
*/
// ----------------------------------------------------------- // 
#ifndef __DRDESKFW_STATPANEL_HPP__
#define __DRDESKFW_STATPANEL_HPP__

#include "drdeskfw/wx_incs.h"

namespace drdeskfw {

class StatusPanel : public wxDialog
{
public:
  StatusPanel(wxWindow *parent, const wxString &title = "Progress Monitor",
	      int gauge_range = 1000);

public: // Event handlers
  void OnCancel(wxCommandEvent &event);

public:
  void WriteMessage(const wxString &message);
  void SetProgress(int value);    // 0 to the gauge range
  void SetRange(int gauge_range);
  void ResetPanel();              // Clear the messages and the gauge
  void ShowPanel();               // Show without blocking the caller
  void ClosePanel();              // Hide and reset

  // True after the user pressed Close while an operation was running.
  // Long operations check this between steps.
  bool IsCancelled() const { return cancel_event; }

private:
  wxGauge *status_gauge;  // Progress gauge
  wxTextCtrl *status_win; // Status windows
  bool cancel_event; 

private:
  DECLARE_EVENT_TABLE()
};

} // namespace drdeskfw

#endif // __DRDESKFW_STATPANEL_HPP__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
