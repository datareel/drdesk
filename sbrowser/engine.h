// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: engine.h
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

The web engine behind wxWebView: WebKitGTK on Linux, WebView2 (Edge)
on Windows. wxWebView covers navigation; the settings that make the
browser stricter than a standard one need the engine's own API, which
this module wraps:

  WebKitGTK  developer tools, JavaScript, clipboard, WebRTC, media,
             fullscreen and file URL settings; permission requests;
             download refusal; a navigation and response check on every
             frame and redirect; the certificate of the engine's own
             connection for pinning; cookies kept only in keep-all mode
  WebView2   dev tools, context menus, accelerator keys, password and
             form autofill, SmartScreen, permission requests, downloads,
             certificate errors (always cancelled), frame navigation,
             cookie deletion
*/
// ----------------------------------------------------------- //
#ifndef __SB_ENGINE_HPP__
#define __SB_ENGINE_HPP__

#include "sbapp.h"

namespace sbengine {

// The backend this build uses, and whether it is there. The Internet
// Explorer backend of wxWidgets on Windows is never used.
wxString BackendName();
bool BackendAvailable(wxString &why);

// Creates the web view (nothing loaded yet)
wxWebView *CreateWebView(wxWindow *parent, wxWindowID id,
			 const sbpolicy::SiteProfile &p);

// True once the engine object exists (WebView2 starts asynchronously)
bool NativeReady(wxWebView *web);

// Applies the profile to the engine; frame receives the engine events
void Harden(wxWebView *web, SiteFrame *frame);

// Called before the frame is destroyed
void Detach(wxWebView *web, SiteFrame *frame);

// keep-site-data: delete the cookies (WebView2; WebKitGTK keeps
// cookies in memory only unless the profile keeps everything)
void ClearCookies(wxWebView *web);

// Runs a script of the browser's own (the sign-in fill) in the page
// through the engine's API, not wxWebView::RunScript, which wraps it in
// eval() and so is refused by pages whose Content Security Policy has
// no 'unsafe-eval'. WebKitGTK runs it in a world of its own (the page's
// scripts cannot see its variables). done gets the script's string
// result, or ran = false, later on the main thread; it is not called if
// the frame has closed. The engine keeps its own copy of js.
void RunPageScript(wxWebView *web, const std::string &js, SiteFrame *frame,
		   std::function<void(bool ran, const wxString &result)> done);

// Upstream engine version ("2.52.6", "142.0.3595.53"), empty if unknown
std::string EngineVersion();

// Windows: keep the window out of screenshots and screen sharing
void ProtectWindow(wxTopLevelWindow *win, bool block_capture);

// Seconds since the last input anywhere in the session (Windows), or
// -1 where only this program's own input is known
long SystemIdleSeconds();

} // namespace sbengine

#endif // __SB_ENGINE_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
