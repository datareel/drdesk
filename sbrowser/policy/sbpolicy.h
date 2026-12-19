// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: sbpolicy.h
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 11/30/2026
// Date Last Modified: 12/04/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// ---------- Include File Description and Details  ---------- //
// ----------------------------------------------------------- //
/*
This library is free software; you can redistribute it and/or
modify it under the terms of the GNU Lesser General Public
License as published by the Free Software Foundation; either
version 3 of the License, or (at your option) any later version.

This library is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
Lesser General Public License for more details.

You should have received a copy of the GNU Lesser General Public
License along with this library. If not, see
<https://www.gnu.org/licenses/>.

sbpolicy: the security policy of the DataReel Secure Browser, built as
a shared library (libsbpolicy.so, sbpolicy.dll) so it can be patched
without rebuilding the browser. It holds every decision the browser
makes about what may load:

- Site profiles and application settings, read and written as
  DataReel gxConfig files (one file per site)
- The navigation rules: HTTPS only, the site's host allowlist, no
  user names or passwords in URLs, and a strict host name syntax
- The TLS check that runs before a site opens: DataReel gxSSL checks
  the certificate chain and host name and reads the SHA-256
  certificate fingerprint for pinning
- Vulnerability (CVE) lookups for the browser's components: OSV.dev
  for Linux distribution packages, the NVD for everything else, and
  an offline minimum version baseline
- The audit log (DataReel LogFile)

No function here touches wxWidgets, so the policy can be tested
without a display (sbrowser/tests/policy_test.cpp).
*/
// ----------------------------------------------------------- //
#ifndef __SB_POLICY_HPP__
#define __SB_POLICY_HPP__

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#if defined(_WIN32) && defined(SBPOLICY_SHARED)
#  if defined(SBPOLICY_EXPORTS)
#    define SBPOLICY_API __declspec(dllexport)
#  else
#    define SBPOLICY_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__) && defined(SBPOLICY_SHARED)
#  define SBPOLICY_API __attribute__((visibility("default")))
#else
#  define SBPOLICY_API
#endif

namespace sbpolicy {

// Version of this library. The browser shows it and the CVE check
// compares it with the baseline, so a patched library is visible.
SBPOLICY_API const char *Version();

// ------------------------------------------------------------------
// Site profiles
// ------------------------------------------------------------------
enum class StorageMode {
  Ephemeral = 0,    // Nothing kept: the profile is deleted at close
  KeepSiteData = 1, // Keep local storage and IndexedDB, delete cookies
  KeepAll = 2       // Keep everything, cookies included
};

SBPOLICY_API const char *StorageModeName(StorageMode m);
SBPOLICY_API bool ParseStorageMode(const std::string &s, StorageMode &m);

// 12/03/2026: a named page of the site (Gmail, Drive, Calendar on one
// Google site), opened in the site's window with its session
struct SiteLink
{
  std::string name;  // 1 to 40 characters, no "|"
  std::string url;   // https, on the site's allowed hosts, no "#"
};
const int kMaxSiteLinks = 30;

// 12/04/2026: a page the site window remembers, so a session can be
// opened again after the window closes or the computer restarts (a
// Claude Code session, a conversation). Kept in the site's own data
// folder, which is encrypted at rest with the site's kept data.
struct RecentPage
{
  std::string url;   // https://host/path: no query or fragment
  std::string title; // The page's title, at most 120 bytes, one line
  int64_t time = 0;  // Last seen, seconds since 1970
};
const int kMaxRecentPages = 20;
const int kMaxRecentPaths = 10;

struct SBPOLICY_API SiteProfile
{
  std::string id;        // File name: [a-z0-9_-], 1 to 40 characters
  std::string name;      // Shown under the icon and in the title
  std::string start_url; // https URL opened by the icon
  std::string icon;      // PNG file, or empty for the site's own icon
  // With no icon file: use the site's own icon (favicon), saved by the
  // site window from the engine the first time the site opens. Off, or
  // until then: a letter tile.
  bool site_icon = true;

  // Hosts the window may show. "bank.com" is that host only;
  // "*.bank.com" is any host under it, not bank.com itself.
  std::vector<std::string> allowed_hosts;
  // Extra hosts allowed only inside frames (sign-in, captcha and
  // fraud check frames from other companies)
  std::vector<std::string> frame_hosts;
  // SHA-256 certificate fingerprints. When set, the certificate must
  // match one of them (DataReel check, and the engine's certificate
  // where the engine reports it).
  std::vector<std::string> cert_pins;

  int idle_minutes = 10;   // Close the session after this idle time, 0 off
  // 12/02/2026: keep the site open with no idle sign-out (sites that
  // must stay open), and reload its page every reload_minutes (0 off;
  // 1, 5, 10, 15, 30 or 60) so the site sees activity
  bool keep_open = false;
  int reload_minutes = 0;
  // Launcher folder: "Banking" or "Brokerage/Retirement", empty for the
  // top level (NormalizeFolder)
  std::string folder;
  // Saved as link1 = Name|URL ... link30
  std::vector<SiteLink> links;
  // 12/04/2026: remember the last recent_pages pages (0 off, at most
  // kMaxRecentPages) whose path starts with one of recent_paths (every
  // page of the site if empty), for the site window's Recent menu.
  // Only sites that keep data keep the list between sessions.
  int recent_pages = 0;
  std::vector<std::string> recent_paths; // "/code/session_", "/chat/"
  StorageMode storage = StorageMode::Ephemeral;

  bool tls_precheck = true;         // DataReel certificate check first
  bool allow_javascript = true;     // Banking sites need it
  bool allow_popups = false;        // Opened in the same window if allowed
  bool allow_downloads = false;     // Statements and tax forms
  bool allow_js_clipboard = false;  // Page scripts reading the clipboard
  bool spell_check = false;         // Spelling checked on this computer only
  bool allow_webrtc = false;        // Video chat with an adviser
  bool allow_media_devices = false; // Camera and microphone
  bool allow_notifications = false;
  bool allow_geolocation = false;
  bool allow_fullscreen = false;
  bool block_screen_capture = true; // Windows 10 2004 and later
  bool clear_clipboard_on_close = true;
  std::string user_agent;           // Empty: the engine's own

  // 12/01/2026: kept site data is encrypted when the application
  // setting encrypt_site_data is on (SiteDataEncrypted()), with a key
  // from the site's record in the password database. Old
  // encrypt_profile and epdb_profile_key_record lines are ignored.

  // The site's user name and password are in the browser's password
  // database (the record titled with the site ID)
  bool vault_login = false;
  // 12/03/2026: fill the saved user name and password into sign-in
  // fields as they appear (two-step pages too), on the site's own hosts
  bool auto_fill = true;

  // 12/02/2026: the site may ask for a TLS client certificate from a
  // smart card or YubiKey (PIV); off: such requests are refused
  bool allow_client_cert = false;

  // 12/02/2026: security keys (FIDO2, U2F) and passkeys on a USB key
  // such as a YubiKey answer the site's WebAuthn requests (Linux: the
  // engine has none of its own); off: the page sees no WebAuthn
  bool allow_security_key = false;

  // Advanced: sign in from another Encrypted Password Database instead
  std::string epdb_database;    // .ehd file, empty for none
  std::string epdb_record;      // Record holding the user name and password
  std::string login_user_selector;     // CSS selectors, empty to find
  std::string login_pass_selector;     // the fields automatically
};

// Record input for epdb_auth_tool --add-record/--update-record: one
// name=value line per field, with \\, \n and \t escaped. False if a
// name is not a field name or a value has other control characters.
SBPOLICY_API bool EpdbRecordInput(const std::vector<std::pair<std::string, std::string>> &fields,
				  std::string &out);

// A JSON object whose values are all strings (epdb_auth_tool
// --show-record --json). False for anything else.
SBPOLICY_API bool ParseJsonStrings(const std::string &json,
				   std::map<std::string, std::string> &out);

// Defaults for a new profile, with the start URL's host allowed
SBPOLICY_API SiteProfile NewSiteProfile(const std::string &id,
					const std::string &name,
					const std::string &start_url);

SBPOLICY_API bool IsValidSiteId(const std::string &id);

// A host name rule: lower case letters, digits, hyphens and dots, or
// "*." followed by one, or an IPv4 address. Normalizes s.
SBPOLICY_API bool NormalizeHostRule(std::string &s, std::string &err);

// A link's name and address (trimmed); err says what is wrong
SBPOLICY_API bool ValidateLink(const SiteProfile &p, SiteLink &l, std::string &err);

// A recent_paths rule: "/" then letters, digits and - . _ ~ / %, at
// most 128 characters
SBPOLICY_API bool ValidRecentPath(const std::string &path);

// The address a page is remembered by: https://host/path, without the
// query or fragment (which can hold tokens). Empty if the site does not
// remember pages, or the page is not on its allowed hosts or paths.
SBPOLICY_API std::string RecentPageUrl(const SiteProfile &p, const std::string &url);
// Puts the page first in the list (once), with its title, and keeps at
// most p.recent_pages. False if the page is not remembered or nothing
// changed.
SBPOLICY_API bool AddRecentPage(const SiteProfile &p, std::vector<RecentPage> &list,
				const std::string &url, const std::string &title,
				int64_t now);
// <profile dir>/sbrowser-recent.txt
SBPOLICY_API std::string RecentFileName(const std::string &profile_dir);
// Reads the list; every address is checked again against the profile,
// so a changed file cannot add another host's page. Missing: empty.
SBPOLICY_API std::vector<RecentPage> LoadRecentPages(const SiteProfile &p,
						     const std::string &file_name);
SBPOLICY_API bool SaveRecentPages(const std::string &file_name,
				  const std::vector<RecentPage> &list, std::string &err);

// Checks every field; err says which one is wrong
SBPOLICY_API bool ValidateProfile(const SiteProfile &p, std::string &err);

// WebAuthn helpers for the security key bridge (Linux)
// The relying party ID must be the page's host or a parent domain of it
// (the caller also refuses public suffixes)
SBPOLICY_API bool RpIdMatches(const std::string &host, const std::string &rp_id);
// The U2F AppID extension: an https URL on the relying party's own
// registrable domain, or Google's gstatic origins list for google.com
SBPOLICY_API bool AppIdAllowed(const std::string &rp_id, const std::string &app_id);
SBPOLICY_API std::string Base64Url(const std::string &bytes);
SBPOLICY_API bool FromBase64Url(const std::string &text, std::string &bytes);
// The client data the key signs (its SHA-256); challenge in base64url
SBPOLICY_API std::string ClientDataJson(const std::string &type, const std::string &challenge,
					const std::string &origin);
// A "none" attestation object (CBOR) around raw authenticator data; the
// key's model ID (AAGUID) is set to zeros, as WebAuthn asks. Empty if the
// data is malformed.
SBPOLICY_API std::string NoneAttestationObject(const std::string &auth_data);
SBPOLICY_API std::string JsonString(const std::string &text);

// Reload intervals a site may use (minutes); 0 is off
SBPOLICY_API bool ValidReloadMinutes(int minutes);

// A launcher folder path: names separated by "/", each trimmed, 1 to
// 64 characters, without control characters or \ | # =, at most 8
// deep and 256 characters. Empty is the top level. Rewrites folder in
// its normal form ("A / B/" -> "A/B").
SBPOLICY_API bool NormalizeFolder(std::string &folder, std::string &err);


// <dir>/<id>.site
SBPOLICY_API std::string SiteFileName(const std::string &dir, const std::string &id);
SBPOLICY_API bool LoadSite(const std::string &file_name, SiteProfile &p,
			   std::string &err);
// Writes to a temporary file and renames it over the old one
SBPOLICY_API bool SaveSite(const std::string &dir, const SiteProfile &p,
			   std::string &err);
SBPOLICY_API bool DeleteSite(const std::string &dir, const std::string &id,
			     std::string &err);
// Every *.site file in dir, sorted by name. Files that do not load
// or validate are reported in errors and left out.
SBPOLICY_API std::vector<SiteProfile> LoadSites(const std::string &dir,
						std::vector<std::string> &errors);

// 12/04/2026: the sites that come with the browser (default-sites in
// the program folder). Each *.site file there that loads and validates
// is copied into sites_dir once: its id is then written to
// seeded_file, so a default site the user removed or renamed is not
// added again, and a site of the user's with the same id is never
// replaced. added: the ids copied now; errors: files left out.
// 12/06/2026: the file also keeps the SHA-256 of each site as it was
// written; when a later release ships a changed default and the user's
// copy is still exactly that, it is replaced with the new one (updated,
// if given). A site the user changed in any way is left alone.
SBPOLICY_API bool SeedDefaultSites(const std::string &default_dir, const std::string &sites_dir,
				   const std::string &seeded_file, std::vector<std::string> &added,
				   std::vector<std::string> &errors,
				   std::vector<std::string> *updated = nullptr);

// ------------------------------------------------------------------
// Application settings
// ------------------------------------------------------------------
struct SBPOLICY_API AppSettings
{
  bool cve_check_at_start = true; // Run the CVE check when the launcher opens
  bool cve_online = true;         // Ask OSV.dev and the NVD (else baseline only)
  bool enforce_baseline = true;   // Refuse to open sites below the baseline
  double block_cvss = 9.0;        // Refuse to open sites if the web engine has
                                  // a known CVE at or above this score (0 off)
  bool audit_log = true;          // Write sbrowser.log in the settings folder
  bool lock_sites = false;        // Users cannot add, change or remove sites
  std::string ca_file;            // Extra CA file for the DataReel TLS check
  int tls_timeout = 15;           // Seconds
  std::string sites_dir;          // Admin site folder (policy.cfg only)
  // 12/01/2026: the browser's password database (EPDB), one record per
  // site: the user name, password and the key of its kept data. Empty:
  // <user folder>/vault/sbrowser.ehd.
  std::string vault_file;
  bool encrypt_site_data = true;   // Encrypt every site's kept data
  bool show_address = true;        // Site windows show the page's address
  // Keep the database password in the launcher between site opens,
  // until this many idle minutes pass (0: ask at every site open; -1:
  // until the launcher quits). Always forgotten when the screen locks.
  int vault_unlock_minutes = 0;
  // User agent for sites without their own. Linux: a current WebKit
  // (Safari) one, which also turns off WebKitGTK's site quirks that
  // send an old Safari version. Windows: empty, WebView2's own (Edge,
  // kept current by the WebView2 runtime).
#if defined(_WIN32)
  std::string user_agent;
#else
  std::string user_agent = "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/605.1.15 "
    "(KHTML, like Gecko) Version/26.1 Safari/605.1.15";
#endif
  // Launcher folders made with New Folder, kept while they hold no
  // site (folders of sites need no entry). Normalized folder paths.
  std::vector<std::string> folders;
  // fcrypt, fdecrypt and epdb_auth_tool have no setting: they are only
  // used from /usr/bin (root-owned) on Linux and the DataReel folders in
  // Program Files on Windows (sbtools.cpp, ToolPath). Old fcrypt_dir and
  // epdb_dir lines are ignored.
};

// The site's kept data is encrypted with fcrypt: the setting is on and
// the site keeps data
SBPOLICY_API bool SiteDataEncrypted(const SiteProfile &p, const AppSettings &s);

// The site's own user agent, else the settings' default; empty for the
// engine's own
SBPOLICY_API std::string EffectiveUserAgent(const SiteProfile &p, const AppSettings &s);

// Reads the user's settings.cfg, then the administrator's policy.cfg
// (next to the program), whose values win. Either file may be missing.
SBPOLICY_API AppSettings LoadSettings(const std::string &user_file,
				      const std::string &admin_file,
				      bool &admin_locked);
SBPOLICY_API bool SaveSettings(const std::string &user_file,
			       const AppSettings &s, std::string &err);

// ------------------------------------------------------------------
// Navigation rules
// ------------------------------------------------------------------
struct SBPOLICY_API Verdict
{
  bool allowed = false;
  std::string host;   // The host the URL names (empty if none)
  std::string reason; // Why it was refused
};

// main_frame: the window's own page. Otherwise a frame inside it,
// which may also use the profile's frame_hosts.
SBPOLICY_API Verdict CheckNavigation(const SiteProfile &p, const std::string &url,
				     bool main_frame);

// CheckNavigation, plus blob: addresses for downloads. A site that
// makes a file in the page (a statement built by the page's script)
// saves it through a blob: address, "blob:https://host/<id>". The
// browser only lets the page whose origin is named there make such an
// address, so it is allowed when the site allows downloads and that
// origin passes CheckNavigation (https, port 443, an allowed host).
// data: addresses stay refused. Used by the navigation checks only:
// auto-fill, security keys and the other page checks use
// CheckNavigation.
SBPOLICY_API Verdict CheckNavigationOrDownload(const SiteProfile &p, const std::string &url,
					       bool main_frame);

// True if host matches one of the rules ("bank.com", "*.bank.com")
SBPOLICY_API bool HostMatches(const std::string &host,
			      const std::vector<std::string> &rules);

// ------------------------------------------------------------------
// TLS check with DataReel
// ------------------------------------------------------------------
struct SBPOLICY_API TlsResult
{
  bool ok = false;          // Chain, host name and pins all good
  bool pin_checked = false; // The profile has pins and one matched
  std::string error;
  std::string fingerprint;  // SHA-256, "AB:CD:..." upper case
  std::string subject, issuer;
};

// Connects to host:port with DataReel gxSSL (system CA store, plus
// ca_file if set), checks the certificate chain and host name, reads
// the certificate fingerprint and compares it with pins (if any).
SBPOLICY_API TlsResult CheckTLS(const std::string &host, int port,
				const std::vector<std::string> &pins,
				const std::string &ca_file, int timeout_sec);

// "ab cd:EF..." -> "AB:CD:EF:..."; empty if not 32 hex bytes
SBPOLICY_API std::string NormalizeFingerprint(const std::string &s);
SBPOLICY_API bool PinMatches(const std::string &fingerprint,
			     const std::vector<std::string> &pins);

// ------------------------------------------------------------------
// Vulnerability (CVE) check
// ------------------------------------------------------------------
struct SBPOLICY_API Component
{
  std::string key;        // Baseline key: webkitgtk, webview2, openssl, ...
  std::string name;       // Shown to the user
  std::string version;    // Upstream version
  bool web_engine = false;// block_cvss applies to it
  // OSV.dev lookup (Linux distribution package): ecosystem such as
  // "Ubuntu:24.04:LTS" or "Debian:12", source package name and the
  // full package version. Empty if not a distribution package.
  std::string osv_ecosystem, osv_package, osv_version;
  // NVD lookup: a CPE 2.3 name with the version. Used when there is
  // no distribution package, whose fixes are often backported
  // without changing the upstream version.
  std::string cpe;
};

struct SBPOLICY_API Finding
{
  std::string component;  // Component::key
  std::string id;         // CVE-..., USN-..., OSV id, or BASELINE
  std::string summary;
  double cvss = -1;       // Base score, -1 if not given
  std::string severity;   // CRITICAL, HIGH, MEDIUM, LOW or empty
  std::string source;     // OSV.dev, NVD or baseline
};

struct SBPOLICY_API VulnReport
{
  std::vector<Finding> findings;
  std::vector<std::string> errors; // Lookups that failed (offline, ...)
  bool below_baseline = false;     // A component is older than the baseline
  bool engine_blocked = false;     // Web engine CVE at or above block_cvss
  std::string checked_at;          // Local time
};

// Baseline file: "key = minimum version" lines, such as
// "webkitgtk = 2.52.0". Versions compare by their numeric parts.
SBPOLICY_API bool LoadBaseline(const std::string &file_name,
			       std::vector<std::pair<std::string, std::string>> &mins,
			       std::string &err);
SBPOLICY_API int CompareVersions(const std::string &a, const std::string &b);

// Runs the baseline check, then (online) one OSV.dev or NVD query per
// component with DataReel's HTTPS client. Slow: call it from a worker
// thread. Sends only component names and versions.
SBPOLICY_API VulnReport CheckVulnerabilities(const std::vector<Component> &components,
					     const std::string &baseline_file,
					     const AppSettings &settings);

// Parsers, public for the tests
SBPOLICY_API bool ParseOsvResponse(const std::string &json, const std::string &component,
				   std::vector<Finding> &out, std::string &err);
// cpe: the CPE name the NVD was asked about ("cpe:2.3:a:openssl:openssl:
// 3.5.9:..."). A CVE is kept only when its configuration lists that
// vendor and product as vulnerable for that version; the NVD's virtual
// match also returns CVEs that only name the product as a platform
// another product ran on ("running with", not vulnerable). With an
// empty cpe every CVE is kept.
SBPOLICY_API bool ParseNvdResponse(const std::string &json, const std::string &component,
				   std::vector<Finding> &out, std::string &err,
				   const std::string &cpe = std::string());

// ------------------------------------------------------------------
// Profile packing (the stream fcrypt encrypts)
// ------------------------------------------------------------------
// Writes every regular file and folder under dir (symbolic links and
// other special files are left out) to out_file. Limits: 4 GB in all,
// 1,000,000 entries.
SBPOLICY_API bool PackFolder(const std::string &dir, const std::string &out_file,
			     std::string &err);
// Reads a pack from in_file into dir, which must exist and be empty.
// Every name is checked: relative, no "." or ".." parts, no drive or
// backslash, so a damaged or hostile pack cannot write outside dir.
SBPOLICY_API bool UnpackFolder(const std::string &in_file, const std::string &dir,
			       std::string &err);
// Overwrites every file under dir with zeros, then removes dir
SBPOLICY_API void WipeFolder(const std::string &dir);

// ------------------------------------------------------------------
// Audit log
// ------------------------------------------------------------------
// Opens (appends to) the log. Only host names are logged, never full
// URLs, which can hold account numbers or tokens.
SBPOLICY_API bool AuditOpen(const std::string &file_name);
SBPOLICY_API void Audit(const std::string &site_id, const std::string &message);
SBPOLICY_API void AuditClose();

} // namespace sbpolicy

#endif // __SB_POLICY_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
