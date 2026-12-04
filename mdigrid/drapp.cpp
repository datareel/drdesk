// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: drapp.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 10/26/2026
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

MDI grid sample built on the drdeskfw framework library.
*/
// ----------------------------------------------------------- // 

// --------------------------------------------------------------
// Include files
// --------------------------------------------------------------
#include "drapp.h"
#include "drdeskfw/appicon.h"

#include <wx/artprov.h>
#include <wx/filedlg.h>
#include <wx/textfile.h>
#include <wx/tokenzr.h>
// --------------------------------------------------------------

// --------------------------------------------------------------
// Resources
// --------------------------------------------------------------
// The window icon is the DataReel atom (drdeskfw/appicon.h); the
// Windows .exe icon is icons/drapp.ico in drapp.rc.
// --------------------------------------------------------------

// Create a new application object: this macro will allow wxWidgets to create
// the application object during program execution (it's better than using a
// static object for many reasons) and also declares the accessor function
// wxGetApp() which will return the reference of the right type not wxApp
IMPLEMENT_APP(WinApp)

// --------------------------------------------------------------
// Program's configurable parameters
// --------------------------------------------------------------
drappProgramConfig::drappProgramConfig()
{
  MainFrameWidth = default_MainFrameWidth = 800;
  MainFrameHeight = default_MainFrameHeight = 600; 
  
  logFile = default_logFile = "mdigrid.log";

#if defined (__UNIX__)
  cfgFile = default_cfgFile = ".mdigrid";
#else
  cfgFile = default_cfgFile = "mdigrid.ini";
#endif

  envSetting = "MDIGRID";
  ProgramName = "MDI Grid Sample";
  VersionNumber = 1.0;
  VersionString = "1.0";
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// Documents
// --------------------------------------------------------------
SampleDocument::SampleDocument(wxMDIParentFrame *parent,
			       const wxString &title, int rows) :
  drdeskfw::DocFrame(parent, title)
{
  num_rows = rows;
}

void SampleDocument::LoadDocument()
{
  wxArrayString labels;
  labels.Add("Name");
  labels.Add("Description");
  labels.Add("Web Site");
  labels.Add("Count");
  std::vector<wxArrayString> rows;
  for(int i = 1; i <= num_rows; i++) {
    wxArrayString row;
    row.Add(wxString::Format("Item %d", i));
    row.Add(wxString::Format("Sample entry number %d for the grid and "
			     "printing test", i));
    row.Add((i % 3) == 0 ?
	    wxString::Format("https://datareel.com/item%d.html", i) : "");
    row.Add(wxString::Format("%d", i * 7));
    rows.push_back(row);
  }
  grid->LoadTable(labels, rows);
  grid->AutoSizeAll();
}

CSVDocument::CSVDocument(wxMDIParentFrame *parent, const wxString &name) :
  drdeskfw::DocFrame(parent, wxFileName(name).GetFullName())
{
  file_name = name;
}

void CSVDocument::LoadDocument()
// Load the file with the progress panel. The first line holds the
// column labels. Quoted fields are not supported.
{
  drdeskfw::StatusPanel progress(GetParent(), "Loading " + GetDocumentName());
  progress.ShowPanel();
  progress.WriteMessage("Opening " + file_name);

  wxTextFile file;
  if(!file.Open(file_name)) {
    progress.WriteMessage("Could not open the file");
    return;
  }
  size_t lines = file.GetLineCount();
  progress.SetRange(lines > 0 ? (int)lines : 1);
  wxArrayString labels;
  std::vector<wxArrayString> rows;
  for(size_t n = 0; n < lines && !progress.IsCancelled(); n++) {
    wxArrayString fields = wxStringTokenize(file[n], ",", wxTOKEN_RET_EMPTY_ALL);
    if(n == 0) labels = fields;
    else rows.push_back(fields);
    if((n % 100) == 0) {
      progress.SetProgress((int)n);
      wxYield();
    }
  }
  grid->LoadTable(labels, rows);
  grid->AutoSizeAll();
  progress.WriteMessage(wxString::Format("Loaded %d rows", (int)rows.size()));
  progress.ClosePanel();
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// event tables and other macros for wxWidgets
// --------------------------------------------------------------
BEGIN_EVENT_TABLE(MainFrame, drdeskfw::MDIFrame)
  EVT_MENU(MDIGRID_FILE_NEW, MainFrame::OnNew)
  EVT_MENU(MDIGRID_FILE_OPEN, MainFrame::OnOpen)
  EVT_MENU(MDIGRID_FILE_CLOSE, MainFrame::OnClose)
END_EVENT_TABLE()
// --------------------------------------------------------------

// --------------------------------------------------------------
// Main Frame
// --------------------------------------------------------------
MainFrame::MainFrame(drdeskfw::ProgramConfig *cfg) : drdeskfw::MDIFrame(cfg)
{
  num_documents = 0;
}

void MainFrame::AddFileMenuItems(wxMenu *menuFile)
{
  menuFile->Append(MDIGRID_FILE_NEW, "&New Sample\tCtrl-N",
		   "Open a new sample document");
  menuFile->Append(MDIGRID_FILE_OPEN, "&Open CSV File...\tCtrl-O",
		   "Open a comma separated values file");
  menuFile->Append(MDIGRID_FILE_CLOSE, "&Close\tCtrl-W",
		   "Close the active document");
  menuFile->AppendSeparator();
}

void MainFrame::AddMenus(wxMenuBar *menuBar)
{
  menuBar->Append(CreateViewMenu(), "&View");
  menuBar->Append(CreatePrintMenu(), "&Print");
}

bool MainFrame::AddToolBarTools(wxToolBar *toolBar)
{
  toolBar->AddTool(MDIGRID_FILE_NEW, "New",
		   wxArtProvider::GetBitmapBundle(wxART_NEW, wxART_TOOLBAR),
		   "New sample document");
  toolBar->AddTool(MDIGRID_FILE_OPEN, "Open",
		   wxArtProvider::GetBitmapBundle(wxART_FILE_OPEN, wxART_TOOLBAR),
		   "Open a CSV file");
  toolBar->AddSeparator();
  toolBar->AddTool(drdeskfw::ID_PRINT_PRINT, "Print",
		   wxArtProvider::GetBitmapBundle(wxART_PRINT, wxART_TOOLBAR),
		   "Print the active document");
  return true;
}

void MainFrame::CreateFrameWindows()
{
  WriteStatus(config->ProgramName + " version " + config->VersionString);
  wxCommandEvent event;
  OnNew(event);
}

void MainFrame::OnNew(wxCommandEvent &WXUNUSED(event))
{
  wxString title = wxString::Format("Sample %d", ++num_documents);
  AddDocument(new SampleDocument(this, title));
  WriteStatus("Opened " + title);
}

void MainFrame::OnOpen(wxCommandEvent &WXUNUSED(event))
{
  wxFileDialog dialog(this, "Open CSV File", "", "",
		      "CSV files (*.csv)|*.csv|All files|*",
		      wxFD_OPEN|wxFD_FILE_MUST_EXIST);
  if(dialog.ShowModal() != wxID_OK) return;
  AddDocument(new CSVDocument(this, dialog.GetPath()));
  WriteStatus("Opened " + dialog.GetPath());
}

void MainFrame::OnClose(wxCommandEvent &WXUNUSED(event))
{
  drdeskfw::DocFrame *doc = ActiveDocument();
  if(doc) doc->Close();
}

int MainFrame::RunTest(const wxString &directory)
{
  drdeskfw::DocFrame *doc = ActiveDocument();
  if(!doc || !doc->GetGrid()) return 0;
  if(!wxImage::FindHandler(wxBITMAP_TYPE_PNG)) {
    wxImage::AddHandler(new wxPNGHandler);
  }

  // Render the pages of a landscape letter page at 100 pixels per inch,
  // the way print preview does
  drdeskfw::PrintSettings &settings = doc->GetPrintSettings();
  drdeskfw::GridPrintout printout(doc->GetGrid(), &settings,
				doc->GetDocumentName());
  const int ppi = 100, width = 1100, height = 850;
  wxBitmap bitmap(width, height);
  wxMemoryDC dc(bitmap);
  printout.SetDC(&dc);
  printout.SetPPIScreen(ppi, ppi);
  printout.SetPPIPrinter(ppi, ppi);
  printout.SetPageSizePixels(width, height);
  printout.SetPageSizeMM(279, 216);
  printout.SetPaperRectPixels(wxRect(0, 0, width, height));
  printout.OnPreparePrinting();
  int pages = printout.NumPages();
  for(int page = 1; page <= pages; page++) {
    dc.SetBackground(*wxWHITE_BRUSH);
    dc.Clear();
    printout.OnPrintPage(page);
    wxString name = wxString::Format("%s/page%d.png", directory, page);
    dc.SelectObject(wxNullBitmap);
    bitmap.SaveFile(name, wxBITMAP_TYPE_PNG);
    dc.SelectObject(bitmap);
    WriteStatus("Wrote " + name);
  }
  printf("pages=%d lines_per_page=%d\n", pages, printout.LinesPerPage());

  // Open and close the dialogs and windows
  drdeskfw::PageSetupDialog page_setup(this, settings, doc->GetGrid());
  page_setup.Show();
  page_setup.Hide();
  drdeskfw::StatusPanel progress(this);
  progress.ShowPanel();
  progress.SetProgress(500);
  progress.WriteMessage("Progress panel test");
  progress.ClosePanel();
  GetStatusFrame()->Show(true);
  GetStatusFrame()->Hide();
  printf("dialogs opened and closed\n");
  fflush(stdout);
  return pages;
}
// --------------------------------------------------------------

// --------------------------------------------------------------
// Application type
// --------------------------------------------------------------
bool WinApp::OnInit()
{
  if(!drdeskfw::App::OnInit()) return false;

  // --test <directory>: render the printout and exit
  if(argc == 3 && wxString(argv[1]) == "--test") {
    MainFrame *frame = static_cast<MainFrame *>(GetMDIFrame());
    wxYield();
    int pages = frame->RunTest(argv[2]);
    exit(pages > 0 ? 0 : 1);
  }
  return true;
}

drdeskfw::ProgramConfig *WinApp::CreateProgramConfig()
{
  return new drappProgramConfig;
}

drdeskfw::MDIFrame *WinApp::CreateMDIFrame(drdeskfw::ProgramConfig *cfg)
{
  return new MainFrame(cfg);
}

wxIconBundle WinApp::GetAppIcons()
{
  return drdeskfw::DataReelIcons();
}
// --------------------------------------------------------------
// ----------------------------------------------------------- // 
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
