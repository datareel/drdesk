// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: engine.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 11/30/2026
// Date Last Modified: 12/05/2026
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

Web engine settings that wxWebView does not cover. See engine.h.
*/
// ----------------------------------------------------------- //

#include "engine.h"
#include "sbtools.h"
#include "smartcard.h"

#include <wx/choicdlg.h>
#include <wx/filename.h>
#include <algorithm>
#include <vector>

#if defined(__WXGTK__) && defined(SB_HAVE_WEBKITGTK)
#include <webkit2/webkit2.h>
// The WebAuthn bridge: a key backend, the public suffix list and the
// engine's script messages with replies (2.40)
#if WEBKIT_CHECK_VERSION(2, 40, 0) && (defined(SB_HAVE_FIDO2) || defined(SB_SOFT_FIDO)) && \
  defined(SB_HAVE_LIBPSL)
#define SB_FIDO_BRIDGE 1
#include "fidokey.h"
#include "fido_js.h"
#include <libpsl.h>
#include <openssl/crypto.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <thread>
#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
#else
#define SB_FIDO_BRIDGE 0
#endif
#endif

#if defined(__WINDOWS__)
#include <windows.h>
#include <wx/msw/registry.h>
#include <wx/mstream.h>
#if defined(SB_HAVE_WEBVIEW2_H)
#include <wrl.h>
#include <WebView2.h>
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
#endif
#endif

namespace sbengine {

// ------------------------------------------------------------------
// Backend
// ------------------------------------------------------------------
static const char *backend_id()
{
#if defined(__WINDOWS__)
  return wxWebViewBackendEdge;
#else
  return wxWebViewBackendDefault;
#endif
}

wxString BackendName()
{
#if defined(__WINDOWS__)
  return "Microsoft Edge WebView2";
#elif defined(__WXGTK__)
  return "WebKitGTK";
#else
  return "system web view";
#endif
}

bool BackendAvailable(wxString &why)
{
  if(wxWebView::IsBackendAvailable(backend_id())) return true;
#if defined(__WINDOWS__)
  why = "The Microsoft Edge WebView2 Runtime is not installed, or wxWidgets was "
    "built without wxUSE_WEBVIEW_EDGE. The Internet Explorer engine is never used. "
    "Install the Evergreen WebView2 Runtime from Microsoft.";
#else
  why = "wxWidgets was built without the WebKitGTK web view.";
#endif
  return false;
}

wxWebView *CreateWebView(wxWindow *parent, wxWindowID id, const sbpolicy::SiteProfile &p)
{
  wxWebView *web = nullptr;
#if wxCHECK_VERSION(3, 3, 0)
  wxWebViewConfiguration config = wxWebView::NewConfiguration(backend_id());
  // The launcher gives every site its own profile folder; ephemeral
  // sites also ask the engine not to write storage at all
  if(p.storage == sbpolicy::StorageMode::Ephemeral) config.EnablePersistentStorage(false);
  web = wxWebView::New(config);
  if(web && !web->Create(parent, id, wxWebViewDefaultURLStr, wxDefaultPosition,
			 wxDefaultSize)) {
    delete web;
    web = nullptr;
  }
#else
  (void)p;
  web = wxWebView::New(parent, id, wxWebViewDefaultURLStr, wxDefaultPosition,
		       wxDefaultSize, backend_id());
#endif
  if(!web) return nullptr;
  // 12/05/2026: the right-click menu is on, but Harden() leaves only
  // the editing items in it (copy, cut, paste, select all, copy link)
  web->EnableContextMenu(true);
  web->EnableAccessToDevTools(false);
  web->EnableHistory(true);
  std::string ua = sbpolicy::EffectiveUserAgent(p, g_settings);
  if(!ua.empty()) web->SetUserAgent(FromStd(ua));
  return web;
}

// ------------------------------------------------------------------
// WebKitGTK
// ------------------------------------------------------------------
#if defined(__WXGTK__) && defined(SB_HAVE_WEBKITGTK)

static void set_bool(GObject *obj, const char *name, bool value)
// Only properties this WebKitGTK release has (names come and go)
{
  if(g_object_class_find_property(G_OBJECT_GET_CLASS(obj), name)) {
    g_object_set(obj, name, value ? TRUE : FALSE, NULL);
  }
}

static std::string der_fingerprint(GTlsCertificate *cert)
{
  GByteArray *der = nullptr;
  g_object_get(cert, "certificate", &der, NULL);
  if(!der) return std::string();
  GChecksum *sum = g_checksum_new(G_CHECKSUM_SHA256);
  g_checksum_update(sum, der->data, der->len);
  guint8 digest[32];
  gsize len = sizeof(digest);
  g_checksum_get_digest(sum, digest, &len);
  g_checksum_free(sum);
  g_byte_array_unref(der);
  static const char hex[] = "0123456789ABCDEF";
  std::string fp;
  for(gsize i = 0; i < len; i++) {
    if(i) fp += ':';
    fp += hex[digest[i] >> 4];
    fp += hex[digest[i] & 15];
  }
  return fp;
}

static gboolean on_decide_policy(WebKitWebView *, WebKitPolicyDecision *decision,
				 WebKitPolicyDecisionType type, gpointer data)
// Every navigation, in every frame and after every redirect, and the
// main document's final response, is checked against the profile.
// wxWebView's own navigating event covers the main frame; this also
// covers frames and server redirects.
{
  SiteFrame *frame = static_cast<SiteFrame *>(data);
  const sbpolicy::SiteProfile &p = frame->Profile();
  if(type == WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION ||
     type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
    WebKitNavigationPolicyDecision *nav = WEBKIT_NAVIGATION_POLICY_DECISION(decision);
    WebKitNavigationAction *action = webkit_navigation_policy_decision_get_navigation_action(nav);
    WebKitURIRequest *req = webkit_navigation_action_get_request(action);
    const char *uri = webkit_uri_request_get_uri(req);
    std::string url = uri ? uri : "";
    // Frames may also use the frame hosts; the main frame is checked
    // strictly by the wxWebView navigating handler and on commit
    sbpolicy::Verdict v = sbpolicy::CheckNavigationOrDownload(p, url, false);
    if(!v.allowed) {
      webkit_policy_decision_ignore(decision);
      wxString host = FromStd(v.host);
      wxString reason = FromStd(v.reason);
      frame->CallAfter([frame, host, reason]() { frame->Blocked(reason, host); });
      return TRUE;
    }
    return FALSE; // Let wxWebView decide (main frame rules, new windows)
  }
#if WEBKIT_CHECK_VERSION(2, 40, 0)
  if(type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE) {
    WebKitResponsePolicyDecision *resp = WEBKIT_RESPONSE_POLICY_DECISION(decision);
    if(webkit_response_policy_decision_is_main_frame_main_resource(resp)) {
      WebKitURIResponse *r = webkit_response_policy_decision_get_response(resp);
      const char *uri = webkit_uri_response_get_uri(r);
      sbpolicy::Verdict v = sbpolicy::CheckNavigationOrDownload(p, uri ? uri : "", true);
      if(!v.allowed) {
	webkit_policy_decision_ignore(decision);
	wxString host = FromStd(v.host);
	wxString reason = FromStd(v.reason);
	frame->CallAfter([frame, host, reason]() { frame->Blocked(reason, host); });
	return TRUE;
      }
    }
  }
#endif
  return FALSE;
}

// Certificate sign-in state (see on_authenticate)
struct CardFlow {
  std::string cert_uri, key_uri; // Chosen for this site process
  std::string pin;               // Typed, not yet sent
  guint pin_timer = 0;
  bool asking = false;           // The dialogs are open
  bool reloading = false;        // A failed handshake's error page is expected
  std::string pending_uri;       // The page that was loading
};
static CardFlow g_card;

static void on_load_changed(WebKitWebView *view, WebKitLoadEvent ev, gpointer data)
// The certificate of the engine's own connection, for pinning
{
  const char *uri = webkit_web_view_get_uri(view);
  if(ev == WEBKIT_LOAD_STARTED && uri && strncmp(uri, "https://", 8) == 0) {
    g_card.pending_uri = uri; // Loaded again after certificate sign-in
  }
  if(ev != WEBKIT_LOAD_COMMITTED) return;
  SiteFrame *frame = static_cast<SiteFrame *>(data);
  if(!uri || strncmp(uri, "https://", 8) != 0) return;
  GTlsCertificate *cert = nullptr;
  GTlsCertificateFlags errors = (GTlsCertificateFlags)0;
  if(!webkit_web_view_get_tls_info(view, &cert, &errors) || !cert) {
    // The engine's error page for a handshake refused while the
    // certificate and PIN are chosen; the page is loaded again
    if(g_card.reloading) return;
    frame->EngineCertificate(std::string(), true);
    return;
  }
  g_card.reloading = false;
  frame->EngineCertificate(der_fingerprint(cert), errors != 0);
}

// ------------------------------------------------------------------
// Smart card and YubiKey (PIV) certificate sign-in (12/02/2026)
// ------------------------------------------------------------------
// The engine gives up on a TLS handshake that waits more than about 10
// seconds, too short to choose a certificate and type a PIN. So the
// first request is refused at once, the person chooses the certificate
// and types the PIN with no handshake waiting, and the page is loaded
// again: then the certificate and the PIN are given at once. The PIN
// is sent once per typing (a wrong PIN uses up one of the card's
// tries) and is wiped when sent, or after a minute if not asked for.

static void wipe_card_pin()
{
  sbtools::Wipe(g_card.pin);
  if(g_card.pin_timer) {
    g_source_remove(g_card.pin_timer);
    g_card.pin_timer = 0;
  }
}

static bool cert_host_allowed(const sbpolicy::SiteProfile &p, const std::string &host)
{
  return !host.empty() && sbpolicy::CheckNavigation(p, "https://" + host + "/", false).allowed;
}

static void card_dialogs(SiteFrame *frame, WebKitWebView *view, const std::string &host,
			 GTlsPasswordFlags flags, bool pin_only)
// The person chooses the certificate (unless chosen already) and types
// the PIN; then the page is loaded again
{
  g_card.asking = true;
  const sbpolicy::SiteProfile &p = frame->Profile();
  bool login = true;
  if(!pin_only || g_card.cert_uri.empty()) {
    std::vector<sbcard::CardCert> certs;
    std::string err;
    bool listed = sbcard::ListCertificates(certs, err);
    if(!listed || certs.empty()) {
      g_card.asking = g_card.reloading = false;
      frame->Notice(FromStd(host) + " asks for a certificate from a smart card or YubiKey, "
		    "and " + (listed ? wxString("no card certificate was found. Insert the card "
						"or YubiKey and choose Reload.") :
			      "the cards could not be read: " + FromStd(err)), wxICON_WARNING);
      sbpolicy::Audit(p.id, "certificate sign-in: no card certificate");
      return;
    }
    wxArrayString lines;
    for(const auto &c : certs) lines.Add(FromStd(sbcard::Describe(c)));
    wxSingleChoiceDialog dlg(frame, FromStd(host) + " asks for a certificate to sign you in.\n"
			     "Choose the certificate on your smart card or YubiKey:",
			     "Certificate sign-in - " + FromStd(p.name), lines);
    dlg.SetSelection(0);
    int pick = dlg.ShowModal() == wxID_OK ? dlg.GetSelection() : -1;
    if(pick < 0 || pick >= (int)certs.size()) {
      g_card.asking = g_card.reloading = false;
      sbpolicy::Audit(p.id, "certificate sign-in cancelled on " + host);
      return;
    }
    g_card.cert_uri = certs[pick].cert_uri;
    g_card.key_uri = certs[pick].key_uri;
    login = certs[pick].login_required;
  }
  if(login) {
    wxString prompt = "PIN of your smart card or YubiKey (PIV), for " + FromStd(host);
    if(flags & G_TLS_PASSWORD_RETRY) prompt += "\n\nThe PIN was not accepted.";
    if(flags & G_TLS_PASSWORD_MANY_TRIES) prompt += "\nSeveral wrong PINs were entered.";
    if(flags & G_TLS_PASSWORD_FINAL_TRY) {
      if(wxMessageBox("This is the LAST try: one more wrong PIN locks the card or YubiKey.\n\n"
		      "Enter the PIN anyway?", "Smart card PIN",
		      wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, frame) != wxYES) {
	g_card.asking = g_card.reloading = false;
	sbpolicy::Audit(p.id, "card PIN not entered (final try)");
	return;
      }
      prompt += "\nLAST TRY: a wrong PIN locks the card.";
    }
    std::string pin;
    if(!sbtools::AskPassword(frame, prompt, "Smart card PIN - " + FromStd(p.name), pin) ||
       pin.empty()) {
      sbtools::Wipe(pin);
      g_card.asking = g_card.reloading = false;
      sbpolicy::Audit(p.id, "card PIN cancelled");
      return;
    }
    wipe_card_pin();
    g_card.pin = pin;
    sbtools::Wipe(pin);
    g_card.pin_timer = g_timeout_add_seconds(60, [](gpointer) -> gboolean {
      g_card.pin_timer = 0;
      sbtools::Wipe(g_card.pin);
      return G_SOURCE_REMOVE;
    }, nullptr);
  }
  g_card.asking = false;
  g_card.reloading = true;
  std::string uri = g_card.pending_uri.empty() ? p.start_url : g_card.pending_uri;
  sbpolicy::Audit(p.id, std::string("card certificate chosen") + (login ? ", PIN typed" : "") +
		  ", loading the page again");
  webkit_web_view_load_uri(view, uri.c_str());
}

static gboolean on_authenticate(WebKitWebView *view, WebKitAuthenticationRequest *req,
				gpointer data)
{
  SiteFrame *frame = static_cast<SiteFrame *>(data);
  WebKitAuthenticationScheme scheme = webkit_authentication_request_get_scheme(req);
  if(scheme != WEBKIT_AUTHENTICATION_SCHEME_CLIENT_CERTIFICATE_REQUESTED &&
     scheme != WEBKIT_AUTHENTICATION_SCHEME_CLIENT_CERTIFICATE_PIN_REQUESTED) {
    return FALSE; // The engine's own handling
  }
  const sbpolicy::SiteProfile &p = frame->Profile();
  const char *h = webkit_authentication_request_get_host(req);
  std::string host = h ? h : "";
  if(!p.allow_client_cert || !cert_host_allowed(p, host)) {
    webkit_authentication_request_cancel(req);
    sbpolicy::Audit(p.id, "certificate request refused: " + host);
    if(!p.allow_client_cert && scheme == WEBKIT_AUTHENTICATION_SCHEME_CLIENT_CERTIFICATE_REQUESTED) {
      wxString text = FromStd(host) + " asked for a smart card or YubiKey certificate. To use "
	"one, turn on certificate sign-in in the site's settings (Sign-in tab).";
      frame->CallAfter([frame, text]() { frame->Notice(text); });
    }
    return TRUE;
  }
  if(scheme == WEBKIT_AUTHENTICATION_SCHEME_CLIENT_CERTIFICATE_REQUESTED) {
#if !GLIB_CHECK_VERSION(2, 68, 0)
    // 12/04/2026: GLib before 2.68 (RHEL 8) cannot make a certificate
    // from a smart card, so certificate sign-in is not available there
    webkit_authentication_request_cancel(req);
    sbpolicy::Audit(p.id, "certificate request refused (GLib too old for smart cards): " + host);
    frame->CallAfter([frame]() {
      frame->Notice("Smart card and YubiKey certificate sign-in needs GLib 2.68 or later "
		    "(RHEL 9 and later); this system's GLib is older.");
    });
    return TRUE;
#else
    if(!g_card.cert_uri.empty()) {
      GError *error = nullptr;
      GTlsCertificate *cert = g_tls_certificate_new_from_pkcs11_uris(g_card.cert_uri.c_str(),
								     g_card.key_uri.c_str(), &error);
      if(cert) {
	WebKitCredential *cred =
	  webkit_credential_new_for_certificate(cert, WEBKIT_CREDENTIAL_PERSISTENCE_FOR_SESSION);
	webkit_authentication_request_authenticate(req, cred);
	webkit_credential_free(cred);
	g_object_unref(cert);
	sbpolicy::Audit(p.id, "card certificate given to " + host);
	return TRUE;
      }
      if(error) g_error_free(error);
      g_card.cert_uri.clear(); // Card removed: choose again
      g_card.key_uri.clear();
    }
    webkit_authentication_request_cancel(req);
    if(!g_card.asking) {
      g_card.reloading = true;
      frame->CallAfter([frame, view, host]() {
	card_dialogs(frame, view, host, (GTlsPasswordFlags)0, false);
      });
    }
    return TRUE;
#endif
  }
  // The PIN
  GTlsPasswordFlags flags = webkit_authentication_request_get_certificate_pin_flags(req);
  if(!g_card.pin.empty() && !(flags & G_TLS_PASSWORD_RETRY)) {
    WebKitCredential *cred = webkit_credential_new_for_certificate_pin(
      g_card.pin.c_str(), WEBKIT_CREDENTIAL_PERSISTENCE_NONE);
    wipe_card_pin();
    webkit_authentication_request_authenticate(req, cred);
    webkit_credential_free(cred);
    sbpolicy::Audit(p.id, "card PIN given to the card for " + host);
    return TRUE;
  }
  // A wrong PIN, or none typed yet: the person types it (again)
  wipe_card_pin();
  webkit_authentication_request_cancel(req);
  if(flags & G_TLS_PASSWORD_RETRY) sbpolicy::Audit(p.id, "card PIN not accepted");
  if(!g_card.asking) {
    g_card.reloading = true;
    frame->CallAfter([frame, view, host, flags]() { card_dialogs(frame, view, host, flags, true); });
  }
  return TRUE;
}

// ------------------------------------------------------------------
// Security keys (FIDO2, U2F) and passkeys: the WebAuthn bridge
// (12/02/2026)
// ------------------------------------------------------------------
// WebKitGTK has no WebAuthn. On sites that allow security keys, a
// script added to the top frame (fido_js.h) gives the page
// navigator.credentials and sends its requests here with a token only
// that script knows. The origin comes from the engine's own address
// for the window (https, an allowed host, after the TLS and pin
// checks), never from the request; the relying party must be that host
// or a parent domain that is not a public suffix. The person touches
// the key for every request, and types the key's PIN when the key
// needs it; the PIN goes to the key once and is wiped.
#if SB_FIDO_BRIDGE

struct FidoJob {
  bool create = false;
  std::string host, origin, rp_id, app_id, uv, client_data, pin;
  bool used_app_id = false;
  int timeout_ms = 60000;
  sbfido::MakeRequest make;
  sbfido::GetRequest get;
  WebKitScriptMessageReply *reply = nullptr;
  JSCContext *ctx = nullptr;
  ~FidoJob()
  {
    sbtools::Wipe(pin);
    if(reply) webkit_script_message_reply_unref(reply);
    if(ctx) g_object_unref(ctx);
  }
};

struct FidoFlow {
  WebKitWebView *view = nullptr;
  std::string token;
  bool busy = false;
  double req_id = 0;
  std::unique_ptr<sbfido::Key> key;
  std::thread worker;
  wxDialog *touch = nullptr;
  std::shared_ptr<FidoJob> job;
};
static FidoFlow g_fido;

static const psl_ctx_t *public_suffixes()
{
  static psl_ctx_t *latest = psl_latest(nullptr);
  return latest ? latest : psl_builtin();
}

static std::string fido_error(const char *name, const std::string &message)
{
  return std::string("{\"ok\":false,\"name\":") + sbpolicy::JsonString(name) +
    ",\"message\":" + sbpolicy::JsonString(message) + "}";
}

static void fido_reply(WebKitScriptMessageReply *reply, JSCContext *ctx, const std::string &json)
{
  JSCValue *v = jsc_value_new_string(ctx, json.c_str());
  webkit_script_message_reply_return_value(reply, v);
  g_object_unref(v);
}

static void fido_finish(const std::string &json)
// Answers the page and ends the request
{
  if(g_fido.touch) {
    g_fido.touch->Destroy();
    g_fido.touch = nullptr;
  }
  if(g_fido.worker.joinable()) g_fido.worker.join();
  std::shared_ptr<FidoJob> job = std::move(g_fido.job);
  if(job && job->reply) fido_reply(job->reply, job->ctx, json);
  g_fido.key.reset();
  g_fido.busy = false;
}

static bool js_string(JSCValue *obj, const char *name, size_t max, std::string &out)
{
  out.clear();
  JSCValue *v = jsc_value_object_get_property(obj, name);
  bool ok = false;
  if(v && jsc_value_is_string(v)) {
    char *s = jsc_value_to_string(v);
    if(s) {
      out = s;
      g_free(s);
      ok = out.size() <= max;
    }
  }
  else if(v && jsc_value_is_undefined(v)) ok = true;
  if(v) g_object_unref(v);
  if(!ok) out.clear();
  return ok;
}

static bool js_bytes(JSCValue *obj, const char *name, size_t min, size_t max, std::string &out)
{
  std::string text;
  if(!js_string(obj, name, max * 4 / 3 + 4, text)) return false;
  return sbpolicy::FromBase64Url(text, out) && out.size() >= min && out.size() <= max;
}

static double js_number(JSCValue *obj, const char *name)
{
  JSCValue *v = jsc_value_object_get_property(obj, name);
  double d = 0;
  if(v && jsc_value_is_number(v)) d = jsc_value_to_double(v);
  if(v) g_object_unref(v);
  return d;
}

static bool js_list(JSCValue *obj, const char *name, size_t max_items,
		    std::function<bool(JSCValue *)> each)
{
  JSCValue *v = jsc_value_object_get_property(obj, name);
  bool ok = false;
  if(v && jsc_value_is_array(v)) {
    double n = js_number(v, "length");
    ok = n >= 0 && n <= (double)max_items;
    for(guint i = 0; ok && i < (guint)n; i++) {
      JSCValue *item = jsc_value_object_get_property_at_index(v, i);
      ok = item && each(item);
      if(item) g_object_unref(item);
    }
  }
  else if(v && jsc_value_is_undefined(v)) ok = true;
  if(v) g_object_unref(v);
  return ok;
}

static std::string sha256_bytes(const std::string &s)
{
  unsigned char d[SHA256_DIGEST_LENGTH];
  SHA256(reinterpret_cast<const unsigned char *>(s.data()), s.size(), d);
  return std::string(reinterpret_cast<char *>(d), sizeof(d));
}

static bool fido_ask_pin(SiteFrame *frame, FidoJob &job, const wxString &why)
// The person types the key's PIN; false if cancelled or blocked
{
  const sbpolicy::SiteProfile &p = frame->Profile();
  int left = g_fido.key ? g_fido.key->PinRetries() : -1;
  if(left == 0) {
    wxMessageBox("The security key's PIN is blocked. Reset the key with its maker's tool "
		 "(this deletes its passkeys and registrations).", "Security key",
		 wxOK | wxICON_ERROR, frame);
    sbpolicy::Audit(p.id, "security key PIN blocked");
    return false;
  }
  wxString prompt = why + "PIN of your security key, for " + FromStd(job.host);
  if(left > 0 && left <= 3) prompt += wxString::Format("\n\n%d tries left before the key "
						       "locks.", left);
  if(left == 1) {
    if(wxMessageBox("This is the LAST try: one more wrong PIN blocks the security key.\n\n"
		    "Enter the PIN anyway?", "Security key PIN",
		    wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, frame) != wxYES) {
      sbpolicy::Audit(p.id, "security key PIN not entered (final try)");
      return false;
    }
  }
  sbtools::Wipe(job.pin);
  if(!sbtools::AskPassword(frame, prompt, "Security key PIN - " + FromStd(p.name), job.pin) ||
     job.pin.empty()) {
    sbtools::Wipe(job.pin);
    sbpolicy::Audit(p.id, "security key PIN cancelled");
    return false;
  }
  return true;
}

static void fido_done(SiteFrame *frame, sbfido::Status st, const sbfido::MakeResult &made,
		      const std::vector<sbfido::GetResult> &got);

static void fido_run(SiteFrame *frame)
// Asks for the touch and runs the request on a worker thread
{
  FidoJob &job = *g_fido.job;
  sbfido::Key *key = g_fido.key.get();
  wxDialog *d = new wxDialog(frame, wxID_ANY, "Security key - " + FromStd(frame->Profile().name),
			     wxDefaultPosition, wxDefaultSize, wxCAPTION);
  wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
  wxString what = job.create ? "register it with " : "sign in to ";
  s->Add(new wxStaticText(d, wxID_ANY, "Touch your security key to " + what +
			  FromStd(job.host) + ".\n\n" + FromStd(key->Name())), 0, wxALL, 12);
  wxButton *cancel = new wxButton(d, wxID_CANCEL, "Cancel");
  d->Bind(wxEVT_BUTTON, [key, cancel](wxCommandEvent &) {
    cancel->Disable();
    key->Cancel();
  }, wxID_CANCEL);
  s->Add(cancel, 0, wxALIGN_RIGHT | wxLEFT | wxRIGHT | wxBOTTOM, 12);
  d->SetSizerAndFit(s);
  d->CentreOnParent();
  d->Show();
  g_fido.touch = d;

  std::shared_ptr<FidoJob> jp = g_fido.job;
  std::string pin = job.pin;
  sbtools::Wipe(job.pin);
  key->SetTimeout(job.timeout_ms);
  g_fido.worker = std::thread([frame, key, jp, pin]() mutable {
    sbfido::Status st;
    sbfido::MakeResult made;
    std::vector<sbfido::GetResult> got;
    if(jp->create) {
      st = key->Make(jp->make, pin, made);
    }
    else {
      sbfido::GetRequest req = jp->get;
      if(!jp->app_id.empty() && !req.allow.empty()) {
	// A key registered with the old U2F API answers for the AppID:
	// check without a touch which one it has
	sbfido::GetRequest probe = req;
	probe.up = false;
	std::vector<sbfido::GetResult> none;
	if(key->Get(probe, std::string(), none) == sbfido::Status::NoCredential) {
	  probe.rp_id = jp->app_id;
	  if(key->Get(probe, std::string(), none) == sbfido::Status::Ok) {
	    req.rp_id = jp->app_id;
	    jp->used_app_id = true;
	  }
	}
      }
      st = key->Get(req, pin, got);
    }
    sbtools::Wipe(pin);
    frame->CallAfter([frame, st, made, got]() { fido_done(frame, st, made, got); });
  });
}

static void fido_done(SiteFrame *frame, sbfido::Status st, const sbfido::MakeResult &made,
		      const std::vector<sbfido::GetResult> &got)
{
  if(!g_fido.job) return;
  FidoJob &job = *g_fido.job;
  const sbpolicy::SiteProfile &p = frame->Profile();
  if(g_fido.touch) {
    g_fido.touch->Destroy();
    g_fido.touch = nullptr;
  }
  if(g_fido.worker.joinable()) g_fido.worker.join();
  using sbfido::Status;
  if(st == Status::Ok && job.create) {
    std::string att = sbpolicy::NoneAttestationObject(made.auth_data);
    if(att.empty()) {
      fido_finish(fido_error("NotAllowedError", "The security key's answer was malformed."));
      return;
    }
    std::string auth = made.auth_data;
    if((unsigned char)auth[32] & 0x40) std::fill(auth.begin() + 37, auth.begin() + 53, '\0');
    std::string json = "{\"ok\":true,\"id\":\"" + sbpolicy::Base64Url(made.cred_id) +
      "\",\"clientDataJSON\":\"" + sbpolicy::Base64Url(job.client_data) +
      "\",\"attestationObject\":\"" + sbpolicy::Base64Url(att) +
      "\",\"authenticatorData\":\"" + sbpolicy::Base64Url(auth) +
      "\",\"publicKey\":\"" + sbpolicy::Base64Url(made.public_key) +
      "\",\"alg\":" + std::to_string(made.alg) +
      ",\"rk\":" + (job.make.resident ? "true" : "false") + "}";
    sbpolicy::Audit(p.id, "security key registered with " + job.host);
    fido_finish(json);
    return;
  }
  if(st == Status::Ok) {
    size_t pick = 0;
    if(got.size() > 1) {
      wxArrayString names;
      for(const auto &g : got) {
	names.Add(g.user_name.empty() ? wxString("(no name)") : FromStd(g.user_name));
      }
      wxSingleChoiceDialog dlg(frame, "Choose the account to sign in to " + FromStd(job.host) +
			       ":", "Security key - " + FromStd(p.name), names);
      dlg.SetSelection(0);
      if(dlg.ShowModal() != wxID_OK) {
	sbpolicy::Audit(p.id, "security key sign-in cancelled on " + job.host);
	fido_finish(fido_error("NotAllowedError", "Cancelled."));
	return;
      }
      pick = (size_t)dlg.GetSelection();
      if(pick >= got.size()) pick = 0;
    }
    const sbfido::GetResult &g = got[pick];
    std::string json = "{\"ok\":true,\"id\":\"" + sbpolicy::Base64Url(g.cred_id) +
      "\",\"clientDataJSON\":\"" + sbpolicy::Base64Url(job.client_data) +
      "\",\"authenticatorData\":\"" + sbpolicy::Base64Url(g.auth_data) +
      "\",\"signature\":\"" + sbpolicy::Base64Url(g.sig) +
      "\",\"userHandle\":\"" + sbpolicy::Base64Url(g.user_id) +
      "\",\"appid\":" + (job.used_app_id ? "true" : "false") + "}";
    sbpolicy::Audit(p.id, "security key sign-in to " + job.host);
    fido_finish(json);
    return;
  }
  if(st == Status::PinRequired || st == Status::PinInvalid) {
    wxString why = st == Status::PinInvalid ? "The PIN was not accepted.\n\n" : "";
    if(st == Status::PinInvalid) sbpolicy::Audit(p.id, "security key PIN not accepted");
    if(fido_ask_pin(frame, job, why)) {
      fido_run(frame);
      return;
    }
    fido_finish(fido_error("NotAllowedError", "Cancelled."));
    return;
  }
  wxString text;
  const char *name = "NotAllowedError";
  switch(st) {
  case Status::Excluded:
    text = "This security key is already registered with " + FromStd(job.host) + ".";
    name = "InvalidStateError";
    break;
  case Status::NoCredential:
    text = "This security key is not registered with " + FromStd(job.host) +
      ". Use the key you registered, or another way to sign in.";
    break;
  case Status::PinBlocked:
    text = "The security key's PIN is blocked. Reset the key with its maker's tool "
      "(this deletes its passkeys and registrations).";
    break;
  case Status::NotSupported:
    text = "The security key does not support what " + FromStd(job.host) + " asked for.";
    name = "NotSupportedError";
    break;
  case Status::Error:
    text = "The security key reported an error. Unplug it, plug it in again and retry.";
    break;
  default:
    break; // Cancelled or timed out: no message
  }
  sbpolicy::Audit(p.id, "security key " + std::string(job.create ? "registration" : "sign-in") +
		  " on " + job.host + ": " + sbfido::StatusText(st));
  if(!text.empty()) frame->Notice(text, wxICON_WARNING);
  fido_finish(fido_error(name, sbfido::StatusText(st)));
}

static void fido_start(SiteFrame *frame)
{
  FidoJob &job = *g_fido.job;
  const sbpolicy::SiteProfile &p = frame->Profile();
  for(;;) {
    std::string err;
    g_fido.key = sbfido::Key::OpenFirst(err);
    if(g_fido.key) break;
    if(wxMessageBox(FromStd(job.host) + " asks for your security key.\n\n" + FromStd(err) +
		    "\n\nPlug in the key and choose OK, or choose Cancel.", "Security key - " +
		    FromStd(p.name), wxOK | wxCANCEL | wxICON_INFORMATION, frame) != wxOK) {
      sbpolicy::Audit(p.id, "security key request cancelled on " + job.host + " (no key)");
      fido_finish(fido_error("NotAllowedError", "No security key."));
      return;
    }
  }
  // The PIN when the site asks the key to check who is using it; a key
  // that needs it anyway answers PinRequired and the PIN is asked then
  bool need_pin = g_fido.key->HasPin() &&
    (job.uv == "required" || (job.uv == "preferred" && !job.create) ||
     (job.create && job.uv != "discouraged"));
  if(need_pin && !fido_ask_pin(frame, job, wxString())) {
    fido_finish(fido_error("NotAllowedError", "Cancelled."));
    return;
  }
  fido_run(frame);
}

static gboolean on_fido_message(WebKitUserContentManager *, JSCValue *msg,
				WebKitScriptMessageReply *reply, gpointer data)
{
  SiteFrame *frame = static_cast<SiteFrame *>(data);
  const sbpolicy::SiteProfile &p = frame->Profile();
  JSCContext *ctx = jsc_value_get_context(msg);
  auto refuse = [&](const char *name, const std::string &why) {
    sbpolicy::Audit(p.id, "security key request refused: " + why);
    fido_reply(reply, ctx, fido_error(name, why));
    return TRUE;
  };
  if(!jsc_value_is_object(msg)) return refuse("NotAllowedError", "malformed request");
  std::string token, op;
  js_string(msg, "token", 64, token);
  if(token.size() != g_fido.token.size() || g_fido.token.empty() ||
     CRYPTO_memcmp(token.data(), g_fido.token.data(), token.size()) != 0) {
    return refuse("NotAllowedError", "request without the page's token (another frame?)");
  }
  js_string(msg, "op", 16, op);
  double id = js_number(msg, "id");
  if(op == "cancel") {
    if(g_fido.busy && id == g_fido.req_id && g_fido.key && g_fido.worker.joinable()) {
      g_fido.key->Cancel();
    }
    fido_reply(reply, ctx, "{\"ok\":true}");
    return TRUE;
  }
  if(op != "create" && op != "get") return refuse("NotAllowedError", "unknown request");

  // The page: the engine's address, an allowed host, checks passed
  const char *uri = g_fido.view ? webkit_web_view_get_uri(g_fido.view) : nullptr;
  std::string url = uri ? uri : "";
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(p, url, true);
  std::string host = v.host;
  for(char &c : host) c = (char)tolower((unsigned char)c);
  if(url.compare(0, 8, "https://") != 0 || !v.allowed || host.empty() || !frame->PageTrusted()) {
    return refuse("SecurityError", "the page did not pass the site's checks: " + host);
  }
  if(g_fido.busy) return refuse("NotAllowedError", "another security key request is open");

  auto job = std::make_shared<FidoJob>();
  job->create = op == "create";
  job->host = host;
  job->origin = "https://" + host;
  std::string rp, challenge;
  // Field names, never values, in the log. A challenge has no size
  // limit in WebAuthn (Google's are large): 16 KB is ample.
  if(!js_string(msg, "rpId", 253, rp)) return refuse("TypeError", "bad rpId from " + host);
  if(!js_bytes(msg, "challenge", 1, 16384, challenge)) {
    return refuse("TypeError", "bad challenge from " + host);
  }
  if(!js_string(msg, "uv", 32, job->uv)) {
    return refuse("TypeError", "bad userVerification from " + host);
  }
  for(char &c : rp) c = (char)tolower((unsigned char)c);
  if(rp.empty()) rp = host;
  const psl_ctx_t *psl = public_suffixes();
  if(!sbpolicy::RpIdMatches(host, rp) ||
     (rp != host && (!psl || psl_is_public_suffix(psl, rp.c_str())))) {
    return refuse("SecurityError", "relying party " + rp + " does not match " + host);
  }
  job->rp_id = rp;
  double t = js_number(msg, "timeout");
  job->timeout_ms = t >= 30000 && t <= 120000 ? (int)t : (t > 120000 ? 120000 : 60000);
  job->client_data = sbpolicy::ClientDataJson(job->create ? "webauthn.create" : "webauthn.get",
					      sbpolicy::Base64Url(challenge), job->origin);
  std::string cdh = sha256_bytes(job->client_data);
  auto id_list = [](std::vector<std::string> &out) {
    return [&out](JSCValue *item) {
      std::string bytes;
      if(!jsc_value_is_string(item)) return false;
      char *s = jsc_value_to_string(item);
      std::string text = s ? s : "";
      g_free(s);
      if(text.size() > 2800 || !sbpolicy::FromBase64Url(text, bytes) || bytes.empty() ||
	 bytes.size() > 2048) return false;
      out.push_back(bytes);
      return true;
    };
  };
  if(job->create) {
    sbfido::MakeRequest &m = job->make;
    std::string resident;
    m.rp_id = rp;
    m.cdh = cdh;
    const char *bad = nullptr;
    if(!js_string(msg, "rpName", 1024, m.rp_name)) bad = "rp.name";
    else if(!js_bytes(msg, "userId", 1, 64, m.user_id)) bad = "user.id";
    else if(!js_string(msg, "userName", 1024, m.user_name)) bad = "user.name";
    else if(!js_string(msg, "userDisplay", 1024, m.user_display)) bad = "user.displayName";
    else if(!js_string(msg, "residentKey", 32, resident)) bad = "residentKey";
    else if(!js_list(msg, "exclude", 256, id_list(m.exclude))) bad = "excludeCredentials";
    else if(!js_list(msg, "algs", 64, [&m](JSCValue *item) {
	if(!jsc_value_is_number(item)) return false;
	m.algs.push_back((int)jsc_value_to_double(item));
	return true;
      })) bad = "pubKeyCredParams";
    if(bad) return refuse("TypeError", std::string("bad ") + bad + " from " + host);
    if(m.rp_name.empty()) m.rp_name = rp;
    m.resident = resident == "required";
  }
  else {
    sbfido::GetRequest &g = job->get;
    g.rp_id = rp;
    g.cdh = cdh;
    if(!js_list(msg, "allow", 256, id_list(g.allow))) {
      return refuse("TypeError", "bad allowCredentials from " + host);
    }
    if(!js_string(msg, "appid", 2048, job->app_id)) {
      return refuse("TypeError", "bad appid extension from " + host);
    }
    if(!job->app_id.empty() && !sbpolicy::AppIdAllowed(rp, job->app_id)) {
      sbpolicy::Audit(p.id, "security key: AppID " + job->app_id + " ignored for " + host);
      job->app_id.clear();
    }
  }
  job->reply = webkit_script_message_reply_ref(reply);
  job->ctx = JSC_CONTEXT(g_object_ref(ctx));
  g_fido.busy = true;
  g_fido.req_id = id;
  g_fido.job = job;
  sbpolicy::Audit(p.id, std::string("security key ") +
		  (job->create ? "registration" : "sign-in") + " asked by " + host);
  wxWeakRef<SiteFrame> weak(frame);
  frame->CallAfter([weak]() { if(weak) fido_start(weak.get()); });
  return TRUE;
}

static void fido_attach(WebKitWebView *view, SiteFrame *frame)
{
  const sbpolicy::SiteProfile &p = frame->Profile();
  if(!p.allow_security_key || !p.allow_javascript || !sbfido::Available()) return;
  unsigned char rnd[24];
  if(RAND_bytes(rnd, sizeof(rnd)) != 1) return;
  g_fido.view = view;
  g_fido.token = sbpolicy::Base64Url(std::string(reinterpret_cast<char *>(rnd), sizeof(rnd)));
  OPENSSL_cleanse(rnd, sizeof(rnd));
  std::string src = kFidoScript;
  size_t at = src.find("@SBTOKEN@");
  if(at == std::string::npos) return;
  src.replace(at, 9, g_fido.token);
  WebKitUserContentManager *ucm = webkit_web_view_get_user_content_manager(view);
  g_signal_connect(ucm, "script-message-with-reply-received::sbfido",
		   G_CALLBACK(on_fido_message), frame);
  webkit_user_content_manager_register_script_message_handler_with_reply(ucm, "sbfido",
									  nullptr);
  WebKitUserScript *script = webkit_user_script_new(src.c_str(),
						    WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
						    WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,
						    nullptr, nullptr);
  webkit_user_content_manager_add_script(ucm, script);
  webkit_user_script_unref(script);
  sbtools::Wipe(src);
}

static void fido_detach(WebKitWebView *view, SiteFrame *frame)
{
  if(g_fido.worker.joinable()) {
    if(g_fido.key) g_fido.key->Cancel();
    g_fido.worker.join();
  }
  g_fido.touch = nullptr; // A child of the frame
  g_fido.job.reset();
  g_fido.key.reset();
  g_fido.busy = false;
  if(view) g_signal_handlers_disconnect_by_data(webkit_web_view_get_user_content_manager(view),
						frame);
  g_fido.view = nullptr;
}

#else
static void fido_attach(WebKitWebView *, SiteFrame *) { }
static void fido_detach(WebKitWebView *, SiteFrame *) { }
#endif

// ------------------------------------------------------------------
// Automatic sign-in fill (12/03/2026)
// ------------------------------------------------------------------
// A script in the browser's own isolated world ("sbrowser"), in every
// frame, watches for sign-in fields. When an empty, visible user name or
// password field appears it asks the browser, with its frame's real
// host (the page's scripts cannot reach this world or its messages).
// The browser answers only for an https host that is one of the site's
// own hosts, while the window's page passed the TLS and pin checks, and
// only with the fields asked for. Fields that already hold text (a
// user name the site remembers) are left alone; nothing is submitted.
static WebKitWebView *g_site_view = nullptr; // This process's one site view

#if WEBKIT_CHECK_VERSION(2, 40, 0)
static const char *kFillScript = R"SBJS(
(function() {
'use strict';
if(window.__sbFill) return;
window.__sbFill = true;
const mh = window.webkit && window.webkit.messageHandlers && window.webkit.messageHandlers.sbfill;
if(!mh) return;
const US = @US@, PS = @PS@;
const done = new WeakSet();
let busy = false, timer = 0, asks = 0;
function visible(e) {
  if(!e || e.disabled || e.readOnly || e.value) return false;
  const r = e.getBoundingClientRect();
  if(r.width < 4 || r.height < 4) return false;
  const s = getComputedStyle(e);
  return s.visibility !== 'hidden' && s.display !== 'none' && parseFloat(s.opacity || '1') > 0.1;
}
// 12/05/2026: fields inside web components (open shadow roots, such as
// Chase's sign-in) are found too, after the page's own document
function shadows(start) {
  const out = [];
  const todo = [start];
  let seen = 0;
  while(todo.length && out.length < 200) {
    const w = document.createTreeWalker(todo.shift(), NodeFilter.SHOW_ELEMENT);
    for(let n = w.nextNode(); n && seen < 50000; n = w.nextNode(), seen++) {
      if(n.shadowRoot) { out.push(n.shadowRoot); todo.push(n.shadowRoot); }
    }
  }
  return out;
}
function find_in(sel, root) {
  let list;
  try { list = root.querySelectorAll(sel); } catch(x) { return null; }
  for(const e of list) if(!done.has(e) && visible(e)) return e;
  return null;
}
function find(sel, root) {
  const r = root || document;
  const e = find_in(sel, r);
  if(e) return e;
  for(const sr of shadows(r)) {
    const f = find_in(sel, sr);
    if(f) return f;
  }
  return null;
}
function put(e, v) {
  const d = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value');
  e.focus();
  d.set.call(e, v);
  // composed: the events leave a shadow root, so the component sees them
  e.dispatchEvent(new Event('input', { bubbles: true, composed: true }));
  e.dispatchEvent(new Event('change', { bubbles: true, composed: true }));
  done.add(e);
}
function check() {
  timer = 0;
  if(busy || asks > 20 || location.protocol !== 'https:') return;
  const p = find(PS);
  let u = find(US);
  // A plain text field counts only next to a password field
  if(!u && p) u = find('input[type=text],input:not([type])', p.form || document);
  if(!u && !p) return;
  busy = true;
  asks++;
  mh.postMessage({ host: location.hostname, user: !!u, pass: !!p }).then((text) => {
    busy = false;
    let r = {};
    try { r = JSON.parse(text); } catch(x) { }
    if(u && typeof r.u === 'string' && r.u) put(u, r.u);
    if(p && typeof r.p === 'string' && r.p) put(p, r.p);
    r = null;
  }, () => { busy = false; });
}
function later() { if(!timer) timer = setTimeout(check, 400); }
new MutationObserver(later).observe(document.documentElement,
  { childList: true, subtree: true, attributes: true, attributeFilter: ['style', 'class', 'hidden', 'type'] });
document.addEventListener('focusin', later, true);
later();
// Web components draw their fields after the page loads, without a
// change the observer above sees
for(const ms of [1500, 4000, 8000]) setTimeout(later, ms);
})();
)SBJS";

static gboolean on_fill_message(WebKitUserContentManager *, JSCValue *msg,
				WebKitScriptMessageReply *reply, gpointer data)
{
  SiteFrame *frame = static_cast<SiteFrame *>(data);
  const sbpolicy::SiteProfile &p = frame->Profile();
  JSCContext *ctx = jsc_value_get_context(msg);
  std::string json = "{}";
  std::string host;
  bool want_user = false, want_pass = false;
  if(jsc_value_is_object(msg)) {
    JSCValue *h = jsc_value_object_get_property(msg, "host");
    if(h && jsc_value_is_string(h)) {
      char *s = jsc_value_to_string(h);
      if(s) host = s;
      g_free(s);
    }
    if(h) g_object_unref(h);
    JSCValue *u = jsc_value_object_get_property(msg, "user");
    JSCValue *w = jsc_value_object_get_property(msg, "pass");
    want_user = u && jsc_value_to_boolean(u);
    want_pass = w && jsc_value_to_boolean(w);
    if(u) g_object_unref(u);
    if(w) g_object_unref(w);
  }
  for(char &c : host) c = (char)tolower((unsigned char)c);
  // The window's page and the asking frame: https on the site's own
  // hosts (not frame-only hosts), with the checks passed
  bool ok = p.auto_fill && !g_loginPass.empty() && frame->PageTrusted() && !host.empty() &&
    host.size() <= 253 && sbpolicy::CheckNavigation(p, "https://" + host + "/", true).allowed &&
    (want_user || want_pass);
  if(ok) {
    WebKitWebView *view = g_site_view;
    const char *top = view ? webkit_web_view_get_uri(view) : nullptr;
    ok = top && strncmp(top, "https://", 8) == 0 &&
      sbpolicy::CheckNavigation(p, top, true).allowed;
  }
  if(ok) {
    json = "{";
    if(want_user && !g_loginUser.empty()) json += "\"u\":" + sbpolicy::JsonString(g_loginUser);
    if(want_pass) {
      if(json.size() > 1) json += ",";
      json += "\"p\":" + sbpolicy::JsonString(g_loginPass);
    }
    json += "}";
    sbpolicy::Audit(p.id, std::string("sign-in filled automatically on ") + host + " (" +
		    (want_user && !g_loginUser.empty() ? (want_pass ? "user name, password" :
							  "user name") : "password") + ")");
  }
  JSCValue *v = jsc_value_new_string(ctx, json.c_str());
  sbtools::Wipe(json);
  webkit_script_message_reply_return_value(reply, v);
  g_object_unref(v);
  return TRUE;
}

static std::string js_quote(const std::string &s)
{
  return sbpolicy::JsonString(s);
}

static void fill_attach(WebKitWebView *view, SiteFrame *frame)
{
  const sbpolicy::SiteProfile &p = frame->Profile();
  if(!p.auto_fill || !p.vault_login || g_loginPass.empty()) return;
  std::string us = p.login_user_selector.empty() ?
    "input[autocomplete~=username],input[type=email],input[name*=user i],input[id*=user i],"
    "input[name*=login i],input[id*=login i],input[name*=email i],input[id*=email i]" :
    p.login_user_selector;
  std::string ps = p.login_pass_selector.empty() ? "input[type=password]" : p.login_pass_selector;
  std::string src = kFillScript;
  size_t at = src.find("@US@");
  src.replace(at, 4, js_quote(us));
  at = src.find("@PS@");
  src.replace(at, 4, js_quote(ps));
  WebKitUserContentManager *ucm = webkit_web_view_get_user_content_manager(view);
  g_signal_connect(ucm, "script-message-with-reply-received::sbfill",
		   G_CALLBACK(on_fill_message), frame);
  webkit_user_content_manager_register_script_message_handler_with_reply(ucm, "sbfill",
									  "sbrowser");
  WebKitUserScript *script = webkit_user_script_new_for_world(
    src.c_str(), WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES, WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_END,
    "sbrowser", nullptr, nullptr);
  webkit_user_content_manager_add_script(ucm, script);
  webkit_user_script_unref(script);
}
#else
static void fill_attach(WebKitWebView *, SiteFrame *) { }
#endif

static gboolean on_permission(WebKitWebView *, WebKitPermissionRequest *req, gpointer data)
{
  SiteFrame *frame = static_cast<SiteFrame *>(data);
  const sbpolicy::SiteProfile &p = frame->Profile();
  bool allowed = false;
  wxString what = "a permission";
  if(WEBKIT_IS_GEOLOCATION_PERMISSION_REQUEST(req)) {
    allowed = p.allow_geolocation; what = "your location";
  }
  else if(WEBKIT_IS_NOTIFICATION_PERMISSION_REQUEST(req)) {
    allowed = p.allow_notifications; what = "notifications";
  }
  else if(WEBKIT_IS_USER_MEDIA_PERMISSION_REQUEST(req)) {
    allowed = p.allow_media_devices; what = "the camera or microphone";
  }
#if WEBKIT_CHECK_VERSION(2, 42, 0)
  else if(WEBKIT_IS_CLIPBOARD_PERMISSION_REQUEST(req)) {
    allowed = p.allow_js_clipboard; what = "the clipboard";
  }
#endif
  // Everything else (pointer lock, media keys for DRM, storage access
  // for other sites, device information) is always refused
  if(allowed) {
    int answer = wxMessageBox("The site asks to use " + what + ". Allow it for this session?",
			      FromStd(p.name), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, frame);
    if(answer == wxYES) {
      webkit_permission_request_allow(req);
      sbpolicy::Audit(p.id, "permission allowed by the user: " + ToStd(what));
      return TRUE;
    }
  }
  webkit_permission_request_deny(req);
  sbpolicy::Audit(p.id, "permission refused: " + ToStd(what));
  frame->CallAfter([frame, what]() {
    frame->Notice("Refused the site's request to use " + what + ".", wxICON_WARNING);
  });
  return TRUE;
}

static gboolean on_decide_destination(WebKitDownload *download, gchar *suggested, gpointer data)
{
  SiteFrame *frame = static_cast<SiteFrame *>(data);
  wxString name = suggested ? wxString::FromUTF8(suggested) : wxString("download");
  name = wxFileName(name).GetFullName(); // No folders from the site
  wxFileDialog dlg(frame, "Save the downloaded file", wxGetHomeDir(), name,
		   wxFileSelectorDefaultWildcardStr, wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
  if(dlg.ShowModal() != wxID_OK) {
    webkit_download_cancel(download);
    return TRUE;
  }
  gchar *uri = g_filename_to_uri(dlg.GetPath().fn_str(), nullptr, nullptr);
  if(uri) {
    webkit_download_set_destination(download, uri);
    g_free(uri);
  }
  else webkit_download_cancel(download);
  sbpolicy::Audit(frame->Profile().id, "download saved by the user");
  return TRUE;
}

static void on_download_started(WebKitWebContext *, WebKitDownload *download, gpointer data)
{
  SiteFrame *frame = static_cast<SiteFrame *>(data);
  if(!frame->Profile().allow_downloads) {
    webkit_download_cancel(download);
    sbpolicy::Audit(frame->Profile().id, "download refused");
    frame->CallAfter([frame]() {
      frame->Notice("Downloads are turned off for this site (Site settings, Allow downloads).",
		    wxICON_WARNING);
    });
    return;
  }
  g_signal_connect(download, "decide-destination", G_CALLBACK(on_decide_destination), data);
}

bool NativeReady(wxWebView *web)
{
  return web && web->GetNativeBackend() != nullptr;
}

static void on_favicon(WebKitWebView *view, GParamSpec *, gpointer data)
// The page's icon, already decoded by the engine, as a wxImage
{
  cairo_surface_t *src = webkit_web_view_get_favicon(view);
  if(!src) return;
  int w = 0, h = 0;
  if(cairo_surface_get_type(src) == CAIRO_SURFACE_TYPE_IMAGE) {
    w = cairo_image_surface_get_width(src);
    h = cairo_image_surface_get_height(src);
  }
  if(w < 16 || h < 16 || w > 1024 || h > 1024) return;
  // Drawn into an ARGB surface of our own, so the layout is known
  cairo_surface_t *dst = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
  cairo_t *cr = cairo_create(dst);
  cairo_set_source_surface(cr, src, 0, 0);
  cairo_paint(cr);
  cairo_destroy(cr);
  cairo_surface_flush(dst);
  const unsigned char *px = cairo_image_surface_get_data(dst);
  int stride = cairo_image_surface_get_stride(dst);
  wxImage img(w, h);
  img.InitAlpha();
  for(int y = 0; y < h; y++) {
    const uint32_t *row = reinterpret_cast<const uint32_t *>(px + (size_t)y * stride);
    for(int x = 0; x < w; x++) {
      uint32_t p = row[x];
      unsigned a = p >> 24, r = (p >> 16) & 0xff, g = (p >> 8) & 0xff, b = p & 0xff;
      if(a > 0 && a < 255) { // Premultiplied
	r = r * 255 / a; g = g * 255 / a; b = b * 255 / a;
      }
      img.SetRGB(x, y, (unsigned char)r, (unsigned char)g, (unsigned char)b);
      img.SetAlpha(x, y, (unsigned char)a);
    }
  }
  cairo_surface_destroy(dst);
  static_cast<SiteFrame *>(data)->Favicon(img);
}

static gboolean on_context_menu(WebKitWebView *, WebKitContextMenu *menu, GdkEvent *,
				WebKitHitTestResult *, gpointer)
// 12/05/2026: only the editing items stay in the right-click menu; the
// engine's others (open in a new window, download, save image, back,
// reload, inspect) are removed. An empty menu is not shown.
{
  std::vector<WebKitContextMenuItem *> keep;
  GList *items = webkit_context_menu_get_items(menu);
  // 12/11/2026: with spell_check, up to 5 spelling suggestions come
  // first. "Ignore Spelling" and "Learn Spelling" are never kept, so
  // nothing typed is written to a word list.
  int guesses = 0;
  for(GList *l = items; l; l = l->next) {
    WebKitContextMenuItem *item = WEBKIT_CONTEXT_MENU_ITEM(l->data);
    if(webkit_context_menu_item_get_stock_action(item) ==
       WEBKIT_CONTEXT_MENU_ACTION_SPELLING_GUESS && guesses < 5) {
      keep.push_back(WEBKIT_CONTEXT_MENU_ITEM(g_object_ref(item)));
      guesses++;
    }
  }
  if(guesses > 0) keep.push_back(webkit_context_menu_item_new_separator());
  for(GList *l = items; l; l = l->next) {
    WebKitContextMenuItem *item = WEBKIT_CONTEXT_MENU_ITEM(l->data);
    switch(webkit_context_menu_item_get_stock_action(item)) {
      case WEBKIT_CONTEXT_MENU_ACTION_COPY:
      case WEBKIT_CONTEXT_MENU_ACTION_CUT:
      case WEBKIT_CONTEXT_MENU_ACTION_PASTE:
#if WEBKIT_CHECK_VERSION(2, 30, 0)
      case WEBKIT_CONTEXT_MENU_ACTION_PASTE_AS_PLAIN_TEXT:
#endif
      case WEBKIT_CONTEXT_MENU_ACTION_DELETE:
      case WEBKIT_CONTEXT_MENU_ACTION_SELECT_ALL:
      case WEBKIT_CONTEXT_MENU_ACTION_COPY_LINK_TO_CLIPBOARD:
	keep.push_back(WEBKIT_CONTEXT_MENU_ITEM(g_object_ref(item)));
	break;
      default:
	break;
    }
  }
  webkit_context_menu_remove_all(menu);
  for(WebKitContextMenuItem *item : keep) {
    webkit_context_menu_append(menu, item);
    g_object_unref(item);
  }
  return keep.empty() ? TRUE : FALSE; // TRUE: no menu
}

static gboolean on_input(GtkWidget *, GdkEvent *, gpointer)
// Input inside the web view does not reach wxWidgets' event filter;
// the idle sign-out needs it
{
  g_lastInput = wxGetLocalTime();
  return FALSE;
}

// ------------------------------------------------------------------
// Pop-up windows (12/05/2026)
// ------------------------------------------------------------------
// wxWidgets 3.2 answers the engine's "create" signal with the same web
// view, to turn a pop-up into a navigation of the window. WebKitGTK
// 2.54 and later expect a new view related to it, and abort the
// program on such an answer (RHEL 10, the first window.open). The
// browser answers instead: with pop-ups off, no window; with pop-ups
// on, a small window of its own whose web view is related to the
// site's (same process and session, window.opener kept: sign-in
// pop-ups such as Google's need it) and that is checked by the same
// navigation, permission and menu rules as the site window.
static std::vector<GtkWidget *> g_popups;
const size_t kMaxPopups = 4;

static void popup_title(WebKitWebView *view, GParamSpec *, gpointer win)
{
  const char *t = webkit_web_view_get_title(view);
  const char *uri = webkit_web_view_get_uri(view);
  sbpolicy::SiteProfile none;
  std::string host = uri ? sbpolicy::CheckNavigation(none, uri, true).host : std::string();
  std::string title = t && *t ? std::string(t).substr(0, 100) : std::string("Pop-up");
  if(!host.empty()) title += " - " + host;
  gtk_window_set_title(GTK_WINDOW(win), title.c_str());
}

static void popup_ready(WebKitWebView *, gpointer win)
{
  gtk_widget_show_all(GTK_WIDGET(win));
  gtk_window_present(GTK_WINDOW(win));
}

static void popup_close(WebKitWebView *, gpointer win)
{
  gtk_widget_destroy(GTK_WIDGET(win));
}

static void popup_destroyed(GtkWidget *win, gpointer)
{
  g_popups.erase(std::remove(g_popups.begin(), g_popups.end(), win), g_popups.end());
}

static gboolean popup_authenticate(WebKitWebView *, WebKitAuthenticationRequest *req, gpointer)
// Sign-in pop-ups never get passwords or certificates from the browser
{
  webkit_authentication_request_cancel(req);
  return TRUE;
}

static GtkWidget *on_create(WebKitWebView *view, WebKitNavigationAction *action, gpointer data)
{
  SiteFrame *frame = static_cast<SiteFrame *>(data);
  const sbpolicy::SiteProfile &p = frame->Profile();
  WebKitURIRequest *req = action ? webkit_navigation_action_get_request(action) : nullptr;
  const char *uri = req ? webkit_uri_request_get_uri(req) : nullptr;
  std::string url = uri && *uri ? uri : "about:blank";
  sbpolicy::Verdict v = sbpolicy::CheckNavigation(p, url, true);
  wxString host = FromStd(v.host);
  if(!p.allow_popups || !v.allowed || g_popups.size() >= kMaxPopups) {
    wxString reason = !p.allow_popups ? wxString("pop-up windows are turned off for this site") :
      !v.allowed ? FromStd(v.reason) : wxString("too many pop-up windows are open");
    frame->CallAfter([frame, reason, host]() { frame->Blocked(reason, host); });
    return nullptr;
  }
  WebKitWebView *pv = WEBKIT_WEB_VIEW(webkit_web_view_new_with_related_view(view));
  webkit_web_view_set_settings(pv, webkit_web_view_get_settings(view));
  g_signal_connect(pv, "decide-policy", G_CALLBACK(on_decide_policy), frame);
  g_signal_connect(pv, "permission-request", G_CALLBACK(on_permission), frame);
  g_signal_connect(pv, "context-menu", G_CALLBACK(on_context_menu), frame);
  g_signal_connect(pv, "authenticate", G_CALLBACK(popup_authenticate), frame);
  g_signal_connect(pv, "create", G_CALLBACK(on_create), frame);
  gtk_widget_add_events(GTK_WIDGET(pv), GDK_KEY_PRESS_MASK | GDK_BUTTON_PRESS_MASK |
			GDK_POINTER_MOTION_MASK | GDK_SCROLL_MASK);
  for(const char *sig : { "key-press-event", "button-press-event", "motion-notify-event",
			  "scroll-event" }) {
    g_signal_connect(pv, sig, G_CALLBACK(on_input), frame);
  }

  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_default_size(GTK_WINDOW(win), 560, 720);
  gtk_window_set_title(GTK_WINDOW(win), "Pop-up");
  GtkWidget *top = frame->GetHandle();
  if(top && GTK_IS_WINDOW(top)) {
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(top));
    gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);
  }
  gtk_container_add(GTK_CONTAINER(win), GTK_WIDGET(pv));
  g_signal_connect(pv, "notify::title", G_CALLBACK(popup_title), win);
  g_signal_connect(pv, "notify::uri", G_CALLBACK(popup_title), win);
  g_signal_connect(pv, "ready-to-show", G_CALLBACK(popup_ready), win);
  g_signal_connect(pv, "close", G_CALLBACK(popup_close), win);
  g_signal_connect(win, "destroy", G_CALLBACK(popup_destroyed), nullptr);
  g_popups.push_back(win);
  sbpolicy::Audit(p.id, "pop-up window opened" +
		  (v.host.empty() ? std::string() : " for " + v.host));
  return GTK_WIDGET(pv);
}

void Harden(wxWebView *web, SiteFrame *frame)
{
  WebKitWebView *view = static_cast<WebKitWebView *>(web->GetNativeBackend());
  if(!view) return;
  {
    // wxWidgets' own "create" answer (see on_create) is taken off; the
    // signal stops at the first handler that answers with a view
    guint sig = g_signal_lookup("create", WEBKIT_TYPE_WEB_VIEW);
    guint n = g_signal_handlers_disconnect_matched(view, GSignalMatchType(G_SIGNAL_MATCH_ID |
									   G_SIGNAL_MATCH_DATA),
						   sig, 0, nullptr, nullptr, web);
    if(n == 0) sbpolicy::Audit(frame->Profile().id, "note: the toolkit's pop-up handler was not found");
    g_signal_connect(view, "create", G_CALLBACK(on_create), frame);
  }
  const sbpolicy::SiteProfile &p = frame->Profile();
  WebKitSettings *s = webkit_web_view_get_settings(view);
  GObject *o = G_OBJECT(s);
  set_bool(o, "enable-developer-extras", false);
  set_bool(o, "enable-javascript", p.allow_javascript);
  set_bool(o, "enable-javascript-markup", p.allow_javascript);
  set_bool(o, "javascript-can-access-clipboard", p.allow_js_clipboard);
  set_bool(o, "javascript-can-open-windows-automatically", false);
  set_bool(o, "enable-webrtc", p.allow_webrtc);
  set_bool(o, "enable-media-stream", p.allow_media_devices || p.allow_webrtc);
  set_bool(o, "enable-mediasource", true);
  set_bool(o, "enable-encrypted-media", false); // No DRM on banking sites
  set_bool(o, "enable-fullscreen", p.allow_fullscreen);
  set_bool(o, "enable-hyperlink-auditing", false);
  set_bool(o, "enable-write-console-messages-to-stdout", false);
  set_bool(o, "allow-file-access-from-file-urls", false);
  set_bool(o, "allow-universal-access-from-file-urls", false);
  set_bool(o, "allow-modal-dialogs", false);
  set_bool(o, "enable-java", false);
  set_bool(o, "enable-plugins", false);
  set_bool(o, "disable-web-security", false);
  // WebKitGTK's site-specific quirks replace the user agent for some
  // sites (chase.com gets a Safari "Version/60.5" that its browser
  // check refuses) and would override the site's own setting. A site
  // with its own user agent gets no quirks; the others keep them.
  if(!sbpolicy::EffectiveUserAgent(p, g_settings).empty()) {
    set_bool(o, "enable-site-specific-quirks", false);
  }

  g_signal_connect(view, "decide-policy", G_CALLBACK(on_decide_policy), frame);
  g_signal_connect(view, "load-changed", G_CALLBACK(on_load_changed), frame);
  g_signal_connect(view, "permission-request", G_CALLBACK(on_permission), frame);
  g_signal_connect(view, "authenticate", G_CALLBACK(on_authenticate), frame);
  g_signal_connect(view, "notify::favicon", G_CALLBACK(on_favicon), frame);
  g_signal_connect(view, "context-menu", G_CALLBACK(on_context_menu), frame);
  fido_attach(view, frame);
  g_site_view = view;
  fill_attach(view, frame);
  gtk_widget_add_events(GTK_WIDGET(view), GDK_KEY_PRESS_MASK | GDK_BUTTON_PRESS_MASK |
			GDK_POINTER_MOTION_MASK | GDK_SCROLL_MASK);
  for(const char *sig : { "key-press-event", "button-press-event", "motion-notify-event",
			  "scroll-event" }) {
    g_signal_connect(view, sig, G_CALLBACK(on_input), frame);
  }

  WebKitWebContext *ctx = webkit_web_view_get_context(view);
  g_signal_connect(ctx, "download-started", G_CALLBACK(on_download_started), frame);

  // Cookies: memory only, except in keep-all mode. No third party
  // cookies in any mode.
  G_GNUC_BEGIN_IGNORE_DEPRECATIONS
  WebKitCookieManager *cm = webkit_web_context_get_cookie_manager(ctx);
  G_GNUC_END_IGNORE_DEPRECATIONS
  webkit_cookie_manager_set_accept_policy(cm, WEBKIT_COOKIE_POLICY_ACCEPT_NO_THIRD_PARTY);
  if(p.storage == sbpolicy::StorageMode::KeepAll) {
    const char *base = g_get_user_data_dir(); // The site's profile folder
    gchar *file = g_build_filename(base, "sbrowser-cookies.sqlite", NULL);
    webkit_cookie_manager_set_persistent_storage(cm, file,
						 WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
    g_free(file);
  }
  // Page icons, for the launcher's site icon
  // (the default folder under XDG_DATA_HOME: the site's own profile)
  if(!webkit_web_context_get_favicon_database_directory(ctx)) {
    webkit_web_context_set_favicon_database_directory(ctx, NULL);
  }
  // Spelling: off unless the site turns it on (spell_check). Checked on
  // this computer with enchant and its hunspell dictionaries; no text
  // leaves it, and the menu has no "Learn Spelling" (12/11/2026).
  webkit_web_context_set_spell_checking_enabled(ctx, p.spell_check ? TRUE : FALSE);
  if(p.spell_check) {
    std::string lang = "en_US";
    for(const gchar * const *n = g_get_language_names(); n && *n; n++) {
      std::string l = *n; // "en_US.UTF-8", "en_US", "en", "C"
      size_t cut = l.find_first_of(".@");
      if(cut != std::string::npos) l.resize(cut);
      if(l.size() >= 2 && l != "C" && l != "POSIX") { lang = l; break; }
    }
    const gchar *langs[] = { lang.c_str(), nullptr };
    webkit_web_context_set_spell_checking_languages(ctx, langs);
  }
}

void Detach(wxWebView *web, SiteFrame *frame)
{
  WebKitWebView *view = web ? static_cast<WebKitWebView *>(web->GetNativeBackend()) : nullptr;
  if(!view) return;
  fido_detach(view, frame);
  std::vector<GtkWidget *> popups = g_popups;
  for(GtkWidget *w : popups) gtk_widget_destroy(w);
  g_popups.clear();
  g_signal_handlers_disconnect_by_data(webkit_web_view_get_user_content_manager(view), frame);
  g_site_view = nullptr;
  g_signal_handlers_disconnect_by_data(view, frame);
  g_signal_handlers_disconnect_by_data(webkit_web_view_get_context(view), frame);
}

void ClearCookies(wxWebView *)
{
  // Cookies are kept in memory only unless the profile keeps everything
}

struct ScriptCall {
  wxWeakRef<SiteFrame> frame;
  std::function<void(bool, const wxString &)> done;
};

static void on_script_done(GObject *obj, GAsyncResult *res, gpointer data)
{
  std::unique_ptr<ScriptCall> call(static_cast<ScriptCall *>(data));
  GError *error = nullptr;
  JSCValue *value = webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(obj), res, &error);
  bool ran = value != nullptr;
  wxString result;
  if(value) {
    if(jsc_value_is_string(value)) {
      char *str = jsc_value_to_string(value);
      if(str) {
	result = wxString::FromUTF8(str);
	g_free(str);
      }
    }
    g_object_unref(value);
  }
  if(error) g_error_free(error);
  if(call->frame) call->done(ran, result);
}

void RunPageScript(wxWebView *web, const std::string &js, SiteFrame *frame,
		   std::function<void(bool, const wxString &)> done)
{
  WebKitWebView *view = web ? static_cast<WebKitWebView *>(web->GetNativeBackend()) : nullptr;
  if(!view) {
    done(false, wxString());
    return;
  }
  ScriptCall *call = new ScriptCall{wxWeakRef<SiteFrame>(frame), std::move(done)};
  // "sbrowser": an isolated world, so the page's own scripts cannot
  // see or change the fill script. The DOM and its events are shared.
  webkit_web_view_evaluate_javascript(view, js.c_str(), (gssize)js.size(), "sbrowser",
				      nullptr, nullptr, on_script_done, call);
}

std::string EngineVersion()
{
  return std::to_string(webkit_get_major_version()) + "." +
    std::to_string(webkit_get_minor_version()) + "." +
    std::to_string(webkit_get_micro_version());
}

// ------------------------------------------------------------------
// WebView2
// ------------------------------------------------------------------
#elif defined(__WINDOWS__) && defined(SB_HAVE_WEBVIEW2_H)

bool NativeReady(wxWebView *web)
{
  return web && web->GetNativeBackend() != nullptr;
}

static std::string narrow(LPCWSTR w)
{
  return w ? ToStd(wxString(w)) : std::string();
}

void Harden(wxWebView *web, SiteFrame *frame)
{
  ICoreWebView2 *wv = static_cast<ICoreWebView2 *>(web->GetNativeBackend());
  if(!wv) return;
  const sbpolicy::SiteProfile &p = frame->Profile();

  ComPtr<ICoreWebView2Settings> s;
  if(SUCCEEDED(wv->get_Settings(&s))) {
    s->put_AreDevToolsEnabled(FALSE);
    // 12/05/2026: on when the engine lets the menu be filtered (below)
    s->put_AreDefaultContextMenusEnabled(FALSE);
    s->put_IsStatusBarEnabled(FALSE);
    s->put_IsScriptEnabled(p.allow_javascript ? TRUE : FALSE);
    s->put_AreHostObjectsAllowed(FALSE);
    s->put_IsBuiltInErrorPageEnabled(TRUE);
    ComPtr<ICoreWebView2Settings3> s3;
    if(SUCCEEDED(s.As(&s3))) s3->put_AreBrowserAcceleratorKeysEnabled(FALSE);
    ComPtr<ICoreWebView2Settings4> s4;
    if(SUCCEEDED(s.As(&s4))) {
      s4->put_IsPasswordAutosaveEnabled(FALSE);
      s4->put_IsGeneralAutofillEnabled(FALSE);
    }
    ComPtr<ICoreWebView2Settings6> s6;
    if(SUCCEEDED(s.As(&s6))) s6->put_IsSwipeNavigationEnabled(FALSE);
    ComPtr<ICoreWebView2Settings8> s8;
    if(SUCCEEDED(s.As(&s8))) s8->put_IsReputationCheckingRequired(TRUE); // SmartScreen
  }

  // Frames inside the page
  EventRegistrationToken tok;

  // 12/05/2026: the right-click menu with only its editing items (copy,
  // cut, paste, select all, undo, redo, copy link); WebView2 runtimes
  // without menu events keep no menu at all
  ComPtr<ICoreWebView2_11> wv11;
  if(SUCCEEDED(wv->QueryInterface(IID_PPV_ARGS(&wv11))) &&
     SUCCEEDED(wv11->add_ContextMenuRequested(
       Callback<ICoreWebView2ContextMenuRequestedEventHandler>(
	 [](ICoreWebView2 *, ICoreWebView2ContextMenuRequestedEventArgs *args) -> HRESULT {
	   static const wchar_t *keep[] = { L"copy", L"cut", L"paste", L"pasteAndMatchStyle",
					    L"selectAll", L"undo", L"redo", L"copyLinkLocation",
					    nullptr };
	   ComPtr<ICoreWebView2ContextMenuItemCollection> items;
	   if(FAILED(args->get_MenuItems(&items)) || !items) return S_OK;
	   UINT32 n = 0;
	   items->get_Count(&n);
	   UINT32 kept = 0;
	   for(UINT32 i = n; i-- > 0;) {
	     ComPtr<ICoreWebView2ContextMenuItem> item;
	     LPWSTR name = nullptr;
	     bool ok = false;
	     if(SUCCEEDED(items->GetValueAtIndex(i, &item)) && item &&
		SUCCEEDED(item->get_Name(&name)) && name) {
	       for(int k = 0; keep[k]; k++) if(wcscmp(name, keep[k]) == 0) ok = true;
	     }
	     if(name) CoTaskMemFree(name);
	     if(ok) kept++;
	     else items->RemoveValueAtIndex(i);
	   }
	   if(kept == 0) args->put_Handled(TRUE); // No menu
	   return S_OK;
	 }).Get(), &tok))) {
    ComPtr<ICoreWebView2Settings> cs;
    if(SUCCEEDED(wv->get_Settings(&cs))) cs->put_AreDefaultContextMenusEnabled(TRUE);
  }
  wv->add_FrameNavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
    [frame](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *args) -> HRESULT {
      LPWSTR uri = nullptr;
      if(SUCCEEDED(args->get_Uri(&uri))) {
	sbpolicy::Verdict v = sbpolicy::CheckNavigationOrDownload(frame->Profile(), narrow(uri), false);
	CoTaskMemFree(uri);
	if(!v.allowed) {
	  args->put_Cancel(TRUE);
	  frame->Blocked(FromStd(v.reason), FromStd(v.host));
	}
      }
      return S_OK;
    }).Get(), &tok);

  // Server redirects of the main frame are navigations too
  wv->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
    [frame](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *args) -> HRESULT {
      LPWSTR uri = nullptr;
      if(SUCCEEDED(args->get_Uri(&uri))) {
	sbpolicy::Verdict v = sbpolicy::CheckNavigationOrDownload(frame->Profile(), narrow(uri), true);
	CoTaskMemFree(uri);
	if(!v.allowed) {
	  args->put_Cancel(TRUE);
	  frame->Blocked(FromStd(v.reason), FromStd(v.host));
	}
      }
      return S_OK;
    }).Get(), &tok);

  wv->add_PermissionRequested(Callback<ICoreWebView2PermissionRequestedEventHandler>(
    [frame](ICoreWebView2 *, ICoreWebView2PermissionRequestedEventArgs *args) -> HRESULT {
      const sbpolicy::SiteProfile &p = frame->Profile();
      COREWEBVIEW2_PERMISSION_KIND kind;
      args->get_PermissionKind(&kind);
      bool allowed = false;
      wxString what = "a permission";
      switch(kind) {
	case COREWEBVIEW2_PERMISSION_KIND_GEOLOCATION:
	  allowed = p.allow_geolocation; what = "your location"; break;
	case COREWEBVIEW2_PERMISSION_KIND_NOTIFICATIONS:
	  allowed = p.allow_notifications; what = "notifications"; break;
	case COREWEBVIEW2_PERMISSION_KIND_MICROPHONE:
	case COREWEBVIEW2_PERMISSION_KIND_CAMERA:
	  allowed = p.allow_media_devices; what = "the camera or microphone"; break;
	case COREWEBVIEW2_PERMISSION_KIND_CLIPBOARD_READ:
	  allowed = p.allow_js_clipboard; what = "the clipboard"; break;
	default: break;
      }
      COREWEBVIEW2_PERMISSION_STATE state = COREWEBVIEW2_PERMISSION_STATE_DENY;
      if(allowed && wxMessageBox("The site asks to use " + what + ". Allow it for this session?",
				 FromStd(p.name), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION,
				 frame) == wxYES) {
	state = COREWEBVIEW2_PERMISSION_STATE_ALLOW;
      }
      args->put_State(state);
      sbpolicy::Audit(p.id, std::string("permission ") +
		      (state == COREWEBVIEW2_PERMISSION_STATE_ALLOW ? "allowed: " : "refused: ") +
		      ToStd(what));
      return S_OK;
    }).Get(), &tok);

  ComPtr<ICoreWebView2_4> wv4;
  if(SUCCEEDED(wv->QueryInterface(IID_PPV_ARGS(&wv4)))) {
    wv4->add_DownloadStarting(Callback<ICoreWebView2DownloadStartingEventHandler>(
      [frame](ICoreWebView2 *, ICoreWebView2DownloadStartingEventArgs *args) -> HRESULT {
	if(!frame->Profile().allow_downloads) {
	  args->put_Cancel(TRUE);
	  sbpolicy::Audit(frame->Profile().id, "download refused");
	  frame->Notice("Downloads are turned off for this site (Site settings, Allow downloads).",
			wxICON_WARNING);
	}
	return S_OK;
      }).Get(), &tok);
  }

  // Certificate errors are never clicked through
  ComPtr<ICoreWebView2_14> wv14;
  if(SUCCEEDED(wv->QueryInterface(IID_PPV_ARGS(&wv14)))) {
    wv14->add_ServerCertificateErrorDetected(
      Callback<ICoreWebView2ServerCertificateErrorDetectedEventHandler>(
	[frame](ICoreWebView2 *, ICoreWebView2ServerCertificateErrorDetectedEventArgs *args) -> HRESULT {
	  args->put_Action(COREWEBVIEW2_SERVER_CERTIFICATE_ERROR_ACTION_CANCEL);
	  sbpolicy::Audit(frame->Profile().id, "engine certificate error, page refused");
	  frame->EngineCertificate(std::string(), true);
	  return S_OK;
	}).Get(), &tok);
  }

  // Smart card and YubiKey (PIV) certificate sign-in (12/02/2026).
  // WebView2 offers the certificates in the Windows store that the
  // server accepts; Windows asks for the card PIN itself. Refused
  // unless the site allows it and the host is one of its own.
  ComPtr<ICoreWebView2_5> wv5;
  if(SUCCEEDED(wv->QueryInterface(IID_PPV_ARGS(&wv5)))) {
    wv5->add_ClientCertificateRequested(
      Callback<ICoreWebView2ClientCertificateRequestedEventHandler>(
	[frame](ICoreWebView2 *, ICoreWebView2ClientCertificateRequestedEventArgs *args) -> HRESULT {
	  const sbpolicy::SiteProfile &p = frame->Profile();
	  LPWSTR h = nullptr;
	  args->get_Host(&h);
	  std::string host = narrow(h);
	  if(h) CoTaskMemFree(h);
	  bool allowed = p.allow_client_cert && !host.empty() &&
	    sbpolicy::CheckNavigation(p, "https://" + host + "/", false).allowed;
	  ComPtr<ICoreWebView2ClientCertificateCollection> list;
	  UINT32 n = 0;
	  if(allowed && SUCCEEDED(args->get_MutuallyTrustedCertificates(&list)) && list) {
	    list->get_Count(&n);
	  }
	  if(!allowed || n == 0) {
	    args->put_Cancel(TRUE);
	    args->put_Handled(TRUE);
	    sbpolicy::Audit(p.id, std::string(allowed ? "certificate sign-in: no certificate for " :
					      "certificate request refused: ") + host);
	    wxString text = FromStd(host) + (allowed ?
	      wxString(" asks for a certificate, and Windows has none the site accepts. Insert "
		       "the smart card or YubiKey and reload the page.") :
	      wxString(" asked for a smart card or YubiKey certificate. To use one, turn on "
		       "certificate sign-in in the site's settings (Sign-in tab)."));
	    frame->CallAfter([frame, text]() { frame->Notice(text); });
	    return S_OK;
	  }
	  wxArrayString lines;
	  for(UINT32 i = 0; i < n; i++) {
	    ComPtr<ICoreWebView2ClientCertificate> c;
	    wxString line = wxString::Format("Certificate %u", i + 1);
	    if(SUCCEEDED(list->GetValueAtIndex(i, &c)) && c) {
	      LPWSTR s = nullptr, is = nullptr;
	      double to = 0;
	      if(SUCCEEDED(c->get_Subject(&s)) && s) line = wxString(s);
	      if(SUCCEEDED(c->get_Issuer(&is)) && is) line += "  (issued by " + wxString(is) + ")";
	      if(SUCCEEDED(c->get_ValidTo(&to)) && to > 0) {
		line += "  expires " + wxDateTime((time_t)to).FormatISODate();
	      }
	      if(s) CoTaskMemFree(s);
	      if(is) CoTaskMemFree(is);
	    }
	    lines.Add(line);
	  }
	  // The choice is made after this handler returns
	  ComPtr<ICoreWebView2Deferral> deferral;
	  args->GetDeferral(&deferral);
	  ComPtr<ICoreWebView2ClientCertificateRequestedEventArgs> keep(args);
	  frame->CallAfter([frame, keep, deferral, list, lines, host]() {
	    wxSingleChoiceDialog dlg(frame, FromStd(host) + " asks for a certificate to sign you "
				     "in.\nChoose the certificate on your smart card or YubiKey:",
				     "Certificate sign-in - " + FromStd(frame->Profile().name), lines);
	    dlg.SetSelection(0);
	    ComPtr<ICoreWebView2ClientCertificate> c;
	    if(dlg.ShowModal() == wxID_OK && dlg.GetSelection() >= 0 &&
	       SUCCEEDED(list->GetValueAtIndex((UINT32)dlg.GetSelection(), &c)) && c) {
	      keep->put_SelectedCertificate(c.Get());
	      sbpolicy::Audit(frame->Profile().id, "card certificate given to " + host);
	    }
	    else {
	      keep->put_Cancel(TRUE);
	      sbpolicy::Audit(frame->Profile().id, "certificate sign-in cancelled on " + host);
	    }
	    keep->put_Handled(TRUE);
	    if(deferral) deferral->Complete();
	  });
	  return S_OK;
	}).Get(), &tok);
  }

  // Page icons, for the launcher's site icon (PNG from the engine)
  ComPtr<ICoreWebView2_15> wv15;
  if(SUCCEEDED(wv->QueryInterface(IID_PPV_ARGS(&wv15)))) {
    ICoreWebView2_15 *raw = wv15.Get();
    wv15->add_FaviconChanged(Callback<ICoreWebView2FaviconChangedEventHandler>(
      [frame, raw](ICoreWebView2 *, IUnknown *) -> HRESULT {
	raw->GetFavicon(COREWEBVIEW2_FAVICON_IMAGE_FORMAT_PNG,
	  Callback<ICoreWebView2GetFaviconCompletedHandler>(
	    [frame](HRESULT hr, IStream *stream) -> HRESULT {
	      if(FAILED(hr) || !stream) return S_OK;
	      std::string data;
	      char buf[16384];
	      ULONG got = 0;
	      while(SUCCEEDED(stream->Read(buf, sizeof(buf), &got)) && got > 0) {
		data.append(buf, got);
		if(data.size() > 512 * 1024) return S_OK; // Not an icon
	      }
	      wxMemoryInputStream in(data.data(), data.size());
	      wxImage img;
	      if(img.LoadFile(in, wxBITMAP_TYPE_PNG) && img.IsOk()) frame->Favicon(img);
	      return S_OK;
	    }).Get());
	return S_OK;
      }).Get(), &tok);
  }
}

void Detach(wxWebView *, SiteFrame *)
{
  // The handlers go with the WebView2 controller when the window closes
}

void RunPageScript(wxWebView *web, const std::string &js, SiteFrame *frame,
		   std::function<void(bool, const wxString &)> done)
{
  ICoreWebView2 *wv = web ? static_cast<ICoreWebView2 *>(web->GetNativeBackend()) : nullptr;
  if(!wv) {
    done(false, wxString());
    return;
  }
  // ExecuteScript is run by the engine itself, outside the page's
  // Content Security Policy. The result comes back as JSON.
  wxWeakRef<SiteFrame> weak(frame);
  std::wstring w = FromStd(js).ToStdWstring();
  HRESULT hr = wv->ExecuteScript(w.c_str(),
    Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
      [weak, done](HRESULT code, LPCWSTR json) -> HRESULT {
	if(!weak) return S_OK;
	wxString result = json ? wxString(json) : wxString();
	if(result.length() >= 2 && result[0] == '"' && result.Last() == '"') {
	  result = result.Mid(1, result.length() - 2);
	}
	else {
	  result.clear();
	}
	done(SUCCEEDED(code), result);
	return S_OK;
      }).Get());
  std::fill(w.begin(), w.end(), L'\0');
  if(FAILED(hr)) done(false, wxString());
}

void ClearCookies(wxWebView *web)
{
  ICoreWebView2 *wv = web ? static_cast<ICoreWebView2 *>(web->GetNativeBackend()) : nullptr;
  if(!wv) return;
  ComPtr<ICoreWebView2_2> wv2;
  ComPtr<ICoreWebView2CookieManager> cm;
  if(SUCCEEDED(wv->QueryInterface(IID_PPV_ARGS(&wv2))) && SUCCEEDED(wv2->get_CookieManager(&cm))) {
    cm->DeleteAllCookies();
  }
}

#else
// ------------------------------------------------------------------
// No native API at build time: wxWebView settings only
// ------------------------------------------------------------------
bool NativeReady(wxWebView *web)
{
#if defined(__WINDOWS__)
  return web && web->GetNativeBackend() != nullptr;
#else
  return web != nullptr;
#endif
}

void Harden(wxWebView *, SiteFrame *frame)
{
  frame->Notice("This build has no native engine settings: downloads, permissions and "
		"certificate pins on the engine's connection are not enforced. See "
		"sbrowser/README.md.", wxICON_WARNING);
}

void Detach(wxWebView *, SiteFrame *) { }
void ClearCookies(wxWebView *) { }
void RunPageScript(wxWebView *, const std::string &, SiteFrame *,
		   std::function<void(bool, const wxString &)> done)
{
  // No native API: not filled, rather than through eval()
  done(false, wxString());
}
#endif

#if !(defined(__WXGTK__) && defined(SB_HAVE_WEBKITGTK))
std::string EngineVersion()
{
#if defined(__WINDOWS__)
  // The Evergreen WebView2 Runtime's version, from its EdgeUpdate key
  static const wxString keys[] = {
    "HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}",
    "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}",
    "HKEY_CURRENT_USER\\Software\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"
  };
  for(const auto &k : keys) {
    wxRegKey key(k);
    wxString v;
    if(key.Exists() && key.QueryValue("pv", v) && !v.IsEmpty() && v != "0.0.0.0") return ToStd(v);
  }
#endif
  return std::string();
}
#endif

// ------------------------------------------------------------------
// Window protection and idle time
// ------------------------------------------------------------------
void ProtectWindow(wxTopLevelWindow *win, bool block_capture)
{
#if defined(__WINDOWS__)
  if(!block_capture) return;
  HWND hwnd = (HWND)win->GetHWND();
  // WDA_EXCLUDEFROMCAPTURE (Windows 10 2004 and later), or a black
  // window in captures (WDA_MONITOR) on older systems
  if(!SetWindowDisplayAffinity(hwnd, 0x00000011)) SetWindowDisplayAffinity(hwnd, 0x00000001);
#else
  (void)win; (void)block_capture; // No equivalent on X11 or Wayland
#endif
}

long SystemIdleSeconds()
{
#if defined(__WINDOWS__)
  LASTINPUTINFO li;
  li.cbSize = sizeof(li);
  if(GetLastInputInfo(&li)) return (long)((GetTickCount() - li.dwTime) / 1000);
#endif
  return -1;
}

} // namespace sbengine
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
