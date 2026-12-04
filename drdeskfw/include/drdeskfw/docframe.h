// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: docframe.h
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

MDI document frame: a child window of an MDIFrame that holds a grid
and the document's print settings. Based on CryptDBDocument in the
Encrypted Password Database GUI (m_doc.cpp), without the database code.
An application derives its own document class and loads the grid in
LoadDocument().

Like MainFrame, the document is built in two steps. The constructor
creates the empty frame and InitDocument(), called by
MDIFrame::AddDocument(), creates the grid and loads the document so
the virtual hooks reach the application's overrides.
*/
// ----------------------------------------------------------- // 
#ifndef __DRDESKFW_DOCFRAME_HPP__
#define __DRDESKFW_DOCFRAME_HPP__

#include "drdeskfw/wx_incs.h"
#include "drdeskfw/gridwin.h"
#include "drdeskfw/printing.h"

namespace drdeskfw {

class DocFrame : public wxMDIChildFrame
{
public:
  DocFrame(wxMDIParentFrame *parent, const wxString &title,
	   const wxPoint &pos = wxDefaultPosition,
	   const wxSize &size = wxDefaultSize,
	   long style = wxDEFAULT_FRAME_STYLE);

public:
  // Create the grid and load the document. Called once by
  // MDIFrame::AddDocument().
  void InitDocument();

  GridWindow *GetGrid() { return grid; }
  PrintSettings &GetPrintSettings() { return print_settings; }

  // Name used in the print header and the window title
  wxString GetDocumentName() const { return document_name; }
  void SetDocumentName(const wxString &name);

public: // Event handlers
  void OnCellLeftDClick(wxGridEvent &event);
  void OnClose(wxCloseEvent &event);

protected: // Virtual hooks for the applications
  // Create the grid. The default creates a GridWindow.
  virtual GridWindow *CreateGrid();

  // Load the document into the grid
  virtual void LoadDocument() { }

  // Called for a double click on a cell. The default opens web links
  // in the browser after asking the user.
  virtual void OnCellDoubleClick(int row, int col);

  // Return false to keep the document open, for example when the
  // user cancels saving changes
  virtual bool CanCloseDocument() { return true; }

protected:
  GridWindow *grid = nullptr; // Owned by wxWidgets
  PrintSettings print_settings;
  wxString document_name;

private:
  DECLARE_EVENT_TABLE()
};

} // namespace drdeskfw

#endif // __DRDESKFW_DOCFRAME_HPP__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
