// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: fidokey.cpp
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/02/2026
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

Security keys for the WebAuthn bridge: libfido2, or the in-memory
test key of a SB_SOFT_FIDO test build. See fidokey.h.
*/
// ----------------------------------------------------------- //
#include "fidokey.h"

#include <cstring>

#if defined(SB_HAVE_FIDO2) && !defined(SB_SOFT_FIDO)
#include <fido.h>
#include <fido/eddsa.h>
#include <fido/es256.h>
#include <fido/rs256.h>
#include <openssl/evp.h>
#include <openssl/x509.h>
#endif

#if defined(SB_SOFT_FIDO)
#include <atomic>
#include <chrono>
#include <map>
#include <mutex>
#include <thread>
#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <openssl/x509.h>
#endif

namespace sbfido {

std::string StatusText(Status s)
{
  switch(s) {
  case Status::Ok: return "done";
  case Status::Cancelled: return "cancelled";
  case Status::Timeout: return "the key was not touched in time";
  case Status::NoDevice: return "no security key found";
  case Status::PinRequired: return "the key's PIN is needed";
  case Status::PinInvalid: return "wrong PIN";
  case Status::PinBlocked: return "the key's PIN is blocked";
  case Status::Excluded: return "this key is already registered with the site";
  case Status::NoCredential: return "this key is not registered with the site";
  case Status::NotSupported: return "the key does not support what the site asked for";
  default: return "the security key reported an error";
  }
}

#if defined(SB_HAVE_FIDO2) && !defined(SB_SOFT_FIDO)
// ------------------------------------------------------------------
// libfido2
// ------------------------------------------------------------------
bool Available() { return true; }

static Status map_error(int r)
{
  switch(r) {
  case FIDO_OK: return Status::Ok;
  case FIDO_ERR_KEEPALIVE_CANCEL:
  case FIDO_ERR_OPERATION_DENIED:
    return Status::Cancelled;
  case FIDO_ERR_ACTION_TIMEOUT:
  case FIDO_ERR_USER_ACTION_TIMEOUT:
  case FIDO_ERR_RX:            // Includes the read timeout
    return Status::Timeout;
  case FIDO_ERR_PIN_REQUIRED:
  case FIDO_ERR_UV_BLOCKED:
    return Status::PinRequired;
  case FIDO_ERR_PIN_INVALID:
  case FIDO_ERR_PIN_AUTH_INVALID:
    return Status::PinInvalid;
  case FIDO_ERR_PIN_BLOCKED:
  case FIDO_ERR_PIN_AUTH_BLOCKED:
    return Status::PinBlocked;
  case FIDO_ERR_CREDENTIAL_EXCLUDED: return Status::Excluded;
  case FIDO_ERR_NO_CREDENTIALS: return Status::NoCredential;
  case FIDO_ERR_PIN_NOT_SET:
  case FIDO_ERR_UNSUPPORTED_ALGORITHM:
  case FIDO_ERR_UNSUPPORTED_OPTION:
  case FIDO_ERR_UNSUPPORTED_EXTENSION:
    return Status::NotSupported;
  default: return Status::Error;
  }
}

#if defined(SB_FIDO2_NO_ASSERT_RAW)
// 12/04/2026: libfido2 before 1.14 (RHEL 8 and 9) has no
// fido_assert_authdata_raw_ptr(). fido_assert_authdata_ptr() gives the
// authenticator data as a CBOR byte string: take the bytes inside it.
static const unsigned char *assert_authdata_raw(const fido_assert_t *a, size_t i, size_t &len)
{
  len = 0;
  const unsigned char *p = fido_assert_authdata_ptr(a, i);
  size_t n = fido_assert_authdata_len(a, i);
  if(!p || n < 1 || (p[0] >> 5) != 2) return nullptr;
  size_t info = p[0] & 0x1f, hdr = 1, body = 0;
  if(info < 24) body = info;
  else if(info == 24 && n >= 2) { body = p[1]; hdr = 2; }
  else if(info == 25 && n >= 3) { body = ((size_t)p[1] << 8) | p[2]; hdr = 3; }
  else if(info == 26 && n >= 5) {
    body = ((size_t)p[1] << 24) | ((size_t)p[2] << 16) | ((size_t)p[3] << 8) | p[4]; hdr = 5;
  }
  else return nullptr;
  if(hdr + body != n) return nullptr;
  len = body;
  return p + hdr;
}
#endif

static std::string bytes(const unsigned char *p, size_t n)
{
  return p && n ? std::string(reinterpret_cast<const char *>(p), n) : std::string();
}

static std::string spki(EVP_PKEY *k)
{
  std::string out;
  if(!k) return out;
  int n = i2d_PUBKEY(k, nullptr);
  if(n > 0 && n < 16384) {
    out.resize((size_t)n);
    unsigned char *p = reinterpret_cast<unsigned char *>(&out[0]);
    if(i2d_PUBKEY(k, &p) != n) out.clear();
  }
  EVP_PKEY_free(k);
  return out;
}

static std::string public_key_der(int alg, const unsigned char *p, size_t n)
{
  if(!p || !n) return std::string();
  if(alg == COSE_ES256) {
    es256_pk_t *pk = es256_pk_new();
    std::string out;
    if(pk && es256_pk_from_ptr(pk, p, n) == FIDO_OK) out = spki(es256_pk_to_EVP_PKEY(pk));
    es256_pk_free(&pk);
    return out;
  }
  if(alg == COSE_EDDSA) {
    eddsa_pk_t *pk = eddsa_pk_new();
    std::string out;
    if(pk && eddsa_pk_from_ptr(pk, p, n) == FIDO_OK) out = spki(eddsa_pk_to_EVP_PKEY(pk));
    eddsa_pk_free(&pk);
    return out;
  }
  if(alg == COSE_RS256) {
    rs256_pk_t *pk = rs256_pk_new();
    std::string out;
    if(pk && rs256_pk_from_ptr(pk, p, n) == FIDO_OK) out = spki(rs256_pk_to_EVP_PKEY(pk));
    rs256_pk_free(&pk);
    return out;
  }
  return std::string();
}

class FidoKey : public Key {
public:
  FidoKey(fido_dev_t *d, const std::string &n) : dev(d), name(n) { }
  ~FidoKey() override
  {
    fido_dev_close(dev);
    fido_dev_free(&dev);
  }
  std::string Name() override { return name; }
  bool IsFido2() override { return fido_dev_is_fido2(dev); }
  bool HasPin() override { return fido_dev_is_fido2(dev) && fido_dev_has_pin(dev); }
  int PinRetries() override
  {
    int n = -1;
    if(fido_dev_get_retry_count(dev, &n) != FIDO_OK) return -1;
    return n;
  }
  void SetTimeout(int ms) override { fido_dev_set_timeout(dev, ms); }
  void Cancel() override { fido_dev_cancel(dev); }

  Status Make(const MakeRequest &req, const std::string &pin, MakeResult &res) override
  {
    int alg = 0;
    for(int a : req.algs) {
      if(a == COSE_ES256 || a == COSE_EDDSA || a == COSE_RS256) {
	alg = a;
	break;
      }
    }
    if(req.algs.empty()) alg = COSE_ES256;
    if(!alg) return Status::NotSupported;
    fido_cred_t *cred = fido_cred_new();
    if(!cred) return Status::Error;
    int r = fido_cred_set_type(cred, alg);
    if(r == FIDO_OK) {
      r = fido_cred_set_clientdata_hash(cred, reinterpret_cast<const unsigned char *>
					(req.cdh.data()), req.cdh.size());
    }
    if(r == FIDO_OK) {
      r = fido_cred_set_rp(cred, req.rp_id.c_str(),
			   req.rp_name.empty() ? nullptr : req.rp_name.c_str());
    }
    if(r == FIDO_OK) {
      r = fido_cred_set_user(cred, reinterpret_cast<const unsigned char *>(req.user_id.data()),
			     req.user_id.size(), req.user_name.c_str(),
			     req.user_display.empty() ? nullptr : req.user_display.c_str(),
			     nullptr);
    }
    for(const std::string &id : req.exclude) {
      if(r != FIDO_OK) break;
      r = fido_cred_exclude(cred, reinterpret_cast<const unsigned char *>(id.data()), id.size());
    }
    if(r == FIDO_OK && req.resident) r = fido_cred_set_rk(cred, FIDO_OPT_TRUE);
    if(r == FIDO_OK) r = fido_dev_make_cred(dev, cred, pin.empty() ? nullptr : pin.c_str());
    Status st = map_error(r);
    if(st == Status::Ok) {
      res.cred_id = bytes(fido_cred_id_ptr(cred), fido_cred_id_len(cred));
      res.auth_data = bytes(fido_cred_authdata_raw_ptr(cred), fido_cred_authdata_raw_len(cred));
      res.alg = fido_cred_type(cred);
      res.public_key = public_key_der(res.alg, fido_cred_pubkey_ptr(cred),
				      fido_cred_pubkey_len(cred));
      if(res.cred_id.empty() || res.auth_data.empty()) st = Status::Error;
    }
    fido_cred_free(&cred);
    return st;
  }

  Status Get(const GetRequest &req, const std::string &pin,
	     std::vector<GetResult> &res) override
  {
    res.clear();
    fido_assert_t *a = fido_assert_new();
    if(!a) return Status::Error;
    int r = fido_assert_set_rp(a, req.rp_id.c_str());
    if(r == FIDO_OK) {
      r = fido_assert_set_clientdata_hash(a, reinterpret_cast<const unsigned char *>
					  (req.cdh.data()), req.cdh.size());
    }
    for(const std::string &id : req.allow) {
      if(r != FIDO_OK) break;
      r = fido_assert_allow_cred(a, reinterpret_cast<const unsigned char *>(id.data()),
				 id.size());
    }
    if(r == FIDO_OK) r = fido_assert_set_up(a, req.up ? FIDO_OPT_TRUE : FIDO_OPT_FALSE);
    if(r == FIDO_OK) r = fido_dev_get_assert(dev, a, pin.empty() ? nullptr : pin.c_str());
    Status st = map_error(r);
    if(st == Status::Ok) {
      size_t n = fido_assert_count(a);
      for(size_t i = 0; i < n && i < 32; i++) {
	GetResult g;
	g.cred_id = bytes(fido_assert_id_ptr(a, i), fido_assert_id_len(a, i));
	// A key may leave out the ID when the site listed only one
	if(g.cred_id.empty() && req.allow.size() == 1) g.cred_id = req.allow[0];
#if defined(SB_FIDO2_NO_ASSERT_RAW)
	size_t raw_len = 0;
	const unsigned char *raw = assert_authdata_raw(a, i, raw_len);
	g.auth_data = raw ? bytes(raw, raw_len) : std::string();
#else
	g.auth_data = bytes(fido_assert_authdata_raw_ptr(a, i),
			    fido_assert_authdata_raw_len(a, i));
#endif
	g.sig = bytes(fido_assert_sig_ptr(a, i), fido_assert_sig_len(a, i));
	g.user_id = bytes(fido_assert_user_id_ptr(a, i), fido_assert_user_id_len(a, i));
	const char *un = fido_assert_user_name(a, i);
	if(un) g.user_name = un;
	if(g.cred_id.empty() || g.auth_data.empty() || (req.up && g.sig.empty())) continue;
	res.push_back(g);
      }
      if(res.empty()) st = req.up ? Status::Error : Status::NoCredential;
    }
    fido_assert_free(&a);
    return st;
  }

private:
  fido_dev_t *dev;
  std::string name;
};

std::unique_ptr<Key> Key::OpenFirst(std::string &err)
{
  static bool inited = false;
  if(!inited) {
    fido_init(0);
    inited = true;
  }
  err.clear();
  fido_dev_info_t *list = fido_dev_info_new(16);
  size_t n = 0;
  if(!list || fido_dev_info_manifest(list, 16, &n) != FIDO_OK || n == 0) {
    fido_dev_info_free(&list, 16);
    err = "No security key found. Plug in the key (on Linux your user needs access to "
      "its /dev/hidraw device, which the system gives to the person at the console).";
    return nullptr;
  }
  std::unique_ptr<Key> key;
  for(size_t i = 0; i < n && !key; i++) {
    const fido_dev_info_t *di = fido_dev_info_ptr(list, i);
    const char *path = fido_dev_info_path(di);
    if(!path) continue;
    std::string name;
    if(fido_dev_info_manufacturer_string(di)) name = fido_dev_info_manufacturer_string(di);
    if(fido_dev_info_product_string(di)) {
      if(!name.empty()) name += " ";
      name += fido_dev_info_product_string(di);
    }
    fido_dev_t *dev = fido_dev_new();
    if(!dev) continue;
    int r = fido_dev_open(dev, path);
    if(r != FIDO_OK) {
      fido_dev_free(&dev);
      err = std::string("The security key could not be opened: ") + fido_strerr(r);
      continue;
    }
    key.reset(new FidoKey(dev, name.empty() ? std::string("Security key") : name));
  }
  fido_dev_info_free(&list, 16);
  if(key) err.clear();
  return key;
}

#elif defined(SB_SOFT_FIDO)
// ------------------------------------------------------------------
// Test key (SB_SOFT_FIDO builds only): P-256, credentials in memory,
// "touched" after half a second
// ------------------------------------------------------------------
bool Available() { return true; }

namespace {
struct SoftCred {
  std::string rp_id, user_id, user_name;
  EVP_PKEY *key = nullptr;
  bool resident = false;
};
std::mutex g_mu;
std::map<std::string, SoftCred> g_creds; // By credential ID
uint32_t g_counter = 0;

std::string sha256(const std::string &s)
{
  unsigned char d[32];
  SHA256(reinterpret_cast<const unsigned char *>(s.data()), s.size(), d);
  return std::string(reinterpret_cast<char *>(d), 32);
}

void put32(std::string &out, uint32_t v)
{
  for(int sh = 24; sh >= 0; sh -= 8) out += (char)((v >> sh) & 0xff);
}

std::string cose_es256(EVP_PKEY *k)
{
  unsigned char pub[65];
  size_t n = 0;
  if(!EVP_PKEY_get_octet_string_param(k, OSSL_PKEY_PARAM_PUB_KEY, pub, sizeof(pub), &n) ||
     n != 65) return std::string();
  std::string c;
  c += (char)0xa5;                       // map(5)
  c += (char)0x01; c += (char)0x02;      // kty: EC2
  c += (char)0x03; c += (char)0x26;      // alg: -7
  c += (char)0x20; c += (char)0x01;      // crv: P-256
  c += (char)0x21; c += (char)0x58; c += (char)0x20;
  c += std::string(reinterpret_cast<char *>(pub + 1), 32);
  c += (char)0x22; c += (char)0x58; c += (char)0x20;
  c += std::string(reinterpret_cast<char *>(pub + 33), 32);
  return c;
}
} // namespace

class SoftKey : public Key {
public:
  std::string Name() override { return "sbrowser test key"; }
  bool IsFido2() override { return true; }
  bool HasPin() override { return false; }
  int PinRetries() override { return -1; }
  void SetTimeout(int) override { }
  void Cancel() override { cancelled = true; }

  bool touch()
  {
    for(int i = 0; i < 10; i++) {
      if(cancelled) return false;
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return !cancelled;
  }

  Status Make(const MakeRequest &req, const std::string &, MakeResult &res) override
  {
    bool es256 = req.algs.empty();
    for(int a : req.algs) if(a == -7) es256 = true;
    if(!es256) return Status::NotSupported;
    {
      std::lock_guard<std::mutex> lock(g_mu);
      for(const std::string &id : req.exclude) {
	auto it = g_creds.find(id);
	if(it != g_creds.end() && it->second.rp_id == req.rp_id) {
	  return touch() ? Status::Excluded : Status::Cancelled;
	}
      }
    }
    if(!touch()) return Status::Cancelled;
    EVP_PKEY *k = EVP_EC_gen("P-256");
    if(!k) return Status::Error;
    unsigned char idb[32];
    RAND_bytes(idb, sizeof(idb));
    std::string id(reinterpret_cast<char *>(idb), sizeof(idb));
    std::string ad = sha256(req.rp_id);
    ad += (char)0x45;                      // UP, UV, AT
    std::lock_guard<std::mutex> lock(g_mu);
    put32(ad, ++g_counter);
    ad += std::string(16, 'T');            // AAGUID (zeroed by the attestation)
    ad += (char)0; ad += (char)id.size();
    ad += id;
    ad += cose_es256(k);
    SoftCred c;
    c.rp_id = req.rp_id;
    c.user_id = req.user_id;
    c.user_name = req.user_name;
    c.key = k;
    c.resident = req.resident;
    g_creds[id] = c;
    res.cred_id = id;
    res.auth_data = ad;
    res.alg = -7;
    int n = i2d_PUBKEY(k, nullptr);
    if(n > 0) {
      res.public_key.resize((size_t)n);
      unsigned char *p = reinterpret_cast<unsigned char *>(&res.public_key[0]);
      i2d_PUBKEY(k, &p);
    }
    return Status::Ok;
  }

  Status Get(const GetRequest &req, const std::string &, std::vector<GetResult> &res) override
  {
    res.clear();
    std::vector<std::string> ids;
    {
      std::lock_guard<std::mutex> lock(g_mu);
      for(auto &kv : g_creds) {
	if(kv.second.rp_id != req.rp_id) continue;
	bool listed = req.allow.empty() ? kv.second.resident : false;
	for(const std::string &a : req.allow) if(a == kv.first) listed = true;
	if(listed) ids.push_back(kv.first);
      }
    }
    if(ids.empty()) {
      if(req.up && !touch()) return Status::Cancelled;
      return Status::NoCredential;
    }
    if(req.up && !touch()) return Status::Cancelled;
    std::lock_guard<std::mutex> lock(g_mu);
    for(const std::string &id : ids) {
      SoftCred &c = g_creds[id];
      GetResult g;
      g.cred_id = id;
      g.auth_data = sha256(req.rp_id);
      g.auth_data += (char)(req.up ? 0x05 : 0x04);
      put32(g.auth_data, ++g_counter);
      std::string msg = g.auth_data + req.cdh;
      EVP_MD_CTX *ctx = EVP_MD_CTX_new();
      size_t n = 0;
      if(ctx && EVP_DigestSignInit(ctx, nullptr, EVP_sha256(), nullptr, c.key) == 1 &&
	 EVP_DigestSign(ctx, nullptr, &n, reinterpret_cast<const unsigned char *>(msg.data()),
			msg.size()) == 1) {
	g.sig.resize(n);
	EVP_DigestSign(ctx, reinterpret_cast<unsigned char *>(&g.sig[0]), &n,
		       reinterpret_cast<const unsigned char *>(msg.data()), msg.size());
	g.sig.resize(n);
      }
      EVP_MD_CTX_free(ctx);
      g.user_id = c.user_id;
      g.user_name = c.user_name;
      res.push_back(g);
    }
    return Status::Ok;
  }

private:
  std::atomic<bool> cancelled{false};
};

std::unique_ptr<Key> Key::OpenFirst(std::string &err)
{
  err.clear();
  return std::unique_ptr<Key>(new SoftKey);
}

#else
// ------------------------------------------------------------------
// No backend: the bridge is not offered
// ------------------------------------------------------------------
bool Available() { return false; }

std::unique_ptr<Key> Key::OpenFirst(std::string &err)
{
  err = "This build has no security key support (libfido2 development files were missing).";
  return nullptr;
}
#endif

} // namespace sbfido
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
