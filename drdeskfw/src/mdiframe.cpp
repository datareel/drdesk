// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: mdiframe.cpp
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

MDI main frame.
*/
// ----------------------------------------------------------- // 
#include "drdeskfw/mdiframe.h"
#include "drdeskfw/pagesetup.h"

#include <wx/fontdlg.h>
#include <wx/colordlg.h>

namespace drdeskfw {

// --------------------------------------------------------------
// event tables and other macros for wxWidgets
// --------------------------------------------------------------
BEGIN_EVENT_TABLE(MDIFrame, wxMDIParentFrame)
  EVT_MENU(ID_FILE_EXIT,  MDIFrame::OnExit)
  EVT_CLOSE(MDIFrame::OnCloseWindow)
  EVT_MENU(ID_HELP_ABOUT, MDIFrame::OnAbout)

  EVT_MENU_RANGE(ID_VIEW_ROW_LABELS, ID_VIEW_CELL_OVERFLOW,
		 MDIFrame::OnViewToggle)
  EVT_UPDATE_UI_RANGE(ID_VIEW_ROW_LABELS, ID_VIEW_CELL_OVERFLOW,
		      MDIFrame::OnUpdateViewToggle)
  EVT_MENU(ID_VIEW_AUTO_SIZE, MDIFrame::OnAutoSize)
  EVT_MENU_RANGE(ID_VIEW_BACKGROUND_COLOR, ID_VIEW_HYPERLINK_COLOR,
		 MDIFrame::OnGridColor)
  EVT_MENU_RANGE(ID_VIEW_TEXT_FONT, ID_VIEW_HYPERLINK_FONT,
		 MDIFrame::OnGridFont)
  EVT_UPDATE_UI_RANGE(ID_VIEW_AUTO_SIZE, ID_VIEW_HYPERLINK_FONT,
		      MDIFrame::OnUpdateNeedsDocument)
  EVT_MENU(ID_VIEW_STATUS_WINDOW, MDIFrame::OnStatusWindow)
  EVT_MENU(ID_VIEW_CLEAR_STATUS, MDIFrame::OnClearStatus)
  EVT_MENU(ID_VIEW_TOOLBAR, MDIFrame::OnToggleToolBar)
  EVT_UPDATE_UI(ID_VIEW_TOOLBAR, MDIFrame::OnUpdateToolBar)

  EVT_MENU(ID_PRINT_PRINT, MDIFrame::OnPrint)
  EVT_MENU(ID_PRINT_PREVIEW, MDIFrame::OnPrintPreview)
  EVT_MENU(ID_PRINT_PAGE_SETUP, MDIFrame::OnPageSetup)
  EVT_MENU(ID_PRINT_PRINTER_SETUP, MDIFrame::OnPrinterSetup)
  EVT_UPDATE_UI_RANGE(ID_PRINT_PRINT, ID_PRINT_PRINTER_SETUP,
		      MDIFrame::OnUpdateNeedsDocument)
END_EVENT_TABLE()
// --------------------------------------------------------------

// --------------------------------------------------------------
// MDI Frame
// --------------------------------------------------------------
MDIFrame::MDIFrame(ProgramConfig *cfg, wxWindowID id, long style):
  wxMDIParentFrame(nullptr, id, cfg->ProgramName, wxPoint(50, 50),
		   wxSize(cfg->MainFrameWidth, cfg->MainFrameHeight), style)
{
  config = cfg;
}

void MDIFrame::InitFrame()
{
#ifdef __WXMAC__
  // Reqired to allow the about menu relocation, since ABOUT is
  // not the default ID of the about menu
  wxApp::s_macAboutMenuItemId = ID_HELP_ABOUT;
#endif

  // Create a menu bar
  wxMenu *menuFile = new wxMenu;
  wxMenu *helpMenu = new wxMenu;
  AddHelpMenuItems(helpMenu);
  helpMenu->Append(ID_HELP_ABOUT, "&About...\tCtrl-A", "About");
  AddFileMenuItems(menuFile);
  menuFile->Append(ID_FILE_EXIT, "E&xit\tAlt-X", "Exit this program");

  wxMenuBar *menuBar = new wxMenuBar();
  menuBar->Append(menuFile, "&File");
  AddMenus(menuBar);
  menuBar->Append(helpMenu, "&Help");
  SetMenuBar(menuBar);

#if wxUSE_STATUSBAR
  // Create a status bar (by default with 1 pane only)
  CreateStatusBar(2);
  SetStatusText(config->ProgramName);
#endif // wxUSE_STATUSBAR

  RecreateToolBar();

  wxString title(config->ProgramName);
  title += " Status Window";
  status_frame = new StatusFrame(this, title);

  CreateFrameWindows();
}

void MDIFrame::RecreateToolBar()
// Delete and recreate the toolbar
{
  wxToolBar *toolBar = GetToolBar();
  if(toolBar) {
    SetToolBar(nullptr);
    toolBar->Destroy();
  }
  if(!show_toolbar) return;
  toolBar = CreateToolBar(wxTB_HORIZONTAL|wxTB_FLAT);
  if(!AddToolBarTools(toolBar)) {
    SetToolBar(nullptr);
    toolBar->Destroy();
    return;
  }
  // After adding the buttons to the toolbar, must call Realize() to
  // reflect the changes.
  toolBar->Realize();
}

void MDIFrame::AddDocument(DocFrame *doc)
{
  doc->InitDocument();
  doc->Show(true);
  doc->Activate();
}

DocFrame *MDIFrame::ActiveDocument()
{
  return wxDynamicCast(GetActiveChild(), DocFrame);
}

GridWindow *MDIFrame::ActiveGrid()
{
  DocFrame *doc = ActiveDocument();
  return doc ? doc->GetGrid() : nullptr;
}

void MDIFrame::WriteStatus(const wxString &message)
{
  if(status_frame) status_frame->WriteMessage(message);
}

wxMenu *MDIFrame::CreateViewMenu()
{
  view_menu = new wxMenu;
  view_menu->AppendCheckItem(ID_VIEW_ROW_LABELS, "&Row Labels",
			     "Show or hide the row labels");
  view_menu->AppendCheckItem(ID_VIEW_COL_LABELS, "&Column Labels",
			     "Show or hide the column labels");
  view_menu->AppendCheckItem(ID_VIEW_GRID_LINES, "&Grid Lines",
			     "Show or hide the grid lines");
  view_menu->AppendCheckItem(ID_VIEW_SKIP_LINES, "&Skip Lines",
			     "Color every other row");
  view_menu->AppendCheckItem(ID_VIEW_CELL_OVERFLOW, "Cell &Overflow",
			     "Let long text overflow into empty cells");
  view_menu->Append(ID_VIEW_AUTO_SIZE, "&Auto Size Columns",
		    "Size the columns to their contents");
  view_menu->AppendSeparator();

  wxMenu *colors = new wxMenu;
  colors->Append(ID_VIEW_BACKGROUND_COLOR, "Grid &Background...");
  colors->Append(ID_VIEW_TEXT_COLOR, "Grid &Text...");
  colors->Append(ID_VIEW_LABEL_BACKGROUND_COLOR, "&Label Background...");
  colors->Append(ID_VIEW_LABEL_TEXT_COLOR, "Label Te&xt...");
  colors->Append(ID_VIEW_GRID_LINE_COLOR, "Grid &Lines...");
  colors->Append(ID_VIEW_SKIP_LINE_COLOR, "&Skip Lines...");
  colors->Append(ID_VIEW_HYPERLINK_COLOR, "&Hyperlinks...");
  view_menu->AppendSubMenu(colors, "C&olors");

  wxMenu *fonts = new wxMenu;
  fonts->Append(ID_VIEW_TEXT_FONT, "Grid &Text...");
  fonts->Append(ID_VIEW_LABEL_FONT, "&Labels...");
  fonts->Append(ID_VIEW_HYPERLINK_FONT, "&Hyperlinks...");
  view_menu->AppendSubMenu(fonts, "&Fonts");
  view_menu->AppendSeparator();

  view_menu->Append(ID_VIEW_STATUS_WINDOW, "Status &Window",
		    "Show the status window");
  view_menu->Append(ID_VIEW_CLEAR_STATUS, "C&lear Status Window",
		    "Clear the status window");
  view_menu->AppendCheckItem(ID_VIEW_TOOLBAR, "&Toolbar",
			     "Show or hide the toolbar");
  return view_menu;
}

wxMenu *MDIFrame::CreatePrintMenu()
{
  wxMenu *printMenu = new wxMenu;
  printMenu->Append(ID_PRINT_PRINT, "&Print...\tCtrl-P",
		    "Print the active document");
  printMenu->Append(ID_PRINT_PREVIEW, "Print Pre&view",
		    "Preview the printed document");
  printMenu->Append(ID_PRINT_PAGE_SETUP, "Page &Setup...",
		    "Set up the printed page");
  printMenu->Append(ID_PRINT_PRINTER_SETUP, "Printe&r Setup...",
		    "Choose and set up the printer");
  return printMenu;
}

// --------------------------------------------------------------
// Event handlers
// --------------------------------------------------------------
void MDIFrame::OnExit(wxCommandEvent& WXUNUSED(event))
{
  OnExitProgram();

  // true is to force the frame to close
  Close(true);
}

void MDIFrame::OnCloseWindow(wxCloseEvent& event)
{
  OnCloseFrame();
  event.Skip(); // Destroy the frame
}

void MDIFrame::OnAbout(wxCommandEvent& WXUNUSED(event))
{
  wxString msg2("About ");
  msg2 += config->ProgramName;
  
  wxMessageBox(GetAboutText(), msg2, wxOK|wxICON_INFORMATION, this);
}

wxString MDIFrame::GetAboutText()
{
  wxString msg1(config->ProgramName);
  msg1 += ".\nVersion ";
  msg1 += config->VersionString;
  return msg1;
}

void MDIFrame::OnViewToggle(wxCommandEvent &event)
{
  GridWindow *grid = ActiveGrid();
  if(!grid) return;
  bool on = event.IsChecked();
  switch(event.GetId()) {
    case ID_VIEW_ROW_LABELS: grid->ShowRowLabels(on); break;
    case ID_VIEW_COL_LABELS: grid->ShowColLabels(on); break;
    case ID_VIEW_GRID_LINES: grid->ShowGridLines(on); break;
    case ID_VIEW_SKIP_LINES: grid->ShowSkipLines(on); break;
    case ID_VIEW_CELL_OVERFLOW: grid->SetCellOverflow(on); break;
  }
}

void MDIFrame::OnUpdateViewToggle(wxUpdateUIEvent &event)
{
  GridWindow *grid = ActiveGrid();
  event.Enable(grid != nullptr);
  if(!grid) return;
  const GridStyle &style = grid->Style();
  switch(event.GetId()) {
    case ID_VIEW_ROW_LABELS: event.Check(style.view_row_labels); break;
    case ID_VIEW_COL_LABELS: event.Check(style.view_col_labels); break;
    case ID_VIEW_GRID_LINES: event.Check(style.view_grid_lines); break;
    case ID_VIEW_SKIP_LINES: event.Check(style.view_skip_lines); break;
    case ID_VIEW_CELL_OVERFLOW: event.Check(style.cell_overflow); break;
  }
}

void MDIFrame::OnUpdateNeedsDocument(wxUpdateUIEvent &event)
{
  event.Enable(ActiveGrid() != nullptr);
}

void MDIFrame::OnAutoSize(wxCommandEvent &WXUNUSED(event))
{
  GridWindow *grid = ActiveGrid();
  if(grid) grid->AutoSizeAll();
}

void MDIFrame::OnGridColor(wxCommandEvent &event)
{
  GridWindow *grid = ActiveGrid();
  if(!grid) return;
  GridStyle style = grid->Style();
  wxColour *color = nullptr;
  wxString caption;
  switch(event.GetId()) {
    case ID_VIEW_BACKGROUND_COLOR:
      color = &style.background; caption = "Grid Background Color"; break;
    case ID_VIEW_TEXT_COLOR:
      color = &style.text; caption = "Grid Text Color"; break;
    case ID_VIEW_LABEL_BACKGROUND_COLOR:
      color = &style.label_background; caption = "Label Background Color"; break;
    case ID_VIEW_LABEL_TEXT_COLOR:
      color = &style.label_text; caption = "Label Text Color"; break;
    case ID_VIEW_GRID_LINE_COLOR:
      color = &style.grid_lines; caption = "Grid Line Color"; break;
    case ID_VIEW_SKIP_LINE_COLOR:
      color = &style.skip_lines; caption = "Skip Line Color"; break;
    case ID_VIEW_HYPERLINK_COLOR:
      color = &style.hyperlink; caption = "Hyperlink Color"; break;
    default: return;
  }
  wxColour new_color = wxGetColourFromUser(this, *color, caption);
  if(!new_color.IsOk()) return;
  *color = new_color;
  grid->SetStyle(style);
}

void MDIFrame::OnGridFont(wxCommandEvent &event)
{
  GridWindow *grid = ActiveGrid();
  if(!grid) return;
  GridStyle style = grid->Style();
  wxFont *font = nullptr;
  wxString caption;
  switch(event.GetId()) {
    case ID_VIEW_TEXT_FONT:
      font = &style.text_font; caption = "Grid Text Font"; break;
    case ID_VIEW_LABEL_FONT:
      font = &style.label_font; caption = "Label Font"; break;
    case ID_VIEW_HYPERLINK_FONT:
      font = &style.hyperlink_font; caption = "Hyperlink Font"; break;
    default: return;
  }
  wxFont new_font = wxGetFontFromUser(this, font->IsOk() ? *font :
				      grid->GetDefaultCellFont(), caption);
  if(!new_font.IsOk()) return;
  *font = new_font;
  grid->SetStyle(style);
}

void MDIFrame::OnStatusWindow(wxCommandEvent &WXUNUSED(event))
{
  if(!status_frame) return;
  status_frame->Show(true);
  status_frame->Raise();
}

void MDIFrame::OnClearStatus(wxCommandEvent &WXUNUSED(event))
{
  if(status_frame) status_frame->Clear();
}

void MDIFrame::OnToggleToolBar(wxCommandEvent &WXUNUSED(event))
{
  show_toolbar = !show_toolbar;
  RecreateToolBar();
}

void MDIFrame::OnUpdateToolBar(wxUpdateUIEvent &event)
{
  event.Check(show_toolbar && GetToolBar() != nullptr);
}

void MDIFrame::OnPrint(wxCommandEvent &WXUNUSED(event))
{
  DocFrame *doc = ActiveDocument();
  if(!doc || !doc->GetGrid()) return;
  PrintGrid(this, doc->GetGrid(), doc->GetPrintSettings(),
	    doc->GetDocumentName());
}

void MDIFrame::OnPrintPreview(wxCommandEvent &WXUNUSED(event))
{
  DocFrame *doc = ActiveDocument();
  if(!doc || !doc->GetGrid()) return;
  PreviewGrid(this, doc->GetGrid(), doc->GetPrintSettings(),
	      doc->GetDocumentName());
}

void MDIFrame::OnPageSetup(wxCommandEvent &WXUNUSED(event))
{
  DocFrame *doc = ActiveDocument();
  if(!doc) return;
  PageSetupDialog dialog(this, doc->GetPrintSettings(), doc->GetGrid());
  if(dialog.ShowModal() == wxID_OK) {
    doc->GetPrintSettings() = dialog.GetSettings();
  }
}

void MDIFrame::OnPrinterSetup(wxCommandEvent &WXUNUSED(event))
{
  DocFrame *doc = ActiveDocument();
  if(!doc) return;
  PrinterSetup(this, doc->GetPrintSettings());
}
// --------------------------------------------------------------

} // namespace drdeskfw
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
