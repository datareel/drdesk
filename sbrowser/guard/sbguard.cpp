// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: sbguard.cpp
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

sbrowser: the guard program users start. It checks the secure
browser's own files before any of them is loaded, then starts
sbrowser-app with a cleaned environment.

1. Refuses to run if LD_PRELOAD, LD_AUDIT or LD_LIBRARY_PATH is set.
2. Reads sbrowser.manifest from its own directory: one line per file,
   "<sha256 hex>  <file name>", written by the build and by install.
3. Linux: the directory, the manifest and every file listed must not
   be writable by group or others, and must be owned by root or by the
   user running the program. Symbolic links (library SONAMEs) are
   followed only to plain names in the same directory.
4. Hashes every file listed and stops on the first mismatch, missing
   file or extra path component.
5. Removes the variables in sbenv.h from the environment and starts
   sbrowser-app: on Linux with fexecve() on the descriptor that was
   hashed, on Windows with CreateProcess() while it holds every
   checked file open without write or delete sharing, so none of them
   can be replaced until the browser exits.

The guard links only the C and C++ runtimes (statically where the
toolchain allows) and the operating system, so the code it checks
cannot run before the check.

What this does not do: it cannot detect a change made by someone who
can also rewrite the manifest. Install the browser in a directory only
an administrator can write (/opt/sbrowser, C:\Program Files) and sign
the files on Windows. See sbrowser/docs/security.md.
*/
// ----------------------------------------------------------- //

#include "sbenv.h"
#include "sbsha256.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
extern char **environ;
#endif

static const char *kManifestName = "sbrowser.manifest";
static const char *kAppName =
#if defined(_WIN32)
  "sbrowser-app.exe";
#else
  "sbrowser-app";
#endif
static const size_t kMaxManifest = 64 * 1024;

struct ManifestEntry {
  std::string sha256; // lower case hex
  std::string name;   // plain file name
};

static void report(const std::string &msg)
{
#if defined(_WIN32)
  std::string text = "The secure browser will not start:\n\n" + msg;
  MessageBoxA(nullptr, text.c_str(), "DataReel Secure Browser",
	      MB_OK | MB_ICONERROR);
#else
  fprintf(stderr, "sbrowser: will not start: %s\n", msg.c_str());
#endif
}

static bool plain_name(const std::string &s)
// A file name with no directory part: letters, digits and ._+-,
// not starting with a dot, at most 128 characters.
{
  if(s.empty() || s.size() > 128 || s[0] == '.') return false;
  for(char c : s) {
    bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
      (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '+' || c == '-';
    if(!ok) return false;
  }
  return true;
}

static bool parse_manifest(const std::string &text,
			   std::vector<ManifestEntry> &out, std::string &err)
{
  size_t pos = 0;
  int line_no = 0;
  while(pos < text.size()) {
    size_t eol = text.find('\n', pos);
    if(eol == std::string::npos) eol = text.size();
    std::string line = text.substr(pos, eol - pos);
    pos = eol + 1;
    line_no++;
    if(!line.empty() && line.back() == '\r') line.pop_back();
    if(line.empty() || line[0] == '#') continue;
    if(line.size() < 66) {
      err = "manifest line " + std::to_string(line_no) + " is too short";
      return false;
    }
    ManifestEntry e;
    e.sha256 = line.substr(0, 64);
    for(char &c : e.sha256) {
      if(c >= 'A' && c <= 'F') c = (char)(c - 'A' + 'a');
      if(!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
	err = "manifest line " + std::to_string(line_no) + " has a bad hash";
	return false;
      }
    }
    size_t n = 64;
    while(n < line.size() && (line[n] == ' ' || line[n] == '*')) n++;
    e.name = line.substr(n);
    if(n == 64 || !plain_name(e.name)) {
      err = "manifest line " + std::to_string(line_no) +
	" does not name a plain file in the program directory";
      return false;
    }
    for(const auto &prev : out) {
      if(prev.name == e.name) {
	err = "manifest lists " + e.name + " twice";
	return false;
      }
    }
    out.push_back(e);
  }
  bool has_app = false;
  for(const auto &e : out) if(e.name == kAppName) has_app = true;
  if(!has_app) {
    err = std::string("manifest does not list ") + kAppName;
    return false;
  }
  return true;
}

#if !defined(_WIN32)
// ------------------------------------------------------------------
// Linux and other POSIX systems
// ------------------------------------------------------------------

static bool safe_owner_mode(const struct stat &st, const std::string &what,
			    std::string &err)
{
  if(st.st_uid != 0 && st.st_uid != getuid()) {
    err = what + " is owned by another user";
    return false;
  }
  if(st.st_mode & (S_IWGRP | S_IWOTH)) {
    err = what + " can be changed by other users (group or world writable)";
    return false;
  }
  return true;
}

static bool hash_fd(int fd, std::string &hex)
{
  sbsha256::SHA256 sha;
  char buf[65536];
  for(;;) {
    ssize_t n = read(fd, buf, sizeof(buf));
    if(n < 0) {
      if(errno == EINTR) continue;
      return false;
    }
    if(n == 0) break;
    sha.Update(buf, (size_t)n);
  }
  hex = sha.FinalHex();
  return true;
}

// Opens name in dirfd, following symbolic links only to plain names
// in the same directory. Checks each link and the file.
static int open_checked(int dirfd, const std::string &name, std::string &err)
{
  std::string cur = name;
  for(int hops = 0; hops < 8; hops++) {
    struct stat lst;
    if(fstatat(dirfd, cur.c_str(), &lst, AT_SYMLINK_NOFOLLOW) != 0) {
      err = cur + " is missing";
      return -1;
    }
    if(S_ISLNK(lst.st_mode)) {
      char target[256];
      ssize_t n = readlinkat(dirfd, cur.c_str(), target, sizeof(target) - 1);
      if(n <= 0) {
	err = "cannot read link " + cur;
	return -1;
      }
      target[n] = 0;
      if(!plain_name(target)) {
	err = cur + " links outside the program directory";
	return -1;
      }
      if(lst.st_uid != 0 && lst.st_uid != getuid()) {
	err = cur + " is a link owned by another user";
	return -1;
      }
      cur = target;
      continue;
    }
    int fd = openat(dirfd, cur.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if(fd < 0) {
      err = "cannot open " + cur;
      return -1;
    }
    struct stat st;
    if(fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
      close(fd);
      err = cur + " is not a regular file";
      return -1;
    }
    if(!safe_owner_mode(st, cur, err)) {
      close(fd);
      return -1;
    }
    return fd;
  }
  err = name + " has too many links";
  return -1;
}

int main(int argc, char **argv)
{
  (void)argc;
  for(int i = 0; sbenv::kRefuseEnv[i]; i++) {
    if(getenv(sbenv::kRefuseEnv[i])) {
      report(std::string(sbenv::kRefuseEnv[i]) +
	     " is set. It loads other code into programs; unset it and "
	     "start the browser again.");
      return 2;
    }
  }

  char self[4096];
  ssize_t n = readlink("/proc/self/exe", self, sizeof(self) - 1);
  if(n <= 0) {
    report("cannot find the program directory");
    return 2;
  }
  self[n] = 0;
  std::string dir(self);
  size_t slash = dir.rfind('/');
  dir = (slash == 0) ? "/" : dir.substr(0, slash);

  int dirfd = open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if(dirfd < 0) {
    report("cannot open the program directory " + dir);
    return 2;
  }
  std::string err;
  struct stat dst;
  if(fstat(dirfd, &dst) != 0 || !safe_owner_mode(dst, "the program directory " + dir, err)) {
    report(err.empty() ? "cannot check the program directory" : err);
    return 2;
  }

  // Manifest
  int mfd = openat(dirfd, kManifestName, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
  if(mfd < 0) {
    report(std::string(kManifestName) + " is missing from " + dir);
    return 2;
  }
  struct stat mst;
  if(fstat(mfd, &mst) != 0 || !S_ISREG(mst.st_mode) ||
     !safe_owner_mode(mst, kManifestName, err) ||
     (size_t)mst.st_size > kMaxManifest) {
    report(err.empty() ? std::string(kManifestName) + " is not usable" : err);
    return 2;
  }
  std::string text;
  text.resize((size_t)mst.st_size);
  size_t got = 0;
  while(got < text.size()) {
    ssize_t r = read(mfd, &text[got], text.size() - got);
    if(r < 0 && errno == EINTR) continue;
    if(r <= 0) break;
    got += (size_t)r;
  }
  close(mfd);
  if(got != text.size()) {
    report(std::string("cannot read ") + kManifestName);
    return 2;
  }
  std::vector<ManifestEntry> entries;
  if(!parse_manifest(text, entries, err)) {
    report(err);
    return 2;
  }

  // Hash every file. The app's descriptor is kept for fexecve().
  int app_fd = -1;
  for(const auto &e : entries) {
    int fd = open_checked(dirfd, e.name, err);
    if(fd < 0) {
      report(err);
      return 2;
    }
    std::string hex;
    if(!hash_fd(fd, hex)) {
      close(fd);
      report("cannot read " + e.name);
      return 2;
    }
    if(hex != e.sha256) {
      close(fd);
      report(e.name + " does not match " + kManifestName +
	     ". It was changed after the browser was installed.");
      return 2;
    }
    if(e.name == kAppName) app_fd = fd;
    else close(fd);
  }
  close(dirfd);

  // Clean environment
  std::vector<char *> envp;
  for(char **p = environ; p && *p; p++) {
    std::string name(*p);
    size_t eq = name.find('=');
    if(eq != std::string::npos) name.resize(eq);
    if(!sbenv::IsBlockedEnv(name.c_str())) envp.push_back(*p);
  }
  envp.push_back(nullptr);

  std::string app_path = dir + "/" + kAppName;
  std::vector<char *> args;
  args.push_back(const_cast<char *>(app_path.c_str()));
  for(int i = 1; argv[i]; i++) args.push_back(argv[i]);
  args.push_back(nullptr);

  // The descriptor was opened with O_CLOEXEC, which fexecve() of an
  // ELF executable allows.
  fexecve(app_fd, args.data(), envp.data());
  report(std::string("cannot start ") + kAppName + ": " + strerror(errno));
  return 2;
}

#else
// ------------------------------------------------------------------
// Windows
// ------------------------------------------------------------------

static std::wstring widen(const std::string &s)
{
  if(s.empty()) return std::wstring();
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w((size_t)n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
  return w;
}

// Opens a file for reading with no write or delete sharing, refusing
// reparse points (symbolic links and junctions).
static HANDLE open_locked(const std::wstring &path, std::string &err,
			  const std::string &name)
{
  HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
			 OPEN_EXISTING,
			 FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT |
			 FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if(h == INVALID_HANDLE_VALUE) {
    err = "cannot open " + name;
    return h;
  }
  BY_HANDLE_FILE_INFORMATION info;
  if(!GetFileInformationByHandle(h, &info) ||
     (info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY))) {
    CloseHandle(h);
    err = name + " is not a regular file";
    return INVALID_HANDLE_VALUE;
  }
  return h;
}

static bool hash_handle(HANDLE h, std::string &hex)
{
  sbsha256::SHA256 sha;
  char buf[65536];
  for(;;) {
    DWORD n = 0;
    if(!ReadFile(h, buf, sizeof(buf), &n, nullptr)) return false;
    if(n == 0) break;
    sha.Update(buf, n);
  }
  hex = sha.FinalHex();
  return true;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
  // Only System32 for any DLL this program loads on demand
  SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

  wchar_t self[MAX_PATH * 4];
  DWORD n = GetModuleFileNameW(nullptr, self, (DWORD)(sizeof(self) / sizeof(self[0])));
  if(n == 0 || n >= sizeof(self) / sizeof(self[0])) {
    report("cannot find the program directory");
    return 2;
  }
  std::wstring dir(self, n);
  size_t slash = dir.find_last_of(L"\\/");
  dir = dir.substr(0, slash);

  std::string err;
  HANDLE mh = open_locked(dir + L"\\" + widen(kManifestName), err, kManifestName);
  if(mh == INVALID_HANDLE_VALUE) {
    report(err);
    return 2;
  }
  LARGE_INTEGER size;
  if(!GetFileSizeEx(mh, &size) || size.QuadPart > (LONGLONG)kMaxManifest) {
    CloseHandle(mh);
    report(std::string(kManifestName) + " is not usable");
    return 2;
  }
  std::string text((size_t)size.QuadPart, '\0');
  DWORD got = 0;
  if(!text.empty() && (!ReadFile(mh, &text[0], (DWORD)text.size(), &got, nullptr) ||
		       got != text.size())) {
    CloseHandle(mh);
    report(std::string("cannot read ") + kManifestName);
    return 2;
  }
  std::vector<ManifestEntry> entries;
  if(!parse_manifest(text, entries, err)) {
    CloseHandle(mh);
    report(err);
    return 2;
  }

  // Keep every checked file open (no write or delete sharing) until
  // the browser exits
  std::vector<HANDLE> held;
  held.push_back(mh);
  auto release = [&held]() { for(HANDLE h : held) CloseHandle(h); };
  for(const auto &e : entries) {
    HANDLE h = open_locked(dir + L"\\" + widen(e.name), err, e.name);
    if(h == INVALID_HANDLE_VALUE) {
      release();
      report(err);
      return 2;
    }
    held.push_back(h);
    std::string hex;
    if(!hash_handle(h, hex)) {
      release();
      report("cannot read " + e.name);
      return 2;
    }
    if(hex != e.sha256) {
      release();
      report(e.name + " does not match " + kManifestName +
	     ". It was changed after the browser was installed.");
      return 2;
    }
  }

  for(int i = 0; sbenv::kBlockedEnv[i]; i++) {
    SetEnvironmentVariableW(widen(sbenv::kBlockedEnv[i]).c_str(), nullptr);
  }

  // The command line without our own program name
  const wchar_t *cl = GetCommandLineW();
  if(*cl == L'"') {
    cl++;
    while(*cl && *cl != L'"') cl++;
    if(*cl) cl++;
  }
  else {
    while(*cl && *cl != L' ' && *cl != L'\t') cl++;
  }
  std::wstring app = dir + L"\\" + widen(kAppName);
  std::wstring cmd = L"\"" + app + L"\"" + cl;

  STARTUPINFOW si;
  PROCESS_INFORMATION pi;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  ZeroMemory(&pi, sizeof(pi));
  if(!CreateProcessW(app.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0,
		     nullptr, dir.c_str(), &si, &pi)) {
    release();
    report(std::string("cannot start ") + kAppName);
    return 2;
  }
  CloseHandle(pi.hThread);
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 0;
  GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hProcess);
  release();
  return (int)code;
}

#endif
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
