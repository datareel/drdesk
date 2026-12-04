// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: p_config.cpp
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

Program configuration class. All configurable program parameters
shared by the applications are contained in this class.
*/
// ----------------------------------------------------------- //
#include "drdeskfw/p_config.h"

namespace drdeskfw {

ProgramConfig::ProgramConfig()
{
  RememberFrameSize = 0;
  EnableLogging = 0;
  EnableTimer = 0;
  MainFrameWidth = default_MainFrameWidth = 550;
  MainFrameHeight = default_MainFrameHeight = 400;
  VersionNumber = 0;
}

void ProgramConfig::Init(int WXUNUSED(argc), char *WXUNUSED(argv)[])
// Initialize the program using config file or default values
{
  workDir = ::wxGetCwd();

  // Look for CfgFile named in environment
  wxString CurrentCfgFile;
  if(!wxGetEnv(envSetting, &CurrentCfgFile)) {
    cfgFile = ::wxGetCwd();
#if defined (__WIN32__)
    cfgFile += "\\";
#elif defined (__UNIX__)
    cfgFile += "/";
#else
#error "You must define the file system: __WIN32__ or __UNIX__"
#endif
    cfgFile += default_cfgFile;
  }
  else {
    cfgFile = CurrentCfgFile;
  }
}

} // namespace drdeskfw
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
