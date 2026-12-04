// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: textwin.cpp
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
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
  
Define  a text ctrl which allows to call different wxTextCtrl
functions interactively.
*/
// ----------------------------------------------------------- // 
#include "drdeskfw/textwin.h"

namespace drdeskfw {

BEGIN_EVENT_TABLE(TextWindow, wxTextCtrl)
  EVT_KEY_DOWN(TextWindow::OnKeyDown)
  EVT_KEY_UP(TextWindow::OnKeyUp)
  EVT_CHAR(TextWindow::OnChar)
  EVT_TEXT(-1, TextWindow::OnText)
  EVT_MOUSE_EVENTS(TextWindow::OnMouseEvent)
END_EVENT_TABLE()

void TextWindow::OnMouseEvent(wxMouseEvent& event)
// Motion, enter, leave, and button events are passed on. Other mouse
// events (dragging and the wheel) are not, as in the original code.
{
  if(!event.Moving() && !event.Entering() && !event.Leaving()) {
    bool button = event.LeftDown() || event.LeftUp() || event.LeftDClick() ||
      event.MiddleDown() || event.MiddleUp() || event.MiddleDClick() ||
      event.RightDown() || event.RightUp() || event.RightDClick();
    if(!button) return; // Unknown mouse event
  }

  event.Skip();
}

void TextWindow::OnText(wxCommandEvent& WXUNUSED(event))
// Text changed in the control
{

}

void TextWindow::OnChar(wxKeyEvent& event)
{
  event.Skip();
}

void TextWindow::OnKeyUp(wxKeyEvent& event)
{
  event.Skip();
}

void TextWindow::OnKeyDown(wxKeyEvent& event)
{
  event.Skip();
}

} // namespace drdeskfw
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
