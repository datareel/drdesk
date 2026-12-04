// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: drapp.h
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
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

Skeleton application built on the drdeskfw framework library: a main
frame with File and Help menus, a status bar, and a splash screen.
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
  wxIconBundle GetAppIcons() override;
  wxString GetSplashBitmap() override;
};
// --------------------------------------------------------------

#endif // __WX_APP_FRAMEWORK__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
