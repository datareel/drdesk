// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- // 
// C++ Header File Name: drapp.h 
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team 
// File Creation Date: 09/20/1999
// Date Last Modified: 12/03/2026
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

wxWidgets 3.X application framework: the TCP/HTTP protocol spy sample.
*/
// ----------------------------------------------------------- // 
#ifndef __WX_APP_FRAMEWORK_HPP__
#define __WX_APP_FRAMEWORK_HPP__

// --------------------------------------------------------------
// Include files
// --------------------------------------------------------------
#include "drdeskfw/drdeskfw.h"
#include "wx_incs.h"
#include <atomic>
#include <mutex>
#include <string>
#include <thread>

#include "gxsocket.h"
// --------------------------------------------------------------

// --------------------------------------------------------------
// Constants
// --------------------------------------------------------------
const int default_port_number = 2073; // DataReel registered port
//const int default_port_number = 80; // DataReel registered port
const int MAX_LINE = 255;  // Maximum characters per line
const int hxBuffSize = 16; // Maximum number of bytes per line
const int decBuffSize = 8; // Maximum number of bytes per line
// --------------------------------------------------------------

// --------------------------------------------------------------
// Window IDs
// --------------------------------------------------------------
#define MAIN_FRAME_ID     1024
#define MAIN_SPLITWIN_ID  1025
#define MAIN_TEXTWIN_ID   1026
#define MAIN_STATUSWIN_ID 1027
#define MAIN_TOOLBAR_ID   1028
// --------------------------------------------------------------

// --------------------------------------------------------------
// Identification for event handlers, controls, and menu commands
// --------------------------------------------------------------
enum {
  // File function event handler IDs. File > Exit and Help > About
  // come from drdeskfw::MainFrame, so the IDs start after the
  // framework's IDs.
  DRAPP_FILE_BACKUP = drdeskfw::ID_USER_FIRST, // Make a backup copy of the open file 
  DRAPP_FILE_CLOSE,      // Close the open file
  DRAPP_FILE_COMPARE,    // Compare a file for error verification
  DRAPP_FILE_EXPORT,     // Export the open file to another format
  DRAPP_FILE_IMPORT,     // Import a formated file into this file
  DRAPP_FILE_MERGE,      // Merge a file of the same format 
  DRAPP_FILE_NEW,        // Create a new file
  DRAPP_FILE_OPEN,       // Open an existing file
  DRAPP_FILE_PROPERTIES, // Display the properties of this file
  DRAPP_FILE_REBUILD,    // Rebuild a damaged or corrupt file  
  DRAPP_FILE_SAVE,       // Save all changes to this file
  DRAPP_FILE_SAVEAS,     // Save this file as (or rename)
  DRAPP_FILE_TEMPLATE,   // Create an import/export template
  
  // Edit function event handler IDs
#ifdef __USE_CLIPBOARD_FUNCTIONS____
  DRAPP_EDIT_CUT,         // Cut data and paste to clipboard
  DRAPP_EDIT_COPY,        // Copy data to clipboard
  DRAPP_EDIT_PASTE,       // Paste data from clipboard
#endif
  DRAPP_EDIT_PREFERENCES, // Edit user preferences
  
  // Database function event handler IDs
  DRAPP_DATABASE_ADD,         // Add an object to the database
  DRAPP_DATABASE_CHANGE,      // Change an existing object in the database
  DRAPP_DATABASE_DELETE,      // Delete an object in the database
  DRAPP_DATABASE_DISPLAY,     // Display the database
  DRAPP_DATABASE_FIND,        // Search for an object in the database
  DRAPP_DATABASE_YES2B,       // Toggle Y/N options for an object
  DRAPP_DATABASE_YES2BALL,    // Toggle Y/N options for all objects
  DRAPP_DATABASE_YES2BNONE,   // Reset Y/N for all objects
  DRAPP_DATABASE_YES2BTOTAL,  // Display Y/N totals
  
  // Printing function event handler IDs
#ifdef __USE_MSW_PRINTING__
  DRAPP_PRINT_MSWPRINT,     // Print using the wxWidgets interface
  DRAPP_PRINT_MSWSETUP,     // wxWidgets printer setup
  DRAPP_PRINT_MSWPAGESETUP, // wxWidgets page setup
  DRAPP_PRINT_MSWPREVIEW,   // wxWidgets print preview
#endif

#ifdef __USE_POSTSCRIPT_PRINTING__
  DRAPP_PRINT_PSPRINT,      // Print to postscript printer
  DRAPP_PRINT_PSSETUP,      // Postscript printer setup
  DRAPP_PRINT_PSPAGESETUP,  // Postscript printer setup
  DRAPP_PRINT_PSPREVIEW,    // Postscript printer preview
  DRAPP_PRINT_LPFILE,       // Send formatted file to line printer
  DRAPP_PRINT_LPSETUP,      // Line printer setup
#endif

#ifdef __USE_TEXT_PRINTING__
  DRAPP_PRINT_ASPRINT,      // Print to ASCII text file
  DRAPP_PRINT_ASSETUP,      // ASCII text file printer setup
  DRAPP_PRINT_ASPAGESETUP,  // ASCII text file page setup
  DRAPP_PRINT_ASPREVIEW,    // ASCII text file preview
#endif

#ifdef __USE_HTM_PRINTING__
  DRAPP_PRINT_HTMPRINT,     // Print to HTML file
  DRAPP_PRINT_HTMSETUP,     // HTML printer setup
  DRAPP_PRINT_HTMPAGESETUP, // HTML page setup
  DRAPP_PRINT_HTMPREVIEW,   // HTML file preview
#endif
  
  // View function event handler IDs
  DRAPP_VIEW_CLEAR,        // Clear text window, cavas, or grid
  DRAPP_VIEW_ROWLABELS,    // View grid row labels
  DRAPP_VIEW_COLLABELS,    // View grid column labels
  DRAPP_VIEW_SPLITHOR,     // Split the frame horizontally
  DRAPP_VIEW_SPLITVER,     // Split the frame vertically
  DRAPP_VIEW_UNSPLIT,      // Remove the split
  DRAPP_VIEW_TOOLBAR,      // Toggle the tool bar
  DRAPP_VIEW_TOOLBAROR,    // Toggle the tool bar orientation

  // Extended view function event handler IDs
#ifdef __APP_DEBUG_VERSION__
  DRAPP_VIEW_CONFIG,       // View the program configuration
  DRAPP_VIEW_ACCESSRIGHTS, // View the users access rights
  DRAPP_VIEW_HISTORY,      // View the program's history file
  WXAPPFX_VIEW_CLEARHISTORY, // Clear the history file
  WXAPPFX_VIEW_LOGFILE,      // View the program's log file
  WXAPPFX_VIEW_CLEARLOGFILE, // Clear the log file
#endif
  
  // Extended help function event handler IDs
#ifdef __APP_DEBUG_VERSION__
  DRAPP_HELP_GUIVER,  // Display GUI library information
  DRAPP_HELP_DBVER,   // Display database library information
  DRAPP_HELP_SOCKVER, // Display socket library information
  DRAPP_HELP_THRVER,  // Display thread library information
#endif

#ifdef __DEMO_VERSION__
  DRAPP_HELP_PURCHASE, // Allow user to buy a retail version
#endif
  
  // Help function event handler IDs
  DRAPP_HELP_CONTACT,  // Display author contact information
  DRAPP_HELP_HOMEPAGE, // Display this program's WWW home page 
  DRAPP_HELP_ONLINE    // Invoke online help
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Program's configurable parameters
// --------------------------------------------------------------
class drappProgramConfig : public drdeskfw::ProgramConfig
{
public:
  drappProgramConfig();

public:
  int RememberProgramSettings; // True to retain the application parameters  
  int ViewStatusWindow;   // True if displaying the status windows
  int ViewRowLabels;      // True if displaying row labels
  int ViewColLabels;      // True if displaying column labels
  int ViewToolBar;        // True if displaying the toolbar
  int ToolBarOrientation; // Toolbar orientation, when displayed 
  int MainFrameXPosition;
  int MainFrameYPosition;
  int splitter_position;

  // Program settings
  int port_number;
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Application type
// --------------------------------------------------------------
class WinApp : public drdeskfw::App
{
protected:
  drdeskfw::ProgramConfig *CreateProgramConfig() override;
  drdeskfw::MainFrame *CreateMainFrame(drdeskfw::ProgramConfig *cfg) override;
  wxIconBundle GetAppIcons() override;
};
// --------------------------------------------------------------

// --------------------------------------------------------------
// Global variables
// --------------------------------------------------------------
extern drappProgramConfig *progcfg; // Program's configurable parameters
class MainFrame;
extern MainFrame *frame;              // Main window frame
// --------------------------------------------------------------

#include "m_split.h"  // SPlitter window
#include "m_frame.h"  // Main frame
#include "cengine.h"  // Communications engine

#endif // __WX_APP_FRAMEWORK__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
