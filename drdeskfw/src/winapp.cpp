// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: winapp.cpp
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 12/01/2026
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

Application class shared by the applications.
*/
// ----------------------------------------------------------- //
#include "drdeskfw/winapp.h"
#include "drdeskfw/appicon.h"

#include <csignal>

namespace drdeskfw {

#ifdef __UNIX__
// 10/26/2026: Set by SIGTERM. A signal handler can only set a flag, so
// the main thread checks it with a timer and closes the main frame.
// (wxApp::SetSignalHandler() does not wake an idle wxGTK event loop.)
static volatile std::sig_atomic_t terminate_requested = 0;

extern "C" void drdeskfwTerminateHandler(int)
{
  terminate_requested = 1;
}
#endif

// Main program equivalent: the program execution "starts" here
bool App::OnInit()
{
  // Set all the program parameters base on the config file values
  config.reset(CreateProgramConfig());
  config->Init(argc, argv);

#ifdef __UNIX__
  // 10/26/2026: Close the main frame on SIGTERM so the frame's close
  // hooks run and server threads are stopped and joined
  std::signal(SIGTERM, drdeskfwTerminateHandler);
  signal_timer.SetOwner(this);
  Bind(wxEVT_TIMER, &App::OnSignalTimer, this, signal_timer.GetId());
  signal_timer.Start(250);
#endif

  wxString splash = GetSplashBitmap();
  if(!splash.IsEmpty()) ShowSplashScreen(splash);

  // Create the main application window
  // 12/01/2026: The window icon is a bundle of sizes
  wxIconBundle icons = GetAppIcons();
  mdiFrame = CreateMDIFrame(config.get());
  if(mdiFrame) {
    if(!icons.IsEmpty()) mdiFrame->SetIcons(icons);
    mdiFrame->InitFrame();
    SetTopWindow(mdiFrame);
    mdiFrame->Show(true);
    return true;
  }
  mainFrame = CreateMainFrame(config.get());
  if(!icons.IsEmpty()) mainFrame->SetIcons(icons);
  mainFrame->InitFrame();

  SetTopWindow(mainFrame);

  // NOTE: The frames, unlike simple controls, are not shown when
  // created initially
  mainFrame->Show(true);

  // wxApp::OnRun() will be called which will enter the main message
  // loop and the application will run. If we returned false here, the
  // application would exit immediately.
  return true;
}

ProgramConfig *App::CreateProgramConfig()
{
  return new ProgramConfig;
}

MainFrame *App::CreateMainFrame(ProgramConfig *cfg)
{
  return new MainFrame(cfg);
}

wxIcon App::GetAppIcon()
{
  return wxNullIcon;
}

wxIconBundle App::GetAppIcons()
{
  wxIcon icon = GetAppIcon();
  if(icon.IsOk()) return wxIconBundle(icon);
  return DataReelIcons();
}

void App::OnSignalTimer(wxTimerEvent &WXUNUSED(event))
// Close the main frame after SIGTERM
{
#ifdef __UNIX__
  if(!terminate_requested) return;
  terminate_requested = 0;
  signal_timer.Stop();
  wxWindow *top = GetTopWindow();
  if(top) top->Close(true);
  else ExitMainLoop();
#endif
}

wxString App::GetSplashBitmap()
{
  return wxEmptyString;
}

void App::ShowSplashScreen(const wxString &bitmap_name)
{
  // 10/25/2026: Look for the splash logo next to the executable (CMake
  // builds) and then in the old ../bitmaps location (makefile builds).
  // Skip the splash screen if neither exists instead of showing an error.
  if(!wxImage::FindHandler(wxBITMAP_TYPE_PNG)) {
    wxImage::AddHandler(new wxPNGHandler);
  }
  wxFileName exe_path(wxStandardPaths::Get().GetExecutablePath());
  wxString logo = exe_path.GetPathWithSep() + "bitmaps/" + bitmap_name;
  if(!wxFileExists(logo)) logo = "../bitmaps/" + bitmap_name;

  // The splash screen deletes itself when the timeout ends
  wxBitmap bitmap;
  if (wxFileExists(logo) && bitmap.LoadFile(logo, wxBITMAP_TYPE_PNG))
    {
      new wxSplashScreen(bitmap,
			 wxSPLASH_CENTRE_ON_SCREEN|wxSPLASH_TIMEOUT,
			 6000, nullptr, wxID_ANY, wxDefaultPosition,
			 wxDefaultSize, wxBORDER_SIMPLE|wxSTAY_ON_TOP);
    }
  wxYield();
}

} // namespace drdeskfw
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
