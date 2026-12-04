// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: sbenv.h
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

Environment variables the secure browser never passes on. Each one
can load other code into the browser or its web engine, open a
remote debugging port, or turn off an engine protection. The guard
(sbrowser) removes them before it starts sbrowser-app, and
sbrowser-app removes them again at startup and from the environment
of every site process, so running sbrowser-app directly is covered
for everything that is read after main() starts.

Header only: the guard must not link the libraries it checks.
*/
// ----------------------------------------------------------- //
#ifndef __SB_ENV_HPP__
#define __SB_ENV_HPP__

namespace sbenv {

// Exact names
static const char *const kBlockedEnv[] = {
  // Dynamic loader: preload, audit and search path overrides
  "LD_PRELOAD", "LD_AUDIT", "LD_LIBRARY_PATH", "LD_DEBUG",
  "LD_DEBUG_OUTPUT", "LD_PROFILE", "LD_ORIGIN_PATH",
  // GTK and GLib modules and plugin paths
  "GTK_MODULES", "GTK3_MODULES", "GTK_PATH", "GTK_IM_MODULE_FILE",
  "GIO_EXTRA_MODULES", "GIO_MODULE_DIR", "GDK_PIXBUF_MODULE_FILE",
  "GDK_PIXBUF_MODULEDIR", "GTK_EXE_PREFIX", "GTK_DATA_PREFIX",
  // GStreamer plugins (WebKitGTK media)
  "GST_PLUGIN_PATH", "GST_PLUGIN_PATH_1_0", "GST_PLUGIN_SYSTEM_PATH",
  "GST_PLUGIN_SYSTEM_PATH_1_0", "GST_PLUGIN_SCANNER",
  "GST_PLUGIN_SCANNER_1_0", "GST_REGISTRY", "GST_REGISTRY_1_0",
  // WebKitGTK: other web process binaries, remote inspector, no sandbox
  "WEBKIT_EXEC_PATH", "WEBKIT_INJECTED_BUNDLE_PATH",
  "WEBKIT_INSPECTOR_SERVER", "WEBKIT_INSPECTOR_HTTP_SERVER",
  "WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS",
  "WEBKIT_FORCE_SANDBOX", "WEBKIT_DEBUG",
  // GTK inspector
  "GTK_DEBUG", "GOBJECT_DEBUG",
  // OpenSSL: engines, providers and other configuration files
  "OPENSSL_CONF", "OPENSSL_ENGINES", "OPENSSL_MODULES",
  "SSLKEYLOGFILE", "SSL_CERT_FILE", "SSL_CERT_DIR",
  // WebView2: other browser binaries, extra command line arguments
  // (such as --remote-debugging-port) and script debugging
  "WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS",
  "WEBVIEW2_BROWSER_EXECUTABLE_FOLDER",
  "WEBVIEW2_RELEASE_CHANNEL_PREFERENCE",
  "WEBVIEW2_PIPE_FOR_SCRIPT_DEBUGGER",
  "WEBVIEW2_WAIT_FOR_SCRIPT_DEBUGGER",
  "WEBVIEW2_USER_DATA_FOLDER", // set by the launcher for each site
  // Windows .NET and COM profilers inject DLLs
  "COR_ENABLE_PROFILING", "COR_PROFILER", "COR_PROFILER_PATH",
  "CORECLR_ENABLE_PROFILING", "CORECLR_PROFILER",
  "CORECLR_PROFILER_PATH",
  nullptr
};

// True if the variable name is one the browser removes
inline bool IsBlockedEnv(const char *name)
{
  if(!name) return false;
  for(int i = 0; kBlockedEnv[i]; i++) {
    const char *a = kBlockedEnv[i];
    const char *b = name;
    // Windows environment names are not case sensitive
    while(*a && *b) {
      char ca = *a, cb = *b;
      if(cb >= 'a' && cb <= 'z') cb = (char)(cb - 'a' + 'A');
      if(ca != cb) break;
      a++; b++;
    }
    if(*a == 0 && *b == 0) return true;
  }
  return false;
}

// Variables that only make the program refuse to start: their effect
// (loading code into this process) has already happened by the time
// main() runs, so removing them is not enough.
static const char *const kRefuseEnv[] = {
  "LD_PRELOAD", "LD_AUDIT", "LD_LIBRARY_PATH", nullptr
};

} // namespace sbenv

#endif // __SB_ENV_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
