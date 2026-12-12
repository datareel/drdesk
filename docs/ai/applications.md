# Writing applications with drdeskfw

drdeskfw is the DR Desktop framework library: the application, frame,
grid, printing and status classes every DR Desktop program shares. The
full guide is `docs/drdeskfw.md`; the template is `templates/newapp`.
Follow `AGENTS.md`: a person approves every change (section 0).

## A new application in six steps

1. Copy the template next to the other applications:
   `cp -r templates/newapp myapp`.
2. In `myapp/CMakeLists.txt`, rename the target:
   `drdesk_add_app(myapp SOURCES drapp.cpp)`.
3. Add `add_subdirectory(myapp)` to the top-level `CMakeLists.txt`.
4. In the `drappProgramConfig` constructor in `myapp/drapp.cpp`, set
   `ProgramName`, `VersionString`, `VersionNumber`, `envSetting`, the
   config and log file names and the frame size.
5. For the program's own icon, replace `icons/drapp.ico` and return its
   PNG images from `GetAppIcons()` with `drdeskfw::IconBundleFromPNG()`.
6. Build with `cmake -S . -B build && cmake --build build`.

## Where the code goes

Derive from `drdeskfw::App` and `drdeskfw::MainFrame` and override the
hooks; do not change the framework for one application.

| Hook | Use |
| --- | --- |
| `App::CreateProgramConfig()` | Return the application's config class |
| `App::CreateMainFrame()` | Return the main frame |
| `App::CreateMDIFrame()` | Return an MDI frame instead (several documents) |
| `App::GetAppIcons()` | The frame icons |
| `App::GetSplashBitmap()` | A PNG in `bitmaps/` for a splash screen |
| `MainFrame::AddFileMenuItems()`, `AddMenus()`, `AddHelpMenuItems()` | Menus |
| `MainFrame::CreateFrameWindows()` | Windows, panels, and starting services |
| `MainFrame::OnExitProgram()` | Stop services before File > Exit |
| `MainFrame::OnCloseFrame()` | Stop and join server threads whenever the frame closes |
| `MainFrame::GetAboutText()` | The Help > About text |

## Rules

- Menu and control IDs start at `drdeskfw::ID_USER_FIRST`.
- Worker threads never call wxWidgets GUI functions. Use
  `drdeskfw::PostText()` to add text to a window from a thread.
- Server threads are stopped and joined in `OnCloseFrame()`, which runs
  for File > Exit, the window manager and SIGTERM on Linux
  (`docs/drdeskfw.md`, "Server threads and shutdown"; `echoserv` is the
  example).
- Grids use `drdeskfw::GridWindow` and print with `GridPrintout`,
  `PrintGrid()` and `PageSetupDialog`; `mdigrid --test <folder>` checks
  printing without a printer.
- Web links open through `drdeskfw::LaunchURL()`, which asks first.
- Network code uses DataReel 7's TLS classes (no plain text protocols).
  Database code follows DataReel's own `AGENTS.md`: fixed-size records,
  check every return value, `gxdJournal` for writes that must survive a
  crash, and the same `DATAREEL_64BIT_DATABASE` setting as the files.
- Keep the LGPL header in each new file, with the date of the change.

## The samples

| Sample | Shows |
| --- | --- |
| `drskel` | Frame, menus, status bar and splash screen |
| `drsplit` | A splitter window |
| `echoserv` | A multi-threaded TLS-ready server with a log window and clean shutdown |
| `httpspy` | A protocol spy with a hex dump |
| `mdigrid` | MDI documents with grids, printing and page setup |
| `sbrowser` | A complete product: the DataReel Secure Browser |
