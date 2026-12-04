// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: drapp.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team 
// File Creation Date: 09/20/1999
// Date Last Modified: 12/03/2026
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

wxWidgets 3.X application framework: the TCP/HTTP protocol spy sample.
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

// --------------------------------------------------------------
// Internal global variable initialzation
// --------------------------------------------------------------
MainFrame *frame = nullptr;
drappProgramConfig *progcfg = nullptr;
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
  RememberProgramSettings = 0;  // True to retain the application parameters 

  // NOTE: The RememberProgramSettings must be true in order for the
  // RememberFrameSize function to work. This RememberFrameSize
  // variable is used to disable this feature incase this fucntionallity
  // becomes erratic.
  RememberFrameSize = 0;  // True to retain frame sizes 
  ViewStatusWindow = 1;   // True if displaying the status windows
  ViewRowLabels = 0;      // True if displaying row labels
  ViewColLabels = 1;      // True if displaying column labels
  ViewToolBar = 1;        // True if displaying the toolbar
  ToolBarOrientation = 1; // Toolbar orientation, 1 = horizontal 
  MainFrameWidth = 800;
  MainFrameHeight = 600;
  MainFrameXPosition = 100;
  MainFrameYPosition = 100;
  splitter_position = 255;
  EnableLogging = 0;
  EnableTimer = 0;
  
  logFile = default_logFile = "protospy.log";

#if defined (__UNIX__)
  cfgFile = default_cfgFile = ".protospy";
#else
  cfgFile = default_cfgFile = "protospy.ini";
#endif

  envSetting = "PROTOSPY";
  ProgramName = "TCP Protocol Spy";
  VersionNumber = 4000.101;
  VersionString = "4000.101";

  port_number = default_port_number;
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// Application type
// --------------------------------------------------------------
drdeskfw::ProgramConfig *WinApp::CreateProgramConfig()
{
  progcfg = new drappProgramConfig;
  return progcfg;
}

drdeskfw::MainFrame *WinApp::CreateMainFrame(drdeskfw::ProgramConfig *cfg)
{
  frame = new MainFrame(cfg);
  return frame;
}

wxIconBundle WinApp::GetAppIcons()
{
  return drdeskfw::DataReelIcons();
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// Include source code files 
// --------------------------------------------------------------
#include "cengine.cpp"
#include "m_frame.cpp"  
#include "m_split.cpp"
// --------------------------------------------------------------

// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
