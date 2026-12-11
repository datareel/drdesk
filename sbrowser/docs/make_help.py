# Writes the help pages in docs/help: python3 docs/make_help.py docs/help
# Edit the pages here, run it, and commit both.
import sys, os
OUT = sys.argv[1]
VER = "1.4"
def page(name, title, body):
    html = f'''<!doctype html>
<html lang="en" data-bs-theme="light"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title} - DataReel Secure Browser {VER} Help</title>
<link rel="stylesheet" href="help.css">
<script>if (window.matchMedia && matchMedia('(prefers-color-scheme: dark)').matches) document.documentElement.setAttribute('data-bs-theme', 'dark');</script>
</head><body><div class="help-wrap">
<p class="help-top">DataReel Secure Browser {VER} help, installed with the program</p>
<h1 class="help-title">{title}</h1>
<article class="dr2-doc">
{body.strip()}
</article>
<p class="help-nav"><a href="index.html">Help contents</a></p>
</div></body></html>
'''
    open(os.path.join(OUT, name), 'w').write(html)

PAGES = [
 ("start.html", "Getting Started"),
 ("sites.html", "Adding and Organizing Sites"),
 ("links.html", "Site Links and Launcher Icons for a Page"),
 ("password_database.html", "The Password Database and Signing In"),
 ("security_keys.html", "Security Keys, YubiKeys and Smart Cards"),
 ("keep_open.html", "Keeping a Site Open, Idle Sign-out and Site Data"),
 ("backup.html", "Backup and Restore (Linux and Windows)"),
 ("security.html", "Security Checks, the Audit Log and the Screen Lock"),
 ("settings.html", "Settings Reference"),
 ("troubleshooting.html", "Troubleshooting"),
]

idx = "\n".join(f'<li><a href="{n}">{t}</a></li>' for n, t in PAGES)
page("index.html", "DataReel Secure Browser Help", f'''
<p>The DataReel Secure Browser is a locked-down browser for banking, credit
card, brokerage and other sites you sign in to. It is not a general web
browser: each site you use gets an icon in the launcher, and each icon opens
that one site in its own window and process, with its own settings, and only
the web hosts you allow for it.</p>
<ul>
<li>Every site is separate: sites never share cookies, saved data or a sign-in.</li>
<li>HTTPS only. DataReel checks the site's certificate before the page loads, and certificate errors can never be clicked through.</li>
<li>User names and passwords are kept in an Encrypted Password Database and typed into the sign-in page for you, only on the site's own hosts.</li>
<li>Security keys (YubiKey, FIDO2) and smart cards (CAC, PIV) for sites that use them.</li>
<li>Kept site data is encrypted with fcrypt. Everything can be backed up to one encrypted file and restored on Linux or Windows.</li>
<li>A vulnerability (CVE) check of the web engine and libraries at start-up.</li>
</ul>
<p>These pages are installed with the program and need no network. Help &gt; Help Contents (F1) opens them in your default web browser.</p>
<h2>Help Pages</h2>
<ul>
{idx}
</ul>
<p>Administrators and developers: the README.md and docs/security.md files in the source cover building, installing, the administrator policy file and the security design.</p>
''')

page("start.html", "Getting Started", '''
<h2>Starting the browser</h2>
<ul>
<li><b>Linux:</b> start <code>sbrowser</code> from the folder the browser was installed or unpacked in (for example <code>/opt/sbrowser/sbrowser</code>). Start <code>sbrowser</code>, never <code>sbrowser-app</code>: <code>sbrowser</code> first checks that no program file was changed. If your shell sets <code>LD_LIBRARY_PATH</code>, start it with <code>env -u LD_LIBRARY_PATH ./sbrowser</code>; the browser refuses to start while it is set, because it can load other code into the program.</li>
<li><b>Windows:</b> start <code>sbrowser.exe</code> from its program folder.</li>
</ul>
<p>The first window is the <b>launcher</b>: one icon per site, and folder icons. Click an icon to open the site; right click it for its menu (Open, Links, Settings, Move to Folder, Remove).</p>
<h2>Your first site</h2>
<ol>
<li>File &gt; Add Site (Ctrl+N), or File &gt; Import Site File to use one of the samples in the <code>sample-sites</code> folder.</li>
<li>Type a name and the https start page, for example <code>https://www.chase.com/</code>. The start page's host is allowed; add the site's other hosts on the Hosts tab (see <a href="sites.html">Adding and Organizing Sites</a>).</li>
<li>On the Sign-in tab, type your user name and password to keep them in the password database (see <a href="password_database.html">The Password Database and Signing In</a>). The first time, the browser asks you to make the database and choose its master password.</li>
<li>Click OK, then click the new icon. The site opens after DataReel has checked its certificate.</li>
</ol>
<h2>The site window</h2>
<ul>
<li>Toolbar: Back, Forward, Reload, Home (the start page), Links, the page's address (read only), Certificate, Sign in and End session.</li>
<li>The title bar and the status bar show the site's name and the page's title.</li>
<li>Right click the address to copy it, add the page to the site's links, or make a launcher icon for it (<a href="links.html">Site Links</a>).</li>
<li>Right click in the page to cut, copy, paste or select all, or to copy a link. Site &gt; Find in Page (Ctrl+F) finds text on the page; F3 finds the next match.</li>
<li>Sites that allow pop-ups (Site settings, Features) open them, such as a Sign in with Google window, in a small window of their own on Linux, with the same rules as the site's window.</li>
<li><b>End session</b> (Ctrl+Shift+Q) closes the site and removes its session. Closing the window does the same.</li>
</ul>
<h2>What it needs</h2>
<ul>
<li>Linux: WebKitGTK (the web engine), and for the password database and encrypted site data the Encrypted Password Database package, which includes fcrypt.</li>
<li>Windows 11: the Microsoft Edge WebView2 Runtime (part of Windows 11), and the Encrypted Password Database setup, which includes fcrypt.</li>
<li>Keep the system updated: the browser is only as secure as its web engine, and the CVE check refuses to open sites when the engine needs an update.</li>
</ul>
''')

page("sites.html", "Adding and Organizing Sites", '''
<p>File &gt; Add Site makes a new site; right click an icon &gt; Settings changes one. The dialog has these tabs:</p>
<table>
<tr><th>Tab</th><th>What it holds</th></tr>
<tr><td>General</td><td>The site's file name (a-z, 0-9, - and _), name, https start page, icon, idle sign-out, folder, "Keep this site open" and "Reload the page every".</td></tr>
<tr><td>Hosts</td><td>Allowed hosts, frame-only hosts, certificate pins, and the DataReel TLS check.</td></tr>
<tr><td>Links</td><td>The site's other pages (Gmail, Drive...), one "Name | https://..." per line.</td></tr>
<tr><td>Privacy &amp; storage</td><td>What is kept when the site closes, the user agent, clipboard clearing and screen capture.</td></tr>
<tr><td>Features</td><td>JavaScript, pop-ups, downloads, clipboard, spell checking, WebRTC, camera and microphone, notifications, location, full screen. Everything not ticked is refused without asking.</td></tr>
<tr><td>Sign-in</td><td>The user name and password, automatic fill, smart card and security key sign-in.</td></tr>
</table>
<h2>Allowed hosts</h2>
<p>A site window only shows pages from its allowed hosts. One host per line:</p>
<ul>
<li><code>bank.com</code> allows that host only.</li>
<li><code>*.bank.com</code> allows every host under bank.com (<code>www.bank.com</code>, <code>secure.bank.com</code>), but not bank.com itself: list both when you need both.</li>
<li><b>Frame-only hosts</b> may only appear inside the site's pages: sign-in, captcha and fraud check services from other companies.</li>
</ul>
<p>When a page tries to go elsewhere, the window shows "Blocked <i>host</i>" and the audit log records it. If the host belongs to the site (a bank's second domain, for example), add it in Site Settings.</p>
<h2>Certificate pins</h2>
<p>"Get the start page's certificate" reads the site's certificate with DataReel and offers to add its SHA-256 fingerprint as a pin. With pins, the site opens only when its certificate matches one of them. Sites change certificates from time to time; when a pin fails, check the new certificate before you add it.</p>
<h2>Folders</h2>
<ul>
<li>File &gt; New Folder makes a folder in the folder shown. "A/B" makes a folder inside another, up to 8 deep.</li>
<li>Move a site with its right-click Move to Folder, or set its folder on the General tab. Add Site puts the new site in the folder shown.</li>
<li>A folder's right-click menu renames it (its sites move with it) or removes it once it is empty.</li>
<li>The path bar (All sites &gt; Brokerage &gt; Retirement) and the Up button move between folders.</li>
</ul>
<h2>Removing a site</h2>
<p>Right click the icon &gt; Remove. The site's kept data is deleted too, and you are offered to remove its record from the password database.</p>
''')

page("links.html", "Site Links and Launcher Icons for a Page", '''
<p>Some sites have several parts: Google has Gmail, Drive, Calendar and Chat. Every launcher icon is its own site with its own session, so an icon for each part would make you sign in (and touch your security key) once per icon. Use <b>links</b> instead: one site, one sign-in, and a menu of its pages.</p>
<h2>Using links</h2>
<ul>
<li>In the site window: the <b>Links</b> menu, or the Links button on the toolbar. The page opens in the same window and session.</li>
<li>In the launcher: right click the site's icon &gt; Links. If the site is open, its window goes to the link; if it is closed, it opens at the link.</li>
</ul>
<h2>Adding links</h2>
<ul>
<li>Go to the page, then Links &gt; Add This Page to the Site's Links (or right click the address). Give it a name.</li>
<li>Or type them on the site's Links tab, one per line: <code>Drive | https://drive.google.com/</code></li>
<li>Every link must be an https page on one of the site's allowed hosts. For Google, allow <code>*.google.com</code> and <code>accounts.google.com</code>.</li>
<li>A site can have up to 30 links. A link whose host is later removed from the allowed hosts is dropped.</li>
<li>The part of an address after "?" or "#" is not kept when a page is added, so no session information is saved in the site file.</li>
</ul>
<h2>Recent pages</h2>
<p>A site can remember the pages you opened last, so you can get back to them after the window closes or the computer restarts: the <b>Recent</b> menu and toolbar button in the site window, newest first. Turn it on in Site Settings &gt; Links: "Recent pages to remember" (up to 20) and, to list only some pages, "Only pages whose path starts with" (for example <code>/code/session_ /chat/</code>).</p>
<ul>
<li>The list is kept with the site's data, so it lasts between sessions only when the site keeps data (Privacy &amp; storage), and it is encrypted with that data while the site is closed.</li>
<li>Only the page's address up to "?" or "#", and its title, are kept.</li>
<li>Recent &gt; Clear Recent Pages empties it.</li>
</ul>
<h2>Claude Code</h2>
<p>The browser comes with a <b>Claude Code</b> site for Claude Code on the web (claude.ai/code), its Remote Control sessions and Claude chats. It is added to your sites the first time the launcher starts; if you remove it, it is not added again. It stays signed in (its data is encrypted while it is closed), allows claude.ai, Google sign-in and github.com, and its Recent menu lists your last 20 sessions and chats. Sign in with your email and the code claude.ai shows, or with Google.</p>
<h2>A launcher icon for a page</h2>
<p>When you do want a separate icon (and a separate session), right click the address &gt; Add Launcher Icon for This Page, and choose <b>In All Sites</b>, the site's own folder, or <b>In a New Folder</b>. The new icon has a copy of the site's settings and starts at that page. Its sign-in is not copied: save the user name and password on its Sign-in tab. The launcher shows the new icon within a few seconds.</p>
''')

page("password_database.html", "The Password Database and Signing In", '''
<p>The browser keeps every site's user name and password in one <b>Encrypted Password Database</b> (EPDB), opened with one master password. The site files hold no password.</p>
<table>
<tr><th>System</th><th>Where the database is</th></tr>
<tr><td>Linux</td><td><code>~/.encrypted_password_database/docs/sbrowser.ehd</code> (and <code>.ehx</code>)</td></tr>
<tr><td>Windows</td><td><code>%USERPROFILE%\\.encrypted_password_database\\docs\\sbrowser.ehd</code></td></tr>
</table>
<p>This is the Encrypted Password Database's own documents folder. Version 1.4 copies a database from the older place (<code>vault</code> in the browser's user folder) there once, and keeps the old files as a backup.</p>
<h2>Saving a sign-in</h2>
<ol>
<li>Right click the site's icon &gt; Settings, Sign-in tab.</li>
<li>Type the user name and password, and click OK. The launcher asks for the master password and saves them in the site's record.</li>
</ol>
<p>"Saved (type to change)" in the fields means a sign-in is saved; leave them empty to keep it.</p>
<h2>Automatic fill</h2>
<p>With "Fill in the user name and password automatically" (on by default), the saved user name and password are typed into the sign-in page as its fields appear:</p>
<ul>
<li>Two-step pages, such as Google's, where the password field comes after the user name.</li>
<li>Sign-in frames on the site's own hosts.</li>
<li>Pages that remember your user name: only the password is typed.</li>
</ul>
<p>Only empty fields are filled, only on the site's allowed https hosts after the certificate checks, and the form is never sent for you. <b>Sign in</b> on the toolbar (Ctrl+Shift+L) fills the page on request. On Windows, use Sign in.</p>
<h2>The master password</h2>
<ul>
<li>By default it is asked each time a site opens.</li>
<li>Security &gt; Settings: "Keep the master password for" N minutes keeps it in the launcher's memory until no site has opened for that long; "Keep it until I quit the launcher" keeps it until you quit.</li>
<li>Either way it is forgotten when the screen locks, with Security &gt; Lock Password Database, and when the launcher closes.</li>
</ul>
<h2>Kept site data</h2>
<p>The database also holds each site's <b>data key</b>, a random key that encrypts the site's kept data (see <a href="keep_open.html">Site Data</a>), so no site has a password of its own to remember.</p>
<h2>Opening it in EPDB</h2>
<p>Security &gt; Open Password Database in EPDB starts the Encrypted Password Database program in the database's folder; choose File &gt; Open there. You can view records, back the database up and change the master password. Close it there before you open sites: while EPDB has it open, the browser cannot use it.</p>
''')

page("security_keys.html", "Security Keys, YubiKeys and Smart Cards", '''
<h2>Security keys and passkeys (FIDO2, U2F)</h2>
<p>Sites such as Google can sign you in with a security key: "Use your security key" or 2-Step Verification. Turn on <b>Allow sign-in with a security key</b> on the site's Sign-in tab.</p>
<ul>
<li>When the site asks, a window says "Touch your security key to sign in to <i>host</i>". Touch the key. If the key has a PIN and the site asks for it, you type it first.</li>
<li>A wrong PIN is asked again with the tries left; the last try needs a confirmation, because a key locks after too many wrong PINs.</li>
<li>Linux: your user needs access to the key (RHEL and Ubuntu give it to the person at the console). Windows: Windows shows its own security key window.</li>
<li>The site does not learn the model of your key. Only the site's own hosts can ask.</li>
<li>Choose "Use a security key" on the site: passkey autofill and phones as keys are not offered.</li>
</ul>
<h2>Smart cards and YubiKey PIV certificates</h2>
<p>Some sites sign in with a certificate on a smart card (DoD CAC, PIV) or a YubiKey in PIV mode. Turn on <b>Allow certificate sign-in</b> on the Sign-in tab. "Show card certificates" lists the certificates on the inserted cards without a PIN.</p>
<ul>
<li>Linux needs OpenSC and pcscd (<code>dnf install opensc pcsc-lite</code>, <code>systemctl enable --now pcscd.socket</code>). When the site asks, choose a certificate and type the card's PIN; the page loads again with it.</li>
<li>Windows lists the certificates the site accepts and asks for the PIN itself.</li>
<li><b>Never guess a PIN.</b> Each wrong PIN uses up one of the card's tries, and a locked CAC needs the card office. The browser asks before the last try.</li>
</ul>
<h2>YubiKey one-time codes</h2>
<p>A YubiKey that types a code when touched works everywhere: it types like a keyboard.</p>
''')

page("keep_open.html", "Keeping a Site Open, Idle Sign-out and Site Data", '''
<h2>Idle sign-out</h2>
<p>A site closes after 10 minutes without use (General tab, "Sign out after idle"; 0 turns it off), with a warning a minute before. The session is removed and the clipboard cleared.</p>
<h2>Keeping a site open</h2>
<p>For a page that must stay open, such as a trading or alert page, tick <b>Keep this site open</b>: there is no idle sign-out, and it stays signed in until you choose End session or close it. <b>Reload the page every</b> 1, 5, 10, 15 or 30 minutes or 1 hour keeps sites that end quiet sessions busy:</p>
<ul>
<li>It loads the page shown again as a new request, so a form is never sent twice.</li>
<li>It only reloads the site's own pages after the certificate checks passed.</li>
<li>It waits while you are using the window.</li>
</ul>
<p>A site kept open is open to anyone at the computer: lock your screen when you leave.</p>
<h2>What is kept when a site closes</h2>
<table>
<tr><th>Choice (Privacy &amp; storage)</th><th>Kept</th><th>Use for</th></tr>
<tr><td>Keep nothing (the default)</td><td>Nothing. You sign in each time.</td><td>Banks and cards</td></tr>
<tr><td>Keep site data, not cookies</td><td>Site settings and layouts; you still sign in each time.</td><td>Webull chart layouts</td></tr>
<tr><td>Keep everything</td><td>Cookies too, so "remember this device" works.</td><td>Sites that ask for a code on every new device</td></tr>
</table>
<p>With "Encrypt kept site data" (Security &gt; Settings, on by default), kept data is stored only as an fcrypt-encrypted file, with the site's data key from the password database. While the site is open it is unpacked to a memory folder, and it is packed, encrypted and wiped when the site closes.</p>
''')

page("backup.html", "Backup and Restore (Linux and Windows)", '''
<p>One backup file holds everything the browser keeps, and it restores on this computer, another Linux computer, or Windows 11, in either direction.</p>
<h2>Making a backup</h2>
<ol>
<li>Close every open site.</li>
<li>Security &gt; Back Up Everything. Choose where to save it, for example <code>sbrowser-backup-2026-12-03.sbk</code>.</li>
<li>Type a <b>backup password</b> twice, at least 12 characters. Use another password than the password database's, and keep it apart from the backup: without it the backup cannot be opened.</li>
</ol>
<p>The backup holds your sites (with their folders, links and settings), the browser settings, the site icons, the kept site data and the password database. It is encrypted with fcrypt, and checked by decrypting it again after it is written. Make one regularly and keep a copy off the computer.</p>
<h2>Restoring</h2>
<ol>
<li>Close every open site. On a new computer, install the browser and the Encrypted Password Database first.</li>
<li>Security &gt; Restore from Backup, choose the file and type its password.</li>
<li>Check what the backup holds (its date, the system it was made on, the sites) and choose Yes.</li>
</ol>
<p>Nothing is deleted: the sites, settings and password database it replaces are moved to a <code>before-restore-<i>date-time</i></code> folder in the browser's user folder (<code>~/.sbrowser</code>, or <code>%APPDATA%\\sbrowser</code> on Windows).</p>
<h2>Between Linux and Windows</h2>
<ul>
<li>Sites, folders, links, settings, icons and the password database (user names, passwords and data keys) move as they are. The password database goes to that computer's <code>.encrypted_password_database\\docs</code> folder.</li>
<li>The web engine's own data (cookies, "remember this device") comes back only on the same system: Linux to Linux, or Windows to Windows. From the other system, each site signs in once again, and the password database still fills in the sign-in.</li>
<li>A site that signs in from another EPDB database keeps its path: choose the file again on its Sign-in tab if it is somewhere else.</li>
</ul>
''')

page("security.html", "Security Checks, the Audit Log and the Screen Lock", '''
<h2>Certificates</h2>
<p>Before a site opens, DataReel's TLS check verifies its certificate and host name (Hosts tab, on by default). The address shows "Secure" and the host, or "(pinned)" with pins. Certificate errors close the page; there is no way to click past them. The Certificate button shows what was checked.</p>
<h2>Vulnerability (CVE) check</h2>
<p>When the launcher starts, the web engine, the TLS libraries, wxWidgets, DataReel and the browser's own library are compared with an offline baseline and looked up in OSV.dev and the NVD (only component names and versions are sent). Security &gt; Security Status shows the results. Sites stay closed while the web engine is older than the baseline or has a vulnerability at or above the score in Settings (9.0 by default): install the system updates and start the browser again.</p>
<h2>Audit log</h2>
<p>Security &gt; Show Audit Log: sites opened and closed, blocked hosts, certificate results, sign-in and security key events, backups. It holds host names, never full addresses, passwords or PINs.</p>
<h2>When the screen locks</h2>
<p>A kept master password is forgotten when the screen locks. Sites stay open, but the next one asks for the master password.</p>
<h2>What the browser never does</h2>
<ul>
<li>No plain http pages, other ports or user names in addresses.</li>
<li>No developer tools, plug-ins, the engine's own password saving or form autofill.</li>
<li>No page can read another site's cookies or data.</li>
</ul>
''')

page("settings.html", "Settings Reference", '''
<h2>Security &gt; Settings</h2>
<table>
<tr><th>Setting</th><th>What it does</th></tr>
<tr><td>Check when the launcher starts</td><td>Runs the CVE check at start-up.</td></tr>
<tr><td>Ask OSV.dev and the NVD</td><td>The online part of the CVE check (sends component names and versions only).</td></tr>
<tr><td>Refuse to open sites when a component is older than the baseline</td><td>Keeps sites closed until the system is updated.</td></tr>
<tr><td>Refuse to open sites if the web engine has a CVE scored at least</td><td>CVSS score, 9.0 by default; 0 turns it off.</td></tr>
<tr><td>Encrypt kept site data</td><td>Kept site data is stored only encrypted with fcrypt.</td></tr>
<tr><td>Keep the master password for</td><td>Idle minutes to keep it (0: ask each time), or "Keep it until I quit the launcher".</td></tr>
<tr><td>Show the page's address in site windows</td><td>The full address next to the toolbar (off: only the host).</td></tr>
<tr><td>Default user agent</td><td>What sites are told about the browser; empty: the engine's own.</td></tr>
<tr><td>Extra CA file, Timeout</td><td>For the DataReel TLS check (a company certificate authority).</td></tr>
<tr><td>Write an audit log</td><td>Site, host names and events, never full addresses.</td></tr>
</table>
<p>Settings your administrator set (policy.cfg) cannot be changed and say so.</p>
<h2>Site settings</h2>
<table>
<tr><th>Setting</th><th>Default</th><th>What it does</th></tr>
<tr><td>Sign out after idle</td><td>10 minutes</td><td>Closes the site when unused; 0 off.</td></tr>
<tr><td>Keep this site open</td><td>off</td><td>No idle sign-out.</td></tr>
<tr><td>Reload the page every</td><td>off</td><td>1, 5, 10, 15, 30 minutes or 1 hour.</td></tr>
<tr><td>Folder</td><td>top level</td><td>Launcher folder, for example Banking or Brokerage/Retirement.</td></tr>
<tr><td>Allowed hosts</td><td>the start page's host</td><td>Hosts the window may show.</td></tr>
<tr><td>Frame-only hosts</td><td></td><td>Hosts allowed only inside the site's pages.</td></tr>
<tr><td>Certificate pins</td><td></td><td>SHA-256 fingerprints; one must match.</td></tr>
<tr><td>DataReel TLS check</td><td>on</td><td>Checks the certificate before the site opens.</td></tr>
<tr><td>Links</td><td></td><td>The site's pages for the Links menu.</td></tr>
<tr><td>Storage</td><td>Keep nothing</td><td>Keep nothing, keep site data, or keep everything.</td></tr>
<tr><td>User agent</td><td>the default</td><td>For sites that check the browser (Chase).</td></tr>
<tr><td>Clear the clipboard when the site closes</td><td>on</td><td></td></tr>
<tr><td>Keep the window out of screenshots</td><td>on</td><td>Windows 10 2004 and later.</td></tr>
<tr><td>Features</td><td>JavaScript on, the rest off</td><td>Pop-ups, downloads, clipboard, spell checking, WebRTC, camera and microphone, notifications, location, full screen.</td></tr>
<tr><td>User name, Password</td><td></td><td>Kept in the password database.</td></tr>
<tr><td>Fill in automatically</td><td>on</td><td>Types the saved sign-in as its fields appear.</td></tr>
<tr><td>Allow certificate sign-in</td><td>off</td><td>Smart card or YubiKey PIV certificate.</td></tr>
<tr><td>Allow sign-in with a security key</td><td>off</td><td>FIDO2 or U2F key, such as a YubiKey.</td></tr>
<tr><td>Another EPDB database, Record</td><td></td><td>Advanced: sign in from a record in another database.</td></tr>
</table>
''')

page("troubleshooting.html", "Troubleshooting", '''
<table>
<tr><th>What you see</th><th>What to do</th></tr>
<tr><td>The user name or password is not filled in</td><td>Check that the site has a saved sign-in (Settings, Sign-in tab shows "Saved") and that "Fill in automatically" is on. The page must be on one of the site's allowed hosts. Try Sign in on the toolbar.</td></tr>
<tr><td>"Blocked <i>host</i>"</td><td>The page went to a host that is not the site's. If it belongs to the site, add it on the Hosts tab (or as a frame-only host for sign-in and captcha services).</td></tr>
<tr><td>Chase shows "System Requirements"</td><td>Chase checks the browser version. Use the default user agent in Security &gt; Settings, or set the site's user agent to a current one.</td></tr>
<tr><td>"There was a problem" when using a security key on Google</td><td>Check "Allow sign-in with a security key" is on for the site, the key is plugged in, and the audit log for "security key request refused" and its reason.</td></tr>
<tr><td>"The password database is open in another program"</td><td>Close it in the Encrypted Password Database program, then try again.</td></tr>
<tr><td>The master password is asked again</td><td>It is forgotten when the screen locks, after the idle time in Settings, or with Lock Password Database.</td></tr>
<tr><td>"Certificate pin failed"</td><td>The site's certificate changed. Check the new one with Get the start page's certificate, and update the pins.</td></tr>
<tr><td>Sites cannot be opened: "Security update needed"</td><td>Install the system updates (the web engine) and start the browser again. Security Status lists the details.</td></tr>
<tr><td>Linux: the browser will not start and mentions LD_LIBRARY_PATH</td><td>Start it with <code>env -u LD_LIBRARY_PATH ./sbrowser</code>.</td></tr>
<tr><td>"The browser was updated or moved while it was running"</td><td>Quit and start it again.</td></tr>
<tr><td>A smart card PIN is refused</td><td>Stop. Do not guess: each wrong PIN uses a try, and a locked CAC needs the card office.</td></tr>
<tr><td>Back Up or Restore says sites are open</td><td>Close every site window first.</td></tr>
</table>
<p>The audit log (Security &gt; Show Audit Log) records why a page, a host, a certificate or a security key request was refused.</p>
''')
