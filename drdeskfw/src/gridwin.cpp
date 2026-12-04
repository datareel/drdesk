// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: gridwin.cpp
// Compiler Used: MSVC, GCC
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

Grid window with color, font, and label settings.
*/
// ----------------------------------------------------------- // 
#include "drdeskfw/gridwin.h"
#include "drdeskfw/launch.h"

namespace drdeskfw {

GridStyle::GridStyle()
{
  // Defaults used by the Encrypted Password Database grid
  background.Set(255, 255, 255);
  text.Set(0, 0, 0);
  grid_lines.Set(0, 0, 0);
  skip_lines.Set(254, 255, 206);
  hyperlink.Set(0, 0, 255);
  view_skip_lines = true;
  view_grid_lines = true;
  view_row_labels = true;
  view_col_labels = true;
  cell_overflow = true;
}

GridWindow::GridWindow(wxWindow *parent, wxWindowID id,
		       const wxPoint &pos, const wxSize &size) :
  wxGrid(parent, id, pos, size)
{

}

void GridWindow::SetStyle(const GridStyle &s)
{
  style = s;
  ApplyStyle();
}

void GridWindow::ApplyStyle()
{
  BeginBatch();

  if(style.text_font.IsOk()) SetDefaultCellFont(style.text_font);
  if(style.text.IsOk()) SetDefaultCellTextColour(style.text);
  if(style.background.IsOk()) SetDefaultCellBackgroundColour(style.background);
  if(style.label_font.IsOk()) SetLabelFont(style.label_font);
  if(style.label_background.IsOk()) SetLabelBackgroundColour(style.label_background);
  if(style.label_text.IsOk()) SetLabelTextColour(style.label_text);
  if(style.grid_lines.IsOk()) SetGridLineColour(style.grid_lines);
  EnableGridLines(style.view_grid_lines);
  SetDefaultCellOverflow(style.cell_overflow);
  SetRowLabelSize(style.view_row_labels ? WXGRID_DEFAULT_ROW_LABEL_WIDTH : 0);
  SetColLabelSize(style.view_col_labels ? WXGRID_DEFAULT_COL_LABEL_HEIGHT : 0);

  // Every other row, starting with row 0, uses the skip line color
  int rows = GetNumberRows();
  for(int row = 0; row < rows; row++) {
    if(style.view_skip_lines && style.skip_lines.IsOk() && (row % 2) == 0) {
      wxGridCellAttr *attr = new wxGridCellAttr;
      attr->SetBackgroundColour(style.skip_lines);
      SetRowAttr(row, attr);
    }
    else {
      SetRowAttr(row, nullptr);
    }
  }

  // Web link cells use the link color and font
  int cols = GetNumberCols();
  for(int row = 0; row < rows; row++) {
    for(int col = 0; col < cols; col++) {
      if(IsHyperlinkCell(row, col)) {
	if(style.hyperlink.IsOk()) SetCellTextColour(row, col, style.hyperlink);
	if(style.hyperlink_font.IsOk()) SetCellFont(row, col, style.hyperlink_font);
      }
      else {
	SetCellTextColour(row, col, wxNullColour);
	SetCellFont(row, col, wxNullFont);
      }
    }
  }

  EndBatch();
  ForceRefresh();
}

void GridWindow::ShowRowLabels(bool show)
{
  style.view_row_labels = show;
  ApplyStyle();
}

void GridWindow::ShowColLabels(bool show)
{
  style.view_col_labels = show;
  ApplyStyle();
}

void GridWindow::ShowGridLines(bool show)
{
  style.view_grid_lines = show;
  ApplyStyle();
}

void GridWindow::ShowSkipLines(bool show)
{
  style.view_skip_lines = show;
  ApplyStyle();
}

void GridWindow::SetCellOverflow(bool overflow)
{
  style.cell_overflow = overflow;
  ApplyStyle();
}

void GridWindow::AutoSizeAll()
{
  BeginBatch();
  AutoSizeColumns(false);
  EndBatch();
  ForceRefresh();
}

void GridWindow::LoadTable(const wxArrayString &labels,
			   const std::vector<wxArrayString> &rows)
{
  BeginBatch();
  if(GetNumberRows() > 0) DeleteRows(0, GetNumberRows());
  if(GetNumberCols() > 0) DeleteCols(0, GetNumberCols());
  if(GetTable() == nullptr) {
    CreateGrid((int)rows.size(), (int)labels.size());
  }
  else {
    AppendCols((int)labels.size());
    AppendRows((int)rows.size());
  }
  for(size_t col = 0; col < labels.size(); col++) {
    SetColLabelValue((int)col, labels[col]);
  }
  for(size_t row = 0; row < rows.size(); row++) {
    for(size_t col = 0; col < rows[row].size() && col < labels.size(); col++) {
      SetCellValue((int)row, (int)col, rows[row][col]);
    }
  }
  EndBatch();
  ApplyStyle();
}

bool GridWindow::IsHyperlinkCell(int row, int col) const
{
  return IsHyperlink(GetCellValue(row, col));
}

bool GridWindow::IsEmptyRow(int row) const
{
  int cols = GetNumberCols();
  for(int col = 0; col < cols; col++) {
    if(!GetCellValue(row, col).IsEmpty()) return false;
  }
  return true;
}

} // namespace drdeskfw
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
