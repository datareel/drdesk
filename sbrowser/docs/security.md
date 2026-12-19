# DataReel Secure Browser: design, threat model and limits

This is the security design of the DataReel Secure Browser in `sbrowser/`. It says
what the browser protects against, how, and what it does not protect
against. Read the limits before relying on it.

## Goal

Make online banking, credit card and brokerage sessions harder to
attack than in a standard browser, by doing much less: one site per
window and process, only that site's hosts, no extensions, no address
bar, no saved passwords in the engine, nothing kept by default, and a
start-up that refuses to run with a changed program or an engine with
known critical vulnerabilities.

## Threat model

Protected against:

| Threat | Defense |
| --- | --- |
| Phishing links and look-alike hosts | No address bar; only the site's listed hosts load in the main frame. A link to another host is refused, not followed. |
| Malicious or compromised third-party pages in the same session | One process and one engine profile per site; no shared cookies, storage or cache between sites. |
| Malicious browser extensions | There is no extension support. |
| Cookie and session theft from disk | Cookies are kept in memory only, except in keep-all mode. Kept site data can be encrypted with fcrypt and is unpacked only to RAM. |
| Leftover session after walking away | Idle sign-out, End Session, the RAM profile wiped at close, the clipboard cleared. |
| TLS interception by a rogue or corporate CA | Optional certificate pins, checked by DataReel before the site opens and on the engine's own connection (Linux). Certificate errors are never clickable. |
| Downgrade to HTTP, odd ports, credentials in URLs, URL parser tricks | `sbpolicy::CheckNavigation`: https and port 443 only, no user info, no backslashes, control or non-ASCII bytes, a strict host syntax. A `blob:` address (a file the page made, such as a statement) is allowed only by `CheckNavigationOrDownload`, in the navigation checks, when the site allows downloads and the origin it names passes `CheckNavigation`; `data:` addresses stay refused, and auto-fill, security keys and the other page checks never take a `blob:` address. Tested in `tests/policy_test.cpp`. |
| Running an engine with known critical bugs | The offline baseline and the OSV.dev/NVD lookup block sites until the engine is updated. |
| A changed program or library, library injection | The guard checks SHA-256 hashes, ownership and permissions, removes `LD_PRELOAD`, GTK/GStreamer module paths, WebKit inspector and injected bundle paths, OpenSSL config and `SSLKEYLOGFILE`, WebView2 browser arguments and others, and on Linux runs the checked file by descriptor (`fexecve`), so it cannot be swapped between the check and the start. `sbrowser-app` itself refuses to start with `LD_PRELOAD`, `LD_AUDIT` or `LD_LIBRARY_PATH` set. |
| Screen recording malware (Windows) | `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)`. |
| Secrets exposed through tools | fcrypt, fdecrypt and epdb_auth_tool are run without a shell, from fixed folders, with passwords only on standard input. They are only run from `/usr/bin` (the file and every folder above it owned by root and writable only by root) or the DataReel folders in Program Files, so no program a user account can write receives a password. |

Not protected against:

- Malware running as the same user or as an administrator. It can read
  the process memory, the RAM profile, the keyboard and the screen
  (Linux), and change the program before it is installed root-owned.
- A compromised bank site. Its own pages are trusted.
- Bugs in the web engine that have no fix yet, or that the CVE sources
  do not list yet.

## Architecture

```
sbrowser (guard, static C++ runtime)
  checks sbrowser.manifest, ownership, permissions; cleans the environment
  └─ fexecve / CreateProcess ─> sbrowser-app (launcher)
        libsbpolicy.so  (navigation rules, TLS check, CVE check, packing, audit log)
        libdatareel.so.7 (gxSSL TLS, gxsHTTPClient, gxConfig, LogFile)
        ├─ runs fdecrypt/fcrypt (encrypted profiles), epdb_auth_tool (passwords)
        └─ wxExecute ─> sbrowser-app --site <id>  (one per open site)
              wxWebView + native engine hardening (engine.cpp)
              WebKitGTK network and web processes (bubblewrap sandbox)
              / WebView2 browser and renderer processes
```

Start of a site, in order:

1. The launcher refuses if the CVE check found the engine below the
   baseline or with a CVE at or above `block_cvss`.
2. It makes a RAM folder (`/dev/shm/sbrowser-<uid>/<id>.<random>`, mode
   700; a folder of the same name owned by someone else stops the
   browser) or uses the kept profile folder. If the site's data is
   encrypted or its sign-in is saved, it asks for the master password
   (unless it is kept, see below) and reads the site's record from the
   password database with `epdb_auth_tool`. For encrypted data it runs
   `fdecrypt` with the record's data key into a pack file in the RAM
   folder and unpacks it (every path checked).
3. It starts the site process with a cleaned environment and the
   profile folder, and writes the user name and password, if saved, to
   the site process's standard input, which is then closed (`XDG_DATA_HOME` and `XDG_CACHE_HOME` on Linux,
   `WEBVIEW2_USER_DATA_FOLDER` on Windows).
4. The site process creates the web view without loading anything,
   hardens the engine, and (by default) runs the DataReel TLS check in
   a thread. Only when both are done does it load the start page.
5. Every navigation is checked: main frame (wxWebView's navigating
   event and, on Linux, the main document's response), frames and
   redirects (the engine's policy events), and new windows (refused, or
   opened in the same window when allowed).
6. At close: cookies deleted in keep-site-data mode, the clipboard
   cleared, the process ends. The launcher packs and encrypts the
   profile (keeping the previous one as `.bak` until the new one is in
   place), then overwrites and removes the RAM folder. Folders left by
   a crash are removed the next time the launcher starts.

## Kept-open sites

`keep_open` turns the idle sign-out off for one site, at the user's
choice in its settings; the default is off and every other site keeps
its idle sign-out. The timed reload (`reload_minutes`) never resends a
form (it loads the current URL with a GET), runs only on the site's
allowed hosts after the TLS and pin checks passed, waits while the user
is typing, and is logged.

## Smart card certificate sign-in

- Off for every site unless `allow_client_cert` is set; a request from
  a host that is not the site's own is refused either way, and logged.
- Linux: certificates are listed only from PKCS#11 modules whose file
  and folders are owned by root and writable only by root (the system
  trust module is skipped). The engine gets PKCS#11 URIs; the key stays
  on the card. The PIN is typed by the person each time it is sent, is
  never sent twice on its own, needs a confirmation on the card's last
  try, and is wiped when sent or after 60 seconds. Neither the PIN nor
  the certificate's names are written to the audit log.
- Windows: WebView2 offers only certificates the server accepts;
  Windows' own smart card dialog takes the PIN.
- Tested with a SoftHSM2 software token and a server that requires a
  client certificate (right PIN, a wrong PIN asked again, a slow choice
  and PIN, the setting off). Not yet tested with a real card.

## Security keys and passkeys (WebAuthn bridge, Linux)

- Off for every site unless `allow_security_key` is set; then a script
  is added to the top frame only, before the page's scripts. It gives
  the page `navigator.credentials` and sends requests with a random
  token made for the window, which frames from other sites never get.
  A request without the token is refused and logged.
- The origin is the engine's address for the window, which must be
  https on one of the site's main hosts with the DataReel TLS check and
  the pin passed. The relying party ID must be that host or a parent
  domain that is not a public suffix (libpsl). The client data, and the
  hash the key signs, are made by the browser.
- The key is reached with libfido2; its private keys never leave it.
  Every request needs a touch. The key's PIN is typed by the person,
  sent once, and wiped; a wrong PIN is asked for again with the tries
  left, and the last try needs a confirmation. One request at a time.
- Attestation is "none" with the AAGUID set to zeros. The AppID
  extension is used only for an https AppID on the same registrable
  domain, or Google's own gstatic list for google.com.
- Tested end to end with a software key in a test build
  (`-DSBROWSER_SOFT_FIDO=ON`, never shipped) against a WebAuthn server
  (python-fido2): registration and sign-in verified, a second
  registration refused, a request without the token refused, a foreign
  relying party refused, and no WebAuthn with the setting off. 1.3.2
  signed in to Google with a real YubiKey on RHEL 10 (12/03/2026).

## Default sites and recent pages (12/04/2026)

`default-sites/` in the program folder (owned by root, like the rest of
it) holds sites the launcher copies into the user's sites once: each
file is loaded and validated like an imported site, a user's site with
the same ID is never replaced, and the IDs added are kept in the user
folder so a removed default is not added again. With each ID goes the
SHA-256 of the file as written; a default changed by a later release
replaces the user's copy only while that copy still has this SHA-256,
so a site the user edited is never overwritten. Nothing is added when
the administrator sets `sites_dir` or `lock_sites`. The one default,
Claude Code, and its tradeoffs against a bank site are in
[claude-code.md](claude-code.md).

A site with `recent_pages` keeps its last pages in
`sbrowser-recent.txt` in its own data folder, so the list is encrypted
and wiped with the site's data. Only `https://host/path` and the page
title are kept (no query or fragment), and every address read back is
checked against the site's hosts and `recent_paths` before it is shown
or opened.

## The password database

- One EPDB database for all sites (`sbrowser.ehd` in
  `~/.encrypted_password_database/docs`, folder mode 700; 1.4 copies
  it once from the old `vault/` folder under a shared lock that keeps
  EPDB writers out, files mode 600, sizes checked, old files kept), one master password. Each site record holds the user name, the
  password and a random 64 character data key that is the fcrypt
  password of the site's kept data. The site files hold no secret, only
  `vault_login = 1`.
- Every secret goes to `epdb_auth_tool` on standard input
  (`--password-fd=0`) and record values on file descriptor 3
  (`--record-fd=3`, Linux) or a mode 600 file in the RAM folder that is
  overwritten and removed (Windows). Nothing is on a command line, in
  the environment or in a disk file.
- The master password is held only by the launcher: by default only
  while one site opens; with `vault_unlock_minutes` until that many
  minutes pass with no site opened, Lock Password Database, or exit;
  with `vault_unlock_minutes = -1` until Lock Password Database or
  exit. In every mode it is forgotten when the screen locks (D-Bus
  ScreenSaver ActiveChanged and logind Session.Lock on Linux, which any
  local program could send but which only make it forget early;
  WTS_SESSION_LOCK on Windows).
  Strings that held it are overwritten.
- Automatic fill (1.4, Linux): a script in WebKitGTK's isolated
  "sbrowser" world, in every frame, asks the site process for the user
  name and password with a message that has a reply. The page cannot
  reach that world, and the host it reports is the frame's own
  `location.hostname`. The site process answers only when the site has
  `auto_fill` and a saved login, the page passed the DataReel TLS check
  and the pins, the frame's host is one of the site's own allowed hosts
  (not a `frame_hosts` host), and the window shows an allowed https
  page. Only empty, visible fields are filled, a plain text field only
  next to a password field, at most 20 times a page, and nothing is
  submitted.
- Site links (1.4) are checked against the site's allowed hosts when
  saved, when the site file is read (a link that no longer passes is
  dropped) and when chosen; the navigation is checked again as any
  other. The launcher asks an open site to go to a link by writing
  only the link's number to a mode 600 file in that site's own profile
  folder; the site process reads at most 16 bytes and looks the number
  up in its own profile.
- Backups (1.4) are one fcrypt file (AES-256, PBKDF2) with a backup
  password typed twice, at least 12 characters, given to fcrypt on
  standard input. The pack is made in the RAM folder, overwritten and
  removed; the password database and the kept site data inside it are
  also encrypted on their own. The password database is copied under
  EPDB's shared lock (no writer), and a restore needs EPDB's exclusive
  lock. A restore checks every site file before it changes anything,
  unpacks only names inside its folder (UnpackFolder), moves the files
  it replaces aside instead of deleting them, and leaves out the other
  system's engine data.
- Add Launcher Icon for This Page writes a new site file only from a
  page that passed the same checks, drops the query and fragment of
  the address, never copies the sign-in, and is refused when
  `lock_sites` is set.
- The site process gets only its own user name and password, reads
  them from standard input at start, and overwrites them when the
  window closes. Sign In fills them only on an allowed https host,
  through the engine's script API (not `eval`, so the page's Content
  Security Policy is not weakened and does not block it).
- A wrong master password is reported and not retried. EPDB's own
  safeguards (self-destruct, the writer lock, the access log) apply as
  set in the database.

## The vulnerability (CVE) check

| Source | Used for | Why |
| --- | --- | --- |
| `baseline.cfg` | every component, offline | Works without a network; the administrator raises minimums after security releases. |
| OSV.dev, by distribution package (`Ubuntu:24.04:LTS`, `Debian:12`, AlmaLinux, Rocky) | Linux libraries from packages | Distributions backport fixes without changing the upstream version; the package version is what tells whether a fix is in. |
| NVD, by CPE name and version | Windows, RHEL, hand-built libraries, other distributions | No package information. Only CVEs whose configuration lists the component itself as vulnerable for that version are kept (the NVD also returns CVEs where it is only the platform another product ran on). Can still list CVEs a vendor has already backported. |

Only component names and versions are sent. The CVSS v3 base score is
computed from the vector string when a score is not given. The check
runs in a thread at start-up and from Security > Check Now; the results
are in Security > Security Status.

## Pop-up windows, the right-click menu and Find (12/05/2026)

**Pop-ups (Linux).** wxWidgets 3.2 answers the engine's request for a
new window with the site's own web view, and turns the pop-up into a
navigation. WebKitGTK 2.54 (RHEL 10) checks that the answer is a new
view related to the site's and aborts the program otherwise, so the
first `window.open` closed the site. The browser now answers the
request itself:

- `allow_popups = 0`: no window, and "Blocked" in the site window.
- `allow_popups = 1`: a small window with a web view related to the
  site's (same process, session and settings; `window.opener` works,
  which sign-in pop-ups such as Google's need), if its first address is
  on the site's allowed hosts. The same navigation and response checks,
  permission rules and right-click menu apply in it; it never answers
  password or certificate requests; at most four are open; it closes
  with the site window. The audit log records each one.

On Windows, pop-ups still load in the site's own window.

**Right-click menu.** Only Cut, Copy, Paste, Paste as Plain Text,
Delete, Select All and Copy Link are left in the engine's menu (Undo
and Redo too on Windows). Open in a new window, download, save image,
back, reload and inspect are removed. On Windows, a WebView2 runtime
without menu events shows no menu.

**Find in page** (Site > Find in Page, Ctrl+F) uses the engine's own
search; nothing leaves the page.

**Sign-in fill in web components.** The automatic fill and Site > Sign
In also look inside open shadow roots (Chase's sign-in fields are web
components), and their input events leave the shadow root (`composed`),
so the component sees the value. Closed shadow roots cannot be reached.

## Spell checking (12/11/2026)

Off for every site unless its `spell_check` setting is on (the Claude
Code default site turns it on). On Linux WebKitGTK checks words with
enchant and the system's hunspell dictionaries, in the language of the
user's locale (en_US if none): nothing typed leaves the computer. The
right-click menu then shows up to 5 suggestions for a misspelled word,
but never "Ignore Spelling" or "Learn Spelling", so no typed text is
written to a personal word list. With the setting off, spelling is not
checked at all, as before.

On Windows WebView2 checks spelling with the Windows spell checker
(also on the computer) and has no setting to turn it off; the setting
does not change it, and the menu keeps only its editing items.

## Limits

1. **The engine is the security boundary.** The browser removes
   features and checks navigation, but page rendering and JavaScript
   run in WebKitGTK or WebView2. Keep them updated; the CVE check helps
   but depends on the sources listing the bugs.
2. **Subresources are not filtered by the host list.** Scripts, images,
   XHR and fetch requests to other hosts load (banks use CDNs and fraud
   check services). Only documents (main frame and frames) are checked.
   A content blocking rule list (WebKit content filters, WebView2
   `WebResourceRequested`) is the next step.
3. **On Linux, a main frame navigation to a frame-only host is refused
   when its response arrives**, not before the request is sent, because
   WebKitGTK does not tell which frame a navigation is for.
4. **Engine certificate pins are checked when the page commits** (Linux),
   after the first response has arrived but before the page is used. On
   Windows only the DataReel check uses the pins; WebView2 does not give
   the server certificate of a successful connection.
5. **Pins are leaf certificate fingerprints.** They fail when the site
   renews its certificate (every few months for most sites). Check the
   new certificate before adding it.
6. **The DataReel TLS check connects directly.** It does not use an
   HTTP proxy, so on networks that only allow proxied traffic, turn
   `tls_precheck` off for the site (the engine still checks the
   certificate) or add the proxy's CA as `ca_file` if the proxy
   inspects TLS. The online CVE lookups also need a direct connection.
7. **No screen capture blocking on Linux.** X11 lets any program read the
   screen; Wayland compositors limit this.
8. **The manifest protects against changes by other users, not by the
   owner.** An attacker who can write the program folder can write the
   manifest too. Install root-owned (or under Program Files), and sign
   the Windows executables.
9. **On Windows the "RAM" profile is a temp folder** on disk, wiped at
   close; Windows has no RAM file system for user programs. Use
   BitLocker.
10. **The idle timer on Windows uses the session's idle time** (any input
    in any program resets it), because WebView2 input does not pass
    through the browser's own event loop.
11. **Windows has not been built or run yet.** The WebView2, Schannel
    and `CreateProcess` code paths need testing on Windows 11 with
    Visual Studio 2022 and the WebView2 SDK.
12. **The DataReel version in the CVE check is the version the browser
    was built with**; DataReel has no run-time version call. Rebuild or
    replace the shared library and its manifest line together.
13. **The guard itself is a normal dynamic program on Linux**: a process
    that can set the user's environment for it can also run its own
    code as that user, so this is not a new exposure.

## Tested (Linux, 2026-11-30)

Ubuntu 24.04, GCC 13, wxWidgets 3.2.4, WebKitGTK 2.52.6, OpenSSL 3.0.13,
DataReel 7.5, under Xvfb:

- `sbpolicy_test`: 126 checks, 0 failed.
- Build: 0 warnings in `sbrowser/`; full RELRO, PIE, non-executable
  stack, `RPATH=$ORIGIN`.
- Guard: refuses a changed library, a changed manifest, a group-writable
  program and a program replaced by a symbolic link to another folder.
- Launcher: site tiles, the offline baseline check, a clear notice when
  the online lookups cannot reach their servers.
- Site window: the DataReel TLS check failing closed (nothing loads);
  an engine certificate problem closing the page; a real site loading
  in the WebKit sandbox; a link to another host refused and logged;
  the idle warning at one minute, cleared by input inside the page, and
  the sign-out at the limit; the RAM profile removed after End Session
  and after the idle sign-out.
- Password database with EPDB 2026.108 (`/usr/bin`): made from the
  site open prompt, a data key made and stored, site data encrypted
  with it, the user name and password saved from the Sign-in tab, a
  wrong master password refused, Sign In filling GitHub's sign-in page
  (which has a Content Security Policy without `unsafe-eval`), the
  master password kept for 5 minutes and then asked again after Lock,
  and Remove deleting the site's record.
- Encrypted profile with fcrypt 2026.110 (built from source with
  OpenSSL 3.5): saved at close (`profiles/webull.profile.enc`, mode 600,
  engine cache left out), a wrong password refused by fdecrypt (exit 2)
  with nothing left in RAM, the right password unpacking it to
  `/dev/shm` and saving it again at close.
- The other applications still build with `DRDESK_SHARED_DATAREEL=OFF`
  (the browser is skipped with a message).
