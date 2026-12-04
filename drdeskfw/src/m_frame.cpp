// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: m_frame.cpp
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

Main frame shared by the applications.
*/
// ----------------------------------------------------------- //
#include "drdeskfw/m_frame.h"

namespace drdeskfw {

// --------------------------------------------------------------
// event tables and other macros for wxWidgets
// --------------------------------------------------------------
// The event tables connect the wxWidgets events with the functions (event
// handlers) which process them. It can be also done at run-time, but for the
// simple menu events like this the static method is much simpler.
BEGIN_EVENT_TABLE(MainFrame, wxFrame)
    EVT_MENU(ID_FILE_EXIT,  MainFrame::OnExit)
  EVT_CLOSE(MainFrame::OnCloseWindow)
    EVT_MENU(ID_HELP_ABOUT, MainFrame::OnAbout)
END_EVENT_TABLE()
// --------------------------------------------------------------

// --------------------------------------------------------------
// Main Frame
// --------------------------------------------------------------
MainFrame::MainFrame(ProgramConfig *cfg, wxWindowID id, long style):
  wxFrame(nullptr, id, cfg->ProgramName, wxPoint(50, 50),
	  wxSize(cfg->MainFrameWidth, cfg->MainFrameHeight), style)
{
  config = cfg;
}

void MainFrame::InitFrame()
{
#ifdef __WXMAC__
  // Reqired to allow the about menu relocation, since ABOUT is
  // not the default ID of the about menu
  wxApp::s_macAboutMenuItemId = ID_HELP_ABOUT;
#endif

  // Create a menu bar
  wxMenu *menuFile = new wxMenu("", wxMENU_TEAROFF);

  // The "About" item should be in the help menu
  wxMenu *helpMenu = new wxMenu;
  AddHelpMenuItems(helpMenu);
  helpMenu->Append(ID_HELP_ABOUT, "&About...\tCtrl-A", "About");

  AddFileMenuItems(menuFile);
  menuFile->Append(ID_FILE_EXIT, "E&xit\tAlt-X", "Exit this program");

  // Now append the freshly created menu to the menu bar...
  wxMenuBar *menuBar = new wxMenuBar();
  menuBar->Append(menuFile, "&File");
  AddMenus(menuBar);
  menuBar->Append(helpMenu, "&Help");

  // Attach this menu bar to the frame
  SetMenuBar(menuBar);

#if wxUSE_STATUSBAR
  // Create a status bar (by default with 1 pane only)
  CreateStatusBar(2);
  SetStatusText(config->ProgramName);
#endif // wxUSE_STATUSBAR

  // Initialize all the text, canvas and panel objects
  CreateFrameWindows();
}

// --------------------------------------------------------------
// Event handlers
// --------------------------------------------------------------
void MainFrame::OnExit(wxCommandEvent& WXUNUSED(event))
{
  OnExitProgram();

  // true is to force the frame to close
  Close(true);
}

void MainFrame::OnCloseWindow(wxCloseEvent& event)
{
  OnCloseFrame();
  event.Skip(); // Destroy the frame
}

void MainFrame::OnAbout(wxCommandEvent& WXUNUSED(event))
{
  wxString msg2("About ");
  msg2 += config->ProgramName;

  wxMessageBox(GetAboutText(), msg2, wxOK|wxICON_INFORMATION, this);
}

wxString MainFrame::GetAboutText()
{
  wxString msg1(config->ProgramName);
  msg1 += ".\nVersion ";
  msg1 += config->VersionString;
  return msg1;
}
// --------------------------------------------------------------

} // namespace drdeskfw
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
