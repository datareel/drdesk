// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: fidokey.h
// Compiler Used: MSVC, GCC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/02/2026
// Date Last Modified: 12/02/2026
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

Security keys (FIDO2 and U2F, such as a YubiKey) for the WebAuthn
bridge on Linux, where the web engine (WebKitGTK) has no WebAuthn of
its own. The key is reached with libfido2; the private keys never
leave it. The engine code (engine.cpp) checks the page and the
relying party, builds the client data and asks the person to touch
the key; this file only talks to the key.

A test build (SB_SOFT_FIDO) replaces the key with a software key held
in memory, for automated tests. It is never part of a release build.
*/
// ----------------------------------------------------------- //
#ifndef __SB_FIDO_HPP__
#define __SB_FIDO_HPP__

#include <memory>
#include <string>
#include <vector>

namespace sbfido {

enum class Status {
  Ok, Cancelled, Timeout, NoDevice, PinRequired, PinInvalid, PinBlocked,
  Excluded, NoCredential, NotSupported, Error
};

struct MakeRequest {
  std::string rp_id, rp_name;
  std::string user_id, user_name, user_display; // user_id: bytes
  std::string cdh;                    // SHA-256 of the client data
  std::vector<int> algs;              // COSE algorithms, the site's order
  std::vector<std::string> exclude;   // Credential IDs already registered
  bool resident = false;              // A passkey kept on the key
};

struct MakeResult {
  std::string cred_id, auth_data;     // Raw authenticator data
  std::string public_key;             // SubjectPublicKeyInfo (DER), "" if unknown
  int alg = 0;
};

struct GetRequest {
  std::string rp_id, cdh;
  std::vector<std::string> allow;     // Credential IDs, empty: passkeys on the key
  bool up = true;                     // false: only check, no touch
};

struct GetResult {
  std::string cred_id, auth_data, sig, user_id, user_name;
};

// Built with a key backend (libfido2, or the test key)
bool Available();
std::string StatusText(Status s);

class Key {
public:
  virtual ~Key() { }
  // The first security key plugged in; nullptr and err if none
  static std::unique_ptr<Key> OpenFirst(std::string &err);
  virtual std::string Name() = 0;
  virtual bool IsFido2() = 0;
  virtual bool HasPin() = 0;
  virtual int PinRetries() = 0;       // -1 if unknown
  // Blocking: these wait for the touch. Cancel() may be called from
  // another thread. The PIN is used once and not kept.
  virtual void SetTimeout(int ms) = 0;
  virtual Status Make(const MakeRequest &req, const std::string &pin, MakeResult &res) = 0;
  virtual Status Get(const GetRequest &req, const std::string &pin,
		     std::vector<GetResult> &res) = 0;
  virtual void Cancel() = 0;
};

} // namespace sbfido

#endif // __SB_FIDO_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
