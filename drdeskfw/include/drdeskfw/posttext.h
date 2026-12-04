// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: posttext.h
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 10/26/2026
// Date Last Modified: 12/04/2026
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

Thread safe text output. wxWidgets 3 does not allow GUI calls from
worker threads (wxMutexGuiEnter() is not supported by wxGTK3), so
worker threads use PostText() to have the main thread append text
to a window.
*/
// ----------------------------------------------------------- //
#ifndef __DRDESKFW_POSTTEXT_HPP__
#define __DRDESKFW_POSTTEXT_HPP__

#include "drdeskfw/wx_incs.h"

namespace drdeskfw {

// Append text to a text window from any thread. The text is appended
// by the main thread when it next processes events; text posted before
// then is appended with it in one batch. The window keeps about the
// last million characters: older lines are removed. Does nothing if
// the window pointer is null.
void PostText(wxTextCtrl *win, const wxString &text);

} // namespace drdeskfw

#endif // __DRDESKFW_POSTTEXT_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
