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

wxWidgets 3.X application framework: the multi-threaded echo server sample.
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
  logFile = default_logFile = "drskelapp.log";

#if defined (__UNIX__)
  cfgFile = default_cfgFile = ".drskelapp";
#else
  cfgFile = default_cfgFile = "drskelapp.ini";
#endif

  envSetting = "DRSKELAPP";
  ProgramName = "DRSKELAPP";
  VersionNumber = 4200.101;
  VersionString = "4200.101";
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
// Include source code files 
// --------------------------------------------------------------
#include "m_frame.cpp"  
// --------------------------------------------------------------

// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
