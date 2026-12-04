// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Header File Name: m_split.h 
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 11/02/2005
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

Main frame splitter window
*/
// ----------------------------------------------------------- // 
#ifndef __M_SPLIT_HPP__
#define __M_SPLIT_HPP__

class drappSplitterWindow : public wxSplitterWindow
{
public:
  drappSplitterWindow(wxFrame* parent, wxWindowID id,
			const wxPoint& point = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style=wxSP_3D,
			const wxString& name = "splitterWindow")
    : wxSplitterWindow(parent, id, point, size, style, name) {
		        splitter_main_frame = parent;
  }
  
public:
  bool OnSashPositionChange(int newSashPosition) override;
  
private:
  wxFrame *splitter_main_frame;
};

#endif // __M_SPLIT_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
