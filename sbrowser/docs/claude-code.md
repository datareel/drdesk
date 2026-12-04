# Claude Code in the Secure Browser

The Secure Browser ships one default site, **Claude Code**
(`config/default-sites/claude-code.site`), so Claude Code on the web
(claude.ai/code), its Remote Control sessions and Claude chats can be
used from a site window instead of Firefox or Chrome. The launcher adds
it to the user's sites the first time it starts (see "Default sites"
below). This page explains each setting and what it gives up against
the banking profile.

## What the site allows

### Hosts the window may show

The host list only governs documents: the window's own page and its
frames. Scripts, API calls, websockets (the live session stream), the
CDN that serves claude.ai's code, avatars and images are subresources,
which the browser does not filter by host (security.md, Limits 2). So
the list holds only the hosts a person moves between.

| Host | Why |
| --- | --- |
| `claude.ai` | Claude, Claude Code, Remote Control sessions, the sign-in page. Email sign-in works: when the link in the email is opened in another browser, claude.ai shows a code to type into the site window. |
| `claude.com`, `*.claude.com` | Claude Code documentation (code.claude.com) and help pages (support.claude.com) that claude.ai links to |
| `accounts.google.com` | Continue with Google |
| `github.com` | Connecting GitHub (OAuth), installing the Claude GitHub App, and the pull requests and branches Claude opens |
| `challenges.cloudflare.com` (frames only) | The bot check claude.ai can show in a frame |

Not listed, on purpose: `www.google.com` and other Google hosts, GitHub
subdomains such as `gist.github.com`, and every other site. A link to
one of them is blocked with "Blocked *host*" in the window; open it in
another browser, or add the host in Site Settings.

### Settings

| Setting | Claude Code | Bank template | Why |
| --- | --- | --- | --- |
| `start_url` | `https://claude.ai/code` | | |
| `storage` | `keep-all` | `ephemeral` | Stay signed in to Claude and GitHub across restarts. The kept data is encrypted with fcrypt while the site is closed (`encrypt_site_data`, on by default). |
| `idle_minutes` | 60 | 10 | Cloud and Remote Control sessions keep running when the window closes, so an idle close loses no work, and with `keep-all` the reopened window is still signed in. |
| `allow_popups` | 1 | 0 | GitHub sign-in and "open pull request" links open new windows; the browser loads them in the site's one window (Back returns). |
| `allow_downloads` | 1 | 0 | Files Claude makes. A save dialog asks each time; the site cannot choose the folder. |
| `allow_notifications` | 1 | 0 | A notice when a session finishes. The page must still ask, and the browser asks you once per session. |
| `clear_clipboard_on_close` | 0 | 1 | Code copied from Claude stays on the clipboard after the window closes. |
| `allow_security_key` | 1 | 0 | A security key or passkey for GitHub or Google sign-in (Linux; WebView2 has its own). Only for the site's own hosts. |
| `recent_pages`, `recent_paths` | 20, `/code/session_ /chat/` | off | The Recent menu (below). |
| `allow_js_clipboard` | 0 | 0 | Not needed: copy buttons write with a click, and Ctrl+V paste (screenshots too) gives the page what you pasted. Only page scripts reading the clipboard by themselves need it. |
| `block_screen_capture` | 1 | 1 | Unchanged. Screenshots of other windows still paste into Claude. |
| `tls_precheck` | 1 | 1 | Unchanged: DataReel checks claude.ai's certificate before the page loads. |
| `cert_pins` | none | optional | claude.ai's certificate is renewed every few months; a pin would stop the site after each renewal. |
| WebRTC, camera and microphone, location, full screen | 0 | 0 | Claude Code does not need them. |

File upload (the paperclip, drag and drop) needs no setting: file
inputs open the system's file dialog, and only the file you choose is
sent.

### Links

Claude Code, New chat, Projects, Settings and GitHub pull requests are
in the Links menu and the launcher icon's right-click menu.

## The Recent menu

The site window remembers the last 20 pages whose path starts with
`/code/session_` (Claude Code cloud and Remote Control sessions) or
`/chat/` (conversations), newest first, by their title. After the window
closes or the computer restarts, open Claude Code from the launcher and
choose the session from **Recent**.

- Kept in the site's own data folder (`sbrowser-recent.txt`), so it is
  encrypted with the site's kept data while the site is closed and is
  in its backups. A site that keeps nothing keeps the list only while
  its window is open.
- Only `https://host/path` is kept: the part after "?" or "#", which
  can hold tokens, never is. Every address is checked against the
  site's hosts and paths when it is read back, so a changed file cannot
  add another site's page.
- Nothing about the pages goes to the audit log beyond the host name.
- Any site can use it: "Recent pages to remember" and "Only pages whose
  path starts with" on the Links tab of Site Settings (`recent_pages`,
  `recent_paths`). Recent > Clear Recent Pages empties it.

## Default sites

`config/default-sites/*.site` is installed as `default-sites/` in the
program folder. When the launcher starts, it copies each one into the
user's sites once and writes its ID to `default-sites-added.txt` in the
user folder. So:

- A default site the user removed or renamed is not added again.
- A site of the user's with the same ID is never replaced.
- A default site added in a later release is added once, after the
  upgrade.
- Not done when the administrator sets `sites_dir` or `lock_sites`: the
  administrator chooses those sites.

## Security tradeoffs

Compared with the banking profile, the Claude Code site:

1. **Stays signed in** (`keep-all`). Anyone who can open the launcher
   as you can open Claude Code without signing in, and a Claude session
   can reach the GitHub repositories you connected. The kept data is
   encrypted at rest with a key from the password database; keep
   `encrypt_site_data` on and lock the screen.
2. **Allows github.com in the window.** GitHub's own pages are needed
   for connecting GitHub and reviewing pull requests. github.com shows
   content from other users (issues, READMEs), but its pages are under
   the same engine and navigation rules as every site.
3. **Allows pop-ups, downloads and notifications.** Pop-ups still open
   only on the allowed hosts and in the same window; downloads always
   ask for a place to save; notifications are asked once per session.
4. **Does not clear the clipboard** at close.

What does not change: HTTPS only, the host allowlist for pages and
frames, the DataReel TLS check, no certificate click-through, no
developer tools, no third-party cookies, the CVE check and baseline,
screen capture blocking, and one process per site.

## To check on a desktop

Signing in and Claude Code's pages were not run in a site window when
this site was added (the build machine has no display or claude.ai
access). Check on Linux (WebKitGTK) and Windows (WebView2):

1. Email sign-in with the code, and Continue with Google. Google's
   sign-in can open as a pop-up that reports back to the page that
   opened it; the browser loads pop-ups in the same window, so if
   Google sign-in does not return to claude.ai, use email sign-in.
2. Connecting GitHub and installing the Claude GitHub App.
3. A cloud session and a Remote Control session: the live output, the
   diff view, Create PR.
4. Copy buttons, Ctrl+V of text and a screenshot, and the paperclip
   upload.
5. The Recent menu after closing the site and after a restart.
