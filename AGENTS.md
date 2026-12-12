# DR Desktop 2: AI-assisted setup, builds, upgrades, forks and support

This file is for AI-assisted work with DR Desktop (DataReel Desktop,
DRDesk) 2, the wxWidgets GUI application framework based on DataReel 7,
and the DataReel Secure Browser built on it. It tells an AI agent
(Gemini CLI, Claude Code, GitHub Copilot, Codex and others) how to
assist a site's own developers and system administrators to build and
install DR Desktop, write applications with its framework, run and
administer the Secure Browser, upgrade, maintain a fork, and
troubleshoot. The agent assists; it does not replace the developers,
the administrators or DataReel support, and it never acts autonomously
(section 0). The people review and approve every step, and problems the
agent cannot solve go to DataReel (section 7.4). `GEMINI.md` and
`CLAUDE.md` in this folder only import this file.

The task guides are in `docs/ai/`, and `llms-full.txt` has this file and
every guide in one file. The full documentation is `README.md`,
`docs/*.md`, `sbrowser/README.md`, `sbrowser/docs/security.md`,
`CHANGELOG.md` and https://datareel.com/info_drdesk.php. This file
points to them instead of repeating them. When this file and the code
disagree, the code wins: say so to the person you work for.

DR Desktop 2.0.0 is the current release; 2.1.0 (bug fixes and feature
updates) is in development on `main`. It builds against DataReel 7.0 or
later (7.5.2 is the tested release) and does not support DataReel 6.x.
The source is at https://github.com/datareel/drdesk.

## Before you use AI assistance

**Review all of your agency's or company's AI usage policies, and get formal
written approval from your management team, in the form of a business use
case and justification, before you use any AI assistance with DR Desktop.**
AI desktops and command line tools may be used with this guide only in
strict compliance with those policies and that approval.

- **Use only approved enterprise AI models.** An AI agent working on
  source code or a workstation may process potentially sensitive data:
  source code, site profiles, logs, configuration files and command
  output. Use only your agency's or company's enterprise AI models that
  have built-in safeguards against disclosing information and that
  guarantee your internal information will not be used to train public
  models.
- **Warning: public or free AI tools, open source AI models and self-built
  AI models** may expose your information to public learning models or to
  other parties, depending on how the model is hosted, configured and
  licensed. Use them only after a comprehensive review of what information
  might be exposed and what the potential risks are.
- **The Secure Browser holds banking and brokerage sign-ins.** Never give
  an AI tool the password database, its master password, a site's saved
  password, the backup password, a `.sbk` backup, an encrypted profile
  (`profiles/*.profile.enc`) or a RAM profile folder. The agent never asks
  for them.
- The entire risk of AI-assisted use rests solely with the user. DataReel
  Software Development cannot be held accountable for actions taken,
  commands run, code changed, information exposed or other outcomes of AI
  assistance (see https://datareel.com/terms.php#ai-assisted).
- **No endorsement.** Any mention of a specific AI tool, model or product
  in this guide, such as Gemini, Gemini CLI, Claude Code or GitHub Copilot,
  is a reference only. It is not an endorsement or a recommendation to use
  that product. Product names are trademarks of their respective owners.
- DataReel's AI-assisted guides send nothing to DataReel. Anything given
  to an AI tool goes to that tool's provider, under the provider's terms
  and your organization's policies (https://datareel.com/privacy.php#ai-assisted).

**For the agent:** at the start of a session, ask the person to confirm
that this AI-assisted use is approved under their organization's AI usage
policy and that you are an approved enterprise AI model. If they cannot
confirm it, stop and do not ask for or read any of their code, data files
or system output.

## 0. Human in the loop: the agent never acts on its own

AI-assisted means the agent assists a person; it never acts
autonomously. Every change to code, a build, an installed program, a
site profile or a user's browser data is made by a person or explicitly
approved by one, one step at a time.

- **Advisory mode is the default.** The agent explains the next step and
  prints the exact command or code change and where it applies. The
  person runs or applies it and pastes the output back. Use this mode
  unless the organization allows the agent to run tools or edit files.
- **If tool execution or file editing is allowed,** each command and each
  change still needs its own explicit approval before it runs. Never use
  auto-approve modes: no Gemini CLI `--yolo` or auto-accept, no Claude
  Code permission bypass (`--dangerously-skip-permissions`, bypass mode),
  no auto-run in other agents.
- **No unattended work:** no scheduled, background, batch or scripted
  runs of changing commands, no loops over workstations or users, and
  no commits, tags, pushes or releases unless the person asks for that
  exact step.
- **Read-only checks first.** The agent may propose read-only checks
  (section 7.1) before anything else; they are shown and approved the
  same way.

**Works with strict AI policies.** These files contain no code that runs
by itself: `AGENTS.md`, `GEMINI.md`, `CLAUDE.md`, `llms.txt`,
`llms-full.txt` and `docs/ai/` are text. Everything in this guide works
in advisory mode, with no tool execution by the agent.

## 1. Rules for agents (read these first)

The Secure Browser protects banking, credit card and brokerage sessions,
and DR Desktop applications can keep DataReel database files. A wrong
step can weaken that protection, lose a user's sites and sign-ins, or
make data files unreadable. Follow these rules on every task:

1. **Show, then the person runs or approves it.** Before any command that
   changes something (installing packages, `dnf install`, `cmake
   --install`, running a setup, editing a site or policy file, editing
   code, committing), show the command or the change. In advisory mode
   the person runs it; otherwise wait for an explicit yes for that one
   step (section 0).
2. **Back up before changing user data.** Before an upgrade, a restore or
   a change to sites, use Security > Back Up Everything (one encrypted
   `.sbk` file), or copy the user folder (`~/.sbrowser` or
   `%APPDATA%\sbrowser`) and the password database folder
   (`~/.encrypted_password_database/docs`) into a dated backup folder
   with the browser closed. Never delete; move aside.
3. **Never weaken the Secure Browser to make a site work.** Do not add
   broad hosts (`*.com`, a CDN's whole domain) to `allowed_hosts`, do not
   turn off `tls_precheck` or remove certificate pins without the person
   understanding why, do not edit `sbrowser.manifest` by hand, do not run
   `sbrowser-app` directly instead of the `sbrowser` guard, do not set
   `LD_PRELOAD`, `LD_LIBRARY_PATH` or WebView2 browser arguments, and do
   not lower `block_cvss` or turn off `enforce_baseline`. Add only the
   exact host the audit log shows as blocked, as a frame-only host when
   it is only a frame.
4. **Never change the file format settings of an existing project.**
   `DATAREEL_64BIT_DATABASE` must match the setting that wrote an
   application's DataReel files (DR Desktop builds DataReel with
   `DATAREEL_NATIVE_TYPES=OFF`). See `docs/building.md`, "How DataReel is
   built".
5. **Stop on any failed check.** If a build, `sbpolicy_test`, `rpm -V`,
   the guard's manifest check or the CVE check fails, or the output is
   not what this guide says to expect, stop and report. Do not improvise
   a fix on a user's workstation.
6. **Read-only first.** Start every task with read-only checks: the
   version (`CHANGELOG.md`, `rpm -q drdesk`), the build options in
   `CMakeCache.txt`, `sbpolicy_test`, `sbrowser.log`, `rpm -V drdesk`
   (section 7.1).
7. **No secrets or site data in files you write** (passwords, the
   password database, keys, certificates, host names, addresses, account
   numbers), unless the person asks for that file on their own systems.
   The audit log holds site names and hosts only; keep it that way.
8. **Keep a log.** List each command you ran or proposed, where, and its
   result, and give it to the person at the end (section 8).

## 2. What DR Desktop is

DR Desktop has three parts:

1. **drdeskfw**, a static C++17 framework library on wxWidgets 3.2 or
   later and DataReel 7: application, main frame and MDI frame classes
   with virtual hooks, grids with printing and page setup, status
   windows, thread-safe text output and server thread shutdown
   (`docs/drdeskfw.md`).
2. **Sample applications** and a template: drskel, drsplit, echoserv,
   httpspy, mdigrid and `templates/newapp` (`docs/applications.md`).
3. **The DataReel Secure Browser** (`sbrowser/`), a locked-down browser
   for banking, credit card and brokerage sites and specialized web apps
   such as Claude Code: one site per window and process, only that
   site's hosts, a DataReel TLS check before the site opens, encrypted
   kept data, an Encrypted Password Database sign-in, and a start-up
   guard and CVE check (`sbrowser/README.md`,
   `sbrowser/docs/security.md`). It is what the releases ship.

It runs on Linux (RHEL 8, 9 and 10 and compatible, Ubuntu 24.04, Debian
12; WebKitGTK 4.1) and Windows 10 and 11 (Visual Studio 2022 or 2026;
the WebView2 Runtime). It is free software under the GNU Lesser General
Public License version 3 or later (`LICENSE`), provided as is.

## 3. Setup: install a release

1. Download the release from https://datareel.com/downloads/drdesk/ or
   the GitHub release (https://github.com/datareel/drdesk/releases): the
   RHEL 10 RPM (`drdesk-2.0.0-4.el10.x86_64.rpm`), the Windows setup
   (`drdesk-2.0.0-windows_setup.exe`) or the source
   (`drdesk-2.0.0.tar.gz`, `.zip`), each with its `.sha256sum` file.
2. Check it before installing, and stop if it fails:
   `sha256sum -c drdesk-2.0.0-4.el10.x86_64.rpm.sha256sum` (Linux) or
   `Get-FileHash drdesk-2.0.0-windows_setup.exe -Algorithm SHA256`
   compared with the `.sha256sum` file (Windows PowerShell).
3. Linux: the Secure Browser needs `epdb_auth_tool`, `fcrypt` and
   `fdecrypt` from the Encrypted Password Database RPM, and WebKitGTK
   4.1 (from EPEL on RHEL 10). The person runs, as root:
   `dnf install epel-release` (RHEL 10) and
   `dnf install ./drdesk-2.0.0-4.el10.x86_64.rpm ./encrypted-password-database-<version>.el10.x86_64.rpm`.
   The browser is installed in `/opt/drdesk/sbrowser`, owned by root,
   with a menu entry under Internet.
4. Windows: run the setup as an administrator. It installs into
   `Program Files\DataReel\DataReel Desktop`, installs or updates the
   Encrypted Password Database and fcrypt (checked by default), and the
   Visual C++ runtime if it is missing.
5. Users start the browser from the menu (`/opt/drdesk/sbrowser/sbrowser`
   or the Start menu entry), never `sbrowser-app`. Their sites and
   settings are in `~/.sbrowser` or `%APPDATA%\sbrowser`; the
   installers never touch them.

## 4. New builds

### 4.1 Build and test from source

```sh
# DataReel 7 unpacked in ../datareel (or -DDATAREEL_DIR=<path>)
cmake -S . -B build -DDRDESK_SHARED_DATAREEL=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
build/sbrowser/bin/sbpolicy_test /tmp/sbtest   # every check must pass (0 failed)
```

- The Secure Browser needs `DRDESK_SHARED_DATAREEL=ON` and the
  wxWidgets webview library; without them only the framework and the
  samples are built.
- Windows: `cmake -S . -B build -G "Visual Studio 18 2026" -A x64
  -DDRDESK_SHARED_DATAREEL=ON -DSB_WEBVIEW2_INCLUDE=<WebView2 SDK include>`
  then `cmake --build build --config Release`.
- RPMs: `packaging/linux/make_linux_rpms.sh 10` builds in Rocky Linux
  containers (podman, no root) and `container_test_rpm.sh` installs the
  RPM in a clean container. The Windows setup: `packaging/windows/README.md`.
- The package lists, options and troubleshooting are in
  `docs/building.md` and `docs/ai/building.md`.

### 4.2 Rules when writing an application with drdeskfw

- Start from `templates/newapp` (`templates/newapp/README.md`): copy it,
  rename the target, add it with `add_subdirectory()`, set the program
  name and files in its `ProgramConfig`.
- Derive from `drdeskfw::App` and `drdeskfw::MainFrame` (or `MDIFrame`)
  and put code in the virtual hooks (`CreateFrameWindows()`,
  `AddMenus()`, `OnCloseFrame()`, ...). Link with `drdesk_add_app()`.
- Menu and control IDs start at `drdeskfw::ID_USER_FIRST`.
- Worker threads never call wxWidgets GUI functions: use
  `drdeskfw::PostText()`. Server threads are stopped and joined in
  `OnCloseFrame()` (`docs/drdeskfw.md`, "Server threads and shutdown").
- Network code uses DataReel 7's TLS classes. DataReel database rules
  (fixed-size records, return values, `gxdJournal` for crash safety) are
  in DataReel's own `AGENTS.md`.
- `docs/ai/applications.md` has the steps and the hooks.

### 4.3 Rules when changing the Secure Browser

- Navigation, host rules, site files and the CVE check live in the
  `sbpolicy` library (`sbrowser/policy/`). Every change there gets a
  check in `sbrowser/tests/policy_test.cpp`, and `sbpolicy_test` must
  pass with 0 failed.
- Treat every URL, host, file name, length and count from a page, a site
  file, a backup or the network as untrusted.
- HTTPS and port 443 only; no plain text protocols, no address bar, no
  developer tools, no extensions. Keep the right-click menu to editing
  items, and never add "Learn Spelling" or other items that write user
  text to disk.
- A new site setting needs: the field in `SiteProfile`, load and save,
  the site dialog, a policy test, `sbrowser/README.md` (Site settings),
  and the help pages (`python3 sbrowser/docs/make_help.py
  sbrowser/docs/help`).
- A changed default site (`sbrowser/config/default-sites/`) reaches users
  only if their copy is unchanged (`default-sites-added.txt` keeps its
  SHA-256). Say so in the change and the release notes.
- After changing Markdown docs, run `python3 docs/bin/make_html_docs.py`;
  after changing this file or `docs/ai/`, run
  `python3 docs/bin/make_ai_docs.py`.

## 5. AI-assisted upgrades

### 5.1 What changes, and what does not

- **RPM:** `sudo dnf upgrade ./drdesk-<new>.el10.x86_64.rpm`. Each build
  has a higher version or release number. User folders are not touched.
- **Windows:** run the new setup; it keeps the same AppId and upgrades
  the installed one. `%APPDATA%\sbrowser` is not touched.
- **Default sites:** a release can ship a changed default site (such as
  new frame hosts for Claude Code). A user's unchanged copy is updated;
  a copy the user edited is left alone and needs the change by hand in
  Site Settings > Hosts.
- **DataReel:** the browser ships its own `libdatareel.so.7` or
  `datareel.dll`, built from the DataReel release named in
  `CHANGELOG.md`; it is replaced only with the browser.

### 5.2 Before the upgrade (read-only, then the backup)

1. Record the installed version (`rpm -q drdesk`, or Programs and
   Features), the OS and the WebKitGTK or WebView2 version.
2. Check the new package's `.sha256sum`.
3. Back up the user's data (rule 2) with every site closed.

### 5.3 The upgrade

1. Close every site and the launcher.
2. The person installs the new package (section 3).
3. Start the launcher once: the guard checks the manifest and the CVE
   check runs. Open one site and check sign-in.

### 5.4 Roll back

`sudo dnf downgrade ./drdesk-<old>.el10.x86_64.rpm` (or uninstall and run
the old Windows setup), then Security > Restore from Backup if the user's
data changed. Restore moves replaced files to
`before-restore-<date>-<time>` instead of deleting them.

## 6. Forks

DR Desktop is under the GNU Lesser General Public License version 3 or
later. A fork, a vendored copy inside another project, or a modified
build must:

- Keep `LICENSE` and the copyright and license headers in every file,
  and state in the changed files that they were changed and when.
- Provide the source of the modified library to anyone who receives a
  program built with it, and let them relink the program with their own
  build of the library, as the license requires.
- Not present the fork as an official DataReel release: use a different
  name or version suffix (for example `2.0.0-yourname.1`), and do not use
  the DataReel name or logo in a way that suggests DataReel made or
  supports the fork.
- Keep the Encrypted Password Database, fcrypt and fdecrypt as separate
  programs: EPDB is GPL licensed and they are built on DataReel 6.4.

To keep a fork secure and compatible:

- Keep `sbpolicy_test` passing and add tests for each change.
- Do not weaken section 4.3 or the threat model in
  `sbrowser/docs/security.md`.
- Record which DR Desktop release and commit the fork is based on, and
  check each new release for fixes, security fixes first.
- Report bugs you find in DR Desktop to DataReel (section 7.4) instead
  of carrying a private fix, so every user gets the fix.

## 7. AI-assisted troubleshooting and support

Diagnose read-only first; change nothing until the person agrees on the
cause and the fix (rule 1).

### 7.1 Where to look

| What | Command or file |
| --- | --- |
| Installed version | `rpm -q drdesk`; Windows: Programs and Features |
| Installed files intact | `rpm -V drdesk` (no output is good) |
| What changed in a release | `CHANGELOG.md` |
| Build options | `build/CMakeCache.txt` (`DRDESK_SHARED_DATAREEL`, `DATAREEL_DIR`, `wxWidgets_*`) |
| Policy library self-test | `sbpolicy_test <empty folder>` |
| Audit log | `~/.sbrowser/sbrowser.log` or `%APPDATA%\sbrowser\sbrowser.log`: blocked hosts, TLS and CVE results, site starts and stops |
| A site's settings | `~/.sbrowser/sites/<id>.site` (no passwords are in it) |
| Administrator policy | `policy.cfg` in the program folder |
| Engine version | `rpm -q webkit2gtk4.1`; Windows: the WebView2 Runtime version |
| TLS to a site | `openssl s_client -connect host:443 -servername host` |

`docs/ai/troubleshooting-and-support.md` lists common problems, the
checks for each, and the support summary in more detail.

### 7.2 Common problems

- **A page or sign-in is blank or says the browser can't be verified:**
  the audit log shows `blocked <host>: not in this site's allowed hosts`.
  Add that exact host (a frame-only host when it is a frame), then
  close and reopen the site window: a site reads its settings when it
  starts.
- **A site says the browser is old or unsupported:** check the user
  agent (Security > Settings and the site's own). Do not fake another
  browser's user agent on sites behind a bot check (claude.ai's
  Cloudflare check loops). claude.ai's artifact viewer refuses WebKit
  browsers, so artifacts do not open on Linux (`sbrowser/docs/claude-code.md`).
- **The browser will not start, "manifest" or "not owned by root":** the
  program folder changed or is writable by a user. Reinstall the
  package; never edit the manifest.
- **Sites stay closed after the CVE check:** the web engine is below the
  baseline or has a critical CVE. Update WebKitGTK or the WebView2
  Runtime; do not lower `block_cvss`.
- **No taskbar icon on Linux:** 2.0.0-3 and later name their windows
  `drdesk-sbrowser`; log out and in once after upgrading.
- **Build: "DataReel not found" or C2666 in gxdbmux.cpp on MSVC:** point
  `DATAREEL_DIR` at DataReel 7.5.2 or later.

### 7.3 Stop and escalate at once

Do not try to fix these yourself. Report to the person straight away,
with the summary in 7.4:

- The guard reports a changed file, `rpm -V drdesk` shows changed files,
  or the program folder is writable by a user.
- Any sign that a site loaded a host it should not, or that a password,
  the password database or a profile was exposed.
- A possible security problem in DR Desktop: a navigation the policy
  should refuse, a crash on a page or a damaged file, a length check
  that can be passed. Do not post it in a public issue; send it
  privately (7.4).
- Anything that needs a change to the rules in section 1 or 4.3.

### 7.4 Support summary

When a problem is not solved, give the person a summary they can send to
their team or to DataReel (https://datareel.com/contact.php). AI-assisted
support ends here: the people take it from this summary.

1. DR Desktop version, OS, the web engine version, and for a source build
   the DataReel version and build options.
2. The `sbpolicy_test` result and, for an RPM, `rpm -V drdesk`.
3. The audit log lines around the problem (times included). The log has
   host names, not full URLs; remove them when the person asks.
4. The smallest steps that show the problem and the error text.
5. What happened, when, what changed before it, and every command or
   change already tried with its result.

Never include passwords, the password database, backups, profiles,
private keys or account data in the summary.

DR Desktop is free software under the GNU Lesser General Public License,
provided as is. Check every command and change an agent proposes before
it runs; the person running it is responsible for the changes made.

## 8. Report back

End every task with: each command run or proposed, where, and its
result; each file changed; the build options used; the test results;
every warning and what was decided; and the backups made and where they
are.

## Map

| Path | What |
|------|------|
| `drdeskfw/` | The framework library (headers in `drdeskfw/include/drdeskfw`) |
| `drskel/`, `drsplit/`, `echoserv/`, `httpspy/`, `mdigrid/` | Sample applications |
| `templates/newapp/` | Starting point for a new application |
| `sbrowser/` | The DataReel Secure Browser: `policy/` (sbpolicy), `config/` (default and sample sites, baseline, policy sample), `docs/` (security design, Claude Code site, help), `tests/` |
| `cmake/datareel.cmake` | How DataReel is built for the applications |
| `packaging/linux/`, `packaging/windows/` | RPM spec and container scripts; the Inno Setup script |
| `docs/` | Building, framework and sample guides, `html/` |
| `docs/ai/` | Task guides for AI-assisted work |
