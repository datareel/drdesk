// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Source Code File Name: m_frame.cpp
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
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
  
Main frame for this application.
*/
// ----------------------------------------------------------- // 

// --------------------------------------------------------------
// event tables and other macros for wxWidgets
// --------------------------------------------------------------
// The event tables connect the wxWidgets events with the functions (event
// handlers) which process them. It can be also done at run-time, but for the
// simple menu events like this the static method is much simpler.
BEGIN_EVENT_TABLE(MainFrame, drdeskfw::MainFrame)
  // Splitter window events
  EVT_MENU(DRAPP_VIEW_SPLITVER, MainFrame::SplitVertical)
  EVT_MENU(DRAPP_VIEW_SPLITHOR, MainFrame::SplitHorizontal)
  EVT_MENU(DRAPP_VIEW_UNSPLIT, MainFrame::Unsplit)
  EVT_UPDATE_UI(DRAPP_VIEW_SPLITVER, MainFrame::UpdateUIVertical)
  EVT_UPDATE_UI(DRAPP_VIEW_SPLITHOR, MainFrame::UpdateUIHorizontal)
  EVT_UPDATE_UI(DRAPP_VIEW_UNSPLIT, MainFrame::UpdateUIUnsplit)

END_EVENT_TABLE()
// --------------------------------------------------------------
  
// --------------------------------------------------------------
// Main Frame
// --------------------------------------------------------------
MainFrame::MainFrame(drdeskfw::ProgramConfig *cfg, wxWindowID id) :
  drdeskfw::MainFrame(cfg, id)
{
  m_splitter = nullptr;
  textWin = statusWin = nullptr;
}

MainFrame::~MainFrame()
{
  // A running std::thread must not be destroyed
  StopServer();
}

void MainFrame::OnCloseFrame()
// 10/26/2026: Stop and join the server thread when the frame closes,
// then stop any client threads still running from writing to the
// windows that are about to be destroyed.
{
  StopServer();
  CloseWindowOutput();
}

void MainFrame::StopServer()
{
  if(!main_thread.joinable()) return;
  server_running = false;

  // Accept() blocks, so connect to the server to wake it up
  gxSocket wakeup;
  wakeup.Connect("localhost", progcfg->port_number, 5);
  main_thread.join();
}

void MainFrame::CreateFrameWindows()
{
  // Create a splitter window
  m_splitter = new drappSplitterWindow(this, MAIN_SPLITWIN_ID);

  // Panel, label and text fonts
  textWindowFont = wxFont(wxFontInfo(10).Family(wxFONTFAMILY_MODERN));

  // Initialize all the text, canvas and panel objects
  InitTextWin();
  InitStatusWin();

  m_splitter->SplitHorizontally(textWin, statusWin,
				progcfg->splitter_position);
  if(progcfg->ViewStatusWindow == 0) {
    m_splitter->Unsplit();
    textWin->Show(true);
    statusWin->Show(true);
  }

  server_running = true;
  main_thread = std::thread(&MainFrame::ServerThread, this);
}

void MainFrame::InitTextWin()
{
  textWin = new wxTextCtrl(m_splitter, MAIN_TEXTWIN_ID, "",
			   wxPoint(0, 0),
			   wxSize(400, 400),
			   wxTE_MULTILINE|wxTE_READONLY);
  
  textWin->SetFont(textWindowFont);
}

void MainFrame::InitStatusWin()
{
  statusWin = new wxTextCtrl(m_splitter, MAIN_STATUSWIN_ID, "",
			     wxPoint(0, 0),
			     wxSize(400, 400),
			     wxTE_MULTILINE|wxTE_READONLY);
  
  statusWin->SetFont(textWindowFont);
}

// --------------------------------------------------------------
// Event handlers
// --------------------------------------------------------------
void MainFrame::SplitHorizontal(wxCommandEvent& WXUNUSED(event) )
{
  if(m_splitter->IsSplit()) m_splitter->Unsplit();
  textWin->Show(true);
  statusWin->Show(true);
  m_splitter->SplitHorizontally(textWin, statusWin,
				progcfg->splitter_position);
  UpdatePosition();
}

void MainFrame::SplitVertical(wxCommandEvent& WXUNUSED(event) )
{
  if(m_splitter->IsSplit())  m_splitter->Unsplit();
  textWin->Show(true);
  statusWin->Show(true);
  m_splitter->SplitVertically(textWin, statusWin);
  UpdatePosition();
}

void MainFrame::Unsplit(wxCommandEvent& WXUNUSED(event))
{
  if(m_splitter->IsSplit()) m_splitter->Unsplit();
}

void MainFrame::UpdateUIHorizontal(wxUpdateUIEvent& event)
{
  event.Enable(((!m_splitter->IsSplit()) || (m_splitter->GetSplitMode() !=
					     wxSPLIT_HORIZONTAL)));
}

void MainFrame::UpdateUIVertical(wxUpdateUIEvent& event)
{
  event.Enable(((!m_splitter->IsSplit()) || (m_splitter->GetSplitMode() !=
					     wxSPLIT_VERTICAL)));
}

void MainFrame::UpdateUIUnsplit(wxUpdateUIEvent& event)
{
  event.Enable(m_splitter->IsSplit());
}

void MainFrame::UpdatePosition()
{
#ifdef __APP_DEBUG_VERSION__
  wxString sbuf;
  sbuf.Printf(("Sash position = %d"), m_splitter->GetSashPosition());
  SetStatusText(sbuf, 1);
#endif
}

// --------------------------------------------------------------

// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
