// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: winapp.h
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 12/01/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// ---------- Include file description and details ----------- //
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

Application class shared by the applications. OnInit() creates and
initializes the program config, shows the optional splash screen,
and creates the main frame (a MainFrame, or an MDIFrame for
applications with multiple documents). An application derives its own class,
overrides the virtual hooks, and names it in IMPLEMENT_APP().
*/
// ----------------------------------------------------------- //
#ifndef __DRDESKFW_WINAPP_HPP__
#define __DRDESKFW_WINAPP_HPP__

#include "drdeskfw/wx_incs.h"
#include "drdeskfw/p_config.h"
#include "drdeskfw/m_frame.h"
#include "drdeskfw/mdiframe.h"

#include <memory>

namespace drdeskfw {

class App : public wxApp
{
public:
  App() = default;
  ~App() override = default;

public:
  // Override base class virtual functions
  // -------------------------------------
  // Called on application startup and is a good place for the application
  // initialization. If OnInit() returns false, the application terminates.
  bool OnInit() override;

public:
  ProgramConfig *GetConfig() { return config.get(); }
  MainFrame *GetMainFrame() { return mainFrame; }
  MDIFrame *GetMDIFrame() { return mdiFrame; }

protected: // Virtual hooks for the applications
  // Create the program config. Applications return their own class
  // with the program name, version, and file names set.
  virtual ProgramConfig *CreateProgramConfig();

  // Create the main frame. App::OnInit() calls InitFrame() on it.
  virtual MainFrame *CreateMainFrame(ProgramConfig *cfg);

  // Create an MDI main frame instead. If this returns a frame,
  // App::OnInit() uses it and does not call CreateMainFrame(). The
  // default returns null.
  virtual MDIFrame *CreateMDIFrame(ProgramConfig *WXUNUSED(cfg)) { return nullptr; }

  // Icons for the main frame, in several sizes. The default uses
  // GetAppIcon() when it returns an icon, and otherwise the DataReel
  // atom (DataReelIcons() in drdeskfw/appicon.h). A program with its own
  // icon returns IconBundleFromPNG() with its own PNG images. The
  // Windows .exe icon comes from the program's .rc file either way.
  virtual wxIconBundle GetAppIcons();

  // A single icon for the main frame, kept for older programs that
  // return wxICON(name). The default returns no icon, so
  // GetAppIcons() uses the DataReel atom.
  virtual wxIcon GetAppIcon();

  // File name of the splash screen bitmap. The PNG file is looked for
  // in bitmaps/ next to the executable and then in ../bitmaps. The
  // default returns an empty string for no splash screen.
  virtual wxString GetSplashBitmap();

private: // Internal processing functions
  void ShowSplashScreen(const wxString &bitmap_name);
  void OnSignalTimer(wxTimerEvent &event);

protected:
  std::unique_ptr<ProgramConfig> config; // Program's configurable parameters
  MainFrame *mainFrame = nullptr; // Main window frame (owned by wxWidgets)
  MDIFrame *mdiFrame = nullptr;   // MDI main window frame (owned by wxWidgets)

private:
  wxTimer signal_timer; // Checks for SIGTERM on Unix
};

} // namespace drdeskfw

#endif // __DRDESKFW_WINAPP_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
