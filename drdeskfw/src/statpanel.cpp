// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: statpanel.cpp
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

Progress panel.
*/
// ----------------------------------------------------------- // 
#include "drdeskfw/statpanel.h"

namespace drdeskfw {

BEGIN_EVENT_TABLE(StatusPanel, wxDialog)
  EVT_BUTTON(wxID_CLOSE, StatusPanel::OnCancel)
END_EVENT_TABLE()

StatusPanel::StatusPanel(wxWindow *parent, const wxString &title,
			 int gauge_range) :
  wxDialog(parent, wxID_ANY, title, wxDefaultPosition, wxDefaultSize,
	   wxCAPTION|wxRESIZE_BORDER|wxSYSTEM_MENU)
{
  cancel_event = false;

  wxStaticBoxSizer *box = new wxStaticBoxSizer(wxVERTICAL, this,
					       "Progress Monitor");
  status_gauge = new wxGauge(box->GetStaticBox(), wxID_ANY, gauge_range,
			     wxDefaultPosition, wxSize(310, 24),
			     wxGA_HORIZONTAL);
  status_win = new wxTextCtrl(box->GetStaticBox(), wxID_ANY, "",
			      wxDefaultPosition, wxSize(310, 150),
			      wxTE_MULTILINE|wxTE_READONLY);
  status_win->SetFont(wxFont(wxFontInfo(10).Family(wxFONTFAMILY_SWISS)));
  box->Add(status_gauge, 0, wxEXPAND|wxALL, 5);
  box->Add(status_win, 1, wxEXPAND|wxALL, 5);

  // NOTE: 11/06/2014: Changed Cancel to Close
  wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);
  top->Add(box, 1, wxEXPAND|wxALL, 7);
  top->Add(new wxButton(this, wxID_CLOSE, "Close"), 0,
	   wxALIGN_CENTER|wxBOTTOM, 7);
  SetSizerAndFit(top);
}

void StatusPanel::OnCancel(wxCommandEvent &WXUNUSED(event))
{
  cancel_event = true;
  Show(false);
}

void StatusPanel::WriteMessage(const wxString &message)
{
  *(status_win) << message << "\n";
}

void StatusPanel::SetProgress(int value)
{
  if(value < 0) value = 0;
  if(value > status_gauge->GetRange()) value = status_gauge->GetRange();
  status_gauge->SetValue(value);
}

void StatusPanel::SetRange(int gauge_range)
{
  status_gauge->SetRange(gauge_range);
}

void StatusPanel::ResetPanel()
{
  cancel_event = false;
  status_gauge->SetValue(0);
  status_win->Clear();
}

void StatusPanel::ShowPanel()
{
  ResetPanel();
  Show(true);
  Raise();
}

void StatusPanel::ClosePanel()
{
  Show(false);
  ResetPanel();
}

} // namespace drdeskfw
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
