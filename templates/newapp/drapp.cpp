// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: drapp.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team 
// File Creation Date: 10/26/2026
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

New application template built on the drdeskfw framework library.
Copy this directory to start a new application. See README.md.
*/
// ----------------------------------------------------------- // 

// --------------------------------------------------------------
// Include files
// --------------------------------------------------------------
#include "drapp.h"
#include "drdeskfw/appicon.h"
// --------------------------------------------------------------

// --------------------------------------------------------------
// Resources
// --------------------------------------------------------------
// The window icon is the DataReel atom (drdeskfw/appicon.h); the
// Windows .exe icon is icons/drapp.ico in drapp.rc.
// --------------------------------------------------------------

// Create a new application object: this macro will allow wxWidgets to create
// the application object during program execution (it's better than using a
// static object for many reasons) and also declares the accessor function
// wxGetApp() which will return the reference of the right type not wxApp
IMPLEMENT_APP(WinApp)

// --------------------------------------------------------------
// Program's configurable parameters
// --------------------------------------------------------------
drappProgramConfig::drappProgramConfig()
{
  MainFrameWidth = default_MainFrameWidth = 550;
  MainFrameHeight = default_MainFrameHeight = 400; 
  
  logFile = default_logFile = "newapp.log";

#if defined (__UNIX__)
  cfgFile = default_cfgFile = ".newapp";
#else
  cfgFile = default_cfgFile = "newapp.ini";
#endif

  envSetting = "NEWAPP";
  ProgramName = "New Application";
  VersionNumber = 1.0;
  VersionString = "1.0";
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// event tables and other macros for wxWidgets
// --------------------------------------------------------------
BEGIN_EVENT_TABLE(MainFrame, drdeskfw::MainFrame)
    EVT_MENU(DRAPP_VIEW_CLEAR, MainFrame::OnClear)
END_EVENT_TABLE()
// --------------------------------------------------------------

// --------------------------------------------------------------
// Main Frame
// --------------------------------------------------------------
MainFrame::MainFrame(drdeskfw::ProgramConfig *cfg, wxWindowID id) :
  drdeskfw::MainFrame(cfg, id)
{
  textWin = nullptr;
}

void MainFrame::AddMenus(wxMenuBar *menuBar)
// Menus added here go between File and Help
{
  wxMenu *viewMenu = new wxMenu;
  viewMenu->Append(DRAPP_VIEW_CLEAR, "&Clear", "Clear the text window");
  menuBar->Append(viewMenu, "&View");
}

void MainFrame::CreateFrameWindows()
// Called after the menus and status bar are created
{
  textWin = new drdeskfw::TextWindow(this, MAIN_TEXTWIN_ID, "",
				   0, 0, 400, 400,
				   wxTE_MULTILINE|wxTE_READONLY);
  *(textWin) << config->ProgramName << " version "
	     << config->VersionString << "\n";
}

void MainFrame::OnClear(wxCommandEvent& WXUNUSED(event))
{
  textWin->Clear();
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// Application type
// --------------------------------------------------------------
drdeskfw::ProgramConfig *WinApp::CreateProgramConfig()
{
  return new drappProgramConfig;
}

drdeskfw::MainFrame *WinApp::CreateMainFrame(drdeskfw::ProgramConfig *cfg)
{
  return new MainFrame(cfg);
}

wxIconBundle WinApp::GetAppIcons()
{
  return drdeskfw::DataReelIcons();
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// Include the application's own source code files here
// --------------------------------------------------------------

// --------------------------------------------------------------

// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
