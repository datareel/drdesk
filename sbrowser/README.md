# DataReel Secure Browser

DataReel Desktop (DRDesk) can be used to build your own browser for
specialized web apps; the DataReel Secure Browser is the example.

A locked-down browser for banking, credit card and brokerage sites,
built on DataReel 7.5 and wxWidgets 3.2 or later, for Linux and Windows.
It is not a general web browser. Each site you use gets an icon in a
launcher, and each icon opens one site in its own window and process,
with its own settings. A window can only show the hosts listed for its
site and has no address bar to type in (it can show the page's
address, read only).

The web engine comes from the operating system: WebKitGTK on Linux and
the Microsoft Edge WebView2 Runtime on Windows. The browser is only as
secure as that engine, so keep it updated. The built-in vulnerability
check tells you when it is out of date. See [docs/security.md](docs/security.md)
for the design, the threat model and the limits.

Users: the help pages (`docs/help`, installed in the program folder's
`help` folder) open with Help > Help Contents (F1). This README is for
building, installing and administering the browser.

## What it does

| Area | What happens |
| --- | --- |
| Launcher | One icon per site: a PNG you choose, the site's own icon (saved from the site window the first time the site opens, only from an allowed host that passed the certificate checks), or a colored letter tile. Click to open; right-click to edit or remove. File > Add Site and Import Site File. |
| Process per site | Each site runs as `sbrowser-app --site <id>` with its own engine profile folder. Sites never share cookies, storage or cache. |
| Navigation | HTTPS only, port 443, no user names in URLs, and only the site's allowed hosts (`bank.com`, `*.bank.com`). Frame-only hosts for sign-in and fraud check services. Checked on every main frame navigation, redirect, frame and pop-up. |
| TLS | Before the site opens, DataReel's TLS client checks the certificate chain and host name and reads the SHA-256 fingerprint. Optional certificate pins are checked there and again on the engine's own connection (Linux). Certificate errors are never clickable. |
| Engine settings | Developer tools, plug-ins, password saving, form autofill, hyperlink auditing and DRM always off. JavaScript, pop-ups, downloads, clipboard access, WebRTC, camera and microphone, notifications, location and full screen are per-site switches, off unless the site needs them. The right-click menu has only Cut, Copy, Paste, Delete, Select All and Copy Link. |
| Storage | Per site: keep nothing (default), keep site data but not cookies (chart layouts, as for Webull), or keep everything. |
| fcrypt | Kept site data can be encrypted at rest with fcrypt. While the site is open it is unpacked to a RAM folder (`/dev/shm`), and packed, encrypted and wiped when it closes. |
| EPDB | The user name and password from an Encrypted Password Database record are typed into the site's sign-in fields as they appear (Linux; Site > Sign In on Windows), only on the site's own hosts. The fcrypt profile password can come from EPDB too. |
| Session | Idle sign-out (10 minutes by default, with a one minute warning), End Session, clipboard cleared at close, and on Windows the window is kept out of screenshots and screen sharing. |
| CVE check | At start-up, the components (web engine, TLS libraries, wxWidgets, DataReel, sbpolicy) are compared with an offline baseline, then looked up in OSV.dev (Linux distribution packages) or the NVD. Sites stay closed while a component is below the baseline or the web engine has a CVE at or above a CVSS score (9.0 by default). |
| Audit log | `sbrowser.log`: site, host names and events. Never full URLs. |
| Start-up guard | `sbrowser` checks the SHA-256 of the program and its shared libraries against `sbrowser.manifest`, refuses files other users can change, removes code-loading environment variables, then starts `sbrowser-app`. |

## Static and shared parts

The parts that need the most patching are shared libraries, so they can
be updated without rebuilding the browser. Everything else is static.

| Part | Linux | Windows | Updated by |
| --- | --- | --- | --- |
| Web engine | `libwebkit2gtk-4.1.so` (system) | WebView2 Runtime (system) | The OS package manager / Windows Update |
| TLS | OpenSSL `libssl.so.3` (system), GnuTLS for the engine | Schannel (system) | The OS |
| DataReel | `libdatareel.so.7` (next to the program) | `datareel.dll` | Replacing the file and the manifest line |
| Security policy | `libsbpolicy.so` | `sbpolicy.dll` | Replacing the file and the manifest line |
| wxWidgets | system `libwx_gtk3u_*.so` | static | OS packages / rebuild |
| drdeskfw, the UI | static | static | Rebuild |
| fcrypt, fdecrypt, epdb_auth_tool | separate programs | separate programs | Their own releases |

fcrypt and EPDB run as separate programs because they are built on
DataReel 6.4, which cannot be linked into a DataReel 7 program, and EPDB
is GPL licensed. Every password goes to them on standard input
(`--password-fd=0`), never on a command line, in a file or in the
environment, and they are never found through `PATH`. They are only used from `/usr/bin`
(the installed packages: the file and every folder above it owned by
root and writable only by root) on Linux, and from
`DataReel\fcrypt` or `DataReel\Encrypted Password Database` under
Program Files on Windows. There is no setting for their location.

## Build

Linux (Ubuntu 24.04, Debian 12, RHEL 9 and later and compatible
systems):

```sh
# Ubuntu/Debian
sudo apt install build-essential cmake libssl-dev libwxgtk3.2-dev \
  libwxgtk-webview3.2-dev libwebkit2gtk-4.1-dev libp11-kit-dev \
  libfido2-dev libpsl-dev
# RHEL and compatible (EPEL for wxGTK)
sudo dnf install gcc-c++ cmake openssl-devel wxGTK-devel webkit2gtk4.1-devel \
  p11-kit-devel libfido2-devel libpsl-devel

cmake -S . -B build -DDRDESK_SHARED_DATAREEL=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
build/sbrowser/bin/sbpolicy_test        # the policy library's tests
build/sbrowser/bin/sbrowser             # start the launcher
```

Windows (Visual Studio 2022 or later, wxWidgets built with
`wxUSE_WEBVIEW_EDGE=1`, and the Microsoft.Web.WebView2 NuGet package):

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
  -DDRDESK_SHARED_DATAREEL=ON ^
  -DSB_WEBVIEW2_INCLUDE=C:\path\to\Microsoft.Web.WebView2\build\native\include
cmake --build build --config Release
```

`DRDESK_SHARED_DATAREEL=ON` builds DataReel as a shared library; the
browser is skipped without it (the other applications keep the static
DataReel). `DRDESK_BUILD_SBROWSER=OFF` skips the browser. Everything the
browser needs is written to `build/sbrowser/bin`, including the
manifest, which the build writes again whenever a program file changes.

Windows 11 was built and tested for 1.4 (12/03/2026) with Visual Studio
2026, wxWidgets 3.3.4 built with `wxUSE_WEBVIEW_EDGE=1`, the WebView2
SDK 1.0.4370.26 and DataReel 7.5 (Schannel): no warnings, the policy
tests pass, a site opens in WebView2 after the DataReel TLS check, and
the password database, backup and restore work, also restoring Linux
backups on Windows and Windows backups on Linux. The build copies
`WebView2Loader.dll` from the SDK next to `sbrowser-app.exe`. Security
keys, smart cards and automatic fill on Windows have not been tested
yet.

## Install

```sh
sudo cmake --install build --prefix /opt
```

installs the guard, the program, the two shared libraries, the
baseline, the sample policy and sample sites into `/opt/sbrowser`, and
writes the manifest there. Install it owned by root and writable only
by root (on Windows, under Program Files), so a user account cannot
change the program, the manifest or the policy. Users start
`/opt/sbrowser/sbrowser`, never `sbrowser-app`.

## Files

| File | Where | What |
| --- | --- | --- |
| `sbrowser.manifest` | program folder | SHA-256 of the program files (written by the build and install) |
| `baseline.cfg` | program folder | Minimum versions for the offline CVE check |
| `default-sites/` | program folder | Sites added to each user's sites once, when the launcher first starts (Claude Code); not with `sites_dir` or `lock_sites` |
| `policy.cfg` | program folder | Administrator settings; override the user's (`policy.cfg.sample` lists them) |
| `settings.cfg` | `~/.sbrowser` or `%APPDATA%\sbrowser` | The user's settings (Security > Settings) |
| `sites/<id>.site` | same | One file per site (or the administrator's `sites_dir`) |
| `default-sites-added.txt` | same | IDs of the default sites already added, so a removed one is not added again, with the SHA-256 of each as added: an unchanged copy follows a changed default in a later release |
| `profiles/` | same | Kept site data, `<id>.profile.enc` (encrypted with fcrypt) |
| `sbrowser.ehd`, `.ehx` | `~/.encrypted_password_database/docs` or `%USERPROFILE%\.encrypted_password_database\docs` | The password database (EPDB): one record per site. 1.4 copies one from the old place, `vault/` in the user folder, once and keeps the old files there as a backup |
| `sbrowser.log` | same | Audit log |
| RAM profiles | `/dev/shm/sbrowser-<uid>/` | Open sites' engine data; wiped when the site closes |

The user folder is created mode 700 and every file mode 600.

## Site settings

A site file is a DataReel `gxConfig` file of `name = value` lines. The
launcher's site dialog edits every field, and `sample-sites/` has a
bank template and a Webull profile.

| Field | Default | Meaning |
| --- | --- | --- |
| `name`, `start_url`, `icon` | | Shown name, the https start page, a PNG icon |
| `site_icon` | 1 | Without an `icon` file, use the site's own icon (`icons/<id>.png` in the user folder) |
| `allowed_hosts` | the start page's host | Hosts the window may show, comma separated. `*.bank.com` is any host under bank.com, not bank.com itself. |
| `frame_hosts` | | Hosts allowed only inside frames |
| `cert_pins` | | SHA-256 certificate fingerprints; one must match. The dialog's "Get the start page's certificate" reads it with DataReel. |
| `tls_precheck` | 1 | DataReel TLS check before the site opens |
| `idle_minutes` | 10 | Idle sign-out, 0 off |
| `keep_open` | 0 | Keep the site open: no idle sign-out, whatever `idle_minutes` says |
| `reload_minutes` | 0 | Load the page shown again every 1, 5, 10, 15, 30 or 60 minutes (0 off), for sites that sign out a session that has no activity |
| `link1` ... `link30` | | Links: `Name|https://...` on the allowed hosts (Gmail, Drive and Calendar on one Google site). They open in the site's window with its session: from the Links menu and toolbar button there, or the launcher icon's right-click Links menu (an open site goes to the link; a closed one opens at it). A link whose host is no longer allowed is dropped |
| `recent_pages` | 0 | The site window's Recent menu: remember this many pages (at most 20, 0 off), newest first, to open them again after the window closes or the computer restarts. Kept with the site's data (encrypted with it), as `https://host/path` without the query or fragment, so only a site that keeps data keeps the list between sessions |
| `recent_paths` | | Only pages whose path starts with one of these, such as `/code/session_, /chat/`; empty for every page of the site |
| `folder` | | Launcher folder, such as `Banking` or `Brokerage/Retirement`; empty for the top level |
| `storage` | `ephemeral` | `ephemeral`, `keep-site-data` or `keep-all` |
| `allow_javascript` | 1 | |
| `spell_check` | 0 | Check spelling on this computer, with suggestions in the right-click menu (Linux; WebView2 on Windows checks spelling itself) |
| `allow_popups`, `allow_downloads`, `allow_js_clipboard`, `allow_webrtc`, `allow_media_devices`, `allow_notifications`, `allow_geolocation`, `allow_fullscreen` | 0 | Feature switches |
| `block_screen_capture` | 1 | Windows 10 2004 and later |
| `clear_clipboard_on_close` | 1 | |
| `user_agent` | | Empty: the default user agent in Security > Settings. When a user agent is used, WebKitGTK's site-specific quirks are off for the site, because they would replace it (Chase needs this, see below) |
| `vault_login` | 0 | The site's user name and password are in the password database (set by the dialog's Sign-in tab, never edited by hand) |
| `auto_fill` | 1 | Type the saved user name and password into empty sign-in fields as they appear: two-step pages (user name first, then password), sign-in frames on the site's own hosts, and a user name the site remembered (only the password is typed). The form is never sent. Off: only Site > Sign In |
| `allow_client_cert` | 0 | Smart card or YubiKey (PIV) certificate sign-in when the site asks for a client certificate; off: refused |
| `allow_security_key` | 0 | Linux: security keys and passkeys on a USB key (FIDO2, U2F, a YubiKey) for the site's WebAuthn sign-in; off: the page sees no WebAuthn. Windows: WebView2's own WebAuthn, always on |
| `epdb_database`, `epdb_record` | | Advanced: sign in from another EPDB database, the `.ehd` file and the record whose `username` and `password` fields are used (asks for that database's password) |
| `login_user_selector`, `login_pass_selector` | | CSS selectors of the sign-in fields, empty to find them |

## Claude Code

The browser ships a **Claude Code** site (`config/default-sites/claude-code.site`)
for Claude Code on the web, its Remote Control sessions and Claude
chats, and the launcher adds it once. It stays signed in (`keep-all`,
encrypted at rest), allows `claude.ai`, the Claude documentation,
Google sign-in and `github.com`, and keeps a Recent menu of the last 20
sessions and chats. [docs/claude-code.md](docs/claude-code.md) lists each setting and what it
gives up against a bank site.

## Folders

Sites can be grouped in folders, and folders in folders (up to 8
deep). The launcher shows the folder's sub-folders as folder tiles,
then its sites, with a path bar (All sites > Brokerage > Retirement)
and an Up button above them.

- File > New Folder makes a folder in the one shown ("A/B" makes both).
- A site's folder is set in its settings (General tab) or with Move to
  Folder on its right-click menu. Add Site puts a new site in the
  folder shown.
- A folder's right-click menu renames it (its sites and sub-folders
  move with it) or removes it once it holds no sites.
- An open site shows its page's full address next to the toolbar
  buttons (Security > Settings, `show_address = 1`, the default; off:
  only the host), and the site name and page title in the title bar
  and the status bar.
- One site with links is better than an icon per page for sites with
  several parts (Google's Gmail, Drive, Calendar and Chat): every icon
  is its own session, so each would sign in again. Add a link with
  Links > Add This Page to the Site's Links (or the address's
  right-click menu), or on the site settings' Links tab.
- In an open site, right click the address next to the toolbar
  buttons (or use the Site menu) for Copy Address and Add Launcher Icon
  for This Page: in All sites, in the site's own folder, or in a new
  folder. The new icon is a copy of the site's settings that starts on
  that page (without its `?` query and `#` part, so no session token is
  saved). Its sign-in is not copied: save it on its Sign-in tab. The
  launcher shows the new icon within a few seconds. Not offered when
  the administrator locked the sites.
- A folder is only a name in the site files (`folder = ...`); empty
  folders are kept in `settings.cfg` (`folders = A|B/C`).

## Keeping a site open

For a site that must stay open, such as a trading or alert page, set
"Keep this site open" in its settings: the idle sign-out is off for
that site, and it stays signed in until you choose End session or
close the window. "Reload the page every" 1, 5, 10, 15 or 30 minutes,
or 1 hour, keeps sites that end idle sessions busy:

- It loads the page shown again, as a new request, so a form that was
  sent is never sent again.
- It only reloads pages on the site's allowed hosts after the
  certificate checks passed; otherwise it skips and logs it.
- It waits while the window is being used (any input in the last
  minute), so it does not wipe what you are typing.
- Each reload is in the audit log.

A site kept open is open to anyone at the computer: use it on a
computer that locks its screen.

## Smart card and YubiKey sign-in

Some sites sign you in with a certificate on a smart card (CAC, PIV)
or a YubiKey in PIV mode: the site asks for a TLS client certificate.
Turn on "Allow certificate sign-in" on the site's Sign-in tab ("Show
card certificates" lists what is on the inserted cards, without a PIN).

- **Linux:** needs OpenSC and pcscd (`dnf install opensc pcsc-lite`,
  `systemctl enable --now pcscd.socket`), and a build with p11-kit.
  When the site asks, the browser lists the certificates on the cards
  (from PKCS#11 modules owned by root only), you choose one and type
  the card's PIN, and the page is loaded again with them. The engine
  waits only about 10 seconds during a connection, so the choice and
  the PIN are taken first and the connection is made again. The private
  key never leaves the card. The PIN is sent once per typing (a wrong
  PIN uses up one of the card's tries): a wrong PIN is asked for again,
  with a warning, and on the last try only after you confirm. A typed
  PIN that is not asked for is wiped after a minute.
- **Windows:** WebView2 lists the Windows certificates the site
  accepts (smart cards through their driver), you choose one, and
  Windows asks for the PIN.
- Requests from hosts that are not the site's own, or from a site
  without the setting, are refused and logged.
- **Security keys and passkeys** (FIDO2/WebAuthn, "use a security
  key", Google's 2-Step Verification): see the next section.
- **YubiKey one-time codes** (touch to type) work everywhere: the key
  types like a keyboard.

## Security keys and passkeys (FIDO2, YubiKey)

Sites such as Google sign in with a security key or a passkey kept on
a USB key (WebAuthn: FIDO2 or the older U2F). Turn on "Allow sign-in
with a security key" on the site's Sign-in tab.

- **Linux:** WebKitGTK has no WebAuthn, so the browser provides it
  (a build with libfido2 and libpsl). When the site asks, a window
  says "Touch your security key to sign in to <host>"; if the key has
  a PIN and the site asks for it, you type it first. A wrong PIN is
  asked for again, with the tries left, and on the last try only after
  you confirm. Your user needs access to the key's `/dev/hidraw`
  device; RHEL and Ubuntu give it to the person at the console.
- The page's address comes from the engine (https, one of the site's
  hosts, after the TLS and pin checks), never from the page. The site
  may only ask for its own host or a parent domain that is not a
  public suffix (`accounts.google.com` may use `google.com`). Frames
  from other sites get no security key support.
- Registrations answer with "none" attestation: the site does not
  learn the key's model. Keys registered with the old U2F API (the
  AppID extension, Google's older registrations) still work.
- Passkey autofill (conditional mediation) and phones as keys (hybrid)
  are not offered; choose "Use a security key" on the site.
- **Windows:** WebView2 has its own WebAuthn (security keys, Windows
  Hello); the setting does not change it.
- Each request is logged (host and "registered", "sign-in" or why it
  was refused); no key data, PIN or user names.

## The password database

The browser keeps one Encrypted Password Database (EPDB) for every
site, `sbrowser.ehd` in the Encrypted Password Database's own documents
folder, `~/.encrypted_password_database/docs` (Security > Settings
shows where; an administrator can set `vault_file`). It is made with
`epdb_auth_tool --create-db` the first time it is needed, or with
Security > Create Password Database, and opens with one master
password. Its columns are named for the browser:

| Column | EPDB field | Holds |
| --- | --- | --- |
| Site | title | The site ID (the record's name) |
| Username, Password | username, password | Typed on the site dialog's Sign-in tab |
| Data key | previous-password | A random 64 character key (`--generate-password`), the fcrypt password of the site's kept data |
| Start page | website-link | The site's start page |

The records can be seen, backed up and the master password changed in
the Encrypted Password Database program: Security > Open Password
Database in EPDB starts it (the installed `/usr/bin/encrypted_password_database`)
in the database's folder, where File > Open shows `sbrowser.ehd`. Close
the database there before opening sites; while it is open in EPDB the
browser cannot use it.

- **Master password.** By default it is asked once each time a site
  opens; the launcher reads the site's record then, and Sign In fills
  the page without asking again. With Security > Settings, "Keep the
  master password for" N minutes, the launcher keeps it in memory
  until no site has opened for N minutes, Security > Lock Password
  Database is chosen, or the launcher closes. "Keep it until I quit the
  launcher" (`vault_unlock_minutes = -1`) has no idle limit: it is typed
  once per launcher start. Either way it is forgotten at once when the
  screen locks (GNOME and freedesktop screen savers and logind on
  Linux, the session lock on Windows).
- **Sign In and automatic fill.** The user name and password go from
  the launcher to the site process on its standard input (never the
  command line, a file or the environment), and the site window types
  them into the page only on an allowed https host of the site that
  passed the certificate checks. With `auto_fill` (on by default) they
  are typed as the sign-in fields appear, in the page and in its frames
  on the site's own hosts, into empty visible fields only; the form is
  never sent. Site > Sign In (Ctrl+Shift+L) still fills on request. The fill script runs
  through the engine's own API (in an isolated script world on
  WebKitGTK), so a page's Content Security Policy does not block it.
- **Site data.** "Encrypt kept site data" (on by default) encrypts
  every keep-site-data and keep-all site with fcrypt, using the site's
  data key, so no site has its own password to remember.
- **Removing a site** offers to delete its record too.

## Backup and restore

Security > Back Up Everything writes one file, for example
`sbrowser-backup-2026-12-03.sbk`, with every site (folders, links,
hosts, settings), the browser settings, the saved site icons, the kept
site data and the password database. It is encrypted with fcrypt and a
backup password of at least 12 characters (keep it apart from the
backup, and use another one than the password database's), and checked
by decrypting it again after it is written. Close every site first.

Security > Restore from Backup asks for that password, shows what the
backup holds (date, system, version, sites) and, after you agree,
replaces the sites, settings, icons, kept site data and password
database here. Nothing is deleted: the files it replaces are moved to
`before-restore-<date>-<time>` in the user folder. The same backup
restores on Linux and Windows 11, in both directions:

- Sites, folders, links, settings, icons and the password database
  (user names, passwords and data keys) move as they are; the password
  database goes to `~/.encrypted_password_database/docs` (or
  `%USERPROFILE%\.encrypted_password_database\docs`).
- The web engine's own site data (cookies, "remember this device")
  comes back only on the same system, Linux to Linux or Windows to
  Windows: WebKitGTK and WebView2 cannot read each other's. From the
  other system each site signs in once again, filled in from the
  password database.
- A site that signs in from another EPDB database keeps that path;
  choose the file again on its Sign-in tab if it is elsewhere.
- Not offered when the administrator locked the sites.

### Webull and other sites that keep settings

Webull keeps chart layouts and indicators in the site's local storage
and IndexedDB. Use `storage = keep-site-data`: the layouts stay, the
cookies (the signed-in session) are deleted when the window closes, so
you sign in each time. The data is on disk
only as `profiles/webull.profile.enc`, encrypted with fcrypt, and is
unpacked to RAM while Webull is open. The engine cache is not kept. Charts that open in a new window
need `allow_popups = 1`; on Linux they open in a small window of the
site's own, on Windows in the same window.

### Chase and other sites with a browser check

Chase's sign-in page reads the browser and version from the user agent
and sends older or unknown browsers to a "System Requirements" page.
WebKitGTK replaces the user agent for chase.com with one that Chase
reads as an old Safari. On Linux the default user agent (Security >
Settings) is a current WebKit one, which also turns off those
replacements:

```
user_agent = Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.1 Safari/605.1.15
```

On Windows the default is empty, so WebView2 sends Edge's own user
agent, which stays current as the WebView2 Runtime updates. A site's
own `user_agent` replaces the default.

## Tests

`sbpolicy_test` runs 161 checks without a display: SHA-256, the
environment list, host rules, navigation (including backslash, percent
and user-info tricks), site files, fingerprints, the OSV.dev and NVD
parsers, version compare and the baseline, administrator overrides, and
profile packing with hostile file names, and the password
database's record input and JSON reader, folder paths and reload
intervals. `cmake --build build --target
sbrowser_check` builds and runs it.

## License

LGPL version 3 or later, like the rest of DataReel Desktop. fcrypt,
fdecrypt and epdb_auth_tool are separate programs under their own
licenses (EPDB: GPL version 3) and are not part of this build.
