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

Main frame for this application.
*/
// ----------------------------------------------------------- // 
#ifndef __M_FRAME_HPP__
#define __M_FRAME_HPP__

// Define a new frame type: This is going to the main frame. The File
// and Help menus and the status bar come from drdeskfw::MainFrame.
class MainFrame : public drdeskfw::MainFrame
{
public:
  MainFrame(drdeskfw::ProgramConfig *cfg, wxWindowID id = MAIN_FRAME_ID);
  ~MainFrame() override;

public: // Splitter window events
  void SplitHorizontal(wxCommandEvent& event);
  void SplitVertical(wxCommandEvent& event);
  void Unsplit(wxCommandEvent& event);
  void UpdatePosition();
  void UpdateUIHorizontal(wxUpdateUIEvent& event);
  void UpdateUIVertical(wxUpdateUIEvent& event);
  void UpdateUIUnsplit(wxUpdateUIEvent& event);

protected: // drdeskfw::MainFrame hooks
  void CreateFrameWindows() override;

private: // Internal processing functions
  void InitTextWin();
  void InitStatusWin();

public:  // Text, canvas, and panel objects
  drappSplitterWindow *m_splitter;
  wxTextCtrl *textWin;
  wxTextCtrl *statusWin;

public: // Font, Pen, and Cursor objects
  wxFont textWindowFont;

protected: // drdeskfw::MainFrame hooks
  void OnCloseFrame() override;

private: // Server thread
  void ServerThread();
  void StopServer();
  std::thread main_thread;
  std::atomic<bool> server_running{false};
  
private:
    // Any class wishing to process wxWidgets events must use this macro
    DECLARE_EVENT_TABLE()
};

#endif // __M_FRAME_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
