// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: mdiframe.h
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

MDI main frame: the multiple document version of MainFrame, based on
the Encrypted Password Database main frame (m_frame.cpp and m_tbar.cpp)
without the database code. It has File > Exit, Help > About, the two
pane status bar, a status window, an optional toolbar, and View and
Print menus that work on the active document's grid. wxWidgets adds
the Window menu.

An application derives its own frame, overrides the hooks, and returns
it from App::CreateMDIFrame(). Its AddMenus() hook can add the menus
from CreateViewMenu() and CreatePrintMenu().
*/
// ----------------------------------------------------------- // 
#ifndef __DRDESKFW_MDIFRAME_HPP__
#define __DRDESKFW_MDIFRAME_HPP__

#include "drdeskfw/wx_incs.h"
#include "drdeskfw/p_config.h"
#include "drdeskfw/m_frame.h"
#include "drdeskfw/docframe.h"
#include "drdeskfw/statframe.h"

namespace drdeskfw {

// --------------------------------------------------------------
// Identification for the MDI frame menu commands
// --------------------------------------------------------------
enum {
  // View menu
  ID_VIEW_ROW_LABELS = wxID_HIGHEST + 10,
  ID_VIEW_COL_LABELS,
  ID_VIEW_GRID_LINES,
  ID_VIEW_SKIP_LINES,
  ID_VIEW_CELL_OVERFLOW,
  ID_VIEW_AUTO_SIZE,
  ID_VIEW_BACKGROUND_COLOR,
  ID_VIEW_TEXT_COLOR,
  ID_VIEW_LABEL_BACKGROUND_COLOR,
  ID_VIEW_LABEL_TEXT_COLOR,
  ID_VIEW_GRID_LINE_COLOR,
  ID_VIEW_SKIP_LINE_COLOR,
  ID_VIEW_HYPERLINK_COLOR,
  ID_VIEW_TEXT_FONT,
  ID_VIEW_LABEL_FONT,
  ID_VIEW_HYPERLINK_FONT,
  ID_VIEW_STATUS_WINDOW,
  ID_VIEW_CLEAR_STATUS,
  ID_VIEW_TOOLBAR,

  // Print menu
  ID_PRINT_PRINT,
  ID_PRINT_PREVIEW,
  ID_PRINT_PAGE_SETUP,
  ID_PRINT_PRINTER_SETUP
};
// --------------------------------------------------------------

class MDIFrame : public wxMDIParentFrame
{
public:
  // The title, position, and size are taken from the program config
  MDIFrame(ProgramConfig *cfg, wxWindowID id = wxID_ANY,
	   long style = wxDEFAULT_FRAME_STYLE|wxVSCROLL|wxHSCROLL);
  ~MDIFrame() override = default;

public:
  // Build the menus, status bar, toolbar, and windows. Called once by
  // App::OnInit() after the frame is constructed.
  void InitFrame();

  ProgramConfig *GetConfig() { return config; }

  // Show a new document: calls InitDocument() and shows it
  void AddDocument(DocFrame *doc);

  // The active document, or null if there is none
  DocFrame *ActiveDocument();

  // The status window, created by InitFrame()
  StatusFrame *GetStatusFrame() { return status_frame; }
  void WriteStatus(const wxString &message);

  // Menus for the application's AddMenus() hook
  wxMenu *CreateViewMenu();
  wxMenu *CreatePrintMenu();

  // Delete and rebuild the toolbar with the AddToolBarTools() hook
  void RecreateToolBar();

public:
  // File menu functions event handlers
  void OnExit(wxCommandEvent &event);

  // Called for every close of the frame
  void OnCloseWindow(wxCloseEvent& event);

  // Help menu functions event handlers
  void OnAbout(wxCommandEvent &event);

  // View menu functions event handlers
  void OnViewToggle(wxCommandEvent &event);
  void OnUpdateViewToggle(wxUpdateUIEvent &event);
  void OnAutoSize(wxCommandEvent &event);
  void OnGridColor(wxCommandEvent &event);
  void OnGridFont(wxCommandEvent &event);
  void OnUpdateNeedsDocument(wxUpdateUIEvent &event);
  void OnStatusWindow(wxCommandEvent &event);
  void OnClearStatus(wxCommandEvent &event);
  void OnToggleToolBar(wxCommandEvent &event);
  void OnUpdateToolBar(wxUpdateUIEvent &event);

  // Print menu function event handlers
  void OnPrint(wxCommandEvent &event);
  void OnPrintPreview(wxCommandEvent &event);
  void OnPageSetup(wxCommandEvent &event);
  void OnPrinterSetup(wxCommandEvent &event);

protected: // Virtual hooks for the applications
  // Add items to the File menu ahead of Exit
  virtual void AddFileMenuItems(wxMenu *WXUNUSED(menuFile)) { }

  // Add menus to the menu bar between File and Help, for example
  // CreateViewMenu() and CreatePrintMenu()
  virtual void AddMenus(wxMenuBar *WXUNUSED(menuBar)) { }

  // Add items to the Help menu ahead of About
  virtual void AddHelpMenuItems(wxMenu *WXUNUSED(helpMenu)) { }

  // Add tools to the toolbar. Return false (the default) for no toolbar.
  virtual bool AddToolBarTools(wxToolBar *WXUNUSED(toolBar)) { return false; }

  // Create windows and open the first documents. Called after the
  // menus, status bar, and toolbar are created.
  virtual void CreateFrameWindows() { }

  // Called by File > Exit before the frame is closed
  virtual void OnExitProgram() { }

  // Called when the frame closes, from File > Exit or the window
  // manager, before the frame and its windows are destroyed. Stop
  // server threads here.
  virtual void OnCloseFrame() { }

  // Text shown by Help > About
  virtual wxString GetAboutText();

protected:
  ProgramConfig *config;                // Program's configurable parameters
  StatusFrame *status_frame = nullptr;  // Status window (owned by wxWidgets)
  bool show_toolbar = true;
  wxMenu *view_menu = nullptr;          // Created by CreateViewMenu()

private:
  GridWindow *ActiveGrid();

private:
    // Any class wishing to process wxWidgets events must use this macro
    DECLARE_EVENT_TABLE()
};

} // namespace drdeskfw

#endif // __DRDESKFW_MDIFRAME_HPP__
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
