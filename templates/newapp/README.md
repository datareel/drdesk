# New application template

A minimal GUI application built on the drdeskfw framework library. It has
a main frame with File, View and Help menus, a status bar and a text
window. Copy it to start a new application.

| File | Contents |
| --- | --- |
| `drapp.h` | Window and menu IDs, the config, main frame and application classes |
| `drapp.cpp` | The program name, version and file names, the frame's menus and windows, and `IMPLEMENT_APP()` |
| `drapp.rc` | Windows resources: the `drapp` icon and the wxWidgets resources |
| `icons/` | `drapp.ico`, the Windows .exe icon (the DataReel atom) |
| `CMakeLists.txt` | `drdesk_add_app(newapp SOURCES drapp.cpp)` |

## Starting a new application

1. Copy the directory next to the other applications, for example:

   ```
   cp -r templates/newapp myapp
   ```

2. In `myapp/CMakeLists.txt`, change the target name `newapp` to `myapp`.
   This is the name of the executable.

3. In the top-level `CMakeLists.txt`, add the directory after the other
   applications:

   ```cmake
   add_subdirectory(myapp)
   ```

4. In the `drappProgramConfig` constructor in `myapp/drapp.cpp`, set
   `ProgramName` (the window title, status text and About box),
   `VersionString` and `VersionNumber`, `envSetting`, the default config
   and log file names, and the frame size.

5. The window icon is the DataReel atom (`GetAppIcons()` returns
   `drdeskfw::DataReelIcons()`). For the new application's own icon,
   replace `icons/drapp.ico` and return its PNG images from
   `GetAppIcons()` with `drdeskfw::IconBundleFromPNG()` (`docs/drdeskfw.md`,
   "Program icons").

6. Build as usual:

   ```
   cmake -S . -B build
   cmake --build build
   ```

## Where application code goes

`drdeskfw::App` and `drdeskfw::MainFrame` call virtual hooks that the
application overrides:

| Hook | Use |
| --- | --- |
| `App::CreateProgramConfig()` | Return the application's config class |
| `App::CreateMainFrame()` | Return the application's main frame |
| `App::CreateMDIFrame()` | Return an MDI main frame instead (applications with several documents) |
| `App::GetAppIcons()` | Return the frame icons (the DataReel atom by default) |
| `App::GetSplashBitmap()` | Return a PNG name in `bitmaps/` to show a splash screen |
| `MainFrame::AddFileMenuItems()` | Add File menu items ahead of Exit |
| `MainFrame::AddMenus()` | Add menus between File and Help |
| `MainFrame::AddHelpMenuItems()` | Add Help menu items ahead of About |
| `MainFrame::CreateFrameWindows()` | Create windows and panels and start services |
| `MainFrame::OnExitProgram()` | Stop services before File > Exit closes the frame |
| `MainFrame::OnCloseFrame()` | Stop and join server threads whenever the frame closes (File > Exit, the window manager, or SIGTERM on Linux) |
| `MainFrame::GetAboutText()` | Change the Help > About text |

Menu and control IDs start at `drdeskfw::ID_USER_FIRST`. Worker threads
must not call wxWidgets GUI functions; use `drdeskfw::PostText()` to add
text to a window from a thread.

## Applications with several documents

An application with several document windows returns a
`drdeskfw::MDIFrame` from `App::CreateMDIFrame()` instead of a
`MainFrame`. Each document is a `drdeskfw::DocFrame` that holds a
`drdeskfw::GridWindow` and its own print settings; the frame's
`AddDocument()` shows it. `MDIFrame` has the same hooks as `MainFrame`
plus `AddToolBarTools()`, and its `CreateViewMenu()` and
`CreatePrintMenu()` add the grid display and printing menus. The
`mdigrid` sample shows all of this.

## Where the old framework modules went

The old `drapp` template had a placeholder file for each part of an
application. The parts that every application needs are now drdeskfw
classes:

| Old module | Now |
| --- | --- |
| `p_config` | `drdeskfw::ProgramConfig` |
| `winapp` | `drdeskfw::App` |
| `m_frame`, `statbar` | `drdeskfw::MainFrame` or `drdeskfw::MDIFrame` |
| `m_tbar` | `MDIFrame::AddToolBarTools()` |
| `m_doc` | `drdeskfw::DocFrame` |
| `m_grid` | `drdeskfw::GridWindow` and `GridStyle` |
| `mswprint` | `drdeskfw::GridPrintout`, `PrintGrid()`, `PreviewGrid()`, `PrinterSetup()` |
| `mswpage` | `drdeskfw::PageSetupDialog` |
| `st_frame` | `drdeskfw::StatusFrame` |
| `st_panel` | `drdeskfw::StatusPanel` |
| `startdoc` | `drdeskfw::StartDocument()` and `LaunchURL()` |
| `m_text` | `drdeskfw::TextWindow` |
| `m_thread`, `g_thread` | `std::thread` and `drdeskfw::PostText()` |

The PostScript, text, HTML and line printer modules (`psprint`,
`pspage`, `txtprint`, `htmprint`, `lprinter`, `lp_panel`) are not
carried over: `GridPrintout` prints through wxWidgets on every
platform. The other placeholders (panels, dialogs, import and export,
database functions) are application specific and belong in each
application.

Further source files can be listed in `CMakeLists.txt` after
`drapp.cpp`, or included at the end of `drapp.cpp` like the other
applications do.
