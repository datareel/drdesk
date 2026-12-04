// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: launcher.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 11/30/2026
// Date Last Modified: 11/30/2026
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

The launcher: one icon per site. Each site opens in its own process
with its own profile folder:

  ephemeral       a new RAM folder, wiped when the site closes
  keep-site-data  the site's folder under profiles/ (cookies are kept
  keep-all        in memory only, or deleted at close, in
                  keep-site-data mode)
  encrypted       keep-site-data or keep-all with encrypt_site_data:
                  fdecrypt unpacks the saved profile into a RAM folder,
                  and when the site closes it is packed, encrypted with
                  fcrypt and the RAM folder is wiped

The launcher also runs the CVE check and refuses to open sites when
the web engine is below the baseline or has a CVE at or above the
block_cvss score.
*/
// ----------------------------------------------------------- //

#include "sbapp.h"
#include <wx/dir.h>
#include "engine.h"
#include "sbenv.h"
#include "sbtools.h"

#include <wx/artprov.h>
#include <wx/file.h>
#include <wx/textdlg.h>
#include <wx/choicdlg.h>
#include <wx/filename.h>
#include <wx/listctrl.h>
#include <wx/stdpaths.h>
#include <wx/utils.h>
#include <wx/wrapsizer.h>

#if defined(__WXGTK__)
#include <gio/gio.h>
#endif
#if defined(__WINDOWS__)
#include <windows.h>
#include <wtsapi32.h>
#endif
#if !defined(__WINDOWS__)
#include <sys/stat.h>
#endif

#include <algorithm>
#include <filesystem>
#include <mutex>
#include <set>

namespace fs = std::filesystem;

// The CVE check thread reports back only while the launcher exists
static std::mutex g_launcherMtx;
static LauncherFrame *g_launcher = nullptr;

// --------------------------------------------------------------
// Folders (12/02/2026). A folder is a normalized path such as
// "Brokerage/Retirement"; "" is the top level.
// --------------------------------------------------------------
static std::vector<std::string> g_knownFolders;

static std::string ParentFolder(const std::string &f)
{
  size_t i = f.rfind('/');
  return i == std::string::npos ? std::string() : f.substr(0, i);
}

static std::string FolderName(const std::string &f)
{
  size_t i = f.rfind('/');
  return i == std::string::npos ? f : f.substr(i + 1);
}

// f is folder or inside it
static bool InFolder(const std::string &f, const std::string &folder)
{
  if(folder.empty()) return true;
  return f == folder || (f.size() > folder.size() && f.compare(0, folder.size(), folder) == 0 &&
			 f[folder.size()] == '/');
}

static void AddWithParents(std::set<std::string> &set, std::string f)
{
  while(!f.empty()) {
    set.insert(f);
    f = ParentFolder(f);
  }
}

std::vector<wxString> KnownFolders()
{
  std::vector<wxString> v;
  for(const auto &f : g_knownFolders) v.push_back(FromStd(f));
  return v;
}

static bool LessNoCase(const std::string &a, const std::string &b)
{
  return FromStd(a).CmpNoCase(FromStd(b)) < 0;
}

// --------------------------------------------------------------
// Site process
// --------------------------------------------------------------
class SiteProcess : public wxProcess
{
public:
  SiteProcess(const wxString &site_id) : wxProcess(wxPROCESS_DEFAULT), id(site_id) { }
  void OnTerminate(int WXUNUSED(pid), int status) override {
    {
      std::lock_guard<std::mutex> lock(g_launcherMtx);
      if(g_launcher) g_launcher->SiteClosed(id, status);
    }
    delete this;
  }
private:
  wxString id;
};

// --------------------------------------------------------------
// Site tile
// --------------------------------------------------------------
class SiteTile : public wxPanel
{
public:
  SiteTile(wxWindow *parent, LauncherFrame *frame, const sbpolicy::SiteProfile &p, bool open)
    : wxPanel(parent, wxID_ANY), launcher(frame), site(p)
  {
    // Sized by the sizer (DPI and font aware), at least 120 wide
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    icon = new wxStaticBitmap(this, wxID_ANY, SiteIcon(p, 64));
    label = new wxStaticText(this, wxID_ANY, FromStd(p.name), wxDefaultPosition,
			     wxSize(FromDIP(116), -1),
			     wxALIGN_CENTRE_HORIZONTAL | wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
    s->Add(icon, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, FromDIP(8));
    s->Add(label, 0, wxALIGN_CENTER_HORIZONTAL | wxLEFT | wxRIGHT | wxTOP, FromDIP(4));
    // Always there, so every tile has the same height
    state = new wxStaticText(this, wxID_ANY, open ? "open" : " ", wxDefaultPosition,
			     wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    state->SetFont(state->GetFont().Smaller().Bold());
    state->SetForegroundColour(wxColour(0x2e, 0x7d, 0x32));
    s->Add(state, 0, wxALIGN_CENTER_HORIZONTAL | wxLEFT | wxRIGHT, FromDIP(4));
    s->AddSpacer(FromDIP(6));
    SetMinSize(wxSize(FromDIP(124), -1));
    SetSizer(s);
    wxString tip = FromStd(p.name) + "\n" + FromStd(p.start_url) + "\nStorage: " +
      sbpolicy::StorageModeName(p.storage) +
      (sbpolicy::SiteDataEncrypted(p, g_settings) ? " (encrypted)" : "");
    if(p.keep_open) tip += "\nKept open (no idle sign-out)";
    if(p.reload_minutes > 0) {
      tip += p.reload_minutes == 60 ? wxString("\nReloads every hour") :
	wxString::Format("\nReloads every %d min", p.reload_minutes);
    }
    SetToolTip(tip);
    for(wxWindow *w : { (wxWindow *)this, (wxWindow *)icon, (wxWindow *)label,
			(wxWindow *)state }) {
      w->Bind(wxEVT_LEFT_UP, &SiteTile::OnClick, this);
      w->Bind(wxEVT_RIGHT_UP, &SiteTile::OnMenu, this);
      w->Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent &e) {
	SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT).ChangeLightness(170));
	Refresh(); e.Skip(); });
      w->Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &e) {
	SetBackgroundColour(wxNullColour); Refresh(); e.Skip(); });
    }
    SetCursor(wxCursor(wxCURSOR_HAND));
  }

private:
  void OnClick(wxMouseEvent &) { launcher->OpenSite(site); }
  void OnMenu(wxMouseEvent &) { launcher->ShowTileMenu(site); }

  LauncherFrame *launcher;
  sbpolicy::SiteProfile site;
  wxStaticBitmap *icon;
  wxStaticText *label;
  wxStaticText *state;
};

// --------------------------------------------------------------
// Folder tile
// --------------------------------------------------------------
class FolderTile : public wxPanel
{
public:
  FolderTile(wxWindow *parent, LauncherFrame *frame, const std::string &f, int count)
    : wxPanel(parent, wxID_ANY), launcher(frame), folder(f)
  {
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    wxBitmap bmp = wxArtProvider::GetBitmap(wxART_FOLDER, wxART_OTHER, wxSize(64, 64));
    if(bmp.IsOk() && bmp.GetWidth() != 64) {
      wxImage img = bmp.ConvertToImage();
      bmp = wxBitmap(img.Rescale(64, 64, wxIMAGE_QUALITY_HIGH));
    }
    icon = new wxStaticBitmap(this, wxID_ANY, bmp);
    label = new wxStaticText(this, wxID_ANY, FromStd(FolderName(f)), wxDefaultPosition,
			     wxSize(FromDIP(116), -1),
			     wxALIGN_CENTRE_HORIZONTAL | wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
    label->SetFont(label->GetFont().Bold());
    state = new wxStaticText(this, wxID_ANY,
			     count == 1 ? wxString("1 site") : wxString::Format("%d sites", count),
			     wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
    state->SetFont(state->GetFont().Smaller());
    s->Add(icon, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, FromDIP(8));
    s->Add(label, 0, wxALIGN_CENTER_HORIZONTAL | wxLEFT | wxRIGHT | wxTOP, FromDIP(4));
    s->Add(state, 0, wxALIGN_CENTER_HORIZONTAL | wxLEFT | wxRIGHT, FromDIP(4));
    s->AddSpacer(FromDIP(6));
    SetMinSize(wxSize(FromDIP(124), -1));
    SetSizer(s);
    SetToolTip("Folder: " + FromStd(f));
    for(wxWindow *w : { (wxWindow *)this, (wxWindow *)icon, (wxWindow *)label,
			(wxWindow *)state }) {
      w->Bind(wxEVT_LEFT_UP, [this](wxMouseEvent &) {
	// Opening rebuilds the grid, which destroys this tile
	LauncherFrame *l = launcher;
	std::string f = folder;
	l->CallAfter([l, f]() { l->OpenFolder(f); });
      });
      w->Bind(wxEVT_RIGHT_UP, [this](wxMouseEvent &) { launcher->ShowFolderMenu(folder); });
      w->Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent &e) {
	SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT).ChangeLightness(170));
	Refresh(); e.Skip(); });
      w->Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &e) {
	SetBackgroundColour(wxNullColour); Refresh(); e.Skip(); });
    }
    SetCursor(wxCursor(wxCURSOR_HAND));
  }

private:
  LauncherFrame *launcher;
  std::string folder;
  wxStaticBitmap *icon;
  wxStaticText *label;
  wxStaticText *state;
};

// --------------------------------------------------------------
// Launcher frame
// --------------------------------------------------------------
BEGIN_EVENT_TABLE(LauncherFrame, drdeskfw::MainFrame)
  EVT_MENU(SB_SITE_ADD, LauncherFrame::OnAdd)
  EVT_MENU(SB_FOLDER_NEW, LauncherFrame::OnNewFolder)
  EVT_MENU(SB_SITE_IMPORT, LauncherFrame::OnImport)
  EVT_MENU(SB_SITE_RELOAD, LauncherFrame::OnReload)
  EVT_MENU(SB_SEC_STATUS, LauncherFrame::OnSecurityStatus)
  EVT_MENU(SB_SEC_CHECK, LauncherFrame::OnCveCheck)
  EVT_MENU(SB_SEC_SETTINGS, LauncherFrame::OnSettings)
  EVT_MENU(SB_SEC_LOG, LauncherFrame::OnShowLog)
  EVT_MENU(SB_SEC_VAULT_CREATE, LauncherFrame::OnCreateVault)
  EVT_MENU(SB_SEC_VAULT_LOCK, LauncherFrame::OnLockVault)
  EVT_MENU(SB_SEC_VAULT_OPEN, LauncherFrame::OnOpenVaultGui)
  EVT_MENU(SB_SEC_BACKUP, LauncherFrame::OnBackup)
  EVT_MENU(SB_SEC_RESTORE, LauncherFrame::OnRestore)
  EVT_CLOSE(LauncherFrame::OnClose)
END_EVENT_TABLE()

LauncherFrame::LauncherFrame(drdeskfw::ProgramConfig *cfg) : drdeskfw::MainFrame(cfg)
{
  std::lock_guard<std::mutex> lock(g_launcherMtx);
  g_launcher = this;
}

LauncherFrame::~LauncherFrame()
{
  std::lock_guard<std::mutex> lock(g_launcherMtx);
  if(g_launcher == this) g_launcher = nullptr;
}

bool LauncherFrame::SitesLocked() const
{
  return g_settings.lock_sites;
}

void LauncherFrame::AddHelpMenuItems(wxMenu *menu)
{
  AddHelpItem(this, menu);
}

void LauncherFrame::AddFileMenuItems(wxMenu *menu)
{
  menu->Append(SB_SITE_ADD, "&Add Site...\tCtrl-N", "Add a banking, card or brokerage site");
  menu->Append(SB_SITE_IMPORT, "&Import Site File...", "Add a site from a .site file");
  menu->Append(SB_FOLDER_NEW, "New &Folder...\tCtrl-Shift-N",
	       "Make a folder in the folder shown, to group sites");
  menu->Append(SB_SITE_RELOAD, "&Reload Sites\tF5", "Read the site files again");
  menu->AppendSeparator();
  if(SitesLocked()) {
    menu->Enable(SB_SITE_ADD, false);
    menu->Enable(SB_SITE_IMPORT, false);
    menu->Enable(SB_FOLDER_NEW, false);
  }
}

void LauncherFrame::AddMenus(wxMenuBar *menuBar)
{
  wxMenu *sec = new wxMenu;
  sec->Append(SB_SEC_STATUS, "Security &Status...", "Component versions and known vulnerabilities");
  sec->Append(SB_SEC_CHECK, "&Check for Vulnerabilities Now", "Ask OSV.dev and the NVD now");
  sec->AppendSeparator();
  sec->Append(SB_SEC_VAULT_CREATE, "Create &Password Database...",
	      "Make the database that keeps each site's user name, password and data key");
  sec->Append(SB_SEC_VAULT_LOCK, "&Lock Password Database",
	      "Forget the master password kept for this session");
  sec->Append(SB_SEC_VAULT_OPEN, "&Open Password Database in EPDB...",
	      "Start the Encrypted Password Database program in the database's folder");
  sec->AppendSeparator();
  sec->Append(SB_SEC_BACKUP, "&Back Up Everything...",
	      "Sites, settings, kept site data and the password database in one encrypted file");
  sec->Append(SB_SEC_RESTORE, "&Restore from Backup...",
	      "Replace them with a backup from this or another Linux or Windows computer");
  sec->AppendSeparator();
  sec->Append(SB_SEC_SETTINGS, "S&ettings...", "CVE check, password database, audit log");
  sec->Append(SB_SEC_LOG, "Show Audit &Log...", "Blocked navigations and session events");
  menuBar->Append(sec, "&Security");
}

wxString LauncherFrame::GetAboutText()
{
  wxString why;
  return config->ProgramName + " " + config->VersionString + "\n\n"
    "A locked-down browser for banking, credit card and brokerage sites.\n\n"
    "Web engine: " + sbengine::BackendName() + " " + FromStd(sbengine::EngineVersion()) + "\n"
    "Security policy library: sbpolicy " + FromStd(sbpolicy::Version()) + "\n"
    "DataReel " SB_DATAREEL_VERSION "\n"
    "wxWidgets " + wxString(wxVERSION_NUM_DOT_STRING) + "\n\n"
    "The browser is only as secure as its web engine: keep the system updated.\n"
    "Released under the GNU Lesser General Public License version 3 or later.";
}

void LauncherFrame::CreateFrameWindows()
{
  wxPanel *panel = new wxPanel(this);
  wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
  banner = new wxInfoBar(panel);
  pathBar = new wxPanel(panel);
  grid = new wxScrolledWindow(panel, wxID_ANY, wxDefaultPosition, wxDefaultSize,
			      wxVSCROLL | wxBORDER_NONE);
  grid->SetScrollRate(0, 20);
  s->Add(banner, 0, wxEXPAND);
  s->Add(pathBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 8);
  s->Add(grid, 1, wxEXPAND | wxALL, 8);
  panel->SetSizer(s);

  int stale = sbtools::CleanStaleRamProfiles();
  if(stale > 0) {
    sbpolicy::Audit("", "removed " + std::to_string(stale) + " profile folder(s) left by a crash");
  }
  {
    // 1.4: the password database lives in the Encrypted Password
    // Database's documents folder
    wxString from, err;
    if(sbtools::MoveOldVault(from, err)) {
      sbpolicy::Audit("", "password database copied to " + ToStd(sbtools::VaultFile()));
      CallAfter([this, from]() {
	wxMessageBox("The browser's password database is now in the Encrypted Password "
		     "Database's documents folder:\n\n" + sbtools::VaultFile() +
		     "\n\nThe old copy is kept as a backup in:\n\n" + from,
		     "Password database", wxOK | wxICON_INFORMATION, this);
      });
    }
    else if(!err.IsEmpty()) {
      sbpolicy::Audit("", "password database not copied: " + ToStd(err));
    }
  }
  ReloadSites();
  tick.SetOwner(this);
  Bind(wxEVT_TIMER, &LauncherFrame::OnTick, this, tick.GetId());
  tick.Start(1000);
  WatchScreenLock();

  // Offline baseline at once; the online lookup in the background
  components = CollectComponents();
  sbpolicy::AppSettings offline = g_settings;
  offline.cve_online = false;
  report.reset(new sbpolicy::VulnReport(sbpolicy::CheckVulnerabilities(
    components, ToStd(g_paths.baselineFile), offline)));
  UpdateSecurityBanner();
  if(g_settings.cve_check_at_start && g_settings.cve_online) StartCveCheck(false);
  sbpolicy::Audit("", "launcher started");
}

void LauncherFrame::ReloadSites()
{
  sitesSig = SitesSignature();
  std::vector<std::string> errors;
  sites = sbpolicy::LoadSites(ToStd(g_paths.sitesDir), errors);
  std::set<std::string> known;
  for(const auto &p : sites) AddWithParents(known, p.folder);
  for(const auto &f : g_settings.folders) AddWithParents(known, f);
  g_knownFolders.assign(known.begin(), known.end());
  std::sort(g_knownFolders.begin(), g_knownFolders.end(), LessNoCase);
  // A folder that is gone (removed, renamed, a site moved out)
  while(!curFolder.empty() && !known.count(curFolder)) curFolder = ParentFolder(curFolder);

  grid->DestroyChildren();
  wxWrapSizer *ws = new wxWrapSizer(wxHORIZONTAL);
  int here = 0;
  for(const auto &f : g_knownFolders) {
    if(f.empty() || ParentFolder(f) != curFolder) continue;
    int count = 0;
    for(const auto &p : sites) if(InFolder(p.folder, f)) count++;
    ws->Add(new FolderTile(grid, this, f, count), 0, wxALL, 6);
    here++;
  }
  std::vector<const sbpolicy::SiteProfile *> shown;
  for(const auto &p : sites) if(p.folder == curFolder) shown.push_back(&p);
  std::stable_sort(shown.begin(), shown.end(), [](const sbpolicy::SiteProfile *a,
						  const sbpolicy::SiteProfile *b) {
    return LessNoCase(a->name, b->name);
  });
  for(const auto *p : shown) {
    bool open = running.count(FromStd(p->id)) > 0;
    ws->Add(new SiteTile(grid, this, *p, open), 0, wxALL, 6);
    here++;
  }
  if(sites.empty() && here == 0) {
    wxString text = SitesLocked() ?
      "No sites have been set up. Ask your administrator." :
      "No sites yet.\n\nFile > Add Site to add your bank, card or brokerage site,\n"
      "or File > Import Site File to use one of the samples in\n" +
      g_paths.programDir + wxFILE_SEP_PATH + "sample-sites.\n\n"
      "File > New Folder groups sites, for example Banking and Brokerage.";
    ws->Add(new wxStaticText(grid, wxID_ANY, text), 0, wxALL, 20);
  }
  else if(here == 0) {
    ws->Add(new wxStaticText(grid, wxID_ANY, SitesLocked() ? "This folder is empty." :
			     "This folder is empty.\n\nFile > Add Site adds a site here, and "
			     "a site's Move to Folder\n(right click) moves one in."), 0, wxALL, 20);
  }
  grid->SetSizer(ws, true);
  grid->FitInside();
  grid->Scroll(0, 0);
  grid->Layout();
  BuildPathBar();
  if(!errors.empty()) {
    wxString msg = "Some site files were not loaded:\n\n";
    for(const auto &e : errors) msg += FromStd(e) + "\n";
    wxMessageBox(msg, "Sites", wxOK | wxICON_WARNING, this);
  }
  SetStatusText(wxString::Format("%d site(s)", (int)sites.size()), 1);
}

void LauncherFrame::BuildPathBar()
// All sites > Brokerage > Retirement: each part opens that folder
{
  pathBar->DestroyChildren();
  wxBoxSizer *s = new wxBoxSizer(wxHORIZONTAL);
  if(!g_knownFolders.empty()) {
    std::vector<std::string> parts;
    for(std::string f = curFolder; !f.empty(); f = ParentFolder(f)) parts.insert(parts.begin(), f);
    parts.insert(parts.begin(), std::string());
    if(!curFolder.empty()) {
      wxButton *up = new wxButton(pathBar, wxID_ANY, "Up", wxDefaultPosition, wxDefaultSize,
				  wxBU_EXACTFIT);
      up->SetBitmap(wxArtProvider::GetBitmap(wxART_GO_UP, wxART_BUTTON));
      up->SetToolTip("The folder above (Backspace)");
      std::string parent = ParentFolder(curFolder);
      up->Bind(wxEVT_BUTTON, [this, parent](wxCommandEvent &) {
	CallAfter([this, parent]() { OpenFolder(parent); });
      });
      s->Add(up, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    }
    for(size_t i = 0; i < parts.size(); i++) {
      if(i) s->Add(new wxStaticText(pathBar, wxID_ANY, ">"), 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 2);
      wxString label = parts[i].empty() ? wxString("All sites") : FromStd(FolderName(parts[i]));
      if(i + 1 == parts.size()) {
	wxStaticText *t = new wxStaticText(pathBar, wxID_ANY, label);
	t->SetFont(t->GetFont().Bold());
	s->Add(t, 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 6);
      }
      else {
	wxButton *b = new wxButton(pathBar, wxID_ANY, label, wxDefaultPosition, wxDefaultSize,
				   wxBU_EXACTFIT | wxBORDER_NONE);
	std::string f = parts[i];
	b->Bind(wxEVT_BUTTON, [this, f](wxCommandEvent &) {
	  CallAfter([this, f]() { OpenFolder(f); });
	});
	s->Add(b, 0, wxALIGN_CENTER_VERTICAL);
      }
    }
  }
  pathBar->SetSizer(s, true);
  pathBar->Show(!g_knownFolders.empty());
  pathBar->GetParent()->Layout();
}

void LauncherFrame::OpenFolder(const std::string &folder)
{
  curFolder = folder;
  ReloadSites();
}

void LauncherFrame::ShowFolderMenu(const std::string &folder)
{
  wxMenu menu;
  menu.Append(SB_FOLDER_OPEN, "&Open");
  menu.Append(SB_FOLDER_RENAME, "Re&name...");
  menu.Append(SB_FOLDER_REMOVE, "&Remove");
  bool empty = true;
  for(const auto &p : sites) if(InFolder(p.folder, folder)) empty = false;
  menu.Enable(SB_FOLDER_RENAME, !SitesLocked());
  menu.Enable(SB_FOLDER_REMOVE, !SitesLocked() && empty);
  int cmd = GetPopupMenuSelectionFromUser(menu);
  if(cmd == SB_FOLDER_OPEN) CallAfter([this, folder]() { OpenFolder(folder); });
  else if(cmd == SB_FOLDER_RENAME) CallAfter([this, folder]() { RenameFolder(folder); });
  else if(cmd == SB_FOLDER_REMOVE) CallAfter([this, folder]() { RemoveFolder(folder); });
}

bool LauncherFrame::SaveFolders(const std::vector<std::string> &folders)
// Only the folder list changes in the user's own settings file; the
// administrator's values are not copied into it
{
  bool locked;
  sbpolicy::AppSettings user = sbpolicy::LoadSettings(ToStd(g_paths.settingsFile), "", locked);
  user.folders = folders;
  std::string err;
  if(!sbpolicy::SaveSettings(ToStd(g_paths.settingsFile), user, err)) {
    wxMessageBox(FromStd(err), "Folders", wxOK | wxICON_ERROR, this);
    return false;
  }
  g_settings.folders = folders;
  return true;
}

void LauncherFrame::OnNewFolder(wxCommandEvent &)
{
  if(SitesLocked()) return;
  wxString where = curFolder.empty() ? wxString("the top level") : FromStd(curFolder);
  wxTextEntryDialog dlg(this, "Name of the new folder in " + where + ":\n"
			"(\"A/B\" makes a folder inside another)", "New Folder");
  if(dlg.ShowModal() != wxID_OK) return;
  std::string name = ToStd(dlg.GetValue()), err;
  if(!sbpolicy::NormalizeFolder(name, err) || name.empty()) {
    wxMessageBox(err.empty() ? wxString("Type a folder name.") : "Folder: " + FromStd(err) + ".",
		 "New Folder", wxOK | wxICON_ERROR, this);
    return;
  }
  std::string full = curFolder.empty() ? name : curFolder + "/" + name;
  std::string check = full;
  if(!sbpolicy::NormalizeFolder(check, err)) {
    wxMessageBox("Folder: " + FromStd(err) + ".", "New Folder", wxOK | wxICON_ERROR, this);
    return;
  }
  if(std::find(g_knownFolders.begin(), g_knownFolders.end(), full) != g_knownFolders.end()) {
    wxMessageBox(FromStd(full) + " exists.", "New Folder", wxOK | wxICON_INFORMATION, this);
    return;
  }
  std::vector<std::string> folders = g_settings.folders;
  folders.push_back(full);
  if(!SaveFolders(folders)) return;
  sbpolicy::Audit("", "folder added");
  ReloadSites();
}

void LauncherFrame::MoveSite(const sbpolicy::SiteProfile &p)
{
  if(SitesLocked()) return;
  wxArrayString choices;
  choices.Add("(All sites, the top level)");
  for(const auto &f : g_knownFolders) choices.Add(FromStd(f));
  wxSingleChoiceDialog dlg(this, "Move " + FromStd(p.name) + " to:", "Move to Folder", choices);
  int sel = 0;
  for(size_t i = 0; i < g_knownFolders.size(); i++) {
    if(g_knownFolders[i] == p.folder) sel = (int)i + 1;
  }
  dlg.SetSelection(sel);
  if(dlg.ShowModal() != wxID_OK) return;
  int i = dlg.GetSelection();
  std::string to = i <= 0 ? std::string() : g_knownFolders[i - 1];
  if(to == p.folder) return;
  sbpolicy::SiteProfile copy = p;
  copy.folder = to;
  std::string err;
  if(!sbpolicy::SaveSite(ToStd(g_paths.sitesDir), copy, err)) {
    wxMessageBox(FromStd(err), "Move to Folder", wxOK | wxICON_ERROR, this);
    return;
  }
  // The old folder stays, empty, until it is removed
  if(!p.folder.empty() && std::find(g_settings.folders.begin(), g_settings.folders.end(),
				    p.folder) == g_settings.folders.end()) {
    std::vector<std::string> folders = g_settings.folders;
    folders.push_back(p.folder);
    SaveFolders(folders);
  }
  sbpolicy::Audit(p.id, "site moved to another folder");
  ReloadSites();
}

void LauncherFrame::RenameFolder(const std::string &folder)
{
  if(SitesLocked()) return;
  wxTextEntryDialog dlg(this, "New name for " + FromStd(folder) + ":", "Rename Folder",
			FromStd(FolderName(folder)));
  if(dlg.ShowModal() != wxID_OK) return;
  std::string name = ToStd(dlg.GetValue()), err;
  if(!sbpolicy::NormalizeFolder(name, err) || name.empty() || name.find('/') != std::string::npos) {
    wxMessageBox(err.empty() ? wxString("Type one folder name, without \"/\".") :
		 "Folder: " + FromStd(err) + ".", "Rename Folder", wxOK | wxICON_ERROR, this);
    return;
  }
  std::string parent = ParentFolder(folder);
  std::string to = parent.empty() ? name : parent + "/" + name;
  if(to == folder) return;
  if(std::find(g_knownFolders.begin(), g_knownFolders.end(), to) != g_knownFolders.end()) {
    wxMessageBox(FromStd(to) + " exists.", "Rename Folder", wxOK | wxICON_ERROR, this);
    return;
  }
  auto renamed = [&](const std::string &f) { return to + f.substr(folder.size()); };
  // Check every new path first, so nothing is half renamed
  for(const auto &f : g_knownFolders) {
    if(!InFolder(f, folder)) continue;
    std::string n = renamed(f);
    if(!sbpolicy::NormalizeFolder(n, err)) {
      wxMessageBox("Folder: " + FromStd(err) + ".", "Rename Folder", wxOK | wxICON_ERROR, this);
      return;
    }
  }
  int failed = 0;
  for(const auto &p : sites) {
    if(p.folder.empty() || !InFolder(p.folder, folder)) continue;
    sbpolicy::SiteProfile copy = p;
    copy.folder = renamed(p.folder);
    if(!sbpolicy::SaveSite(ToStd(g_paths.sitesDir), copy, err)) failed++;
  }
  std::vector<std::string> folders;
  for(const auto &f : g_settings.folders) folders.push_back(InFolder(f, folder) ? renamed(f) : f);
  SaveFolders(folders);
  if(InFolder(curFolder, folder) && !curFolder.empty()) curFolder = renamed(curFolder);
  sbpolicy::Audit("", "folder renamed");
  if(failed) {
    wxMessageBox(wxString::Format("%d site(s) could not be moved to the renamed folder.", failed),
		 "Rename Folder", wxOK | wxICON_WARNING, this);
  }
  ReloadSites();
}

void LauncherFrame::RemoveFolder(const std::string &folder)
{
  if(SitesLocked()) return;
  for(const auto &p : sites) {
    if(InFolder(p.folder, folder)) {
      wxMessageBox("Move or remove the sites in " + FromStd(folder) + " first.",
		   "Remove Folder", wxOK | wxICON_INFORMATION, this);
      return;
    }
  }
  std::vector<std::string> folders;
  for(const auto &f : g_settings.folders) if(!InFolder(f, folder)) folders.push_back(f);
  if(!SaveFolders(folders)) return;
  sbpolicy::Audit("", "folder removed");
  ReloadSites();
}

void LauncherFrame::UpdateSecurityBanner()
{
  if(!report) return;
  int engine_findings = 0, other = 0;
  for(const auto &f : report->findings) {
    bool eng = false;
    for(const auto &c : components) if(c.key == f.component && c.web_engine) eng = true;
    (eng ? engine_findings : other)++;
  }
  wxString when = FromStd(report->checked_at);
  if(report->engine_blocked) {
    banner->ShowMessage("The web engine has a serious known vulnerability. Sites stay closed "
			"until it is updated. See Security > Security Status.", wxICON_ERROR);
  }
  else if(report->below_baseline && g_settings.enforce_baseline) {
    banner->ShowMessage("A component is older than the security baseline. Sites stay closed "
			"until it is updated. See Security > Security Status.", wxICON_ERROR);
  }
  else if(engine_findings + other > 0) {
    banner->ShowMessage(wxString::Format("%d known vulnerabilities in the browser's components "
					 "(%d in the web engine). See Security > Security Status.",
					 engine_findings + other, engine_findings), wxICON_WARNING);
  }
  else if(!report->errors.empty()) {
    banner->ShowMessage("The online vulnerability check could not reach its servers. The "
			"baseline check passed. Details: Security > Security Status.",
			wxICON_INFORMATION);
  }
  else banner->Dismiss();
  SetStatusText(cveRunning ? "Checking for vulnerabilities..." :
		"Security check: " + when, 1);
}

void LauncherFrame::StartCveCheck(bool show_when_done)
{
  if(cveRunning) return;
  if(cveThread.joinable()) cveThread.join();
  cveRunning = true;
  SetStatusText("Checking for vulnerabilities...", 1);
  std::vector<sbpolicy::Component> comps = components;
  sbpolicy::AppSettings settings = g_settings;
  std::string baseline = ToStd(g_paths.baselineFile);
  cveThread = std::thread([comps, settings, baseline, show_when_done]() {
    sbpolicy::VulnReport r = sbpolicy::CheckVulnerabilities(comps, baseline, settings);
    std::lock_guard<std::mutex> lock(g_launcherMtx);
    if(g_launcher) {
      LauncherFrame *f = g_launcher;
      f->CallAfter([f, r, show_when_done]() { f->CveCheckDone(r, show_when_done); });
    }
  });
}

void LauncherFrame::CveCheckDone(const sbpolicy::VulnReport &r, bool show)
{
  cveRunning = false;
  if(cveThread.joinable()) cveThread.join();
  report.reset(new sbpolicy::VulnReport(r));
  sbpolicy::Audit("", "CVE check: " + std::to_string(r.findings.size()) + " finding(s), " +
		  std::to_string(r.errors.size()) + " lookup error(s)");
  UpdateSecurityBanner();
  if(show) ShowSecurityStatus(this, components, report.get(), false);
}

void LauncherFrame::ShowTileMenu(const sbpolicy::SiteProfile &p)
{
  wxMenu menu;
  menu.Append(SB_SITE_OPEN, "&Open");
  if(!p.links.empty()) {
    // The site's own pages, in its one window and session
    wxMenu *links = new wxMenu;
    for(size_t i = 0; i < p.links.size() && i < (size_t)sbpolicy::kMaxSiteLinks; i++) {
      wxString name = FromStd(p.links[i].name);
      name.Replace("&", "&&");
      links->Append(SB_SITE_LINK_FIRST + (int)i, name, FromStd(p.links[i].url));
    }
    menu.AppendSubMenu(links, "&Links");
  }
  menu.Append(SB_SITE_EDIT, SitesLocked() ? "&View Settings..." : "&Settings...");
  menu.Append(SB_SITE_MOVE, "&Move to Folder...");
  menu.Append(SB_SITE_REMOVE, "&Remove");
  menu.Enable(SB_SITE_MOVE, !SitesLocked());
  menu.Enable(SB_SITE_REMOVE, !SitesLocked() && !running.count(FromStd(p.id)));
  int cmd = GetPopupMenuSelectionFromUser(menu);
  // The dialogs rebuild the grid, which destroys the tile that called
  sbpolicy::SiteProfile copy = p;
  if(cmd == SB_SITE_OPEN) OpenSite(copy);
  else if(cmd >= SB_SITE_LINK_FIRST && cmd <= SB_SITE_LINK_LAST) {
    int link = cmd - SB_SITE_LINK_FIRST;
    CallAfter([this, copy, link]() { OpenLink(copy, link); });
  }
  else if(cmd == SB_SITE_EDIT) CallAfter([this, copy]() { EditSite(copy); });
  else if(cmd == SB_SITE_MOVE) CallAfter([this, copy]() { MoveSite(copy); });
  else if(cmd == SB_SITE_REMOVE) CallAfter([this, copy]() { RemoveSite(copy); });
}

void LauncherFrame::OpenLink(const sbpolicy::SiteProfile &p, int link)
// An open site goes to the link in its window (the request is the link's
// number in a file in its profile folder); otherwise it opens there
{
  if(link < 0 || link >= (int)p.links.size()) return;
  auto r = running.find(FromStd(p.id));
  if(r == running.end()) {
    OpenSite(p, link);
    return;
  }
  wxString file = sbtools::GotoFile(r->second.profileDir);
  wxFile f;
  if(f.Create(file + ".new", true, wxS_IRUSR | wxS_IWUSR) &&
     f.Write(wxString::Format("%d\n", link)) && f.Close()) {
    wxRenameFile(file + ".new", file, true);
  }
}

void LauncherFrame::OpenSite(const sbpolicy::SiteProfile &p, int link)
{
  wxString id = FromStd(p.id);
  if(running.count(id)) {
    wxMessageBox(FromStd(p.name) + " is already open.", "DataReel Secure Browser",
		 wxOK | wxICON_INFORMATION, this);
    return;
  }
  if(report && ((g_settings.enforce_baseline && report->below_baseline) || report->engine_blocked)) {
    wxMessageBox("Sites cannot be opened until the web engine is updated:\n\n" +
		 wxString(report->below_baseline ? "It is older than the minimum version in the "
			  "security baseline." : "It has a known vulnerability at or above the "
			  "blocking score.") +
		 "\n\nInstall the system updates, then start the browser again. Security > "
		 "Security Status lists the details.",
		 "Security update needed", wxOK | wxICON_ERROR, this);
    sbpolicy::Audit(p.id, "open refused: web engine needs an update");
    return;
  }

  RunningSite rs;
  rs.profile = p;
  wxString err;
  bool encrypt = sbpolicy::SiteDataEncrypted(p, g_settings);
  if(p.storage == sbpolicy::StorageMode::Ephemeral || encrypt) {
    rs.profileDir = sbtools::NewRamProfileDir(id, err);
    rs.ramProfile = true;
    if(rs.profileDir.IsEmpty()) {
      wxMessageBox(err, "DataReel Secure Browser", wxOK | wxICON_ERROR, this);
      return;
    }
  }
  else {
    rs.profileDir = g_paths.profilesDir + wxFILE_SEP_PATH + id;
    if(!wxFileName::DirExists(rs.profileDir)) {
      wxFileName::Mkdir(rs.profileDir, 0700, wxPATH_MKDIR_FULL);
    }
  }
  auto give_up = [&](const wxString &why, const std::string &audit) {
    sbtools::Wipe(rs.password);
    if(rs.ramProfile) sbpolicy::WipeFolder(ToStd(rs.profileDir));
    if(!why.IsEmpty()) wxMessageBox(why, FromStd(p.name), wxOK | wxICON_ERROR, this);
    if(!audit.empty()) sbpolicy::Audit(p.id, audit);
  };

  // 12/01/2026: one master password gives the site's data key and its
  // sign-in, read from the browser's password database in one go
  SiteLogin login;
  bool want_login = p.vault_login && sbtools::VaultExists();
  if(encrypt || want_login) {
    std::string master;
    if(!sbtools::VaultExists()) {
      if(!CreateVault(master, FromStd(p.name) + " keeps site data, which is encrypted with a "
		      "key kept in the browser's password database.")) {
	give_up(wxString(), std::string());
	return;
      }
    }
    else if(!AskMaster("Open " + FromStd(p.name), master)) {
      give_up(wxString(), std::string());
      return;
    }
    sbtools::VaultEntry e;
    bool wrong = false;
    bool ok;
    {
      wxBusyCursor busy;
      ok = sbtools::VaultRead(master, p.id, e, err, &wrong);
    }
    if(!ok) {
      if(wrong) ForgetMaster();
      sbtools::Wipe(master);
      give_up(err, "password database not opened");
      return;
    }
    if(encrypt && e.data_key.empty()) {
      // The first time the site keeps data: a new random key
      if(wxFileName::FileExists(sbtools::EncryptedProfileFile(id))) {
	if(wxMessageBox("The saved data of " + FromStd(p.name) + " was encrypted with a key "
			"that is not in the password database, so it cannot be opened.\n\n"
			"Delete it and start with empty site data?", FromStd(p.name),
			wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) {
	  e.Wipe();
	  sbtools::Wipe(master);
	  give_up(wxString(), "saved data not opened: no data key");
	  return;
	}
	sbtools::RemoveIfExists(sbtools::EncryptedProfileFile(id));
	sbpolicy::Audit(p.id, "saved data deleted: no data key");
      }
      ok = sbtools::NewDataKey(e.data_key, err);
      if(ok) {
	wxBusyCursor busy;
	ok = sbtools::VaultWrite(master, p.id, { { "previous-password", e.data_key },
						 { "website-link", p.start_url } },
				 !e.found, err);
      }
      if(!ok) {
	e.Wipe();
	sbtools::Wipe(master);
	give_up(err, "data key not saved");
	return;
      }
      sbpolicy::Audit(p.id, "new data key saved in the password database");
    }
    MasterWorked(master);
    sbtools::Wipe(master);
    if(encrypt) {
      rs.encrypted = true;
      rs.password.swap(e.data_key);
    }
    if(want_login && e.found) {
      login.username.swap(e.username);
      login.password.swap(e.password);
    }
    e.Wipe();
  }

  if(rs.encrypted) {
    bool ok;
    {
      wxBusyCursor busy;
      ok = sbtools::OpenEncryptedProfile(id, rs.profileDir, rs.password, err);
    }
    if(!ok) {
      login.Wipe();
      give_up(err, "saved profile not opened");
      return;
    }
  }

  // Environment of the site process: the launcher's, without the
  // blocked variables, plus the profile folder
  wxExecuteEnv env;
  wxGetEnvMap(&env.env);
  for(int i = 0; sbenv::kBlockedEnv[i]; i++) env.env.erase(sbenv::kBlockedEnv[i]);
  env.env["SBROWSER_PROFILE_DIR"] = rs.profileDir;
  // The sign-in goes to the site process on its standard input
  if(!login.Empty()) env.env["SBROWSER_LOGIN"] = "1";
#if defined(__WINDOWS__)
  env.env["WEBVIEW2_USER_DATA_FOLDER"] = rs.profileDir;
#else
  env.env["XDG_DATA_HOME"] = rs.profileDir + "/data";
  env.env["XDG_CACHE_HOME"] = rs.profileDir + "/cache";
  // Downloads, if the site allows them, are saved where the user picks
  env.env.erase("XDG_DOWNLOAD_DIR");
#endif
  wxString exe = wxStandardPaths::Get().GetExecutablePath();
#if !defined(__WINDOWS__)
  // Site processes run this same program file. If it was replaced or
  // removed since the guard checked it, refuse: the new file was not
  // checked against the manifest.
  {
    struct stat now, self;
    if(stat(exe.fn_str(), &now) != 0 || stat("/proc/self/exe", &self) != 0 ||
       now.st_dev != self.st_dev || now.st_ino != self.st_ino) {
      if(rs.ramProfile) sbpolicy::WipeFolder(ToStd(rs.profileDir));
      sbtools::Wipe(rs.password);
      login.Wipe();
      wxMessageBox("The browser was updated or moved while it was running. Close it and "
		   "start it again.", "DataReel Secure Browser", wxOK | wxICON_ERROR, this);
      sbpolicy::Audit(p.id, "not opened: the program file changed while the launcher ran");
      return;
    }
  }
#endif
  wxString link_arg = wxString::Format("%d", link);
  const wxChar *argv[] = { exe.wc_str(), wxT("--site"), id.wc_str(),
			   link >= 0 ? wxT("--link") : nullptr, link_arg.wc_str(), nullptr };
  SiteProcess *proc = new SiteProcess(id);
  if(!login.Empty()) proc->Redirect();
  long pid = wxExecute(argv, wxEXEC_ASYNC, proc, &env);
  if(pid > 0 && !login.Empty()) {
    // user name NUL password NUL, then end of input
    std::string msg = login.username;
    msg.push_back('\0');
    msg += login.password;
    msg.push_back('\0');
    wxOutputStream *out = proc->GetOutputStream();
    if(out) out->Write(msg.data(), msg.size());
    proc->CloseOutput();
    sbtools::Wipe(msg);
  }
  login.Wipe();
  if(pid <= 0) {
    delete proc;
    if(rs.ramProfile) sbpolicy::WipeFolder(ToStd(rs.profileDir));
    sbtools::Wipe(rs.password);
    wxMessageBox("Cannot start the site window.", "DataReel Secure Browser",
		 wxOK | wxICON_ERROR, this);
    return;
  }
  rs.pid = pid;
  rs.process = proc;
  running[id] = rs;
  sbpolicy::Audit(p.id, "site process started, pid " + std::to_string(pid));
  ReloadSites();
}

void LauncherFrame::SiteClosed(const wxString &id, int status)
{
  auto it = running.find(id);
  if(it == running.end()) return;
  RunningSite rs = it->second;
  running.erase(it);
  const sbpolicy::SiteProfile &p = rs.profile;

  // keep-site-data: delete cookie files the engine wrote (WebView2
  // keeps cookies on disk; WebKitGTK keeps them in memory here)
  if(p.storage == sbpolicy::StorageMode::KeepSiteData) {
    std::error_code ec;
    for(auto e = fs::recursive_directory_iterator(ToStd(rs.profileDir), ec);
	e != fs::recursive_directory_iterator(); e.increment(ec)) {
      if(ec) break;
      std::string name = e->path().filename().string();
      if(e->is_regular_file(ec) && (name == "Cookies" || name == "Cookies-journal" ||
				    name == "cookies.sqlite" || name == "sbrowser-cookies.sqlite")) {
	fs::remove(e->path(), ec);
      }
    }
  }

  if(rs.encrypted) {
    for(;;) {
      wxString err;
      bool ok;
      {
	wxBusyCursor busy;
	ok = sbtools::SaveEncryptedProfile(id, rs.profileDir, rs.password, err);
      }
      if(ok) {
	sbpolicy::Audit(p.id, "saved profile encrypted");
	break;
      }
      int answer = wxMessageBox(err + "\n\nTry again? No discards this session's site data.",
				FromStd(p.name), wxYES_NO | wxICON_ERROR, this);
      if(answer != wxYES) {
	sbpolicy::Audit(p.id, "saved profile not updated: " + ToStd(err));
	break;
      }
    }
    sbtools::Wipe(rs.password);
  }
  if(rs.ramProfile) {
    sbpolicy::WipeFolder(ToStd(rs.profileDir));
    // The site process may have ended before it wrote the file
    std::error_code ec;
    std::filesystem::remove(ToStd(rs.profileDir + ".pid"), ec);
  }
  sbpolicy::Audit(p.id, "site process ended, status " + std::to_string(status));
  if(closing) {
    if(running.empty()) Close(true);
    return;
  }
  ReloadSites();
}

void LauncherFrame::EditSite(const sbpolicy::SiteProfile &p)
{
  sbpolicy::SiteProfile copy = p;
  SiteLogin login;
  if(!EditSiteDialog(this, copy, false, SitesLocked(), &login)) return;
  if(!login.Empty() && SaveLogin(copy, login)) copy.vault_login = true;
  login.Wipe();
  std::string err;
  if(!sbpolicy::SaveSite(ToStd(g_paths.sitesDir), copy, err)) {
    wxMessageBox(FromStd(err), "Site settings", wxOK | wxICON_ERROR, this);
    return;
  }
  sbpolicy::Audit(copy.id, "site settings changed");
  if(running.count(FromStd(p.id))) {
    wxMessageBox("The new settings apply the next time the site is opened.",
		 "Site settings", wxOK | wxICON_INFORMATION, this);
  }
  ReloadSites();
}

void LauncherFrame::RemoveSite(const sbpolicy::SiteProfile &p)
{
  if(SitesLocked() || running.count(FromStd(p.id))) return;
  wxString enc = sbtools::EncryptedProfileFile(FromStd(p.id));
  wxString msg = "Remove " + FromStd(p.name) + "?";
  bool has_saved = wxFileName::FileExists(enc) ||
    wxFileName::DirExists(g_paths.profilesDir + wxFILE_SEP_PATH + FromStd(p.id));
  if(has_saved) msg += "\n\nIts saved site data is deleted too.";
  if(wxMessageBox(msg, "Remove site", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES)
    return;
  std::string err;
  if(!sbpolicy::DeleteSite(ToStd(g_paths.sitesDir), p.id, err)) {
    wxMessageBox(FromStd(err), "Remove site", wxOK | wxICON_ERROR, this);
    return;
  }
  DeleteVaultRecord(p);
  sbtools::RemoveIfExists(enc);
  if(wxFileName::FileExists(SavedSiteIconFile(p.id))) sbtools::RemoveIfExists(SavedSiteIconFile(p.id));
  sbpolicy::WipeFolder(ToStd(g_paths.profilesDir + wxFILE_SEP_PATH + FromStd(p.id)));
  sbpolicy::Audit(p.id, "site removed");
  ReloadSites();
}

void LauncherFrame::OnAdd(wxCommandEvent &)
{
  if(SitesLocked()) return;
  sbpolicy::SiteProfile p;
  p.folder = curFolder;
  SiteLogin login;
  if(!EditSiteDialog(this, p, true, false, &login)) return;
  if(!login.Empty() && SaveLogin(p, login)) p.vault_login = true;
  login.Wipe();
  std::string err;
  if(!sbpolicy::SaveSite(ToStd(g_paths.sitesDir), p, err)) {
    wxMessageBox(FromStd(err), "Add site", wxOK | wxICON_ERROR, this);
    return;
  }
  sbpolicy::Audit(p.id, "site added");
  ReloadSites();
}

void LauncherFrame::OnImport(wxCommandEvent &)
{
  if(SitesLocked()) return;
  wxString start = g_paths.programDir + wxFILE_SEP_PATH + "sample-sites";
  wxFileDialog dlg(this, "Import a site file", start, "", "Site files (*.site)|*.site",
		   wxFD_OPEN | wxFD_FILE_MUST_EXIST);
  if(dlg.ShowModal() != wxID_OK) return;
  sbpolicy::SiteProfile p;
  std::string err;
  if(!sbpolicy::LoadSite(ToStd(dlg.GetPath()), p, err)) {
    wxMessageBox(FromStd(err), "Import site", wxOK | wxICON_ERROR, this);
    return;
  }
  if(wxFileName::FileExists(FromStd(sbpolicy::SiteFileName(ToStd(g_paths.sitesDir), p.id))) &&
     wxMessageBox("A site named " + FromStd(p.id) + " exists. Replace it?", "Import site",
		  wxYES_NO | wxNO_DEFAULT, this) != wxYES) return;
  // Show it before it is saved, so nothing is accepted unseen. A login
  // in another user's password database does not come with the file.
  p.vault_login = false;
  if(p.folder.empty()) p.folder = curFolder;
  SiteLogin login;
  if(!EditSiteDialog(this, p, false, false, &login)) return;
  if(!login.Empty() && SaveLogin(p, login)) p.vault_login = true;
  login.Wipe();
  if(!sbpolicy::SaveSite(ToStd(g_paths.sitesDir), p, err)) {
    wxMessageBox(FromStd(err), "Import site", wxOK | wxICON_ERROR, this);
    return;
  }
  sbpolicy::Audit(p.id, "site imported");
  ReloadSites();
}

void LauncherFrame::OnReload(wxCommandEvent &)
{
  ReloadSites();
}

void LauncherFrame::OnSecurityStatus(wxCommandEvent &)
{
  ShowSecurityStatus(this, components, report.get(), cveRunning);
}

void LauncherFrame::OnCveCheck(wxCommandEvent &)
{
  if(!g_settings.cve_online) {
    wxMessageBox("The online check is turned off (Security > Settings). The offline baseline "
		 "check runs at every start.", "Vulnerability check", wxOK | wxICON_INFORMATION, this);
    return;
  }
  StartCveCheck(true);
}

void LauncherFrame::OnSettings(wxCommandEvent &)
{
  sbpolicy::AppSettings s = g_settings;
  if(!EditSettingsDialog(this, s, g_settingsLocked)) return;
  std::string err;
  if(!sbpolicy::SaveSettings(ToStd(g_paths.settingsFile), s, err)) {
    wxMessageBox(FromStd(err), "Settings", wxOK | wxICON_ERROR, this);
    return;
  }
  // Administrator values still win
  bool locked;
  g_settings = sbpolicy::LoadSettings(ToStd(g_paths.settingsFile), ToStd(g_paths.policyFile), locked);
  sbpolicy::Audit("", "settings changed");
}

void LauncherFrame::OnShowLog(wxCommandEvent &)
{
  wxString text;
  wxFile f;
  if(wxFileName::FileExists(g_paths.logFile) && f.Open(g_paths.logFile)) {
    wxFileOffset len = f.Length();
    wxFileOffset start = len > 256 * 1024 ? len - 256 * 1024 : 0;
    f.Seek(start);
    std::string buf((size_t)(len - start), '\0');
    f.Read(&buf[0], buf.size());
    text = FromStd(buf);
  }
  wxDialog dlg(this, wxID_ANY, "Audit log: " + g_paths.logFile, wxDefaultPosition,
	       wxSize(760, 480), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
  wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
  wxTextCtrl *t = new wxTextCtrl(&dlg, wxID_ANY, text.IsEmpty() ? "(empty)" : text,
				 wxDefaultPosition, wxDefaultSize,
				 wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL);
  t->SetFont(wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE));
  t->ShowPosition(t->GetLastPosition());
  s->Add(t, 1, wxEXPAND | wxALL, 8);
  s->Add(dlg.CreateButtonSizer(wxCLOSE), 0, wxEXPAND | wxALL, 8);
  dlg.SetSizer(s);
  dlg.SetEscapeId(wxID_CLOSE);
  dlg.ShowModal();
}

void LauncherFrame::OnClose(wxCloseEvent &event)
{
  if(!running.empty() && event.CanVeto()) {
    if(!closing) {
      int answer = wxMessageBox(wxString::Format("%d site(s) are open. Close them and exit?",
						 (int)running.size()),
				"DataReel Secure Browser", wxYES_NO | wxICON_QUESTION, this);
      if(answer != wxYES) {
	event.Veto();
	return;
      }
      closing = true;
      // The site windows close themselves on SIGTERM (Unix) or a close
      // message (Windows); SiteClosed() saves their data and closes
      // the launcher when the last one is gone
      for(auto &r : running) wxKill(r.second.pid, wxSIGTERM, nullptr, wxKILL_CHILDREN);
    }
    event.Veto();
    return;
  }
  event.Skip();
}

// --------------------------------------------------------------
// Password database (12/01/2026)
// --------------------------------------------------------------
bool LauncherFrame::AskMaster(const wxString &title, std::string &master)
{
  int keep = g_settings.vault_unlock_minutes;
  if(!vaultMaster.empty() && (keep < 0 || (keep > 0 && wxGetLocalTime() - vaultUsed < keep * 60L))) {
    master = vaultMaster;
    vaultUsed = wxGetLocalTime();
    return true;
  }
  ForgetMaster();
  return sbtools::AskPassword(this, "Master password of the browser's password database\n" +
			      sbtools::VaultFile(), title, master);
}

void LauncherFrame::MasterWorked(const std::string &master)
{
  if(g_settings.vault_unlock_minutes == 0) return;
  if(vaultMaster != master) {
    sbtools::Wipe(vaultMaster);
    vaultMaster = master;
  }
  vaultUsed = wxGetLocalTime();
}

void LauncherFrame::ForgetMaster()
{
  sbtools::Wipe(vaultMaster);
  vaultUsed = 0;
}

bool LauncherFrame::CreateVault(std::string &master, const wxString &why)
{
  wxString file = sbtools::VaultFile();
  wxString msg = why;
  if(!msg.IsEmpty()) msg += "\n\n";
  msg += "The browser keeps each site's user name, password and data key in one "
    "Encrypted Password Database:\n" + file + "\n\nCreate it now? You choose its master "
    "password next. Keep it safe: without it the site data cannot be opened.";
  if(wxMessageBox(msg, "Password database", wxYES_NO | wxICON_QUESTION, this) != wxYES) {
    return false;
  }
  if(!sbtools::AskPassword(this, "Choose the master password of the password database "
			   "(at least 12 characters):", "Password database", master, true)) {
    return false;
  }
  wxString err;
  bool ok;
  {
    wxBusyCursor busy;
    ok = sbtools::VaultCreate(master, err);
  }
  if(!ok) {
    sbtools::Wipe(master);
    wxMessageBox(err, "Password database", wxOK | wxICON_ERROR, this);
    return false;
  }
  sbpolicy::Audit("", "password database created");
  return true;
}

bool LauncherFrame::SaveLogin(const sbpolicy::SiteProfile &p, SiteLogin &login)
{
  std::string master;
  if(!sbtools::VaultExists()) {
    if(!CreateVault(master, "The user name and password are kept in the browser's password "
		    "database, never in the site file.")) return false;
  }
  else if(!AskMaster("Save the sign-in of " + FromStd(p.name), master)) return false;
  sbtools::VaultEntry e;
  wxString err;
  bool wrong = false;
  bool ok;
  {
    wxBusyCursor busy;
    ok = sbtools::VaultRead(master, p.id, e, err, &wrong);
    if(ok) {
      std::vector<std::pair<std::string, std::string>> f;
      if(!login.username.empty()) f.push_back({ "username", login.username });
      if(!login.password.empty()) f.push_back({ "password", login.password });
      f.push_back({ "website-link", p.start_url });
      ok = sbtools::VaultWrite(master, p.id, f, !e.found, err, &wrong);
      for(auto &x : f) sbtools::Wipe(x.second);
    }
  }
  e.Wipe();
  if(ok) MasterWorked(master);
  else if(wrong) ForgetMaster();
  sbtools::Wipe(master);
  if(!ok) {
    wxMessageBox("The sign-in was not saved: " + err, FromStd(p.name), wxOK | wxICON_ERROR, this);
    return false;
  }
  sbpolicy::Audit(p.id, "sign-in saved in the password database");
  return true;
}

void LauncherFrame::DeleteVaultRecord(const sbpolicy::SiteProfile &p)
{
  if(!sbtools::VaultExists()) return;
  if(wxMessageBox("Also delete the record of " + FromStd(p.name) + " (user name, password and data "
		  "key) from the password database?", "Remove site",
		  wxYES_NO | wxICON_QUESTION, this) != wxYES) return;
  std::string master;
  if(!AskMaster("Remove " + FromStd(p.name), master)) return;
  wxString err;
  bool wrong = false;
  bool ok;
  {
    wxBusyCursor busy;
    ok = sbtools::VaultDelete(master, p.id, err, &wrong);
  }
  if(ok) MasterWorked(master);
  else if(wrong) ForgetMaster();
  sbtools::Wipe(master);
  if(!ok) wxMessageBox("The record was not deleted: " + err, "Remove site",
		       wxOK | wxICON_ERROR, this);
  else sbpolicy::Audit(p.id, "password database record deleted");
}

void LauncherFrame::OnCreateVault(wxCommandEvent &)
{
  if(sbtools::VaultExists()) {
    wxMessageBox("The password database exists:\n" + sbtools::VaultFile() + "\n\nOpen it in "
		 "the Encrypted Password Database program to see or back up its records, or "
		 "to change its master password.", "Password database",
		 wxOK | wxICON_INFORMATION, this);
    return;
  }
  std::string master;
  if(CreateVault(master, wxString())) {
    MasterWorked(master);
    wxMessageBox("The password database is ready. Add a user name and password to a site "
		 "in its settings, on the Sign-in tab.", "Password database",
		 wxOK | wxICON_INFORMATION, this);
  }
  sbtools::Wipe(master);
}

void LauncherFrame::OnLockVault(wxCommandEvent &)
{
  ForgetMaster();
  sbpolicy::Audit("", "password database locked");
}

void LauncherFrame::OnOpenVaultGui(wxCommandEvent &)
// The Encrypted Password Database program, started in the vault's
// folder (its only argument is the folder its File dialogs open in).
// The installed program only; no password is given to it.
{
  wxString gui = sbtools::FindTool("encrypted_password_database");
  if(gui.IsEmpty()) {
    wxMessageBox(sbtools::ToolMissing("encrypted_password_database") +
		 "\n\nInstall the Encrypted Password Database package.",
		 "Password database", wxOK | wxICON_WARNING, this);
    return;
  }
  if(!sbtools::VaultExists()) {
    wxMessageBox("There is no password database yet. Make it with Security > Create Password "
		 "Database.", "Password database", wxOK | wxICON_INFORMATION, this);
    return;
  }
  wxString dir = wxFileName(sbtools::VaultFile()).GetPath();
  if(wxMessageBox("The Encrypted Password Database program opens in the folder of the "
		  "browser's database:\n\n" + sbtools::VaultFile() + "\n\nUse File > Open "
		  "there and type the master password. Close the database in that program "
		  "before you open sites: while it is open there, the browser cannot use it.",
		  "Password database", wxOK | wxCANCEL | wxICON_INFORMATION, this) != wxOK) {
    return;
  }
  wxExecuteEnv env;
  wxGetEnvMap(&env.env);
  for(int i = 0; sbenv::kBlockedEnv[i]; i++) env.env.erase(sbenv::kBlockedEnv[i]);
  const wxChar *argv[] = { gui.wc_str(), dir.wc_str(), nullptr };
  long pid = wxExecute(argv, wxEXEC_ASYNC, nullptr, &env);
  if(pid <= 0) {
    wxMessageBox("The program could not be started: " + gui, "Password database",
		 wxOK | wxICON_ERROR, this);
    return;
  }
  sbpolicy::Audit("", "password database opened in the EPDB program");
}

void LauncherFrame::ScreenLocked()
// The session's screen locked: the kept master password is forgotten
{
  if(vaultMaster.empty()) return;
  ForgetMaster();
  sbpolicy::Audit("", "password database locked: the screen locked");
}

#if defined(__WXGTK__)
static void on_screen_lock_signal(GDBusConnection *, const gchar *, const gchar *,
				  const gchar *, const gchar *signal, GVariant *params,
				  gpointer data)
// org.gnome.ScreenSaver / org.freedesktop.ScreenSaver ActiveChanged(true),
// or logind's Session.Lock. Any sender may send these, which at most
// makes the launcher forget the password early.
{
  bool locked = false;
  if(g_strcmp0(signal, "ActiveChanged") == 0) {
    gboolean active = FALSE;
    if(params && g_variant_is_of_type(params, G_VARIANT_TYPE("(b)"))) {
      g_variant_get(params, "(b)", &active);
    }
    locked = active;
  }
  else if(g_strcmp0(signal, "Lock") == 0) locked = true;
  if(!locked) return;
  wxWeakRef<LauncherFrame> *weak = static_cast<wxWeakRef<LauncherFrame> *>(data);
  if(weak && weak->get()) (*weak)->ScreenLocked();
}
#endif

void LauncherFrame::WatchScreenLock()
{
#if defined(__WXGTK__)
  static wxWeakRef<LauncherFrame> weak;
  weak = this;
  GDBusConnection *session = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr);
  if(session) {
    for(const char *iface : { "org.gnome.ScreenSaver", "org.freedesktop.ScreenSaver" }) {
      g_dbus_connection_signal_subscribe(session, nullptr, iface, "ActiveChanged", nullptr,
					 nullptr, G_DBUS_SIGNAL_FLAGS_NONE,
					 on_screen_lock_signal, &weak, nullptr);
    }
  }
  GDBusConnection *system = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, nullptr);
  if(system) {
    g_dbus_connection_signal_subscribe(system, "org.freedesktop.login1",
				       "org.freedesktop.login1.Session", "Lock", nullptr,
				       nullptr, G_DBUS_SIGNAL_FLAGS_NONE,
				       on_screen_lock_signal, &weak, nullptr);
  }
  // The connections stay open for the launcher's life
#elif defined(__WINDOWS__)
  WTSRegisterSessionNotification(GetHWND(), NOTIFY_FOR_THIS_SESSION);
#endif
}

#if defined(__WINDOWS__)
WXLRESULT LauncherFrame::MSWWindowProc(WXUINT msg, WXWPARAM wParam, WXLPARAM lParam)
{
  if(msg == WM_WTSSESSION_CHANGE && wParam == WTS_SESSION_LOCK) ScreenLocked();
  return drdeskfw::MainFrame::MSWWindowProc(msg, wParam, lParam);
}
#endif

std::string LauncherFrame::SitesSignature() const
// Names, sizes and times of the site files: a site window adds sites
// (Add Launcher Icon for This Page)
{
  std::string sig;
  wxDir d(g_paths.sitesDir);
  if(!d.IsOpened()) return sig;
  wxString f;
  for(bool ok = d.GetFirst(&f, "*.site", wxDIR_FILES); ok; ok = d.GetNext(&f)) {
    wxFileName fn(g_paths.sitesDir, f);
    sig += ToStd(f) + ":" + std::to_string(fn.GetModificationTime().GetTicks()) + ":" +
      fn.GetSize().ToString().ToStdString() + "\n";
  }
  return sig;
}

void LauncherFrame::OnTick(wxTimerEvent &)
{
  if(wxGetLocalTime() - sitesChecked >= 3) {
    sitesChecked = wxGetLocalTime();
    std::string sig = SitesSignature();
    if(sig != sitesSig) {
      sitesSig = sig;
      ReloadSites();
    }
  }
  // The kept master password ends after its idle time
  int keep = g_settings.vault_unlock_minutes;
  if(!vaultMaster.empty() &&
     (keep == 0 || (keep > 0 && wxGetLocalTime() - vaultUsed >= keep * 60L))) {
    ForgetMaster();
  }
  // Site processes that got their sign-in on standard input: read and
  // drop their output so they never block on a full pipe
  char buf[4096];
  for(auto &r : running) {
    SiteProcess *proc = r.second.process;
    if(!proc || !proc->IsRedirected()) continue;
    while(proc->IsInputAvailable()) proc->GetInputStream()->Read(buf, sizeof(buf));
    while(proc->IsErrorAvailable()) proc->GetErrorStream()->Read(buf, sizeof(buf));
  }
}

void LauncherFrame::OnCloseFrame()
{
  {
    std::lock_guard<std::mutex> lock(g_launcherMtx);
    g_launcher = nullptr;
  }
  // The CVE thread may still be waiting on the network; it reports to
  // nobody now and ends with its timeouts
  if(cveThread.joinable()) cveThread.detach();
  for(auto &r : running) sbtools::Wipe(r.second.password);
  tick.Stop();
  ForgetMaster();
  sbpolicy::Audit("", "launcher closed");
}

// --------------------------------------------------------------
// Security status
// --------------------------------------------------------------
void ShowSecurityStatus(wxWindow *parent, const std::vector<sbpolicy::Component> &comps,
			const sbpolicy::VulnReport *r, bool running)
{
  wxDialog dlg(parent, wxID_ANY, "Security Status", wxDefaultPosition, wxSize(860, 600),
	       wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
  wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
  wxString head = "Web engine: " + sbengine::BackendName() + ". ";
  if(running) head += "An online check is running. ";
  if(r) head += "Last check: " + FromStd(r->checked_at) + ".";
  s->Add(new wxStaticText(&dlg, wxID_ANY, head), 0, wxALL, 8);

  wxListCtrl *list = new wxListCtrl(&dlg, wxID_ANY, wxDefaultPosition, wxSize(-1, 200),
				    wxLC_REPORT | wxLC_SINGLE_SEL);
  list->AppendColumn("Component", wxLIST_FORMAT_LEFT, 380);
  list->AppendColumn("Version", wxLIST_FORMAT_LEFT, 150);
  list->AppendColumn("Looked up in", wxLIST_FORMAT_LEFT, 120);
  list->AppendColumn("Findings", wxLIST_FORMAT_LEFT, 160);
  for(const auto &c : comps) {
    long i = list->InsertItem(list->GetItemCount(), FromStd(c.name));
    list->SetItem(i, 1, c.version.empty() ? wxString("unknown") : FromStd(c.version));
    wxString src = !c.osv_ecosystem.empty() ? wxString("OSV.dev") :
      !c.cpe.empty() ? wxString("NVD") : wxString("baseline only");
    list->SetItem(i, 2, src);
    int n = 0;
    double worst = -1;
    bool baseline = false;
    if(r) {
      for(const auto &f : r->findings) {
	if(f.component != c.key) continue;
	n++;
	if(f.cvss > worst) worst = f.cvss;
	if(f.id == "BASELINE") baseline = true;
      }
    }
    wxString fs_text = baseline ? wxString("below baseline") :
      n == 0 ? wxString("none known") :
      worst >= 0 ? wxString::Format("%d (worst %.1f)", n, worst) : wxString::Format("%d", n);
    list->SetItem(i, 3, fs_text);
    if(baseline || worst >= 7.0) list->SetItemTextColour(i, *wxRED);
  }
  s->Add(list, 0, wxEXPAND | wxLEFT | wxRIGHT, 8);

  wxString text;
  if(r) {
    std::vector<sbpolicy::Finding> f = r->findings;
    std::sort(f.begin(), f.end(), [](const sbpolicy::Finding &a, const sbpolicy::Finding &b) {
      return a.cvss > b.cvss;
    });
    for(const auto &x : f) {
      text += FromStd(x.id) + "  [" + FromStd(x.component) + "]  " +
	(x.cvss >= 0 ? wxString::Format("CVSS %.1f ", x.cvss) : wxString()) +
	FromStd(x.severity) + " (" + FromStd(x.source) + ")\n    " + FromStd(x.summary) + "\n\n";
    }
    if(f.empty()) text = "No known vulnerabilities were found for these versions.\n\n";
    for(const auto &e : r->errors) text += "Lookup problem: " + FromStd(e) + "\n";
  }
  else text = "No check has run yet.";
  text += "\nNotes:\n"
    "- Linux packages are looked up by their exact distribution package version on OSV.dev, "
    "which knows the fixes the distribution backported.\n"
    "- Components looked up in the NVD by upstream version can list CVEs that a vendor "
    "has already fixed without changing the version.\n"
    "- The online check sends only component names and versions, never your sites.\n";
  wxTextCtrl *t = new wxTextCtrl(&dlg, wxID_ANY, text, wxDefaultPosition, wxDefaultSize,
				 wxTE_MULTILINE | wxTE_READONLY);
  s->Add(t, 1, wxEXPAND | wxALL, 8);
  s->Add(dlg.CreateButtonSizer(wxCLOSE), 0, wxEXPAND | wxALL, 8);
  dlg.SetSizer(s);
  dlg.SetEscapeId(wxID_CLOSE);
  dlg.ShowModal();
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
