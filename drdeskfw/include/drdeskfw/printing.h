// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: printing.h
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

Grid printing: print settings, a printout that prints a wxGrid as a
table with a page header and page numbers, and functions for printing,
print preview, and printer setup. Based on the MSW printing code in the
Encrypted Password Database GUI (mswprint.cpp), rewritten to print any
grid and to use the wxWidgets 3 page mapping functions on every
platform.
*/
// ----------------------------------------------------------- // 
#ifndef __DRDESKFW_PRINTING_HPP__
#define __DRDESKFW_PRINTING_HPP__

#include "drdeskfw/wx_incs.h"
#include <wx/grid.h>
#include <wx/print.h>
#include <wx/printdlg.h>

#include <vector>

namespace drdeskfw {

// --------------------------------------------------------------
// Print settings
// --------------------------------------------------------------
struct PrintSettings
{
  PrintSettings();

  void SetDefaults();
  void SetPaperSize();   // Copy paper_code to print_data
  void SetOrientation(); // Copy orientation to print_data

  // True if the column is printed. Columns past the end of
  // print_columns are printed.
  bool PrintColumn(int col) const;

  // Printer, paper, and orientation, kept during the session
  wxPrintData print_data;

  int orientation; // 0 = Landscape, 1 = Portrait
  int paper_code;  // 0 = Letter, 1 = Legal, 2 = Tabloid, 3 = A3, 4 = A4
  int font_size;   // Point size of the cell text
  int font_code;   // Font family: 0 = Swiss, 1 = Roman, 2 = Decorative,
                   // 3 = Modern, 4 = Script, 5 = Default
  int left_margin;   // Margins in millimetres
  int right_margin;
  int top_margin;
  int bottom_margin;

  bool print_grid_lines;  // Lines between the rows
  bool print_grid_labels; // The column labels at the top of each page
  bool print_row_numbers; // "(n) " in front of the first column
  bool skip_empty_rows;   // Leave out rows with no text

  bool print_header;      // Document name (and date) at the top
  bool print_time_date;   // Date and time on the right of the header
  bool print_footer;      // Page number at the bottom
  wxString document_name; // Header text
  wxString footer_text;   // Custom footer: $n is the page number and
                          // $ln the last page. Empty prints "Page n of N".
  wxFont header_font;     // Invalid fonts and colors use the defaults
  wxFont footer_font;
  wxColour header_color;
  wxColour footer_color;

  std::vector<bool> print_columns; // Columns to print, empty for all
};

// Paper and orientation names in paper_code and orientation order
extern const wxString PaperNames[5];
extern const wxString OrientationNames[2];
extern const wxString FontFamilyNames[6];

// --------------------------------------------------------------
// Grid printout
// --------------------------------------------------------------
class GridPrintout : public wxPrintout
{
public:
  GridPrintout(wxGrid *grid, PrintSettings *settings,
	       const wxString &title = "Printout");

public: // Override virtual functions in base class 
  void OnPreparePrinting() override;
  bool OnPrintPage(int page) override;
  bool HasPage(int page) override;
  void GetPageInfo(int *minPage, int *maxPage, int *selPageFrom,
		   int *selPageTo) override;

public:
  int NumPages() const { return last_page; }
  int LinesPerPage() const { return lines_per_page; }

protected: // Virtual hooks
  // Text printed for a cell. The default is the grid cell value.
  virtual wxString GetCellText(int row, int col);

private: // Internal processing functions
  void SetupDC(wxDC *dc);
  void SetFonts();
  void BuildRowList();
  void LayoutColumns(wxDC *dc);
  void WritePageHeader(wxDC *dc);
  void WritePageNumber(wxDC *dc, int pagenum);
  void PrintCell(wxDC *dc, const wxString &s, wxCoord x, wxCoord y,
		 wxCoord width);

private:
  wxGrid *grid;
  PrintSettings *settings;

  wxFont printer_font; // Cell text
  wxFont label_font;   // Column labels
  wxFont header_font;
  wxFont footer_font;

  std::vector<int> rows;      // Grid rows to print
  std::vector<int> cols;      // Grid columns to print
  std::vector<wxCoord> widths; // Printed column widths

  wxRect page_rect;        // Page area inside the margins, logical units
  wxCoord line_height = 0; // Height of one printed row
  wxCoord label_height = 0;
  wxCoord header_height = 0;
  wxCoord footer_height = 0;
  int lines_per_page = 1;
  int last_page = 1;
};

// --------------------------------------------------------------
// Standalone functions
// --------------------------------------------------------------
// Print a grid, showing the print dialog first if prompt is true.
// Returns false if printing failed or was canceled.
bool PrintGrid(wxWindow *parent, wxGrid *grid, PrintSettings &settings,
	       const wxString &title, bool prompt = true);

// Show a print preview frame for a grid
bool PreviewGrid(wxWindow *parent, wxGrid *grid, PrintSettings &settings,
		 const wxString &title);

// Show the printer setup dialog and keep the choices in settings
bool PrinterSetup(wxWindow *parent, PrintSettings &settings);

} // namespace drdeskfw

#endif // __DRDESKFW_PRINTING_HPP__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
