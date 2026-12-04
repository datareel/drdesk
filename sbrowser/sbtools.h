// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: sbtools.h
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 11/30/2026
// Date Last Modified: 11/30/2026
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

External DataReel tools: fcrypt and fdecrypt (encrypted profiles) and
epdb_auth_tool (Encrypted Password Database sign-in). They are run as
separate programs, never through a shell, from fixed folders (PATH is
not searched), with every secret written to the tool's standard input
(--password-fd=0) and never placed on a command line, in a file or in
the environment. fcrypt and EPDB are built on DataReel 6.4, which
cannot be linked into a DataReel 7 program, and EPDB is GPL licensed;
running them as programs also lets each one be updated on its own.
*/
// ----------------------------------------------------------- //
#ifndef __SB_TOOLS_HPP__
#define __SB_TOOLS_HPP__

#include "sbapp.h"

namespace sbtools {

struct ProcResult
{
  bool started = false;
  int exit_code = -1;
  std::string out; // Standard output (unless sent to a file)
  std::string err; // Standard error, for messages
};

// Runs exe with args. stdin_data is written to its standard input,
// which is then closed. Standard output goes to stdout_file when
// given (created mode 600), otherwise into r.out (at most 16 MB).
// fd3_data (Linux, at most 16 KB) is given to the tool on file
// descriptor 3, for epdb_auth_tool --record-fd=3 next to a password on
// standard input.
bool RunTool(const wxString &exe, const std::vector<wxString> &args,
	     const std::string &stdin_data, ProcResult &r,
	     const wxString &stdout_file = wxString(), int timeout_sec = 300,
	     const std::string *fd3_data = nullptr);

// The only place fcrypt, fdecrypt and epdb_auth_tool are used from:
// /usr/bin on Linux (the installed packages, owned by root), the
// DataReel folders in Program Files on Windows
wxString ToolPath(const wxString &name);

// ToolPath(name) if the program is there and (Linux) it and its
// folders are owned by root and writable only by root; otherwise empty
wxString FindTool(const wxString &name);

// The error text for a tool FindTool() did not accept
wxString ToolMissing(const wxString &name);

// Removes a file if it is there, without an error message if not
void RemoveIfExists(const wxString &file);

// Overwrites and empties a string that held a secret
void Wipe(std::string &s);

// RAM folder for one site process: <ramDir>/<id>.<random>, mode 700
wxString NewRamProfileDir(const wxString &id, wxString &err);

// Removes RAM profile folders whose site process is gone (left by a
// crash). Returns how many were removed.
int CleanStaleRamProfiles();

// <profilesDir>/<id>.profile.enc
wxString EncryptedProfileFile(const wxString &id);

// fdecrypt the saved profile into dir (empty) and unpack it. A site
// with no saved profile yet starts empty.
bool OpenEncryptedProfile(const wxString &id, const wxString &dir,
			  const std::string &password, wxString &err);

// Pack dir, fcrypt it and replace the saved profile (the old one is
// kept as .bak until the new one is written)
bool SaveEncryptedProfile(const wxString &id, const wxString &dir,
			  const std::string &password, wxString &err);

// epdb_auth_tool --get-field=record:field. epdb_password is the
// database password (sent on standard input).
bool EpdbGetField(const wxString &database, const wxString &record,
		  const wxString &field, const std::string &epdb_password,
		  std::string &value, wxString &err);

// --------------------------------------------------------------
// The browser's password database (12/01/2026): an EPDB database with
// one record per site, titled with the site ID: username, password,
// previous-password (the "Data key" column: the fcrypt key of the
// site's kept data) and website-link (the start page).
// --------------------------------------------------------------
struct VaultEntry {
  bool found = false;
  std::string username, password, data_key;
  void Wipe();
};

// g_settings.vault_file, or sbrowser.ehd in the Encrypted Password
// Database's own documents folder, ~/.encrypted_password_database/docs
// (Windows: %USERPROFILE%\.encrypted_password_database\docs)
// 1.4: the launcher asks an open site to go to one of its links by
// writing the link's number here (in the site's profile folder)
inline wxString GotoFile(const wxString &profile_dir)
{
  return profile_dir + wxFILE_SEP_PATH + "sbrowser-goto";
}

wxString VaultFile();
// A lock on an EPDB database where the Encrypted Password Database
// takes its writer lock. Shared: no program writes it while it is held
// (Ok() is false while one does). Exclusive: no program has it open
// for writing. Released by the destructor.
class VaultLock
{
public:
  VaultLock(const wxString &ehd, bool exclusive);
  ~VaultLock();
  VaultLock(const VaultLock &) = delete;
  VaultLock &operator=(const VaultLock &) = delete;
  bool Ok() const { return ok; }
private:
  bool ok = false;
  intptr_t handle = 0;
};

// 1.4: copies a database from the old place (<userDir>/vault) to the
// new one once, and keeps the old files as a backup. True if it copied;
// err is set if a copy was needed and failed.
bool MoveOldVault(wxString &from, wxString &err);
bool VaultExists();
// Makes the database (its folder mode 700) with the master password
bool VaultCreate(const std::string &master, wxString &err);
// Reads the site's record. A missing record is found = false, not an
// error. *wrong_password is set when the master password is wrong.
bool VaultRead(const std::string &master, const std::string &id, VaultEntry &e,
	       wxString &err, bool *wrong_password = nullptr);
// Adds (add) or updates the site's record with these fields
bool VaultWrite(const std::string &master, const std::string &id,
		const std::vector<std::pair<std::string, std::string>> &fields, bool add,
		wxString &err, bool *wrong_password = nullptr);
// Deletes the site's record; a missing record is not an error
bool VaultDelete(const std::string &master, const std::string &id, wxString &err,
		 bool *wrong_password = nullptr);
// A random 64 character key from epdb_auth_tool --generate-password
bool NewDataKey(std::string &key, wxString &err);

// Asks for a password (masked). False if cancelled.
bool AskPassword(wxWindow *parent, const wxString &prompt, const wxString &title,
		 std::string &password, bool confirm = false);

} // namespace sbtools

#endif // __SB_TOOLS_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
