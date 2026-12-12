// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: sbapp.h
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

DataReel Secure Browser: the application, launcher and site window
classes. sbrowser-app runs in one of two modes:

  sbrowser-app               the launcher: one icon per site, site
                             settings, security status (CVE check)
  sbrowser-app --site <id>   one site in its own process, started by
                             the launcher with its own profile folder

See README.md and docs/security.md.
*/
// ----------------------------------------------------------- //
#ifndef __SB_APP_HPP__
#define __SB_APP_HPP__

#include "drdeskfw/drdeskfw.h"
#include "sbpolicy.h"

#include <wx/webview.h>
#include <wx/infobar.h>
#include <wx/process.h>
#include <wx/weakref.h>

// DataReel release the browser is built with (from DataReel's
// version.txt, set by CMake)
#ifndef SB_DATAREEL_VERSION
#define SB_DATAREEL_VERSION "7"
#endif

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

// --------------------------------------------------------------
// IDs
// --------------------------------------------------------------
enum {
  // Launcher
  SB_SITE_ADD = drdeskfw::ID_USER_FIRST,
  SB_SITE_IMPORT,
  SB_SITE_OPEN,
  SB_SITE_EDIT,
  SB_SITE_REMOVE,
  SB_SITE_RELOAD,
  SB_SITE_MOVE,
  SB_FOLDER_NEW,
  SB_FOLDER_OPEN,
  SB_FOLDER_RENAME,
  SB_FOLDER_REMOVE,
  SB_SEC_STATUS,
  SB_SEC_CHECK,
  SB_SEC_SETTINGS,
  SB_SEC_LOG,
  SB_SEC_VAULT_CREATE,
  SB_SEC_VAULT_LOCK,
  SB_SEC_VAULT_OPEN,
  SB_SEC_BACKUP,
  SB_HELP_CONTENTS,
  SB_SEC_RESTORE,

  // Site window
  SB_NAV_BACK,
  SB_NAV_FORWARD,
  SB_NAV_RELOAD,
  SB_NAV_HOME,
  SB_NAV_CERT,
  SB_NAV_SIGNIN,
  SB_NAV_END,
  SB_NAV_COPY_URL,
  SB_NAV_ICON_TOP,
  SB_NAV_ICON_FOLDER,
  SB_NAV_ICON_NEWFOLDER,
  SB_WEBVIEW,
  SB_TIMER_IDLE,
  SB_TIMER_ENGINE,
  SB_TIMER_GOTO,
  SB_NAV_LINKS,
  SB_NAV_LINK_ADD,
  SB_NAV_LINK_FIRST,
  SB_NAV_LINK_LAST = SB_NAV_LINK_FIRST + sbpolicy::kMaxSiteLinks - 1,
  SB_SITE_LINK_FIRST,
  SB_SITE_LINK_LAST = SB_SITE_LINK_FIRST + sbpolicy::kMaxSiteLinks - 1,
  SB_NAV_RECENT,
  SB_NAV_RECENT_CLEAR,
  SB_NAV_RECENT_FIRST,
  SB_NAV_RECENT_LAST = SB_NAV_RECENT_FIRST + sbpolicy::kMaxRecentPages - 1,
  SB_NAV_FIND,
  SB_NAV_FIND_NEXT,
  SB_NAV_FIND_PREV
};

// --------------------------------------------------------------
// Folders and files
// --------------------------------------------------------------
struct SbPaths
{
  wxString programDir;   // sbrowser-app's folder (read only for users)
  wxString userDir;      // ~/.sbrowser or %APPDATA%\sbrowser (mode 700)
  wxString sitesDir;     // userDir/sites, or policy.cfg sites_dir
  wxString profilesDir;  // userDir/profiles: kept and encrypted profiles
  wxString settingsFile; // userDir/settings.cfg
  wxString policyFile;   // programDir/policy.cfg (administrator)
  wxString baselineFile; // programDir/baseline.cfg
  wxString logFile;      // userDir/sbrowser.log
  wxString ramDir;       // /dev/shm/sbrowser-<uid> or the temp folder
};

extern SbPaths g_paths;
extern sbpolicy::AppSettings g_settings;
extern bool g_settingsLocked;

// Site process: the site's user name and password from the password
// database, sent by the launcher on standard input. Wiped at close.
extern std::string g_loginUser;
extern std::string g_loginPass;

// A user name and password typed in the site dialog, for the password
// database. Empty fields keep what the database has.
struct SiteLogin {
  std::string username, password;
  bool Empty() const { return username.empty() && password.empty(); }
  void Wipe();
};

// Last keyboard or mouse input in this process (wxGetLocalTime())
extern std::atomic<long> g_lastInput;

std::string ToStd(const wxString &s);   // UTF-8
wxString FromStd(const std::string &s); // UTF-8

// --------------------------------------------------------------
// Program configuration
// --------------------------------------------------------------
class SbConfig : public drdeskfw::ProgramConfig
{
public:
  SbConfig();
};

// --------------------------------------------------------------
// Application
// --------------------------------------------------------------
class WinApp : public drdeskfw::App
{
public:
  WinApp();
  bool OnInit() override;
  int OnExit() override;
  int FilterEvent(wxEvent &event) override;

  bool IsSiteMode() const { return !siteId.IsEmpty(); }

protected:
  drdeskfw::ProgramConfig *CreateProgramConfig() override;
  drdeskfw::MainFrame *CreateMainFrame(drdeskfw::ProgramConfig *cfg) override;
  wxIconBundle GetAppIcons() override;

private:
  bool SetupPaths(wxString &err);

  wxString siteId;     // --site <id>
  long siteLink = -1;  // --link <n>
  wxString profileDir; // SBROWSER_PROFILE_DIR from the launcher
  sbpolicy::SiteProfile site;
};

DECLARE_APP(WinApp)

// --------------------------------------------------------------
// Launcher
// --------------------------------------------------------------
class SiteTile;
class SiteProcess;

struct RunningSite
{
  long pid = 0;
  SiteProcess *process = nullptr;
  wxString profileDir;     // Folder given to the site process
  bool ramProfile = false; // Wipe after the site closes
  bool encrypted = false;  // Pack and encrypt after the site closes
  std::string password;    // fcrypt password, kept only while it runs
  sbpolicy::SiteProfile profile;
};

class LauncherFrame : public drdeskfw::MainFrame
{
public:
  void ScreenLocked();
  LauncherFrame(drdeskfw::ProgramConfig *cfg);
  ~LauncherFrame() override;

  // link: open at the site's link with that index (-1: start page)
  void OpenSite(const sbpolicy::SiteProfile &p, int link = -1);
  void OpenLink(const sbpolicy::SiteProfile &p, int link);
  void EditSite(const sbpolicy::SiteProfile &p);
  void RemoveSite(const sbpolicy::SiteProfile &p);
  void ShowTileMenu(const sbpolicy::SiteProfile &p);
  // Folders (12/02/2026): folder is a normalized path, "" the top level
  void OpenFolder(const std::string &folder);
  void ShowFolderMenu(const std::string &folder);
  void SiteClosed(const wxString &id, int status);

protected:
  void AddFileMenuItems(wxMenu *menu) override;
  void AddHelpMenuItems(wxMenu *menu) override;
  void AddMenus(wxMenuBar *menuBar) override;
  void CreateFrameWindows() override;
  void OnCloseFrame() override;
  wxString GetAboutText() override;

private:
  void ReloadSites();
  void StartCveCheck(bool show_when_done);
  void CveCheckDone(const sbpolicy::VulnReport &r, bool show);
  void UpdateSecurityBanner();
  bool SitesLocked() const;

  void OnAdd(wxCommandEvent &);
  void OnNewFolder(wxCommandEvent &);
  void MoveSite(const sbpolicy::SiteProfile &p);
  void RenameFolder(const std::string &folder);
  void RemoveFolder(const std::string &folder);
  bool SaveFolders(const std::vector<std::string> &folders);
  void BuildPathBar();
  void OnImport(wxCommandEvent &);
  void OnReload(wxCommandEvent &);
  void OnSecurityStatus(wxCommandEvent &);
  void OnCveCheck(wxCommandEvent &);
  void OnSettings(wxCommandEvent &);
  void OnShowLog(wxCommandEvent &);
  void OnCreateVault(wxCommandEvent &);
  void OnLockVault(wxCommandEvent &);
  void OnOpenVaultGui(wxCommandEvent &);
  // backup.cpp
  bool NoSitesOpen(const wxString &title);
  void OnBackup(wxCommandEvent &);
  void OnRestore(wxCommandEvent &);
  void OnTick(wxTimerEvent &);
  void OnClose(wxCloseEvent &event);

  // Password database. AskMaster gives the kept master password or
  // asks for it; MasterWorked keeps it when the setting allows.
  bool AskMaster(const wxString &title, std::string &master);
  void MasterWorked(const std::string &master);
  void ForgetMaster();
  void WatchScreenLock();
#if defined(__WINDOWS__)
  WXLRESULT MSWWindowProc(WXUINT msg, WXWPARAM wParam, WXLPARAM lParam) override;
#endif
  bool CreateVault(std::string &master, const wxString &why);
  bool SaveLogin(const sbpolicy::SiteProfile &p, SiteLogin &login);
  void DeleteVaultRecord(const sbpolicy::SiteProfile &p);

  wxScrolledWindow *grid = nullptr;
  wxPanel *pathBar = nullptr;
  std::string curFolder;     // The folder shown
  wxInfoBar *banner = nullptr;
  std::vector<sbpolicy::SiteProfile> sites;
  std::map<wxString, RunningSite> running;
  std::vector<sbpolicy::Component> components;
  std::unique_ptr<sbpolicy::VulnReport> report;
  std::thread cveThread;
  std::atomic<bool> cveRunning{false};
  bool closing = false;
  std::string vaultMaster;   // Kept only with vault_unlock_minutes != 0
  long vaultUsed = 0;        // wxGetLocalTime() of its last use
  wxTimer tick;              // Site process output, the kept password
  std::string sitesSig;      // Site files' names and times, to see new ones
  long sitesChecked = 0;
  std::string SitesSignature() const;

  DECLARE_EVENT_TABLE()
};

// --------------------------------------------------------------
// Site window
// --------------------------------------------------------------
class SiteFrame : public drdeskfw::MainFrame
{
public:
  SiteFrame(drdeskfw::ProgramConfig *cfg, const sbpolicy::SiteProfile &p,
	    const wxString &profile_dir);
  ~SiteFrame() override;

  const sbpolicy::SiteProfile &Profile() const { return site; }
  // The page passed the DataReel TLS check and the certificate pin
  bool PageTrusted() const { return tlsOk && !pinFailed; }

  // Called by the engine code (main thread)
  void Blocked(const wxString &what, const wxString &host);
  void EngineCertificate(const std::string &fingerprint, bool tls_errors);
  void Notice(const wxString &text, int flags = wxICON_INFORMATION);
  // The page's icon from the engine (any size, already decoded)
  void Favicon(const wxImage &img);

protected:
  void AddMenus(wxMenuBar *menuBar) override;
  void AddHelpMenuItems(wxMenu *menu) override;
  void CreateFrameWindows() override;
  void OnCloseFrame() override;
  wxString GetAboutText() override;

private:
  void StartTlsCheck();
  void TlsCheckDone(const sbpolicy::TlsResult &r);
  void WaitForEngine();
  void LoadStart();
  void UpdateLockText(const wxString &url);
  void SignIn();
  void SetLock(const wxString &text);
  wxString PageName() const;
  void OnAddressMouse(wxMouseEvent &event);
  void OnAddressContext(wxContextMenuEvent &event);
  void OnCopyAddress(wxCommandEvent &);
  void OnAddIcon(wxCommandEvent &event);
  void AddLauncherIcon(const std::string &folder);
  void FillLinksMenu(wxMenu *m);
  void RebuildLinks();
  void GoToLink(int index);
  void OnLink(wxCommandEvent &event);
  void OnLinksTool(wxCommandEvent &);
  void OnAddLink(wxCommandEvent &);
  void OnGotoTimer(wxTimerEvent &);
  // 12/04/2026: recent pages (site.recent_pages)
  void FillRecentMenu(wxMenu *m);
  void RebuildRecent();
  void NoteRecentPage();
  void OnRecent(wxCommandEvent &event);
  void OnRecentTool(wxCommandEvent &);
  void OnRecentClear(wxCommandEvent &);
  // 12/05/2026: find in page
  void OnFind(wxCommandEvent &);
  void OnFindNext(wxCommandEvent &event);
  void FindText(bool backwards, bool again);
  void CloseFind();

  void OnNavigating(wxWebViewEvent &event);
  void OnNewWindow(wxWebViewEvent &event);
  void OnLoaded(wxWebViewEvent &event);
  void OnNavigated(wxWebViewEvent &event);
  void OnError(wxWebViewEvent &event);
  void OnTitle(wxWebViewEvent &event);
  void OnBack(wxCommandEvent &);
  void OnForward(wxCommandEvent &);
  void OnReloadPage(wxCommandEvent &);
  void OnHome(wxCommandEvent &);
  void OnCert(wxCommandEvent &);
  void OnSignIn(wxCommandEvent &);
  void OnEnd(wxCommandEvent &);
  void OnIdleTimer(wxTimerEvent &);
  void OnEngineTimer(wxTimerEvent &);
  void OnClose(wxCloseEvent &event);

  sbpolicy::SiteProfile site;
  wxString profileDir;
  wxWebView *web = nullptr;
  wxInfoBar *info = nullptr;
  wxPanel *findBar = nullptr;     // Find in page (Ctrl+F), hidden until used
  wxTextCtrl *findText = nullptr;
  wxCheckBox *findCase = nullptr;
  wxStaticText *findCount = nullptr;
  wxString pageTitle;
  wxTextCtrl *lockText = nullptr; // Lock state and the address (read only)
  wxTimer idleTimer;
  wxTimer engineTimer;
  wxTimer gotoTimer;         // The launcher's "go to link" requests
  wxMenu *linksMenu = nullptr;
  wxMenu *recentMenu = nullptr;
  std::vector<sbpolicy::RecentPage> recent; // Newest first
  std::string recentUrl;     // The last page looked at for the list
  std::string recentTitle;
  int engineWaits = 0;
  bool engineReady = false;
  bool tlsDone = false;
  bool tlsOk = false;
  bool startLoaded = false;
  bool pinFailed = false;
  bool closeStarted = false;
  bool idleWarned = false;
  long lastReload = 0;       // wxGetLocalTime() of the last timed reload
  void TimedReload();
  bool faviconSaved = false;
  sbpolicy::TlsResult tls;
  std::string engineFingerprint;
  std::thread tlsThread;

  DECLARE_EVENT_TABLE()
};

// --------------------------------------------------------------
// Dialogs
// --------------------------------------------------------------
// Edits a site profile. read_only for administrator-locked sites.
// login, if given, receives the user name and password typed for the
// password database (never stored in the site file).
bool EditSiteDialog(wxWindow *parent, sbpolicy::SiteProfile &p, bool is_new,
		    bool read_only, SiteLogin *login = nullptr);

// Application settings
bool EditSettingsDialog(wxWindow *parent, sbpolicy::AppSettings &s, bool read_only);

// Security status: components, versions, findings
void ShowSecurityStatus(wxWindow *parent, const std::vector<sbpolicy::Component> &c,
			const sbpolicy::VulnReport *r, bool running);

// Component inventory for the CVE check (components.cpp)
std::vector<sbpolicy::Component> CollectComponents();

// The profile's PNG, the site's own saved icon, or a letter tile,
// size x size
wxBitmap SiteIcon(const sbpolicy::SiteProfile &p, int size);

// Every launcher folder (sites' folders, their parents and folders made
// with New Folder), sorted, for the site dialog
std::vector<wxString> KnownFolders();

// Help > Help Contents: the help pages installed in <program>/help, in
// the default web browser (local files, no network)
void ShowHelp(wxWindow *parent);
// Adds Help Contents (F1) to a frame's Help menu
void AddHelpItem(wxFrame *frame, wxMenu *menu);

// <userDir>/icons/<id>.png: the site's own icon, saved by the site window
wxString SavedSiteIconFile(const std::string &id);

#endif // __SB_APP_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
