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
// Main Frame
// --------------------------------------------------------------
MainFrame::MainFrame(drdeskfw::ProgramConfig *cfg, wxWindowID id) :
  drdeskfw::MainFrame(cfg, id)
{
  textWin = statusWin = nullptr;
}

void MainFrame::CreateFrameWindows()
{
  // Panel, label and text fonts
  textWindowFont = wxFont(wxFontInfo(10).Family(wxFONTFAMILY_MODERN));

  // Initialize all the text, canvas and panel objects
  InitTextWin();
  InitStatusWin();

  // Start the server when the main frame initializes
  StartServer();
}
// --------------------------------------------------------------
// Event handlers
// --------------------------------------------------------------
void MainFrame::OnCloseFrame()
// 10/26/2026: Called for File > Exit and for closing the window, so
// the server is always stopped before the frame is destroyed
{
  ShutdownServer(); // Shutdown the server before exiting
}
// --------------------------------------------------------------

void MainFrame::InitTextWin()
{
  textWin = new wxTextCtrl(this, MAIN_TEXTWIN_ID, "",
			   wxPoint(0, 0),
			   wxSize(400, 400),
			   wxTE_MULTILINE|wxTE_READONLY);
  
  textWin->SetFont(textWindowFont);
}

void MainFrame::InitStatusWin()
{
  statusWin = textWin; // This app is using a single text window
}

void MainFrame::StartServer()
{
  servercfg->SetStatusWindow(statusWin);
  
  *(statusWin) << "Initializing server..." << "\n";
  int rv = server.InitServer();
  if(rv != 0) {
    ReportError(server.SocketExceptionMessage());
    return;
  }

  // Get the host name assigned to this machine
  std::string hostname = gxSocket::HostName();

  *(statusWin) << "Opening multi-threaded server on host "
	       <<  hostname << "\n";
  *(statusWin) << "Listening on port " << servercfg->port << "\n";
  
  if(server.StartServer() != 0) {
    ReportError("Could not start the server thread");
    return;
  }
}

void MainFrame::ShutdownServer()
{
  servercfg->accept_clients = 0;
  servercfg->echo_loop = 0;

  if(server.IsRunning()) { 
    *(statusWin) << "Stopping the server thread..." << "\n";

    // 10/26/2026: The server thread is a std::thread, which cannot be
    // canceled, so StopServer() wakes up the blocking Accept() call and
    // waits for the thread to exit.
    server.StopServer();
    *(statusWin) << "The server thread was stopped" << "\n";
  }

  *(statusWin) << "Server thread stopped" << "\n";

  // Client threads that are still running must not write to the
  // window once it is destroyed
  servercfg->SetStatusWindow(nullptr);
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
