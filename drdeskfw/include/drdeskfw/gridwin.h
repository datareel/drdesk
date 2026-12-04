// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: gridwin.h
// Compiler Used: MSVC, GCC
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

Grid window with the display settings of the Encrypted Password
Database grid (CryptDBGrid): colors, fonts, alternate row ("skip
line") colors, grid lines, row and column labels, cell overflow and
web link cells. GridStyle holds the settings; GridWindow applies them.
*/
// ----------------------------------------------------------- // 
#ifndef __DRDESKFW_GRIDWIN_HPP__
#define __DRDESKFW_GRIDWIN_HPP__

#include "drdeskfw/wx_incs.h"
#include <wx/grid.h>

#include <vector>

namespace drdeskfw {

// Display settings for a GridWindow. An invalid color or font
// (wxNullColour, wxNullFont) keeps the wxGrid default.
struct GridStyle
{
  GridStyle();

  wxColour background;       // Cell background
  wxColour text;             // Cell text
  wxColour label_background; // Row and column label background
  wxColour label_text;       // Row and column label text
  wxColour grid_lines;       // Grid line color
  wxColour skip_lines;       // Background of every other row
  wxColour hyperlink;        // Text of cells holding web links
  wxFont text_font;
  wxFont label_font;
  wxFont hyperlink_font;

  bool view_skip_lines;  // Color every other row with skip_lines
  bool view_grid_lines;
  bool view_row_labels;
  bool view_col_labels;
  bool cell_overflow;    // Let long text overflow into empty cells
};

class GridWindow : public wxGrid
{
public:
  GridWindow(wxWindow *parent, wxWindowID id = wxID_ANY,
	     const wxPoint &pos = wxDefaultPosition,
	     const wxSize &size = wxDefaultSize);

public:
  GridStyle &Style() { return style; }
  const GridStyle &Style() const { return style; }

  // Replace the settings and apply them
  void SetStyle(const GridStyle &s);

  // Apply the current settings to every row and cell. Call again after
  // rows are added or cell values change so the alternate row colors
  // and the link cells are updated.
  void ApplyStyle();

  // Change one setting and apply it
  void ShowRowLabels(bool show);
  void ShowColLabels(bool show);
  void ShowGridLines(bool show);
  void ShowSkipLines(bool show);
  void SetCellOverflow(bool overflow);

  // Size every column to its contents
  void AutoSizeAll();

  // Replace the grid contents: labels become the column labels and
  // each row of values one grid row.
  void LoadTable(const wxArrayString &labels,
		 const std::vector<wxArrayString> &rows);

  // True if the cell is shown and handled as a web link. The default
  // is an http:// or https:// value.
  virtual bool IsHyperlinkCell(int row, int col) const;

  // True if every cell in the row is empty
  bool IsEmptyRow(int row) const;

private:
  GridStyle style;
};

} // namespace drdeskfw

#endif // __DRDESKFW_GRIDWIN_HPP__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
