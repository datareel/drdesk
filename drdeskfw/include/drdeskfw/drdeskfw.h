// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: drdeskfw.h
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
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

drdeskfw, the DataReel wxWidgets application framework library. This
header includes all of the library's classes:

drdeskfw::ProgramConfig - program configuration (p_config.h)
drdeskfw::App           - application class (winapp.h)
drdeskfw::MainFrame     - main frame with File and Help menus (m_frame.h)
drdeskfw::TextWindow    - text window (textwin.h)
drdeskfw::PostText()    - thread safe text output (posttext.h)
drdeskfw::MDIFrame      - MDI main frame with grid View and Print menus
                        (mdiframe.h)
drdeskfw::DocFrame      - MDI document window with a grid (docframe.h)
drdeskfw::GridWindow    - grid with colors, fonts and skip lines (gridwin.h)
drdeskfw::GridPrintout  - grid printing and print preview (printing.h)
drdeskfw::PageSetupDialog - page setup for grid printing (pagesetup.h)
drdeskfw::StatusFrame   - status window (statframe.h)
drdeskfw::StatusPanel   - progress panel (statpanel.h)
drdeskfw::LaunchURL()   - open web links and documents (launch.h)
*/
// ----------------------------------------------------------- //
#ifndef __DRDESKFW_HPP__
#define __DRDESKFW_HPP__

#include "drdeskfw/wx_incs.h"
#include "drdeskfw/p_config.h"
#include "drdeskfw/m_frame.h"
#include "drdeskfw/winapp.h"
#include "drdeskfw/textwin.h"
#include "drdeskfw/posttext.h"
#include "drdeskfw/launch.h"
#include "drdeskfw/gridwin.h"
#include "drdeskfw/printing.h"
#include "drdeskfw/pagesetup.h"
#include "drdeskfw/statframe.h"
#include "drdeskfw/statpanel.h"
#include "drdeskfw/docframe.h"
#include "drdeskfw/mdiframe.h"

#endif // __DRDESKFW_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
