// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: appicon.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/01/2026
// Date Last Modified: 12/01/2026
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

Program icons made from PNG images compiled into the program.
*/
// ----------------------------------------------------------- //
#include "drdeskfw/appicon.h"

#include <wx/mstream.h>

namespace drdeskfw {

// The DataReel atom, made from icons/datareel_icon.svg
#include "datareel_icon_png.h"

wxIconBundle IconBundleFromPNG(const PNGImage *images, size_t count)
{
  // wxWidgets registers only the BMP handler by default
  if(!wxImage::FindHandler(wxBITMAP_TYPE_PNG)) wxImage::AddHandler(new wxPNGHandler);

  wxIconBundle bundle;
  wxLogNull nolog;
  for(size_t i = 0; i < count; i++) {
    wxMemoryInputStream in(images[i].data, images[i].size);
    wxImage image(in, wxBITMAP_TYPE_PNG);
    if(!image.IsOk()) continue;
    wxIcon icon;
    icon.CopyFromBitmap(wxBitmap(image));
    if(icon.IsOk()) bundle.AddIcon(icon);
  }
  return bundle;
}

wxIconBundle DataReelIcons()
{
  return IconBundleFromPNG(datareel_icon_png, WXSIZEOF(datareel_icon_png));
}

} // namespace drdeskfw
