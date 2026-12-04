// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: textwin.h
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 10/26/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// ---------- Include file description and details ----------- //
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

Text window with key, text, and mouse event handlers that
applications can fill in.
*/
// ----------------------------------------------------------- //
#ifndef __DRDESKFW_TEXTWIN_HPP__
#define __DRDESKFW_TEXTWIN_HPP__

#include "drdeskfw/wx_incs.h"

namespace drdeskfw {

class TextWindow: public wxTextCtrl
{
public:
  TextWindow(wxWindow* parent, wxWindowID id, const char *value,
	     int x=-1, int y=-1, int width=-1, int height=-1,
	     long style=0):
    wxTextCtrl(parent, id, value, wxPoint(x, y), wxSize(width, height), style)
  {

  }

  TextWindow(wxWindow* parent, wxWindowID id, const wxString &value,
	     int x=-1, int y=-1, int width=-1, int height=-1,
	     long style=0):
    wxTextCtrl(parent, id, value, wxPoint(x, y), wxSize(width, height), style)
  {

  }

public:
  void OnKeyDown(wxKeyEvent& event);
  void OnKeyUp(wxKeyEvent& event);
  void OnChar(wxKeyEvent& event);
  void OnText(wxCommandEvent& event);
  void OnMouseEvent(wxMouseEvent& event);

private:
  DECLARE_EVENT_TABLE()
};

} // namespace drdeskfw

#endif // __DRDESKFW_TEXTWIN_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
