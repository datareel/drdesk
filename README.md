# DataReel Desktop (DRDesk)

DataReel Desktop (DRDesk) is a GUI application framework and a set of
sample applications for Windows and Linux, based on wxWidgets and the
DataReel C/C++ API. You can also use it to build your own browser for
specialized web apps; the DataReel Secure Browser is the example. Its source
repository is `drdesk`.

## Documentation

| Guide | What it covers |
| --- | --- |
| [Building](docs/building.md) | Requirements, building on Linux and Windows, build options, how DataReel is built, troubleshooting |
| [drdeskfw developer guide](docs/drdeskfw.md) | The framework classes and hooks, grids and printing, threads, server shutdown, and a walkthrough for starting a new application |
| [Sample applications](docs/applications.md) | drskel, drsplit, echoserv, httpspy, mdigrid, the template and the Secure Browser |
| [New application template](templates/newapp/README.md) | Starting a new application from `templates/newapp` |
| [DataReel Secure Browser](sbrowser/README.md) | The DataReel Secure Browser, and its [security design](sbrowser/docs/security.md) |
| [Changelog](CHANGELOG.md) | What changed in each release |
| [AI-assisted guide](AGENTS.md) | For AI coding assistants, with the [task guides](docs/ai/README.md): the rules, approval and human-in-the-loop requirements, builds, upgrades, forks and support |

The same guides as HTML pages are in `docs/html` (open
`docs/html/index.html`); `python3 docs/bin/make_html_docs.py` writes them
again after a change to the Markdown.

## Layout

| Directory          | Contents                                              |
| ------------------ | ----------------------------------------------------- |
| `drdeskfw`           | Framework library shared by the applications          |
| `drskel`           | Minimal frame, menu, status bar and splash screen     |
| `drsplit`          | Splitter window sample                                |
| `echoserv`         | Multi-threaded echo server (port 55507) with a log window |
| `httpspy`          | TCP/HTTP protocol spy (port 2073) with a hex dump of requests |
| `mdigrid`          | MDI documents with a grid, printing and page setup    |
| `templates/newapp` | Starting point for a new application (see its README) |
| `sbrowser`         | DataReel Secure Browser: a locked-down browser for banking and brokerage sites (see its README; needs `DRDESK_SHARED_DATAREEL=ON`) |
| `cmake`            | `datareel.cmake`: builds DataReel for the applications |

`drdeskfw` is a static library (headers in `drdeskfw/include/drdeskfw`, sources
in `drdeskfw/src`) with the code every application used to carry a copy of:

| Class or function        | Purpose |
| ------------------------ | ------- |
| `drdeskfw::ProgramConfig`  | Program name, version, config and log file names, frame size. Applications derive their own class to set them and add fields. |
| `drdeskfw::App`            | `wxApp` that creates the config, shows the optional splash screen and creates the main frame |
| `drdeskfw::MainFrame`      | `wxFrame` with File > Exit, Help > About and a two pane status bar |
| `drdeskfw::TextWindow`     | Text control with key, text and mouse event handlers |
| `drdeskfw::PostText()`     | Appends text to a window from a worker thread through the main thread |
| `drdeskfw::MDIFrame`       | `wxMDIParentFrame` version of `MainFrame` with a status window, toolbar hook, and View and Print menus for the active document's grid |
| `drdeskfw::DocFrame`       | MDI document window holding a grid and its print settings |
| `drdeskfw::GridWindow`     | `wxGrid` with colors, fonts, alternate row ("skip line") colors and web link cells (`GridStyle`) |
| `drdeskfw::GridPrintout`   | Prints a grid with a page header, column labels and page numbers; `PrintGrid()`, `PreviewGrid()` and `PrinterSetup()` |
| `drdeskfw::PageSetupDialog`| Paper, margins, fonts, header and footer, and the columns to print |
| `drdeskfw::StatusFrame`    | Floating status window |
| `drdeskfw::StatusPanel`    | Progress dialog with a gauge, messages and Close |
| `drdeskfw::LaunchURL()`    | Opens web links (after asking) and documents (`StartDocument()`) |

Applications derive from `drdeskfw::App` and `drdeskfw::MainFrame` (or
`drdeskfw::MDIFrame`) and override their virtual hooks
(`CreateProgramConfig()`, `CreateMainFrame()`, `GetAppIcons()`,
`AddMenus()`, `CreateFrameWindows()`, `OnCloseFrame()` and others).
[docs/drdeskfw.md](docs/drdeskfw.md) describes them all. Each application
keeps its own code in its directory, compiled through its `drapp.cpp`,
and links the library with `drdesk_add_app()`.

## Requirements

- wxWidgets 3.2 or later (3.3.4 is the primary target; Windows builds are
  tested with 3.2.4)
- DataReel 7.0 or later source tree (tested with 7.5, the current stable
  release; also tested with 7.4): release tarballs at <https://datareel.com/downloads/datareel/>.
  DataReel 6.x is not supported.
- CMake 3.16 or later and a C++17 compiler (GCC 9 or later, Visual Studio
  2022 or 2026)
- Linux: the GTK 3 and OpenSSL development packages

## Quick start (Linux)

With DataReel unpacked in `../datareel`, next to this repository:

```sh
cmake -S . -B build
cmake --build build -j
```

The applications are in `build/<app>/`. [Building](docs/building.md) has
the Windows steps, the build options, how DataReel is built for the
applications, and troubleshooting.

## License

GNU Lesser General Public License version 3 or later, the same license
as DataReel 7.4 and 7.5. See `LICENSE`.

Copyright (c) 2001-2026 DataReel Software Development.

## Trademarks

wxWidgets is a trademark of its owners. DataReel Desktop is based on wxWidgets and is not affiliated with or endorsed by the wxWidgets project.
