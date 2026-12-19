// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: sbpolicy.cpp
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

The DataReel Secure Browser security policy library. See sbpolicy.h.
*/
// ----------------------------------------------------------- //

#include "sbpolicy.h"
#include "sbsha256.h"

#include "gxconfig.h"
#include "gxshttpc.h"
#include "gxsocket.h"
#include "gxssl.h"
#include "gxsurl.h"
#include "logfile.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <sstream>

#if !defined(_WIN32)
#include <signal.h>
#include <sys/stat.h>
#endif

namespace fs = std::filesystem;

namespace sbpolicy {

static const char *kVersion = "1.5.2";

const char *Version() { return kVersion; }

// ------------------------------------------------------------------
// Helpers
// ------------------------------------------------------------------
static std::string lower(std::string s)
{
  for(char &c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

static std::string trim(const std::string &s)
{
  size_t a = 0, b = s.size();
  while(a < b && std::isspace((unsigned char)s[a])) a++;
  while(b > a && std::isspace((unsigned char)s[b - 1])) b--;
  return s.substr(a, b - a);
}

static std::vector<std::string> split_list(const std::string &s)
// Comma, space or new line separated
{
  std::vector<std::string> out;
  std::string cur;
  for(char c : s) {
    if(c == ',' || c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ';') {
      if(!cur.empty()) out.push_back(cur);
      cur.clear();
    }
    else cur += c;
  }
  if(!cur.empty()) out.push_back(cur);
  return out;
}

static std::string join_list(const std::vector<std::string> &v)
{
  std::string s;
  for(size_t i = 0; i < v.size(); i++) {
    if(i) s += ", ";
    s += v[i];
  }
  return s;
}

static bool has_ctl(const std::string &s)
{
  for(unsigned char c : s) if(c < 0x20 || c == 0x7f) return true;
  return false;
}

static bool parse_bool(const gxConfig &cfg, const char *name, bool def)
{
  const char *v = cfg.GetStrValue(name);
  if(!v) return def;
  std::string s = lower(trim(v));
  if(s == "1" || s == "yes" || s == "true" || s == "on") return true;
  if(s == "0" || s == "no" || s == "false" || s == "off") return false;
  return def;
}

static int parse_int(const gxConfig &cfg, const char *name, int def, int lo, int hi)
{
  const char *v = cfg.GetStrValue(name);
  if(!v) return def;
  char *end = nullptr;
  long n = strtol(v, &end, 10);
  if(end == v || n < lo || n > hi) return def;
  return (int)n;
}

static void restrict_permissions(const std::string &path, bool dir)
{
#if !defined(_WIN32)
  chmod(path.c_str(), dir ? 0700 : 0600);
#else
  (void)path; (void)dir; // The user's profile folder ACL applies
#endif
}

static bool write_file_atomic(const std::string &file_name, const std::string &text,
			      std::string &err)
{
  std::string tmp = file_name + ".tmp";
  {
    std::ofstream out(tmp, std::ios::out | std::ios::binary | std::ios::trunc);
    if(!out) {
      err = "Cannot write " + tmp;
      return false;
    }
    out << text;
    out.flush();
    if(!out) {
      err = "Cannot write " + tmp;
      return false;
    }
  }
  restrict_permissions(tmp, false);
  std::error_code ec;
  fs::rename(tmp, file_name, ec);
  if(ec) {
    fs::remove(tmp, ec);
    err = "Cannot replace " + file_name;
    return false;
  }
  return true;
}

// ------------------------------------------------------------------
// Site profiles
// ------------------------------------------------------------------
const char *StorageModeName(StorageMode m)
{
  switch(m) {
    case StorageMode::KeepSiteData: return "keep-site-data";
    case StorageMode::KeepAll: return "keep-all";
    default: return "ephemeral";
  }
}

bool ParseStorageMode(const std::string &s, StorageMode &m)
{
  std::string v = lower(trim(s));
  if(v == "ephemeral" || v == "0") { m = StorageMode::Ephemeral; return true; }
  if(v == "keep-site-data" || v == "1") { m = StorageMode::KeepSiteData; return true; }
  if(v == "keep-all" || v == "2") { m = StorageMode::KeepAll; return true; }
  return false;
}

bool IsValidSiteId(const std::string &id)
{
  if(id.empty() || id.size() > 40) return false;
  for(char c : id) {
    if(!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
      return false;
  }
  return true;
}

static bool is_ipv4(const std::string &h)
{
  int parts = 0;
  size_t i = 0;
  while(i <= h.size()) {
    size_t j = h.find('.', i);
    if(j == std::string::npos) j = h.size();
    std::string p = h.substr(i, j - i);
    if(p.empty() || p.size() > 3) return false;
    for(char c : p) if(c < '0' || c > '9') return false;
    if(atoi(p.c_str()) > 255) return false;
    parts++;
    i = j + 1;
  }
  return parts == 4;
}

static bool valid_dns_name(const std::string &h)
// Lower case ASCII host name. Internationalized names must be given
// in their xn-- form, so look-alike Unicode names never match.
{
  if(h.empty() || h.size() > 253) return false;
  size_t i = 0;
  while(i <= h.size()) {
    size_t j = h.find('.', i);
    if(j == std::string::npos) j = h.size();
    size_t len = j - i;
    if(len == 0 || len > 63) return false;
    if(h[i] == '-' || h[j - 1] == '-') return false;
    for(size_t k = i; k < j; k++) {
      char c = h[k];
      if(!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    }
    i = j + 1;
  }
  // A name of digits and dots only would be read as an address
  bool all_digits = true;
  for(char c : h) if(c != '.' && (c < '0' || c > '9')) all_digits = false;
  return !all_digits;
}

bool NormalizeHostRule(std::string &s, std::string &err)
{
  std::string h = lower(trim(s));
  if(!h.empty() && h.back() == '.') h.pop_back(); // Fully qualified form
  bool wildcard = false;
  if(h.size() > 2 && h[0] == '*' && h[1] == '.') {
    wildcard = true;
    h = h.substr(2);
  }
  if(is_ipv4(h) && !wildcard) {
    s = h;
    return true;
  }
  if(!valid_dns_name(h)) {
    err = "\"" + s + "\" is not a host name (use bank.com or *.bank.com, "
      "and the xn-- form for international names)";
    return false;
  }
  // "*.com" would allow a whole top level domain
  if(wildcard && h.find('.') == std::string::npos) {
    err = "\"" + s + "\" covers a whole top level domain";
    return false;
  }
  s = wildcard ? "*." + h : h;
  return true;
}

bool HostMatches(const std::string &host, const std::vector<std::string> &rules)
{
  std::string h = lower(host);
  if(!h.empty() && h.back() == '.') h.pop_back();
  for(const auto &r : rules) {
    if(r.size() > 2 && r[0] == '*' && r[1] == '.') {
      std::string suffix = r.substr(1); // ".bank.com"
      if(h.size() > suffix.size() &&
	 h.compare(h.size() - suffix.size(), suffix.size(), suffix) == 0) return true;
    }
    else if(h == r) return true;
  }
  return false;
}

SiteProfile NewSiteProfile(const std::string &id, const std::string &name,
			   const std::string &start_url)
{
  SiteProfile p;
  p.id = id;
  p.name = name;
  p.start_url = trim(start_url);
  gxsURLInfo u;
  if(gxsURL::Parse(p.start_url, u)) {
    std::string h = u.host, err;
    if(NormalizeHostRule(h, err)) p.allowed_hosts.push_back(h);
  }
  return p;
}

Verdict CheckNavigation(const SiteProfile &p, const std::string &url, bool main_frame)
{
  Verdict v;
  // Blank pages carry nothing
  if(url == "about:blank" || url == "about:srcdoc") {
    v.allowed = true;
    return v;
  }
  if(url.size() > 8192) {
    v.reason = "the address is too long";
    return v;
  }
  // Characters that browsers and URL parsers read differently. A
  // backslash is a path separator to a browser but not to most
  // parsers, so "https://evil.example\.bank.com/" could look like
  // bank.com here while the browser goes to evil.example.
  for(unsigned char c : url) {
    if(c <= 0x20 || c == 0x7f || c == '\\' || c >= 0x80) {
      v.reason = "the address has characters that are not allowed";
      return v;
    }
  }
  gxsURLInfo u;
  if(!gxsURL::Parse(url, u)) {
    v.reason = "the address could not be read";
    // Name the kind of address (blob:, data:) so the log says what it was
    size_t colon = url.find(':');
    if(colon != std::string::npos && colon > 0 && colon <= 16) {
      std::string scheme = url.substr(0, colon);
      bool word = true;
      for(char ch : scheme) {
	if(!std::isalnum(static_cast<unsigned char>(ch)) && ch != '+' && ch != '-' && ch != '.')
	  word = false;
      }
      if(word) v.reason += " (a " + scheme + ": address)";
    }
    return v;
  }
  v.host = u.host;
  if(u.scheme != "https") {
    v.reason = "only https is allowed (" + u.scheme + ")";
    return v;
  }
  if(!u.user.empty() || !u.passwd.empty() || url.find('@') < url.find('/', 8)) {
    v.reason = "addresses with a user name or password are not allowed";
    return v;
  }
  if(u.port != 443) {
    v.reason = "only port 443 is allowed";
    return v;
  }
  std::string h = u.host;
  std::string err;
  if(!NormalizeHostRule(h, err) || h[0] == '*') {
    v.reason = "the host name is not valid";
    return v;
  }
  if(HostMatches(h, p.allowed_hosts)) {
    v.allowed = true;
    return v;
  }
  if(!main_frame && HostMatches(h, p.frame_hosts)) {
    v.allowed = true;
    return v;
  }
  v.reason = h + " is not in this site's allowed hosts";
  return v;
}

Verdict CheckNavigationOrDownload(const SiteProfile &p, const std::string &url, bool main_frame)
{
  const std::string blob = "blob:";
  if(url.compare(0, blob.size(), blob) != 0) return CheckNavigation(p, url, main_frame);
  std::string inner = url.substr(blob.size());
  Verdict v = CheckNavigation(p, inner, main_frame);
  if(!v.allowed) return v;
  // Only "https://host[:443]/<id>": no query or fragment tricks
  size_t path = inner.find('/', 8);
  if(path == std::string::npos || path + 1 >= inner.size() ||
     inner.find_first_of("?#/", path + 1) != std::string::npos) {
    v.allowed = false;
    v.reason = "the blob: address could not be read";
    return v;
  }
  if(!p.allow_downloads) {
    v.allowed = false;
    v.reason = "downloads are turned off for this site (a blob: address)";
    return v;
  }
  return v;
}

bool ValidateProfile(const SiteProfile &p, std::string &err)
{
  if(!IsValidSiteId(p.id)) {
    err = "Site id \"" + p.id + "\": use 1 to 40 lower case letters, digits, - or _";
    return false;
  }
  if(trim(p.name).empty() || p.name.size() > 64 || has_ctl(p.name)) {
    err = "Name: 1 to 64 characters";
    return false;
  }
  if(p.allowed_hosts.empty()) {
    err = "Allowed hosts: at least one host is needed";
    return false;
  }
  for(const auto &list : { p.allowed_hosts, p.frame_hosts }) {
    for(auto h : list) {
      std::string orig = h;
      if(!NormalizeHostRule(h, err)) return false;
      if(h != orig) {
	err = "\"" + orig + "\" should be written " + h;
	return false;
      }
    }
  }
  Verdict v = CheckNavigation(p, p.start_url, true);
  if(!v.allowed) {
    err = "Start URL: " + (v.reason.empty() ? std::string("not allowed") : v.reason);
    return false;
  }
  for(const auto &pin : p.cert_pins) {
    if(NormalizeFingerprint(pin).empty()) {
      err = "Certificate pin \"" + pin + "\" is not a SHA-256 fingerprint";
      return false;
    }
  }
  if(p.idle_minutes < 0 || p.idle_minutes > 240) {
    err = "Idle sign-out: 0 (off) to 240 minutes";
    return false;
  }
  if(!ValidReloadMinutes(p.reload_minutes)) {
    err = "Reload every: off, 1, 5, 10, 15, 30 or 60 minutes";
    return false;
  }
  {
    std::string f = p.folder;
    if(!NormalizeFolder(f, err) || f != p.folder) {
      if(err.empty()) err = "Folder is not in its normal form";
      err = "Folder: " + err;
      return false;
    }
  }
  if(has_ctl(p.icon) || has_ctl(p.user_agent) || p.user_agent.size() > 512) {
    err = "Icon or user agent has control characters or is too long";
    return false;
  }
  for(const std::string *f : { &p.epdb_database, &p.epdb_record,
			       &p.login_user_selector, &p.login_pass_selector }) {
    if(has_ctl(*f) || f->size() > 1024) {
      err = "EPDB and sign-in fields: no control characters, at most 1024 characters";
      return false;
    }
  }
  if(!p.epdb_record.empty() && p.epdb_database.empty()) {
    err = "The sign-in record needs an EPDB database";
    return false;
  }
  if(p.links.size() > (size_t)kMaxSiteLinks) {
    err = "Links: at most " + std::to_string(kMaxSiteLinks);
    return false;
  }
  for(const auto &l : p.links) {
    SiteLink c = l;
    if(!ValidateLink(p, c, err)) {
      err = "Link \"" + l.name + "\": " + err;
      return false;
    }
    if(c.name != l.name || c.url != l.url) {
      err = "Link \"" + l.name + "\" has spaces around its name or address";
      return false;
    }
  }
  if(p.recent_pages < 0 || p.recent_pages > kMaxRecentPages) {
    err = "Recent pages: 0 (off) to " + std::to_string(kMaxRecentPages);
    return false;
  }
  if(p.recent_paths.size() > (size_t)kMaxRecentPaths) {
    err = "Recent pages: at most " + std::to_string(kMaxRecentPaths) + " paths";
    return false;
  }
  for(const auto &r : p.recent_paths) {
    if(!ValidRecentPath(r)) {
      err = "Recent page path \"" + r + "\": a path that starts with /, with letters, "
	"digits and - . _ ~ / %, at most 128 characters";
      return false;
    }
  }
  return true;
}

// ------------------------------------------------------------------
// Recent pages (12/04/2026)
// ------------------------------------------------------------------
bool ValidRecentPath(const std::string &r)
{
  if(r.empty() || r[0] != '/' || r.size() > 128) return false;
  for(unsigned char c : r) {
    if(!std::isalnum(c) && !strchr("-._~/%", c)) return false;
  }
  return true;
}

std::string RecentPageUrl(const SiteProfile &p, const std::string &url)
{
  if(p.recent_pages <= 0 || url.size() > 2048) return std::string();
  Verdict v = CheckNavigation(p, url, true);
  if(!v.allowed || v.host.empty() || url.compare(0, 8, "https://") != 0) return std::string();
  // The path: from the first "/" after the host to the query or fragment
  size_t at = url.find_first_of("/?#", 8);
  std::string path = "/";
  if(at != std::string::npos && url[at] == '/') {
    size_t end = url.find_first_of("?#", at);
    path = url.substr(at, end == std::string::npos ? std::string::npos : end - at);
  }
  if(!p.recent_paths.empty()) {
    bool match = false;
    for(const auto &r : p.recent_paths) {
      if(path.compare(0, r.size(), r) == 0) match = true;
    }
    if(!match) return std::string();
  }
  std::string h = v.host, err;
  if(!NormalizeHostRule(h, err) || h[0] == '*') return std::string();
  return "https://" + h + path;
}

static std::string one_line_title(const std::string &t)
// Control characters (tabs and new lines too) become spaces; at most
// 120 bytes, not cut inside a UTF-8 character
{
  std::string s;
  for(unsigned char c : t) s += (c < 0x20 || c == 0x7f) ? ' ' : (char)c;
  s = trim(s);
  if(s.size() > 120) {
    size_t n = 120;
    while(n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
    s = trim(s.substr(0, n));
  }
  return s;
}

bool AddRecentPage(const SiteProfile &p, std::vector<RecentPage> &list,
		   const std::string &url, const std::string &title, int64_t now)
{
  std::string u = RecentPageUrl(p, url);
  if(u.empty()) return false;
  std::string t = one_line_title(title);
  if(!list.empty() && list[0].url == u && (t.empty() || list[0].title == t)) return false;
  RecentPage page;
  page.url = u;
  page.time = now;
  for(auto it = list.begin(); it != list.end(); ++it) {
    if(it->url == u) {
      page.title = it->title; // Kept until the page shows its own
      list.erase(it);
      break;
    }
  }
  if(!t.empty()) page.title = t;
  list.insert(list.begin(), page);
  if(list.size() > (size_t)p.recent_pages) list.resize(p.recent_pages);
  return true;
}

std::string RecentFileName(const std::string &profile_dir)
{
  return (fs::path(profile_dir) / "sbrowser-recent.txt").string();
}

std::vector<RecentPage> LoadRecentPages(const SiteProfile &p, const std::string &file_name)
{
  std::vector<RecentPage> list;
  std::error_code ec;
  auto size = fs::file_size(file_name, ec);
  if(ec || size > 256 * 1024 || p.recent_pages <= 0) return list;
  std::ifstream in(file_name, std::ios::binary);
  std::string line;
  while(std::getline(in, line) && list.size() < (size_t)p.recent_pages) {
    if(!line.empty() && line.back() == '\r') line.pop_back();
    // time <tab> url <tab> title
    size_t t1 = line.find('\t');
    if(t1 == std::string::npos) continue;
    size_t t2 = line.find('\t', t1 + 1);
    if(t2 == std::string::npos) continue;
    RecentPage page;
    char *end = nullptr;
    std::string ts = line.substr(0, t1);
    long long n = strtoll(ts.c_str(), &end, 10);
    if(ts.empty() || *end || n < 0) continue;
    page.time = n;
    page.url = line.substr(t1 + 1, t2 - t1 - 1);
    if(RecentPageUrl(p, page.url) != page.url) continue;
    page.title = one_line_title(line.substr(t2 + 1));
    bool dup = false;
    for(const auto &e : list) if(e.url == page.url) dup = true;
    if(!dup) list.push_back(page);
  }
  return list;
}

bool SaveRecentPages(const std::string &file_name, const std::vector<RecentPage> &list,
		     std::string &err)
{
  std::ostringstream s;
  for(const auto &page : list) {
    s << page.time << "\t" << page.url << "\t" << one_line_title(page.title) << "\n";
  }
  return write_file_atomic(file_name, s.str(), err);
}

bool ValidateLink(const SiteProfile &p, SiteLink &l, std::string &err)
{
  l.name = trim(l.name);
  l.url = trim(l.url);
  if(l.name.empty() || l.name.size() > 40 || has_ctl(l.name) ||
     l.name.find('|') != std::string::npos) {
    err = "the name is 1 to 40 characters, without \"|\"";
    return false;
  }
  if(l.url.compare(0, 8, "https://") != 0 || l.url.size() > 2048 || has_ctl(l.url) ||
     l.url.find_first_of(" #") != std::string::npos) {
    err = "the address must be an https address without spaces or \"#\"";
    return false;
  }
  Verdict v = CheckNavigation(p, l.url, true);
  if(!v.allowed) {
    err = v.reason.empty() ? std::string("its host is not one of the site's allowed hosts")
      : v.reason;
    return false;
  }
  return true;
}

// ------------------------------------------------------------------
// WebAuthn helpers (12/02/2026)
// ------------------------------------------------------------------
static std::string lower_ascii(std::string s)
{
  for(char &c : s) if(c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
  return s;
}

static bool dns_name(const std::string &s)
{
  if(s.empty() || s.size() > 253 || s.front() == '.' || s.back() == '.') return false;
  size_t label = 0;
  for(char c : s) {
    if(c == '.') {
      if(label == 0) return false;
      label = 0;
      continue;
    }
    if(!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    if(++label > 63) return false;
  }
  return true;
}

bool RpIdMatches(const std::string &host_in, const std::string &rp_in)
{
  std::string host = lower_ascii(host_in), rp = lower_ascii(rp_in);
  if(!dns_name(host) || !dns_name(rp)) return false;
  if(rp == host) return true;
  // A parent domain with at least two labels
  if(rp.find('.') == std::string::npos) return false;
  return host.size() > rp.size() + 1 &&
    host.compare(host.size() - rp.size(), rp.size(), rp) == 0 &&
    host[host.size() - rp.size() - 1] == '.';
}

bool AppIdAllowed(const std::string &rp_in, const std::string &app_id)
{
  std::string rp = lower_ascii(rp_in);
  if(app_id.empty() || app_id.size() > 2048) return false;
  for(char c : app_id) if((unsigned char)c < 0x21 || (unsigned char)c > 0x7e) return false;
  // Google's U2F registrations used this list of its origins
  if((rp == "google.com" || (rp.size() > 11 && rp.compare(rp.size() - 11, 11, ".google.com") == 0))
     && (app_id == "https://www.gstatic.com/securitykey/origins.json" ||
	 app_id == "https://www.gstatic.com/securitykey/a/google.com/origins.json")) {
    return true;
  }
  if(app_id.compare(0, 8, "https://") != 0) return false;
  size_t end = app_id.find_first_of("/?#", 8);
  std::string host = lower_ascii(app_id.substr(8, end == std::string::npos ? std::string::npos
					       : end - 8));
  if(host.find_first_of(":@") != std::string::npos) return false;
  // The same registrable domain: one is the other or a parent of it
  return RpIdMatches(host, rp) || RpIdMatches(rp, host);
}

std::string Base64Url(const std::string &in)
{
  static const char *t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  std::string out;
  out.reserve((in.size() + 2) / 3 * 4);
  size_t i = 0;
  for(; i + 2 < in.size(); i += 3) {
    unsigned v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8) |
      (unsigned char)in[i + 2];
    out += t[(v >> 18) & 63]; out += t[(v >> 12) & 63]; out += t[(v >> 6) & 63];
    out += t[v & 63];
  }
  if(i + 1 == in.size()) {
    unsigned v = (unsigned char)in[i] << 16;
    out += t[(v >> 18) & 63]; out += t[(v >> 12) & 63];
  }
  else if(i + 2 == in.size()) {
    unsigned v = ((unsigned char)in[i] << 16) | ((unsigned char)in[i + 1] << 8);
    out += t[(v >> 18) & 63]; out += t[(v >> 12) & 63]; out += t[(v >> 6) & 63];
  }
  return out;
}

bool FromBase64Url(const std::string &in, std::string &out)
{
  out.clear();
  if(in.size() > 1024 * 1024 || in.size() % 4 == 1) return false;
  unsigned v = 0;
  int bits = 0;
  for(char c : in) {
    int d;
    if(c >= 'A' && c <= 'Z') d = c - 'A';
    else if(c >= 'a' && c <= 'z') d = c - 'a' + 26;
    else if(c >= '0' && c <= '9') d = c - '0' + 52;
    else if(c == '-') d = 62;
    else if(c == '_') d = 63;
    else return false;
    v = (v << 6) | (unsigned)d;
    bits += 6;
    if(bits >= 8) {
      bits -= 8;
      out += (char)((v >> bits) & 0xff);
    }
  }
  return true;
}

std::string JsonString(const std::string &s)
{
  std::string out = "\"";
  for(unsigned char c : s) {
    switch(c) {
    case '"': out += "\\\""; break;
    case '\\': out += "\\\\"; break;
    default:
      if(c < 0x20 || c == 0x7f) {
	char buf[8];
	snprintf(buf, sizeof(buf), "\\u%04x", c);
	out += buf;
      }
      else out += (char)c;
    }
  }
  return out + "\"";
}

std::string ClientDataJson(const std::string &type, const std::string &challenge,
			   const std::string &origin)
{
  return "{\"type\":" + JsonString(type) + ",\"challenge\":" + JsonString(challenge) +
    ",\"origin\":" + JsonString(origin) + ",\"crossOrigin\":false}";
}

static void cbor_head(std::string &out, unsigned major, uint64_t n)
{
  unsigned char m = (unsigned char)(major << 5);
  if(n < 24) out += (char)(m | n);
  else if(n < 0x100) { out += (char)(m | 24); out += (char)n; }
  else if(n < 0x10000) { out += (char)(m | 25); out += (char)(n >> 8); out += (char)n; }
  else {
    out += (char)(m | 26);
    for(int sh = 24; sh >= 0; sh -= 8) out += (char)(n >> sh);
  }
}

std::string NoneAttestationObject(const std::string &auth_in)
{
  // rpIdHash (32), flags (1), signCount (4), then with AT (0x40):
  // AAGUID (16), credential ID length (2), ID, public key
  if(auth_in.size() < 37 || auth_in.size() > 64 * 1024) return std::string();
  std::string auth = auth_in;
  if((unsigned char)auth[32] & 0x40) {
    if(auth.size() < 37 + 18) return std::string();
    std::fill(auth.begin() + 37, auth.begin() + 53, '\0');
  }
  std::string out;
  cbor_head(out, 5, 3); // map of 3, keys in canonical order
  cbor_head(out, 3, 3); out += "fmt";
  cbor_head(out, 3, 4); out += "none";
  cbor_head(out, 3, 7); out += "attStmt";
  cbor_head(out, 5, 0);
  cbor_head(out, 3, 8); out += "authData";
  cbor_head(out, 2, auth.size()); out += auth;
  return out;
}

bool ValidReloadMinutes(int m)
{
  return m == 0 || m == 1 || m == 5 || m == 10 || m == 15 || m == 30 || m == 60;
}

bool NormalizeFolder(std::string &folder, std::string &err)
{
  err.clear();
  if(folder.size() > 1024) {
    err = "longer than 256 characters";
    return false;
  }
  std::vector<std::string> parts;
  std::string cur;
  auto flush = [&]() -> bool {
    size_t a = cur.find_first_not_of(" \t"), b = cur.find_last_not_of(" \t");
    std::string t = a == std::string::npos ? std::string() : cur.substr(a, b - a + 1);
    cur.clear();
    if(t.empty()) return true; // "A//B", a leading or trailing "/"
    if(t.size() > 64) {
      err = "a folder name is longer than 64 characters";
      return false;
    }
    if(t == "." || t == "..") {
      err = "\".\" and \"..\" are not folder names";
      return false;
    }
    parts.push_back(t);
    return true;
  };
  for(unsigned char c : folder) {
    if(c < 0x20 || c == 0x7f || c == '\\' || c == '|' || c == '#' || c == '=') {
      err = "control characters and \\ | # = are not allowed";
      return false;
    }
    if(c == '/') {
      if(!flush()) return false;
    }
    else cur += (char)c;
  }
  if(!flush()) return false;
  if(parts.size() > 8) {
    err = "more than 8 levels";
    return false;
  }
  std::string out;
  for(size_t i = 0; i < parts.size(); i++) {
    if(i) out += '/';
    out += parts[i];
  }
  if(out.size() > 256) {
    err = "longer than 256 characters";
    return false;
  }
  folder = out;
  return true;
}

std::string SiteFileName(const std::string &dir, const std::string &id)
{
  return (fs::path(dir) / (id + ".site")).string();
}

bool LoadSite(const std::string &file_name, SiteProfile &p, std::string &err)
{
  std::error_code ec;
  auto size = fs::file_size(file_name, ec);
  if(ec || size > 64 * 1024) {
    err = file_name + ": missing or larger than 64 KB";
    return false;
  }
  gxConfig cfg(file_name);
  cfg.FilterComments();
  if(!cfg.Load()) {
    err = "Cannot read " + file_name;
    return false;
  }
  p = SiteProfile();
  p.id = fs::path(file_name).stem().string();
  p.name = cfg.GetString("name", p.id);
  p.start_url = cfg.GetString("start_url");
  p.icon = cfg.GetString("icon");
  p.allowed_hosts = split_list(lower(cfg.GetString("allowed_hosts")));
  p.frame_hosts = split_list(lower(cfg.GetString("frame_hosts")));
  p.cert_pins = split_list(cfg.GetString("cert_pins"));
  p.idle_minutes = parse_int(cfg, "idle_minutes", 10, 0, 240);
  p.keep_open = parse_bool(cfg, "keep_open", false);
  p.reload_minutes = parse_int(cfg, "reload_minutes", 0, 0, 60);
  if(!ValidReloadMinutes(p.reload_minutes)) p.reload_minutes = 0;
  {
    std::string f = cfg.GetString("folder"), ferr;
    if(!NormalizeFolder(f, ferr)) {
      err = file_name + ": folder: " + ferr;
      return false;
    }
    p.folder = f;
  }
  if(!ParseStorageMode(cfg.GetString("storage", "ephemeral"), p.storage)) {
    err = file_name + ": storage must be ephemeral, keep-site-data or keep-all";
    return false;
  }
  p.tls_precheck = parse_bool(cfg, "tls_precheck", true);
  p.allow_javascript = parse_bool(cfg, "allow_javascript", true);
  p.allow_popups = parse_bool(cfg, "allow_popups", false);
  p.allow_downloads = parse_bool(cfg, "allow_downloads", false);
  p.allow_js_clipboard = parse_bool(cfg, "allow_js_clipboard", false);
  p.spell_check = parse_bool(cfg, "spell_check", false);
  p.allow_webrtc = parse_bool(cfg, "allow_webrtc", false);
  p.allow_media_devices = parse_bool(cfg, "allow_media_devices", false);
  p.allow_notifications = parse_bool(cfg, "allow_notifications", false);
  p.allow_geolocation = parse_bool(cfg, "allow_geolocation", false);
  p.allow_fullscreen = parse_bool(cfg, "allow_fullscreen", false);
  p.block_screen_capture = parse_bool(cfg, "block_screen_capture", true);
  p.clear_clipboard_on_close = parse_bool(cfg, "clear_clipboard_on_close", true);
  p.site_icon = parse_bool(cfg, "site_icon", true);
  p.user_agent = cfg.GetString("user_agent");
  p.vault_login = parse_bool(cfg, "vault_login", false);
  p.auto_fill = parse_bool(cfg, "auto_fill", true);
  p.allow_client_cert = parse_bool(cfg, "allow_client_cert", false);
  p.allow_security_key = parse_bool(cfg, "allow_security_key", false);
  p.epdb_database = cfg.GetString("epdb_database");
  p.epdb_record = cfg.GetString("epdb_record");
  p.login_user_selector = cfg.GetString("login_user_selector");
  p.login_pass_selector = cfg.GetString("login_pass_selector");
  p.recent_pages = parse_int(cfg, "recent_pages", 0, 0, kMaxRecentPages);
  p.recent_paths = split_list(cfg.GetString("recent_paths"));
  if(!ValidateProfile(p, err)) {
    err = file_name + ": " + err;
    return false;
  }
  // Links whose host is no longer allowed are left out, not an error
  for(int i = 1; i <= kMaxSiteLinks; i++) {
    std::string v = cfg.GetString("link" + std::to_string(i));
    size_t bar = v.find('|');
    if(bar == std::string::npos) continue;
    SiteLink l{ v.substr(0, bar), v.substr(bar + 1) };
    std::string lerr;
    if(ValidateLink(p, l, lerr)) p.links.push_back(l);
  }
  return true;
}

static std::string site_text(const SiteProfile &p)
// The site file's text, as SaveSite writes it
{
  auto b = [](bool v) { return v ? "1" : "0"; };
  std::ostringstream s;
  s << "# DataReel Secure Browser site profile\n"
    << "name = " << p.name << "\n"
    << "start_url = " << p.start_url << "\n"
    << "icon = " << p.icon << "\n"
    << "site_icon = " << b(p.site_icon) << "\n"
    << "allowed_hosts = " << join_list(p.allowed_hosts) << "\n"
    << "frame_hosts = " << join_list(p.frame_hosts) << "\n"
    << "cert_pins = " << join_list(p.cert_pins) << "\n"
    << "idle_minutes = " << p.idle_minutes << "\n"
    << "keep_open = " << b(p.keep_open) << "\n"
    << "reload_minutes = " << p.reload_minutes << "\n"
    << "folder = " << p.folder << "\n"
    << "storage = " << StorageModeName(p.storage) << "\n"
    << "tls_precheck = " << b(p.tls_precheck) << "\n"
    << "allow_javascript = " << b(p.allow_javascript) << "\n"
    << "allow_popups = " << b(p.allow_popups) << "\n"
    << "allow_downloads = " << b(p.allow_downloads) << "\n"
    << "allow_js_clipboard = " << b(p.allow_js_clipboard) << "\n"
    << "spell_check = " << b(p.spell_check) << "\n"
    << "allow_webrtc = " << b(p.allow_webrtc) << "\n"
    << "allow_media_devices = " << b(p.allow_media_devices) << "\n"
    << "allow_notifications = " << b(p.allow_notifications) << "\n"
    << "allow_geolocation = " << b(p.allow_geolocation) << "\n"
    << "allow_fullscreen = " << b(p.allow_fullscreen) << "\n"
    << "block_screen_capture = " << b(p.block_screen_capture) << "\n"
    << "clear_clipboard_on_close = " << b(p.clear_clipboard_on_close) << "\n"
    << "user_agent = " << p.user_agent << "\n"
    << "vault_login = " << b(p.vault_login) << "\n"
    << "auto_fill = " << b(p.auto_fill) << "\n";
  for(size_t i = 0; i < p.links.size() && i < (size_t)kMaxSiteLinks; i++) {
    s << "link" << (i + 1) << " = " << p.links[i].name << "|" << p.links[i].url << "\n";
  }
  s
    << "allow_client_cert = " << b(p.allow_client_cert) << "\n"
    << "allow_security_key = " << b(p.allow_security_key) << "\n"
    << "recent_pages = " << p.recent_pages << "\n"
    << "recent_paths = " << join_list(p.recent_paths) << "\n"
    << "epdb_database = " << p.epdb_database << "\n"
    << "epdb_record = " << p.epdb_record << "\n"
    << "login_user_selector = " << p.login_user_selector << "\n"
    << "login_pass_selector = " << p.login_pass_selector << "\n";
  return s.str();
}

bool SaveSite(const std::string &dir, const SiteProfile &p, std::string &err)
{
  if(!ValidateProfile(p, err)) return false;
  std::error_code ec;
  fs::create_directories(dir, ec);
  restrict_permissions(dir, true);
  return write_file_atomic(SiteFileName(dir, p.id), site_text(p), err);
}

bool DeleteSite(const std::string &dir, const std::string &id, std::string &err)
{
  if(!IsValidSiteId(id)) {
    err = "Bad site id";
    return false;
  }
  std::error_code ec;
  if(!fs::remove(SiteFileName(dir, id), ec)) {
    err = "Cannot remove " + SiteFileName(dir, id);
    return false;
  }
  return true;
}

std::vector<SiteProfile> LoadSites(const std::string &dir, std::vector<std::string> &errors)
{
  std::vector<SiteProfile> sites;
  std::error_code ec;
  if(!fs::is_directory(dir, ec)) return sites;
  for(const auto &entry : fs::directory_iterator(dir, ec)) {
    if(!entry.is_regular_file(ec) || entry.path().extension() != ".site") continue;
    std::string id = entry.path().stem().string();
    if(!IsValidSiteId(id)) {
      errors.push_back(entry.path().string() + ": file name is not a valid site id");
      continue;
    }
    SiteProfile p;
    std::string err;
    if(LoadSite(entry.path().string(), p, err)) sites.push_back(p);
    else errors.push_back(err);
    if(sites.size() >= 200) break;
  }
  std::sort(sites.begin(), sites.end(), [](const SiteProfile &a, const SiteProfile &b) {
    return lower(a.name) < lower(b.name);
  });
  return sites;
}

static std::string text_sha256(const std::string &text)
{
  sbsha256::SHA256 h;
  h.Update(text.data(), text.size());
  return h.FinalHex();
}

static bool file_sha256(const std::string &file_name, std::string &hex)
{
  std::error_code ec;
  auto size = fs::file_size(file_name, ec);
  if(ec || size > 64 * 1024) return false;
  std::ifstream in(file_name, std::ios::binary);
  std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  if(!in && !in.eof()) return false;
  hex = text_sha256(text);
  return true;
}

bool SeedDefaultSites(const std::string &default_dir, const std::string &sites_dir,
		      const std::string &seeded_file, std::vector<std::string> &added,
		      std::vector<std::string> &errors, std::vector<std::string> *updated)
{
  std::error_code ec;
  if(!fs::is_directory(default_dir, ec)) return true;
  // "id" or "id sha256": the SHA-256 of the site file as it was written
  // here, so an unchanged copy can follow a newer default (12/06/2026)
  std::vector<std::pair<std::string, std::string>> seeded;
  {
    auto size = fs::file_size(seeded_file, ec);
    if(!ec && size <= 64 * 1024) {
      std::ifstream in(seeded_file, std::ios::binary);
      std::string line;
      while(std::getline(in, line)) {
	line = trim(line);
	size_t sp = line.find(' ');
	std::string id = line.substr(0, sp), hash;
	if(sp != std::string::npos) hash = trim(line.substr(sp + 1));
	if(hash.size() != 64 || hash.find_first_not_of("0123456789abcdef") != std::string::npos) {
	  hash.clear();
	}
	if(IsValidSiteId(id)) seeded.push_back({ id, hash });
      }
    }
  }
  auto known = [&seeded](const std::string &id) -> std::pair<std::string, std::string> * {
    for(auto &e : seeded) if(e.first == id) return &e;
    return nullptr;
  };
  std::vector<std::string> files;
  for(const auto &entry : fs::directory_iterator(default_dir, ec)) {
    if(entry.is_regular_file(ec) && entry.path().extension() == ".site") {
      files.push_back(entry.path().string());
    }
    if(files.size() >= 200) break;
  }
  std::sort(files.begin(), files.end());
  bool changed = false;
  for(const auto &f : files) {
    std::string id = fs::path(f).stem().string();
    if(!IsValidSiteId(id)) {
      errors.push_back(f + ": file name is not a valid site id");
      continue;
    }
    auto *entry = known(id);
    std::string target = SiteFileName(sites_dir, id);
    if(entry) {
      // Added before: follow a newer default only while the user's copy
      // is exactly what was written here (not changed, not removed)
      if(entry->second.empty() || !fs::exists(target, ec)) continue;
      std::string now;
      if(!file_sha256(target, now) || now != entry->second) continue;
      SiteProfile p;
      std::string err;
      if(!LoadSite(f, p, err)) {
	errors.push_back(err);
	continue;
      }
      std::string text = site_text(p), hash = text_sha256(text);
      if(hash == entry->second) continue;
      if(!SaveSite(sites_dir, p, err)) {
	errors.push_back(err);
	continue;
      }
      entry->second = hash;
      if(updated) updated->push_back(id);
      changed = true;
      continue;
    }
    std::string hash;
    // A site of the user's own with this id is never replaced
    if(!fs::exists(target, ec)) {
      SiteProfile p;
      std::string err;
      if(!LoadSite(f, p, err) || !SaveSite(sites_dir, p, err)) {
	errors.push_back(err);
	continue;
      }
      hash = text_sha256(site_text(p));
      added.push_back(id);
    }
    seeded.push_back({ id, hash });
    changed = true;
  }
  if(!changed) return true;
  std::string text, err;
  for(const auto &e : seeded) text += e.first + (e.second.empty() ? "" : " " + e.second) + "\n";
  if(!write_file_atomic(seeded_file, text, err)) {
    errors.push_back(err);
    return false;
  }
  return true;
}

// ------------------------------------------------------------------
// Password database (EPDB) records
// ------------------------------------------------------------------
bool SiteDataEncrypted(const SiteProfile &p, const AppSettings &s)
{
  return s.encrypt_site_data && p.storage != StorageMode::Ephemeral;
}

std::string EffectiveUserAgent(const SiteProfile &p, const AppSettings &s)
{
  return p.user_agent.empty() ? s.user_agent : p.user_agent;
}

bool EpdbRecordInput(const std::vector<std::pair<std::string, std::string>> &fields,
		     std::string &out)
{
  static const char *names[] = { "title", "username", "password", "previous-password",
				 "security-questions", "account-information",
				 "website-link", "notes", nullptr };
  out.clear();
  for(const auto &f : fields) {
    bool known = false;
    for(int i = 0; names[i]; i++) if(f.first == names[i]) known = true;
    if(!known) { out.clear(); return false; }
    out += f.first;
    out += '=';
    for(unsigned char c : f.second) {
      if(c == '\\') out += "\\\\";
      else if(c == '\n') out += "\\n";
      else if(c == '\t') out += "\\t";
      else if(c < 0x20 || c == 0x7f) { out.clear(); return false; }
      else out += (char)c;
    }
    out += '\n';
  }
  return true;
}

static void put_utf8(std::string &s, unsigned long cp)
{
  if(cp < 0x80) s += (char)cp;
  else if(cp < 0x800) { s += (char)(0xc0 | (cp >> 6)); s += (char)(0x80 | (cp & 0x3f)); }
  else if(cp < 0x10000) {
    s += (char)(0xe0 | (cp >> 12)); s += (char)(0x80 | ((cp >> 6) & 0x3f));
    s += (char)(0x80 | (cp & 0x3f));
  }
  else {
    s += (char)(0xf0 | (cp >> 18)); s += (char)(0x80 | ((cp >> 12) & 0x3f));
    s += (char)(0x80 | ((cp >> 6) & 0x3f)); s += (char)(0x80 | (cp & 0x3f));
  }
}

static bool json_string(const std::string &j, size_t &i, std::string &out)
{
  if(i >= j.size() || j[i] != '"') return false;
  i++;
  out.clear();
  while(i < j.size()) {
    unsigned char c = (unsigned char)j[i++];
    if(c == '"') return true;
    if(c < 0x20) return false;
    if(c != '\\') { out += (char)c; continue; }
    if(i >= j.size()) return false;
    char e = j[i++];
    switch(e) {
    case '"': out += '"'; break;
    case '\\': out += '\\'; break;
    case '/': out += '/'; break;
    case 'b': out += '\b'; break;
    case 'f': out += '\f'; break;
    case 'n': out += '\n'; break;
    case 'r': out += '\r'; break;
    case 't': out += '\t'; break;
    case 'u': {
      auto hex4 = [&](unsigned long &v) {
	if(i + 4 > j.size()) return false;
	v = 0;
	for(int k = 0; k < 4; k++) {
	  char h = j[i++];
	  v <<= 4;
	  if(h >= '0' && h <= '9') v |= (unsigned long)(h - '0');
	  else if(h >= 'a' && h <= 'f') v |= (unsigned long)(h - 'a' + 10);
	  else if(h >= 'A' && h <= 'F') v |= (unsigned long)(h - 'A' + 10);
	  else return false;
	}
	return true;
      };
      unsigned long cp;
      if(!hex4(cp)) return false;
      if(cp >= 0xd800 && cp < 0xdc00) {
	unsigned long lo;
	if(i + 2 > j.size() || j[i] != '\\' || j[i + 1] != 'u') return false;
	i += 2;
	if(!hex4(lo) || lo < 0xdc00 || lo > 0xdfff) return false;
	cp = 0x10000 + ((cp - 0xd800) << 10) + (lo - 0xdc00);
      }
      else if(cp >= 0xdc00 && cp < 0xe000) return false;
      put_utf8(out, cp);
      break;
    }
    default: return false;
    }
  }
  return false;
}

bool ParseJsonStrings(const std::string &j, std::map<std::string, std::string> &out)
{
  out.clear();
  size_t i = 0;
  auto ws = [&]() { while(i < j.size() && (j[i] == ' ' || j[i] == '\n' || j[i] == '\r' ||
					     j[i] == '\t')) i++; };
  ws();
  if(i >= j.size() || j[i] != '{') return false;
  i++;
  ws();
  if(i < j.size() && j[i] == '}') { i++; ws(); return i == j.size(); }
  for(;;) {
    std::string k, v;
    ws();
    if(!json_string(j, i, k)) { out.clear(); return false; }
    ws();
    if(i >= j.size() || j[i] != ':') { out.clear(); return false; }
    i++;
    ws();
    if(!json_string(j, i, v)) { out.clear(); return false; }
    if(out.count(k)) { out.clear(); return false; }
    out[k] = v;
    ws();
    if(i < j.size() && j[i] == ',') { i++; continue; }
    if(i < j.size() && j[i] == '}') { i++; break; }
    out.clear();
    return false;
  }
  ws();
  if(i != j.size()) { out.clear(); return false; }
  return true;
}

// ------------------------------------------------------------------
// Application settings
// ------------------------------------------------------------------
static void read_settings(const gxConfig &cfg, AppSettings &s)
{
  s.cve_check_at_start = parse_bool(cfg, "cve_check_at_start", s.cve_check_at_start);
  s.cve_online = parse_bool(cfg, "cve_online", s.cve_online);
  s.enforce_baseline = parse_bool(cfg, "enforce_baseline", s.enforce_baseline);
  if(const char *v = cfg.GetStrValue("block_cvss")) {
    double d = atof(v);
    if(d >= 0 && d <= 10) s.block_cvss = d;
  }
  s.audit_log = parse_bool(cfg, "audit_log", s.audit_log);
  s.ca_file = cfg.GetString("ca_file", s.ca_file);
  s.tls_timeout = parse_int(cfg, "tls_timeout", s.tls_timeout, 3, 120);
  s.vault_file = cfg.GetString("vault_file", s.vault_file);
  s.encrypt_site_data = parse_bool(cfg, "encrypt_site_data", s.encrypt_site_data);
  s.show_address = parse_bool(cfg, "show_address", s.show_address);
  s.vault_unlock_minutes = parse_int(cfg, "vault_unlock_minutes", s.vault_unlock_minutes, -1, 240);
  if(cfg.GetStrValue("user_agent")) {
    std::string ua = cfg.GetString("user_agent");
    bool ok = ua.size() <= 512;
    for(unsigned char c : ua) if(c < 0x20 || c == 0x7f) ok = false;
    if(ok) s.user_agent = ua;
  }
  if(cfg.GetStrValue("folders")) {
    // "|" separated: folder names may hold commas and spaces
    std::vector<std::string> v;
    std::string all = cfg.GetString("folders"), cur, ferr;
    all += '|';
    for(char c : all) {
      if(c != '|') {
	cur += c;
	continue;
      }
      if(NormalizeFolder(cur, ferr) && !cur.empty() &&
	 std::find(v.begin(), v.end(), cur) == v.end() && v.size() < 1000) {
	v.push_back(cur);
      }
      cur.clear();
    }
    s.folders = v;
  }
}

AppSettings LoadSettings(const std::string &user_file, const std::string &admin_file,
			 bool &admin_locked)
{
  AppSettings s;
  admin_locked = false;
  if(!user_file.empty()) {
    gxConfig cfg(user_file);
    cfg.FilterComments();
    if(cfg.Load()) read_settings(cfg, s);
  }
  if(!admin_file.empty()) {
    gxConfig cfg(admin_file);
    cfg.FilterComments();
    if(cfg.Load()) {
      read_settings(cfg, s);
      s.lock_sites = parse_bool(cfg, "lock_sites", false);
      s.sites_dir = cfg.GetString("sites_dir");
      admin_locked = parse_bool(cfg, "lock_settings", false);
    }
  }
  return s;
}

bool SaveSettings(const std::string &user_file, const AppSettings &s, std::string &err)
{
  auto b = [](bool v) { return v ? "1" : "0"; };
  std::ostringstream o;
  o << "# DataReel Secure Browser settings. An administrator's policy.cfg\n"
    << "# next to the program overrides these values.\n"
    << "cve_check_at_start = " << b(s.cve_check_at_start) << "\n"
    << "cve_online = " << b(s.cve_online) << "\n"
    << "enforce_baseline = " << b(s.enforce_baseline) << "\n"
    << "block_cvss = " << s.block_cvss << "\n"
    << "audit_log = " << b(s.audit_log) << "\n"
    << "ca_file = " << s.ca_file << "\n"
    << "tls_timeout = " << s.tls_timeout << "\n"
    << "vault_file = " << s.vault_file << "\n"
    << "encrypt_site_data = " << b(s.encrypt_site_data) << "\n"
    << "show_address = " << b(s.show_address) << "\n"
    << "vault_unlock_minutes = " << s.vault_unlock_minutes << "\n"
    << "user_agent = " << s.user_agent << "\n"
    << "folders = ";
  for(size_t i = 0; i < s.folders.size(); i++) o << (i ? "|" : "") << s.folders[i];
  o << "\n";
  std::error_code ec;
  fs::create_directories(fs::path(user_file).parent_path(), ec);
  return write_file_atomic(user_file, o.str(), err);
}

// ------------------------------------------------------------------
// TLS check
// ------------------------------------------------------------------
std::string NormalizeFingerprint(const std::string &s)
{
  std::string hex;
  for(char c : s) {
    if(c == ':' || c == ' ' || c == '-') continue;
    c = (char)std::toupper((unsigned char)c);
    if(!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'))) return std::string();
    hex += c;
  }
  // Accept an "sha256/" or "SHA256:" prefix? No: hex only, so a pin is
  // never confused with a base64 SPKI pin of another kind.
  if(hex.size() != 64) return std::string();
  std::string out;
  for(size_t i = 0; i < 64; i += 2) {
    if(i) out += ':';
    out += hex.substr(i, 2);
  }
  return out;
}

bool PinMatches(const std::string &fingerprint, const std::vector<std::string> &pins)
{
  std::string fp = NormalizeFingerprint(fingerprint);
  if(fp.empty()) return false;
  for(const auto &p : pins) if(NormalizeFingerprint(p) == fp) return true;
  return false;
}

static void ignore_sigpipe()
{
#if !defined(_WIN32)
  static std::once_flag once;
  std::call_once(once, []() {
    struct sigaction old_sa;
    if(sigaction(SIGPIPE, nullptr, &old_sa) == 0 && old_sa.sa_handler == SIG_DFL) {
      signal(SIGPIPE, SIG_IGN);
    }
  });
#endif
}

TlsResult CheckTLS(const std::string &host, int port, const std::vector<std::string> &pins,
		   const std::string &ca_file, int timeout_sec)
{
  TlsResult r;
  ignore_sigpipe();
  gxSocket sock;
  if(sock.Connect(host, port, timeout_sec) != 0) {
    r.error = "Cannot connect to " + host + ":" + std::to_string(port) + ": " +
      sock.SocketExceptionMessage();
    return r;
  }
  sock.SetIOTimeout(timeout_sec);
  gxSSL tls;
  tls.MakeClient();
  tls.SetSSLProto(gxSSL_TLS); // TLS 1.2 or 1.3 only
  if(!ca_file.empty()) tls.SetCAList(ca_file.c_str());
  if(!tls.InitCTX()) {
    r.error = std::string("TLS setup failed: ") + tls.SSLExceptionMessage();
    return r;
  }
  if(tls.OpenSSLSocket(sock.GetSocket()) != gxSSL_NO_ERROR) {
    r.error = std::string("TLS setup failed: ") + tls.SSLExceptionMessage();
    return r;
  }
  tls.SetHostName(host.c_str());
  if(tls.ConnectSSLSocket() != gxSSL_NO_ERROR) {
    r.error = std::string("TLS handshake failed: ") + tls.SSLExceptionMessage();
    return r;
  }
  std::string cn;
  tls.GetPeerCertIdentity(r.fingerprint, cn);
  tls.GetPeerCertInfo(r.subject, r.issuer);
  long code = 0;
  if(tls.VerifyCert(host.c_str(), &code) != gxSSL_NO_ERROR) {
    r.error = std::string("Certificate rejected: ") + tls.SSLExceptionMessage();
    if(code != 0) r.error += std::string(" (") + gxSSL::CertVerifyErrorString(code) + ")";
    tls.CloseSSLSocket();
    return r;
  }
  tls.CloseSSLSocket();
  if(!pins.empty()) {
    if(!PinMatches(r.fingerprint, pins)) {
      r.error = "The certificate does not match the pinned fingerprint. It may "
	"have been renewed, or the connection is being intercepted. Check it "
	"before changing the pin.";
      return r;
    }
    r.pin_checked = true;
  }
  r.ok = true;
  return r;
}

// ------------------------------------------------------------------
// JSON (only as much as the OSV.dev and NVD responses need). Input is
// untrusted: sizes and nesting are limited and every access checks
// the type.
// ------------------------------------------------------------------
namespace {

struct JVal {
  enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<JVal> arr;
  std::vector<std::pair<std::string, JVal>> obj;

  const JVal &operator[](const char *key) const {
    static const JVal null_val;
    if(type != Obj) return null_val;
    for(const auto &kv : obj) if(kv.first == key) return kv.second;
    return null_val;
  }
  const std::vector<JVal> &items() const {
    static const std::vector<JVal> empty;
    return type == Arr ? arr : empty;
  }
  std::string str() const { return type == Str ? s : std::string(); }
  double num(double def = -1) const { return type == Num ? n : def; }
};

class JParser {
public:
  JParser(const std::string &t) : text(t) { }

  bool Parse(JVal &out, std::string &err) {
    if(text.size() > 64u * 1024 * 1024) {
      err = "response too large";
      return false;
    }
    if(!value(out, 0)) {
      err = "bad JSON near byte " + std::to_string(pos);
      return false;
    }
    ws();
    if(pos != text.size()) {
      err = "extra data after JSON";
      return false;
    }
    return true;
  }

private:
  void ws() {
    while(pos < text.size() && (text[pos] == ' ' || text[pos] == '\t' ||
				text[pos] == '\n' || text[pos] == '\r')) pos++;
  }
  bool lit(const char *w) {
    size_t n = strlen(w);
    if(text.compare(pos, n, w) != 0) return false;
    pos += n;
    return true;
  }
  static void utf8(std::string &o, unsigned cp) {
    if(cp < 0x80) o += (char)cp;
    else if(cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
    else if(cp < 0x10000) {
      o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F));
      o += (char)(0x80 | (cp & 0x3F));
    }
    else {
      o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F));
      o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F));
    }
  }
  bool hex4(unsigned &v) {
    if(pos + 4 > text.size()) return false;
    v = 0;
    for(int i = 0; i < 4; i++) {
      char c = text[pos++];
      v <<= 4;
      if(c >= '0' && c <= '9') v |= (unsigned)(c - '0');
      else if(c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
      else if(c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
      else return false;
    }
    return true;
  }
  bool string(std::string &o) {
    if(pos >= text.size() || text[pos] != '"') return false;
    pos++;
    while(pos < text.size()) {
      unsigned char c = (unsigned char)text[pos++];
      if(c == '"') return true;
      if(c < 0x20) return false;
      if(c != '\\') { o += (char)c; continue; }
      if(pos >= text.size()) return false;
      char e = text[pos++];
      switch(e) {
	case '"': o += '"'; break;
	case '\\': o += '\\'; break;
	case '/': o += '/'; break;
	case 'b': o += '\b'; break;
	case 'f': o += '\f'; break;
	case 'n': o += '\n'; break;
	case 'r': o += '\r'; break;
	case 't': o += '\t'; break;
	case 'u': {
	  unsigned cp;
	  if(!hex4(cp)) return false;
	  if(cp >= 0xD800 && cp <= 0xDBFF) {
	    unsigned lo;
	    if(!lit("\\u") || !hex4(lo) || lo < 0xDC00 || lo > 0xDFFF) return false;
	    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
	  }
	  else if(cp >= 0xDC00 && cp <= 0xDFFF) return false;
	  utf8(o, cp);
	  break;
	}
	default: return false;
      }
    }
    return false;
  }
  bool number(double &d) {
    size_t start = pos;
    if(pos < text.size() && text[pos] == '-') pos++;
    while(pos < text.size() && (std::isdigit((unsigned char)text[pos]) || text[pos] == '.' ||
				text[pos] == 'e' || text[pos] == 'E' || text[pos] == '+' ||
				text[pos] == '-')) pos++;
    if(pos == start || pos - start > 64) return false;
    std::string num = text.substr(start, pos - start);
    char *end = nullptr;
    d = strtod(num.c_str(), &end);
    return end && *end == 0;
  }
  bool value(JVal &v, int depth) {
    if(depth > 64) return false;
    ws();
    if(pos >= text.size()) return false;
    char c = text[pos];
    if(c == '{') {
      pos++;
      v.type = JVal::Obj;
      ws();
      if(pos < text.size() && text[pos] == '}') { pos++; return true; }
      for(;;) {
	ws();
	std::string key;
	if(!string(key)) return false;
	ws();
	if(pos >= text.size() || text[pos++] != ':') return false;
	v.obj.emplace_back(std::move(key), JVal());
	if(!value(v.obj.back().second, depth + 1)) return false;
	ws();
	if(pos >= text.size()) return false;
	if(text[pos] == ',') { pos++; continue; }
	if(text[pos] == '}') { pos++; return true; }
	return false;
      }
    }
    if(c == '[') {
      pos++;
      v.type = JVal::Arr;
      ws();
      if(pos < text.size() && text[pos] == ']') { pos++; return true; }
      for(;;) {
	v.arr.emplace_back();
	if(!value(v.arr.back(), depth + 1)) return false;
	ws();
	if(pos >= text.size()) return false;
	if(text[pos] == ',') { pos++; continue; }
	if(text[pos] == ']') { pos++; return true; }
	return false;
      }
    }
    if(c == '"') { v.type = JVal::Str; return string(v.s); }
    if(lit("true")) { v.type = JVal::Bool; v.b = true; return true; }
    if(lit("false")) { v.type = JVal::Bool; v.b = false; return true; }
    if(lit("null")) { v.type = JVal::Null; return true; }
    v.type = JVal::Num;
    return number(v.n);
  }

  const std::string &text;
  size_t pos = 0;
};

std::string json_escape(const std::string &s)
{
  std::string o;
  for(unsigned char c : s) {
    if(c == '"' || c == '\\') { o += '\\'; o += (char)c; }
    else if(c < 0x20) {
      char buf[8];
      snprintf(buf, sizeof(buf), "\\u%04x", c);
      o += buf;
    }
    else o += (char)c;
  }
  return o;
}

std::string severity_for(double score)
{
  if(score >= 9.0) return "CRITICAL";
  if(score >= 7.0) return "HIGH";
  if(score >= 4.0) return "MEDIUM";
  if(score > 0) return "LOW";
  return "";
}

std::string one_line(std::string s, size_t max_len = 300)
{
  for(char &c : s) if(c == '\n' || c == '\r' || c == '\t') c = ' ';
  if(s.size() > max_len) s = s.substr(0, max_len - 3) + "...";
  return s;
}

} // namespace

// CVSS 3.x base score from a vector string, -1 if it cannot be read
static double cvss3_score(const std::string &vec)
{
  if(vec.compare(0, 7, "CVSS:3.") != 0) return -1;
  std::map<std::string, std::string> m;
  std::stringstream ss(vec);
  std::string part;
  while(std::getline(ss, part, '/')) {
    size_t c = part.find(':');
    if(c != std::string::npos) m[part.substr(0, c)] = part.substr(c + 1);
  }
  auto get = [&m](const char *k) { auto it = m.find(k); return it == m.end() ? std::string() : it->second; };
  bool changed = get("S") == "C";
  double av, ac, pr, ui, c, i, a;
  std::string v = get("AV");
  if(v == "N") av = 0.85; else if(v == "A") av = 0.62; else if(v == "L") av = 0.55;
  else if(v == "P") av = 0.2; else return -1;
  v = get("AC");
  if(v == "L") ac = 0.77; else if(v == "H") ac = 0.44; else return -1;
  v = get("PR");
  if(v == "N") pr = 0.85; else if(v == "L") pr = changed ? 0.68 : 0.62;
  else if(v == "H") pr = changed ? 0.5 : 0.27; else return -1;
  v = get("UI");
  if(v == "N") ui = 0.85; else if(v == "R") ui = 0.62; else return -1;
  auto cia = [&get](const char *k, double &out) {
    std::string x = get(k);
    if(x == "H") out = 0.56; else if(x == "L") out = 0.22; else if(x == "N") out = 0;
    else return false;
    return true;
  };
  if(!cia("C", c) || !cia("I", i) || !cia("A", a)) return -1;
  double iss = 1 - (1 - c) * (1 - i) * (1 - a);
  double impact = changed ? 7.52 * (iss - 0.029) - 3.25 * std::pow(iss - 0.02, 15)
    : 6.42 * iss;
  double exploit = 8.22 * av * ac * pr * ui;
  if(impact <= 0) return 0;
  double raw = changed ? std::min(1.08 * (impact + exploit), 10.0)
    : std::min(impact + exploit, 10.0);
  long n = std::lround(raw * 100000);
  if(n % 10000 == 0) return n / 100000.0;
  return (std::floor(n / 10000.0) + 1) / 10.0;
}

bool ParseOsvResponse(const std::string &json, const std::string &component,
		      std::vector<Finding> &out, std::string &err)
{
  JVal root;
  JParser p(json);
  if(!p.Parse(root, err)) return false;
  if(root.type != JVal::Obj) {
    err = "unexpected OSV.dev response";
    return false;
  }
  for(const JVal &v : root["vulns"].items()) {
    Finding f;
    f.component = component;
    f.source = "OSV.dev";
    f.id = v["id"].str();
    if(f.id.empty()) continue;
    // Prefer a CVE alias so the same issue reads the same everywhere
    for(const JVal &a : v["aliases"].items()) {
      std::string s = a.str();
      if(s.compare(0, 4, "CVE-") == 0) { f.id = s + " (" + f.id + ")"; break; }
    }
    if(f.id.find("CVE-") != 0 && v["upstream"].type == JVal::Arr) {
      for(const JVal &a : v["upstream"].items()) {
	std::string s = a.str();
	if(s.compare(0, 4, "CVE-") == 0) { f.id = s + " (" + f.id + ")"; break; }
      }
    }
    f.summary = one_line(v["summary"].str());
    if(f.summary.empty()) f.summary = one_line(v["details"].str());
    for(const JVal &s : v["severity"].items()) {
      std::string type = s["type"].str();
      std::string score = s["score"].str();
      if(type == "CVSS_V3") {
	double d = cvss3_score(score);
	if(d > f.cvss) f.cvss = d;
      }
      else if(f.severity.empty() && !score.empty() && type != "CVSS_V4" && type != "CVSS_V2") {
	f.severity = score; // Ubuntu priority such as "medium"
      }
    }
    std::string db_sev = v["database_specific"]["severity"].str();
    if(f.cvss >= 0) f.severity = severity_for(f.cvss);
    else if(!db_sev.empty()) f.severity = db_sev;
    for(char &c : f.severity) c = (char)std::toupper((unsigned char)c);
    out.push_back(f);
  }
  return true;
}

namespace {

// "cpe:2.3:a:vendor:product:version:..." -> its parts (empty if not one)
std::vector<std::string> cpe_parts(const std::string &cpe)
{
  std::vector<std::string> v;
  std::string cur;
  for(size_t i = 0; i < cpe.size(); i++) {
    if(cpe[i] == '\\' && i + 1 < cpe.size()) { cur += cpe[++i]; continue; }
    if(cpe[i] == ':') { v.push_back(cur); cur.clear(); }
    else cur += cpe[i];
  }
  v.push_back(cur);
  if(v.size() < 6 || v[0] != "cpe" || v[1] != "2.3") v.clear();
  return v;
}

// True if the CVE's configuration lists vendor:product as vulnerable
// for version. A CVE with no configuration yet (not analyzed) is kept.
bool nvd_affects(const JVal &cve, const std::string &vendor, const std::string &product,
		 const std::string &version)
{
  const auto &configs = cve["configurations"].items();
  if(configs.empty()) return true;
  for(const JVal &cfg : configs) {
    for(const JVal &node : cfg["nodes"].items()) {
      for(const JVal &m : node["cpeMatch"].items()) {
	if(m["vulnerable"].type != JVal::Bool || !m["vulnerable"].b) continue;
	std::vector<std::string> c = cpe_parts(m["criteria"].str());
	if(c.empty() || c[3] != vendor || c[4] != product) continue;
	const std::string &v = c[5];
	if(v != "*" && v != "-") {
	  if(CompareVersions(version, v) == 0) return true;
	  continue;
	}
	std::string si = m["versionStartIncluding"].str(), se = m["versionStartExcluding"].str();
	std::string ei = m["versionEndIncluding"].str(), ee = m["versionEndExcluding"].str();
	if(!si.empty() && CompareVersions(version, si) < 0) continue;
	if(!se.empty() && CompareVersions(version, se) <= 0) continue;
	if(!ei.empty() && CompareVersions(version, ei) > 0) continue;
	if(!ee.empty() && CompareVersions(version, ee) >= 0) continue;
	return true;
      }
    }
  }
  return false;
}

} // namespace

bool ParseNvdResponse(const std::string &json, const std::string &component,
		      std::vector<Finding> &out, std::string &err, const std::string &cpe)
{
  std::vector<std::string> want = cpe_parts(cpe);
  JVal root;
  JParser p(json);
  if(!p.Parse(root, err)) return false;
  if(root.type != JVal::Obj || root["vulnerabilities"].type != JVal::Arr) {
    err = "unexpected NVD response";
    return false;
  }
  for(const JVal &item : root["vulnerabilities"].items()) {
    const JVal &cve = item["cve"];
    Finding f;
    f.component = component;
    f.source = "NVD";
    f.id = cve["id"].str();
    if(f.id.empty()) continue;
    if(cve["vulnStatus"].str() == "Rejected") continue;
    if(!want.empty() && !nvd_affects(cve, want[3], want[4], want[5])) continue;
    for(const JVal &d : cve["descriptions"].items()) {
      if(d["lang"].str() == "en") { f.summary = one_line(d["value"].str()); break; }
    }
    const JVal &metrics = cve["metrics"];
    for(const char *key : { "cvssMetricV31", "cvssMetricV30", "cvssMetricV40", "cvssMetricV2" }) {
      const auto &list = metrics[key].items();
      if(list.empty()) continue;
      const JVal &m = list[0];
      f.cvss = m["cvssData"]["baseScore"].num();
      f.severity = m["cvssData"]["baseSeverity"].str();
      if(f.severity.empty()) f.severity = m["baseSeverity"].str();
      if(f.severity.empty()) f.severity = severity_for(f.cvss);
      break;
    }
    out.push_back(f);
  }
  return true;
}

// ------------------------------------------------------------------
// Vulnerability check
// ------------------------------------------------------------------
int CompareVersions(const std::string &a, const std::string &b)
{
  auto parts = [](const std::string &s) {
    std::vector<long> v;
    size_t i = 0;
    while(i < s.size()) {
      if(std::isdigit((unsigned char)s[i])) {
	long n = 0;
	while(i < s.size() && std::isdigit((unsigned char)s[i])) {
	  if(n < 100000000) n = n * 10 + (s[i] - '0');
	  i++;
	}
	v.push_back(n);
      }
      else if(s[i] == '.' ) i++;
      else break; // Stop at a suffix such as "-0ubuntu1" or "+dfsg"
    }
    return v;
  };
  std::vector<long> x = parts(a), y = parts(b);
  size_t n = std::max(x.size(), y.size());
  for(size_t i = 0; i < n; i++) {
    long p = i < x.size() ? x[i] : 0, q = i < y.size() ? y[i] : 0;
    if(p != q) return p < q ? -1 : 1;
  }
  return 0;
}

bool LoadBaseline(const std::string &file_name,
		  std::vector<std::pair<std::string, std::string>> &mins, std::string &err)
{
  gxConfig cfg(file_name);
  cfg.FilterComments();
  if(!cfg.Load()) {
    err = "Cannot read the baseline " + file_name;
    return false;
  }
  mins = cfg.Entries();
  return true;
}

static std::string local_time_string()
{
  std::time_t t = std::time(nullptr);
  char buf[64];
  std::tm tmv;
#if defined(_WIN32)
  localtime_s(&tmv, &t);
#else
  localtime_r(&t, &tmv);
#endif
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
  return buf;
}

VulnReport CheckVulnerabilities(const std::vector<Component> &components,
				const std::string &baseline_file, const AppSettings &settings)
{
  VulnReport r;
  r.checked_at = local_time_string();

  // Offline baseline
  std::vector<std::pair<std::string, std::string>> mins;
  std::string err;
  if(!baseline_file.empty()) {
    if(!LoadBaseline(baseline_file, mins, err)) r.errors.push_back(err);
  }
  for(const auto &c : components) {
    for(const auto &m : mins) {
      if(m.first != c.key || c.version.empty()) continue;
      if(CompareVersions(c.version, m.second) < 0) {
	Finding f;
	f.component = c.key;
	f.id = "BASELINE";
	f.summary = c.name + " " + c.version + " is older than the minimum " + m.second +
	  " in the baseline. Update it.";
	f.severity = "HIGH";
	f.source = "baseline";
	r.findings.push_back(f);
	r.below_baseline = true;
      }
    }
  }
  if(!settings.cve_online) return r;

  gxsHTTPClient http;
  http.SetTimeout(settings.tls_timeout);
  http.SetMaxBodySize(32u * 1024 * 1024);
  http.SetUserAgent(std::string("sbrowser-cve-check/") + kVersion);
  if(!settings.ca_file.empty()) http.SetCAFile(settings.ca_file);

  for(const auto &c : components) {
    gxsHTTPMessage resp;
    std::vector<Finding> found;
    if(!c.osv_ecosystem.empty() && !c.osv_package.empty() && !c.osv_version.empty()) {
      std::string body = "{\"version\":\"" + json_escape(c.osv_version) +
	"\",\"package\":{\"name\":\"" + json_escape(c.osv_package) +
	"\",\"ecosystem\":\"" + json_escape(c.osv_ecosystem) + "\"}}";
      if(http.Post("https://api.osv.dev/v1/query", body, "application/json", resp) != 0) {
	r.errors.push_back(c.name + ": OSV.dev: " + http.Error());
	continue;
      }
      if(resp.status != 200) {
	r.errors.push_back(c.name + ": OSV.dev returned " + std::to_string(resp.status));
	continue;
      }
      if(!ParseOsvResponse(resp.body, c.key, found, err)) {
	r.errors.push_back(c.name + ": OSV.dev: " + err);
	continue;
      }
    }
    else if(!c.cpe.empty()) {
      std::string url = "https://services.nvd.nist.gov/rest/json/cves/2.0?noRejected"
	"&virtualMatchString=" + gxsURL::Encode(c.cpe);
      if(http.Get(url, resp) != 0) {
	r.errors.push_back(c.name + ": NVD: " + http.Error());
	continue;
      }
      if(resp.status != 200) {
	r.errors.push_back(c.name + ": NVD returned " + std::to_string(resp.status) +
			   (resp.status == 403 || resp.status == 429 ?
			    " (rate limited; try again in a minute)" : ""));
	continue;
      }
      if(!ParseNvdResponse(resp.body, c.key, found, err, c.cpe)) {
	r.errors.push_back(c.name + ": NVD: " + err);
	continue;
      }
    }
    else continue;
    for(auto &f : found) {
      if(c.web_engine && settings.block_cvss > 0 &&
	 (f.cvss >= settings.block_cvss || (f.cvss < 0 && f.severity == "CRITICAL"))) {
	r.engine_blocked = true;
      }
      r.findings.push_back(f);
    }
  }
  return r;
}

// ------------------------------------------------------------------
// Profile packing
// ------------------------------------------------------------------
static const char kPackMagic[8] = { 'S', 'B', 'P', 'A', 'C', 'K', '1', '\n' };
static const uint64_t kPackMaxTotal = 4ull * 1024 * 1024 * 1024;
static const size_t kPackMaxEntries = 1000000;

static void put_u64(std::ostream &o, uint64_t v)
{
  unsigned char b[8];
  for(int i = 0; i < 8; i++) b[i] = (unsigned char)(v >> (8 * i));
  o.write((const char *)b, 8);
}

static bool get_u64(std::istream &in, uint64_t &v)
{
  unsigned char b[8];
  if(!in.read((char *)b, 8)) return false;
  v = 0;
  for(int i = 7; i >= 0; i--) v = (v << 8) | b[i];
  return true;
}

static bool safe_rel_path(const std::string &p)
{
  if(p.empty() || p.size() > 4096 || p[0] == '/') return false;
  size_t i = 0;
  while(i <= p.size()) {
    size_t j = p.find('/', i);
    if(j == std::string::npos) j = p.size();
    std::string part = p.substr(i, j - i);
    if(part.empty() || part == "." || part == "..") return false;
    for(unsigned char c : part) {
      if(c < 0x20 || c == 0x7f || c == '\\' || c == ':') return false;
    }
    i = j + 1;
  }
  return true;
}

bool PackFolder(const std::string &dir, const std::string &out_file, std::string &err)
{
  std::error_code ec;
  if(!fs::is_directory(dir, ec)) {
    err = dir + " is not a folder";
    return false;
  }
  std::ofstream out(out_file, std::ios::out | std::ios::binary | std::ios::trunc);
  if(!out) {
    err = "Cannot write " + out_file;
    return false;
  }
  restrict_permissions(out_file, false);
  out.write(kPackMagic, sizeof(kPackMagic));
  uint64_t total = 0;
  size_t entries = 0;
  fs::path base(dir);
  std::vector<char> buf(1 << 16);
  for(auto it = fs::recursive_directory_iterator(base, fs::directory_options::skip_permission_denied, ec);
      it != fs::recursive_directory_iterator(); it.increment(ec)) {
    if(ec) break;
    const auto &entry = *it;
    if(entry.is_symlink(ec)) {
      if(entry.is_directory(ec)) it.disable_recursion_pending();
      continue;
    }
    std::string rel = fs::relative(entry.path(), base, ec).generic_string();
    if(ec || !safe_rel_path(rel)) continue;
    if(++entries > kPackMaxEntries) {
      err = "Too many files in the profile";
      return false;
    }
    if(entry.is_directory(ec)) {
      out.put('D');
      put_u64(out, rel.size());
      out.write(rel.data(), (std::streamsize)rel.size());
    }
    else if(entry.is_regular_file(ec)) {
      std::ifstream in(entry.path(), std::ios::in | std::ios::binary);
      if(!in) continue; // A file removed while packing
      uint64_t size = entry.file_size(ec);
      if(ec) continue;
      total += size;
      if(total > kPackMaxTotal) {
	err = "The profile is larger than 4 GB";
	return false;
      }
      out.put('F');
      put_u64(out, rel.size());
      out.write(rel.data(), (std::streamsize)rel.size());
      put_u64(out, size);
      uint64_t left = size;
      while(left > 0) {
	size_t n = (size_t)std::min<uint64_t>(left, buf.size());
	if(!in.read(buf.data(), (std::streamsize)n)) {
	  // Shorter than its size: pad with zeros so the stream stays whole
	  size_t got = (size_t)in.gcount();
	  std::fill(buf.begin() + (long)got, buf.begin() + (long)n, 0);
	}
	out.write(buf.data(), (std::streamsize)n);
	left -= n;
      }
    }
  }
  out.put('E');
  out.flush();
  if(!out) {
    err = "Cannot write " + out_file;
    return false;
  }
  return true;
}

bool UnpackFolder(const std::string &in_file, const std::string &dir, std::string &err)
{
  std::error_code ec;
  if(!fs::is_directory(dir, ec) || !fs::is_empty(dir, ec)) {
    err = dir + " must be an empty folder";
    return false;
  }
  std::ifstream in(in_file, std::ios::in | std::ios::binary);
  if(!in) {
    err = "Cannot read " + in_file;
    return false;
  }
  char magic[8];
  if(!in.read(magic, 8) || memcmp(magic, kPackMagic, 8) != 0) {
    err = "Not a saved browser profile";
    return false;
  }
  fs::path base(dir);
  uint64_t total = 0;
  size_t entries = 0;
  std::vector<char> buf(1 << 16);
  for(;;) {
    int type = in.get();
    if(type == 'E') return true;
    if(type != 'D' && type != 'F') {
      err = "The saved profile is damaged";
      return false;
    }
    if(++entries > kPackMaxEntries) {
      err = "The saved profile has too many files";
      return false;
    }
    uint64_t len;
    if(!get_u64(in, len) || len == 0 || len > 4096) {
      err = "The saved profile is damaged";
      return false;
    }
    std::string rel((size_t)len, '\0');
    if(!in.read(&rel[0], (std::streamsize)len) || !safe_rel_path(rel)) {
      err = "The saved profile has a file name that is not allowed";
      return false;
    }
    fs::path target = base / fs::path(rel);
    if(type == 'D') {
      fs::create_directories(target, ec);
      restrict_permissions(target.string(), true);
      continue;
    }
    uint64_t size;
    if(!get_u64(in, size) || size > kPackMaxTotal || (total += size) > kPackMaxTotal) {
      err = "The saved profile is too large";
      return false;
    }
    fs::create_directories(target.parent_path(), ec);
    // A name already taken by a folder, or a link planted by an earlier
    // entry, is refused: only new regular files are written
    if(fs::exists(fs::symlink_status(target, ec))) {
      err = "The saved profile lists " + rel + " twice";
      return false;
    }
    std::ofstream out(target, std::ios::out | std::ios::binary | std::ios::trunc);
    if(!out) {
      err = "Cannot write " + target.string();
      return false;
    }
    restrict_permissions(target.string(), false);
    uint64_t left = size;
    while(left > 0) {
      size_t n = (size_t)std::min<uint64_t>(left, buf.size());
      if(!in.read(buf.data(), (std::streamsize)n)) {
	err = "The saved profile is cut short";
	return false;
      }
      out.write(buf.data(), (std::streamsize)n);
      left -= n;
    }
    if(!out) {
      err = "Cannot write " + target.string();
      return false;
    }
  }
}

void WipeFolder(const std::string &dir)
{
  std::error_code ec;
  if(dir.empty() || !fs::is_directory(fs::symlink_status(dir, ec))) return;
  std::vector<char> zeros(1 << 16, 0);
  for(auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
      it != fs::recursive_directory_iterator(); it.increment(ec)) {
    if(ec) break;
    if(it->is_symlink(ec)) {
      if(it->is_directory(ec)) it.disable_recursion_pending();
      continue;
    }
    if(!it->is_regular_file(ec)) continue;
    uint64_t size = it->file_size(ec);
    if(ec) continue;
    std::fstream f(it->path(), std::ios::in | std::ios::out | std::ios::binary);
    if(!f) continue;
    for(uint64_t left = size; left > 0;) {
      size_t n = (size_t)std::min<uint64_t>(left, zeros.size());
      f.write(zeros.data(), (std::streamsize)n);
      left -= n;
    }
    f.flush();
  }
  fs::remove_all(dir, ec);
}

// ------------------------------------------------------------------
// Audit log
// ------------------------------------------------------------------
static std::mutex audit_mtx;
static LogFile *audit_log = nullptr;

bool AuditOpen(const std::string &file_name)
{
  std::lock_guard<std::mutex> lock(audit_mtx);
  if(audit_log) return true;
  audit_log = new LogFile;
  if(!audit_log->Open(file_name)) {
    delete audit_log;
    audit_log = nullptr;
    return false;
  }
  restrict_permissions(file_name, false);
  return true;
}

void Audit(const std::string &site_id, const std::string &message)
{
  std::lock_guard<std::mutex> lock(audit_mtx);
  if(!audit_log) return;
  std::string line = "[" + (site_id.empty() ? std::string("launcher") : site_id) + "] " +
    one_line(message, 1000);
  audit_log->WriteLine(line);
  audit_log->Flush();
}

void AuditClose()
{
  std::lock_guard<std::mutex> lock(audit_mtx);
  if(audit_log) {
    audit_log->Close();
    delete audit_log;
    audit_log = nullptr;
  }
}

} // namespace sbpolicy
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
