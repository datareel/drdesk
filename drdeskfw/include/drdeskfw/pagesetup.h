// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: pagesetup.h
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

Page setup dialog for grid printing: paper, orientation, font and
margins, the grid lines, labels and row numbers, the page header and
footer, and the columns to print. Based on MSWPagePanel in the
Encrypted Password Database GUI (mswpage.cpp).
*/
// ----------------------------------------------------------- // 
#ifndef __DRDESKFW_PAGESETUP_HPP__
#define __DRDESKFW_PAGESETUP_HPP__

#include "drdeskfw/wx_incs.h"
#include "drdeskfw/printing.h"
#include <wx/notebook.h>
#include <wx/spinctrl.h>

#include <vector>

namespace drdeskfw {

class PageSetupDialog : public wxDialog
{
public:
  // Edits a copy of settings. The column tab lists the grid's column
  // labels; grid may be null.
  PageSetupDialog(wxWindow *parent, const PrintSettings &settings,
		  wxGrid *grid = nullptr, const wxString &title = "Page Setup");

  // The settings as changed in the dialog, after ShowModal() returned
  // wxID_OK
  const PrintSettings &GetSettings() const { return settings; }

public: // Event handlers
  void OnOK(wxCommandEvent &event);
  void OnDefault(wxCommandEvent &event);
  void OnHeaderFont(wxCommandEvent &event);
  void OnHeaderColor(wxCommandEvent &event);
  void OnFooterFont(wxCommandEvent &event);
  void OnFooterColor(wxCommandEvent &event);

private: // Internal processing functions
  void LoadPanel();
  void CommitChanges();

private:
  PrintSettings settings;
  wxGrid *grid;

  wxChoice *orientation_choice;
  wxChoice *paper_choice;
  wxChoice *font_choice;
  wxSpinCtrl *font_size_spin;
  wxSpinCtrl *lm_spin, *rm_spin, *tm_spin, *bm_spin;
  wxCheckBox *grid_lines_ckbox;
  wxCheckBox *grid_labels_ckbox;
  wxCheckBox *row_numbers_ckbox;
  wxCheckBox *skip_empty_ckbox;
  wxCheckBox *print_header_ckbox;
  wxCheckBox *time_date_ckbox;
  wxCheckBox *print_footer_ckbox;
  wxTextCtrl *doc_name_input;
  wxTextCtrl *footer_input;
  std::vector<wxCheckBox *> include_fields;

private:
  DECLARE_EVENT_TABLE()
};

} // namespace drdeskfw

#endif // __DRDESKFW_PAGESETUP_HPP__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
