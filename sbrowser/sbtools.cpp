// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: sbtools.cpp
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

fcrypt, fdecrypt and epdb_auth_tool, run as separate programs. See
sbtools.h.
*/
// ----------------------------------------------------------- //

#include "sbtools.h"
#include "sbenv.h"

#include <wx/file.h>
#include <wx/filename.h>
#include <wx/dir.h>
#include <wx/textdlg.h>
#include <wx/utils.h>

#include <chrono>
#include <cstring>
#include <filesystem>
#include <map>
#include <random>

#if defined(__WINDOWS__)
#include <windows.h>
#include <shlobj.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif

namespace fs = std::filesystem;

namespace sbtools {

void RemoveIfExists(const wxString &file)
{
  std::error_code ec;
  fs::remove(ToStd(file), ec);
}

static const size_t kMaxOutput = 16u * 1024 * 1024;

void Wipe(std::string &s)
{
  volatile char *p = s.empty() ? nullptr : &s[0];
  for(size_t i = 0; i < s.size(); i++) p[i] = 0;
  s.clear();
  s.shrink_to_fit();
}

#if !defined(__WINDOWS__)
// ------------------------------------------------------------------
// POSIX
// ------------------------------------------------------------------
bool RunTool(const wxString &exe, const std::vector<wxString> &args,
	     const std::string &stdin_data, ProcResult &r,
	     const wxString &stdout_file, int timeout_sec, const std::string *fd3_data)
{
  r = ProcResult();
  int fd3_pipe[2] = { -1, -1 };
  // Written in one go after the start: it must fit in the pipe
  if(fd3_data && fd3_data->size() > 16384) return false;
  int in_pipe[2], out_pipe[2], err_pipe[2];
  if(pipe2(in_pipe, O_CLOEXEC) != 0) return false;
  if(pipe2(err_pipe, O_CLOEXEC) != 0) {
    close(in_pipe[0]); close(in_pipe[1]);
    return false;
  }
  int out_fd = -1;
  if(!stdout_file.IsEmpty()) {
    out_fd = open(stdout_file.fn_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC | O_NOFOLLOW, 0600);
    out_pipe[0] = out_pipe[1] = -1;
    if(out_fd < 0) {
      close(in_pipe[0]); close(in_pipe[1]); close(err_pipe[0]); close(err_pipe[1]);
      r.err = "cannot create " + ToStd(stdout_file);
      return false;
    }
  }
  else if(pipe2(out_pipe, O_CLOEXEC) != 0) {
    close(in_pipe[0]); close(in_pipe[1]); close(err_pipe[0]); close(err_pipe[1]);
    return false;
  }

  if(fd3_data && pipe2(fd3_pipe, O_CLOEXEC) != 0) {
    close(in_pipe[0]); close(in_pipe[1]); close(err_pipe[0]); close(err_pipe[1]);
    if(out_fd >= 0) close(out_fd);
    else { close(out_pipe[0]); close(out_pipe[1]); }
    return false;
  }

  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_adddup2(&fa, in_pipe[0], 0);
  posix_spawn_file_actions_adddup2(&fa, out_fd >= 0 ? out_fd : out_pipe[1], 1);
  posix_spawn_file_actions_adddup2(&fa, err_pipe[1], 2);
  if(fd3_pipe[0] >= 0) posix_spawn_file_actions_adddup2(&fa, fd3_pipe[0], 3);

  std::string path = ToStd(exe);
  std::vector<std::string> argv_s;
  argv_s.push_back(path);
  for(const auto &a : args) argv_s.push_back(ToStd(a));
  std::vector<char *> argv;
  for(auto &a : argv_s) argv.push_back(&a[0]);
  argv.push_back(nullptr);

  std::vector<char *> envp;
  for(char **e = environ; e && *e; e++) {
    std::string name(*e);
    size_t eq = name.find('=');
    if(eq != std::string::npos) name.resize(eq);
    if(!sbenv::IsBlockedEnv(name.c_str())) envp.push_back(*e);
  }
  envp.push_back(nullptr);

  pid_t pid = 0;
  int rc = posix_spawn(&pid, path.c_str(), &fa, nullptr, argv.data(), envp.data());
  posix_spawn_file_actions_destroy(&fa);
  close(in_pipe[0]);
  close(err_pipe[1]);
  if(out_fd >= 0) close(out_fd);
  else close(out_pipe[1]);
  if(fd3_pipe[0] >= 0) {
    close(fd3_pipe[0]);
    if(rc == 0 && !fd3_data->empty()) {
      ssize_t w = write(fd3_pipe[1], fd3_data->data(), fd3_data->size());
      (void)w;
    }
    close(fd3_pipe[1]);
  }
  if(rc != 0) {
    close(in_pipe[1]); close(err_pipe[0]);
    if(out_pipe[0] >= 0) close(out_pipe[0]);
    r.err = std::string("cannot start ") + path + ": " + strerror(rc);
    return false;
  }
  r.started = true;

  // Feed stdin and drain stdout and stderr together, so neither side
  // blocks on a full pipe
  size_t written = 0;
  int in_fd = in_pipe[1];
  if(stdin_data.empty()) { close(in_fd); in_fd = -1; }
  else fcntl(in_fd, F_SETFL, O_NONBLOCK);
  int rd_out = out_pipe[0] >= 0 && out_fd < 0 ? out_pipe[0] : -1;
  int rd_err = err_pipe[0];
  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout_sec);
  char buf[16384];
  bool timed_out = false;
  while(in_fd >= 0 || rd_out >= 0 || rd_err >= 0) {
    struct pollfd fds[3];
    int n = 0;
    if(in_fd >= 0) { fds[n].fd = in_fd; fds[n].events = POLLOUT; n++; }
    if(rd_out >= 0) { fds[n].fd = rd_out; fds[n].events = POLLIN; n++; }
    if(rd_err >= 0) { fds[n].fd = rd_err; fds[n].events = POLLIN; n++; }
    auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
      deadline - std::chrono::steady_clock::now()).count();
    if(left <= 0) { timed_out = true; break; }
    int pr = poll(fds, (nfds_t)n, (int)std::min<long long>(left, 1000));
    if(pr < 0 && errno != EINTR) break;
    for(int i = 0; i < n; i++) {
      if(!fds[i].revents) continue;
      if(fds[i].fd == in_fd) {
	ssize_t w = write(in_fd, stdin_data.data() + written, stdin_data.size() - written);
	if(w > 0) written += (size_t)w;
	if(w < 0 && errno != EAGAIN && errno != EINTR) written = stdin_data.size();
	if(written >= stdin_data.size()) { close(in_fd); in_fd = -1; }
      }
      else {
	ssize_t got = read(fds[i].fd, buf, sizeof(buf));
	if(got <= 0) {
	  if(got < 0 && (errno == EINTR || errno == EAGAIN)) continue;
	  close(fds[i].fd);
	  if(fds[i].fd == rd_out) rd_out = -1; else rd_err = -1;
	  continue;
	}
	std::string &dst = fds[i].fd == rd_out ? r.out : r.err;
	if(dst.size() + (size_t)got <= kMaxOutput) dst.append(buf, (size_t)got);
      }
    }
  }
  if(in_fd >= 0) close(in_fd);
  if(rd_out >= 0) close(rd_out);
  if(rd_err >= 0) close(rd_err);
  if(timed_out) kill(pid, SIGKILL);
  int status = 0;
  while(waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
  if(timed_out) {
    r.err += "\n(stopped after " + std::to_string(timeout_sec) + " seconds)";
    r.exit_code = -1;
    return false;
  }
  r.exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
  return true;
}

#else
// ------------------------------------------------------------------
// Windows
// ------------------------------------------------------------------
static std::wstring quote_arg(const std::wstring &a)
// Quoting that the Microsoft C runtime reads back as the same argument
{
  if(!a.empty() && a.find_first_of(L" \t\"") == std::wstring::npos) return a;
  std::wstring q = L"\"";
  size_t slashes = 0;
  for(wchar_t c : a) {
    if(c == L'\\') { slashes++; continue; }
    if(c == L'"') q.append(slashes * 2 + 1, L'\\');
    else q.append(slashes, L'\\');
    slashes = 0;
    q += c;
  }
  q.append(slashes * 2, L'\\');
  q += L'"';
  return q;
}

static void read_all(HANDLE h, std::string *dst)
{
  char buf[16384];
  DWORD got = 0;
  while(ReadFile(h, buf, sizeof(buf), &got, nullptr) && got > 0) {
    if(dst && dst->size() + got <= kMaxOutput) dst->append(buf, got);
  }
}

bool RunTool(const wxString &exe, const std::vector<wxString> &args,
	     const std::string &stdin_data, ProcResult &r,
	     const wxString &stdout_file, int timeout_sec, const std::string *fd3_data)
// fd3_data is not used on Windows: the caller uses a file instead
{
  if(fd3_data) return false;
  r = ProcResult();
  SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
  HANDLE in_rd = nullptr, in_wr = nullptr, out_rd = nullptr, out_wr = nullptr;
  HANDLE err_rd = nullptr, err_wr = nullptr;
  if(!CreatePipe(&in_rd, &in_wr, &sa, 0)) return false;
  SetHandleInformation(in_wr, HANDLE_FLAG_INHERIT, 0);
  if(!CreatePipe(&err_rd, &err_wr, &sa, 0)) return false;
  SetHandleInformation(err_rd, HANDLE_FLAG_INHERIT, 0);
  if(!stdout_file.IsEmpty()) {
    out_wr = CreateFileW(stdout_file.wc_str(), GENERIC_WRITE, 0, &sa, CREATE_ALWAYS,
			 FILE_ATTRIBUTE_NORMAL | FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if(out_wr == INVALID_HANDLE_VALUE) return false;
  }
  else {
    if(!CreatePipe(&out_rd, &out_wr, &sa, 0)) return false;
    SetHandleInformation(out_rd, HANDLE_FLAG_INHERIT, 0);
  }

  std::wstring cmd = quote_arg(exe.ToStdWstring());
  for(const auto &a : args) cmd += L" " + quote_arg(a.ToStdWstring());

  // Inherit only the three standard handles
  SIZE_T attr_size = 0;
  InitializeProcThreadAttributeList(nullptr, 1, 0, &attr_size);
  std::vector<char> attr_buf(attr_size);
  auto attrs = (LPPROC_THREAD_ATTRIBUTE_LIST)attr_buf.data();
  InitializeProcThreadAttributeList(attrs, 1, 0, &attr_size);
  HANDLE inherit[3] = { in_rd, out_wr, err_wr };
  UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit,
			    sizeof(inherit), nullptr, nullptr);

  STARTUPINFOEXW si;
  ZeroMemory(&si, sizeof(si));
  si.StartupInfo.cb = sizeof(si);
  si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  si.StartupInfo.hStdInput = in_rd;
  si.StartupInfo.hStdOutput = out_wr;
  si.StartupInfo.hStdError = err_wr;
  si.lpAttributeList = attrs;
  PROCESS_INFORMATION pi;
  ZeroMemory(&pi, sizeof(pi));
  BOOL ok = CreateProcessW(exe.wc_str(), &cmd[0], nullptr, nullptr, TRUE,
			   CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT,
			   nullptr, nullptr, &si.StartupInfo, &pi);
  DeleteProcThreadAttributeList(attrs);
  CloseHandle(in_rd);
  CloseHandle(out_wr);
  CloseHandle(err_wr);
  if(!ok) {
    CloseHandle(in_wr); CloseHandle(err_rd);
    if(out_rd) CloseHandle(out_rd);
    r.err = "cannot start " + ToStd(exe);
    return false;
  }
  r.started = true;
  CloseHandle(pi.hThread);
  std::thread t_out([&]() { if(out_rd) read_all(out_rd, &r.out); });
  std::thread t_err([&]() { read_all(err_rd, &r.err); });
  DWORD w = 0;
  if(!stdin_data.empty()) WriteFile(in_wr, stdin_data.data(), (DWORD)stdin_data.size(), &w, nullptr);
  CloseHandle(in_wr);
  bool timed_out = WaitForSingleObject(pi.hProcess, (DWORD)timeout_sec * 1000) == WAIT_TIMEOUT;
  if(timed_out) TerminateProcess(pi.hProcess, 1);
  t_out.join();
  t_err.join();
  if(out_rd) CloseHandle(out_rd);
  CloseHandle(err_rd);
  DWORD code = 1;
  GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hProcess);
  if(timed_out) {
    r.err += "\n(stopped after " + std::to_string(timeout_sec) + " seconds)";
    return false;
  }
  r.exit_code = (int)code;
  return true;
}
#endif

// ------------------------------------------------------------------
// Finding the tools
// ------------------------------------------------------------------
// 12/01/2026: fcrypt, fdecrypt and epdb_auth_tool get passwords, so
// only the installed programs are used: /usr/bin on Linux, the DataReel
// folders under Program Files on Windows. There is no setting for them
// and no other folder is looked at.
#if defined(__WINDOWS__)
static wxString program_files()
// From the system, not the ProgramFiles variable a user can set
{
  wxString pf = "C:\\Program Files";
  PWSTR known = nullptr;
  if(SHGetKnownFolderPath(FOLDERID_ProgramFiles, 0, nullptr, &known) == S_OK) pf = known;
  if(known) CoTaskMemFree(known);
  return pf;
}
#endif

wxString ToolPath(const wxString &name)
{
#if defined(__WINDOWS__)
  wxString epdb = program_files() + "\\DataReel\\Encrypted Password Database\\" + name + ".exe";
  if(name.StartsWith("epdb") || name == "encrypted_password_database") return epdb;
  // fcrypt's own folder, then the copy that comes with EPDB
  wxString own = program_files() + "\\DataReel\\fcrypt\\" + name + ".exe";
  if(!wxFileName::FileExists(own) && wxFileName::FileExists(epdb)) return epdb;
  return own;
#else
  return "/usr/bin/" + name;
#endif
}

#if !defined(__WINDOWS__)
static bool root_owned(const std::string &path)
{
  struct stat st;
  if(stat(path.c_str(), &st) != 0) return false;
  return st.st_uid == 0 && !(st.st_mode & (S_IWGRP | S_IWOTH));
}

// The file (after any symbolic link) and every folder above it owned
// by root and writable only by root, so no user account can put
// another program in its place
static bool installed_tool(const wxString &path)
{
  std::error_code ec;
  fs::path real = fs::canonical(fs::path(path.ToStdString()), ec);
  if(ec) return false;
  struct stat st;
  if(stat(real.c_str(), &st) != 0 || !S_ISREG(st.st_mode) || !(st.st_mode & S_IXUSR)) {
    return false;
  }
  for(fs::path p = real; !p.empty(); p = p.parent_path()) {
    if(!root_owned(p.string())) return false;
    if(p == p.root_path()) break;
  }
  return true;
}
#endif

wxString FindTool(const wxString &name)
{
  wxString p = ToolPath(name);
#if defined(__WINDOWS__)
  return wxFileName::FileExists(p) ? p : wxString();
#else
  return installed_tool(p) ? p : wxString();
#endif
}

wxString ToolMissing(const wxString &name)
{
#if defined(__WINDOWS__)
  return ToolPath(name) + " was not found.";
#else
  return ToolPath(name) + " was not found, or is not the installed program (owned by root "
    "and writable only by root).";
#endif
}

// ------------------------------------------------------------------
// RAM profile folders
// ------------------------------------------------------------------
static wxString random_name()
{
  std::random_device rd;
  static const char hex[] = "0123456789abcdef";
  wxString s;
  for(int i = 0; i < 16; i++) s += hex[rd() & 15];
  return s;
}

wxString NewRamProfileDir(const wxString &id, wxString &err)
{
  std::error_code ec;
  fs::create_directories(ToStd(g_paths.ramDir), ec);
#if !defined(__WINDOWS__)
  chmod(g_paths.ramDir.fn_str(), 0700);
#endif
  wxString dir = g_paths.ramDir + wxFILE_SEP_PATH + id + "." + random_name();
#if !defined(__WINDOWS__)
  if(mkdir(dir.fn_str(), 0700) != 0) {
    err = "Cannot create " + dir + ": " + wxString(strerror(errno));
    return wxString();
  }
#else
  if(!wxFileName::Mkdir(dir, wxS_DIR_DEFAULT)) {
    err = "Cannot create " + dir;
    return wxString();
  }
#endif
  return dir;
}

int CleanStaleRamProfiles()
// Each site process writes its process id to <dir>.pid. A folder
// whose process is gone was left by a crash: wipe it.
{
  int removed = 0;
  std::error_code ec;
  fs::path base(ToStd(g_paths.ramDir));
  if(!fs::is_directory(base, ec)) return 0;
  std::vector<fs::path> dirs;
  for(const auto &e : fs::directory_iterator(base, ec)) {
    if(e.is_directory(ec) && !e.is_symlink(ec)) dirs.push_back(e.path());
  }
  for(const auto &d : dirs) {
    fs::path pidfile = d.string() + ".pid";
    long pid = 0;
    {
      FILE *f = fopen(pidfile.string().c_str(), "r");
      if(f) {
	if(fscanf(f, "%ld", &pid) != 1) pid = 0;
	fclose(f);
      }
    }
    if(pid > 0 && wxProcess::Exists((int)pid)) continue;
    // A folder made in the last minute may belong to a site still starting
    auto age = fs::file_time_type::clock::now() - fs::last_write_time(d, ec);
    if(!ec && age < std::chrono::minutes(1)) continue;
    sbpolicy::WipeFolder(d.string());
    fs::remove(pidfile, ec);
    removed++;
  }
  return removed;
}

// ------------------------------------------------------------------
// Encrypted profiles
// ------------------------------------------------------------------
wxString EncryptedProfileFile(const wxString &id)
{
  return g_paths.profilesDir + wxFILE_SEP_PATH + id + ".profile.enc";
}

static void zero_remove(const wxString &file)
// Overwrites a plain profile pack with zeros before removing it
{
  std::error_code ec;
  auto size = fs::file_size(ToStd(file), ec);
  FILE *f = fopen(ToStd(file).c_str(), "r+b");
  if(f) {
    std::vector<char> zeros(65536, 0);
    for(uintmax_t left = ec ? 0 : size; left > 0;) {
      size_t n = (size_t)std::min<uintmax_t>(left, zeros.size());
      fwrite(zeros.data(), 1, n, f);
      left -= n;
    }
    fflush(f);
    fclose(f);
  }
  fs::remove(ToStd(file), ec);
}

static wxString tool_error(const wxString &tool, const ProcResult &r)
{
  wxString msg = tool + " failed";
  if(r.started) msg += wxString::Format(" (exit code %d)", r.exit_code);
  wxString text = FromStd(r.err).Trim().Trim(false);
  if(!text.IsEmpty()) msg += ":\n" + text.Left(800);
  if(r.exit_code == 2) msg += "\n\nThe password did not open the saved profile.";
  return msg;
}

bool OpenEncryptedProfile(const wxString &id, const wxString &dir,
			  const std::string &password, wxString &err)
{
  wxString enc = EncryptedProfileFile(id);
  if(!wxFileName::FileExists(enc)) return true; // First use: start empty
  wxString fdecrypt = FindTool("fdecrypt");
  if(fdecrypt.IsEmpty()) {
    err = ToolMissing("fdecrypt") + " Install fcrypt (or the Encrypted Password "
      "Database, which includes it).";
    return false;
  }
  // The pack goes to the RAM folder's parent, never to the disk
  wxString pack = dir + ".pack";
  ProcResult r;
  std::string input = password + "\n";
  bool ok = RunTool(fdecrypt, { "--password-fd=0", "--non-interactive", "--stdout", enc },
		    input, r, pack);
  Wipe(input);
  if(!ok || r.exit_code != 0) {
    zero_remove(pack);
    err = tool_error("fdecrypt", r);
    return false;
  }
  std::string uerr;
  bool unpacked = sbpolicy::UnpackFolder(ToStd(pack), ToStd(dir), uerr);
  zero_remove(pack);
  if(!unpacked) {
    err = "The saved profile could not be unpacked: " + FromStd(uerr);
    return false;
  }
  return true;
}

bool SaveEncryptedProfile(const wxString &id, const wxString &dir,
			  const std::string &password, wxString &err)
{
  wxString fcrypt = FindTool("fcrypt");
  if(fcrypt.IsEmpty()) {
    err = ToolMissing("fcrypt") + " The site data was not saved.";
    return false;
  }
  wxString pack = dir + ".pack";
  std::string perr;
  // The engine's cache is not site data: it is wiped, not kept
  wxString cache = dir + wxFILE_SEP_PATH + "cache";
  if(wxFileName::DirExists(cache)) sbpolicy::WipeFolder(ToStd(cache));
  if(!sbpolicy::PackFolder(ToStd(dir), ToStd(pack), perr)) {
    err = "The site data could not be packed: " + FromStd(perr);
    RemoveIfExists(pack);
    return false;
  }
  std::error_code ec;
  fs::create_directories(ToStd(g_paths.profilesDir), ec);
#if !defined(__WINDOWS__)
  chmod(g_paths.profilesDir.fn_str(), 0700);
#endif
  wxString enc = EncryptedProfileFile(id);
  wxString tmp = enc + ".new";
  RemoveIfExists(tmp);
  ProcResult r;
  std::string input = password + "\n";
  bool ok = RunTool(fcrypt, { "--password-fd=0", "--non-interactive", "-o",
			      "--outfile=" + tmp, pack }, input, r);
  Wipe(input);
  zero_remove(pack);
  if(!ok || r.exit_code != 0 || !wxFileName::FileExists(tmp)) {
    RemoveIfExists(tmp);
    err = tool_error("fcrypt", r);
    return false;
  }
#if !defined(__WINDOWS__)
  chmod(tmp.fn_str(), 0600);
  // 12/04/2026: on the disk before it replaces the saved profile, so a
  // power loss cannot leave an empty or partial profile in its place
  {
    int fd = open(tmp.fn_str(), O_RDONLY | O_CLOEXEC);
    if(fd >= 0) {
      fsync(fd);
      close(fd);
    }
  }
#endif
  // Keep the previous profile until the new one is in place
  wxString bak = enc + ".bak";
  if(wxFileName::FileExists(enc)) {
    RemoveIfExists(bak);
    wxRenameFile(enc, bak, true);
  }
  if(!wxRenameFile(tmp, enc, true)) {
    if(wxFileName::FileExists(bak)) wxRenameFile(bak, enc, true);
    err = "Cannot replace " + enc;
    return false;
  }
  RemoveIfExists(bak);
  return true;
}

// ------------------------------------------------------------------
// Encrypted Password Database
// ------------------------------------------------------------------
bool EpdbGetField(const wxString &database, const wxString &record,
		  const wxString &field, const std::string &epdb_password,
		  std::string &value, wxString &err)
{
  value.clear();
  wxString tool = FindTool("epdb_auth_tool");
  if(tool.IsEmpty()) {
    err = ToolMissing("epdb_auth_tool") + " Install the Encrypted Password Database package.";
    return false;
  }
  ProcResult r;
  std::string input = epdb_password + "\n";
  bool ok = RunTool(tool, { "--password-fd=0", "--non-interactive", "--quiet",
			    "--get-field=" + record + ":" + field, database },
		    input, r, wxString(), 60);
  Wipe(input);
  if(!ok || r.exit_code != 0) {
    Wipe(r.out);
    err = tool_error("epdb_auth_tool", r);
    if(r.exit_code == 2) err = "The password did not open the Encrypted Password Database.";
    if(r.exit_code == 3) err = "Record \"" + record + "\" was not found in the database.";
    return false;
  }
  value.swap(r.out);
  while(!value.empty() && (value.back() == '\n' || value.back() == '\r')) value.pop_back();
  return true;
}

bool AskPassword(wxWindow *parent, const wxString &prompt, const wxString &title,
		 std::string &password, bool confirm)
{
  for(;;) {
    wxPasswordEntryDialog dlg(parent, prompt, title);
    if(dlg.ShowModal() != wxID_OK) return false;
    wxString first = dlg.GetValue();
    if(first.IsEmpty()) continue;
    if(confirm && first.length() < 12) {
      wxMessageBox("Use at least 12 characters.", title, wxOK | wxICON_WARNING, parent);
      continue;
    }
    if(confirm) {
      wxPasswordEntryDialog again(parent, "Type the password again:", title);
      if(again.ShowModal() != wxID_OK) return false;
      if(again.GetValue() != first) {
	wxMessageBox("The passwords are not the same.", title, wxOK | wxICON_WARNING, parent);
	continue;
      }
    }
    password = ToStd(first);
    return true;
  }
}

// ------------------------------------------------------------------
// The browser's password database
// ------------------------------------------------------------------
void VaultEntry::Wipe()
{
  sbtools::Wipe(username);
  sbtools::Wipe(password);
  sbtools::Wipe(data_key);
  found = false;
}

wxString VaultFile()
{
  if(!g_settings.vault_file.empty()) return FromStd(g_settings.vault_file);
  return wxGetHomeDir() + wxFILE_SEP_PATH + ".encrypted_password_database" + wxFILE_SEP_PATH +
    "docs" + wxFILE_SEP_PATH + "sbrowser.ehd";
}

VaultLock::VaultLock(const wxString &ehd, bool exclusive)
{
#if defined(__WINDOWS__)
  // Where EPDB takes its writer lock: byte 0x4000000000000000 of
  // <file>.lock (epdb_journal.cpp)
  HANDLE h = CreateFileW((ehd + ".lock").wc_str(), GENERIC_READ | GENERIC_WRITE,
			 FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
			 OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if(h == INVALID_HANDLE_VALUE) return;
  OVERLAPPED ov;
  memset(&ov, 0, sizeof(ov));
  ov.OffsetHigh = 0x40000000;
  if(!LockFileEx(h, LOCKFILE_FAIL_IMMEDIATELY | (exclusive ? LOCKFILE_EXCLUSIVE_LOCK : 0),
		 0, 1, 0, &ov)) {
    CloseHandle(h);
    return;
  }
  handle = (intptr_t)h;
#else
  // flock() on the data file itself (epdb_journal.cpp)
  int fd = open(ehd.fn_str(), O_RDONLY | O_CLOEXEC);
  if(fd < 0) return;
  if(flock(fd, (exclusive ? LOCK_EX : LOCK_SH) | LOCK_NB) != 0) {
    close(fd);
    return;
  }
  handle = fd;
#endif
  ok = true;
}

VaultLock::~VaultLock()
{
  if(!ok) return;
#if defined(__WINDOWS__)
  CloseHandle((HANDLE)handle);
#else
  close((int)handle);
#endif
}

bool MoveOldVault(wxString &from, wxString &err)
{
  if(!g_settings.vault_file.empty()) return false;
  wxString to = VaultFile();
  wxString old = g_paths.userDir + wxFILE_SEP_PATH + "vault" + wxFILE_SEP_PATH + "sbrowser.ehd";
  from = old;
  wxString to_ix = to.BeforeLast('.') + ".ehx", old_ix = old.BeforeLast('.') + ".ehx";
  if(!wxFileName::FileExists(old) || wxFileName::FileExists(to) || wxFileName::FileExists(to_ix))
    return false;
  // An interrupted save: EPDB finishes it when the database opens
  if(wxFileName::FileExists(old + ".jnl")) return false;
  // A shared lock where the Encrypted Password Database takes its
  // writer lock: no program writes while the files are copied, and a
  // database open for writing is left for the next start
  VaultLock lock(old, false);
  if(!lock.Ok()) return false;
  wxString dir = wxFileName(to).GetPath();
  if(!wxFileName::DirExists(dir) && !wxFileName::Mkdir(dir, 0700, wxPATH_MKDIR_FULL)) {
    err = "cannot make " + dir;
    return false;
  }
  namespace fs = std::filesystem;
  std::error_code ec;
  const std::pair<wxString, wxString> files[] = { { old, to }, { old_ix, to_ix } };
  for(const auto &f : files) {
    if(!wxFileName::FileExists(f.first)) continue;
#if defined(__WINDOWS__)
    fs::path src(f.first.ToStdWstring()), dst((f.second + ".new").ToStdWstring());
#else
    fs::path src(std::string(f.first.fn_str())), dst(std::string((f.second + ".new").fn_str()));
#endif
    fs::remove(dst, ec);
    if(!fs::copy_file(src, dst, ec) || fs::file_size(src, ec) != fs::file_size(dst, ec)) {
      err = "cannot copy " + f.first + " to " + dir;
    }
#if !defined(__WINDOWS__)
    chmod(dst.c_str(), 0600);
#endif
    if(err.IsEmpty()) continue;
    for(const auto &g : files) RemoveIfExists(g.second + ".new");
    return false;
  }
  for(const auto &f : files) {
    if(!wxFileName::FileExists(f.second + ".new")) continue;
    if(!wxRenameFile(f.second + ".new", f.second, false)) {
      err = "cannot rename the copy to " + f.second;
      for(const auto &g : files) RemoveIfExists(g.second + ".new");
      if(f.second == to_ix) RemoveIfExists(to); // Both or neither
      return false;
    }
  }
  return true;
}

bool VaultExists()
{
  return wxFileName::FileExists(VaultFile());
}

// Runs epdb_auth_tool on the database with the master password on
// standard input and, for record changes, the record on descriptor 3
// (a file in the RAM folder on Windows)
static bool run_vault(std::vector<wxString> args, const std::string &master,
		      const std::string *record, ProcResult &r, wxString &err,
		      bool *wrong_password)
{
  if(wrong_password) *wrong_password = false;
  wxString tool = FindTool("epdb_auth_tool");
  if(tool.IsEmpty()) {
    err = ToolMissing("epdb_auth_tool") + " Install the Encrypted Password Database package.";
    return false;
  }
  std::vector<wxString> a = { "--password-fd=0", "--non-interactive", "--quiet" };
#if defined(__WINDOWS__)
  wxString record_file; // Windows: the record goes through a file
#endif
  if(record) {
#if defined(__WINDOWS__)
    wxString dir = NewRamProfileDir("vault", err);
    if(dir.IsEmpty()) return false;
    record_file = dir + wxFILE_SEP_PATH + "record.txt";
    {
      wxFile f;
      if(!f.Create(record_file, true, wxS_IRUSR | wxS_IWUSR) ||
	 !f.Write(record->data(), record->size())) {
	err = "Cannot write the record for epdb_auth_tool.";
	sbpolicy::WipeFolder(ToStd(dir));
	return false;
      }
    }
    a.push_back("--record-file=" + record_file);
#else
    a.push_back("--record-fd=3");
#endif
  }
  for(const auto &x : args) a.push_back(x);
  a.push_back(VaultFile());
  std::string input = master + "\n";
  bool ok = RunTool(tool, a, input, r, wxString(), 120,
#if defined(__WINDOWS__)
		    nullptr
#else
		    record
#endif
		    );
  Wipe(input);
#if defined(__WINDOWS__)
  if(!record_file.IsEmpty()) sbpolicy::WipeFolder(ToStd(wxFileName(record_file).GetPath()));
#endif
  if(ok && r.exit_code == 0) return true;
  if(r.exit_code == 2) {
    if(wrong_password) *wrong_password = true;
    err = "The password did not open the browser's password database.";
  }
  else if(r.exit_code == 4) {
    err = "The password database is open in another program (the Encrypted Password "
      "Database window?). Close it there and try again.";
  }
  else if(r.exit_code == 6) {
    err = "The password database was destroyed by its self-destruct setting. Restore it "
      "from a backup.";
  }
  else err = tool_error("epdb_auth_tool", r);
  return false;
}

bool VaultCreate(const std::string &master, wxString &err)
{
  wxString file = VaultFile();
  wxString dir = wxFileName(file).GetPath();
  if(!wxFileName::DirExists(dir)) wxFileName::Mkdir(dir, 0700, wxPATH_MKDIR_FULL);
#if !defined(__WINDOWS__)
  chmod(dir.fn_str(), 0700);
#endif
  ProcResult r;
  return run_vault({ "--create-db=DataReel Secure Browser",
		     "--column-name=title:Site", "--column-name=username:Username",
		     "--column-name=password:Password",
		     "--column-name=previous-password:Data key",
		     "--column-name=website-link:Start page" }, master, nullptr, r, err, nullptr);
}

bool VaultRead(const std::string &master, const std::string &id, VaultEntry &e,
	       wxString &err, bool *wrong_password)
{
  e.Wipe();
  ProcResult r;
  bool ok = run_vault({ "--show-record=" + FromStd(id), "--json" }, master, nullptr, r, err,
		      wrong_password);
  if(!ok) {
    Wipe(r.out);
    if(r.exit_code == 3) {  // No record for this site yet
      err.clear();
      return true;
    }
    return false;
  }
  std::map<std::string, std::string> m;
  bool parsed = sbpolicy::ParseJsonStrings(r.out, m);
  Wipe(r.out);
  if(!parsed || m["title"] != id) {
    for(auto &kv : m) Wipe(kv.second);
    err = "epdb_auth_tool gave a record the browser cannot read.";
    return false;
  }
  e.found = true;
  e.username.swap(m["username"]);
  e.password.swap(m["password"]);
  e.data_key.swap(m["previous-password"]);
  for(auto &kv : m) Wipe(kv.second);
  return true;
}

bool VaultWrite(const std::string &master, const std::string &id,
		const std::vector<std::pair<std::string, std::string>> &fields, bool add,
		wxString &err, bool *wrong_password)
{
  std::string record;
  if(!sbpolicy::EpdbRecordInput(fields, record)) {
    err = "The user name and password cannot hold control characters.";
    return false;
  }
  ProcResult r;
  bool ok = run_vault({ (add ? "--add-record=" : "--update-record=") + FromStd(id) },
		      master, &record, r, err, wrong_password);
  Wipe(record);
  return ok;
}

bool VaultDelete(const std::string &master, const std::string &id, wxString &err,
		 bool *wrong_password)
{
  ProcResult r;
  if(run_vault({ "--delete-record=" + FromStd(id), "--yes" }, master, nullptr, r, err,
	       wrong_password)) return true;
  if(r.exit_code == 3) {
    err.clear();
    return true;
  }
  return false;
}

bool NewDataKey(std::string &key, wxString &err)
{
  key.clear();
  wxString tool = FindTool("epdb_auth_tool");
  if(tool.IsEmpty()) {
    err = ToolMissing("epdb_auth_tool");
    return false;
  }
  ProcResult r;
  if(!RunTool(tool, { "--generate-password=64" }, std::string(), r, wxString(), 30) ||
     r.exit_code != 0) {
    Wipe(r.out);
    err = tool_error("epdb_auth_tool", r);
    return false;
  }
  key.swap(r.out);
  while(!key.empty() && (key.back() == '\n' || key.back() == '\r')) key.pop_back();
  if(key.size() < 32) {
    Wipe(key);
    err = "epdb_auth_tool did not make a key.";
    return false;
  }
  return true;
}

} // namespace sbtools
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
