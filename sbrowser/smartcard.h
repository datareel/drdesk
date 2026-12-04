// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: smartcard.h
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

Smart card and YubiKey (PIV) certificate sign-in, for sites that ask
for a TLS client certificate (CAC, PIV, a YubiKey in PIV mode).

Linux: the certificates are found with p11-kit in the PKCS#11 modules
the system registered (OpenSC for cards and YubiKeys), only from
module files owned by root and writable only by root. The engine
(WebKitGTK) is given the certificate's and key's PKCS#11 URIs; the
private key never leaves the card, and the PIN goes from a prompt to
the engine, which gives it to the card.

Windows: WebView2 offers the certificates in the Windows store
(smart cards through their minidriver), and Windows asks for the PIN.
*/
// ----------------------------------------------------------- //
#ifndef __SB_SMARTCARD_HPP__
#define __SB_SMARTCARD_HPP__

#include <string>
#include <vector>

namespace sbcard {

struct CardCert {
  std::string token;     // Token (card) label
  std::string label;     // Certificate object label
  std::string subject;   // Subject and issuer names, "" if unknown
  std::string issuer;
  std::string expires;   // Not valid after, "YYYY-MM-DD", "" if unknown
  bool expired = false;
  bool login_required = true; // The card needs its PIN to sign
  std::string cert_uri;  // PKCS#11 URIs for the engine
  std::string key_uri;
};

// True when this build can use smart card certificates
bool Available();

// Certificates on the cards and tokens inserted now. False with err if
// PKCS#11 could not be used; an empty list is not an error.
bool ListCertificates(std::vector<CardCert> &certs, std::string &err);

// One line for a list: subject, issuer, expiry and card
std::string Describe(const CardCert &c);

} // namespace sbcard

#endif // __SB_SMARTCARD_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
