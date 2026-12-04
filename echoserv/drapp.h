// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Header File Name: drapp.h 
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team 
// File Creation Date: 09/20/1999
// Date Last Modified: 12/03/2026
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

wxWidgets 3.X application framework: the multi-threaded echo server sample.
*/
// ----------------------------------------------------------- // 
#ifndef __WX_APP_FRAMEWORK_HPP__
#define __WX_APP_FRAMEWORK_HPP__

// --------------------------------------------------------------
// Include files
// --------------------------------------------------------------
#include "drdeskfw/drdeskfw.h"
#include "m_thread.h"
// --------------------------------------------------------------

// --------------------------------------------------------------
// Window IDs
// --------------------------------------------------------------
#define MAIN_FRAME_ID 32024
#define MAIN_TEXTWIN_ID 32025
// --------------------------------------------------------------

// --------------------------------------------------------------
// Program's configurable parameters
// --------------------------------------------------------------
class drappProgramConfig : public drdeskfw::ProgramConfig
{
public:
  drappProgramConfig();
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

#include "m_frame.h"  // Main frame

#endif // __WX_APP_FRAMEWORK__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
