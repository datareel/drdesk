// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: m_frame.h
// Compiler Used: MSVC, BCC32, GCC, HPUX aCC, SOLARIS CC
// Produced By: DataReel Software Development Team
// File Creation Date: 09/20/1999
// Date Last Modified: 10/26/2026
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

Main frame shared by the applications: the File > Exit and
Help > About menus and a two pane status bar showing the program
name. An application derives its own frame and overrides the
virtual hooks to add menus and create its windows.

The frame is built in two steps. The constructor creates the empty
frame, and InitFrame(), called by App::OnInit() once the object is
fully constructed, builds the menus, status bar, and windows so the
virtual hooks reach the application's overrides.
*/
// ----------------------------------------------------------- //
#ifndef __DRDESKFW_M_FRAME_HPP__
#define __DRDESKFW_M_FRAME_HPP__

#include "drdeskfw/wx_incs.h"
#include "drdeskfw/p_config.h"

namespace drdeskfw {

// --------------------------------------------------------------
// Identification for the framework menu commands
// --------------------------------------------------------------
enum {
  ID_FILE_EXIT = wxID_HIGHEST + 1, // File > Exit
  ID_HELP_ABOUT,                   // Help > About

  // First ID that applications can use for their own menu commands
  // and controls
  ID_USER_FIRST = wxID_HIGHEST + 100
};
// --------------------------------------------------------------

class MainFrame : public wxFrame
{
public:
  // The title, position, and size are taken from the program config
  MainFrame(ProgramConfig *cfg, wxWindowID id = wxID_ANY,
	    long style = wxDEFAULT_FRAME_STYLE);
  ~MainFrame() override = default;

public:
  // Build the menus, status bar, and windows. Called once by
  // App::OnInit() after the frame is constructed.
  void InitFrame();

  ProgramConfig *GetConfig() { return config; }

public:
  // File menu functions event handlers
  void OnExit(wxCommandEvent& event);

  // Called for every close of the frame
  void OnCloseWindow(wxCloseEvent& event);

  // Help menu functions event handlers
  void OnAbout(wxCommandEvent& event);

protected: // Virtual hooks for the applications
  // Add items to the File menu ahead of Exit
  virtual void AddFileMenuItems(wxMenu *WXUNUSED(menuFile)) { }

  // Add menus to the menu bar between File and Help
  virtual void AddMenus(wxMenuBar *WXUNUSED(menuBar)) { }

  // Add items to the Help menu ahead of About
  virtual void AddHelpMenuItems(wxMenu *WXUNUSED(helpMenu)) { }

  // Create the text windows, panels, and so on, and start any
  // services. Called after the menus and status bar are created.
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
  ProgramConfig *config; // Program's configurable parameters

private:
    // Any class wishing to process wxWidgets events must use this macro
    DECLARE_EVENT_TABLE()
};

} // namespace drdeskfw

#endif // __DRDESKFW_M_FRAME_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
