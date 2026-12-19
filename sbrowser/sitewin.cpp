// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: sitewin.cpp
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

The site window: one site in its own process. Nothing loads until
the web engine is hardened and, when the profile asks for it, the
DataReel TLS check has passed. Every main frame navigation is checked
against the site's host allowlist; the engine code checks frames and
redirects. There is no address bar: the window can only show the
site's own hosts.
*/
// ----------------------------------------------------------- //

#include "sbapp.h"
#include "engine.h"
#include "sbtools.h"

#include <wx/clipbrd.h>
#include <wx/filename.h>
#include <wx/toolbar.h>
#include <wx/artprov.h>
#include <wx/uri.h>
#include <wx/file.h>
#include <wx/textdlg.h>

#include <algorithm>
#include <mutex>

namespace {
// The TLS check thread reports to the window through this pointer,
// which is cleared when the window closes
std::mutex g_siteMtx;
SiteFrame *g_site = nullptr;

// Warning shown this many seconds before the idle sign-out
const long kIdleWarnSeconds = 60;

wxString HostOf(const wxString &url)
{
  sbpolicy::SiteProfile none;
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(none, ToStd(url), true);
  return FromStd(v.host);
}

// A JavaScript string literal for s (JSON rules, plus the characters
// that end a script element or a line in older engines)
std::string JsString(const std::string &s)
{
  std::string o = "\"";
  for(unsigned char c : s) {
    switch(c) {
      case '"': o += "\\\""; break;
      case '\\': o += "\\\\"; break;
      case '<': o += "\\u003c"; break;
      case '>': o += "\\u003e"; break;
      case '&': o += "\\u0026"; break;
      case '\'': o += "\\u0027"; break;
      default:
	if(c < 0x20 || c == 0x7f) {
	  char b[8];
	  snprintf(b, sizeof(b), "\\u%04x", c);
	  o += b;
	}
	else o += (char)c;
    }
  }
  // U+2028 and U+2029 end a line in pre-ES2019 JavaScript
  size_t p;
  while((p = o.find("\xe2\x80\xa8")) != std::string::npos) o.replace(p, 3, "\\u2028");
  while((p = o.find("\xe2\x80\xa9")) != std::string::npos) o.replace(p, 3, "\\u2029");
  return o + "\"";
}
// The "Add Launcher Icon for This Page" choices
wxMenu *IconMenu(const std::string &folder)
{
  wxMenu *m = new wxMenu;
  m->Append(SB_NAV_ICON_TOP, "In &All Sites (the main folder)");
  if(!folder.empty()) m->Append(SB_NAV_ICON_FOLDER, "In \"" + FromStd(folder) + "\"");
  m->Append(SB_NAV_ICON_NEWFOLDER, "In a &New Folder...");
  return m;
}

// A site ID from a host name: "secure.chase.com" -> "secure-chase-com"
std::string IdFromHost(const std::string &host)
{
  std::string id;
  for(char c : host) {
    c = (char)tolower((unsigned char)c);
    if((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') id += c;
    else if(!id.empty() && id.back() != '-') id += '-';
    if(id.size() >= 32) break;
  }
  while(!id.empty() && id.back() == '-') id.pop_back();
  return id.empty() ? std::string("site") : id;
}
} // namespace

BEGIN_EVENT_TABLE(SiteFrame, drdeskfw::MainFrame)
  EVT_WEBVIEW_NAVIGATING(SB_WEBVIEW, SiteFrame::OnNavigating)
  EVT_WEBVIEW_NAVIGATED(SB_WEBVIEW, SiteFrame::OnNavigated)
  EVT_WEBVIEW_LOADED(SB_WEBVIEW, SiteFrame::OnLoaded)
  EVT_WEBVIEW_ERROR(SB_WEBVIEW, SiteFrame::OnError)
  EVT_WEBVIEW_NEWWINDOW(SB_WEBVIEW, SiteFrame::OnNewWindow)
  EVT_WEBVIEW_TITLE_CHANGED(SB_WEBVIEW, SiteFrame::OnTitle)
  EVT_TOOL(SB_NAV_BACK, SiteFrame::OnBack)
  EVT_TOOL(SB_NAV_FORWARD, SiteFrame::OnForward)
  EVT_TOOL(SB_NAV_RELOAD, SiteFrame::OnReloadPage)
  EVT_TOOL(SB_NAV_HOME, SiteFrame::OnHome)
  EVT_TOOL(SB_NAV_CERT, SiteFrame::OnCert)
  EVT_TOOL(SB_NAV_SIGNIN, SiteFrame::OnSignIn)
  EVT_TOOL(SB_NAV_END, SiteFrame::OnEnd)
  EVT_MENU(SB_NAV_BACK, SiteFrame::OnBack)
  EVT_MENU(SB_NAV_FORWARD, SiteFrame::OnForward)
  EVT_MENU(SB_NAV_RELOAD, SiteFrame::OnReloadPage)
  EVT_MENU(SB_NAV_HOME, SiteFrame::OnHome)
  EVT_MENU(SB_NAV_CERT, SiteFrame::OnCert)
  EVT_MENU(SB_NAV_SIGNIN, SiteFrame::OnSignIn)
  EVT_MENU(SB_NAV_END, SiteFrame::OnEnd)
  EVT_MENU(SB_NAV_COPY_URL, SiteFrame::OnCopyAddress)
  EVT_MENU(SB_NAV_FIND, SiteFrame::OnFind)
  EVT_MENU(SB_NAV_FIND_NEXT, SiteFrame::OnFindNext)
  EVT_MENU(SB_NAV_FIND_PREV, SiteFrame::OnFindNext)
  EVT_MENU(SB_NAV_ICON_TOP, SiteFrame::OnAddIcon)
  EVT_MENU(SB_NAV_ICON_FOLDER, SiteFrame::OnAddIcon)
  EVT_MENU(SB_NAV_ICON_NEWFOLDER, SiteFrame::OnAddIcon)
  EVT_TIMER(SB_TIMER_IDLE, SiteFrame::OnIdleTimer)
  EVT_TIMER(SB_TIMER_ENGINE, SiteFrame::OnEngineTimer)
  EVT_TIMER(SB_TIMER_GOTO, SiteFrame::OnGotoTimer)
  EVT_MENU_RANGE(SB_NAV_LINK_FIRST, SB_NAV_LINK_LAST, SiteFrame::OnLink)
  EVT_MENU(SB_NAV_LINK_ADD, SiteFrame::OnAddLink)
  EVT_TOOL(SB_NAV_LINKS, SiteFrame::OnLinksTool)
  EVT_MENU_RANGE(SB_NAV_RECENT_FIRST, SB_NAV_RECENT_LAST, SiteFrame::OnRecent)
  EVT_MENU(SB_NAV_RECENT_CLEAR, SiteFrame::OnRecentClear)
  EVT_TOOL(SB_NAV_RECENT, SiteFrame::OnRecentTool)
  EVT_CLOSE(SiteFrame::OnClose)
END_EVENT_TABLE()

SiteFrame::SiteFrame(drdeskfw::ProgramConfig *cfg, const sbpolicy::SiteProfile &p,
		     const wxString &profile_dir)
  : drdeskfw::MainFrame(cfg), site(p), profileDir(profile_dir),
    idleTimer(this, SB_TIMER_IDLE), engineTimer(this, SB_TIMER_ENGINE),
    gotoTimer(this, SB_TIMER_GOTO)
{
  SetTitle(FromStd(site.name) + " - " + config->ProgramName);
  SetSize(FromDIP(wxSize(1200, 860)));
  std::lock_guard<std::mutex> lock(g_siteMtx);
  g_site = this;
}

SiteFrame::~SiteFrame()
{
  std::lock_guard<std::mutex> lock(g_siteMtx);
  if(g_site == this) g_site = nullptr;
}

wxString SiteFrame::GetAboutText()
{
  return config->ProgramName + " " + config->VersionString + "\n\n"
    "Site: " + FromStd(site.name) + "\n"
    "Storage: " + FromStd(sbpolicy::StorageModeName(site.storage)) +
    (sbpolicy::SiteDataEncrypted(site, g_settings) ? " (fcrypt encrypted at rest)" : "") + "\n"
    "Web engine: " + sbengine::BackendName() + " " + FromStd(sbengine::EngineVersion()) + "\n"
    "Security policy library: sbpolicy " + FromStd(sbpolicy::Version()) + "\n"
    "DataReel " SB_DATAREEL_VERSION "\n"
    "wxWidgets " + wxString(wxVERSION_NUM_DOT_STRING);
}

void SiteFrame::AddMenus(wxMenuBar *menuBar)
{
  wxMenu *m = new wxMenu;
  m->Append(SB_NAV_BACK, "&Back\tAlt+Left");
  m->Append(SB_NAV_FORWARD, "&Forward\tAlt+Right");
  m->Append(SB_NAV_RELOAD, "&Reload\tF5");
  m->Append(SB_NAV_HOME, "&Home\tAlt+Home");
  m->AppendSeparator();
  m->Append(SB_NAV_CERT, "&Certificate...", "The site's certificate, checked by DataReel");
  m->Append(SB_NAV_COPY_URL, "Copy &Address\tCtrl+Shift+C", "Copy the page's address");
  m->Append(SB_NAV_FIND, "&Find in Page...\tCtrl+F", "Find text on this page");
  m->Append(SB_NAV_FIND_NEXT, "Find &Next\tF3");
  m->Append(SB_NAV_FIND_PREV, "Find &Previous\tShift+F3");
  if(!g_settings.lock_sites) {
    m->AppendSubMenu(IconMenu(site.folder), "Add &Launcher Icon for This Page",
		     "A new launcher icon that opens this page");
  }
  if(!g_loginPass.empty() || !site.epdb_database.empty()) {
    m->Append(SB_NAV_SIGNIN, "&Sign In\tCtrl+Shift+L",
	      "Fill the sign-in form from the password database");
  }
  m->AppendSeparator();
  m->Append(SB_NAV_END, "&End Session\tCtrl+Shift+Q", "Close the site and remove its session");
  menuBar->Append(m, "&Site");
  linksMenu = new wxMenu;
  FillLinksMenu(linksMenu);
  menuBar->Append(linksMenu, "&Links");
  if(site.recent_pages > 0) {
    recent = sbpolicy::LoadRecentPages(site, ToStd(sbpolicy::RecentFileName(ToStd(profileDir))));
    recentMenu = new wxMenu;
    FillRecentMenu(recentMenu);
    menuBar->Append(recentMenu, "&Recent");
  }
}

// --------------------------------------------------------------
// Recent pages (12/04/2026)
// --------------------------------------------------------------
// The site's last pages on its recent paths (Claude Code sessions,
// conversations), newest first, kept in the site's data folder: with
// keep-site-data or keep-all they are there after the window closes
// or the computer restarts, encrypted with the rest of the site's
// data while the site is closed. Only the address without its query
// and fragment, and the page title, are kept; nothing goes to the
// audit log.
void SiteFrame::FillRecentMenu(wxMenu *m)
{
  for(size_t i = 0; i < recent.size() && i < (size_t)sbpolicy::kMaxRecentPages; i++) {
    wxString name = FromStd(recent[i].title);
    if(name.IsEmpty()) name = FromStd(recent[i].url);
    if(name.length() > 70) name = name.Left(67) + "...";
    name.Replace("&", "&&");
    m->Append(SB_NAV_RECENT_FIRST + (int)i, name, FromStd(recent[i].url));
  }
  if(recent.empty()) m->Append(wxID_ANY, "(No recent pages)")->Enable(false);
  else {
    m->AppendSeparator();
    m->Append(SB_NAV_RECENT_CLEAR, "&Clear Recent Pages", "Forget the pages in this list");
  }
}

void SiteFrame::RebuildRecent()
{
  if(!recentMenu) return;
  while(recentMenu->GetMenuItemCount() > 0) {
    recentMenu->Destroy(recentMenu->FindItemByPosition(0));
  }
  FillRecentMenu(recentMenu);
}

void SiteFrame::NoteRecentPage()
// Called when a page loads, its title changes, and once a second:
// single page sites (claude.ai) change the address without a load
{
  if(site.recent_pages <= 0 || !web || !startLoaded || closeStarted || !PageTrusted()) return;
  std::string url = ToStd(web->GetCurrentURL());
  std::string title = ToStd(pageTitle);
  if(url == recentUrl && title == recentTitle) return;
  recentUrl = url;
  recentTitle = title;
  if(!sbpolicy::AddRecentPage(site, recent, url, title, (int64_t)wxGetUTCTime())) return;
  std::string err;
  sbpolicy::SaveRecentPages(sbpolicy::RecentFileName(ToStd(profileDir)), recent, err);
  RebuildRecent();
}

void SiteFrame::OnRecent(wxCommandEvent &event)
{
  int index = event.GetId() - SB_NAV_RECENT_FIRST;
  if(index < 0 || index >= (int)recent.size() || !web) return;
  if(!startLoaded || closeStarted || pinFailed) return;
  std::string url = recent[index].url;
  // Checked again: the list came from a file
  if(sbpolicy::RecentPageUrl(site, url) != url) return;
  sbpolicy::Audit(site.id, "recent page on " + sbpolicy::CheckNavigation(site, url, true).host);
  web->LoadURL(FromStd(url));
}

void SiteFrame::OnRecentTool(wxCommandEvent &)
{
  wxMenu m;
  FillRecentMenu(&m);
  PopupMenu(&m);
}

void SiteFrame::OnRecentClear(wxCommandEvent &)
{
  recent.clear();
  std::string err;
  sbpolicy::SaveRecentPages(sbpolicy::RecentFileName(ToStd(profileDir)), recent, err);
  RebuildRecent();
}

// --------------------------------------------------------------
// Find in page (12/05/2026)
// --------------------------------------------------------------
// The engine's own search (wxWebView::Find): the matches are
// highlighted in the page, and nothing is sent anywhere.
void SiteFrame::OnFind(wxCommandEvent &)
{
  if(!findBar || !web) return;
  if(!findBar->IsShown()) {
    findBar->Show();
    findBar->GetParent()->Layout();
  }
  findText->SetFocus();
  findText->SelectAll();
  if(!findText->IsEmpty()) FindText(false, false);
}

void SiteFrame::OnFindNext(wxCommandEvent &event)
{
  if(!findBar || findText->IsEmpty()) {
    wxCommandEvent e;
    OnFind(e);
    return;
  }
  if(!findBar->IsShown()) {
    findBar->Show();
    findBar->GetParent()->Layout();
  }
  FindText(event.GetId() == SB_NAV_FIND_PREV, true);
}

void SiteFrame::FindText(bool backwards, bool again)
// again: the next match of the same text; otherwise a new search
{
  if(!web || !findText) return;
  wxString text = findText->GetValue();
  if(text.IsEmpty()) {
    web->Find(wxEmptyString); // Clears the highlight
    findCount->SetLabel(wxEmptyString);
    return;
  }
  if(!again) web->Find(wxEmptyString); // Start again from the top
  int flags = wxWEBVIEW_FIND_WRAP | wxWEBVIEW_FIND_HIGHLIGHT_RESULT;
  if(backwards) flags |= wxWEBVIEW_FIND_BACKWARDS;
  if(findCase->GetValue()) flags |= wxWEBVIEW_FIND_MATCH_CASE;
  long n = web->Find(text, flags);
  // WebKitGTK counts the matches after Find returns, so a count of 0
  // is not trusted: the highlight in the page shows what was found
  findCount->SetLabel(n > 0 ? wxString::Format(n == 1 ? "1 match" : "%ld matches", n) :
		      wxString());
  findBar->Layout();
}

void SiteFrame::CloseFind()
{
  if(!findBar || !findBar->IsShown()) return;
  if(web) web->Find(wxEmptyString);
  findBar->Hide();
  findBar->GetParent()->Layout();
  if(web) web->SetFocus();
}

void SiteFrame::AddHelpMenuItems(wxMenu *menu)
{
  AddHelpItem(this, menu);
}

void SiteFrame::FillLinksMenu(wxMenu *m)
{
  for(size_t i = 0; i < site.links.size() && i < (size_t)sbpolicy::kMaxSiteLinks; i++) {
    wxString name = FromStd(site.links[i].name);
    name.Replace("&", "&&");
    m->Append(SB_NAV_LINK_FIRST + (int)i, name, FromStd(site.links[i].url));
  }
  if(!g_settings.lock_sites) {
    if(!site.links.empty()) m->AppendSeparator();
    m->Append(SB_NAV_LINK_ADD, "&Add This Page to the Site's Links...",
	      "A link to this page in the Links menu, in the same session");
  }
  else if(site.links.empty()) {
    m->Append(wxID_ANY, "(No links)")->Enable(false);
  }
}

void SiteFrame::RebuildLinks()
{
  if(!linksMenu) return;
  while(linksMenu->GetMenuItemCount() > 0) {
    linksMenu->Destroy(linksMenu->FindItemByPosition(0));
  }
  FillLinksMenu(linksMenu);
}

void SiteFrame::CreateFrameWindows()
{
  wxToolBar *tb = CreateToolBar(wxTB_HORIZONTAL | wxTB_TEXT | wxTB_NOICONS);
  tb->AddTool(SB_NAV_BACK, "Back", wxNullBitmap, "Back");
  tb->AddTool(SB_NAV_FORWARD, "Forward", wxNullBitmap, "Forward");
  tb->AddTool(SB_NAV_RELOAD, "Reload", wxNullBitmap, "Reload");
  tb->AddTool(SB_NAV_HOME, "Home", wxNullBitmap, "Start page");
  tb->AddTool(SB_NAV_LINKS, "Links", wxNullBitmap, "The site's pages, in this session");
  if(site.recent_pages > 0) {
    tb->AddTool(SB_NAV_RECENT, "Recent", wxNullBitmap, "Pages opened before, newest first");
  }
  tb->AddSeparator();
  // Read only: the lock state and, with Settings > Show the page
  // address, the address. Right click: copy it, or add a launcher icon.
  lockText = new wxTextCtrl(tb, wxID_ANY, "Checking the connection...", wxDefaultPosition,
			    FromDIP(wxSize(g_settings.show_address ? 480 : 360, -1)),
			    wxTE_READONLY | wxBORDER_NONE);
  lockText->SetBackgroundColour(tb->GetBackgroundColour());
  lockText->SetToolTip("Right click to copy the address or add a launcher icon for this page");
  lockText->Bind(wxEVT_RIGHT_DOWN, &SiteFrame::OnAddressMouse, this);
  lockText->Bind(wxEVT_CONTEXT_MENU, &SiteFrame::OnAddressContext, this);
  tb->AddControl(lockText);
  tb->AddTool(SB_NAV_CERT, "Certificate", wxNullBitmap, "The site's certificate");
  tb->AddStretchableSpace();
  if(!g_loginPass.empty() || !site.epdb_database.empty()) {
    tb->AddTool(SB_NAV_SIGNIN, "Sign in", wxNullBitmap,
		"Fill the sign-in form from the password database");
  }
  tb->AddTool(SB_NAV_END, "End session", wxNullBitmap, "Close the site and remove its session");
  tb->Realize();

  wxPanel *panel = new wxPanel(this);
  wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
  info = new wxInfoBar(panel);
  s->Add(info, 0, wxEXPAND);
  {
    // Find in page (12/05/2026)
    findBar = new wxPanel(panel);
    wxBoxSizer *fs = new wxBoxSizer(wxHORIZONTAL);
    fs->Add(new wxStaticText(findBar, wxID_ANY, "Find:"), 0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
    findText = new wxTextCtrl(findBar, wxID_ANY, wxEmptyString, wxDefaultPosition,
			      FromDIP(wxSize(260, -1)), wxTE_PROCESS_ENTER);
    fs->Add(findText, 0, wxALIGN_CENTER_VERTICAL | wxALL, 2);
    wxButton *prev = new wxButton(findBar, wxID_ANY, "Previous", wxDefaultPosition,
				  wxDefaultSize, wxBU_EXACTFIT);
    wxButton *next = new wxButton(findBar, wxID_ANY, "Next", wxDefaultPosition,
				  wxDefaultSize, wxBU_EXACTFIT);
    fs->Add(prev, 0, wxALIGN_CENTER_VERTICAL | wxALL, 2);
    fs->Add(next, 0, wxALIGN_CENTER_VERTICAL | wxALL, 2);
    findCase = new wxCheckBox(findBar, wxID_ANY, "Match case");
    fs->Add(findCase, 0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
    findCount = new wxStaticText(findBar, wxID_ANY, wxEmptyString);
    fs->Add(findCount, 1, wxALIGN_CENTER_VERTICAL | wxALL, 4);
    wxButton *close = new wxButton(findBar, wxID_ANY, "Close", wxDefaultPosition,
				   wxDefaultSize, wxBU_EXACTFIT);
    fs->Add(close, 0, wxALIGN_CENTER_VERTICAL | wxALL, 2);
    findBar->SetSizer(fs);
    findText->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { FindText(false, false); });
    findText->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent &) {
      FindText(wxGetKeyState(WXK_SHIFT), true);
    });
    findText->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent &e) {
      if(e.GetKeyCode() == WXK_ESCAPE) CloseFind();
      else e.Skip();
    });
    findCase->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) { FindText(false, false); });
    prev->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { FindText(true, true); });
    next->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { FindText(false, true); });
    close->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { CloseFind(); });
    findBar->Hide();
    s->Add(findBar, 0, wxEXPAND);
  }
  web = sbengine::CreateWebView(panel, SB_WEBVIEW, site);
  if(!web) {
    wxMessageBox("The web engine could not be started.", config->ProgramName,
		 wxOK | wxICON_ERROR, this);
    CallAfter([this]() { Close(true); });
    panel->SetSizer(s);
    return;
  }
  s->Add(web, 1, wxEXPAND);
  panel->SetSizer(s);

  sbengine::ProtectWindow(this, site.block_screen_capture);
  sbpolicy::Audit(site.id, "session started (" + std::string(sbpolicy::StorageModeName(site.storage)) +
		  (sbpolicy::SiteDataEncrypted(site, g_settings) ? ", encrypted" : "") + ")");
  SetStatusText("Starting the web engine...");

  // Both run at once: the engine starts while DataReel checks TLS
  if(site.tls_precheck) StartTlsCheck();
  else { tlsDone = true; tlsOk = true; }
  engineTimer.Start(100);
  sbtools::RemoveIfExists(sbtools::GotoFile(profileDir));
  gotoTimer.Start(1000);
  lastReload = wxGetLocalTime();
  if((site.idle_minutes > 0 && !site.keep_open) || site.reload_minutes > 0) idleTimer.Start(1000);
  if(site.keep_open) {
    sbpolicy::Audit(site.id, "kept open (no idle sign-out)" +
		    (site.reload_minutes > 0 ? ", reload every " + std::to_string(site.reload_minutes) +
		     " min" : std::string()));
  }
}

// --------------------------------------------------------------
// Start-up: engine and TLS check
// --------------------------------------------------------------
void SiteFrame::StartTlsCheck()
{
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(site, site.start_url, true);
  if(!v.allowed) {
    tlsDone = true;
    tls.error = "The start URL is not allowed: " + v.reason;
    TlsCheckDone(tls);
    return;
  }
  std::string host = v.host, ca = g_settings.ca_file;
  std::vector<std::string> pins = site.cert_pins;
  int timeout = g_settings.tls_timeout;
  SetStatusText("Checking " + FromStd(host) + " with DataReel TLS...");
  tlsThread = std::thread([host, pins, ca, timeout]() {
    sbpolicy::TlsResult r = sbpolicy::CheckTLS(host, 443, pins, ca, timeout);
    std::lock_guard<std::mutex> lock(g_siteMtx);
    if(g_site) {
      SiteFrame *f = g_site;
      f->CallAfter([f, r]() { f->TlsCheckDone(r); });
    }
  });
}

void SiteFrame::TlsCheckDone(const sbpolicy::TlsResult &r)
{
  tls = r;
  tlsDone = true;
  tlsOk = r.ok;
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(site, site.start_url, true);
  if(!r.ok) {
    sbpolicy::Audit(site.id, "TLS check failed for " + v.host + ": " + r.error);
    SetLock("Not secure: " + FromStd(v.host));
    info->ShowMessage("The site was not opened. DataReel's TLS check of " + FromStd(v.host) +
		      " failed: " + FromStd(r.error), wxICON_ERROR);
    SetStatusText("TLS check failed");
    return;
  }
  sbpolicy::Audit(site.id, "TLS check passed for " + v.host +
		  (r.pin_checked ? " (pinned)" : "") + ", " + r.fingerprint);
  if(engineReady) LoadStart();
}

void SiteFrame::OnEngineTimer(wxTimerEvent &)
{
  if(engineReady) {
    engineTimer.Stop();
    return;
  }
  if(!sbengine::NativeReady(web)) {
    // WebView2 starts asynchronously; give it 30 seconds
    if(++engineWaits > 300) {
      engineTimer.Stop();
      info->ShowMessage("The web engine did not start.", wxICON_ERROR);
    }
    return;
  }
  engineTimer.Stop();
  WaitForEngine();
}

void SiteFrame::WaitForEngine()
{
  sbengine::Harden(web, this);
  engineReady = true;
  SetStatusText("Loading " + FromStd(site.name) + "...");
  if(tlsDone && tlsOk) LoadStart();
}

void SiteFrame::LoadStart()
{
  if(startLoaded || closeStarted || pinFailed) return;
  startLoaded = true;
  web->LoadURL(FromStd(site.start_url));
}

// --------------------------------------------------------------
// Navigation
// --------------------------------------------------------------
void SiteFrame::OnNavigating(wxWebViewEvent &event)
{
  wxString url = event.GetURL();
  if(!startLoaded || pinFailed) {
    // Nothing loads before the checks (about:blank is harmless)
    if(url != "about:blank") event.Veto();
    return;
  }
#if defined(__WINDOWS__)
  // WebView2 sends this for the main frame only (frames: engine.cpp)
  bool main = true;
#else
  // WebKitGTK sends this for frames too and does not say which frame:
  // frame hosts pass here, and the engine code refuses a main frame
  // document from any host but the site's own when its response comes
  bool main = false;
#endif
  sbpolicy::Verdict v = sbpolicy::CheckNavigationOrDownload(site, ToStd(url), main);
  if(!v.allowed) {
    event.Veto();
    Blocked(FromStd(v.reason), FromStd(v.host));
  }
}

void SiteFrame::OnNewWindow(wxWebViewEvent &event)
{
  // Never a second window: allowed popups open here
  wxString url = event.GetURL();
  sbpolicy::Verdict v = sbpolicy::CheckNavigationOrDownload(site, ToStd(url), true);
  if(!site.allow_popups) {
    Blocked("pop-up windows are turned off for this site", FromStd(v.host));
    return;
  }
  if(!v.allowed) {
    Blocked(FromStd(v.reason), FromStd(v.host));
    return;
  }
  web->LoadURL(url);
}

void SiteFrame::OnNavigated(wxWebViewEvent &event)
{
  UpdateLockText(event.GetURL());
}

void SiteFrame::OnLoaded(wxWebViewEvent &event)
{
  UpdateLockText(web->GetCurrentURL());
  wxToolBar *tb = GetToolBar();
  if(tb) {
    tb->EnableTool(SB_NAV_BACK, web->CanGoBack());
    tb->EnableTool(SB_NAV_FORWARD, web->CanGoForward());
  }
  NoteRecentPage();
  event.Skip();
}

void SiteFrame::OnError(wxWebViewEvent &event)
{
  // Vetoed navigations also end here; Blocked() has said why
  if(event.GetInt() == wxWEBVIEW_NAV_ERR_USER_CANCELLED) return;
  wxString host = HostOf(event.GetURL());
  SetStatusText("Could not load " + host + ": " + event.GetString());
  if(event.GetInt() == wxWEBVIEW_NAV_ERR_CERTIFICATE) {
    info->ShowMessage("The engine refused the certificate of " + host + ".", wxICON_ERROR);
    sbpolicy::Audit(site.id, "engine certificate error for " + ToStd(host));
  }
}

void SiteFrame::OnTitle(wxWebViewEvent &event)
{
  wxString t = event.GetString();
  pageTitle = t.Left(120);
  SetTitle(PageName());
  if(!idleWarned) SetStatusText(PageName());
  NoteRecentPage();
}

wxString SiteFrame::PageName() const
// The site's name and the page's title, as in the title bar
{
  return FromStd(site.name) + (pageTitle.IsEmpty() ? wxString() : " - " + pageTitle);
}

void SiteFrame::UpdateLockText(const wxString &url)
{
  if(url.IsEmpty() || url == "about:blank") return;
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(site, ToStd(url), true);
  wxString host = FromStd(v.host);
  wxString label;
  if(!v.allowed) label = "Blocked: " + host;
  else {
    label = "Secure";
    if(!site.cert_pins.empty() && !engineFingerprint.empty()) label += " (pinned)";
    label += ": " + (g_settings.show_address ? url : host);
  }
  SetLock(label);
}

void SiteFrame::SetLock(const wxString &text)
{
  if(lockText) lockText->ChangeValue(text);
}

void SiteFrame::OnAddressMouse(wxMouseEvent &)
{
  // Not skipped: our menu instead of the text box's own
  wxContextMenuEvent ev(wxEVT_CONTEXT_MENU, lockText->GetId(), wxGetMousePosition());
  OnAddressContext(ev);
}

void SiteFrame::OnAddressContext(wxContextMenuEvent &)
{
  wxMenu m;
  m.Append(SB_NAV_COPY_URL, "&Copy Address");
  if(!g_settings.lock_sites) {
    m.AppendSeparator();
    m.Append(SB_NAV_LINK_ADD, "Add This Page to the Site's &Links...");
    m.AppendSubMenu(IconMenu(site.folder), "Add Launcher &Icon for This Page");
  }
  PopupMenu(&m);
}

void SiteFrame::OnCopyAddress(wxCommandEvent &)
{
  wxString url = web ? web->GetCurrentURL() : wxString();
  if(url.IsEmpty() || url == "about:blank") return;
  if(wxTheClipboard->Open()) {
    wxTheClipboard->SetData(new wxTextDataObject(url));
    wxTheClipboard->Close();
    SetStatusText(PageName() + "  (address copied)");
  }
}

void SiteFrame::OnAddIcon(wxCommandEvent &event)
{
  if(event.GetId() == SB_NAV_ICON_TOP) { AddLauncherIcon(std::string()); return; }
  if(event.GetId() == SB_NAV_ICON_FOLDER) { AddLauncherIcon(site.folder); return; }
  wxTextEntryDialog dlg(this, "Name of the new launcher folder:\n"
			"(\"A/B\" makes a folder inside another)", "Add Launcher Icon");
  if(dlg.ShowModal() != wxID_OK) return;
  std::string folder = ToStd(dlg.GetValue()), err;
  if(!sbpolicy::NormalizeFolder(folder, err) || folder.empty()) {
    wxMessageBox(err.empty() ? wxString("Type a folder name.") : "Folder: " + FromStd(err) + ".",
		 "Add Launcher Icon", wxOK | wxICON_ERROR, this);
    return;
  }
  AddLauncherIcon(folder);
}

void SiteFrame::AddLauncherIcon(const std::string &folder)
// A new site that opens this page: a copy of this site's settings with
// the page as its start page. The query and fragment are left out, so
// no session token from the page is written to the site file.
{
  const wxString title = "Add Launcher Icon";
  if(g_settings.lock_sites) return;
  std::string url = web ? ToStd(web->GetCurrentURL()) : std::string();
  size_t cut = url.find_first_of("?#");
  if(cut != std::string::npos) url.erase(cut);
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(site, url, true);
  if(url.compare(0, 8, "https://") != 0 || !v.allowed || v.host.empty() || !PageTrusted()) {
    wxMessageBox("This page cannot get a launcher icon: only a secure page of this site can.",
		 title, wxOK | wxICON_INFORMATION, this);
    return;
  }
  wxString page = web->GetCurrentTitle().Left(64).Strip(wxString::both);
  wxTextEntryDialog dlg(this, "Name under the new icon:", title,
			page.IsEmpty() ? FromStd(v.host) : page);
  if(dlg.ShowModal() != wxID_OK) return;
  wxString name = dlg.GetValue().Strip(wxString::both);
  if(name.IsEmpty()) return;

  sbpolicy::SiteProfile p = site;
  std::string dir = ToStd(g_paths.sitesDir), base = IdFromHost(v.host);
  p.id.clear();
  for(int n = 1; n < 1000 && p.id.empty(); n++) {
    std::string id = n == 1 ? base : base + "-" + std::to_string(n);
    if(sbpolicy::IsValidSiteId(id) &&
       !wxFileName::FileExists(FromStd(sbpolicy::SiteFileName(dir, id)))) p.id = id;
  }
  p.name = ToStd(name);
  p.start_url = url;
  p.folder = folder;
  // The sign-in is kept under the site ID: the new site has none yet
  p.vault_login = false;
  std::string err;
  if(p.id.empty() || !sbpolicy::ValidateProfile(p, err) || !sbpolicy::SaveSite(dir, p, err)) {
    wxMessageBox("The icon was not added: " + FromStd(err.empty() ? "no free site ID" : err) + ".",
		 title, wxOK | wxICON_ERROR, this);
    return;
  }
  sbpolicy::Audit(p.id, "site added from " + site.id + " (" + v.host + ")");
  wxString where = folder.empty() ? wxString("All sites") : "the folder " + FromStd(folder);
  wxString msg = "\"" + name + "\" was added to " + where + " in the launcher.";
  if(site.vault_login) {
    msg += " To sign in there automatically, save the user name and password on its "
      "Sign-in tab (Edit Site in the launcher).";
  }
  Notice(msg);
}

void SiteFrame::OnLinksTool(wxCommandEvent &)
{
  wxMenu m;
  FillLinksMenu(&m);
  PopupMenu(&m);
}

void SiteFrame::OnLink(wxCommandEvent &event)
{
  GoToLink(event.GetId() - SB_NAV_LINK_FIRST);
}

void SiteFrame::GoToLink(int index)
// Same window, same session. The link was checked against the allowed
// hosts when the site file was read; the navigation is checked again.
{
  if(index < 0 || index >= (int)site.links.size() || !web) return;
  if(!startLoaded || closeStarted || pinFailed) return;
  sbpolicy::SiteLink l = site.links[index];
  std::string err;
  if(!sbpolicy::ValidateLink(site, l, err)) return;
  sbpolicy::Audit(site.id, "link " + l.name);
  web->LoadURL(FromStd(l.url));
}

void SiteFrame::OnGotoTimer(wxTimerEvent &)
{
  NoteRecentPage();
  wxString file = sbtools::GotoFile(profileDir);
  if(!wxFileName::FileExists(file)) return;
  wxString text;
  {
    wxLogNull quiet;
    wxFile f;
    if(f.Open(file) && f.Length() < 16) f.ReadAll(&text);
  }
  sbtools::RemoveIfExists(file);
  long index = -1;
  if(!text.Strip(wxString::both).ToLong(&index)) return;
  if(IsIconized()) Iconize(false);
  Raise();
  GoToLink((int)index);
}

void SiteFrame::OnAddLink(wxCommandEvent &)
// The page shown, in this site's Links: the same checks as Add
// Launcher Icon, and the address without its query and fragment
{
  const wxString title = "Add Link";
  if(g_settings.lock_sites) return;
  std::string url = web ? ToStd(web->GetCurrentURL()) : std::string();
  size_t cut = url.find_first_of("?#");
  if(cut != std::string::npos) url.erase(cut);
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(site, url, true);
  if(url.compare(0, 8, "https://") != 0 || !v.allowed || !PageTrusted()) {
    wxMessageBox("Only a secure page of this site can be added to its links.", title,
		 wxOK | wxICON_INFORMATION, this);
    return;
  }
  // The site file as it is now (the launcher may have changed it)
  std::string dir = ToStd(g_paths.sitesDir), err;
  sbpolicy::SiteProfile saved;
  if(!sbpolicy::LoadSite(sbpolicy::SiteFileName(dir, site.id), saved, err)) {
    wxMessageBox("The link was not added: " + FromStd(err) + ".", title, wxOK | wxICON_ERROR, this);
    return;
  }
  if(saved.links.size() >= (size_t)sbpolicy::kMaxSiteLinks) {
    wxMessageBox(wxString::Format("A site can have at most %d links. Remove one in Site "
				  "settings in the launcher.", sbpolicy::kMaxSiteLinks),
		 title, wxOK | wxICON_INFORMATION, this);
    return;
  }
  wxString page = web->GetCurrentTitle().Left(40).Strip(wxString::both);
  page.Replace("|", "-");
  wxTextEntryDialog dlg(this, "Name in the Links menu:", title,
			page.IsEmpty() ? FromStd(v.host) : page);
  if(dlg.ShowModal() != wxID_OK) return;
  sbpolicy::SiteLink l{ ToStd(dlg.GetValue()), url };
  if(!sbpolicy::ValidateLink(saved, l, err)) {
    wxMessageBox("The link was not added: " + FromStd(err) + ".", title, wxOK | wxICON_ERROR, this);
    return;
  }
  saved.links.push_back(l);
  if(!sbpolicy::SaveSite(dir, saved, err)) {
    wxMessageBox("The link was not added: " + FromStd(err) + ".", title, wxOK | wxICON_ERROR, this);
    return;
  }
  site.links = saved.links;
  RebuildLinks();
  sbpolicy::Audit(site.id, "link added: " + l.name);
  Notice("\"" + FromStd(l.name) + "\" was added to the Links menu, here and on the site's "
	 "launcher icon.");
}

void SiteFrame::Blocked(const wxString &what, const wxString &host)
{
  wxString h = host.IsEmpty() ? wxString("(no host)") : host;
  sbpolicy::Audit(site.id, "blocked " + ToStd(h) + ": " + ToStd(what));
  info->ShowMessage("Blocked " + h + ": " + what +
		    ". Add the host in Site settings if it belongs to this site.",
		    wxICON_WARNING);
}

void SiteFrame::Notice(const wxString &text, int flags)
{
  info->ShowMessage(text, flags);
}

void SiteFrame::Favicon(const wxImage &icon)
// Saves the site's own icon for the launcher: only from a page of an
// allowed host that passed the certificate checks, once per session,
// re-encoded here as a small PNG
{
  if(faviconSaved || !site.site_icon || !site.icon.empty() || !icon.IsOk()) return;
  if(!startLoaded || pinFailed || !tlsOk) return;
  if(!sbpolicy::CheckNavigation(site, ToStd(web->GetCurrentURL()), true).allowed) return;
  if(icon.GetWidth() < 16 || icon.GetHeight() < 16 ||
     icon.GetWidth() > 1024 || icon.GetHeight() > 1024) return;
  wxImage img = icon.Copy();
  const int size = 64;
  double scale = std::min((double)size / img.GetWidth(), (double)size / img.GetHeight());
  if(scale < 1.0) {
    img.Rescale(std::max(1, (int)(img.GetWidth() * scale)),
		std::max(1, (int)(img.GetHeight() * scale)), wxIMAGE_QUALITY_HIGH);
  }
  wxString file = SavedSiteIconFile(site.id);
  wxString dir = wxFileName(file).GetPath();
  if(!wxFileName::DirExists(dir)) wxFileName::Mkdir(dir, 0700, wxPATH_MKDIR_FULL);
  wxString tmp = file + ".new";
  wxLogNull quiet; // A failed save only means no icon: no message box
  if(!img.SaveFile(tmp, wxBITMAP_TYPE_PNG) || !wxRenameFile(tmp, file, true)) {
    sbtools::RemoveIfExists(tmp);
    return;
  }
  faviconSaved = true;
  sbpolicy::Audit(site.id, "site icon saved");
}

void SiteFrame::EngineCertificate(const std::string &fingerprint, bool tls_errors)
{
  wxString host = HostOf(web->GetCurrentURL());
  if(tls_errors) {
    pinFailed = true;
    web->Stop();
    web->LoadURL("about:blank");
    SetLock("Not secure: " + host);
    info->ShowMessage("The engine found a problem with the certificate of " + host +
		      ". The page was closed.", wxICON_ERROR);
    sbpolicy::Audit(site.id, "engine certificate error for " + ToStd(host));
    return;
  }
  if(fingerprint.empty()) return;
  engineFingerprint = fingerprint;
  if(!site.cert_pins.empty() && !sbpolicy::PinMatches(fingerprint, site.cert_pins)) {
    // The engine's own connection presented a certificate that is not
    // pinned: a second check after DataReel's, for interception that
    // only targets the browser engine
    pinFailed = true;
    web->Stop();
    web->LoadURL("about:blank");
    SetLock("Certificate pin failed: " + host);
    info->ShowMessage("The certificate of " + host + " does not match this site's pins (" +
		      FromStd(fingerprint) + "). The page was closed. If the site changed its "
		      "certificate, check it and update the pins in Site settings.", wxICON_ERROR);
    sbpolicy::Audit(site.id, "certificate pin failed for " + ToStd(host) + ": " + fingerprint);
  }
}

// --------------------------------------------------------------
// Toolbar and menu
// --------------------------------------------------------------
void SiteFrame::OnBack(wxCommandEvent &)
{
  if(web && web->CanGoBack()) web->GoBack();
}

void SiteFrame::OnForward(wxCommandEvent &)
{
  if(web && web->CanGoForward()) web->GoForward();
}

void SiteFrame::OnReloadPage(wxCommandEvent &)
{
  if(web && startLoaded && !pinFailed) web->Reload();
}

void SiteFrame::OnHome(wxCommandEvent &)
{
  if(web && startLoaded && !pinFailed) web->LoadURL(FromStd(site.start_url));
}

void SiteFrame::OnCert(wxCommandEvent &)
{
  wxString text;
  if(!tlsDone) text = "The DataReel TLS check has not finished yet.";
  else if(!site.tls_precheck) text = "The DataReel TLS check is turned off for this site.";
  else {
    text = wxString("DataReel TLS check: ") + (tls.ok ? "passed" : "FAILED") + "\n";
    if(!tls.error.empty()) text += "Error: " + FromStd(tls.error) + "\n";
    text += "Subject: " + FromStd(tls.subject) + "\n"
      "Issuer: " + FromStd(tls.issuer) + "\n"
      "SHA-256: " + FromStd(tls.fingerprint) + "\n";
    if(!site.cert_pins.empty()) {
      text += wxString("Pinned: ") + (tls.pin_checked ? "yes, it matches" : "no match") + "\n";
    }
  }
  if(!engineFingerprint.empty()) {
    text += "\nEngine connection SHA-256: " + FromStd(engineFingerprint) + "\n";
    if(!tls.fingerprint.empty() && tls.fingerprint != engineFingerprint) {
      text += "(Different from DataReel's: the site may use several certificates.)\n";
    }
  }
  wxMessageBox(text, "Certificate - " + FromStd(site.name), wxOK | wxICON_INFORMATION, this);
}

void SiteFrame::OnSignIn(wxCommandEvent &)
{
  SignIn();
}

void SiteFrame::SignIn()
// The user name and password come from the password database (read by
// the launcher when the site opened) or, for a site set up that way,
// from another EPDB database. They are typed into the page by a
// script, only on an allowed host of this site.
{
  bool from_launcher = !g_loginPass.empty();
  if(!from_launcher && (site.epdb_database.empty() || site.epdb_record.empty())) {
    Notice("No user name and password are saved for this site. Add them in its settings, "
	   "on the Sign-in tab.");
    return;
  }
  wxString url = web->GetCurrentURL();
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(site, ToStd(url), true);
  if(!v.allowed || pinFailed || !tlsOk) {
    Notice("Sign-in is only filled in on this site's own pages.", wxICON_WARNING);
    return;
  }
  std::string user, pass;
  if(from_launcher) {
    user = g_loginUser;
    pass = g_loginPass;
  }
  else {
    std::string epdb_pw;
    if(!sbtools::AskPassword(this, "Password for the Encrypted Password Database\n" +
			     FromStd(site.epdb_database), "Sign in - " + FromStd(site.name), epdb_pw)) {
      return;
    }
    wxString err;
    bool ok;
    {
      wxBusyCursor busy;
      ok = sbtools::EpdbGetField(FromStd(site.epdb_database), FromStd(site.epdb_record),
				 "username", epdb_pw, user, err) &&
	sbtools::EpdbGetField(FromStd(site.epdb_database), FromStd(site.epdb_record),
			      "password", epdb_pw, pass, err);
    }
    sbtools::Wipe(epdb_pw);
    if(!ok) {
      sbtools::Wipe(user);
      sbtools::Wipe(pass);
      Notice("EPDB: " + err, wxICON_ERROR);
      sbpolicy::Audit(site.id, "EPDB sign-in failed");
      return;
    }
    // The page may have moved on while the password was typed
    if(web->GetCurrentURL() != url) {
      sbtools::Wipe(user);
      sbtools::Wipe(pass);
      Notice("The page changed. Choose Sign in again.", wxICON_WARNING);
      return;
    }
  }
  std::string us = site.login_user_selector.empty() ?
    "input[autocomplete=username],input[type=email],input[name*=user i],input[id*=user i],"
    "input[name*=login i],input[type=text]" : site.login_user_selector;
  std::string ps = site.login_pass_selector.empty() ?
    "input[type=password]" : site.login_pass_selector;
  std::string js =
    "(function(){"
    "function q(sel,r){var e=r.querySelector(sel);if(e)return e;"
    "var w=document.createTreeWalker(r,NodeFilter.SHOW_ELEMENT),n,k=0;"
    "while((n=w.nextNode())&&k++<50000){if(n.shadowRoot){e=q(sel,n.shadowRoot);if(e)return e;}}"
    "return null;}"
    "function put(sel,val){var e=q(sel,document);if(!e)return false;"
    "var d=Object.getOwnPropertyDescriptor(HTMLInputElement.prototype,'value');"
    "e.focus();d.set.call(e,val);"
    "e.dispatchEvent(new Event('input',{bubbles:true,composed:true}));"
    "e.dispatchEvent(new Event('change',{bubbles:true,composed:true}));return true;}"
    "var host=" + JsString(v.host) + ";"
    "if(location.protocol!=='https:'||location.hostname!==host)return 'host';"
    "var a=" + (user.empty() ? std::string("false") : "put(" + JsString(us) + "," + JsString(user) + ")") + ";"
    "var b=put(" + JsString(ps) + "," + JsString(pass) + ");"
    "return (a?'u':'')+(b?'p':'');})()";
  sbtools::Wipe(user);
  sbtools::Wipe(pass);
  std::string host = v.host;
  std::string what = from_launcher ? "sign-in" : "EPDB sign-in";
  sbengine::RunPageScript(web, js, this, [this, host, what](bool ran, const wxString &result) {
    if(!ran || result == "host") {
      Notice("The sign-in form could not be filled in on this page.", wxICON_WARNING);
    }
    else if(!result.Contains("p")) {
      Notice("No password field found on this page. If the site asks for the user name first, "
	     "go on to its password page and choose Sign In again, or set the field selectors in "
	     "Site settings, Sign-in.", wxICON_WARNING);
    }
    else {
      info->Dismiss();
      sbpolicy::Audit(site.id, what + " filled on " + host);
    }
  });
  sbtools::Wipe(js);
}

void SiteFrame::OnEnd(wxCommandEvent &)
{
  Close(true);
}

// --------------------------------------------------------------
// Idle sign-out
// --------------------------------------------------------------
void SiteFrame::OnIdleTimer(wxTimerEvent &)
{
  if(closeStarted) return;
  if(site.reload_minutes > 0) TimedReload();
  if(site.keep_open || site.idle_minutes <= 0) return;
  long idle = wxGetLocalTime() - g_lastInput.load();
  // Windows: WebView2 input does not pass through this process's
  // event loop, so the session's own idle time is used
  long sys = sbengine::SystemIdleSeconds();
  if(sys >= 0) idle = sys;
  long limit = (long)site.idle_minutes * 60;
  long left = limit - idle;
  if(left <= 0) {
    sbpolicy::Audit(site.id, "idle sign-out");
    closeStarted = true;
    idleTimer.Stop();
    Close(true);
    return;
  }
  if(left <= kIdleWarnSeconds) {
    SetStatusText(wxString::Format("Idle: the session ends in %ld seconds", left));
    if(!idleWarned) {
      idleWarned = true;
      info->ShowMessage("No activity for a while. The session ends in a minute unless you "
			"use the window.", wxICON_WARNING);
    }
  }
  else if(idleWarned) {
    // Input came in time
    idleWarned = false;
    info->Dismiss();
    SetStatusText(PageName());
  }
}

void SiteFrame::TimedReload()
// Keeps a site that signs out idle sessions busy: loads the page shown
// again (a GET, so a submitted form is not sent again), only on the
// site's own hosts after the checks passed, and not while the window
// is being used
{
  long now = wxGetLocalTime();
  if(!startLoaded || now - lastReload < (long)site.reload_minutes * 60) return;
#if defined(__WINDOWS__)
  long sys = sbengine::SystemIdleSeconds();
  bool busy = IsActive() && sys >= 0 && sys < 60;
#else
  bool busy = now - g_lastInput.load() < 60;
#endif
  if(busy) return; // Again at the next tick
  lastReload = now;
  wxString url = web->GetCurrentURL();
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(site, ToStd(url), true);
  if(!v.allowed || pinFailed || !tlsOk) {
    sbpolicy::Audit(site.id, "timed reload skipped (page not on the site's hosts)");
    return;
  }
  web->LoadURL(url);
  sbpolicy::Audit(site.id, "timed reload of " + v.host);
  SetStatusText(PageName() + "  (reloaded at " + wxDateTime::Now().FormatTime() + ")");
}

// --------------------------------------------------------------
// Close
// --------------------------------------------------------------
void SiteFrame::OnClose(wxCloseEvent &event)
{
  closeStarted = true;
  idleTimer.Stop();
  engineTimer.Stop();
  event.Skip(); // drdeskfw::MainFrame closes the frame and calls OnCloseFrame()
}

void SiteFrame::OnCloseFrame()
{
  {
    std::lock_guard<std::mutex> lock(g_siteMtx);
    g_site = nullptr;
  }
  // The TLS check may still wait on the network; its result is dropped
  if(tlsThread.joinable()) tlsThread.detach();
  sbtools::Wipe(g_loginUser);
  sbtools::Wipe(g_loginPass);

  if(web) {
    if(site.storage == sbpolicy::StorageMode::KeepSiteData) sbengine::ClearCookies(web);
    web->Stop();
    sbengine::Detach(web, this);
  }
  if(site.clear_clipboard_on_close && wxTheClipboard->Open()) {
    // Replaces whatever was copied (an account number, a password)
    // with nothing, also after this process ends
    wxTheClipboard->SetData(new wxTextDataObject(wxString()));
    wxTheClipboard->Flush();
    wxTheClipboard->Close();
  }
  sbpolicy::Audit(site.id, "window closed");
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
