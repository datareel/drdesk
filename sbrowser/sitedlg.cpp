// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: sitedlg.cpp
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

Site settings and application settings dialogs. Every value is
checked by sbpolicy::ValidateProfile before the dialog closes.
*/
// ----------------------------------------------------------- //

#include "sbapp.h"
#include "sbtools.h"
#include "smartcard.h"

#include <wx/notebook.h>
#include <wx/spinctrl.h>
#include <wx/filepicker.h>
#include <wx/tokenzr.h>
#include <wx/valtext.h>
#include <wx/busyinfo.h>
#include <wx/filename.h>

namespace {

wxString JoinLines(const std::vector<std::string> &v)
{
  wxString s;
  for(const auto &x : v) s += FromStd(x) + "\n";
  return s;
}

std::vector<std::string> SplitLines(const wxString &text)
{
  std::vector<std::string> v;
  wxStringTokenizer t(text, "\r\n,; \t", wxTOKEN_STRTOK);
  while(t.HasMoreTokens()) v.push_back(ToStd(t.GetNextToken().Trim().Trim(false)));
  return v;
}

wxCheckBox *AddCheck(wxWindow *page, wxSizer *s, const wxString &label, bool value,
		     const wxString &tip = wxString())
{
  wxCheckBox *c = new wxCheckBox(page, wxID_ANY, label);
  c->SetValue(value);
  if(!tip.IsEmpty()) c->SetToolTip(tip);
  s->Add(c, 0, wxALL, 4);
  return c;
}

wxTextCtrl *AddText(wxWindow *page, wxFlexGridSizer *g, const wxString &label,
		    const wxString &value, long style = 0)
{
  g->Add(new wxStaticText(page, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
  wxTextCtrl *t = new wxTextCtrl(page, wxID_ANY, value, wxDefaultPosition,
				 (style & wxTE_MULTILINE) ? page->FromDIP(wxSize(-1, 90)) :
				 wxDefaultSize, style);
  g->Add(t, 1, wxEXPAND | wxALL, 4);
  return t;
}

wxStaticText *AddNote(wxWindow *page, wxSizer *s, const wxString &text)
{
  wxStaticText *n = new wxStaticText(page, wxID_ANY, text);
  n->Wrap(page->FromDIP(520));
  n->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
  s->Add(n, 0, wxALL, 4);
  return n;
}

// --------------------------------------------------------------
// Site settings
// --------------------------------------------------------------
class SiteDialog : public wxDialog
{
public:
  SiteDialog(wxWindow *parent, sbpolicy::SiteProfile &p, bool is_new, bool read_only,
	     SiteLogin *login);

private:
  bool Collect(sbpolicy::SiteProfile &out, std::string &err);
  void OnOK(wxCommandEvent &);
  void OnGetCert(wxCommandEvent &);
  void OnStorage(wxCommandEvent &);
  void OnKeepOpen(wxCommandEvent &);

  sbpolicy::SiteProfile &prof;
  bool isNew;
  SiteLogin *loginOut;

  // General
  wxTextCtrl *id, *name, *url;
  wxFilePickerCtrl *icon;
  wxCheckBox *siteIcon;
  wxSpinCtrl *idle;
  wxComboBox *folder;
  wxCheckBox *keepOpen;
  wxChoice *reload;
  // Hosts
  wxTextCtrl *hosts, *frames, *pins;
  // Links
  wxTextCtrl *links;
  wxSpinCtrl *recentPages;   // 12/04/2026
  wxTextCtrl *recentPaths;
  wxCheckBox *precheck;
  // Privacy and storage
  wxChoice *storage;
  wxCheckBox *clearClip, *noCapture;
  wxTextCtrl *agent;
  // Features
  wxCheckBox *js, *popups, *downloads, *clip, *spell, *webrtc, *media, *notif, *geo, *full;
  // Sign-in
  wxTextCtrl *user, *pass;
  wxFilePickerCtrl *epdb;
  wxTextCtrl *record, *userSel, *passSel;
  wxCheckBox *clientCert;
  wxCheckBox *securityKey;
  wxCheckBox *autoFill;
  void OnShowCards(wxCommandEvent &);
};

SiteDialog::SiteDialog(wxWindow *parent, sbpolicy::SiteProfile &p, bool is_new,
		       bool read_only, SiteLogin *login)
  : wxDialog(parent, wxID_ANY, (is_new ? "Add Site" : "Site Settings - " + FromStd(p.name)),
	     wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    prof(p), isNew(is_new), loginOut(login)
{
  wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);
  wxNotebook *nb = new wxNotebook(this, wxID_ANY);

  // General
  {
    wxPanel *pg = new wxPanel(nb);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    wxFlexGridSizer *g = new wxFlexGridSizer(2, wxSize(4, 4));
    g->AddGrowableCol(1);
    id = AddText(pg, g, "Site ID:", FromStd(p.id));
    id->SetToolTip("File name of the site: a-z, 0-9, - and _, up to 40 characters");
    wxTextValidator idv(wxFILTER_INCLUDE_CHAR_LIST);
    idv.SetCharIncludes("abcdefghijklmnopqrstuvwxyz0123456789-_");
    id->SetValidator(idv);
    id->SetMaxLength(40);
    id->Enable(is_new);
    name = AddText(pg, g, "Name:", FromStd(p.name));
    url = AddText(pg, g, "Start page (https):", FromStd(p.start_url));
    g->Add(new wxStaticText(pg, wxID_ANY, "Icon (PNG):"), 0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
    icon = new wxFilePickerCtrl(pg, wxID_ANY, FromStd(p.icon), "Site icon",
				"PNG files (*.png)|*.png", wxDefaultPosition, wxDefaultSize,
				wxFLP_OPEN | wxFLP_FILE_MUST_EXIST | wxFLP_USE_TEXTCTRL);
    g->Add(icon, 1, wxEXPAND | wxALL, 4);
    g->AddSpacer(0);
    siteIcon = new wxCheckBox(pg, wxID_ANY, "Without a PNG, use the site's own icon");
    siteIcon->SetValue(p.site_icon);
    siteIcon->SetToolTip("Saved from the site window the first time the site opens");
    g->Add(siteIcon, 0, wxALL, 4);
    g->Add(new wxStaticText(pg, wxID_ANY, "Sign out after idle (minutes):"), 0,
	   wxALIGN_CENTER_VERTICAL | wxALL, 4);
    idle = new wxSpinCtrl(pg, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
			  wxSP_ARROW_KEYS, 0, 240, p.idle_minutes);
    g->Add(idle, 0, wxALL, 4);
    g->Add(new wxStaticText(pg, wxID_ANY, "Folder:"), 0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
    wxArrayString folders;
    for(const wxString &f : KnownFolders()) folders.Add(f);
    folder = new wxComboBox(pg, wxID_ANY, FromStd(p.folder), wxDefaultPosition, wxDefaultSize,
			    folders, wxCB_DROPDOWN | wxCB_SORT);
    folder->SetToolTip("Launcher folder, for example Banking or Brokerage/Retirement. "
		       "Empty: the top level.");
    g->Add(folder, 1, wxEXPAND | wxALL, 4);
    g->AddSpacer(0);
    keepOpen = new wxCheckBox(pg, wxID_ANY, "Keep this site open (no idle sign-out)");
    keepOpen->SetValue(p.keep_open);
    keepOpen->Bind(wxEVT_CHECKBOX, &SiteDialog::OnKeepOpen, this);
    g->Add(keepOpen, 0, wxALL, 4);
    g->Add(new wxStaticText(pg, wxID_ANY, "Reload the page every:"), 0,
	   wxALIGN_CENTER_VERTICAL | wxALL, 4);
    reload = new wxChoice(pg, wxID_ANY);
    static const int kReload[] = { 0, 1, 5, 10, 15, 30, 60 };
    for(int m : kReload) {
      reload->Append(m == 0 ? wxString("Off") : m == 60 ? wxString("1 hour") :
		     m == 1 ? wxString("1 minute") : wxString::Format("%d minutes", m));
      if(m == p.reload_minutes) reload->SetSelection(reload->GetCount() - 1);
    }
    if(reload->GetSelection() == wxNOT_FOUND) reload->SetSelection(0);
    g->Add(reload, 0, wxALL, 4);
    s->Add(g, 0, wxEXPAND | wxALL, 6);
    AddNote(pg, s, "The site opens in its own window and process. 0 minutes turns the idle "
	    "sign-out off. A site kept open stays signed in until you end the session: use it "
	    "only for sites that must stay open, on a computer that locks its screen. The "
	    "reload loads the current page again (a form is never sent again), only on the "
	    "site's own hosts, and waits while you are using the window.");
    pg->SetSizer(s);
    nb->AddPage(pg, "General");
  }

  // Hosts
  {
    wxPanel *pg = new wxPanel(nb);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    wxFlexGridSizer *g = new wxFlexGridSizer(2, wxSize(4, 4));
    g->AddGrowableCol(1);
    hosts = AddText(pg, g, "Allowed hosts:", JoinLines(p.allowed_hosts), wxTE_MULTILINE);
    frames = AddText(pg, g, "Frame-only hosts:", JoinLines(p.frame_hosts), wxTE_MULTILINE);
    pins = AddText(pg, g, "Certificate pins\n(SHA-256):", JoinLines(p.cert_pins),
		   wxTE_MULTILINE);
    s->Add(g, 1, wxEXPAND | wxALL, 6);
    wxButton *get = new wxButton(pg, wxID_ANY, "Get the start page's certificate");
    get->Bind(wxEVT_BUTTON, &SiteDialog::OnGetCert, this);
    s->Add(get, 0, wxALL, 6);
    precheck = AddCheck(pg, s, "Check the certificate with DataReel TLS before the site opens",
			p.tls_precheck);
    AddNote(pg, s, "One host per line. \"bank.com\" is that host only; \"*.bank.com\" is any "
	    "host under it. Pages from other hosts are refused. Frame-only hosts may only appear "
	    "inside the site's pages (sign-in or fraud check services). Pins fail when the site "
	    "changes its certificate: check the new one before adding it.");
    pg->SetSizer(s);
    nb->AddPage(pg, "Hosts");
  }

  // Links (1.4)
  {
    wxPanel *pg = new wxPanel(nb);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    wxString text;
    for(const auto &l : p.links) text += FromStd(l.name) + " | " + FromStd(l.url) + "\n";
    links = new wxTextCtrl(pg, wxID_ANY, text, wxDefaultPosition, wxSize(-1, 200),
			   wxTE_MULTILINE | wxTE_DONTWRAP);
    s->Add(links, 1, wxEXPAND | wxALL, 6);
    AddNote(pg, s, "One link per line: a name, \"|\", and an https address on the site's allowed "
	    "hosts, for example \"Drive | https://drive.google.com/\". The links are in the site "
	    "window's Links menu and on the launcher icon's right-click menu, and open in the "
	    "site's one window with the session you signed in to. The site window's address "
	    "menu adds the page shown.");
    // 12/04/2026: the site window's Recent menu
    wxFlexGridSizer *g = new wxFlexGridSizer(2, wxSize(4, 4));
    g->AddGrowableCol(1);
    g->Add(new wxStaticText(pg, wxID_ANY, "Recent pages to remember:"), 0,
	   wxALIGN_CENTER_VERTICAL | wxALL, 4);
    recentPages = new wxSpinCtrl(pg, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
				 wxSP_ARROW_KEYS, 0, sbpolicy::kMaxRecentPages, p.recent_pages);
    g->Add(recentPages, 0, wxALL, 4);
    wxString paths;
    for(const auto &r : p.recent_paths) paths += (paths.IsEmpty() ? "" : " ") + FromStd(r);
    recentPaths = AddText(pg, g, "Only pages whose path starts with:", paths);
    recentPaths->SetToolTip("Paths separated by spaces, for example /code/session_ /chat/. "
			    "Empty: every page of the site.");
    s->Add(g, 0, wxEXPAND | wxALL, 6);
    AddNote(pg, s, "0 turns the Recent menu off. The site window lists the pages opened last, "
	    "newest first, by address (without its query) and title. The list is kept with the "
	    "site's data, so only a site that keeps data has it after the window closes, and it "
	    "is encrypted with that data.");
    pg->SetSizer(s);
    nb->AddPage(pg, "Links");
  }

  // Privacy and storage
  {
    wxPanel *pg = new wxPanel(nb);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    wxFlexGridSizer *g = new wxFlexGridSizer(2, wxSize(4, 4));
    g->AddGrowableCol(1);
    g->Add(new wxStaticText(pg, wxID_ANY, "Site data:"), 0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
    storage = new wxChoice(pg, wxID_ANY);
    storage->Append("Keep nothing (deleted at close)");
    storage->Append("Keep site data (settings, charts), not cookies");
    storage->Append("Keep everything, cookies included");
    storage->SetSelection((int)p.storage);
    storage->Bind(wxEVT_CHOICE, &SiteDialog::OnStorage, this);
    g->Add(storage, 1, wxEXPAND | wxALL, 4);
    agent = AddText(pg, g, "User agent:", FromStd(p.user_agent));
    agent->SetHint("The default in Security > Settings");
    s->Add(g, 0, wxEXPAND | wxALL, 6);
    clearClip = AddCheck(pg, s, "Clear the clipboard when the site closes",
			 p.clear_clipboard_on_close);
    noCapture = AddCheck(pg, s, "Keep the window out of screenshots and screen sharing (Windows)",
			 p.block_screen_capture);
    AddNote(pg, s, "Keep site data suits sites like Webull that save chart layouts in local "
	    "storage: you sign in each time, but the layouts stay. With Encrypt kept site data "
	    "on (Security > Settings) the data is only on disk as an fcrypt file, with a key "
	    "kept in the password database, and is opened in RAM while the site is open.");
    pg->SetSizer(s);
    nb->AddPage(pg, "Privacy && storage");
  }

  // Features
  {
    wxPanel *pg = new wxPanel(nb);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    js = AddCheck(pg, s, "JavaScript", p.allow_javascript, "Most banking sites need it");
    popups = AddCheck(pg, s, "Pop-up windows (opened in this window)", p.allow_popups);
    downloads = AddCheck(pg, s, "Downloads (statements, tax forms)", p.allow_downloads);
    clip = AddCheck(pg, s, "Page scripts may read the clipboard", p.allow_js_clipboard);
    spell = AddCheck(pg, s, "Check spelling (on this computer, with its dictionaries)",
		     p.spell_check);
    webrtc = AddCheck(pg, s, "WebRTC (video calls)", p.allow_webrtc);
    media = AddCheck(pg, s, "Camera and microphone", p.allow_media_devices);
    notif = AddCheck(pg, s, "Notifications", p.allow_notifications);
    geo = AddCheck(pg, s, "Location", p.allow_geolocation);
    full = AddCheck(pg, s, "Full screen (charts)", p.allow_fullscreen);
    AddNote(pg, s, "Everything not ticked is refused without asking. Developer tools, "
	    "extensions, plug-ins, password saving and form autofill are always off.");
    pg->SetSizer(s);
    nb->AddPage(pg, "Features");
  }

  // Sign-in
  {
    wxPanel *pg = new wxPanel(nb);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    wxFlexGridSizer *g = new wxFlexGridSizer(2, wxSize(4, 4));
    g->AddGrowableCol(1);
    user = AddText(pg, g, "User name:", wxString());
    pass = AddText(pg, g, "Password:", wxString(), wxTE_PASSWORD);
    if(p.vault_login) {
      user->SetHint("Saved (type to change)");
      pass->SetHint("Saved (type to change)");
    }
    userSel = AddText(pg, g, "User name field (CSS):", FromStd(p.login_user_selector));
    userSel->SetHint("Found automatically");
    passSel = AddText(pg, g, "Password field (CSS):", FromStd(p.login_pass_selector));
    passSel->SetHint("input[type=password]");
    s->Add(g, 0, wxEXPAND | wxALL, 6);
    autoFill = new wxCheckBox(pg, wxID_ANY, "Fill in the user name and password automatically "
			      "when the sign-in page shows them");
    autoFill->SetValue(p.auto_fill);
    s->Add(autoFill, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
    AddNote(pg, s, "The user name and password are kept in the browser's password database "
	    "(an Encrypted Password Database, Security > Create Password Database), never in "
	    "the site file. Its master password is asked when the site opens. They are typed "
	    "into empty sign-in fields as they appear (also on two-step pages and in sign-in "
	    "frames), or when you choose Sign In, only on this site's own hosts; the form is "
	    "never sent for you.");

    wxStaticBoxSizer *card = new wxStaticBoxSizer(wxVERTICAL, pg,
						  "Smart card or YubiKey (PIV) certificate");
    clientCert = new wxCheckBox(card->GetStaticBox(), wxID_ANY,
				"Allow certificate sign-in when the site asks for one");
    clientCert->SetValue(p.allow_client_cert);
    card->Add(clientCert, 0, wxALL, 4);
    wxButton *cards = new wxButton(card->GetStaticBox(), wxID_ANY, "Show card certificates");
    cards->Bind(wxEVT_BUTTON, &SiteDialog::OnShowCards, this);
    card->Add(cards, 0, wxALL, 4);
    AddNote(card->GetStaticBox(), card, "For sites that sign in with a CAC, PIV card or a "
	    "YubiKey in PIV mode. You choose the certificate and type the PIN; the key never "
	    "leaves the card. Off: such requests are refused.");
    s->Add(card, 0, wxEXPAND | wxALL, 6);

    wxStaticBoxSizer *fido = new wxStaticBoxSizer(wxVERTICAL, pg,
						  "Security key or passkey (FIDO2, YubiKey)");
    securityKey = new wxCheckBox(fido->GetStaticBox(), wxID_ANY,
				 "Allow sign-in with a security key (\"Use your security key\")");
    securityKey->SetValue(p.allow_security_key);
    fido->Add(securityKey, 0, wxALL, 4);
    AddNote(fido->GetStaticBox(), fido, "For sites such as Google that sign in with a "
	    "security key or a passkey on a USB key. You touch the key, and type its PIN if it "
	    "has one; the key's secrets never leave it. Off: the site sees no security key "
	    "support. On Windows the engine always has its own.");
    s->Add(fido, 0, wxEXPAND | wxALL, 6);

    wxStaticBoxSizer *adv = new wxStaticBoxSizer(wxVERTICAL, pg,
						 "Advanced: sign in from another EPDB database");
    wxFlexGridSizer *g2 = new wxFlexGridSizer(2, wxSize(4, 4));
    g2->AddGrowableCol(1);
    g2->Add(new wxStaticText(adv->GetStaticBox(), wxID_ANY, "EPDB database:"), 0,
	    wxALIGN_CENTER_VERTICAL | wxALL, 4);
    epdb = new wxFilePickerCtrl(adv->GetStaticBox(), wxID_ANY, FromStd(p.epdb_database),
				"Encrypted Password Database", "EPDB databases (*.ehd)|*.ehd",
				wxDefaultPosition, wxDefaultSize,
				wxFLP_OPEN | wxFLP_FILE_MUST_EXIST | wxFLP_USE_TEXTCTRL);
    g2->Add(epdb, 1, wxEXPAND | wxALL, 4);
    record = AddText(adv->GetStaticBox(), g2, "Record:", FromStd(p.epdb_record));
    adv->Add(g2, 0, wxEXPAND);
    AddNote(adv->GetStaticBox(), adv, "Used only when this site has no user name and password "
	    "in the browser's database. Its password is asked at each Sign In.");
    s->Add(adv, 0, wxEXPAND | wxALL, 6);
    pg->SetSizer(s);
    nb->AddPage(pg, "Sign-in");
  }

  top->Add(nb, 1, wxEXPAND | wxALL, 6);
  if(read_only) {
    AddNote(this, top, "These settings are set by your administrator.");
    top->Add(CreateButtonSizer(wxCLOSE), 0, wxEXPAND | wxALL, 6);
    for(wxWindow *w : nb->GetChildren()) w->Disable();
    SetEscapeId(wxID_CLOSE);
  }
  else {
    top->Add(CreateButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 6);
    Bind(wxEVT_BUTTON, &SiteDialog::OnOK, this, wxID_OK);
  }
  wxCommandEvent dummy;
  OnStorage(dummy);
  OnKeepOpen(dummy);
  SetSizerAndFit(top);
  SetMinSize(GetSize());
  CentreOnParent();
}

void SiteDialog::OnShowCards(wxCommandEvent &)
// Read only: lists the certificates, never asks for a PIN
{
  std::vector<sbcard::CardCert> certs;
  std::string err;
  wxString text;
  {
    wxBusyCursor busy;
    if(!sbcard::ListCertificates(certs, err)) text = FromStd(err);
  }
  if(text.empty()) {
    if(certs.empty()) {
      text = "No card certificates found. Insert the smart card or YubiKey (with OpenSC "
	"and pcscd installed and running) and try again.";
    }
    else {
      for(const auto &c : certs) text += FromStd(sbcard::Describe(c)) + "\n\n";
    }
  }
  wxMessageBox(text, "Card certificates", wxOK | wxICON_INFORMATION, this);
}

void SiteDialog::OnKeepOpen(wxCommandEvent &)
{
  idle->Enable(!keepOpen->GetValue());
}

void SiteDialog::OnStorage(wxCommandEvent &)
{
}

bool SiteDialog::Collect(sbpolicy::SiteProfile &o, std::string &err)
{
  o = prof;
  o.id = ToStd(id->GetValue().Trim().Trim(false).Lower());
  o.name = ToStd(name->GetValue().Trim().Trim(false));
  o.start_url = ToStd(url->GetValue().Trim().Trim(false));
  o.icon = ToStd(icon->GetPath());
  o.site_icon = siteIcon->GetValue();
  o.idle_minutes = idle->GetValue();
  o.keep_open = keepOpen->GetValue();
  {
    static const int kReload[] = { 0, 1, 5, 10, 15, 30, 60 };
    int sel = reload->GetSelection();
    o.reload_minutes = sel >= 0 && sel < 7 ? kReload[sel] : 0;
  }
  o.folder = ToStd(folder->GetValue());
  {
    std::string ferr;
    if(!sbpolicy::NormalizeFolder(o.folder, ferr)) {
      err = "Folder: " + ferr + ".";
      return false;
    }
  }
  o.allowed_hosts = SplitLines(hosts->GetValue());
  o.frame_hosts = SplitLines(frames->GetValue());
  o.cert_pins.clear();
  for(const auto &pin : SplitLines(pins->GetValue())) {
    std::string n = sbpolicy::NormalizeFingerprint(pin);
    if(n.empty()) {
      err = "Certificate pin \"" + pin + "\" is not a SHA-256 fingerprint (64 hex digits).";
      return false;
    }
    o.cert_pins.push_back(n);
  }
  o.tls_precheck = precheck->GetValue();
  o.storage = (sbpolicy::StorageMode)storage->GetSelection();
  o.clear_clipboard_on_close = clearClip->GetValue();
  o.block_screen_capture = noCapture->GetValue();
  o.user_agent = ToStd(agent->GetValue().Trim().Trim(false));
  o.allow_javascript = js->GetValue();
  o.allow_popups = popups->GetValue();
  o.allow_downloads = downloads->GetValue();
  o.allow_js_clipboard = clip->GetValue();
  o.spell_check = spell->GetValue();
  o.allow_webrtc = webrtc->GetValue();
  o.allow_media_devices = media->GetValue();
  o.allow_notifications = notif->GetValue();
  o.allow_geolocation = geo->GetValue();
  o.allow_fullscreen = full->GetValue();
  o.allow_client_cert = clientCert->GetValue();
  o.allow_security_key = securityKey->GetValue();
  o.epdb_database = ToStd(epdb->GetPath());
  o.epdb_record = ToStd(record->GetValue().Trim().Trim(false));
  o.login_user_selector = ToStd(userSel->GetValue().Trim().Trim(false));
  o.login_pass_selector = ToStd(passSel->GetValue().Trim().Trim(false));
  o.auto_fill = autoFill->GetValue();
  o.recent_pages = recentPages->GetValue();
  o.recent_paths.clear();
  {
    wxString text = recentPaths->GetValue();
    text.Replace(",", " ");
    wxArrayString parts = wxSplit(text, ' ', 0);
    for(const auto &part : parts) {
      wxString r = part;
      r.Trim().Trim(false);
      if(!r.IsEmpty()) o.recent_paths.push_back(ToStd(r));
    }
  }
  // A new site allows its start page's host unless the user said otherwise
  if(o.allowed_hosts.empty()) {
    sbpolicy::SiteProfile none;
    std::string h = sbpolicy::CheckNavigation(none, o.start_url, true).host;
    if(!h.empty()) o.allowed_hosts.push_back(h);
  }
  for(auto *v : { &o.allowed_hosts, &o.frame_hosts }) {
    for(auto &h : *v) {
      std::string e;
      if(!sbpolicy::NormalizeHostRule(h, e)) {
	err = "Host \"" + h + "\": " + e;
	return false;
      }
    }
  }
  o.links.clear();
  {
    wxArrayString lines = wxSplit(links->GetValue(), '\n', 0);
    for(const auto &line : lines) {
      if(line.Strip(wxString::both).IsEmpty()) continue;
      int bar = line.Find('|');
      if(bar == wxNOT_FOUND) {
	err = "Links: \"" + ToStd(line) + "\" needs a name, \"|\" and an address";
	return false;
      }
      sbpolicy::SiteLink l{ ToStd(line.Left(bar)), ToStd(line.Mid(bar + 1)) };
      std::string e;
      if(!sbpolicy::ValidateLink(o, l, e)) {
	err = "Link \"" + l.name + "\": " + e;
	return false;
      }
      o.links.push_back(l);
    }
  }
  return sbpolicy::ValidateProfile(o, err);
}

void SiteDialog::OnOK(wxCommandEvent &)
{
  sbpolicy::SiteProfile o;
  std::string err;
  if(!Collect(o, err)) {
    wxMessageBox(FromStd(err), GetTitle(), wxOK | wxICON_WARNING, this);
    return;
  }
  if(isNew && wxFileName::FileExists(FromStd(sbpolicy::SiteFileName(ToStd(g_paths.sitesDir), o.id)))) {
    wxMessageBox("A site with this ID exists already.", GetTitle(), wxOK | wxICON_WARNING, this);
    return;
  }
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(o, o.start_url, true);
  if(!v.allowed) {
    wxMessageBox("The start page is not allowed by the host list: " + FromStd(v.reason),
		 GetTitle(), wxOK | wxICON_WARNING, this);
    return;
  }
  wxString u = user->GetValue().Trim().Trim(false);
  for(const wxString &v : { u, pass->GetValue() }) {
    for(wxUniChar c : v) {
      if(c < 0x20 || c == 0x7f) {
	wxMessageBox("The user name and password cannot hold control characters.", GetTitle(),
		     wxOK | wxICON_WARNING, this);
	return;
      }
    }
  }
  prof = o;
  if(loginOut) {
    loginOut->username = ToStd(u);
    loginOut->password = ToStd(pass->GetValue());
  }
  pass->SetValue(wxString());
  EndModal(wxID_OK);
}

void SiteDialog::OnGetCert(wxCommandEvent &)
{
  sbpolicy::SiteProfile none;
  std::string start = ToStd(url->GetValue().Trim().Trim(false));
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(none, start, true);
  if(v.host.empty() || start.compare(0, 8, "https://") != 0) {
    wxMessageBox("Enter an https start page first.", GetTitle(), wxOK | wxICON_WARNING, this);
    return;
  }
  sbpolicy::TlsResult r;
  {
    wxBusyCursor busy;
    wxBusyInfo wait("Connecting to " + FromStd(v.host) + " with DataReel TLS...", this);
    r = sbpolicy::CheckTLS(v.host, 443, {}, g_settings.ca_file, g_settings.tls_timeout);
  }
  if(r.fingerprint.empty()) {
    wxMessageBox("No certificate: " + FromStd(r.error), GetTitle(), wxOK | wxICON_ERROR, this);
    return;
  }
  wxString msg = "Host: " + FromStd(v.host) + "\n"
    "Subject: " + FromStd(r.subject) + "\n"
    "Issuer: " + FromStd(r.issuer) + "\n"
    "SHA-256: " + FromStd(r.fingerprint) + "\n"
    "Chain and host name: " + (r.ok ? wxString("valid") : "NOT VALID: " + FromStd(r.error)) +
    "\n\nCheck this fingerprint with the site by another route before pinning it. "
    "Add it to the pins?";
  int style = wxYES_NO | (r.ok ? wxICON_QUESTION : wxICON_WARNING);
  if(r.ok && wxMessageBox(msg, GetTitle(), style, this) == wxYES) {
    if(!pins->GetValue().Contains(FromStd(r.fingerprint))) {
      if(!pins->GetValue().IsEmpty() && !pins->GetValue().EndsWith("\n")) pins->AppendText("\n");
      pins->AppendText(FromStd(r.fingerprint) + "\n");
    }
  }
  else if(!r.ok) {
    wxMessageBox(msg.BeforeLast('\n').BeforeLast('\n') + "\n\nAn invalid certificate cannot "
		 "be pinned.", GetTitle(), wxOK | wxICON_ERROR, this);
  }
}

// --------------------------------------------------------------
// Application settings
// --------------------------------------------------------------
class SettingsDialog : public wxDialog
{
public:
  SettingsDialog(wxWindow *parent, sbpolicy::AppSettings &s, bool read_only);

private:
  void OnOK(wxCommandEvent &);

  sbpolicy::AppSettings &set;
  wxCheckBox *atStart, *online, *enforce, *audit, *encryptData, *untilQuit, *showAddress;
  wxSpinCtrlDouble *cvss;
  wxSpinCtrl *timeout, *unlock;
  wxTextCtrl *agentText;
  wxFilePickerCtrl *ca;
};

SettingsDialog::SettingsDialog(wxWindow *parent, sbpolicy::AppSettings &st, bool read_only)
  : wxDialog(parent, wxID_ANY, "Settings", wxDefaultPosition, wxDefaultSize,
	     wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER), set(st)
{
  wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);
  wxPanel *pg = new wxPanel(this);
  wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);

  wxStaticBoxSizer *cve = new wxStaticBoxSizer(wxVERTICAL, pg, "Vulnerability (CVE) check");
  atStart = AddCheck(cve->GetStaticBox(), cve, "Check when the launcher starts", st.cve_check_at_start);
  online = AddCheck(cve->GetStaticBox(), cve, "Ask OSV.dev and the NVD (sends component names "
		    "and versions only)", st.cve_online);
  enforce = AddCheck(cve->GetStaticBox(), cve, "Refuse to open sites when a component is older "
		     "than the baseline", st.enforce_baseline);
  wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
  row->Add(new wxStaticText(cve->GetStaticBox(), wxID_ANY,
			    "Refuse to open sites if the web engine has a CVE scored at least:"),
	   0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
  cvss = new wxSpinCtrlDouble(cve->GetStaticBox(), wxID_ANY, wxEmptyString, wxDefaultPosition,
			      wxDefaultSize, wxSP_ARROW_KEYS, 0, 10, st.block_cvss, 0.1);
  cvss->SetToolTip("CVSS v3 base score, 0 turns this off");
  row->Add(cvss, 0, wxALL, 4);
  cve->Add(row);
  s->Add(cve, 0, wxEXPAND | wxALL, 6);

  wxStaticBoxSizer *vault = new wxStaticBoxSizer(wxVERTICAL, pg, "Password database and site data");
  {
    wxWindow *b = vault->GetStaticBox();
    AddNote(b, vault, "Database: " + sbtools::VaultFile() +
	    (sbtools::VaultExists() ? wxString() : wxString(" (not created yet)")));
    encryptData = AddCheck(b, vault, "Encrypt kept site data (fcrypt, each site with its own "
			   "key from the password database)", st.encrypt_site_data);
    wxBoxSizer *r2 = new wxBoxSizer(wxHORIZONTAL);
    r2->Add(new wxStaticText(b, wxID_ANY, "Keep the master password for (idle minutes, 0: ask "
			     "at every site open):"), 0, wxALIGN_CENTER_VERTICAL | wxALL, 4);
    bool forever = st.vault_unlock_minutes < 0;
    unlock = new wxSpinCtrl(b, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
			    wxSP_ARROW_KEYS, 0, 240, forever ? 240 : st.vault_unlock_minutes);
    unlock->SetToolTip("Kept only in the launcher's memory, and forgotten when it closes, when "
		       "the screen locks, or with Security > Lock Password Database");
    unlock->Enable(!forever);
    r2->Add(unlock, 0, wxALL, 4);
    vault->Add(r2);
    untilQuit = AddCheck(b, vault, "Keep it until I quit the launcher (no idle limit; still "
			 "forgotten when the screen locks or with Lock Password Database)",
			 forever);
    untilQuit->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &e) { unlock->Enable(!e.IsChecked()); });
  }
  s->Add(vault, 0, wxEXPAND | wxALL, 6);

  showAddress = new wxCheckBox(pg, wxID_ANY, "Show the page's address in site windows "
			       "(right-click it to copy it or add a launcher icon)");
  showAddress->SetValue(st.show_address);
  s->Add(showAddress, 0, wxALL, 8);

  wxStaticBoxSizer *uaBox = new wxStaticBoxSizer(wxVERTICAL, pg, "Default user agent");
  agentText = new wxTextCtrl(uaBox->GetStaticBox(), wxID_ANY, FromStd(st.user_agent));
  agentText->SetHint("Empty: the web engine's own");
  uaBox->Add(agentText, 0, wxEXPAND | wxALL, 4);
  s->Add(uaBox, 0, wxEXPAND | wxALL, 6);

  wxStaticBoxSizer *tlsBox = new wxStaticBoxSizer(wxVERTICAL, pg, "DataReel TLS check");
  wxFlexGridSizer *g = new wxFlexGridSizer(2, wxSize(4, 4));
  g->AddGrowableCol(1);
  g->Add(new wxStaticText(tlsBox->GetStaticBox(), wxID_ANY, "Extra CA file (PEM):"), 0,
	 wxALIGN_CENTER_VERTICAL | wxALL, 4);
  ca = new wxFilePickerCtrl(tlsBox->GetStaticBox(), wxID_ANY, FromStd(st.ca_file), "CA file",
			    "PEM files (*.pem;*.crt)|*.pem;*.crt", wxDefaultPosition, wxDefaultSize,
			    wxFLP_OPEN | wxFLP_FILE_MUST_EXIST | wxFLP_USE_TEXTCTRL);
  g->Add(ca, 1, wxEXPAND | wxALL, 4);
  g->Add(new wxStaticText(tlsBox->GetStaticBox(), wxID_ANY, "Timeout (seconds):"), 0,
	 wxALIGN_CENTER_VERTICAL | wxALL, 4);
  timeout = new wxSpinCtrl(tlsBox->GetStaticBox(), wxID_ANY, wxEmptyString, wxDefaultPosition,
			   wxDefaultSize, wxSP_ARROW_KEYS, 3, 120, st.tls_timeout);
  g->Add(timeout, 0, wxALL, 4);
  tlsBox->Add(g, 0, wxEXPAND);
  s->Add(tlsBox, 0, wxEXPAND | wxALL, 6);

  wxStaticBoxSizer *tools = new wxStaticBoxSizer(wxVERTICAL, pg, "DataReel tools");
  wxFlexGridSizer *g2 = new wxFlexGridSizer(2, wxSize(4, 4));
  g2->AddGrowableCol(1);
  for(const char *tool : { "fcrypt", "fdecrypt", "epdb_auth_tool" }) {
    wxString path = sbtools::ToolPath(tool);
    wxString state = sbtools::FindTool(tool).IsEmpty() ? "  (not found)" : "";
    g2->Add(new wxStaticText(tools->GetStaticBox(), wxID_ANY, wxString(tool) + ":"), 0,
	    wxALIGN_CENTER_VERTICAL | wxALL, 4);
    g2->Add(new wxStaticText(tools->GetStaticBox(), wxID_ANY, path + state), 0,
	    wxALIGN_CENTER_VERTICAL | wxALL, 4);
  }
  tools->Add(g2, 0, wxEXPAND);
  AddNote(tools->GetStaticBox(), tools, "These get passwords, so only the installed programs "
	  "are used: on Linux from /usr/bin, owned by root and writable only by root. No other "
	  "folder or PATH is searched.");
  s->Add(tools, 0, wxEXPAND | wxALL, 6);

  audit = AddCheck(pg, s, "Write an audit log (site, host names and events, never full addresses)",
		   st.audit_log);
  pg->SetSizer(s);
  top->Add(pg, 1, wxEXPAND);

  if(read_only) {
    AddNote(this, top, "These settings are set by your administrator (policy.cfg).");
    pg->Disable();
    top->Add(CreateButtonSizer(wxCLOSE), 0, wxEXPAND | wxALL, 6);
    SetEscapeId(wxID_CLOSE);
  }
  else {
    top->Add(CreateButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 6);
    Bind(wxEVT_BUTTON, &SettingsDialog::OnOK, this, wxID_OK);
  }
  SetSizerAndFit(top);
  CentreOnParent();
}

void SettingsDialog::OnOK(wxCommandEvent &)
{
  set.cve_check_at_start = atStart->GetValue();
  set.cve_online = online->GetValue();
  set.enforce_baseline = enforce->GetValue();
  set.block_cvss = cvss->GetValue();
  set.audit_log = audit->GetValue();
  set.ca_file = ToStd(ca->GetPath());
  set.tls_timeout = timeout->GetValue();
  set.encrypt_site_data = encryptData->GetValue();
  set.show_address = showAddress->GetValue();
  set.vault_unlock_minutes = untilQuit->GetValue() ? -1 : unlock->GetValue();
  std::string ua = ToStd(agentText->GetValue().Trim().Trim(false));
  for(unsigned char c : ua) {
    if(c < 0x20 || c == 0x7f || ua.size() > 512) {
      wxMessageBox("The user agent cannot hold control characters or be longer than 512.",
		   GetTitle(), wxOK | wxICON_WARNING, this);
      return;
    }
  }
  set.user_agent = ua;
  EndModal(wxID_OK);
}

} // namespace

void SiteLogin::Wipe()
{
  sbtools::Wipe(username);
  sbtools::Wipe(password);
}

bool EditSiteDialog(wxWindow *parent, sbpolicy::SiteProfile &p, bool is_new, bool read_only,
		    SiteLogin *login)
{
  SiteDialog dlg(parent, p, is_new, read_only, login);
  return dlg.ShowModal() == wxID_OK && !read_only;
}

bool EditSettingsDialog(wxWindow *parent, sbpolicy::AppSettings &s, bool read_only)
{
  SettingsDialog dlg(parent, s, read_only);
  return dlg.ShowModal() == wxID_OK && !read_only;
}
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
