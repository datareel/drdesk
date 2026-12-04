// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: smartcard.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/02/2026
// Date Last Modified: 12/02/2026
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

Smart card certificates for TLS client certificate sign-in. See
smartcard.h.
*/
// ----------------------------------------------------------- //
#include "smartcard.h"

#if defined(SB_HAVE_P11KIT)
#include <gio/gio.h>
#include <p11-kit/p11-kit.h>
#include <p11-kit/uri.h>
#include <sys/stat.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#endif

namespace sbcard {

std::string Describe(const CardCert &c)
{
  std::string s = !c.subject.empty() ? c.subject : (!c.label.empty() ? c.label : "Certificate");
  if(!c.issuer.empty()) s += "  (issued by " + c.issuer + ")";
  if(!c.expires.empty()) s += std::string(c.expired ? "  EXPIRED " : "  expires ") + c.expires;
  if(!c.token.empty()) s += "  [" + c.token + "]";
  return s;
}

#if defined(SB_HAVE_P11KIT)

bool Available()
{
  return true;
}

// The module file and every folder above it owned by root and writable
// only by root: a module is code loaded into this process
static bool system_module(const char *file)
{
  if(!file) return false;
  std::error_code ec;
  std::filesystem::path real = std::filesystem::canonical(file, ec);
  if(ec) return false;
  for(std::filesystem::path p = real; !p.empty(); p = p.parent_path()) {
    struct stat st;
    if(stat(p.c_str(), &st) != 0 || st.st_uid != 0 || (st.st_mode & (S_IWGRP | S_IWOTH))) {
      return false;
    }
    if(p == p.root_path()) break;
  }
  return true;
}

static std::string padded(const unsigned char *s, size_t n)
// PKCS#11 strings are blank padded, not terminated
{
  std::string r(reinterpret_cast<const char *>(s), n);
  while(!r.empty() && (r.back() == ' ' || r.back() == 0)) r.pop_back();
  return r;
}

static void describe_der(const unsigned char *der, size_t len, CardCert &c)
// Subject, issuer and expiry, where this GLib can read them (2.70)
{
  gchar *b64 = g_base64_encode(der, len);
  std::string pem = "-----BEGIN CERTIFICATE-----\n";
  for(size_t i = 0, n = strlen(b64); i < n; i += 64) {
    pem.append(b64 + i, std::min<size_t>(64, n - i));
    pem += '\n';
  }
  pem += "-----END CERTIFICATE-----\n";
  g_free(b64);
  GTlsCertificate *cert = g_tls_certificate_new_from_pem(pem.c_str(), -1, nullptr);
  if(!cert) return;
  GObjectClass *k = G_OBJECT_GET_CLASS(cert);
  auto str = [&](const char *prop, std::string &out) {
    if(!g_object_class_find_property(k, prop)) return;
    gchar *v = nullptr;
    g_object_get(cert, prop, &v, NULL);
    if(v) out = v;
    g_free(v);
  };
  str("subject-name", c.subject);
  str("issuer-name", c.issuer);
  if(g_object_class_find_property(k, "not-valid-after")) {
    GDateTime *t = nullptr;
    g_object_get(cert, "not-valid-after", &t, NULL);
    if(t) {
      gchar *d = g_date_time_format(t, "%Y-%m-%d");
      if(d) c.expires = d;
      g_free(d);
      GDateTime *now = g_date_time_new_now_utc();
      c.expired = g_date_time_compare(t, now) < 0;
      g_date_time_unref(now);
      g_date_time_unref(t);
    }
  }
  g_object_unref(cert);
}

bool ListCertificates(std::vector<CardCert> &certs, std::string &err)
{
  certs.clear();
  CK_FUNCTION_LIST **mods = p11_kit_modules_load_and_initialize(0);
  if(!mods) {
    const char *m = p11_kit_message();
    err = std::string("PKCS#11 modules could not be loaded") + (m ? std::string(": ") + m : "");
    return false;
  }
  for(int m = 0; mods[m]; m++) {
    CK_FUNCTION_LIST *f = mods[m];
    char *file = p11_kit_module_get_filename(f);
    // The system trust store holds CA certificates, not sign-in keys
    bool skip = !file || strstr(file, "p11-kit-trust") || !system_module(file);
    free(file);
    if(skip) continue;
    CK_ULONG nslots = 0;
    if(f->C_GetSlotList(CK_TRUE, nullptr, &nslots) != CKR_OK || nslots == 0) continue;
    std::vector<CK_SLOT_ID> slots(nslots);
    if(f->C_GetSlotList(CK_TRUE, slots.data(), &nslots) != CKR_OK) continue;
    for(CK_ULONG s = 0; s < nslots && s < 64; s++) {
      CK_TOKEN_INFO ti;
      if(f->C_GetTokenInfo(slots[s], &ti) != CKR_OK) continue;
      CK_SESSION_HANDLE h;
      if(f->C_OpenSession(slots[s], CKF_SERIAL_SESSION, nullptr, nullptr, &h) != CKR_OK) continue;
      CK_OBJECT_CLASS cls = CKO_CERTIFICATE;
      CK_CERTIFICATE_TYPE type = CKC_X_509;
      CK_ATTRIBUTE tmpl[] = { { CKA_CLASS, &cls, sizeof(cls) },
			      { CKA_CERTIFICATE_TYPE, &type, sizeof(type) } };
      if(f->C_FindObjectsInit(h, tmpl, 2) == CKR_OK) {
	CK_OBJECT_HANDLE obj;
	CK_ULONG found = 0;
	int count = 0;
	while(count++ < 64 && f->C_FindObjects(h, &obj, 1, &found) == CKR_OK && found == 1) {
	  CK_ATTRIBUTE a[3] = { { CKA_ID, nullptr, 0 }, { CKA_LABEL, nullptr, 0 },
				{ CKA_VALUE, nullptr, 0 } };
	  if(f->C_GetAttributeValue(h, obj, a, 3) != CKR_OK) continue;
	  // Lengths are untrusted: CK_UNAVAILABLE_INFORMATION is ~0
	  if(a[0].ulValueLen == 0 || a[0].ulValueLen > 256 || a[1].ulValueLen > 1024 ||
	     a[2].ulValueLen == 0 || a[2].ulValueLen > 64 * 1024) continue;
	  std::vector<unsigned char> id(a[0].ulValueLen), label(a[1].ulValueLen + 1),
	    der(a[2].ulValueLen);
	  a[0].pValue = id.data();
	  a[1].pValue = a[1].ulValueLen ? label.data() : nullptr;
	  a[2].pValue = der.data();
	  if(f->C_GetAttributeValue(h, obj, a, 3) != CKR_OK) continue;
	  CardCert c;
	  c.token = padded(ti.label, sizeof(ti.label));
	  c.login_required = (ti.flags & CKF_LOGIN_REQUIRED) != 0;
	  c.label = std::string(reinterpret_cast<char *>(label.data()), a[1].ulValueLen);
	  describe_der(der.data(), a[2].ulValueLen, c);
	  P11KitUri *uri = p11_kit_uri_new();
	  memcpy(p11_kit_uri_get_token_info(uri), &ti, sizeof(ti));
	  CK_ATTRIBUTE ida = { CKA_ID, id.data(), a[0].ulValueLen };
	  p11_kit_uri_set_attribute(uri, &ida);
	  CK_ATTRIBUTE ca = { CKA_CLASS, &cls, sizeof(cls) };
	  p11_kit_uri_set_attribute(uri, &ca);
	  char *u = nullptr;
	  if(p11_kit_uri_format(uri, P11_KIT_URI_FOR_OBJECT_ON_TOKEN, &u) == P11_KIT_URI_OK && u) {
	    c.cert_uri = u;
	  }
	  free(u);
	  u = nullptr;
	  // The private key with the same ID (found after the PIN)
	  CK_OBJECT_CLASS kc = CKO_PRIVATE_KEY;
	  CK_ATTRIBUTE ka = { CKA_CLASS, &kc, sizeof(kc) };
	  p11_kit_uri_set_attribute(uri, &ka);
	  if(p11_kit_uri_format(uri, P11_KIT_URI_FOR_OBJECT_ON_TOKEN, &u) == P11_KIT_URI_OK && u) {
	    c.key_uri = u;
	  }
	  free(u);
	  p11_kit_uri_free(uri);
	  if(!c.cert_uri.empty() && !c.key_uri.empty()) certs.push_back(c);
	}
	f->C_FindObjectsFinal(h);
      }
      f->C_CloseSession(h);
    }
  }
  p11_kit_modules_finalize_and_release(mods);
  return true;
}

#else

bool Available()
{
  return false;
}

bool ListCertificates(std::vector<CardCert> &certs, std::string &err)
{
  certs.clear();
#if defined(_WIN32)
  err = "On Windows the site's certificate request lists the Windows certificates.";
#else
  err = "This build has no PKCS#11 support (p11-kit development files were missing).";
#endif
  return false;
}

#endif

} // namespace sbcard
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
