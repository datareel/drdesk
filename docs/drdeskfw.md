# drdeskfw developer guide

drdeskfw is the DataReel Desktop (DRDesk) application framework library, based
on wxWidgets. It holds
the code that every GUI application in this repository shares: the
application class, the program configuration, the main frame, MDI
documents with grids, grid printing, status windows and a thread safe way
to write text to a window. Applications derive from its classes and
override virtual hooks; they do not copy framework code.

- Headers: `drdeskfw/include/drdeskfw/` (include `"drdeskfw/drdeskfw.h"` for all of them)
- Sources: `drdeskfw/src/`
- CMake target: `drdeskfw` (static), linked by every application through
  `drdesk_add_app()`, which also links DataReel (`drdesk_datareel`) and wxWidgets
- Namespace: `drdeskfw`
- Requirements: wxWidgets 3.2 or later (3.3.4 is the primary target),
  DataReel 7.0 or later, C++17

## Contents

1. [Classes at a glance](#classes-at-a-glance)
2. [The application lifecycle](#the-application-lifecycle)
3. [App](#app)
4. [ProgramConfig](#programconfig)
5. [MainFrame and MDIFrame](#mainframe-and-mdiframe)
6. [DocFrame](#docframe)
7. [GridWindow and GridStyle](#gridwindow-and-gridstyle)
8. [Printing: PrintSettings, GridPrintout and PageSetupDialog](#printing-printsettings-gridprintout-and-pagesetupdialog)
9. [StatusFrame and StatusPanel](#statusframe-and-statuspanel)
10. [TextWindow](#textwindow)
11. [Threads and PostText()](#threads-and-posttext)
12. [Server threads and shutdown](#server-threads-and-shutdown)
13. [StartDocument() and LaunchURL()](#startdocument-and-launchurl)
14. [Menu and control IDs](#menu-and-control-ids)
15. [Walkthrough: a new application from templates/newapp](#walkthrough-a-new-application-from-templatesnewapp)

## Classes at a glance

| Header | Class or function | What it is |
| --- | --- | --- |
| `winapp.h` | `App` | `wxApp` that creates the config, the optional splash screen and the main frame |
| `p_config.h` | `ProgramConfig` | Program name, version, file names and frame size |
| `m_frame.h` | `MainFrame` | Single window main frame: File > Exit, Help > About, status bar |
| `mdiframe.h` | `MDIFrame` | MDI main frame: the same plus a status window, toolbar, and grid View and Print menus |
| `docframe.h` | `DocFrame` | MDI document window holding a `GridWindow` and its `PrintSettings` |
| `gridwin.h` | `GridWindow`, `GridStyle` | `wxGrid` with colors, fonts, skip lines and web link cells |
| `printing.h` | `PrintSettings`, `GridPrintout`, `PrintGrid()`, `PreviewGrid()`, `PrinterSetup()` | Grid printing and print preview |
| `pagesetup.h` | `PageSetupDialog` | Page setup for grid printing |
| `statframe.h` | `StatusFrame` | Floating status window |
| `statpanel.h` | `StatusPanel` | Progress dialog with a gauge, messages and Close |
| `textwin.h` | `TextWindow` | `wxTextCtrl` with key, text and mouse handlers |
| `posttext.h` | `PostText()` | Writes text to a window from any thread |
| `launch.h` | `StartDocument()`, `LaunchURL()`, `IsHyperlink()` | Opens documents and web links |
| `wx_incs.h` | | The wxWidgets headers the library uses |

## The application lifecycle

`App::OnInit()` runs these steps. The names in bold are hooks an
application overrides.

1. **`App::CreateProgramConfig()`** returns the application's
   `ProgramConfig`. `App` owns it (`std::unique_ptr`) for the life of the
   program.
2. `ProgramConfig::Init()` sets the working directory and finds the
   config file.
3. On Linux and other Unix systems, a SIGTERM handler is installed (see
   [Server threads and shutdown](#server-threads-and-shutdown)).
4. **`App::GetSplashBitmap()`**: if it returns a file name, the splash
   screen is shown.
5. **`App::CreateMDIFrame()`**: if it returns a frame, that is the main
   window. Otherwise **`App::CreateMainFrame()`** creates a `MainFrame`.
6. **`App::GetAppIcons()`** sets the frame icons (the DataReel atom by default).
7. `InitFrame()` builds the frame and calls the frame hooks in this order:
   **`AddHelpMenuItems()`**, **`AddFileMenuItems()`**, **`AddMenus()`**,
   the status bar, (`MDIFrame` only) **`AddToolBarTools()`** and the
   status window, and finally **`CreateFrameWindows()`**.
8. The frame is shown and the wxWidgets main loop runs.

When the program ends:

- File > Exit calls **`OnExitProgram()`** and then closes the frame.
- Every close of the frame (File > Exit, the window manager's close
  button, or SIGTERM on Unix) calls **`OnCloseFrame()`** before the frame
  and its windows are destroyed. Stop server threads here.

Frames are built in two steps (the constructor, then `InitFrame()`)
because a C++ constructor cannot call a derived class's override. Do not
build menus or windows in your frame's constructor; use the hooks.
`DocFrame` works the same way with `InitDocument()`.

## App

```cpp
class WinApp : public drdeskfw::App
{
protected:
  drdeskfw::ProgramConfig *CreateProgramConfig() override;
  drdeskfw::MainFrame *CreateMainFrame(drdeskfw::ProgramConfig *cfg) override;
  wxIconBundle GetAppIcons() override; // optional
  wxString GetSplashBitmap() override; // optional
};

IMPLEMENT_APP(WinApp)
```

| Hook | Default | Override to |
| --- | --- | --- |
| `CreateProgramConfig()` | a plain `ProgramConfig` | return your config class |
| `CreateMainFrame(cfg)` | a plain `MainFrame` | return your frame class |
| `CreateMDIFrame(cfg)` | `nullptr` | return an `MDIFrame` for a multiple document application |
| `GetAppIcons()` | the DataReel atom | return your own icons with `IconBundleFromPNG()` |
| `GetAppIcon()` | no icon | older programs: return `wxICON(name)` |
| `GetSplashBitmap()` | no splash | return a PNG file name |

### Program icons

The window icon is a `wxIconBundle` of several sizes, so the title bar,
the task bar, the dock and Alt+Tab each get a sharp image. The default
`GetAppIcons()` returns `drdeskfw::DataReelIcons()` (`drdeskfw/appicon.h`),
the DataReel atom at 16, 24, 32, 48, 64 and 128 pixels, made from
`icons/datareel_icon.svg`. A program that overrides the older
`GetAppIcon()` gets that one icon instead.

For a program with its own icon, compile its PNG files into the program
and return them:

```cpp
#include "drdeskfw/appicon.h"
#include "icons/myicon_png.h"  // xxd -i myicon_16.png myicon_32.png ...

wxIconBundle WinApp::GetAppIcons()
{
  static const drdeskfw::PNGImage pngs[] = {
    { myicon_16_png, myicon_16_png_len },
    { myicon_32_png, myicon_32_png_len },
  };
  return drdeskfw::IconBundleFromPNG(pngs, WXSIZEOF(pngs));
}
```

The program's file icon in Windows Explorer is separate: it is the first
icon in the `.rc` file (`icons/drapp.ico`, with 16 to 256 pixel
images). The applications here use the atom in both places, and the
Secure Browser uses a globe (`icons/browser_icon.svg`).

The splash bitmap is looked for in `bitmaps/` next to the executable and
then in `../bitmaps`. If neither exists, no splash is shown.
`App::GetConfig()`, `App::GetMainFrame()` and `App::GetMDIFrame()` return
the objects created above. You can also override `OnInit()`: call
`drdeskfw::App::OnInit()` first (the `mdigrid` sample does this to handle
its `--test` option).

## ProgramConfig

`ProgramConfig` holds the settings every application has. Derive a class,
set the values in its constructor and add your own fields:

```cpp
class drappProgramConfig : public drdeskfw::ProgramConfig
{
public:
  drappProgramConfig()
  {
    ProgramName = "My Application";  // window title, status text, About
    VersionString = "1.0";
    VersionNumber = 1.0;
    envSetting = "MYAPP";            // environment variable naming the config file
    default_cfgFile = cfgFile = ".myapp";
    default_logFile = logFile = "myapp.log";
    MainFrameWidth = default_MainFrameWidth = 800;
    MainFrameHeight = default_MainFrameHeight = 600;
  }
  int port_number = 2073;            // an application setting
};
```

`Init(argc, argv)` sets `workDir` to the current directory and `cfgFile`
to the file named by the `envSetting` environment variable, or to
`default_cfgFile` in the current directory. Override it to read
command-line arguments or a config file.

The frames receive the config as a `ProgramConfig *` (`config` member,
`GetConfig()`). To reach your own fields, keep a typed pointer when you
create the config, as `drsplit` and `httpspy` do with their global
`progcfg`.

## MainFrame and MDIFrame

Use `MainFrame` for a single window application and `MDIFrame` for an
application with several document windows. Both take the program config
and use `ProgramName`, `MainFrameWidth` and `MainFrameHeight` for the
title and size.

Both have the same hooks:

| Hook | Called | Use |
| --- | --- | --- |
| `AddFileMenuItems(wxMenu *)` | while the File menu is built | add items ahead of Exit |
| `AddMenus(wxMenuBar *)` | after File is added | add menus between File and Help |
| `AddHelpMenuItems(wxMenu *)` | while the Help menu is built | add items ahead of About |
| `CreateFrameWindows()` | after menus and status bar | create windows, open documents, start services |
| `OnExitProgram()` | File > Exit, before closing | work that only applies to File > Exit |
| `OnCloseFrame()` | every close of the frame | stop and join server threads |
| `GetAboutText()` | Help > About | change the About text |

The status bar has two panes; the first shows `ProgramName`.

`MDIFrame` adds:

- `AddToolBarTools(wxToolBar *)`: add tools and return true for a
  toolbar. The default returns false (no toolbar). `RecreateToolBar()`
  rebuilds it, and View > Toolbar hides and shows it.
- `CreateViewMenu()` and `CreatePrintMenu()`: return the grid View menu
  (row and column labels, grid lines, skip lines, cell overflow, auto
  size, the grid colors and fonts, the status window and the toolbar) and
  the Print menu (Print, Print Preview, Page Setup, Printer Setup). Add
  them in `AddMenus()`:

  ```cpp
  void MainFrame::AddMenus(wxMenuBar *menuBar)
  {
    menuBar->Append(CreateViewMenu(), "&View");
    menuBar->Append(CreatePrintMenu(), "&Print");
  }
  ```

  The commands work on the active document's grid and are disabled when
  no document is open.
- `AddDocument(DocFrame *)` shows a new document, `ActiveDocument()`
  returns the active one.
- `GetStatusFrame()` and `WriteStatus(message)` use the status window.

wxWidgets adds the Window menu of an MDI frame. On Linux (wxGTK) MDI
documents are shown as tabs.

## DocFrame

A `DocFrame` is an MDI child window that holds a `GridWindow` and its own
`PrintSettings`. Derive a class and load the document in `LoadDocument()`:

```cpp
class CSVDocument : public drdeskfw::DocFrame
{
public:
  CSVDocument(wxMDIParentFrame *parent, const wxString &file_name);

protected:
  void LoadDocument() override; // fill grid, for example with LoadTable()
};

// in the MDIFrame:
AddDocument(new CSVDocument(this, path));
```

| Hook | Default | Use |
| --- | --- | --- |
| `CreateGrid()` | a `GridWindow` | return your own `GridWindow` subclass |
| `LoadDocument()` | nothing | fill the grid |
| `OnCellDoubleClick(row, col)` | opens web links with `LaunchURL()` | handle double clicks |
| `CanCloseDocument()` | true | return false to keep the document open (for example after asking to save) |

`GetDocumentName()` and `SetDocumentName()` set the window title and the
name printed in the page header. `GetGrid()` and `GetPrintSettings()`
return the grid and the document's print settings.

## GridWindow and GridStyle

`GridWindow` is a `wxGrid` with the display settings of the Encrypted
Password Database grid, held in a `GridStyle`:

| `GridStyle` field | Default |
| --- | --- |
| `background`, `text` | white, black |
| `label_background`, `label_text` | wxWidgets default |
| `grid_lines` | black |
| `skip_lines` | 254, 255, 206 (light yellow, every other row) |
| `hyperlink` | blue |
| `text_font`, `label_font`, `hyperlink_font` | wxWidgets default |
| `view_skip_lines`, `view_grid_lines`, `view_row_labels`, `view_col_labels`, `cell_overflow` | true |

An invalid color or font (`wxNullColour`, `wxNullFont`) keeps the wxGrid
default.

- `Style()` returns the settings, `SetStyle()` replaces and applies them.
- `ApplyStyle()` applies them to every row and cell. Call it after adding
  rows or changing values, so the skip line colors and link cells are
  updated (`LoadTable()` and `DocFrame::InitDocument()` call it).
- `ShowRowLabels()`, `ShowColLabels()`, `ShowGridLines()`,
  `ShowSkipLines()`, `SetCellOverflow()` change one setting.
- `AutoSizeAll()` sizes the columns to their contents.
- `LoadTable(labels, rows)` replaces the contents with column labels and
  rows of values.
- `IsHyperlinkCell(row, col)` is virtual; the default treats `http://`
  and `https://` values as links.
- `IsEmptyRow(row)` is true if every cell in the row is empty.

## Printing: PrintSettings, GridPrintout and PageSetupDialog

`GridPrintout` prints any `wxGrid` as a table:

- page header: the document name on the left and the date and time on
  the right, or the name centered when the date is off
- the column labels in bold with a line under them
- the rows, with lines between them and optional `(n)` row numbers
- page footer: `Page n of N`, or a custom footer in which `$n` is the
  page number and `$ln` the last page

Column widths come from the grid, so the printout looks like the screen.
Columns wider than the page are scaled down to fit. Cell text keeps the
grid's text color, so links print in the link color. The page is laid
out with the wxWidgets 3 page mapping functions, which work the same on
Windows, Linux and macOS.

`PrintSettings` holds the choices. Each `DocFrame` has its own.

| Field | Default |
| --- | --- |
| `orientation` | 0 (landscape); 1 is portrait |
| `paper_code` | 0 (Letter); 1 Legal, 2 Tabloid, 3 A3, 4 A4 |
| `font_size`, `font_code` | 9 point, 0 (Swiss) |
| `left_margin`, `right_margin`, `top_margin`, `bottom_margin` | 13, 13, 25, 25 millimetres |
| `print_grid_lines`, `print_grid_labels` | true |
| `print_row_numbers` | false |
| `skip_empty_rows` | true |
| `print_header`, `print_time_date`, `print_footer` | true |
| `document_name`, `footer_text` | the document name, empty |
| `header_font`, `footer_font`, `header_color`, `footer_color` | defaults |
| `print_columns` | empty (print every column) |
| `print_data` | the `wxPrintData` (printer, paper, orientation) kept for the session |

Functions:

```cpp
drdeskfw::PrintGrid(parent, grid, settings, title);   // print dialog, then print
drdeskfw::PreviewGrid(parent, grid, settings, title); // print preview frame
drdeskfw::PrinterSetup(parent, settings);             // choose the printer
```

wxWidgets 3 has no separate printer setup dialog, so `PrinterSetup()`
shows the print dialog and keeps its choices without printing.

`PageSetupDialog` edits a copy of a `PrintSettings`, with Page (paper,
orientation, font, margins), Grid, Header and Footer, and Columns tabs.
The Columns tab lists the grid's column labels.

```cpp
drdeskfw::PageSetupDialog dialog(this, doc->GetPrintSettings(), doc->GetGrid());
if(dialog.ShowModal() == wxID_OK) doc->GetPrintSettings() = dialog.GetSettings();
```

`MDIFrame`'s Print menu does all of this for the active document. To
print something other than the cell values, derive from `GridPrintout`
and override `GetCellText(row, col)`.

`mdigrid --test <directory>` renders the printed pages of a sample
document to PNG files without a printer or a desktop. It is a useful
check after changing the printing code.

## StatusFrame and StatusPanel

`StatusFrame` is a floating frame with a read only text window.
`MDIFrame` creates one; View > Status Window shows it. Closing it hides
it. `WriteMessage()` appends a line and `Clear()` empties it; both are for
the main thread. A worker thread uses `PostText()` with
`GetTextWindow()`.

`StatusPanel` is a progress dialog with a gauge, a message window and a
Close button:

```cpp
drdeskfw::StatusPanel progress(this, "Loading");
progress.ShowPanel();
progress.SetRange(lines);
for(size_t n = 0; n < lines && !progress.IsCancelled(); n++) {
  // ... work ...
  progress.SetProgress((int)n);
  wxYield();
}
progress.ClosePanel();
```

Pressing Close sets `IsCancelled()`, which a long operation checks
between steps.

## TextWindow

`TextWindow` is a `wxTextCtrl` with `OnKeyDown()`, `OnKeyUp()`,
`OnChar()`, `OnText()` and `OnMouseEvent()` handlers for applications to
fill in. Key events are passed on. Mouse motion, enter, leave and button
events are passed on, but drag and wheel events are not; this is the
original behavior and may change.

## Threads and PostText()

wxWidgets 3 does not allow GUI calls from worker threads, and wxGTK3
crashes if a thread writes to a window. The rule is:

> A worker thread never calls a wxWidgets window function. It passes text
> to the main thread with `drdeskfw::PostText(window, text)`.

`PostText()` uses `CallAfter()`, so the text is appended by the main
thread when it next handles events. It does nothing if the window
pointer is null.

A thread can outlive the window it writes to. Before the window is
destroyed, stop the thread or stop it from writing. echoserv clears its
status window pointer under its display lock, and httpspy's
`PostToWindow()` checks a flag that `CloseWindowOutput()` sets, both
from `OnCloseFrame()`.

Use `std::thread`, `std::mutex` and `std::atomic` for threads; DataReel 7
removed its own thread classes.

## Server threads and shutdown

A server thread blocked in `gxSocket::Accept()` cannot be canceled. To
stop it:

1. Set the thread's stop flag (`std::atomic<bool>`).
2. Connect to the server's own port to wake up `Accept()`.
3. Check the flag after `Accept()` returns, and leave the loop.
4. Join the thread.

Do this in the frame's `OnCloseFrame()` hook, so it runs for every way
the program can close. `echoserv` (`ServerThread::StopServer()`) and
`httpspy` (`MainFrame::StopServer()`) are the examples. A `std::thread`
that is still running when it is destroyed ends the program, so stop it
in the destructor as well.

The servers restart on the same port at once: DataReel 7's
`gxSocket::Listen()` sets `SO_REUSEADDR`.

**SIGTERM.** On Linux and other Unix systems, `App` closes the main frame
when the program receives SIGTERM, so `OnCloseFrame()` runs and server
threads are stopped and joined, and the program exits with status 0.
The signal handler only sets a flag; a 250 ms timer in the main thread
checks it and closes the frame. (`wxApp::SetSignalHandler()` did not wake
an idle wxGTK event loop, so the first signal could be lost.) SIGKILL
cannot be handled.

## StartDocument() and LaunchURL()

- `IsHyperlink(text)`: true for `http://` and `https://` text.
- `LaunchURL(url, parent, confirm)`: opens an http or https link in the
  default browser after asking the user (unless `confirm` is false). It
  refuses links with spaces or control characters and never passes the
  text to a shell.
- `StartDocument(document_name, app_name)`: opens a document with the
  default application for its type, or with `app_name`, which is run
  without a shell.

## Menu and control IDs

The library uses IDs from `wxID_HIGHEST + 1` to `wxID_HIGHEST + 99`
(`ID_FILE_EXIT`, `ID_HELP_ABOUT`, the `ID_VIEW_*` and `ID_PRINT_*` IDs
in `mdiframe.h` and the page setup dialog's IDs). Start your own IDs at
`drdeskfw::ID_USER_FIRST`:

```cpp
enum {
  MYAPP_FILE_NEW = drdeskfw::ID_USER_FIRST,
  MYAPP_FILE_OPEN
};
```

Your frame's event table chains to the library frame's table:
`BEGIN_EVENT_TABLE(MainFrame, drdeskfw::MainFrame)`.

## Walkthrough: a new application from templates/newapp

`templates/newapp` is a minimal application on drdeskfw: a frame with File,
View and Help menus, a status bar and a `TextWindow`. It is built with
the other applications, so it always compiles.

1. **Copy it** next to the other applications:

   ```sh
   cp -r templates/newapp inventory
   ```

2. **Name the target.** In `inventory/CMakeLists.txt` change `newapp` to
   `inventory`:

   ```cmake
   drdesk_add_app(inventory SOURCES drapp.cpp)
   ```

3. **Add it to the build.** In the top-level `CMakeLists.txt`, after the
   other applications:

   ```cmake
   add_subdirectory(inventory)
   ```

4. **Set the program identity.** In the `drappProgramConfig`
   constructor in `drapp.cpp`, set `ProgramName`, `VersionString`,
   `VersionNumber`, `envSetting`, the config and log file names and the
   frame size.

5. **Icon.** The template uses the DataReel atom. For another icon, put
   it in `icons/drapp.ico` (the Windows .exe icon) and return its PNG
   images from `GetAppIcons()` (see [Program icons](#program-icons)).

6. **Add menus and windows.** The template's `MainFrame` shows the
   pattern: IDs from `drdeskfw::ID_USER_FIRST`, an event table chained to
   `drdeskfw::MainFrame`, menus added in `AddMenus()` and windows created in
   `CreateFrameWindows()`.

7. **For several documents**, return an `MDIFrame` subclass from
   `CreateMDIFrame()` instead, add `CreateViewMenu()` and
   `CreatePrintMenu()` in `AddMenus()`, and open `DocFrame` subclasses
   with `AddDocument()`. The `mdigrid` sample is a complete example.

8. **For a server**, start the thread in `CreateFrameWindows()`, write to
   windows only with `PostText()`, and stop and join the thread in
   `OnCloseFrame()` (see [Server threads and shutdown](#server-threads-and-shutdown)).

9. **Build and run:**

   ```sh
   cmake -S . -B build
   cmake --build build -j
   ./build/inventory/inventory
   ```

   On Windows the program is `build\inventory\Release\inventory.exe`.

More application code can be listed in `CMakeLists.txt` after
`drapp.cpp`, or included at the end of `drapp.cpp` as the older
applications do.
