// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: pagesetup.cpp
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

Page setup dialog for grid printing.
*/
// ----------------------------------------------------------- // 
#include "drdeskfw/pagesetup.h"

#include <wx/spinctrl.h>
#include <wx/fontdlg.h>
#include <wx/colordlg.h>

namespace drdeskfw {

enum { // Page setup dialog IDs
  ID_PAGESETUP_DEFAULT = wxID_HIGHEST + 60,
  ID_PAGESETUP_HEADER_FONT,
  ID_PAGESETUP_HEADER_COLOR,
  ID_PAGESETUP_FOOTER_FONT,
  ID_PAGESETUP_FOOTER_COLOR
};

BEGIN_EVENT_TABLE(PageSetupDialog, wxDialog)
  EVT_BUTTON(wxID_OK, PageSetupDialog::OnOK)
  EVT_BUTTON(ID_PAGESETUP_DEFAULT, PageSetupDialog::OnDefault)
  EVT_BUTTON(ID_PAGESETUP_HEADER_FONT, PageSetupDialog::OnHeaderFont)
  EVT_BUTTON(ID_PAGESETUP_HEADER_COLOR, PageSetupDialog::OnHeaderColor)
  EVT_BUTTON(ID_PAGESETUP_FOOTER_FONT, PageSetupDialog::OnFooterFont)
  EVT_BUTTON(ID_PAGESETUP_FOOTER_COLOR, PageSetupDialog::OnFooterColor)
END_EVENT_TABLE()

static wxSpinCtrl *AddSpin(wxWindow *parent, wxFlexGridSizer *sizer,
			   const wxString &label, int min, int max)
{
  sizer->Add(new wxStaticText(parent, wxID_ANY, label), 0,
	     wxALIGN_CENTER_VERTICAL);
  wxSpinCtrl *spin = new wxSpinCtrl(parent, wxID_ANY, "", wxDefaultPosition,
				    wxDefaultSize, wxSP_ARROW_KEYS, min, max);
  sizer->Add(spin, 0, wxEXPAND);
  return spin;
}

PageSetupDialog::PageSetupDialog(wxWindow *parent, const PrintSettings &s,
				 wxGrid *g, const wxString &title) :
  wxDialog(parent, wxID_ANY, title, wxDefaultPosition, wxDefaultSize,
	   wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER)
{
  settings = s;
  grid = g;

  wxNotebook *notebook = new wxNotebook(this, wxID_ANY);

  // Page tab: paper, orientation, font, and margins
  wxPanel *panel1 = new wxPanel(notebook);
  wxFlexGridSizer *page = new wxFlexGridSizer(2, 5, 10);
  page->AddGrowableCol(1);
  page->Add(new wxStaticText(panel1, wxID_ANY, "Orientation"), 0,
	    wxALIGN_CENTER_VERTICAL);
  orientation_choice = new wxChoice(panel1, wxID_ANY, wxDefaultPosition,
				    wxDefaultSize, 2, OrientationNames);
  page->Add(orientation_choice, 0, wxEXPAND);
  page->Add(new wxStaticText(panel1, wxID_ANY, "Paper"), 0,
	    wxALIGN_CENTER_VERTICAL);
  paper_choice = new wxChoice(panel1, wxID_ANY, wxDefaultPosition,
			      wxDefaultSize, 5, PaperNames);
  page->Add(paper_choice, 0, wxEXPAND);
  page->Add(new wxStaticText(panel1, wxID_ANY, "Font"), 0,
	    wxALIGN_CENTER_VERTICAL);
  font_choice = new wxChoice(panel1, wxID_ANY, wxDefaultPosition,
			     wxDefaultSize, 6, FontFamilyNames);
  page->Add(font_choice, 0, wxEXPAND);
  font_size_spin = AddSpin(panel1, page, "Font size", 4, 36);
  lm_spin = AddSpin(panel1, page, "Left margin (mm)", 0, 100);
  rm_spin = AddSpin(panel1, page, "Right margin (mm)", 0, 100);
  tm_spin = AddSpin(panel1, page, "Top margin (mm)", 0, 100);
  bm_spin = AddSpin(panel1, page, "Bottom margin (mm)", 0, 100);
  wxBoxSizer *s1 = new wxBoxSizer(wxVERTICAL);
  s1->Add(page, 1, wxEXPAND|wxALL, 10);
  panel1->SetSizer(s1);
  notebook->AddPage(panel1, "Page");

  // Grid tab
  wxPanel *panel2 = new wxPanel(notebook);
  wxBoxSizer *s2 = new wxBoxSizer(wxVERTICAL);
  grid_lines_ckbox = new wxCheckBox(panel2, wxID_ANY, "Print grid lines");
  grid_labels_ckbox = new wxCheckBox(panel2, wxID_ANY, "Print column labels");
  row_numbers_ckbox = new wxCheckBox(panel2, wxID_ANY, "Print row numbers");
  skip_empty_ckbox = new wxCheckBox(panel2, wxID_ANY, "Leave out empty rows");
  s2->Add(grid_lines_ckbox, 0, wxALL, 5);
  s2->Add(grid_labels_ckbox, 0, wxALL, 5);
  s2->Add(row_numbers_ckbox, 0, wxALL, 5);
  s2->Add(skip_empty_ckbox, 0, wxALL, 5);
  panel2->SetSizer(s2);
  notebook->AddPage(panel2, "Grid");

  // Header and footer tab
  wxPanel *panel3 = new wxPanel(notebook);
  wxBoxSizer *s3 = new wxBoxSizer(wxVERTICAL);
  print_header_ckbox = new wxCheckBox(panel3, wxID_ANY, "Print page header");
  time_date_ckbox = new wxCheckBox(panel3, wxID_ANY,
				   "Print the time and date in the header");
  doc_name_input = new wxTextCtrl(panel3, wxID_ANY);
  print_footer_ckbox = new wxCheckBox(panel3, wxID_ANY, "Print page number");
  footer_input = new wxTextCtrl(panel3, wxID_ANY);
  footer_input->SetToolTip("Custom footer: $n is the page number and $ln "
			   "the last page. Leave empty for \"Page n of N\".");
  wxBoxSizer *hb = new wxBoxSizer(wxHORIZONTAL);
  hb->Add(new wxButton(panel3, ID_PAGESETUP_HEADER_FONT, "Header Font"), 0,
	  wxRIGHT, 5);
  hb->Add(new wxButton(panel3, ID_PAGESETUP_HEADER_COLOR, "Header Color"));
  wxBoxSizer *fb = new wxBoxSizer(wxHORIZONTAL);
  fb->Add(new wxButton(panel3, ID_PAGESETUP_FOOTER_FONT, "Footer Font"), 0,
	  wxRIGHT, 5);
  fb->Add(new wxButton(panel3, ID_PAGESETUP_FOOTER_COLOR, "Footer Color"));
  s3->Add(print_header_ckbox, 0, wxALL, 5);
  s3->Add(time_date_ckbox, 0, wxALL, 5);
  s3->Add(new wxStaticText(panel3, wxID_ANY, "Document name"), 0,
	  wxLEFT|wxRIGHT|wxTOP, 5);
  s3->Add(doc_name_input, 0, wxEXPAND|wxALL, 5);
  s3->Add(hb, 0, wxALL, 5);
  s3->Add(print_footer_ckbox, 0, wxALL, 5);
  s3->Add(new wxStaticText(panel3, wxID_ANY, "Custom footer"), 0,
	  wxLEFT|wxRIGHT|wxTOP, 5);
  s3->Add(footer_input, 0, wxEXPAND|wxALL, 5);
  s3->Add(fb, 0, wxALL, 5);
  panel3->SetSizer(s3);
  notebook->AddPage(panel3, "Header and Footer");

  // Columns tab: the columns to print
  wxScrolledWindow *panel4 = new wxScrolledWindow(notebook);
  wxBoxSizer *s4 = new wxBoxSizer(wxVERTICAL);
  int ncols = grid ? grid->GetNumberCols() : 0;
  for(int col = 0; col < ncols; col++) {
    wxString label = grid->GetColLabelValue(col);
    if(label.IsEmpty()) label.Printf("Column %d", col + 1);
    wxCheckBox *cb = new wxCheckBox(panel4, wxID_ANY, label);
    include_fields.push_back(cb);
    s4->Add(cb, 0, wxALL, 3);
  }
  if(ncols == 0) {
    s4->Add(new wxStaticText(panel4, wxID_ANY, "No columns"), 0, wxALL, 5);
  }
  panel4->SetSizer(s4);
  panel4->SetScrollRate(0, 10);
  notebook->AddPage(panel4, "Columns");

  // Panel control buttons
  wxBoxSizer *buttons = new wxBoxSizer(wxHORIZONTAL);
  buttons->Add(new wxButton(this, ID_PAGESETUP_DEFAULT, "Defaults"), 0,
	       wxRIGHT, 20);
  buttons->AddStretchSpacer();
  buttons->Add(new wxButton(this, wxID_OK, "OK"), 0, wxRIGHT, 5);
  buttons->Add(new wxButton(this, wxID_CANCEL, "Cancel"));

  wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);
  top->Add(notebook, 1, wxEXPAND|wxALL, 7);
  top->Add(buttons, 0, wxEXPAND|wxLEFT|wxRIGHT|wxBOTTOM, 7);
  SetSizerAndFit(top);

  LoadPanel();
}

void PageSetupDialog::LoadPanel()
{
  orientation_choice->SetSelection(settings.orientation == 0 ? 0 : 1);
  paper_choice->SetSelection((settings.paper_code >= 0 &&
			      settings.paper_code < 5) ? settings.paper_code : 0);
  font_choice->SetSelection((settings.font_code >= 0 &&
			     settings.font_code < 6) ? settings.font_code : 0);
  font_size_spin->SetValue(settings.font_size);
  lm_spin->SetValue(settings.left_margin);
  rm_spin->SetValue(settings.right_margin);
  tm_spin->SetValue(settings.top_margin);
  bm_spin->SetValue(settings.bottom_margin);
  grid_lines_ckbox->SetValue(settings.print_grid_lines);
  grid_labels_ckbox->SetValue(settings.print_grid_labels);
  row_numbers_ckbox->SetValue(settings.print_row_numbers);
  skip_empty_ckbox->SetValue(settings.skip_empty_rows);
  print_header_ckbox->SetValue(settings.print_header);
  time_date_ckbox->SetValue(settings.print_time_date);
  doc_name_input->SetValue(settings.document_name);
  print_footer_ckbox->SetValue(settings.print_footer);
  footer_input->SetValue(settings.footer_text);
  for(size_t col = 0; col < include_fields.size(); col++) {
    include_fields[col]->SetValue(settings.PrintColumn((int)col));
  }
}

void PageSetupDialog::CommitChanges()
{
  settings.orientation = orientation_choice->GetSelection();
  settings.paper_code = paper_choice->GetSelection();
  settings.font_code = font_choice->GetSelection();
  settings.font_size = font_size_spin->GetValue();
  settings.left_margin = lm_spin->GetValue();
  settings.right_margin = rm_spin->GetValue();
  settings.top_margin = tm_spin->GetValue();
  settings.bottom_margin = bm_spin->GetValue();
  settings.print_grid_lines = grid_lines_ckbox->GetValue();
  settings.print_grid_labels = grid_labels_ckbox->GetValue();
  settings.print_row_numbers = row_numbers_ckbox->GetValue();
  settings.skip_empty_rows = skip_empty_ckbox->GetValue();
  settings.print_header = print_header_ckbox->GetValue();
  settings.print_time_date = time_date_ckbox->GetValue();
  settings.document_name = doc_name_input->GetValue();
  settings.print_footer = print_footer_ckbox->GetValue();
  settings.footer_text = footer_input->GetValue();
  if(!include_fields.empty()) {
    settings.print_columns.assign(include_fields.size(), true);
    for(size_t col = 0; col < include_fields.size(); col++) {
      settings.print_columns[col] = include_fields[col]->GetValue();
    }
  }
  settings.SetPaperSize();
  settings.SetOrientation();
}

void PageSetupDialog::OnOK(wxCommandEvent &WXUNUSED(event))
{
  CommitChanges();
  EndModal(wxID_OK);
}

void PageSetupDialog::OnDefault(wxCommandEvent &WXUNUSED(event))
{
  wxString doc_name = settings.document_name;
  settings.SetDefaults();
  settings.document_name = doc_name;
  LoadPanel();
}

void PageSetupDialog::OnHeaderFont(wxCommandEvent &WXUNUSED(event))
{
  wxFont font = wxGetFontFromUser(this, settings.header_font, "Header Font");
  if(font.IsOk()) settings.header_font = font;
}

void PageSetupDialog::OnHeaderColor(wxCommandEvent &WXUNUSED(event))
{
  wxColour color = wxGetColourFromUser(this, settings.header_color,
				       "Header Color");
  if(color.IsOk()) settings.header_color = color;
}

void PageSetupDialog::OnFooterFont(wxCommandEvent &WXUNUSED(event))
{
  wxFont font = wxGetFontFromUser(this, settings.footer_font, "Footer Font");
  if(font.IsOk()) settings.footer_font = font;
}

void PageSetupDialog::OnFooterColor(wxCommandEvent &WXUNUSED(event))
{
  wxColour color = wxGetColourFromUser(this, settings.footer_color,
				       "Footer Color");
  if(color.IsOk()) settings.footer_color = color;
}

} // namespace drdeskfw
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
