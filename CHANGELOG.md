# Changelog

The wxWidgets modernization of DataReel Desktop was done in phases in
October 2026. Each phase was reviewed on a branch on the DataReel git
server before it was merged.

## 2.1.0 (in development)

- Version 2.1.0 started (12/11/2026) for bug fixes and feature
  updates after 2.0.0.
- AI-assisted guide (12/11/2026): `AGENTS.md` (with `CLAUDE.md` and
  `GEMINI.md`, which import it), task guides in `docs/ai/`, and
  `llms.txt` and `llms-full.txt` written by `docs/bin/make_ai_docs.py`.
  Use requires written approval under the organization's AI usage
  policy, approved enterprise AI models and a person approving every
  step.
- Secure Browser: a download that the page makes itself (a statement
  saved through a `blob:` address, as Chase does) was refused with
  "blocked (no host): the address could not be read" (12/19/2026). It
  is now allowed when the site allows downloads and the `blob:` address
  names the site's own https origin (an allowed host, port 443); `data:`
  addresses stay refused. A refused address now says what kind it was.

## 2.0.0 (2026-12-11)

- Packages 2.0.0-5 (12/12/2026): the AI-assisted guide is added to the
  2.0.0 release (AGENTS.md, docs/ai, llms.txt, llms-full.txt). The RPM
  installs AGENTS.md and docs/ai in /opt/drdesk/docs and the Windows
  setup in its docs folder. The programs are unchanged from 2.0.0-4.
- Secure Browser: spell checking per site (12/11/2026). `spell_check`
  (Site Settings > Features, off by default, on in the Claude Code
  site) checks spelling on the computer with the system's hunspell
  dictionaries on Linux and shows up to 5 suggestions in the right-click
  menu, never "Learn Spelling". WebView2 on Windows checks spelling
  itself and has no switch. sbpolicy 1.5.2.

- Secure Browser fixes from RHEL 10 testing (12/05/2026): a site no
  longer closes when a page opens a pop-up (WebKitGTK 2.54 aborted on
  wxWidgets 3.2's answer); with `allow_popups` the pop-up gets a small
  window of its own on Linux, related to the site's view so sign-in
  pop-ups (Continue with Google) work. The right-click menu is back with
  only its editing items, Site > Find in Page (Ctrl+F, F3) finds text,
  sign-in fill reaches fields inside web components (Chase), and the
  Claude Code site allows claude.ai's hCaptcha browser check frames
  and Google's accounts.youtube.com frame, and the frames artifacts and
  connector views load from (`*.claudeusercontent.com`,
  `*.claudemcpcontent.com`). A default site the user has
  not changed now follows a changed default in a later release
  (sbpolicy 1.5.1, 296 checks). On Linux the windows are named
  drdesk-sbrowser, so the taskbar shows the browser's icon.

- Secure Browser: Claude Code site (12/04/2026). The browser ships a
  default site for Claude Code on the web, its Remote Control sessions
  and Claude chats (`sbrowser/config/default-sites/claude-code.site`),
  which the launcher adds to the user's sites once (not with an
  administrator's `sites_dir` or `lock_sites`; a removed default is not
  added again). Sites can keep a Recent menu of their last pages
  (`recent_pages`, `recent_paths`, Site Settings > Links), kept with the
  site's encrypted data, so a Claude Code session can be reopened after
  a restart. sbpolicy 1.5.0: `SeedDefaultSites()` and the recent page
  functions, with 71 new checks (273 in all). The hosts, settings and
  security tradeoffs are in `sbrowser/docs/claude-code.md`.

- Pre-release review (12/04/2026): GCC and Clang release builds use
  link time optimization and drop unused code (`DRDESK_OPTIMIZE`, on by
  default; MSVC builds unchanged): the programs and libraries are 12 to
  38 percent smaller. `drdeskfw::PostText()` batches text from worker
  threads into one append per batch and keeps a window to about the
  last million characters: httpspy under 3000 requests went from
  271 MB and 14 s of CPU to 109 MB and 1 s. echoserv and httpspy run at
  most 64 client threads and drop idle clients (echoserv after 10
  minutes, httpspy after 10 seconds). httpspy shows requests that are
  not UTF-8 or hold control characters (it passed negative bytes to
  `isgraph()`, and GTK refused such text). The Secure Browser builds
  without the WebKitGTK development files again (the launcher needs
  GIO), and a saved encrypted profile is synced to the disk before it
  replaces the old one.

- Name: the framework is now DataReel Desktop (DRDesk), with a wxWidgets
  trademark notice. The repository is `drdesk`, the framework library
  `drdeskfw` (namespace `drdeskfw`, headers `drdeskfw/*.h`), the CMake
  helper `drdesk_add_app()`, the options `DRDESK_*`, the DataReel interface
  target `drdesk_datareel`, the samples `drskel` and `drsplit`, and each
  application's main files `drapp.h`, `drapp.cpp` and `drapp.rc`. Sample
  icons that no program used were removed.
- HTML documentation set in `docs/html` (open `docs/html/index.html`),
  in the DataReel documentation style, written from the Markdown by
  `docs/bin/make_html_docs.py`: overview, building, the drdeskfw developer
  guide, the sample applications, the new-app template, the Secure
  Browser and its security design, the changelog and the license. New
  guides `docs/building.md` (Linux and Windows builds, options, how
  DataReel is built, troubleshooting) and `docs/applications.md` (each
  sample application). The README's build sections moved to
  `docs/building.md`.
- Program icons: the applications and the new-app template use the
  DataReel atom (`icons/datareel_icon.svg`), and the Secure Browser a
  generic globe (`icons/browser_icon.svg`). Window icons are now
  bundles of 16 to 128 pixel PNG images compiled into the program
  (`App::GetAppIcons()`, `drdeskfw/appicon.h`), so they are sharp in the
  title bar, task bar and dock; the default is the atom. The Windows
  `.ico` files hold 16 to 256 pixel images, and the browser's guard
  program has the globe too. The per-program XPM icons are removed.
- Secure Browser 1.3.2: "Keep the master password until I quit the
  launcher" (no idle limit), and the kept master password is forgotten
  whenever the screen locks. Security > Open Password Database in EPDB
  starts the Encrypted Password Database program in the database's
  folder.
- Secure Browser 1.3.1: security key sign-in accepts the large challenges
  Google sends (up to 16 KB; 1.3 refused them), and a refused request's
  log line names the field.
- Secure Browser 1.3 (policy library 1.3.0): security keys and passkeys
  on Linux (per-site `allow_security_key`): a WebAuthn bridge that gives
  the page `navigator.credentials` and talks to the key (a YubiKey or
  any FIDO2/U2F key) with libfido2, so sites such as Google can use the
  key. The Settings dialog's user agent note is removed.
- Secure Browser 1.2 (policy library 1.2.0): launcher folders (with sub-folders, a path bar,
  New Folder, Move to Folder, rename and remove), and per-site "Keep
  this site open" (no idle sign-out) with a page reload every 1, 5, 10,
  15, 30 or 60 minutes. Smart card and YubiKey (PIV) certificate
  sign-in for sites that ask for a client certificate (per-site
  `allow_client_cert`; Linux through p11-kit and OpenSC, Windows
  through WebView2).
- Secure Browser 1.1 (policy library 1.1.0). Password database: one EPDB database for all sites
  with one master password (asked when a site opens, or kept for a
  set number of idle minutes). Each site's record holds its user name,
  password and a random data key that encrypts its kept data with
  fcrypt; "Encrypt kept site data" is now one setting for all sites
  (on by default), replacing `encrypt_profile` and
  `epdb_profile_key_record`. Sign In fills the page through the
  engine's script API, so pages with a strict Content Security Policy
  work. The default user agent (Security > Settings) is a current
  WebKit one on Linux and Edge's own on Windows.
- DataReel Secure Browser prototype (`sbrowser/`): a launcher with an icon
  per site and per-site settings, one process and engine profile per site,
  host allowlists, a DataReel TLS check with optional certificate pins, a
  CVE check (offline baseline, OSV.dev, NVD), fcrypt-encrypted site data
  unpacked to RAM, EPDB sign-in, idle sign-out and a start-up guard that
  checks SHA-256 hashes of the program files. WebKitGTK on Linux (tested),
  WebView2 on Windows (not yet built). See `sbrowser/README.md` and
  `sbrowser/docs/security.md`.
- `DRDESK_SHARED_DATAREEL` (default `OFF`): builds DataReel as a shared
  library. `DRDESK_BUILD_SBROWSER` (default `ON`) builds the browser when
  the shared DataReel and the wxWidgets webview library are available.
- License: LGPL version 3 or later, matching DataReel 7.4. `LICENSE` is
  the LGPL 3 text, and every source header says version 3 or later and
  points to <https://www.gnu.org/licenses/> (they said LGPL 2.1 or later;
  `LICENSE` was the GPL 2 text).
- DataReel 7.4: builds with no changes and no compiler warnings (Linux,
  wxWidgets 3.2.4, OpenSSL). The minimum stays DataReel 7.0.
- DataReel 7.5: tested; builds with no changes and no compiler warnings
  (Linux, GCC 14.4, wxWidgets 3.3.4, OpenSSL, 2026-11-28). DataReel 7.5
  is the same license (LGPL 3 or later). The minimum stays DataReel 7.0.

## 2.0 (2026-10-26)

drdesk 2.0 is the first tagged release (tag `2.0`, CMake project
version 2.0.0). It contains phases 1 to 5 below: the CMake build,
DataReel 7.0, the drdeskfw library with the MDI, grid and printing classes,
wxWidgets 3.2 and 3.3.4, on Linux and Windows.

## Phase 5: documentation (2026-10-26)

- `docs/drdeskfw.md`: developer guide to the drdeskfw library: the classes,
  the application lifecycle and its hooks, printing, threads and
  `PostText()`, server shutdown and SIGTERM, and a walkthrough for
  starting a new application from `templates/newapp`.
- `README.md` brought up to date: requirements, Linux and Windows build
  steps (including static wxWidgets builds), the applications and the
  build options.
- This changelog.

## Phase 4: shutdown, deprecations and modern C++ (2026-10-26)

- New `OnCloseFrame()` hook in `MainFrame` and `MDIFrame`, called for
  every close of the frame.
- httpspy stops and joins its server thread when the frame closes (it
  used to run until the program exited); echoserv stops its server on
  every close, not only File > Exit. Neither writes to a window after it
  closes.
- On Unix, SIGTERM closes the main frame gracefully so the close hooks
  run.
- Both servers restart on the same port at once.
- Deprecated `wxFont(int, wxMODERN, ...)` constructors replaced with
  `wxFontInfo`; XPM icons are `static const char *`.
- `nullptr`, `override`, `std::unique_ptr` for the program config, and
  dead wxWidgets 2.x, Borland and console code removed.
- Builds with no warnings on Linux (wxWidgets 3.3.4) and Windows
  (Visual Studio 2026, wxWidgets 3.2.4).

## Phase 3b: MDI, grid and printing classes (2026-10-26)

The reusable parts of the Encrypted Password Database GUI moved into
drdeskfw as application neutral classes:

- `MDIFrame`: MDI main frame with a status window, a toolbar hook, and
  View (grid display) and Print menus for the active document.
- `DocFrame`: MDI document window with a grid and its print settings.
- `GridWindow` and `GridStyle`: grid colors, fonts, skip lines and web
  link cells.
- `GridPrintout`, `PrintSettings`, `PrintGrid()`, `PreviewGrid()` and
  `PrinterSetup()`: grid printing with a page header and page numbers,
  rewritten with the wxWidgets 3 page mapping functions.
- `PageSetupDialog`, `StatusFrame`, `StatusPanel`, `StartDocument()` and
  `LaunchURL()`.
- `App::CreateMDIFrame()` for multiple document applications.
- New `mdigrid` sample; `mdigrid --test` renders printed pages to PNG.
- The newapp README maps each old drapp placeholder module to the
  class that replaced it.

## DataReel 7.0 port (2026-10-26)

- DataReel 7.0 or later is required. TLS is always built in: OpenSSL on
  Linux, Schannel (or OpenSSL with `DRDESK_USE_OPENSSL`) on Windows.
- echoserv and httpspy use `std::thread` and the DataReel 7 `gxSocket`
  (DataReel 7 removed gxThread, gxMutex, gxCondition and thrPool).
  IPv4 clients are shown without the `::ffff:` prefix of the dual-stack
  socket, so the logs are unchanged.

## Phase 3a: the drdeskfw library (2026-10-26)

- DataReel is built by its own CMake (`add_subdirectory()`) and linked
  as `DataReel::datareel` through the `drdesk_datareel` interface target.
- New `drdeskfw` static library with the code drskel, drsplit, echoserv and
  httpspy each had a copy of: `ProgramConfig`, `App`, `MainFrame`,
  `TextWindow` and `PostText()`, with virtual hooks.
- The four applications were ported to it; their window titles, menus,
  status text and ports are unchanged.
- drapp (a skeleton plus about 55 empty placeholder modules) was
  replaced by `templates/newapp`.
- The old makefiles were removed; CMake is the only build.

## Windows build fixes (2026-10-25)

- drskel: removed a duplicate icon that broke the Windows build.
- `DRDESK_STATIC_RUNTIME` option to build with the static C runtime (/MT)
  to match a static runtime wxWidgets build.

## Phase 2: DataReel wxWidgets 3 support (2026-10-25)

Changes in the DataReel repository used by these applications:
wxWidgets 3 header fixes, one GUI macro for any wxWidgets 3.x release, and a CMake build for the DataReel library.

## Phase 1: CMake build (2026-10-24)

- CMake build for wxWidgets 3.2 or later (3.3.4 primary).
- echoserv and httpspy: worker threads no longer write to windows
  directly (this crashed wxGTK3); text is posted to the main thread.
- drskel: the splash logo is loaded from next to the executable.
- Removed references to wxWidgets 2.x classes and old build scripts.
