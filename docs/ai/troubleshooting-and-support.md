# Troubleshooting and support for DR Desktop 2

AI-assisted troubleshooting follows the rules in `AGENTS.md`: written
management approval and approved enterprise AI models only ("Before you
use AI assistance"), a person in the loop for every step (section 0),
read-only checks first, and a backup of the user's data before any
change (section 1). The agent assists; the people decide and run the
changes, and problems the agent cannot solve go to DataReel through the
support summary below.

## Read-only checks

Run these first and keep their output for the support summary.

```sh
rpm -q drdesk encrypted-password-database webkit2gtk4.1   # versions (RHEL)
rpm -V drdesk                                             # no output: files as packaged
ls -l /opt/drdesk/sbrowser                                # owned by root, not user-writable
mkdir -p /tmp/sbtest && /opt/drdesk/sbrowser/sbpolicy_test /tmp/sbtest 2>/dev/null || true
tail -50 ~/.sbrowser/sbrowser.log                         # blocks, TLS and CVE results
grep -E 'DRDESK_|DATAREEL_DIR|wxWidgets_' build/CMakeCache.txt   # source builds
```

On Windows: the version in Programs and Features, the WebView2 Runtime
version, and `%APPDATA%\sbrowser\sbrowser.log`.

## Problems by area

### Sites

| Symptom | Check |
| --- | --- |
| Blank page, sign-in frame missing, "couldn't verify your browser" | `blocked <host>` in the log; add that exact host (`secure-browser.md`), then reopen the site |
| A change in Site Settings does nothing | The site window reads its settings when it starts: close and reopen it |
| "Browser not supported" or a bot check loops | The user agent (Security > Settings and the site's own); do not fake another browser |
| claude.ai artifacts say the browser isn't supported (Linux) | A known limit: claude.ai refuses WebKit browsers; open artifacts in another browser |
| Signed out every time | `storage` is `ephemeral` or `keep-site-data`; `keep-all` keeps the sign-in |
| A site stopped loading after the bank renewed its certificate | A `cert_pins` entry; check the new certificate before replacing the pin |
| Pop-ups or new windows do nothing | `allow_popups` |

### Start-up

| Symptom | Check |
| --- | --- |
| The guard refuses to start: manifest or ownership | `rpm -V drdesk`, `ls -l`; reinstall the package, never edit the manifest (escalate, 7.3) |
| Sites stay closed after the CVE check | Update WebKitGTK or the WebView2 Runtime; the log names the component |
| "epdb_auth_tool not found" | Install the Encrypted Password Database package (`/usr/bin` on Linux) |
| No taskbar icon (Linux) | 2.0.0-3 or later, then log out and in once |

### Builds

| Symptom | Check |
| --- | --- |
| "DataReel not found in DATAREEL_DIR" | Unpack DataReel as `../datareel` or pass `-DDATAREEL_DIR` |
| sbrowser is not built | `-DDRDESK_SHARED_DATAREEL=ON` and the wxWidgets webview library |
| MSVC C2666 in `gxdbmux.cpp` or `gxddigest.cpp` | DataReel 7.5.2 or later |
| LNK2038 RuntimeLibrary mismatch | `-DDRDESK_STATIC_RUNTIME=ON` for a static-runtime wxWidgets |
| `sbpolicy_test` fails | Stop; report the failing lines |

## Stop and escalate

Escalate at once (`AGENTS.md`, 7.3): a changed or user-writable program
file, any sign a site loaded a host it should not, any exposure of a
password, the password database, a backup or a profile, or a possible
security bug (send it privately, not in a public issue).

## Support summary

Give the person a summary for their team or DataReel
(https://datareel.com/contact.php):

1. DR Desktop version, OS, web engine version; for source builds the
   DataReel version and the build options.
2. `sbpolicy_test` and `rpm -V drdesk` results.
3. The audit log lines around the problem, with times (host names only;
   remove them when the person asks).
4. The smallest steps that show the problem, and the error text.
5. What changed before it, and every command or change already tried.

Never include passwords, the password database, backups, profiles,
private keys or account data.
