// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: appicon.h
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/01/2026
// Date Last Modified: 12/01/2026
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

Program icons. A window icon is an icon bundle made from PNG images
of several sizes compiled into the program, so the title bar, the
task bar, the dock and Alt+Tab each get a sharp image. The DataReel
atom is the framework's default program icon. The Windows .exe icon
in Explorer still comes from the program's .rc file.
*/
// ----------------------------------------------------------- //
#ifndef __DRDESKFW_APPICON_HPP__
#define __DRDESKFW_APPICON_HPP__

#include "drdeskfw/wx_incs.h"

#include <cstddef>

namespace drdeskfw {

// One PNG file compiled into the program
struct PNGImage {
  const unsigned char *data;
  size_t size;
};

// Makes an icon bundle from PNG images. Images that do not decode are
// left out.
wxIconBundle IconBundleFromPNG(const PNGImage *images, size_t count);

// The DataReel atom icon, 16 to 128 pixels
wxIconBundle DataReelIcons();

} // namespace drdeskfw

#endif // __DRDESKFW_APPICON_HPP__
