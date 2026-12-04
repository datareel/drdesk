// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: launch.cpp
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

Open documents and web links from an application.
*/
// ----------------------------------------------------------- // 
#include "drdeskfw/launch.h"

namespace drdeskfw {

bool IsHyperlink(const wxString &text)
{
  wxString s(text);
  s.Trim(false).Trim(true);
  s.MakeLower();
  return s.StartsWith("http://") || s.StartsWith("https://");
}

bool StartDocument(const wxString &document_name, const wxString &app_name)
{
  if(document_name.IsEmpty()) return false;

  if(app_name.IsEmpty()) {
    // Use the default application to launch this document
    if(wxLaunchDefaultApplication(document_name)) return true;
    wxString sbuf("Could not open the document ");
    sbuf += document_name;
    wxMessageBox(sbuf, "Program Message", wxOK|wxCENTRE|wxICON_EXCLAMATION);
    return false;
  }

  // Run the named program without a shell
  const wxString args[] = { app_name, document_name };
  const wchar_t *argv[] = { args[0].wc_str(), args[1].wc_str(), nullptr };
  if(wxExecute(argv) != 0) return true;
  wxString sbuf("Could not start ");
  sbuf += app_name;
  wxMessageBox(sbuf, "Program Message", wxOK|wxCENTRE|wxICON_EXCLAMATION);
  return false;
}

bool LaunchURL(const wxString &url, wxWindow *parent, bool confirm)
// 10/25/2026: Open an http or https URL in the default web browser,
// after asking the user. Other text is never started as a program or
// passed to a shell.
{
  wxString sbuf(url);
  sbuf.Trim(false).Trim(true);
  if(!IsHyperlink(sbuf)) return false;
  for(size_t i = 0; i < sbuf.length(); i++) {
    wxUniChar c = sbuf[i];
    if(c < 32 || c == 127 || c == ' ' || c == '"' || c == '\\') {
      wxMessageBox("This link has spaces or control characters and was not opened",
		   "Program Message", wxOK|wxCENTRE|wxICON_EXCLAMATION, parent);
      return false;
    }
  }
  if(confirm) {
    wxString mbuf("Open this link in your web browser?\n\n");
    mbuf += sbuf;
    if(wxMessageBox(mbuf, "Open Link", wxYES_NO|wxCENTRE|wxICON_QUESTION,
		    parent) != wxYES) {
      return false;
    }
  }
  return wxLaunchDefaultBrowser(sbuf);
}

} // namespace drdeskfw
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
