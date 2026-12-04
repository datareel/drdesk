// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: p_config.h
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 10/26/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// ---------- Include file description and details ----------- //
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

Program configuration class. The configurable parameters every
application shares are kept here. An application derives its own
class to set its name, version, file names and frame size in the
constructor and to add any extra parameters it needs.
*/
// ----------------------------------------------------------- //
#ifndef __DRDESKFW_P_CONFIG_HPP__
#define __DRDESKFW_P_CONFIG_HPP__

#include "drdeskfw/wx_incs.h"

namespace drdeskfw {

class ProgramConfig
{
public:
  ProgramConfig();
  virtual ~ProgramConfig() { }

public:
  // Set the working directory and locate the configuration file,
  // using the file named in the envSetting environment variable or
  // the default file in the current directory. Called by App::OnInit()
  // before the main frame is created.
  virtual void Init(int argc, char *argv[]);

public:
  // Frame, logging, and timer variables
  int RememberFrameSize; // True to allow the program to save frame sizes
  int EnableLogging;     // True to enable log functions
  int EnableTimer;       // True to start timer automatically

  // Program name and version information
  wxString ProgramName;   // Program's name
  wxString VersionString; // Program's version number string
  double VersionNumber;   // Programs' version number

  // Program directory path and file name information
  wxString workDir;         // Program's working directory
  wxString cfgFile;         // Program's current configuraion file
  wxString default_cfgFile; // Program's default configuraion file
  wxString logFile;         // Program's current log file
  wxString default_logFile; // Program's default log file
  wxString envSetting;      // Environmental variable

  // Config values used to adjust frame sizes
  int MainFrameHeight;
  int MainFrameWidth;

  // Default frame sizes
  int default_MainFrameHeight;
  int default_MainFrameWidth;
};

} // namespace drdeskfw

#endif  // __DRDESKFW_P_CONFIG_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
