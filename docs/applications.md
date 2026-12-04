# Sample applications

The sample applications show the drdeskfw framework at work, from the
smallest frame to MDI documents with printing and multi-threaded network
servers. Each one keeps its own code in its directory, is compiled
through its `drapp.cpp`, and links drdeskfw and DataReel with
`drdesk_add_app()`. See [Building](building.md) to build them and the
[drdeskfw developer guide](drdeskfw.md) for the classes they use.

| Application | Directory | Shows |
| --- | --- | --- |
| [drskel](#drskel) | `drskel` | The smallest application: frame, menus, status bar, splash screen |
| [drsplit](#drsplit) | `drsplit` | A splitter window with two text panes |
| [echoserv](#echoserv) | `echoserv` | A multi-threaded TCP echo server with a log window |
| [httpspy](#httpspy) | `httpspy` | A TCP/HTTP protocol spy with a hex dump of each request |
| [mdigrid](#mdigrid) | `mdigrid` | MDI documents with grids, CSV files, printing and page setup |
| [newapp](#newapp-template) | `templates/newapp` | The starting point for a new application |
| [sbrowser](#datareel-secure-browser) | `sbrowser` | The DataReel Secure Browser |

Every application has File > Exit (Alt+X) and Help > About (Ctrl+A) from
`drdeskfw::MainFrame` or `drdeskfw::MDIFrame`, a two pane status bar, and the
DataReel atom as its window icon. Each keeps a configuration file and a
log file, named by its `ProgramConfig`.

## drskel

The skeleton application: a `drdeskfw::App` with its own `ProgramConfig`,
the default `drdeskfw::MainFrame`, and a splash screen
(`bitmaps/datareel_logo.png`, returned by `GetSplashBitmap()`). It is
about 160 lines and shows the least an application has to write:

- `CreateProgramConfig()` returns the program's config class, which sets
  the program name, version, configuration file (`.drskelapp` on Linux,
  `drskelapp.ini` on Windows) and log file.
- `GetAppIcons()` returns `drdeskfw::DataReelIcons()`.
- `GetSplashBitmap()` names the splash image.

Start new work from [the newapp template](#newapp-template) rather than
from drskel: the template has the same structure with clear places for
application code.

## drsplit

A main frame holding a `wxSplitterWindow` with two read-only text
windows, a text window and a status window, split horizontally at a
position kept in the program config (`splitter_position`). The frame
overrides `CreateFrameWindows()` to build the splitter. It also has
handlers for splitting horizontally, vertically and unsplitting, with
update-UI handlers that enable only the choices that change the layout.
In a Debug build the status bar shows the sash position as it moves.

## echoserv

A multi-threaded echo server on TCP port 55507, built on the DataReel 7
`gxSocket` and C++ standard library threads. The main window shows the
server's log.

- The server thread listens on the port and accepts clients; each client
  gets its own thread, which reads up to 1500 bytes at a time and sends
  them straight back until the client closes the connection.
- Worker threads never touch a window: they hand text to the main thread
  with `drdeskfw::PostText()`.
- `OnCloseFrame()` stops the server on every close of the window (File >
  Exit, the window's close button, or SIGTERM on Linux): it stops
  accepting clients, wakes the blocked `Accept()` with a connection to
  itself and joins the thread. The server restarts on the same port at
  once.

Try it with `nc localhost 55507`: each line you type comes back.

## httpspy

The TCP Protocol Spy: a server on port 2073 (DataReel's registered port)
that shows each request it receives. Point a browser or any HTTP client
at `http://localhost:2073/`.

- Each request is shown twice in the split window: as text, and as a hex
  dump with the printable characters beside the bytes.
- The client gets a small test page back, and the connection is closed.
- The status window logs each client's address and port.
- The server thread is stopped and joined when the frame closes, so
  nothing writes to a window after it is gone.

It is useful for seeing exactly what a client sends: headers, line
endings and bodies.

## mdigrid

A multiple document (MDI) application built on `drdeskfw::MDIFrame` and
`drdeskfw::DocFrame`. Each document window holds a `drdeskfw::GridWindow`.

| Menu | Items |
| --- | --- |
| File | New Sample (Ctrl+N), Open CSV File (Ctrl+O), Close (Ctrl+W), Exit |
| View | Auto Size Columns, Colors (grid, text, labels, grid lines, skip lines, hyperlinks), Fonts (grid text, labels, hyperlinks), Status Window, Clear Status Window |
| Print | Print (Ctrl+P), Print Preview, Page Setup, Printer Setup |
| Help | About |

- New Sample makes a document with sample rows, including web link cells
  that open in the browser after asking.
- Open CSV File loads a comma-separated file with the column labels on
  the first line (quoted fields are not supported), showing a
  `drdeskfw::StatusPanel` progress dialog while it loads.
- Printing uses `drdeskfw::GridPrintout` with a page header, column labels
  and page numbers; Page Setup chooses paper, margins, fonts, header,
  footer and the columns to print.
- `mdigrid --test <directory>` renders a printed sample document to PNG
  files and exits, which checks printing without a printer.

## newapp template

`templates/newapp` is the starting point for a new application: copy the
directory, rename it, and add it to the top `CMakeLists.txt`. The
[new application template](../templates/newapp/README.md) page lists the steps, where
application code goes and how to make it a multiple document
application, and the [walkthrough in the developer
guide](drdeskfw.md#walkthrough-a-new-application-from-templatesnewapp)
builds one step by step.

## DataReel Secure Browser

The Secure Browser is also the example of building your own browser for
specialized web apps with DRDesk.

`sbrowser` is a locked-down browser for banking, credit card
and brokerage sites: a launcher with an icon per site, one process and
engine profile per site, host allow lists, a DataReel TLS check of each
site's certificate, a CVE check of the web engine, encrypted site data
and sign-in from an Encrypted Password Database. It is built only with
`DRDESK_SHARED_DATAREEL=ON` and the wxWidgets webview library. See
[its README](../sbrowser/README.md) for building, installing and settings,
and [the security design](../sbrowser/docs/security.md) for its threat model
and limits.
