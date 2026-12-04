// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: backup.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/03/2026
// Date Last Modified: 12/03/2026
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

Backup and restore of everything the browser keeps (1.4): the site
files, the settings, the saved site icons, the kept site data and the
password database, packed (sbpolicy::PackFolder) and encrypted with
fcrypt and a backup password into one .sbk file. The same file
restores on Linux and Windows. The engines' own site data (WebKitGTK
and WebView2) cannot be read by the other engine, so a restore on the
other system leaves it out and the sites sign in once again.

Layout inside the pack:
  manifest.txt    format, version, date, system, counts
  settings.cfg
  sites/<id>.site
  icons/<id>.png
  profiles/...    <id>.profile.enc and kept profile folders
  vault/sbrowser.ehd, vault/sbrowser.ehx
*/
// ----------------------------------------------------------- //

#include "sbapp.h"
#include "sbtools.h"

#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/file.h>
#include <wx/datetime.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>

#if !defined(__WINDOWS__)
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;

namespace {

const char *kBackupFormat = "sbrowser-backup 1";

#if defined(__WINDOWS__)
const char *kSystem = "windows";
#else
const char *kSystem = "linux";
#endif

fs::path P(const wxString &s)
{
#if defined(__WINDOWS__)
  return fs::path(s.ToStdWstring());
#else
  return fs::path(std::string(s.fn_str()));
#endif
}

wxString W(const fs::path &p)
{
  return wxString(p.native());
}

void restrict_tree(const fs::path &dir)
// Folders 700 and files 600 (Linux; Windows uses the user folder's ACL)
{
#if !defined(__WINDOWS__)
  std::error_code ec;
  chmod(dir.c_str(), 0700);
  for(auto it = fs::recursive_directory_iterator(dir, ec);
      !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
    if(it->is_symlink(ec)) continue;
    chmod(it->path().c_str(), it->is_directory(ec) ? 0700 : 0600);
  }
#else
  (void)dir;
#endif
}

bool copy_tree(const fs::path &from, const fs::path &to, std::string &err)
// Regular files and folders; symbolic links are left out
{
  std::error_code ec;
  if(!fs::exists(from, ec)) return true;
  fs::create_directories(to, ec);
  for(auto it = fs::recursive_directory_iterator(from, ec);
      !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
    if(it->is_symlink(ec)) {
      if(it->is_directory(ec)) it.disable_recursion_pending();
      continue;
    }
    fs::path rel = fs::relative(it->path(), from, ec);
    if(ec) break;
    if(it->is_directory(ec)) fs::create_directories(to / rel, ec);
    else if(it->is_regular_file(ec)) {
      fs::copy_file(it->path(), to / rel, fs::copy_options::overwrite_existing, ec);
    }
    if(ec) {
      err = "cannot copy " + it->path().string() + ": " + ec.message();
      return false;
    }
  }
  if(ec) {
    err = "cannot read " + from.string() + ": " + ec.message();
    return false;
  }
  return true;
}

bool copy_file(const fs::path &from, const fs::path &to, std::string &err)
{
  std::error_code ec;
  fs::create_directories(to.parent_path(), ec);
  if(!fs::copy_file(from, to, fs::copy_options::overwrite_existing, ec) ||
     fs::file_size(from, ec) != fs::file_size(to, ec)) {
    err = "cannot copy " + from.string() + (ec ? ": " + ec.message() : std::string());
    return false;
  }
  return true;
}

int count_files(const fs::path &dir, const std::string &ext)
{
  int n = 0;
  std::error_code ec;
  for(auto it = fs::directory_iterator(dir, ec); !ec && it != fs::directory_iterator();
      it.increment(ec)) {
    if(it->is_regular_file(ec) && it->path().extension() == ext) n++;
  }
  return n;
}

std::map<std::string, std::string> read_manifest(const fs::path &file)
{
  std::map<std::string, std::string> m;
  std::ifstream in(file);
  std::string line;
  int lines = 0;
  while(std::getline(in, line) && lines++ < 100) {
    size_t eq = line.find('=');
    if(eq == std::string::npos) continue;
    auto trim = [](std::string s) {
      while(!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.pop_back();
      size_t b = s.find_first_not_of(' ');
      return b == std::string::npos ? std::string() : s.substr(b);
    };
    m[trim(line.substr(0, eq))] = trim(line.substr(eq + 1)).substr(0, 200);
  }
  return m;
}

bool same_files(const wxString &a, const wxString &b)
{
  std::ifstream fa(P(a), std::ios::binary), fb(P(b), std::ios::binary);
  if(!fa || !fb) return false;
  std::vector<char> ba(65536), bb(65536);
  for(;;) {
    fa.read(ba.data(), ba.size());
    fb.read(bb.data(), bb.size());
    if(fa.gcount() != fb.gcount()) return false;
    if(fa.gcount() == 0) return true;
    if(memcmp(ba.data(), bb.data(), (size_t)fa.gcount()) != 0) return false;
  }
}

// Removes a RAM folder or pack file when the function returns
struct RamCleanup
{
  std::vector<wxString> dirs, files;
  ~RamCleanup()
  {
    for(const auto &d : dirs) sbpolicy::WipeFolder(ToStd(d));
    for(const auto &f : files) {
      std::error_code ec;
      if(fs::exists(P(f), ec)) {
	// Overwrite before removing: the pack holds the site list
	auto size = fs::file_size(P(f), ec);
	std::fstream z(P(f), std::ios::in | std::ios::out | std::ios::binary);
	std::vector<char> zeros(65536, 0);
	for(uintmax_t left = ec ? 0 : size; z && left > 0;) {
	  size_t n = (size_t)std::min<uintmax_t>(left, zeros.size());
	  z.write(zeros.data(), n);
	  left -= n;
	}
	z.close();
	fs::remove(P(f), ec);
      }
    }
  }
};

wxString vault_index(const wxString &ehd)
{
  return ehd.BeforeLast('.') + ".ehx";
}

} // namespace

bool LauncherFrame::NoSitesOpen(const wxString &title)
{
  if(running.empty()) return true;
  wxMessageBox("Close every open site first, so nothing changes while the files are copied.",
	       title, wxOK | wxICON_INFORMATION, this);
  return false;
}

void LauncherFrame::OnBackup(wxCommandEvent &)
{
  const wxString title = "Back Up Everything";
  if(!NoSitesOpen(title)) return;
  wxString fcrypt = sbtools::FindTool("fcrypt"), fdecrypt = sbtools::FindTool("fdecrypt");
  if(fcrypt.IsEmpty() || fdecrypt.IsEmpty()) {
    wxMessageBox(sbtools::ToolMissing(fcrypt.IsEmpty() ? "fcrypt" : "fdecrypt") +
		 " Install fcrypt (or the Encrypted Password Database, which includes it).",
		 title, wxOK | wxICON_ERROR, this);
    return;
  }
  wxString name = "sbrowser-backup-" + wxDateTime::Now().Format("%Y-%m-%d") + ".sbk";
  wxFileDialog fd(this, "Save the backup", wxGetHomeDir(), name,
		  "Secure Browser backups (*.sbk)|*.sbk", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
  if(fd.ShowModal() != wxID_OK) return;
  wxString out = fd.GetPath();
  if(!out.Lower().EndsWith(".sbk")) out += ".sbk";

  std::string password;
  if(!sbtools::AskPassword(this, "A password for this backup (at least 12 characters).\n"
			   "It is needed to restore it: keep it apart from the backup.\n"
			   "Use another password than the password database's.",
			   title, password, true)) return;

  wxBusyCursor busy;
  RamCleanup clean;
  wxString err;
  wxString stage = sbtools::NewRamProfileDir("backup", err);
  if(stage.IsEmpty()) {
    sbtools::Wipe(password);
    wxMessageBox(err, title, wxOK | wxICON_ERROR, this);
    return;
  }
  clean.dirs.push_back(stage);
  fs::path st = P(stage);
  std::string serr;
  bool ok = true;
  std::error_code ec;

  // Sites, settings, icons, kept site data
  ok = ok && copy_tree(P(g_paths.sitesDir), st / "sites", serr);
  if(ok && fs::exists(P(g_paths.settingsFile), ec)) {
    ok = copy_file(P(g_paths.settingsFile), st / "settings.cfg", serr);
  }
  ok = ok && copy_tree(P(g_paths.userDir) / "icons", st / "icons", serr);
  ok = ok && copy_tree(P(g_paths.profilesDir), st / "profiles", serr);
  // Leftovers of an interrupted save are not site data
  for(auto it = fs::directory_iterator(st / "profiles", ec); ok && !ec &&
	it != fs::directory_iterator(); it.increment(ec)) {
    std::string n = it->path().filename().string();
    if(n.size() > 4 && (n.compare(n.size() - 4, 4, ".new") == 0 ||
			n.compare(n.size() - 4, 4, ".bak") == 0)) fs::remove(it->path(), ec);
  }

  // The password database, under EPDB's shared lock
  wxString ehd = sbtools::VaultFile();
  bool vault = false;
  if(ok && wxFileName::FileExists(ehd)) {
    if(wxFileName::FileExists(ehd + ".jnl")) {
      serr = "the password database has an unfinished save; open it once in EPDB or a site, "
	"then back up again";
      ok = false;
    }
    else {
      sbtools::VaultLock lock(ehd, false);
      if(!lock.Ok()) {
	serr = "the password database is open in another program; close it and back up again";
	ok = false;
      }
      else {
	ok = copy_file(P(ehd), st / "vault" / "sbrowser.ehd", serr) &&
	  copy_file(P(vault_index(ehd)), st / "vault" / "sbrowser.ehx", serr);
	vault = ok;
      }
    }
  }

  if(ok) {
    std::ofstream m(st / "manifest.txt");
    m << "format = " << kBackupFormat << "\n"
      << "version = " << ToStd(config->VersionString) << "\n"
      << "created = " << ToStd(wxDateTime::Now().FormatISOCombined(' ')) << "\n"
      << "system = " << kSystem << "\n"
      << "sites = " << count_files(st / "sites", ".site") << "\n"
      << "password_database = " << (vault ? 1 : 0) << "\n";
    ok = m.good();
    if(!ok) serr = "cannot write the backup's manifest";
  }

  // Pack, encrypt, and decrypt it again to check it
  wxString pack = stage + ".pack", check = stage + ".check";
  clean.files.push_back(pack);
  clean.files.push_back(check);
  if(ok) ok = sbpolicy::PackFolder(ToStd(stage), ToStd(pack), serr);
  wxString tmp = out + ".new";
  sbtools::ProcResult r;
  if(ok) {
    sbtools::RemoveIfExists(tmp);
    std::string input = password + "\n";
    ok = sbtools::RunTool(fcrypt, { "--password-fd=0", "--non-interactive", "-o",
				    "--outfile=" + tmp, pack }, input, r, wxString(), 3600) &&
      r.exit_code == 0 && wxFileName::FileExists(tmp);
    if(ok) {
      ok = sbtools::RunTool(fdecrypt, { "--password-fd=0", "--non-interactive", "--stdout", tmp },
			    input, r, check, 3600) && r.exit_code == 0 && same_files(pack, check);
    }
    sbtools::Wipe(input);
    if(!ok) {
      serr = "fcrypt could not write or check the backup" +
	(r.err.empty() ? std::string() : ": " + r.err.substr(0, 600));
    }
  }
  sbtools::Wipe(password);
#if !defined(__WINDOWS__)
  if(ok) chmod(tmp.fn_str(), 0600);
#endif
  if(ok && !wxRenameFile(tmp, out, true)) {
    serr = "cannot write " + ToStd(out);
    ok = false;
  }
  if(!ok) {
    sbtools::RemoveIfExists(tmp);
    sbpolicy::Audit("", "backup failed: " + serr);
    wxMessageBox("The backup was not made: " + FromStd(serr) + ".", title,
		 wxOK | wxICON_ERROR, this);
    return;
  }
  sbpolicy::Audit("", "backup written: " + ToStd(out));
  wxMessageBox("The backup was written and checked:\n\n" + out +
	       "\n\nIt holds your sites, folders, links, settings, site icons, kept site data" +
	       wxString(vault ? " and the password database" : "") +
	       ". Restore it with Security > Restore from Backup, on this or another Linux or "
	       "Windows computer.", title, wxOK | wxICON_INFORMATION, this);
}

void LauncherFrame::OnRestore(wxCommandEvent &)
{
  const wxString title = "Restore from Backup";
  if(SitesLocked()) {
    wxMessageBox("Your administrator manages the sites on this computer.", title,
		 wxOK | wxICON_INFORMATION, this);
    return;
  }
  if(!NoSitesOpen(title)) return;
  wxString fdecrypt = sbtools::FindTool("fdecrypt");
  if(fdecrypt.IsEmpty()) {
    wxMessageBox(sbtools::ToolMissing("fdecrypt") + " Install fcrypt (or the Encrypted "
		 "Password Database, which includes it).", title, wxOK | wxICON_ERROR, this);
    return;
  }
  wxFileDialog fd(this, "Choose a backup", wxGetHomeDir(), "",
		  "Secure Browser backups (*.sbk)|*.sbk|All files|*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
  if(fd.ShowModal() != wxID_OK) return;
  wxString in = fd.GetPath();
  std::string password;
  if(!sbtools::AskPassword(this, "The backup's password:", title, password)) return;

  RamCleanup clean;
  wxString err;
  wxString stage = sbtools::NewRamProfileDir("restore", err);
  if(stage.IsEmpty()) {
    sbtools::Wipe(password);
    wxMessageBox(err, title, wxOK | wxICON_ERROR, this);
    return;
  }
  clean.dirs.push_back(stage);
  wxString pack = stage + ".pack";
  clean.files.push_back(pack);
  sbtools::ProcResult r;
  bool ok;
  {
    wxBusyCursor busy;
    std::string input = password + "\n";
    ok = sbtools::RunTool(fdecrypt, { "--password-fd=0", "--non-interactive", "--stdout", in },
			  input, r, pack, 3600) && r.exit_code == 0;
    sbtools::Wipe(input);
  }
  sbtools::Wipe(password);
  if(!ok) {
    wxMessageBox(r.exit_code == 2 ? wxString("The password did not open the backup.") :
		 "The backup could not be read" +
		 (r.err.empty() ? wxString(".") : ":\n" + FromStd(r.err.substr(0, 600))),
		 title, wxOK | wxICON_ERROR, this);
    return;
  }
  std::string serr;
  if(!sbpolicy::UnpackFolder(ToStd(pack), ToStd(stage), serr)) {
    wxMessageBox("The backup could not be unpacked: " + FromStd(serr), title,
		 wxOK | wxICON_ERROR, this);
    return;
  }
  fs::path st = P(stage);
  auto m = read_manifest(st / "manifest.txt");
  if(m["format"] != kBackupFormat) {
    wxMessageBox("This is not a Secure Browser backup, or it was made by a newer version.",
		 title, wxOK | wxICON_ERROR, this);
    return;
  }
  // Every site file must load before anything is replaced
  std::vector<std::string> errors;
  auto sites = sbpolicy::LoadSites((st / "sites").string(), errors);
  bool other_system = m["system"] != kSystem;
  bool vault = wxFileName::FileExists(W(st / "vault" / "sbrowser.ehd")) &&
    wxFileName::FileExists(W(st / "vault" / "sbrowser.ehx"));

  wxString aside = g_paths.userDir + wxFILE_SEP_PATH + "before-restore-" +
    wxDateTime::Now().Format("%Y%m%d-%H%M%S");
  wxString msg = "Backup made " + FromStd(m["created"]) + " on " + FromStd(m["system"]) +
    " by version " + FromStd(m["version"]) + wxString::Format(": %d site(s)", (int)sites.size()) +
    (vault ? ", the password database" : "") + ".\n\n"
    "Restore it? Your sites, settings, site icons, kept site data and password database on "
    "this computer are replaced. They are moved, not deleted, to:\n\n" + aside +
    (vault && wxFileName::FileExists(sbtools::VaultFile()) ?
     "\n\nThe password database's old files go there too." : wxString());
  if(other_system) {
    msg += "\n\nThe backup was made on " + FromStd(m["system"]) + ". The web engine's site "
      "data (cookies, \"remember this device\") cannot be used here, so it is left out and "
      "each site signs in again; the password database still fills in the sign-in.";
  }
  if(!errors.empty()) {
    msg += wxString::Format("\n\n%d site file(s) in the backup cannot be used here and are "
			    "left out.", (int)errors.size());
  }
  if(wxMessageBox(msg, title, wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;

  wxBusyCursor busy;
  ForgetMaster();
  std::error_code ec;
  fs::path a = P(aside);
  fs::create_directories(a, ec);
  wxString ehd = sbtools::VaultFile();
  bool had_vault = wxFileName::FileExists(ehd);
  // The current password database must not be open anywhere
  std::unique_ptr<sbtools::VaultLock> lock;
  if(had_vault) {
    lock.reset(new sbtools::VaultLock(ehd, true));
    if(!lock->Ok() || wxFileName::FileExists(ehd + ".jnl")) {
      wxMessageBox("The password database is open in another program (or has an unfinished "
		   "save). Close it and restore again. Nothing was changed.", title,
		   wxOK | wxICON_ERROR, this);
      fs::remove(a, ec);
      return;
    }
  }

  // Move the current files aside
  auto move = [&](const fs::path &from, const fs::path &to) {
    std::error_code e;
    if(!fs::exists(from, e)) return true;
    fs::create_directories(to.parent_path(), e);
    fs::rename(from, to, e);
    if(e) {
      // Another drive: copy, then remove
      std::string ce;
      if(fs::is_directory(from, e) ? !copy_tree(from, to, ce) : !copy_file(from, to, ce))
	return false;
      fs::remove_all(from, e);
    }
    return true;
  };
  bool moved = true;
  for(auto it = fs::directory_iterator(P(g_paths.sitesDir), ec);
      !ec && it != fs::directory_iterator(); it.increment(ec)) {
    if(it->path().extension() == ".site") moved = move(it->path(), a / "sites" / it->path().filename()) && moved;
  }
  moved = move(P(g_paths.settingsFile), a / "settings.cfg") && moved;
  moved = move(P(g_paths.userDir) / "icons", a / "icons") && moved;
  moved = move(P(g_paths.profilesDir), a / "profiles") && moved;
  if(had_vault && vault) {
    lock.reset(); // Released before its file moves (Windows)
    moved = move(P(ehd), a / "vault" / "sbrowser.ehd") && moved;
    moved = move(P(vault_index(ehd)), a / "vault" / "sbrowser.ehx") && moved;
  }
  restrict_tree(a);

  // Put the backup's files in place
  bool ok2 = moved;
  if(ok2) {
    fs::create_directories(P(g_paths.sitesDir), ec);
    for(const auto &p : sites) {
      ok2 = copy_file(st / "sites" / (p.id + ".site"),
		      P(g_paths.sitesDir) / (p.id + ".site"), serr) && ok2;
    }
    restrict_tree(P(g_paths.sitesDir));
  }
  if(ok2 && fs::exists(st / "settings.cfg", ec)) {
    ok2 = copy_file(st / "settings.cfg", P(g_paths.settingsFile), serr);
    if(ok2) {
      // A password database path from the other computer does not apply
      bool locked;
      sbpolicy::AppSettings user = sbpolicy::LoadSettings(ToStd(g_paths.settingsFile), "", locked);
      if(!user.vault_file.empty() && !wxFileName::FileExists(FromStd(user.vault_file))) {
	user.vault_file.clear();
	sbpolicy::SaveSettings(ToStd(g_paths.settingsFile), user, serr);
      }
    }
  }
  if(ok2) ok2 = copy_tree(st / "icons", P(g_paths.userDir) / "icons", serr);
  if(ok2) {
    fs::create_directories(P(g_paths.profilesDir), ec);
    for(auto it = fs::directory_iterator(st / "profiles", ec);
	ok2 && !ec && it != fs::directory_iterator(); it.increment(ec)) {
      // Engine data from the other system's engine is left out
      if(other_system) continue;
      fs::path to = P(g_paths.profilesDir) / it->path().filename();
      ok2 = it->is_directory(ec) ? copy_tree(it->path(), to, serr) : copy_file(it->path(), to, serr);
    }
  }
  restrict_tree(P(g_paths.userDir));
  // Settings first: the password database's place may come from them
  bool locked;
  g_settings = sbpolicy::LoadSettings(ToStd(g_paths.settingsFile), ToStd(g_paths.policyFile), locked);
  if(ok2 && vault) {
    wxString to = sbtools::VaultFile();
    if(wxFileName::FileExists(to)) {
      // Moved aside above unless the settings point somewhere else
      move(P(to), a / "vault" / "sbrowser.ehd");
      move(P(vault_index(to)), a / "vault" / "sbrowser.ehx");
    }
    wxString dir = wxFileName(to).GetPath();
    if(!wxFileName::DirExists(dir)) wxFileName::Mkdir(dir, 0700, wxPATH_MKDIR_FULL);
    ok2 = copy_file(st / "vault" / "sbrowser.ehd", P(to), serr) &&
      copy_file(st / "vault" / "sbrowser.ehx", P(vault_index(to)), serr);
#if !defined(__WINDOWS__)
    chmod(to.fn_str(), 0600);
    chmod(vault_index(to).fn_str(), 0600);
#endif
  }
  restrict_tree(a);
  ReloadSites();
  if(!ok2) {
    sbpolicy::Audit("", "restore failed: " + serr);
    wxMessageBox("The restore did not finish: " + FromStd(serr.empty() ? "a file could not be "
		 "moved" : serr) + ".\n\nYour previous files are in:\n\n" + aside +
		 "\n\nCopy them back to put things as they were.", title, wxOK | wxICON_ERROR, this);
    return;
  }
  sbpolicy::Audit("", "restored from " + ToStd(in) + " (" + std::to_string(sites.size()) +
		  " sites" + (vault ? ", password database" : "") +
		  (other_system ? ", from " + m["system"] : std::string()) + ")");
  wxString done = wxString::Format("Restored %d site(s)", (int)sites.size()) +
    (vault ? " and the password database" : "") + ".\n\nYour previous files are in:\n\n" + aside;
  if(other_system) done += "\n\nEach site signs in again the first time it opens.";
  bool other_epdb = false;
  for(const auto &p : sites) if(!p.epdb_database.empty() &&
				  !wxFileName::FileExists(FromStd(p.epdb_database))) other_epdb = true;
  if(other_epdb) {
    done += "\n\nSome sites sign in from another EPDB database that is not on this computer: "
      "choose it again in their Sign-in tab.";
  }
  wxMessageBox(done, title, wxOK | wxICON_INFORMATION, this);
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
