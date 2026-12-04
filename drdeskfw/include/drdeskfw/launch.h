// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: launch.h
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

Open documents and web links from an application. Based on the
StartDocument() and LaunchURL() functions in the Encrypted Password
Database GUI (startdoc.cpp).
*/
// ----------------------------------------------------------- // 
#ifndef __DRDESKFW_LAUNCH_HPP__
#define __DRDESKFW_LAUNCH_HPP__

#include "drdeskfw/wx_incs.h"

namespace drdeskfw {

// True if the text is an http:// or https:// link
bool IsHyperlink(const wxString &text);

// Open a document. With an empty app_name the operating system's
// default application for the file type is used, otherwise app_name
// is started with the document name as its argument. Returns true if
// the document was opened. Errors are shown in a message box.
bool StartDocument(const wxString &document_name,
		   const wxString &app_name = wxEmptyString);

// Open an http or https link in the default web browser, after asking
// the user if confirm is true. Other text is never started as a
// program or passed to a shell. Returns true if the browser was started.
bool LaunchURL(const wxString &url, wxWindow *parent = nullptr,
	       bool confirm = true);

} // namespace drdeskfw

#endif // __DRDESKFW_LAUNCH_HPP__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
