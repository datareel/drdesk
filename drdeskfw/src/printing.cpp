// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: printing.cpp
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

Grid printing.
*/
// ----------------------------------------------------------- // 
#include "drdeskfw/printing.h"

#include <wx/datetime.h>

namespace drdeskfw {

// --------------------------------------------------------------
// Constants
// --------------------------------------------------------------
const int prLINE_WIDTH = 2; // Space between rows and separator lines

const wxString PaperNames[5] = {
  "Letter", "Legal", "Tabloid", "A3", "A4"
};
const wxString OrientationNames[2] = {
  "Landscape", "Portrait"
};
const wxString FontFamilyNames[6] = {
  "Swiss", "Roman", "Decorative", "Modern", "Script", "Default"
};

static wxFontFamily FontFamily(int font_code)
{
  switch(font_code) {
    case 0: return wxFONTFAMILY_SWISS;
    case 1: return wxFONTFAMILY_ROMAN;
    case 2: return wxFONTFAMILY_DECORATIVE;
    case 3: return wxFONTFAMILY_MODERN;
    case 4: return wxFONTFAMILY_SCRIPT;
    default: return wxFONTFAMILY_DEFAULT;
  }
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// Print settings
// --------------------------------------------------------------
PrintSettings::PrintSettings()
{
  SetDefaults();
}

void PrintSettings::SetDefaults()
{
  // Defaults used by the Encrypted Password Database
  orientation = 0;
  paper_code = 0;
  font_size = 9;
  font_code = 0;
  left_margin = 13;   // .5"
  right_margin = 13;
  top_margin = 25;    // 1" with space for the page header
  bottom_margin = 25; // 1" with space for the page number

  print_grid_lines = true;
  print_grid_labels = true;
  print_row_numbers = false;
  skip_empty_rows = true;
  print_header = true;
  print_time_date = true;
  print_footer = true;
  footer_text.Clear();
  header_font = wxNullFont;
  footer_font = wxNullFont;
  header_color = wxNullColour;
  footer_color = wxNullColour;
  print_columns.clear();

  SetPaperSize();
  SetOrientation();
}

void PrintSettings::SetOrientation()
{
  print_data.SetOrientation(orientation == 0 ? wxLANDSCAPE : wxPORTRAIT);
}

void PrintSettings::SetPaperSize()
// Set the printer paper size.
{
  switch(paper_code) {
    case 1: print_data.SetPaperId(wxPAPER_LEGAL); break;   // 8.5 X 14
    case 2: print_data.SetPaperId(wxPAPER_TABLOID); break; // 11 X 17
    case 3: print_data.SetPaperId(wxPAPER_A3); break;      // 297 X 420 mm
    case 4: print_data.SetPaperId(wxPAPER_A4); break;      // 210 X 297 mm
    default: print_data.SetPaperId(wxPAPER_LETTER); break; // 8.5 X 11
  }
}

bool PrintSettings::PrintColumn(int col) const
{
  if(col < 0) return false;
  if(col >= (int)print_columns.size()) return true;
  return print_columns[col];
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// Grid printout
// --------------------------------------------------------------
GridPrintout::GridPrintout(wxGrid *g, PrintSettings *s,
			   const wxString &title) : wxPrintout(title)
{
  grid = g;
  settings = s;
}

void GridPrintout::SetFonts()
{
  printer_font = wxFont(wxFontInfo(settings->font_size).
			Family(FontFamily(settings->font_code)));
  label_font = printer_font.Bold();
  header_font = settings->header_font.IsOk() ? settings->header_font :
    wxFont(wxFontInfo(10).Family(FontFamily(settings->font_code)).Bold());
  footer_font = settings->footer_font.IsOk() ? settings->footer_font :
    wxFont(wxFontInfo(10).Family(FontFamily(settings->font_code)));
}

void GridPrintout::SetupDC(wxDC *dc)
// Map the page so one logical unit is one screen pixel. Text and
// column widths then print at the size they have on the screen.
{
  MapScreenSizeToPage();
  int ppiX, ppiY;
  GetPPIScreen(&ppiX, &ppiY);
  if(ppiX <= 0) ppiX = 96;
  if(ppiY <= 0) ppiY = 96;
  wxRect paper = GetLogicalPageRect();
  wxCoord left = (wxCoord)(settings->left_margin * ppiX / 25.4);
  wxCoord right = (wxCoord)(settings->right_margin * ppiX / 25.4);
  wxCoord top = (wxCoord)(settings->top_margin * ppiY / 25.4);
  wxCoord bottom = (wxCoord)(settings->bottom_margin * ppiY / 25.4);
  page_rect = wxRect(paper.x + left, paper.y + top,
		     paper.width - left - right, paper.height - top - bottom);
  dc->SetBackgroundMode(wxBRUSHSTYLE_TRANSPARENT);
}

void GridPrintout::BuildRowList()
{
  rows.clear();
  cols.clear();
  int nrows = grid->GetNumberRows();
  int ncols = grid->GetNumberCols();
  for(int col = 0; col < ncols; col++) {
    if(settings->PrintColumn(col)) cols.push_back(col);
  }
  for(int row = 0; row < nrows; row++) {
    if(settings->skip_empty_rows) {
      bool empty = true;
      for(size_t i = 0; i < cols.size(); i++) {
	if(!GetCellText(row, cols[i]).IsEmpty()) {
	  empty = false;
	  break;
	}
      }
      if(empty) continue;
    }
    rows.push_back(row);
  }
}

void GridPrintout::LayoutColumns(wxDC *dc)
// Use the on screen column widths, scaled down if the columns are
// wider than the page.
{
  widths.clear();
  wxCoord total = 0;
  for(size_t i = 0; i < cols.size(); i++) {
    wxCoord w = grid->GetColSize(cols[i]);
    if(i == 0 && settings->print_row_numbers) {
      wxCoord tw, th;
      dc->SetFont(printer_font);
      dc->GetTextExtent(wxString::Format("(%d) ", (int)rows.size()), &tw, &th);
      w += tw;
    }
    widths.push_back(w);
    total += w;
  }
  if(total > page_rect.width && total > 0) {
    double scale = (double)page_rect.width / total;
    for(size_t i = 0; i < widths.size(); i++) {
      widths[i] = (wxCoord)(widths[i] * scale);
    }
  }
}

void GridPrintout::OnPreparePrinting()
// Called once before printing or previewing. Works out the lines per
// page and the number of pages for the page size of the printer.
{
  SetFonts();
  BuildRowList();

  wxDC *dc = GetDC();
  if(!dc) return;
  SetupDC(dc);

  wxCoord w, h;
  dc->SetFont(printer_font);
  dc->GetTextExtent("Printer Font", &w, &h);
  line_height = h + (prLINE_WIDTH * 3);
  dc->SetFont(label_font);
  dc->GetTextExtent("Item Bar Font", &w, &h);
  label_height = settings->print_grid_labels ? h + prLINE_WIDTH * 2 : 0;
  dc->SetFont(header_font);
  dc->GetTextExtent("Header Font", &w, &h);
  header_height = settings->print_header ? h + prLINE_WIDTH * 4 : 0;
  dc->SetFont(footer_font);
  dc->GetTextExtent("Page 1 of 1", &w, &h);
  footer_height = settings->print_footer ? h + prLINE_WIDTH * 4 : 0;

  LayoutColumns(dc);

  wxCoord area = page_rect.height - header_height - label_height -
    footer_height;
  lines_per_page = (line_height > 0) ? (int)(area / line_height) : 1;
  if(lines_per_page < 1) lines_per_page = 1;
  last_page = ((int)rows.size() + lines_per_page - 1) / lines_per_page;
  if(last_page < 1) last_page = 1;
}

bool GridPrintout::HasPage(int page)
{
  return page >= 1 && page <= last_page;
}

void GridPrintout::GetPageInfo(int *minPage, int *maxPage,
			       int *selPageFrom, int *selPageTo)
{
  *minPage = 1;
  *maxPage = last_page;
  *selPageFrom = 1;
  *selPageTo = last_page;
}

wxString GridPrintout::GetCellText(int row, int col)
{
  return grid->GetCellValue(row, col);
}

void GridPrintout::PrintCell(wxDC *dc, const wxString &s, wxCoord x,
			     wxCoord y, wxCoord width)
// Draw text clipped to its column
{
  if(s.IsEmpty() || width <= prLINE_WIDTH) return;
  wxDCClipper clip(*dc, wxRect(x, y, width - prLINE_WIDTH, line_height));
  dc->DrawText(s, x, y);
}

bool GridPrintout::OnPrintPage(int page)
// Called by the framework when a page should be printed.
// Returning false cancels the print job.
{
  wxDC *dc = GetDC();
  if(!dc) return false;
  SetupDC(dc);

  if(settings->print_header) WritePageHeader(dc);

  wxCoord x0 = page_rect.x;
  wxCoord y = page_rect.y + header_height;
  wxCoord right = x0;
  for(size_t i = 0; i < widths.size(); i++) right += widths[i];
  if(right > page_rect.GetRight()) right = page_rect.GetRight();

  wxPen line_pen(grid->GetGridLineColour(), 1);

  // Column labels
  if(settings->print_grid_labels) {
    dc->SetFont(label_font);
    dc->SetTextForeground(grid->GetLabelTextColour());
    wxCoord x = x0;
    for(size_t i = 0; i < cols.size(); i++) {
      PrintCell(dc, grid->GetColLabelValue(cols[i]), x, y, widths[i]);
      x += widths[i];
    }
    y += label_height - prLINE_WIDTH;
    dc->SetPen(line_pen);
    dc->DrawLine(x0, y, right, y);
    y += prLINE_WIDTH;
  }

  // Rows for this page
  dc->SetFont(printer_font);
  int first = (page - 1) * lines_per_page;
  int last = first + lines_per_page;
  if(last > (int)rows.size()) last = (int)rows.size();
  for(int n = first; n < last; n++) {
    int row = rows[n];
    wxCoord x = x0;
    y += prLINE_WIDTH;
    for(size_t i = 0; i < cols.size(); i++) {
      wxString text = GetCellText(row, cols[i]);
      if(i == 0 && settings->print_row_numbers) {
	text = wxString::Format("(%d) ", n + 1) + text;
      }
      // The cell text color, so web links keep their link color
      dc->SetTextForeground(grid->GetCellTextColour(row, cols[i]));
      PrintCell(dc, text, x, y, widths[i]);
      x += widths[i];
    }
    y += line_height - prLINE_WIDTH;
    if(settings->print_grid_lines) {
      dc->SetPen(line_pen);
      dc->DrawLine(x0, y, right, y);
    }
  }

  if(settings->print_footer) WritePageNumber(dc, page);
  return true;
}

void GridPrintout::WritePageHeader(wxDC *dc)
// Writes the document name and date on top of the page
{
  dc->SetFont(header_font);
  dc->SetTextForeground(settings->header_color.IsOk() ?
			settings->header_color : *wxBLACK);
  wxString doc_name = settings->document_name;
  if(doc_name.IsEmpty()) doc_name = GetTitle();
  wxCoord y = page_rect.y;
  wxCoord w, h;
  if(settings->print_time_date) {
    // Document name left justified, date right justified
    wxString doc_date = wxDateTime::Now().Format("%x %X");
    dc->DrawText(doc_name, page_rect.x, y);
    dc->GetTextExtent(doc_date, &w, &h);
    dc->DrawText(doc_date, page_rect.GetRight() - w, y);
  }
  else { // Center the document's name
    dc->GetTextExtent(doc_name, &w, &h);
    dc->DrawText(doc_name, page_rect.x + (page_rect.width - w) / 2, y);
  }
}

void GridPrintout::WritePageNumber(wxDC *dc, int pagenum)
// Writes the page number on the bottom of the page
{
  dc->SetFont(footer_font);
  dc->SetTextForeground(settings->footer_color.IsOk() ?
			settings->footer_color : *wxBLACK);
  wxString sbuf;
  if(settings->footer_text.IsEmpty()) {
    sbuf.Printf("Page %d of %d", pagenum, last_page);
  }
  else {
    // $ln is replaced before $n, which it contains
    sbuf = settings->footer_text;
    sbuf.Replace("$ln", wxString::Format("%d", last_page));
    sbuf.Replace("$LN", wxString::Format("%d", last_page));
    sbuf.Replace("$n", wxString::Format("%d", pagenum));
    sbuf.Replace("$N", wxString::Format("%d", pagenum));
  }
  wxCoord w, h;
  dc->GetTextExtent(sbuf, &w, &h);
  dc->DrawText(sbuf, page_rect.x + (page_rect.width - w) / 2,
	       page_rect.GetBottom() - h);
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// Standalone functions
// --------------------------------------------------------------
bool PrintGrid(wxWindow *parent, wxGrid *grid, PrintSettings &settings,
	       const wxString &title, bool prompt)
{
  settings.SetPaperSize();
  settings.SetOrientation();
  wxPrintDialogData print_dialog_data(settings.print_data);
  wxPrinter printer(&print_dialog_data);
  GridPrintout printout(grid, &settings, title);
  if(!printer.Print(parent, &printout, prompt)) {
    if(wxPrinter::GetLastError() == wxPRINTER_ERROR) {
      wxMessageBox("There was a problem printing.\n"
		   "Check that your printer is set up correctly.",
		   "Printing", wxOK|wxICON_EXCLAMATION, parent);
    }
    return false;
  }
  settings.print_data = printer.GetPrintDialogData().GetPrintData();
  return true;
}

bool PreviewGrid(wxWindow *parent, wxGrid *grid, PrintSettings &settings,
		 const wxString &title)
{
  settings.SetPaperSize();
  settings.SetOrientation();
  wxPrintDialogData print_dialog_data(settings.print_data);
  wxPrintPreview *preview =
    new wxPrintPreview(new GridPrintout(grid, &settings, title),
		       new GridPrintout(grid, &settings, title),
		       &print_dialog_data);
  if(!preview->IsOk()) {
    delete preview;
    wxMessageBox("There was a problem previewing.\n"
		 "Check that your printer is set up correctly.",
		 "Print Preview", wxOK|wxICON_EXCLAMATION, parent);
    return false;
  }
  wxString frame_title("Print Preview - ");
  frame_title += title;
  wxPreviewFrame *frame = new wxPreviewFrame(preview, parent, frame_title,
					     wxPoint(100, 100),
					     wxSize(800, 650));
  frame->Centre(wxBOTH);
  frame->Initialize();
  frame->Show();
  return true;
}

bool PrinterSetup(wxWindow *parent, PrintSettings &settings)
{
  settings.SetPaperSize();
  settings.SetOrientation();
  // wxWidgets 3 has no separate printer setup dialog, so the print
  // dialog is shown and its choices are kept without printing.
  wxPrintDialogData print_dialog_data(settings.print_data);
  wxPrintDialog dialog(parent, &print_dialog_data);
  if(dialog.ShowModal() != wxID_OK) return false;
  settings.print_data = dialog.GetPrintDialogData().GetPrintData();
  settings.orientation =
    (settings.print_data.GetOrientation() == wxLANDSCAPE) ? 0 : 1;
  return true;
}

} // namespace drdeskfw
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
