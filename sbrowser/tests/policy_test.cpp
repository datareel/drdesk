// ------------------------------- //
// -------- Start of File -------- //
// ------------------------------- //
// ----------------------------------------------------------- //
// C++ Source Code File Name: policy_test.cpp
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

Tests for the sbpolicy library and the guard's SHA-256. Needs no
display and no network:

  sbpolicy_test [work folder]

Exit status 0 when every check passes.
*/
// ----------------------------------------------------------- //

#include "sbpolicy.h"
#include "sbsha256.h"
#include "sbenv.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;
using namespace sbpolicy;

static int failures = 0;
static int checks = 0;

#define CHECK(cond) do { checks++; if(!(cond)) { failures++; \
  fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while(0)

static std::string sha_hex(const std::string &s)
{
  sbsha256::SHA256 h;
  h.Update(s.data(), s.size());
  return h.FinalHex();
}

static void test_sha256()
{
  CHECK(sha_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  CHECK(sha_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  CHECK(sha_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
	"248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  // One million 'a' fed in odd sized pieces
  sbsha256::SHA256 h;
  std::string chunk(997, 'a');
  size_t left = 1000000;
  while(left) {
    size_t n = left < chunk.size() ? left : chunk.size();
    h.Update(chunk.data(), n);
    left -= n;
  }
  CHECK(h.FinalHex() == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

static void test_env()
{
  CHECK(sbenv::IsBlockedEnv("LD_PRELOAD"));
  CHECK(sbenv::IsBlockedEnv("webview2_additional_browser_arguments")); // Windows case
  CHECK(sbenv::IsBlockedEnv("WEBKIT_INSPECTOR_SERVER"));
  CHECK(!sbenv::IsBlockedEnv("HOME"));
  CHECK(!sbenv::IsBlockedEnv("LD_PRELOADX"));
  CHECK(!sbenv::IsBlockedEnv("LD_PRELOA"));
}

static void test_hosts()
{
  std::string s, err;
  s = "Bank.COM."; CHECK(NormalizeHostRule(s, err) && s == "bank.com");
  s = "*.Bank.com"; CHECK(NormalizeHostRule(s, err) && s == "*.bank.com");
  s = "*.com"; CHECK(!NormalizeHostRule(s, err));
  s = "bank..com"; CHECK(!NormalizeHostRule(s, err));
  s = "-bank.com"; CHECK(!NormalizeHostRule(s, err));
  s = "b\xc3\xa4nk.com"; CHECK(!NormalizeHostRule(s, err)); // Unicode: use xn--
  s = "xn--bnk-sna.com"; CHECK(NormalizeHostRule(s, err));
  s = "10.1.2.3"; CHECK(NormalizeHostRule(s, err));
  s = "*.10.1.2.3"; CHECK(!NormalizeHostRule(s, err));
  s = "1.2.3"; CHECK(!NormalizeHostRule(s, err));

  std::vector<std::string> rules = { "bank.com", "*.secure.bank.com" };
  CHECK(HostMatches("bank.com", rules));
  CHECK(HostMatches("BANK.com.", rules));
  CHECK(!HostMatches("www.bank.com", rules));
  CHECK(HostMatches("a.secure.bank.com", rules));
  CHECK(!HostMatches("secure.bank.com", rules));
  CHECK(!HostMatches("evilsecure.bank.com", rules));
  CHECK(!HostMatches("bank.com.evil.net", rules));
  CHECK(!HostMatches("evilbank.com", rules));
}

static void test_navigation()
{
  SiteProfile p = NewSiteProfile("bank", "Bank", "https://www.bank.com/login");
  CHECK(p.allowed_hosts.size() == 1 && p.allowed_hosts[0] == "www.bank.com");
  p.allowed_hosts = { "bank.com", "*.bank.com" };
  p.frame_hosts = { "captcha.example" };

  CHECK(CheckNavigation(p, "https://www.bank.com/login?x=1#a", true).allowed);
  CHECK(CheckNavigation(p, "https://bank.com/", true).allowed);
  CHECK(CheckNavigation(p, "https://www.bank.com:443/", true).allowed);
  CHECK(CheckNavigation(p, "about:blank", true).allowed);
  CHECK(!CheckNavigation(p, "http://www.bank.com/", true).allowed);
  CHECK(!CheckNavigation(p, "https://www.bank.com:8443/", true).allowed);
  CHECK(!CheckNavigation(p, "https://evil.net/", true).allowed);
  CHECK(!CheckNavigation(p, "https://bank.com.evil.net/", true).allowed);
  CHECK(!CheckNavigation(p, "https://www.bank.com@evil.net/", true).allowed);
  CHECK(!CheckNavigation(p, "https://user:pw@www.bank.com/", true).allowed);
  // A browser reads the backslash as a path separator: evil.net
  CHECK(!CheckNavigation(p, "https://evil.net\\.bank.com/", true).allowed);
  CHECK(!CheckNavigation(p, "https://evil.net%5c.bank.com/", true).allowed);
  CHECK(!CheckNavigation(p, "https://www.bank.com\t/", true).allowed);
  CHECK(!CheckNavigation(p, "javascript:alert(1)", true).allowed);
  CHECK(!CheckNavigation(p, "data:text/html,hi", true).allowed);
  CHECK(!CheckNavigation(p, "blob:https://www.bank.com/1234", true).allowed);
  CHECK(!CheckNavigation(p, "file:///etc/passwd", true).allowed);
  CHECK(!CheckNavigation(p, "https://www.b\xc3\xa4nk.com/", true).allowed);
  CHECK(!CheckNavigation(p, "https://[::1]/", true).allowed);
  // Frame hosts only inside frames
  CHECK(!CheckNavigation(p, "https://captcha.example/x", true).allowed);
  CHECK(CheckNavigation(p, "https://captcha.example/x", false).allowed);
  Verdict v = CheckNavigation(p, "https://evil.net/", true);
  CHECK(v.host == "evil.net" && !v.reason.empty());
  // The log names the kind of address it could not read
  CHECK(CheckNavigation(p, "blob:https://www.bank.com/1234", true).reason.find("blob:") !=
	std::string::npos);

  // blob: downloads: only from the site's own origin, with downloads on
  const std::string blob = "blob:https://www.bank.com/5e1c6b2a-7f0d-4c1e-9a3b-2d4f6e8a0b1c";
  p.allow_downloads = false;
  CHECK(!CheckNavigationOrDownload(p, blob, true).allowed);
  CHECK(!CheckNavigationOrDownload(p, blob, false).allowed);
  p.allow_downloads = true;
  CHECK(CheckNavigationOrDownload(p, blob, true).allowed);
  CHECK(CheckNavigationOrDownload(p, blob, false).allowed);
  CHECK(CheckNavigationOrDownload(p, blob, true).host == "www.bank.com");
  CHECK(CheckNavigationOrDownload(p, "blob:https://www.bank.com:443/1234", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:https://evil.net/1234", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:https://bank.com.evil.net/1234", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:http://www.bank.com/1234", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:https://www.bank.com:8443/1234", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:https://www.bank.com@evil.net/1234", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:https://evil.net\\.bank.com/1234", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:null/1234", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:https://www.bank.com/", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:https://www.bank.com/a/b", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:https://www.bank.com/1234?x", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "blob:blob:https://www.bank.com/1234", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "BLOB:https://evil.net/1234", true).allowed);
  // A frame host may make a blob only inside a frame, as with pages
  CHECK(!CheckNavigationOrDownload(p, "blob:https://captcha.example/1234", true).allowed);
  CHECK(CheckNavigationOrDownload(p, "blob:https://captcha.example/1234", false).allowed);
  // data: and the rest stay refused, and other addresses are unchanged
  CHECK(!CheckNavigationOrDownload(p, "data:application/pdf;base64,JVBERi0=", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "javascript:alert(1)", true).allowed);
  CHECK(CheckNavigationOrDownload(p, "https://www.bank.com/", true).allowed);
  CHECK(!CheckNavigationOrDownload(p, "https://evil.net/", true).allowed);
  p.allow_downloads = false;
  CHECK(CheckNavigationOrDownload(p, "https://www.bank.com/", true).allowed);
  // Page checks (auto-fill, security keys) never take a blob: address
  p.allow_downloads = true;
  CHECK(!CheckNavigation(p, blob, true).allowed);
  p.allow_downloads = false;
}

static void test_profiles(const std::string &work)
{
  std::string dir = (fs::path(work) / "sites").string();
  fs::remove_all(dir);
  std::string err;
  SiteProfile p = NewSiteProfile("my-bank", "My Bank", "https://online.mybank.com/");
  p.allowed_hosts.push_back("*.mybank.com");
  p.frame_hosts = { "login.partner.com" };
  p.cert_pins = { "ab:cd:ef:01:23:45:67:89:ab:cd:ef:01:23:45:67:89:ab:cd:ef:01:23:45:67:89:ab:cd:ef:01:23:45:67:89" };
  p.idle_minutes = 7;
  p.storage = StorageMode::KeepSiteData;
  p.vault_login = true;
  p.allow_popups = true;
  p.keep_open = true;
  p.allow_client_cert = true;
  p.allow_security_key = true;
  p.auto_fill = false;
  p.reload_minutes = 15;
  p.folder = "Brokerage/Retirement accounts";
  p.epdb_database = "/home/u/.encrypted_password_database/data/bank.ehd";
  p.epdb_record = "My Bank";
  p.links = { { "Statements", "https://online.mybank.com/stmts?x=1;y=2&z=%20" },
	      { "Card", "https://cards.mybank.com/" } };
  {
    SiteLink bad{ "Evil", "https://evil.example/" };
    CHECK(!ValidateLink(p, bad, err));
    bad = { "A|B", "https://cards.mybank.com/" };
    CHECK(!ValidateLink(p, bad, err));
    bad = { "Frag", "https://cards.mybank.com/#x" };
    CHECK(!ValidateLink(p, bad, err));
    bad = { "Plain", "http://cards.mybank.com/" };
    CHECK(!ValidateLink(p, bad, err));
    bad = { "  Ok ", " https://cards.mybank.com/a " };
    CHECK(ValidateLink(p, bad, err) && bad.name == "Ok" && bad.url == "https://cards.mybank.com/a");
    SiteProfile many = p;
    many.links.assign(kMaxSiteLinks + 1, p.links[1]);
    CHECK(!ValidateProfile(many, err));
    CHECK(ValidateProfile(p, err));
  }
  CHECK(SaveSite(dir, p, err));
  SiteProfile q;
  CHECK(LoadSite(SiteFileName(dir, "my-bank"), q, err));
  CHECK(q.name == "My Bank" && q.start_url == p.start_url);
  CHECK(q.allowed_hosts == p.allowed_hosts && q.frame_hosts == p.frame_hosts);
  CHECK(q.cert_pins.size() == 1 && q.idle_minutes == 7);
  CHECK(q.storage == StorageMode::KeepSiteData && q.vault_login && q.allow_popups);
  CHECK(!q.allow_downloads && q.block_screen_capture);
  CHECK(!q.spell_check); // Off unless a site turns it on
  {
    SiteProfile sp = p;
    sp.id = "spell-site";
    sp.spell_check = true;
    SiteProfile r;
    std::string sdir = dir + "/spell";
    fs::create_directories(sdir);
    CHECK(SaveSite(sdir, sp, err) && LoadSite(SiteFileName(sdir, "spell-site"), r, err));
    CHECK(r.spell_check);
  }
  CHECK(q.epdb_record == "My Bank" && q.epdb_database == p.epdb_database);
  CHECK(q.allow_client_cert && q.allow_security_key && !q.auto_fill);
  CHECK(q.links.size() == 2 && q.links[0].name == "Statements" &&
	q.links[0].url == p.links[0].url && q.links[1].url == "https://cards.mybank.com/");
  CHECK(q.keep_open && q.reload_minutes == 15 && q.folder == "Brokerage/Retirement accounts");

  std::vector<std::string> errors;
  auto sites = LoadSites(dir, errors);
  CHECK(sites.size() == 1 && errors.empty());

  // Bad profiles
  SiteProfile b = p;
  b.id = "Bad/Id"; CHECK(!ValidateProfile(b, err));
  b = p; b.start_url = "http://online.mybank.com/"; CHECK(!ValidateProfile(b, err));
  b = p; b.start_url = "https://other.com/"; CHECK(!ValidateProfile(b, err));
  b = p; b.allowed_hosts = { "*.com" }; CHECK(!ValidateProfile(b, err));
  b = p; b.cert_pins = { "nothex" }; CHECK(!ValidateProfile(b, err));
  b = p; b.reload_minutes = 7; CHECK(!ValidateProfile(b, err));
  b = p; b.reload_minutes = 60; CHECK(ValidateProfile(b, err));
  b = p; b.folder = " A /B/"; CHECK(!ValidateProfile(b, err)); // not normalized
  b = p; b.folder = "A/../B"; CHECK(!ValidateProfile(b, err));

  // Folder paths
  {
    std::string f = " Banking / Joint //"; CHECK(NormalizeFolder(f, err) && f == "Banking/Joint");
    f = "/"; CHECK(NormalizeFolder(f, err) && f.empty());
    f = "A|B"; CHECK(!NormalizeFolder(f, err));
    f = "A#B"; CHECK(!NormalizeFolder(f, err));
    f = "A\\B"; CHECK(!NormalizeFolder(f, err));
    f = "A\nB"; CHECK(!NormalizeFolder(f, err));
    f = ".."; CHECK(!NormalizeFolder(f, err));
    f = std::string(65, 'x'); CHECK(!NormalizeFolder(f, err));
    f = "1/2/3/4/5/6/7/8"; CHECK(NormalizeFolder(f, err));
    f = "1/2/3/4/5/6/7/8/9"; CHECK(!NormalizeFolder(f, err));
    f = "Cr\xc3\xa9" "dit, Inc"; CHECK(NormalizeFolder(f, err) && f == "Cr\xc3\xa9" "dit, Inc");
  }
  b = p; b.epdb_record = "a\tb"; CHECK(!ValidateProfile(b, err));
  b = p; b.epdb_database.clear(); CHECK(!ValidateProfile(b, err));
  b = p; b.name = "a\nb"; CHECK(!ValidateProfile(b, err));

  // A hand edited file with an unknown storage mode is refused
  {
    std::ofstream o(SiteFileName(dir, "broken"));
    o << "name = Broken\nstart_url = https://x.com/\nallowed_hosts = x.com\nstorage = forever\n";
  }
  errors.clear();
  sites = LoadSites(dir, errors);
  CHECK(sites.size() == 1 && errors.size() == 1);
  CHECK(DeleteSite(dir, "broken", err));
}

static void test_vault_records()
{
  AppSettings s;
  SiteProfile p = NewSiteProfile("x", "X", "https://x.com/");
  CHECK(!SiteDataEncrypted(p, s));
  p.storage = StorageMode::KeepSiteData;
  CHECK(SiteDataEncrypted(p, s));
  s.encrypt_site_data = false;
  CHECK(!SiteDataEncrypted(p, s));

  std::string in;
  CHECK(EpdbRecordInput({ { "username", "a\\b" }, { "password", "p w\n\tx" } }, in));
  CHECK(in == "username=a\\\\b\npassword=p w\\n\\tx\n");
  CHECK(!EpdbRecordInput({ { "password", "a\rb" } }, in) && in.empty());
  CHECK(!EpdbRecordInput({ { "user", "a" } }, in));
  CHECK(!EpdbRecordInput({ { "notes", std::string("a\0b", 3) } }, in));

  std::map<std::string, std::string> m;
  CHECK(ParseJsonStrings("{\"title\": \"chase\", \"username\": \"al\\\\ice\", "
			 "\"password\": \"p\\n\\u00e9\\ud83d\\ude00\"}", m));
  CHECK(m["title"] == "chase" && m["username"] == "al\\ice" &&
	m["password"] == "p\n\xc3\xa9\xf0\x9f\x98\x80");
  CHECK(ParseJsonStrings(" {} \n", m) && m.empty());
  CHECK(!ParseJsonStrings("{\"a\": 1}", m));
  CHECK(!ParseJsonStrings("{\"a\": \"x\", \"a\": \"y\"}", m));
  CHECK(!ParseJsonStrings("{\"a\": \"x\"} trailing", m));
  CHECK(!ParseJsonStrings("{\"a\": \"x", m));
  CHECK(!ParseJsonStrings("{\"a\": \"\\ud800\"}", m));
}

static void test_fingerprints()
{
  std::string fp = NormalizeFingerprint("abcdef0123456789ABCDEF0123456789abcdef0123456789abcdef0123456789");
  CHECK(fp.size() == 95 && fp.substr(0, 6) == "AB:CD:");
  CHECK(NormalizeFingerprint("abcd").empty());
  CHECK(PinMatches(fp, { "AB CD EF 01 23 45 67 89 AB CD EF 01 23 45 67 89 AB CD EF 01 23 45 67 89 AB CD EF 01 23 45 67 89" }));
  CHECK(!PinMatches(fp, { "00:CD:EF:01:23:45:67:89:AB:CD:EF:01:23:45:67:89:AB:CD:EF:01:23:45:67:89:AB:CD:EF:01:23:45:67:89" }));
  CHECK(!PinMatches("", { fp }));
}

static void test_cve_parsers()
{
  std::vector<Finding> out;
  std::string err;
  const char *osv = R"({"vulns":[
    {"id":"UBUNTU-CVE-2026-1111","aliases":[],"upstream":["CVE-2026-1111"],
     "summary":"WebKit use after free\nin JIT",
     "severity":[{"type":"CVSS_V3","score":"CVSS:3.1/AV:N/AC:L/PR:N/UI:N/S:U/C:H/I:H/A:H"}]},
    {"id":"USN-7000-1","aliases":["CVE-2026-2222"],"details":"Text \u00e9 \ud83d\ude00",
     "severity":[{"type":"Ubuntu","score":"medium"}]},
    {"id":"GHSA-x","severity":[{"type":"CVSS_V3","score":"CVSS:3.1/AV:N/AC:L/PR:N/UI:R/S:C/C:L/I:L/A:N"}]}
  ]})";
  CHECK(ParseOsvResponse(osv, "webkitgtk", out, err));
  CHECK(out.size() == 3);
  if(out.size() == 3) {
    CHECK(out[0].id == "CVE-2026-1111 (UBUNTU-CVE-2026-1111)");
    CHECK(std::fabs(out[0].cvss - 9.8) < 0.001 && out[0].severity == "CRITICAL");
    CHECK(out[0].summary.find('\n') == std::string::npos);
    CHECK(out[1].id == "CVE-2026-2222 (USN-7000-1)" && out[1].severity == "MEDIUM" && out[1].cvss < 0);
    CHECK(out[1].summary == "Text \xc3\xa9 \xf0\x9f\x98\x80");
    CHECK(std::fabs(out[2].cvss - 6.1) < 0.001 && out[2].severity == "MEDIUM");
  }
  out.clear();
  CHECK(ParseOsvResponse("{}", "x", out, err) && out.empty());
  CHECK(!ParseOsvResponse("{\"vulns\":[", "x", out, err));
  CHECK(!ParseOsvResponse("{\"a\":\"\\ud800\"}", "x", out, err)); // Lone surrogate
  CHECK(!ParseOsvResponse(std::string(100, '[') + std::string(100, ']'), "x", out, err)); // Depth

  const char *nvd = R"({"resultsPerPage":2,"totalResults":2,"vulnerabilities":[
    {"cve":{"id":"CVE-2025-0001","vulnStatus":"Analyzed",
      "descriptions":[{"lang":"es","value":"no"},{"lang":"en","value":"Heap overflow"}],
      "metrics":{"cvssMetricV31":[{"cvssData":{"baseScore":8.8,"baseSeverity":"HIGH"}}]}}},
    {"cve":{"id":"CVE-2025-0002","descriptions":[{"lang":"en","value":"Old"}],
      "metrics":{"cvssMetricV2":[{"cvssData":{"baseScore":5.0},"baseSeverity":"MEDIUM"}]}}},
    {"cve":{"id":"CVE-2025-0003","vulnStatus":"Rejected"}}
  ]})";
  out.clear();
  CHECK(ParseNvdResponse(nvd, "wxwidgets", out, err));
  CHECK(out.size() == 2);
  if(out.size() == 2) {
    CHECK(out[0].id == "CVE-2025-0001" && out[0].summary == "Heap overflow");
    CHECK(std::fabs(out[0].cvss - 8.8) < 0.001 && out[0].severity == "HIGH");
    CHECK(out[1].severity == "MEDIUM" && std::fabs(out[1].cvss - 5.0) < 0.001);
  }
  CHECK(!ParseNvdResponse("{\"message\":\"rate limited\"}", "x", out, err));

  // The NVD's virtual match also returns CVEs where the product is only
  // a platform ("running with", vulnerable:false): CVE-2019-0190 is an
  // Apache httpd bug listed with OpenSSL 1.1.1 and later
  const char *nvd2 = R"({"vulnerabilities":[
    {"cve":{"id":"CVE-2019-0190","descriptions":[{"lang":"en","value":"httpd mod_ssl loop"}],
      "metrics":{"cvssMetricV31":[{"cvssData":{"baseScore":7.5,"baseSeverity":"HIGH"}}]},
      "configurations":[{"operator":"AND","nodes":[
	{"operator":"OR","cpeMatch":[{"vulnerable":true,
	  "criteria":"cpe:2.3:a:apache:http_server:2.4.37:*:*:*:*:*:*:*"}]},
	{"operator":"OR","cpeMatch":[{"vulnerable":false,
	  "criteria":"cpe:2.3:a:openssl:openssl:*:*:*:*:*:*:*:*","versionStartIncluding":"1.1.1"}]}]}]}},
    {"cve":{"id":"CVE-2026-0100","descriptions":[{"lang":"en","value":"In range"}],
      "metrics":{"cvssMetricV31":[{"cvssData":{"baseScore":9.1,"baseSeverity":"CRITICAL"}}]},
      "configurations":[{"nodes":[{"cpeMatch":[{"vulnerable":true,
	"criteria":"cpe:2.3:a:openssl:openssl:*:*:*:*:*:*:*:*",
	"versionStartIncluding":"3.5.0","versionEndExcluding":"3.5.10"}]}]}]}},
    {"cve":{"id":"CVE-2026-0101","descriptions":[{"lang":"en","value":"Fixed already"}],
      "configurations":[{"nodes":[{"cpeMatch":[{"vulnerable":true,
	"criteria":"cpe:2.3:a:openssl:openssl:*:*:*:*:*:*:*:*",
	"versionStartIncluding":"3.5.0","versionEndExcluding":"3.5.9"}]}]}]}},
    {"cve":{"id":"CVE-2026-0102","descriptions":[{"lang":"en","value":"Exact version"}],
      "configurations":[{"nodes":[{"cpeMatch":[{"vulnerable":true,
	"criteria":"cpe:2.3:a:openssl:openssl:3.5.9:*:*:*:*:*:*:*"}]}]}]}},
    {"cve":{"id":"CVE-2026-0103","descriptions":[{"lang":"en","value":"Not analyzed yet"}]}}
  ]})";
  out.clear();
  CHECK(ParseNvdResponse(nvd2, "openssl", out, err,
			 "cpe:2.3:a:openssl:openssl:3.5.9:*:*:*:*:*:*:*"));
  CHECK(out.size() == 3);
  if(out.size() == 3) {
    CHECK(out[0].id == "CVE-2026-0100" && std::fabs(out[0].cvss - 9.1) < 0.001);
    CHECK(out[1].id == "CVE-2026-0102");
    CHECK(out[2].id == "CVE-2026-0103");
  }
  out.clear();
  CHECK(ParseNvdResponse(nvd2, "openssl", out, err) && out.size() == 5); // No CPE: all kept
}

static void test_versions_and_baseline(const std::string &work)
{
  CHECK(CompareVersions("2.52.6", "2.50.0") > 0);
  CHECK(CompareVersions("2.50", "2.50.0") == 0);
  CHECK(CompareVersions("3.0.13-0ubuntu3.16", "3.0.13") == 0);
  CHECK(CompareVersions("131.0.2903.70", "142.0") < 0);
  CHECK(CompareVersions("7.5", "7.10") < 0);

  std::string base = (fs::path(work) / "baseline.cfg").string();
  {
    std::ofstream o(base);
    o << "# test\nwebkitgtk = 2.50.0\nopenssl = 3.0.13\n";
  }
  std::vector<Component> comps(2);
  comps[0].key = "webkitgtk"; comps[0].name = "WebKitGTK"; comps[0].version = "2.48.1";
  comps[0].web_engine = true;
  comps[1].key = "openssl"; comps[1].name = "OpenSSL"; comps[1].version = "3.0.13";
  AppSettings s;
  s.cve_online = false;
  VulnReport r = CheckVulnerabilities(comps, base, s);
  CHECK(r.below_baseline && r.findings.size() == 1 && r.findings[0].component == "webkitgtk");
  CHECK(r.errors.empty() && !r.checked_at.empty());
  comps[0].version = "2.52.6";
  r = CheckVulnerabilities(comps, base, s);
  CHECK(!r.below_baseline && r.findings.empty());
}

static void test_settings(const std::string &work)
{
  std::string user = (fs::path(work) / "settings.cfg").string();
  std::string admin = (fs::path(work) / "policy.cfg").string();
  fs::remove(admin);
  AppSettings s;
  s.cve_online = false;
  s.block_cvss = 7.5;
  s.tls_timeout = 30;
  s.encrypt_site_data = false;
  s.vault_unlock_minutes = 15;
  s.folders = { "Banking", "Brokerage/Retirement, IRA" };
  std::string err;
  CHECK(SaveSettings(user, s, err));
  bool locked = true;
  AppSettings t = LoadSettings(user, admin, locked);
  CHECK(!locked && !t.cve_online && std::fabs(t.block_cvss - 7.5) < 0.001);
  CHECK(t.tls_timeout == 30 && !t.lock_sites);
  CHECK(!t.encrypt_site_data && t.vault_unlock_minutes == 15 && t.vault_file.empty());
  CHECK(t.folders == s.folders);
  s.vault_unlock_minutes = -1; // Until the launcher quits
  CHECK(SaveSettings(user, s, err));
  t = LoadSettings(user, admin, locked);
  CHECK(t.vault_unlock_minutes == -1 && t.show_address);
  {
    std::ofstream o(admin);
    o << "lock_sites = 1\ncve_online = 1\nlock_settings = yes\nsites_dir = /opt/sb/sites\n";
  }
  t = LoadSettings(user, admin, locked);
  CHECK(locked && t.lock_sites && t.cve_online && t.sites_dir == "/opt/sb/sites");
}

static void test_pack(const std::string &work)
{
  fs::path src = fs::path(work) / "pack-src";
  fs::path dst = fs::path(work) / "pack-dst";
  std::string pack = (fs::path(work) / "profile.pack").string();
  fs::remove_all(src);
  fs::remove_all(dst);
  fs::create_directories(src / "storage" / "IndexedDB" / "empty");
  {
    std::ofstream(src / "storage" / "local.sqlite", std::ios::binary) << std::string(200000, 'x');
    std::ofstream(src / "cookies.sqlite", std::ios::binary) << "cookie";
    std::ofstream(src / "zero", std::ios::binary);
  }
  std::error_code ec;
  fs::create_symlink("/etc/passwd", src / "link", ec); // Must be left out
  std::string err;
  CHECK(PackFolder(src.string(), pack, err));
  fs::create_directories(dst);
  CHECK(UnpackFolder(pack, dst.string(), err));
  CHECK(fs::file_size(dst / "storage" / "local.sqlite") == 200000);
  CHECK(fs::file_size(dst / "zero") == 0);
  CHECK(fs::is_directory(dst / "storage" / "IndexedDB" / "empty"));
  CHECK(!fs::exists(fs::symlink_status(dst / "link")));
  // Not into a folder that has files
  CHECK(!UnpackFolder(pack, dst.string(), err));

  // A hostile pack: "../escape" and an absolute name are refused
  auto hostile = [&](const std::string &name) {
    std::string bad = (fs::path(work) / "bad.pack").string();
    std::ofstream o(bad, std::ios::binary);
    o.write("SBPACK1\n", 8);
    o.put('F');
    uint64_t n = name.size();
    for(int i = 0; i < 8; i++) o.put((char)(n >> (8 * i)));
    o << name;
    for(int i = 0; i < 8; i++) o.put(i == 0 ? 1 : 0);
    o << "x" << 'E';
    o.close();
    fs::path d = fs::path(work) / "bad-dst";
    fs::remove_all(d);
    fs::create_directories(d);
    return UnpackFolder(bad, d.string(), err);
  };
  CHECK(!hostile("../escape"));
  CHECK(!hostile("/tmp/escape"));
  CHECK(!hostile("a/../../escape"));
  CHECK(!hostile("c:evil"));
  CHECK(!hostile("a\\..\\evil"));
  CHECK(hostile("fine/name.txt"));
  CHECK(!fs::exists(fs::path(work) / "escape"));

  WipeFolder(dst.string());
  CHECK(!fs::exists(dst));
}

static void test_webauthn()
{
  CHECK(RpIdMatches("accounts.google.com", "google.com"));
  CHECK(RpIdMatches("accounts.google.com", "accounts.google.com"));
  CHECK(RpIdMatches("Accounts.Google.com", "google.com"));
  CHECK(!RpIdMatches("accounts.google.com", "com"));
  CHECK(!RpIdMatches("accounts.google.com", "ogle.com"));
  CHECK(!RpIdMatches("google.com", "accounts.google.com"));
  CHECK(!RpIdMatches("evilgoogle.com", "google.com"));
  CHECK(!RpIdMatches("accounts.google.com", ""));
  CHECK(!RpIdMatches("accounts.google.com", "google.com."));
  CHECK(!RpIdMatches("accounts.google.com", "goo gle.com"));
  CHECK(AppIdAllowed("google.com", "https://www.gstatic.com/securitykey/origins.json"));
  CHECK(!AppIdAllowed("bank.com", "https://www.gstatic.com/securitykey/origins.json"));
  CHECK(AppIdAllowed("bank.com", "https://bank.com/u2f/app.json"));
  CHECK(AppIdAllowed("login.bank.com", "https://bank.com/app.json"));
  CHECK(!AppIdAllowed("bank.com", "http://bank.com/app.json"));
  CHECK(!AppIdAllowed("bank.com", "https://bank.com.evil.net/app.json"));
  CHECK(!AppIdAllowed("bank.com", "https://user@bank.com/app.json"));

  std::string raw("\x00\x01\xfe\xff\x10", 5), back;
  CHECK(Base64Url(raw) == "AAH-_xA");
  CHECK(FromBase64Url("AAH-_xA", back) && back == raw);
  CHECK(Base64Url("") == "" && FromBase64Url("", back) && back.empty());
  CHECK(Base64Url("abc") == "YWJj" && Base64Url("ab") == "YWI");
  CHECK(!FromBase64Url("AAH+/xA", back));
  CHECK(!FromBase64Url("A", back));
  CHECK(JsonString("a\"b\\c\n") == "\"a\\\"b\\\\c\\u000a\"");
  CHECK(ClientDataJson("webauthn.get", "Y2g", "https://a.com") ==
	"{\"type\":\"webauthn.get\",\"challenge\":\"Y2g\",\"origin\":\"https://a.com\","
	"\"crossOrigin\":false}");

  // Authenticator data with an attested credential: AAGUID zeroed
  std::string auth(32, 'h');
  auth += (char)0x45;
  auth += std::string("\0\0\0\1", 4);
  auth += std::string(16, 'G');
  auth += std::string("\0\2", 2) + "ID" + "KEY";
  std::string att = NoneAttestationObject(auth);
  CHECK(!att.empty() && (unsigned char)att[0] == 0xa3);
  CHECK(att.find("none") != std::string::npos && att.find("GGGG") == std::string::npos);
  std::string expect = auth;
  std::fill(expect.begin() + 37, expect.begin() + 53, '\0');
  CHECK(att.size() > expect.size() &&
	att.compare(att.size() - expect.size(), expect.size(), expect) == 0);
  CHECK(NoneAttestationObject(std::string(36, 'x')).empty());
  std::string short_at(32, 'h');
  short_at += (char)0x41;
  short_at += std::string(4, '\0');
  CHECK(NoneAttestationObject(short_at).empty());

  SiteProfile p = NewSiteProfile("fido", "Fido", "https://example.com/");
  CHECK(!p.allow_security_key && p.auto_fill);
}

// 12/04/2026: the Recent menu's list
static void test_recent(const std::string &work)
{
  std::string err;
  SiteProfile p = NewSiteProfile("claude", "Claude", "https://claude.ai/code");
  p.allowed_hosts.push_back("github.com");
  CHECK(RecentPageUrl(p, "https://claude.ai/code/session_1").empty()); // Off
  p.recent_pages = 3;
  p.recent_paths = { "/code/session_", "/chat/" };
  CHECK(ValidateProfile(p, err));
  CHECK(RecentPageUrl(p, "https://claude.ai/code/session_1") == "https://claude.ai/code/session_1");
  CHECK(RecentPageUrl(p, "https://CLAUDE.ai:443/chat/abc?x=token#f") == "https://claude.ai/chat/abc");
  CHECK(RecentPageUrl(p, "https://claude.ai/code").empty());
  CHECK(RecentPageUrl(p, "https://claude.ai/settings").empty());
  CHECK(RecentPageUrl(p, "https://github.com/chat/x").size() > 0);
  CHECK(RecentPageUrl(p, "https://evil.example/chat/x").empty());
  CHECK(RecentPageUrl(p, "http://claude.ai/chat/x").empty());
  CHECK(RecentPageUrl(p, "https://claude.ai?/chat/x").empty());
  {
    SiteProfile all = p;
    all.recent_paths.clear();
    CHECK(RecentPageUrl(all, "https://claude.ai") == "https://claude.ai/");
    CHECK(RecentPageUrl(all, "https://claude.ai/new?q=1") == "https://claude.ai/new");
  }
  // Path rules
  CHECK(ValidRecentPath("/code/session_"));
  CHECK(!ValidRecentPath("code/"));
  CHECK(!ValidRecentPath("/a b"));
  CHECK(!ValidRecentPath("/a?b"));
  CHECK(!ValidRecentPath("/" + std::string(128, 'a')));
  SiteProfile b = p;
  b.recent_paths = { "/a|b" }; CHECK(!ValidateProfile(b, err));
  b = p; b.recent_pages = kMaxRecentPages + 1; CHECK(!ValidateProfile(b, err));
  b = p; b.recent_paths.assign(kMaxRecentPaths + 1, "/x"); CHECK(!ValidateProfile(b, err));

  // Newest first, once each, at most recent_pages
  std::vector<RecentPage> list;
  CHECK(AddRecentPage(p, list, "https://claude.ai/code/session_1", "One", 100));
  CHECK(AddRecentPage(p, list, "https://claude.ai/code/session_2", "Two\tlines\n", 200));
  CHECK(list.size() == 2 && list[0].title == "Two lines");
  CHECK(!AddRecentPage(p, list, "https://claude.ai/code/session_2", "", 300));
  CHECK(!AddRecentPage(p, list, "https://claude.ai/settings", "No", 300));
  CHECK(AddRecentPage(p, list, "https://claude.ai/code/session_1?x=1", "", 400));
  CHECK(list.size() == 2 && list[0].url == "https://claude.ai/code/session_1" &&
	list[0].title == "One" && list[0].time == 400);
  CHECK(AddRecentPage(p, list, "https://claude.ai/chat/3", std::string(200, 'x'), 500));
  CHECK(list[0].title.size() == 120);
  CHECK(AddRecentPage(p, list, "https://claude.ai/chat/4", "\xc3\xa9", 600));
  CHECK(list.size() == 3 && list[2].url == "https://claude.ai/code/session_1");
  {
    // A long title is not cut inside a UTF-8 character
    std::vector<RecentPage> l2;
    std::string t = std::string(119, 'a') + "\xc3\xa9";
    CHECK(AddRecentPage(p, l2, "https://claude.ai/chat/5", t, 1) && l2[0].title.size() == 119);
  }

  // Saved and read again; a changed file adds nothing from elsewhere
  std::string dir = (fs::path(work) / "recent").string();
  fs::create_directories(dir);
  std::string file = RecentFileName(dir);
  CHECK(SaveRecentPages(file, list, err));
  auto back = LoadRecentPages(p, file);
  CHECK(back.size() == 3 && back[0].url == list[0].url && back[0].title == list[0].title &&
	back[0].time == 600);
  {
    std::ofstream o(file, std::ios::app);
    o << "700\thttps://evil.example/chat/1\tEvil\n"
      << "x\thttps://claude.ai/chat/9\tBad time\n"
      << "800\thttps://claude.ai/chat/9?t=1\tQuery\n"
      << "no tabs\n";
  }
  p.recent_pages = 20;
  back = LoadRecentPages(p, file);
  CHECK(back.size() == 3);
  p.recent_pages = 2;
  CHECK(LoadRecentPages(p, file).size() == 2);
  p.recent_pages = 0;
  CHECK(LoadRecentPages(p, file).empty());
  CHECK(LoadRecentPages(p, file + ".missing").empty());
}

// 12/04/2026: default sites, and the Claude Code site that ships
static std::string exe_dir;  // The test program's folder (main)

static void test_default_sites(const std::string &tests_dir, const std::string &work)
{
  std::string err;
  std::string defaults = (fs::path(work) / "default-sites").string();
  std::string sites = (fs::path(work) / "user-sites").string();
  std::string seeded = (fs::path(work) / "default-sites-added.txt").string();
  fs::create_directories(defaults);
  SiteProfile a = NewSiteProfile("alpha", "Alpha", "https://alpha.example/");
  SiteProfile c = NewSiteProfile("charlie", "Charlie", "https://charlie.example/");
  CHECK(SaveSite(defaults, a, err) && SaveSite(defaults, c, err));
  {
    std::ofstream o(SiteFileName(defaults, "broken"));
    o << "name = Broken\nstart_url = http://x.com/\nallowed_hosts = x.com\n";
  }
  // The user's own "charlie" is kept
  SiteProfile mine = NewSiteProfile("charlie", "My Charlie", "https://charlie.example/");
  CHECK(SaveSite(sites, mine, err));
  std::vector<std::string> added, errors;
  CHECK(SeedDefaultSites(defaults, sites, seeded, added, errors));
  CHECK(added.size() == 1 && added[0] == "alpha" && errors.size() == 1);
  SiteProfile q;
  CHECK(LoadSite(SiteFileName(sites, "charlie"), q, err) && q.name == "My Charlie");
  CHECK(LoadSite(SiteFileName(sites, "alpha"), q, err) && q.name == "Alpha");
  // Removed by the user: not added again
  CHECK(DeleteSite(sites, "alpha", err));
  added.clear(); errors.clear();
  CHECK(SeedDefaultSites(defaults, sites, seeded, added, errors));
  CHECK(added.empty() && !fs::exists(SiteFileName(sites, "alpha")));
  // A new default site in a later release is added
  SiteProfile d = NewSiteProfile("delta", "Delta", "https://delta.example/");
  CHECK(SaveSite(defaults, d, err));
  added.clear(); errors.clear();
  CHECK(SeedDefaultSites(defaults, sites, seeded, added, errors));
  CHECK(added.size() == 1 && added[0] == "delta");
  // 12/06/2026: a changed default replaces an unchanged copy only
  {
    std::vector<std::string> upd;
    SiteProfile d2 = d;
    d2.frame_hosts = { "frames.delta.example" };
    CHECK(SaveSite(defaults, d2, err));
    a.name = "Alpha 2";
    CHECK(SaveSite(defaults, a, err)); // alpha was removed by the user
    added.clear(); errors.clear();
    CHECK(SeedDefaultSites(defaults, sites, seeded, added, errors, &upd));
    CHECK(added.empty() && upd.size() == 1 && upd[0] == "delta");
    CHECK(!fs::exists(SiteFileName(sites, "alpha")));
    CHECK(LoadSite(SiteFileName(sites, "delta"), q, err) && q.frame_hosts == d2.frame_hosts);
    // Nothing new: nothing written
    upd.clear();
    CHECK(SeedDefaultSites(defaults, sites, seeded, added, errors, &upd) && upd.empty());
    // The user changes delta; a newer default leaves it alone
    q.idle_minutes = 3;
    CHECK(SaveSite(sites, q, err));
    d2.frame_hosts = { "other.delta.example" };
    CHECK(SaveSite(defaults, d2, err));
    CHECK(SeedDefaultSites(defaults, sites, seeded, added, errors, &upd) && upd.empty());
    CHECK(LoadSite(SiteFileName(sites, "delta"), q, err) && q.idle_minutes == 3 &&
	  q.frame_hosts == std::vector<std::string>{ "frames.delta.example" });
    // An entry from 1.5.0 (id only) is never updated
    {
      std::ofstream o(seeded, std::ios::trunc);
      o << "alpha\ncharlie\ndelta\n";
    }
    SiteProfile e2 = NewSiteProfile("delta", "Delta", "https://delta.example/");
    CHECK(SaveSite(sites, e2, err));
    CHECK(SeedDefaultSites(defaults, sites, seeded, added, errors, &upd) && upd.empty());
    CHECK(LoadSite(SiteFileName(sites, "delta"), q, err) && q.frame_hosts.empty());
  }
  // No default folder: nothing to do
  added.clear(); errors.clear();
  CHECK(SeedDefaultSites(defaults + "-none", sites, seeded, added, errors) && added.empty());

  // The shipped Claude Code site
  // The source tree's copy, else the one the build and the install put
  // next to the programs (default-sites), so the test runs from either
  std::string shipped = (fs::path(tests_dir) / ".." / "config" / "default-sites" /
			 "claude-code.site").string();
  if(!fs::exists(shipped) && !exe_dir.empty()) {
    shipped = (fs::path(exe_dir) / "default-sites" / "claude-code.site").string();
  }
  SiteProfile cc;
  CHECK(LoadSite(shipped, cc, err));
  CHECK(cc.id == "claude-code" && cc.start_url == "https://claude.ai/code");
  CHECK(cc.storage == StorageMode::KeepAll && cc.allow_popups && !cc.allow_js_clipboard);
  CHECK(cc.spell_check);
  CHECK(!cc.clear_clipboard_on_close && cc.block_screen_capture && cc.tls_precheck);
  CHECK(!cc.allow_webrtc && !cc.allow_media_devices && !cc.allow_geolocation);
  CHECK(cc.cert_pins.empty() && cc.links.size() == 5 && cc.recent_pages == 20);
  CHECK(CheckNavigation(cc, "https://claude.ai/code/session_01abc", true).allowed);
  CHECK(CheckNavigation(cc, "https://claude.ai/login?returnTo=%2Fcode", true).allowed);
  CHECK(CheckNavigation(cc, "https://accounts.google.com/o/oauth2/v2/auth?x=1", true).allowed);
  CHECK(CheckNavigation(cc, "https://github.com/login/oauth/authorize?client_id=x", true).allowed);
  CHECK(CheckNavigation(cc, "https://github.com/apps/claude/installations/new", true).allowed);
  CHECK(CheckNavigation(cc, "https://code.claude.com/docs/en/remote-control", true).allowed);
  CHECK(CheckNavigation(cc, "https://challenges.cloudflare.com/cdn-cgi/x", false).allowed);
  CHECK(!CheckNavigation(cc, "https://challenges.cloudflare.com/cdn-cgi/x", true).allowed);
  CHECK(CheckNavigation(cc, "https://newassets.hcaptcha.com/captcha/v1/x/static/hcaptcha.html", false).allowed);
  CHECK(!CheckNavigation(cc, "https://newassets.hcaptcha.com/x", true).allowed);
  CHECK(CheckNavigation(cc, "https://accounts.youtube.com/accounts/CheckConnection", false).allowed);
  CHECK(!CheckNavigation(cc, "https://www.youtube.com/", false).allowed);
  CHECK(CheckNavigation(cc, "https://www.claudeusercontent.com/", false).allowed);
  CHECK(CheckNavigation(cc, "https://0a1b2c.claudeusercontent.com/x", false).allowed);
  CHECK(!CheckNavigation(cc, "https://www.claudeusercontent.com/", true).allowed);
  CHECK(CheckNavigation(cc, "https://c3d80a.claudemcpcontent.com/", false).allowed);
  CHECK(!CheckNavigation(cc, "https://c3d80a.claudemcpcontent.com/", true).allowed);
  CHECK(!CheckNavigation(cc, "https://claude.ai.evil.example/", true).allowed);
  CHECK(!CheckNavigation(cc, "https://gist.github.com/", true).allowed);
  CHECK(!CheckNavigation(cc, "https://www.google.com/", true).allowed);
  CHECK(!CheckNavigation(cc, "http://claude.ai/code", true).allowed);
  CHECK(RecentPageUrl(cc, "https://claude.ai/code/session_01abc") ==
	"https://claude.ai/code/session_01abc");
  CHECK(RecentPageUrl(cc, "https://github.com/pulls").empty());
}

int main(int argc, char **argv)
{
  std::string tests_dir = argc > 1 ? argv[1] : ".";
  {
    std::error_code ec;
#if defined(_WIN32)
    fs::path self = fs::absolute(argv[0], ec);
#else
    fs::path self = fs::read_symlink("/proc/self/exe", ec);
    if(ec) self = fs::absolute(argv[0], ec);
#endif
    if(!ec) exe_dir = self.parent_path().string();
  }
  std::string work = (fs::path(tests_dir) / "sbpolicy-test-work").string();
  fs::remove_all(work);
  fs::create_directories(work);

  test_sha256();
  test_env();
  test_hosts();
  test_navigation();
  test_profiles(work);
  test_vault_records();
  test_fingerprints();
  test_cve_parsers();
  test_versions_and_baseline(work);
  test_settings(work);
  test_pack(work);
  test_webauthn();
  test_recent(work);
  test_default_sites(tests_dir, work);

  fs::remove_all(work);
  printf("sbpolicy %s: %d checks, %d failed\n", Version(), checks, failures);
  return failures ? 1 : 0;
}
