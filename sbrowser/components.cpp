// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: components.cpp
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

The browser's component inventory for the CVE check: the web engine,
the TLS libraries, wxWidgets, DataReel and sbpolicy, with their
versions.

On Linux each shared library is mapped to the distribution package
that installed it (dpkg or rpm, run without a shell from /usr/bin), so
OSV.dev can be asked about that exact package version: distributions
backport security fixes without changing the upstream version, and a
lookup by upstream version alone would list fixed CVEs. Where there is
no package (a library built by hand, and Windows), the NVD is asked by
CPE name and upstream version.
*/
// ----------------------------------------------------------- //

#include "sbapp.h"
#include "engine.h"
#include "sbtools.h"

#include <wx/filename.h>
#include <wx/textfile.h>
#include <wx/tokenzr.h>
#include <wx/versioninfo.h>

#if !defined(__WINDOWS__)
#include <dlfcn.h>
#include <link.h>
#include <openssl/crypto.h>
#endif

namespace {

struct Distro {
  wxString id, version_id, osv_ecosystem;
  bool deb = false, rpm = false;
};

Distro read_os_release()
{
  Distro d;
#if !defined(__WINDOWS__)
  wxTextFile f;
  if(!wxFileName::FileExists("/etc/os-release") || !f.Open("/etc/os-release")) return d;
  for(wxString line = f.GetFirstLine(); !f.Eof(); line = f.GetNextLine()) {
    wxString key = line.BeforeFirst('='), value = line.AfterFirst('=');
    value.Replace("\"", "");
    if(key == "ID") d.id = value;
    else if(key == "VERSION_ID") d.version_id = value;
  }
  wxString major = d.version_id.BeforeFirst('.');
  if(d.id == "ubuntu") {
    d.deb = true;
    // LTS releases are YY.04 in even years
    long yy = 0;
    d.version_id.BeforeFirst('.').ToLong(&yy);
    bool lts = d.version_id.EndsWith(".04") && yy % 2 == 0;
    d.osv_ecosystem = "Ubuntu:" + d.version_id + (lts ? ":LTS" : "");
  }
  else if(d.id == "debian") { d.deb = true; d.osv_ecosystem = "Debian:" + major; }
  else if(d.id == "almalinux") { d.rpm = true; d.osv_ecosystem = "AlmaLinux:" + major; }
  else if(d.id == "rocky") { d.rpm = true; d.osv_ecosystem = "Rocky Linux:" + major; }
  else if(d.id == "rhel" || d.id == "centos" || d.id == "fedora" || d.id == "ol") {
    d.rpm = true; // No OSV.dev ecosystem used: upstream CPE lookups
  }
#endif
  return d;
}

#if !defined(__WINDOWS__)
// Paths of the libraries loaded in this process
int collect_lib(struct dl_phdr_info *info, size_t, void *data)
{
  auto *v = static_cast<std::vector<std::string> *>(data);
  if(info->dlpi_name && *info->dlpi_name) v->push_back(info->dlpi_name);
  return 0;
}

std::string loaded_library(const char *name_part)
{
  std::vector<std::string> libs;
  dl_iterate_phdr(collect_lib, &libs);
  for(const auto &l : libs) if(l.find(name_part) != std::string::npos) return l;
  return std::string();
}

// A library used by the engine's own processes (network, web content),
// not loaded here: looked for in the system library folders
std::string system_library(const char *soname)
{
  static const char *dirs[] = { "/usr/lib/x86_64-linux-gnu", "/usr/lib/aarch64-linux-gnu",
				"/usr/lib64", "/usr/lib", "/lib64", "/lib/x86_64-linux-gnu", nullptr };
  for(int i = 0; dirs[i]; i++) {
    std::string p = std::string(dirs[i]) + "/" + soname;
    if(wxFileName::FileExists(p)) return p;
  }
  return std::string();
}

// Source package and full version of the package that owns path
bool owning_package(const Distro &d, const std::string &path, std::string &pkg,
		    std::string &version)
{
  if(path.empty()) return false;
  sbtools::ProcResult r;
  if(d.deb && wxFileName::FileExists("/usr/bin/dpkg-query")) {
    // usrmerge: dpkg may list /lib or /usr/lib
    std::vector<std::string> tries = { path };
    if(path.compare(0, 5, "/lib/") == 0) tries.push_back("/usr" + path);
    if(path.compare(0, 9, "/usr/lib/") == 0) tries.push_back(path.substr(4));
    for(const auto &p : tries) {
      if(!sbtools::RunTool("/usr/bin/dpkg-query", { "-S", FromStd(p) }, "", r, wxString(), 20) ||
	 r.exit_code != 0) continue;
      std::string bin = r.out.substr(0, r.out.find(':'));
      if(bin.empty()) continue;
      if(!sbtools::RunTool("/usr/bin/dpkg-query",
			   { "-W", "-f=${source:Package}\t${source:Version}", FromStd(bin) },
			   "", r, wxString(), 20) || r.exit_code != 0) continue;
      size_t tab = r.out.find('\t');
      if(tab == std::string::npos) continue;
      pkg = r.out.substr(0, tab);
      version = r.out.substr(tab + 1);
      while(!version.empty() && (version.back() == '\n' || version.back() == ' ')) version.pop_back();
      return !pkg.empty() && !version.empty();
    }
  }
  if(d.rpm && wxFileName::FileExists("/usr/bin/rpm")) {
    if(sbtools::RunTool("/usr/bin/rpm",
			{ "-qf", "--qf", "%{SOURCERPM}\t%{EPOCHNUM}:%{VERSION}-%{RELEASE}\n", FromStd(path) },
			"", r, wxString(), 20) && r.exit_code == 0) {
      std::string line = r.out.substr(0, r.out.find('\n'));
      size_t tab = line.find('\t');
      if(tab == std::string::npos) return false;
      std::string srpm = line.substr(0, tab); // name-version-release.src.rpm
      version = line.substr(tab + 1);
      if(version.compare(0, 2, "0:") == 0) version = version.substr(2);
      // Drop "-version-release.src.rpm"
      size_t p1 = srpm.rfind('-');
      size_t p2 = p1 == std::string::npos ? p1 : srpm.rfind('-', p1 - 1);
      if(p2 == std::string::npos) return false;
      pkg = srpm.substr(0, p2);
      return true;
    }
  }
  return false;
}
#endif

sbpolicy::Component make(const char *key, const wxString &name, const std::string &version,
			 const char *cpe_vendor_product)
{
  sbpolicy::Component c;
  c.key = key;
  c.name = ToStd(name);
  c.version = version;
  if(cpe_vendor_product && !version.empty()) {
    c.cpe = std::string("cpe:2.3:a:") + cpe_vendor_product + ":" + version + ":*:*:*:*:*:*:*";
  }
  return c;
}

} // namespace

std::vector<sbpolicy::Component> CollectComponents()
{
  std::vector<sbpolicy::Component> out;
  Distro d = read_os_release();

  // Web engine
  std::string engine = sbengine::EngineVersion();
#if defined(__WINDOWS__)
  sbpolicy::Component eng = make("webview2", "Microsoft Edge WebView2 Runtime", engine,
				 "microsoft:edge_chromium");
#else
  sbpolicy::Component eng = make("webkitgtk", "WebKitGTK", engine, "webkitgtk:webkitgtk");
#endif
  eng.web_engine = true;
  out.push_back(eng);

#if !defined(__WINDOWS__)
  // OpenSSL (DataReel's TLS) and the engine's own TLS and network stack
  {
    std::string v = OpenSSL_version(OPENSSL_VERSION); // "OpenSSL 3.0.13 30 Jan 2024"
    std::string num;
    if(v.compare(0, 8, "OpenSSL ") == 0) num = v.substr(8, v.find(' ', 8) - 8);
    out.push_back(make("openssl", "OpenSSL (DataReel TLS)", num, "openssl:openssl"));
  }
  out.push_back(make("gnutls", "GnuTLS (web engine TLS)", "", nullptr));
  out.push_back(make("libsoup", "libsoup (web engine network)", "", nullptr));
  out.push_back(make("gstreamer", "GStreamer (web engine media)", "", nullptr));
#else
  {
    // Schannel is part of Windows and is patched by Windows Update
    sbpolicy::Component c;
    c.key = "schannel";
    c.name = "Schannel (DataReel TLS, Windows)";
    c.version = ToStd(wxGetOsDescription());
    out.push_back(c);
  }
#endif

  wxVersionInfo wxv = wxGetLibraryVersionInfo();
  out.push_back(make("wxwidgets", "wxWidgets", ToStd(wxString::Format("%d.%d.%d",
	  wxv.GetMajor(), wxv.GetMinor(), wxv.GetMicro())), "wxwidgets:wxwidgets"));
  {
    sbpolicy::Component c;
    c.key = "datareel";
    c.name = "DataReel (built with)";
    c.version = SB_DATAREEL_VERSION;
    out.push_back(c);
  }
  {
    sbpolicy::Component c;
    c.key = "sbpolicy";
    c.name = "sbpolicy (security policy library)";
    c.version = sbpolicy::Version();
    out.push_back(c);
  }

#if !defined(__WINDOWS__)
  // Distribution packages for OSV.dev
  struct Lib { const char *key; std::string path; };
  std::vector<Lib> libs = {
    { "webkitgtk", loaded_library("libwebkit2gtk") },
    { "openssl", loaded_library("libssl.so") },
    { "gnutls", system_library("libgnutls.so.30") },
    { "libsoup", system_library("libsoup-3.0.so.0") },
    { "gstreamer", system_library("libgstreamer-1.0.so.0") },
    { "wxwidgets", loaded_library("libwx_gtk3u_webview") },
  };
  for(auto &lib : libs) {
    for(auto &c : out) {
      if(c.key != lib.key) continue;
      std::string pkg, ver;
      if(owning_package(d, lib.path, pkg, ver)) {
	c.name += " [" + pkg + " " + ver + "]";
	if(c.version.empty()) c.version = ver;
	if(!d.osv_ecosystem.IsEmpty()) {
	  c.osv_ecosystem = ToStd(d.osv_ecosystem);
	  c.osv_package = pkg;
	  c.osv_version = ver;
	}
      }
      else if(c.version.empty() && !lib.path.empty()) {
	c.name += " [not from a package]";
      }
    }
  }
#endif
  return out;
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
