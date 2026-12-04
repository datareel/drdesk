// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Header File Name: drapp.h 
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team 
// File Creation Date: 10/26/2026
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

New application template built on the drdeskfw framework library.
Copy this directory to start a new application. See README.md.
*/
// ----------------------------------------------------------- // 
#ifndef __WX_APP_FRAMEWORK_HPP__
#define __WX_APP_FRAMEWORK_HPP__

// --------------------------------------------------------------
// Include files
// --------------------------------------------------------------
#include "drdeskfw/drdeskfw.h"
// --------------------------------------------------------------

// --------------------------------------------------------------
// Window IDs
// --------------------------------------------------------------
#define MAIN_FRAME_ID   1024
#define MAIN_TEXTWIN_ID 1025
// --------------------------------------------------------------

// --------------------------------------------------------------
// Identification for the controls and the menu commands. File > Exit
// and Help > About come from drdeskfw::MainFrame, so application IDs
// start at drdeskfw::ID_USER_FIRST.
// --------------------------------------------------------------
enum {
  // View menu items
  DRAPP_VIEW_CLEAR = drdeskfw::ID_USER_FIRST // Clear the text window
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Program's configurable parameters
// --------------------------------------------------------------
class drappProgramConfig : public drdeskfw::ProgramConfig
{
public:
  drappProgramConfig();

  // Add the application's own configurable parameters here
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Main frame
// --------------------------------------------------------------
class MainFrame : public drdeskfw::MainFrame
{
public:
  MainFrame(drdeskfw::ProgramConfig *cfg, wxWindowID id = MAIN_FRAME_ID);

public:
  // View menu functions event handlers
  void OnClear(wxCommandEvent& event);

protected: // drdeskfw::MainFrame hooks
  void AddMenus(wxMenuBar *menuBar) override;
  void CreateFrameWindows() override;

public: // Text, canvas, and panel objects
  drdeskfw::TextWindow *textWin;

private:
    // Any class wishing to process wxWidgets events must use this macro
    DECLARE_EVENT_TABLE()
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Application type
// --------------------------------------------------------------
class WinApp : public drdeskfw::App
{
protected:
  drdeskfw::ProgramConfig *CreateProgramConfig() override;
  drdeskfw::MainFrame *CreateMainFrame(drdeskfw::ProgramConfig *cfg) override;
  wxIconBundle GetAppIcons() override;
};
// --------------------------------------------------------------

#endif // __WX_APP_FRAMEWORK__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
