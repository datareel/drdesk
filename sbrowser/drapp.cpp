// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: drapp.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 11/30/2026
// Date Last Modified: 12/04/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// ------------- Program Description and Details ------------- //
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

DataReel Secure Browser application: start-up checks, folders, and
the choice between the launcher and a site window.
*/
// ----------------------------------------------------------- //

#include "sbapp.h"
#include "engine.h"
#include "sbenv.h"
#include "sbtools.h"

#include <cstdio>
#if defined(__WINDOWS__)
#include <fcntl.h>
#include <io.h>
#endif

#include <wx/cmdline.h>
#include <wx/image.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#if !defined(__WINDOWS__)
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "drdeskfw/appicon.h"

// The program icon is a generic globe, not the DataReel atom: the
// window is a browser. icons/drapp.ico is the Windows .exe icon.
#include "icons/browser_icon_png.h"
#if defined(__WXGTK__)
#include <glib.h>
#endif

IMPLEMENT_APP(WinApp)

SbPaths g_paths;
sbpolicy::AppSettings g_settings;
bool g_settingsLocked = false;
std::atomic<long> g_lastInput{0};
std::string g_loginUser;
std::string g_loginPass;

// 12/01/2026: the launcher sends the site's sign-in from the password
// database on standard input (user name NUL password NUL) when
// SBROWSER_LOGIN is set; nothing else is read from it
static void read_login()
{
  wxString flag;
  if(!wxGetEnv("SBROWSER_LOGIN", &flag)) return;
  wxUnsetEnv("SBROWSER_LOGIN");
  if(flag != "1") return;
#if defined(__WINDOWS__)
  _setmode(_fileno(stdin), _O_BINARY);
#endif
  std::string in;
  char buf[1024];
  size_t n;
  while((n = fread(buf, 1, sizeof(buf), stdin)) > 0 && in.size() < 8192) in.append(buf, n);
  size_t a = in.find('\0');
  size_t b = a == std::string::npos ? a : in.find('\0', a + 1);
  if(b != std::string::npos) {
    g_loginUser.assign(in, 0, a);
    g_loginPass.assign(in, a + 1, b - a - 1);
  }
  std::fill(buf, buf + sizeof(buf), 0);
  sbtools::Wipe(in);
}

std::string ToStd(const wxString &s)
{
  wxScopedCharBuffer b = s.utf8_str();
  return std::string(b.data(), b.length());
}

wxString FromStd(const std::string &s)
{
  return wxString::FromUTF8(s.data(), s.size());
}

// --------------------------------------------------------------
// Program configuration
// --------------------------------------------------------------
SbConfig::SbConfig()
{
  ProgramName = "DataReel Secure Browser";
  VersionString = "1.4";
  VersionNumber = 1.2;
  envSetting = "SBROWSER_CFG";
  default_cfgFile = cfgFile = "settings.cfg";
  default_logFile = logFile = "sbrowser.log";
  MainFrameWidth = default_MainFrameWidth = 760;
  MainFrameHeight = default_MainFrameHeight = 520;
}

// --------------------------------------------------------------
// Application
// --------------------------------------------------------------
static void make_private_dir(const wxString &dir)
{
  if(!wxFileName::DirExists(dir)) wxFileName::Mkdir(dir, 0700, wxPATH_MKDIR_FULL);
#if !defined(__WINDOWS__)
  chmod(dir.fn_str(), 0700);
#endif
}

bool WinApp::SetupPaths(wxString &err)
{
  wxFileName exe(wxStandardPaths::Get().GetExecutablePath());
  g_paths.programDir = exe.GetPath();
#if defined(__WINDOWS__)
  wxString appdata;
  if(!wxGetEnv("APPDATA", &appdata)) appdata = wxGetHomeDir();
  g_paths.userDir = appdata + "\\sbrowser";
#else
  g_paths.userDir = wxGetHomeDir() + "/.sbrowser";
#endif
  make_private_dir(g_paths.userDir);
  if(!wxFileName::DirExists(g_paths.userDir)) {
    err = "Cannot create " + g_paths.userDir;
    return false;
  }
  g_paths.settingsFile = g_paths.userDir + wxFILE_SEP_PATH + "settings.cfg";
  g_paths.policyFile = g_paths.programDir + wxFILE_SEP_PATH + "policy.cfg";
  g_paths.baselineFile = g_paths.programDir + wxFILE_SEP_PATH + "baseline.cfg";
  g_paths.logFile = g_paths.userDir + wxFILE_SEP_PATH + "sbrowser.log";
  g_paths.profilesDir = g_paths.userDir + wxFILE_SEP_PATH + "profiles";

  g_settings = sbpolicy::LoadSettings(ToStd(g_paths.settingsFile), ToStd(g_paths.policyFile),
				      g_settingsLocked);
  if(!g_settings.sites_dir.empty()) g_paths.sitesDir = FromStd(g_settings.sites_dir);
  else {
    g_paths.sitesDir = g_paths.userDir + wxFILE_SEP_PATH + "sites";
    make_private_dir(g_paths.sitesDir);
  }

#if defined(__WINDOWS__)
  // No RAM file system on Windows: a private temp folder, wiped at close
  g_paths.ramDir = wxStandardPaths::Get().GetTempDir() + "\\sbrowser";
#else
  // tmpfs (RAM): profiles never reach the disk
  wxString shm = "/dev/shm";
  if(!wxFileName::DirExists(shm)) {
    wxString run;
    shm = wxGetEnv("XDG_RUNTIME_DIR", &run) ? run : wxStandardPaths::Get().GetTempDir();
  }
  g_paths.ramDir = shm + wxString::Format("/sbrowser-%u", (unsigned)getuid());
  // Refuse a folder someone else made in the shared /dev/shm
  struct stat st;
  if(lstat(g_paths.ramDir.fn_str(), &st) == 0 &&
     (!S_ISDIR(st.st_mode) || st.st_uid != getuid())) {
    err = g_paths.ramDir + " exists and is not your own folder. Remove it and start again.";
    return false;
  }
#endif
  make_private_dir(g_paths.ramDir);
  return true;
}

WinApp::WinApp()
{
#if defined(__WXGTK__)
  // The desktop matches windows to drdesk-sbrowser.desktop by this name
  // (the Wayland app_id and the X11 WM_CLASS). Without it GTK uses the
  // executable's name, sbrowser-app, and the taskbar shows no icon
  // (12/06/2026). Set before GTK starts, which keeps a name already set.
  g_set_prgname("drdesk-sbrowser");
#endif
}

bool WinApp::OnInit()
{
#if !defined(__WINDOWS__)
  // Every file this program and its engine write is the user's own
  umask(077);
#endif
  // PNG only (site icons): no other image decoders are registered
  if(!wxImage::FindHandler(wxBITMAP_TYPE_PNG)) wxImage::AddHandler(new wxPNGHandler);

  // Code-loading environment variables: refuse the ones whose effect
  // has already happened, remove the rest before any engine starts
  for(int i = 0; sbenv::kRefuseEnv[i]; i++) {
    if(getenv(sbenv::kRefuseEnv[i])) {
      wxMessageBox(wxString(sbenv::kRefuseEnv[i]) + " is set. It loads other code into "
		   "programs. Unset it and start the browser again.",
		   "DataReel Secure Browser", wxOK | wxICON_ERROR);
      return false;
    }
  }
  // --site <id>: one site, started by the launcher
  for(int i = 1; i + 1 < argc; i++) {
    if(wxString(argv[i]) == "--site") siteId = argv[i + 1];
    if(wxString(argv[i]) == "--link") wxString(argv[i + 1]).ToLong(&siteLink);
  }
  for(int i = 0; sbenv::kBlockedEnv[i]; i++) {
    // A site's WebView2 profile folder is set by the launcher
    if(IsSiteMode() && strcmp(sbenv::kBlockedEnv[i], "WEBVIEW2_USER_DATA_FOLDER") == 0) continue;
    wxUnsetEnv(sbenv::kBlockedEnv[i]);
  }

  wxString err;
  if(!SetupPaths(err)) {
    wxMessageBox(err, "DataReel Secure Browser", wxOK | wxICON_ERROR);
    return false;
  }
  if(g_settings.audit_log) sbpolicy::AuditOpen(ToStd(g_paths.logFile));

  // 12/04/2026: the sites that come with the browser (default-sites in
  // the program folder, such as Claude Code) are added to the user's
  // own sites once. Not with an administrator's site folder or locked
  // sites: the administrator chooses those sites.
  if(!IsSiteMode() && g_settings.sites_dir.empty() && !g_settings.lock_sites) {
    std::vector<std::string> added, errors, updated;
    sbpolicy::SeedDefaultSites(ToStd(g_paths.programDir + wxFILE_SEP_PATH + "default-sites"),
			       ToStd(g_paths.sitesDir),
			       ToStd(g_paths.userDir + wxFILE_SEP_PATH + "default-sites-added.txt"),
			       added, errors, &updated);
    for(const auto &id : added) sbpolicy::Audit(id, "default site added");
    for(const auto &id : updated) sbpolicy::Audit(id, "default site updated to this release's");
    for(const auto &e : errors) sbpolicy::Audit("", "default site not added: " + e);
  }

  if(IsSiteMode()) {
    if(!sbpolicy::IsValidSiteId(ToStd(siteId))) return false;
    std::string serr;
    if(!sbpolicy::LoadSite(sbpolicy::SiteFileName(ToStd(g_paths.sitesDir), ToStd(siteId)),
			   site, serr)) {
      wxMessageBox(FromStd(serr), "DataReel Secure Browser", wxOK | wxICON_ERROR);
      return false;
    }
    // --link N: open at the site's link N (checked when the file was read)
    if(siteLink >= 0 && siteLink < (long)site.links.size()) {
      site.start_url = site.links[siteLink].url;
    }
    if(!wxGetEnv("SBROWSER_PROFILE_DIR", &profileDir) || profileDir.IsEmpty()) {
      wxMessageBox("Open sites from the DataReel Secure Browser launcher.",
		   "DataReel Secure Browser", wxOK | wxICON_ERROR);
      return false;
    }
    wxUnsetEnv("SBROWSER_PROFILE_DIR");
    read_login();
    wxString why;
    if(!sbengine::BackendAvailable(why)) {
      wxMessageBox(why, "DataReel Secure Browser", wxOK | wxICON_ERROR);
      return false;
    }
    // The launcher removes folders whose process is gone
    std::ofstream(ToStd(profileDir + ".pid")) << (long)wxGetProcessId();
  }
  g_lastInput = wxGetLocalTime();
  return drdeskfw::App::OnInit();
}

int WinApp::OnExit()
{
  if(IsSiteMode()) {
    sbtools::Wipe(g_loginUser);
    sbtools::Wipe(g_loginPass);
    sbpolicy::Audit(site.id, "session ended");
  }
  sbpolicy::AuditClose();
  return drdeskfw::App::OnExit();
}

int WinApp::FilterEvent(wxEvent &event)
{
  wxEventType t = event.GetEventType();
  if(t == wxEVT_KEY_DOWN || t == wxEVT_LEFT_DOWN || t == wxEVT_RIGHT_DOWN ||
     t == wxEVT_MIDDLE_DOWN || t == wxEVT_MOUSEWHEEL || t == wxEVT_MOTION) {
    g_lastInput = wxGetLocalTime();
  }
  return -1;
}

drdeskfw::ProgramConfig *WinApp::CreateProgramConfig()
{
  return new SbConfig;
}

drdeskfw::MainFrame *WinApp::CreateMainFrame(drdeskfw::ProgramConfig *cfg)
{
  if(IsSiteMode()) return new SiteFrame(cfg, site, profileDir);
  return new LauncherFrame(cfg);
}

wxIconBundle WinApp::GetAppIcons()
{
  return drdeskfw::IconBundleFromPNG(browser_icon_png, WXSIZEOF(browser_icon_png));
}

// --------------------------------------------------------------
// Site icons
// --------------------------------------------------------------
void ShowHelp(wxWindow *parent)
{
  wxString index;
  const wxString rel[] = { "help", "../share/sbrowser/help", "../docs/help" };
  for(const auto &r : rel) {
    wxFileName f(g_paths.programDir + wxFILE_SEP_PATH + r + wxFILE_SEP_PATH + "index.html");
    f.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
    if(f.FileExists()) { index = f.GetFullPath(); break; }
  }
  if(index.IsEmpty()) {
    wxMessageBox("The help pages are not installed with this copy of the browser (the help "
		 "folder next to the program).", "Help", wxOK | wxICON_INFORMATION, parent);
    return;
  }
  if(!wxLaunchDefaultBrowser(wxFileName::FileNameToURL(wxFileName(index)))) {
    wxMessageBox("No web browser could be started to show the help. The help pages are in:\n\n" +
		 index, "Help", wxOK | wxICON_INFORMATION, parent);
  }
}

void AddHelpItem(wxFrame *frame, wxMenu *menu)
{
  menu->Append(SB_HELP_CONTENTS, "&Help Contents\tF1", "The browser's help pages");
  menu->AppendSeparator();
  frame->Bind(wxEVT_MENU, [frame](wxCommandEvent &) { ShowHelp(frame); }, SB_HELP_CONTENTS);
}

wxString SavedSiteIconFile(const std::string &id)
{
  return g_paths.userDir + wxFILE_SEP_PATH + "icons" + wxFILE_SEP_PATH + FromStd(id) + ".png";
}

wxBitmap SiteIcon(const sbpolicy::SiteProfile &p, int size)
{
  wxString file = FromStd(p.icon);
  if(file.IsEmpty() && p.site_icon) file = SavedSiteIconFile(p.id);
  if(!file.IsEmpty() && wxFileName::FileExists(file)) {
    wxImage img;
    // Only small PNG files: the image decoder is not given large input
    if(wxFileName::GetSize(file) < 512 * 1024 &&
       img.LoadFile(file, wxBITMAP_TYPE_PNG) && img.IsOk()) {
      // Centered on a square, so wide icons keep their shape
      double scale = std::min((double)size / img.GetWidth(), (double)size / img.GetHeight());
      int w = std::max(1, (int)(img.GetWidth() * scale)), h = std::max(1, (int)(img.GetHeight() * scale));
      img.Rescale(w, h, wxIMAGE_QUALITY_HIGH);
      if(!img.HasAlpha()) img.InitAlpha();
      img.Resize(wxSize(size, size), wxPoint((size - w) / 2, (size - h) / 2));
      return wxBitmap(img);
    }
  }
  // A letter tile with a color from the site id
  unsigned h = 5381;
  for(char c : p.id) h = h * 33 + (unsigned char)c;
  static const wxColour colors[] = {
    wxColour(0x1f, 0x4e, 0x79), wxColour(0x2e, 0x7d, 0x32), wxColour(0x6a, 0x1b, 0x9a),
    wxColour(0xad, 0x14, 0x57), wxColour(0x00, 0x69, 0x7c), wxColour(0xbf, 0x36, 0x0c),
    wxColour(0x37, 0x47, 0x4f), wxColour(0x45, 0x27, 0xa0)
  };
  wxBitmap bmp(size, size);
  wxMemoryDC dc(bmp);
  dc.SetBackground(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW)));
  dc.Clear();
  dc.SetBrush(wxBrush(colors[h % 8]));
  dc.SetPen(*wxTRANSPARENT_PEN);
  dc.DrawRoundedRectangle(0, 0, size, size, size / 6);
  wxString letters = FromStd(p.name).Left(1).Upper();
  wxString name = FromStd(p.name);
  int sp = name.Find(' ');
  if(sp != wxNOT_FOUND && sp + 1 < (int)name.length()) letters += name.Mid(sp + 1, 1).Upper();
  wxFont font(wxFontInfo(size / 3).Bold());
  dc.SetFont(font);
  dc.SetTextForeground(*wxWHITE);
  wxSize ts = dc.GetTextExtent(letters);
  dc.DrawText(letters, (size - ts.x) / 2, (size - ts.y) / 2);
  dc.SelectObject(wxNullBitmap);
  return bmp;
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
