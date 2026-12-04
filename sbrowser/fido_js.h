// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Header File Name: fido_js.h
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

The page side of the WebAuthn bridge (Linux): navigator.credentials
create() and get() with publicKey options, PublicKeyCredential and the
response classes. Added to the top frame only, before the page's own
scripts, on sites that allow security keys. Requests go to the browser
with a token that only this script knows (frames from other sites get
neither the script nor the token). The browser takes the page's
address from the engine, not from the request.
*/
// ----------------------------------------------------------- //
#ifndef __SB_FIDO_JS_HPP__
#define __SB_FIDO_JS_HPP__

// "@SBTOKEN@" is replaced with the window's random token
static const char *kFidoScript = R"SBJS(
(function() {
'use strict';
if(window.PublicKeyCredential && navigator.credentials && navigator.credentials.get) return;
const mh = window.webkit && window.webkit.messageHandlers &&
  window.webkit.messageHandlers.sbfido;
if(!mh) return;
const post = mh.postMessage.bind(mh);
const TOKEN = '@SBTOKEN@';
let nextId = 1;
const priv = new WeakMap();
const P = (o) => priv.get(o) || {};

function toB64(buf) {
  let u8;
  if(buf instanceof ArrayBuffer) u8 = new Uint8Array(buf);
  else if(ArrayBuffer.isView(buf)) u8 = new Uint8Array(buf.buffer, buf.byteOffset, buf.byteLength);
  else throw new TypeError('Expected an ArrayBuffer or a typed array');
  let s = '';
  for(let i = 0; i < u8.length; i++) s += String.fromCharCode(u8[i]);
  return btoa(s).replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
}
function fromB64(s) {
  if(typeof s !== 'string') throw new TypeError('Expected a base64url string');
  s = s.replace(/-/g, '+').replace(/_/g, '/');
  while(s.length % 4) s += '=';
  const bin = atob(s);
  const u8 = new Uint8Array(bin.length);
  for(let i = 0; i < bin.length; i++) u8[i] = bin.charCodeAt(i);
  return u8.buffer;
}
function domError(name, msg) {
  return new DOMException(msg || 'The operation either timed out or was not allowed.', name);
}
function illegal() { throw new TypeError('Illegal constructor'); }

const Cred = window.Credential || (function() {
  function Credential() { illegal(); }
  Object.defineProperty(Credential.prototype, 'id', { get() { return P(this).id; } });
  Object.defineProperty(Credential.prototype, 'type', { get() { return 'public-key'; } });
  window.Credential = Credential;
  return Credential;
})();

function AuthenticatorResponse() { illegal(); }
Object.defineProperty(AuthenticatorResponse.prototype, 'clientDataJSON',
  { get() { return P(this).clientDataJSON; } });

function AuthenticatorAttestationResponse() { illegal(); }
AuthenticatorAttestationResponse.prototype = Object.create(AuthenticatorResponse.prototype);
AuthenticatorAttestationResponse.prototype.constructor = AuthenticatorAttestationResponse;
Object.defineProperty(AuthenticatorAttestationResponse.prototype, 'attestationObject',
  { get() { return P(this).attestationObject; } });
AuthenticatorAttestationResponse.prototype.getTransports = function() { return ['usb']; };
AuthenticatorAttestationResponse.prototype.getAuthenticatorData =
  function() { return P(this).authenticatorData; };
AuthenticatorAttestationResponse.prototype.getPublicKey =
  function() { return P(this).publicKey || null; };
AuthenticatorAttestationResponse.prototype.getPublicKeyAlgorithm =
  function() { return P(this).alg; };

function AuthenticatorAssertionResponse() { illegal(); }
AuthenticatorAssertionResponse.prototype = Object.create(AuthenticatorResponse.prototype);
AuthenticatorAssertionResponse.prototype.constructor = AuthenticatorAssertionResponse;
for(const f of ['authenticatorData', 'signature', 'userHandle']) {
  Object.defineProperty(AuthenticatorAssertionResponse.prototype, f,
    { get() { return P(this)[f]; } });
}

function PublicKeyCredential() { illegal(); }
PublicKeyCredential.prototype = Object.create(Cred.prototype);
PublicKeyCredential.prototype.constructor = PublicKeyCredential;
for(const f of ['id', 'rawId', 'response', 'authenticatorAttachment']) {
  Object.defineProperty(PublicKeyCredential.prototype, f, { get() { return P(this)[f]; } });
}
Object.defineProperty(PublicKeyCredential.prototype, 'type', { get() { return 'public-key'; } });
PublicKeyCredential.prototype.getClientExtensionResults = function() {
  return Object.assign({}, P(this).ext);
};
PublicKeyCredential.prototype.toJSON = function() {
  const p = P(this), r = P(p.response), out = {};
  for(const k of ['clientDataJSON', 'attestationObject', 'authenticatorData', 'signature',
		  'userHandle', 'publicKey']) {
    if(r[k]) out[k] = toB64(r[k]);
  }
  if(r.attestationObject) {
    out.transports = ['usb'];
    out.publicKeyAlgorithm = r.alg;
  }
  return { id: p.id, rawId: p.id, type: 'public-key', response: out,
	   authenticatorAttachment: 'cross-platform',
	   clientExtensionResults: Object.assign({}, p.ext) };
};
PublicKeyCredential.isUserVerifyingPlatformAuthenticatorAvailable =
  () => Promise.resolve(false);
PublicKeyCredential.isConditionalMediationAvailable = () => Promise.resolve(false);
PublicKeyCredential.getClientCapabilities = () => Promise.resolve({
  conditionalCreate: false, conditionalGet: false, hybridTransport: false,
  passkeyPlatformAuthenticator: false, userVerifyingPlatformAuthenticator: false,
  relatedOrigins: false, signalAllAcceptedCredentials: false,
  signalCurrentUserDetails: false, signalUnknownCredential: false });
function fromJsonIds(list) {
  return (list || []).map((c) => Object.assign({}, c, { id: fromB64(c.id) }));
}
PublicKeyCredential.parseCreationOptionsFromJSON = function(o) {
  const r = Object.assign({}, o);
  r.challenge = fromB64(o.challenge);
  r.user = Object.assign({}, o.user, { id: fromB64(o.user.id) });
  if(o.excludeCredentials) r.excludeCredentials = fromJsonIds(o.excludeCredentials);
  return r;
};
PublicKeyCredential.parseRequestOptionsFromJSON = function(o) {
  const r = Object.assign({}, o);
  r.challenge = fromB64(o.challenge);
  if(o.allowCredentials) r.allowCredentials = fromJsonIds(o.allowCredentials);
  return r;
};

function make(proto, fields) {
  const o = Object.create(proto);
  priv.set(o, fields);
  return o;
}

function request(op, msg, signal) {
  return new Promise((resolve, reject) => {
    if(signal && signal.aborted) {
      reject(signal.reason !== undefined ? signal.reason : domError('AbortError', 'Aborted'));
      return;
    }
    const id = nextId++;
    let done = false;
    const onAbort = () => {
      if(done) return;
      done = true;
      post({ token: TOKEN, op: 'cancel', id: id }).catch(() => {});
      reject(signal.reason !== undefined ? signal.reason : domError('AbortError', 'Aborted'));
    };
    if(signal) signal.addEventListener('abort', onAbort, { once: true });
    msg.token = TOKEN;
    msg.op = op;
    msg.id = id;
    post(msg).then((text) => {
      if(done) return;
      done = true;
      if(signal) signal.removeEventListener('abort', onAbort);
      let r;
      try { r = JSON.parse(text); } catch(e) { r = { ok: false, name: 'NotAllowedError' }; }
      if(!r.ok) { reject(domError(r.name || 'NotAllowedError', r.message)); return; }
      resolve(r);
    }, () => {
      if(done) return;
      done = true;
      reject(domError('NotAllowedError'));
    });
  });
}

function ids(list) {
  return (list || []).filter((c) => !c.type || c.type === 'public-key').map((c) => toB64(c.id));
}

function create(options) {
  const pk = options.publicKey;
  let msg;
  try {
    const sel = pk.authenticatorSelection || {};
    msg = {
      rpId: (pk.rp && pk.rp.id) || '',
      rpName: (pk.rp && pk.rp.name) || '',
      userId: toB64(pk.user.id),
      userName: String(pk.user.name || ''),
      userDisplay: String(pk.user.displayName || ''),
      challenge: toB64(pk.challenge),
      algs: (pk.pubKeyCredParams || []).filter((p) => p.type === 'public-key')
	.map((p) => Number(p.alg)),
      exclude: ids(pk.excludeCredentials),
      residentKey: sel.residentKey || (sel.requireResidentKey ? 'required' : 'discouraged'),
      uv: sel.userVerification || 'preferred',
      timeout: Number(pk.timeout) || 0
    };
  } catch(e) {
    return Promise.reject(e instanceof TypeError ? e : new TypeError(String(e)));
  }
  return request('create', msg, options.signal).then((r) => {
    const response = make(AuthenticatorAttestationResponse.prototype, {
      clientDataJSON: fromB64(r.clientDataJSON),
      attestationObject: fromB64(r.attestationObject),
      authenticatorData: fromB64(r.authenticatorData),
      publicKey: r.publicKey ? fromB64(r.publicKey) : null,
      alg: r.alg
    });
    const ext = {};
    if(pk.extensions && pk.extensions.credProps) ext.credProps = { rk: !!r.rk };
    return make(PublicKeyCredential.prototype, {
      id: r.id, rawId: fromB64(r.id), response: response,
      authenticatorAttachment: 'cross-platform', ext: ext
    });
  });
}

function get(options) {
  const pk = options.publicKey;
  if(options.mediation === 'conditional') {
    // No passkey autofill: wait until the page gives up
    return new Promise((resolve, reject) => {
      if(options.signal) {
	options.signal.addEventListener('abort', () => reject(options.signal.reason !== undefined
	  ? options.signal.reason : domError('AbortError', 'Aborted')), { once: true });
      }
    });
  }
  let msg;
  try {
    msg = {
      rpId: pk.rpId || '',
      challenge: toB64(pk.challenge),
      allow: ids(pk.allowCredentials),
      uv: pk.userVerification || 'preferred',
      appid: (pk.extensions && typeof pk.extensions.appid === 'string') ?
	pk.extensions.appid : '',
      timeout: Number(pk.timeout) || 0
    };
  } catch(e) {
    return Promise.reject(e instanceof TypeError ? e : new TypeError(String(e)));
  }
  return request('get', msg, options.signal).then((r) => {
    const response = make(AuthenticatorAssertionResponse.prototype, {
      clientDataJSON: fromB64(r.clientDataJSON),
      authenticatorData: fromB64(r.authenticatorData),
      signature: fromB64(r.signature),
      userHandle: r.userHandle ? fromB64(r.userHandle) : null
    });
    const ext = {};
    if(msg.appid) ext.appid = !!r.appid;
    return make(PublicKeyCredential.prototype, {
      id: r.id, rawId: fromB64(r.id), response: response,
      authenticatorAttachment: 'cross-platform', ext: ext
    });
  });
}

const orig = navigator.credentials;
const container = {
  create(options) {
    if(options && options.publicKey) return create(options);
    if(orig && orig.create) return orig.create(options);
    return Promise.reject(domError('NotSupportedError', 'Not supported'));
  },
  get(options) {
    if(options && options.publicKey) return get(options);
    if(orig && orig.get) return orig.get(options);
    return Promise.reject(domError('NotSupportedError', 'Not supported'));
  },
  store(c) {
    if(orig && orig.store) return orig.store(c);
    return Promise.reject(domError('NotSupportedError', 'Not supported'));
  },
  preventSilentAccess() {
    if(orig && orig.preventSilentAccess) return orig.preventSilentAccess();
    return Promise.resolve();
  }
};
Object.defineProperty(Navigator.prototype, 'credentials',
  { configurable: true, enumerable: true, get() { return container; } });
for(const [n, v] of [['PublicKeyCredential', PublicKeyCredential],
		     ['AuthenticatorResponse', AuthenticatorResponse],
		     ['AuthenticatorAttestationResponse', AuthenticatorAttestationResponse],
		     ['AuthenticatorAssertionResponse', AuthenticatorAssertionResponse]]) {
  Object.defineProperty(window, n, { configurable: true, writable: true, value: v });
}
})();
)SBJS";

#endif // __SB_FIDO_JS_HPP__
// ----------------------------------------------------------- //
// ------------------------------- //
// --------- End of File --------- //
// ------------------------------- //
