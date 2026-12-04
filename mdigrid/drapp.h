// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: drapp.h
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 10/26/2026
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

MDI grid sample built on the drdeskfw framework library: an MDI frame
with documents that show a grid, the grid View and Print menus, page
setup, print preview, a toolbar, the status window, and the progress
panel.

Run with --test <directory> to open a sample document, render its
printed pages to PNG files in the directory, open and close the
dialogs, and exit. This is used to test the printing code without a
printer or a desktop.
*/
// ----------------------------------------------------------- // 
#ifndef __WX_APP_FRAMEWORK_HPP__
#define __WX_APP_FRAMEWORK_HPP__

// --------------------------------------------------------------
// Include files
// --------------------------------------------------------------
#include "drdeskfw/drdeskfw.h"
// --------------------------------------------------------------

// --------------------------------------------------------------
// Identification for the menu commands
// --------------------------------------------------------------
enum {
  // File menu items
  MDIGRID_FILE_NEW = drdeskfw::ID_USER_FIRST, // New sample document
  MDIGRID_FILE_OPEN,                        // Open a CSV file
  MDIGRID_FILE_CLOSE                        // Close the active document
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Program's configurable parameters
// --------------------------------------------------------------
class drappProgramConfig : public drdeskfw::ProgramConfig
{
public:
  drappProgramConfig();
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Documents
// --------------------------------------------------------------
// Sample table with web links
class SampleDocument : public drdeskfw::DocFrame
{
public:
  SampleDocument(wxMDIParentFrame *parent, const wxString &title,
		 int num_rows = 60);

protected:
  void LoadDocument() override;

private:
  int num_rows;
};

// Comma separated values file, loaded with the progress panel
class CSVDocument : public drdeskfw::DocFrame
{
public:
  CSVDocument(wxMDIParentFrame *parent, const wxString &file_name);

protected:
  void LoadDocument() override;

private:
  wxString file_name;
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Main frame
// --------------------------------------------------------------
class MainFrame : public drdeskfw::MDIFrame
{
public:
  MainFrame(drdeskfw::ProgramConfig *cfg);

public:
  // File menu functions event handlers
  void OnNew(wxCommandEvent &event);
  void OnOpen(wxCommandEvent &event);
  void OnClose(wxCommandEvent &event);

  // Render the active document's printed pages to PNG files in
  // directory and open and close the dialogs. Returns the number of
  // pages, or 0 if it failed.
  int RunTest(const wxString &directory);

protected: // drdeskfw::MDIFrame hooks
  void AddFileMenuItems(wxMenu *menuFile) override;
  void AddMenus(wxMenuBar *menuBar) override;
  bool AddToolBarTools(wxToolBar *toolBar) override;
  void CreateFrameWindows() override;

private:
  int num_documents;

private:
    // Any class wishing to process wxWidgets events must use this macro
    DECLARE_EVENT_TABLE()
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Application type
// --------------------------------------------------------------
class WinApp : public drdeskfw::App
{
public:
  bool OnInit() override;

protected:
  drdeskfw::ProgramConfig *CreateProgramConfig() override;
  drdeskfw::MDIFrame *CreateMDIFrame(drdeskfw::ProgramConfig *cfg) override;
  wxIconBundle GetAppIcons() override;
};
// --------------------------------------------------------------

#endif // __WX_APP_FRAMEWORK__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
