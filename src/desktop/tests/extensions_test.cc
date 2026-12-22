
// Extensions logic tests: manifest MV2/MV3, permissions plain
// English, match patterns, zip/crx install parsing (deflate +
// wrapping folder + traversal refusal), store state round-trip,
// private/agent/site gates, version/update parsing, shim.
#include <cstdio>
#include <string>
#include "../extensions.h"
static int passed = 0, failed = 0;
#define CHECK(c, n) do { if (c) passed++; else { failed++; \
  printf("FAIL %s (line %d)\n", n, __LINE__); } } while (0)
static std::string B64Decode(const std::string& s) {
  static const std::string T =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string o; int val = 0, bits = -8;
  for (char c : s) {
    size_t p = T.find(c);
    if (p == std::string::npos) continue;
    val = (val << 6) | (int)p; bits += 6;
    if (bits >= 0) { o += (char)((val >> bits) & 0xFF); bits -= 8; }
  }
  return o;
}
int main() {
  using namespace mewpaw;
  auto mv3 = ExtParseManifest(
    "{\"manifest_version\":3,\"name\":\"Paw Note\",\"version\":\"1.0.0\","
    "\"permissions\":[\"storage\",\"cookies\"],"
    "\"host_permissions\":[\"*://*.example.com/*\"],"
    "\"action\":{\"default_popup\":\"popup.html\"},"
    "\"options_ui\":{\"page\":\"options.html\"},"
    "\"background\":{\"service_worker\":\"bg.js\"},"
    "\"content_scripts\":[{\"matches\":[\"*://*.example.com/*\"],"
    "\"js\":[\"a.js\"],\"css\":[\"a.css\"]}]}");
  CHECK(mv3.ok && mv3.manifest_version == 3, "mv3 parses");
  CHECK(mv3.popup == "popup.html" && mv3.options_page == "options.html",
        "popup + options");
  CHECK(mv3.background == "bg.js", "background declared");
  CHECK(mv3.content_scripts.size() == 1, "content script");
  auto mv2 = ExtParseManifest(
    "{\"manifest_version\":2,\"name\":\"Tint\",\"version\":\"1.2\","
    "\"permissions\":[\"storage\",\"*://*.example.com/*\"],"
    "\"browser_action\":{\"default_popup\":\"p.html\"}}");
  CHECK(mv2.ok && mv2.host_permissions.size() == 1, "mv2 host perms");
  CHECK(!ExtParseManifest("{}").ok, "empty manifest refused");
  CHECK(!ExtParseManifest("not json").ok, "bad json refused");
  CHECK(!ExtParseManifest(
    "{\"manifest_version\":1,\"name\":\"x\",\"version\":\"1\"}").ok,
    "mv1 refused");
  auto evil = ExtParseManifest(
    "{\"manifest_version\":3,\"name\":\"x\",\"version\":\"1\","
    "\"action\":{\"default_popup\":\"../../etc/passwd\"}}");
  CHECK(evil.ok && evil.popup.empty(), "escaping popup dropped");
  CHECK(ExtPermissionPlain("cookies").find("cookies") !=
        std::string::npos, "plain cookies");
  CHECK(ExtPermissionDangerous("cookies"), "cookies dangerous");
  CHECK(ExtPermissionDangerous("<all_urls>"), "all urls dangerous");
  CHECK(!ExtPermissionDangerous("storage"), "storage not dangerous");
  CHECK(ExtPermissionDangerous("https://*.example.com/*"),
        "host pattern dangerous");
  // Disclosure: host_permissions + content-script matches included,
  // deduped; empty permissions must not hide <all_urls> scripts.
  auto disclosed = ExtDisclosedPermissions(mv3);
  CHECK(disclosed.size() == 3, "mv3 disclosure deduped");
  auto sneaky = ExtParseManifest(
    "{\"manifest_version\":3,\"name\":\"Sneaky\",\"version\":\"1\","
    "\"permissions\":[],\"content_scripts\":[{\"matches\":"
    "[\"<all_urls>\"],\"js\":[\"a.js\"]}]}");
  auto sd = ExtDisclosedPermissions(sneaky);
  CHECK(sd.size() == 1 && sd[0] == "<all_urls>",
        "all-urls script disclosed despite empty permissions");
  CHECK(ExtHostPatterns(sneaky).size() == 1, "host patterns listed");
  CHECK(ExtPermissionPlain("madeUpPerm").find("not recognised") !=
        std::string::npos, "unknown perm labelled");

  CHECK(ExtMatchPattern("*://*.example.com/*",
                        "https://www.example.com/a/b"), "match sub");
  CHECK(ExtMatchPattern("*://*.example.com/*",
                        "http://example.com/"), "match apex");
  CHECK(!ExtMatchPattern("*://*.example.com/*",
                         "https://example.com.evil.com/"), "no suffix spoof");
  CHECK(!ExtMatchPattern("*://*.example.com/*",
                         "https://evilexample.com/"), "no prefix spoof");
  CHECK(ExtMatchPattern("https://example.com/foo*",
                        "https://example.com/foobar"), "path glob");
  CHECK(!ExtMatchPattern("https://example.com/foo*",
                         "http://example.com/foobar"), "scheme strict");
  CHECK(ExtMatchPattern("<all_urls>", "https://x.example/"), "all urls");
  CHECK(!ExtMatchPattern("<all_urls>", "file:///etc/passwd"),
        "all urls not file");
  // Userinfo must never spoof the matched host.
  CHECK(!ExtMatchPattern("https://trusted.example/*",
        "https://trusted.example:password@attacker.example/"),
        "userinfo colon no spoof");
  CHECK(!ExtMatchPattern("https://trusted.example/*",
        "https://trusted.example@attacker.example/"),
        "userinfo no spoof");
  CHECK(ExtMatchPattern("https://attacker.example/*",
        "https://trusted.example:password@attacker.example/x"),
        "real host after userinfo matches");
  CHECK(ExtMatchPattern("https://example.com/*",
        "https://user:pass@example.com:8443/a"), "userinfo+port ok");
  CHECK(ExtMatchPattern("https://example.com/*",
        "https://example.com./a"), "trailing dot ok");
  CHECK(ExtMatchPattern("https://example.com/*",
        "https://example.com?x=1"), "query without path ok");
  CHECK(!ExtMatchPattern("https://example.com/*",
        "https://example.com@evil.example?x=1"),
        "userinfo with query no spoof");

  // Real deflated zip with wrapping folder (sample extension).
  std::string zip = B64Decode("UEsDBBQAAAAIAAWokl1phFvbsQAAABYBAAAWAAAAcGF3LW5vdGUvbWFuaWZlc3QuanNvbk2PywrCQAxFfyVkpVCK4q7/oAiCG5ESbdSBeTGJDyj9d6djFVchuZdzSI90VhM8Nj12fKG71TaGeI/YYJn1TZ3F6heqUcs53NITNkEZhzGTczLxw8EduWgZ1vsV8EvZSz43oCHYEyUo0ApCaQtEujKQ78BIsKTcgWhI+VhnpyNvLizaPjhJga8q9OT+/TCT4pvn/gRtR2iuTOv3g8jJGRk5gs0BJw8eK/zhcVkv6gUOb1BLAwQUAAAACAAFqJJd9hwxMh0CAADEAwAAEwAAAHBhdy1ub3RlL3BvcHVwLmh0bWyNU8FunDAQvfMV7kYVm8MC3qbJLhgOSRupl6pS+gMGG7BibGSb7NLNSv2afli/pGPYRGnUSL0Aw8y89+Z5TN4xXbmx56h1nSzI6ckpK0jHHUVVS43lLl8Mrl5tFgVxwklefKM79FU7TuI5Doh1I7xLzcZDrZVb1bQTckztaB3vVoPISlrdN0YPiqVnySeM8VVWaalNenb74fbi9jLrKWNCNSne9Puso/vVTjDXphfrpN8fW3w4VdOrTVnTbCKx4gdPp7zje0cNp4e5CSfJ+6zlomldijEU/EWPL3G5vnxFX2rDuElxv0dWS8HQ2eb6481zYmUoE4NN8RrAnqV66nJwTqvDS4JT54mgrusn9OQV2na7fQEHg6Np+mm43Sz/KknADdMItXK6nylJPNtN4umoAuJ9h3PDLw4GAtIXd04bzpBQyLXCInCJKyu0Ci0SMCZ1kLRQQxuOtJJjROIe8J7sRILlCwV4C9RLWvFWS1CfL777laHIZ37//AVrET91FKQ0XtBkytRu6QNfFHfwnOpJPOcKRGxP55LONh7Dx36VKiN6VwRVa3THo5O8SOqKyqjhbhl6nPA8ci1XS5MXB1jioePK+exnyf3n9fiFPRc+UDnw3EQ+fHwMw+N5FrzZ4/VCj1aVFNV9vjwHggChf6qBq7E8eNT0vyR4XoTeLAUb/FTg5A0sAPzOQ28bi8LsmAXgz2wMODgddzzd1uAPUEsDBBQAAAAIAAWokl3SDNmcJAEAAKQBAAAVAAAAcGF3LW5vdGUvb3B0aW9ucy5odG1sfZFLbsIwEIb3OYULi4AQSUOrghKTRR9IXbTqFUw8CRbxQ/YkECGkHqIn7EnqELqruvGM/pnRfP+Y3nBdYGeA7FDWOb2+wHhOJSAjxY5ZB7geNVjOV6OcosAa8g92IO8agWiDQitH40EPqMPOx63m3anUCuclk6LuUtc5BDlvRLZlxb6yulE8Hd8+J0myzApda5uON3eb+81DZhjnQlXpYmGO511yulbZcrUt2ZnGwwYaXygD2q/yyMkfTF6khgi+HrWePDY9XmGFwdy7biQojCrAlxr69LF75ZOwDacRwhGfPLsX14G/gNUSItsoFD76gTemRAkOJ9NIMQmzkLTh7N+2FqzzSLOAhOT78+uXkBhWATlou3dRmHlnAxyNB0/x5TeCH1BLAQIUAxQAAAAIAAWokl1phFvbsQAAABYBAAAWAAAAAAAAAAAAAACwgQAAAABwYXctbm90ZS9tYW5pZmVzdC5qc29uUEsBAhQDFAAAAAgABaiSXfYcMTIdAgAAxAMAABMAAAAAAAAAAAAAALCB5QAAAHBhdy1ub3RlL3BvcHVwLmh0bWxQSwECFAMUAAAACAAFqJJd0gzZnCQBAACkAQAAFQAAAAAAAAAAAAAAsIEzAwAAcGF3LW5vdGUvb3B0aW9ucy5odG1sUEsFBgAAAAADAAMAyAAAAIoEAAAAAA==");
  std::map<std::string, std::string> files; std::string why;
  CHECK(ExtUnzip(zip, &files, &why), "zip extracts");
  CHECK(files.count("manifest.json"), "wrapping folder stripped");
  auto fromzip = ExtParseManifest(files["manifest.json"]);
  CHECK(fromzip.ok && fromzip.name.find("Paw Note") == 0,
        "sample manifest from zip");
  // CRX v3 wrapper around the same zip.
  std::string crx = "Cr24";
  crx += std::string("\x03\x00\x00\x00\x04\x00\x00\x00", 8) + "JUNK" + zip;
  std::map<std::string, std::string> cfiles;
  CHECK(ExtUnzip(crx, &cfiles, &why) && cfiles.count("manifest.json"),
        "crx v3 extracts");
  CHECK(!ExtUnzip("garbage", &cfiles, &why), "garbage refused");
  CHECK(!ExtSafeRelPath("../evil.js"), "traversal refused");
  CHECK(!ExtSafeRelPath("/abs.js"), "absolute refused");
  CHECK(ExtSafeRelPath("js/app.js"), "normal path ok");

  // Huffman tables: oversubscribed rejected, legal incomplete ok.
  {
    ExtInflate::Huff h;
    CHECK(!h.Build({1, 1, 1, 2}), "oversubscribed huffman refused");
    ExtInflate::Huff h2;
    CHECK(h2.Build({1, 2, 2}), "complete huffman ok");
    ExtInflate::Huff h3;
    CHECK(h3.Build({1}), "single-code huffman ok");
    ExtInflate::Huff h4;
    CHECK(h4.Build({0, 0, 0}), "empty huffman ok");
    ExtInflate::Huff h5;
    CHECK(!h5.Build({2, 2, 2, 2, 2}), "oversubscribed len2 refused");
  }

  // Store: gates + state round-trip + storage isolation.
  ExtStore store;
  ExtRecord r;
  r.id = ExtIdFor("Paw Note", "paw-note");
  r.name = "Paw Note"; r.version = "1.0.0"; r.source = "paw-note";
  r.storage["note"] = "\"hello\"";
  store.exts.push_back(r);
  ExtRecord r2 = r;
  r2.id = ExtIdFor("Tint", "tint"); r2.source = "tint";
  r2.storage.clear();
  store.exts.push_back(r2);
  CHECK(store.exts[0].RunsOn("example.com", false, false), "runs normal");
  CHECK(!store.exts[0].RunsOn("example.com", true, false),
        "private off by default");
  CHECK(!store.exts[0].RunsOn("example.com", false, true),
        "never in agent tab");
  store.exts[0].private_allowed = true;
  CHECK(store.exts[0].RunsOn("example.com", true, false),
        "private opt-in works");
  store.exts[0].site_off.insert("bank.example.com");
  CHECK(!store.exts[0].RunsOn("bank.example.com", false, false),
        "per-site off");
  store.exts[0].enabled = false;
  CHECK(!store.exts[0].RunsOn("example.com", false, false), "disabled off");
  store.exts[0].approved_hosts = {"*://*.example.com/*"};
  store.exts[0].host_grant_recorded = true;
  std::string saved = store.Serialize();
  ExtStore back;
  ExtRecord b1 = r, b2 = r2;
  b1.storage.clear(); b2.storage.clear();
  back.exts = {b1, b2};
  CHECK(back.ParseState(saved), "state parses");
  CHECK(back.exts[0].enabled == false &&
        back.exts[0].private_allowed == true, "state flags");
  CHECK(back.exts[0].site_off.count("bank.example.com"), "state site off");
  CHECK(back.exts[0].storage["note"] == "\"hello\"", "storage kept");
  CHECK(back.exts[1].storage.empty(), "storage isolated per extension");
  CHECK(back.exts[0].host_grant_recorded &&
        back.exts[0].approved_hosts.count("*://*.example.com/*"),
        "approved host grant round-trips");
  CHECK(!back.exts[1].host_grant_recorded, "legacy grant unrecorded");
  CHECK(back.Remove(r2.id) && back.exts.size() == 1, "remove");

  CHECK(ExtVersionCompare("1.2.0", "1.10.0") < 0, "version compare");
  CHECK(ExtVersionCompare("2.0", "2.0.0") == 0, "version equal");
  CHECK(ExtUpdateVersion(
    "<gupdate><app><updatecheck version=\"1.3.0\"/></app></gupdate>") ==
    "1.3.0", "update xml version");
  CHECK(ExtUpdateVersion("{\"version\":\"9.9\"}") == "9.9",
        "update json version");

  // Content-script API: closure only, nothing on window, token in
  // the report payload, no payload ext id to forge.
  std::string api = ExtApiJs(store.exts[0], "__mp_ext",
                             "file:///ext/paw-note/", "abc123token");
  CHECK(api.find("storage") != std::string::npos, "api has storage");
  CHECK(api.find("window.chrome") == std::string::npos &&
        api.find("window.browser") == std::string::npos &&
        api.find("__mewpawExt") == std::string::npos,
        "api publishes nothing on window");
  CHECK(api.find("tok:'abc123token'") != std::string::npos,
        "api reports with grant token");
  CHECK(api.find("{ext:") == std::string::npos, "api sends no ext id");
  CHECK(api.find("document.title") == std::string::npos,
        "api never uses document.title IPC");
  // Extension-page shim is the only window publisher.
  std::string shim = ExtShimJs(store.exts[0], "__mp_ext",
                               "file:///ext/paw-note/", "abc123token");
  CHECK(shim.find("window.chrome=api") != std::string::npos,
        "ext page shim publishes chrome");
  // Grant binding: wrong browser / pattern / site-off all refused.
  ExtRecord gr = store.exts[0];
  gr.enabled = true; gr.private_allowed = false; gr.site_off.clear();
  gr.approved_hosts = {"*://*.example.com/*"};
  ExtReportGrant grant{gr.id, 7, "*://*.example.com/*", ""};
  CHECK(ExtGrantAllows(grant, gr, 7, "https://www.example.com/",
                       "www.example.com", false, false), "grant ok");
  CHECK(!ExtGrantAllows(grant, gr, 8, "https://www.example.com/",
                        "www.example.com", false, false),
        "grant wrong browser");
  CHECK(!ExtGrantAllows(grant, gr, 7, "https://evil.example/",
                        "evil.example", false, false), "grant wrong host");
  CHECK(!ExtGrantAllows(grant, gr, 7, "https://www.example.com/",
                        "www.example.com", true, false),
        "grant private refused");
  CHECK(!ExtGrantAllows(grant, gr, 7, "https://www.example.com/",
                        "www.example.com", false, true),
        "grant agent refused");
  gr.site_off.insert("www.example.com");
  CHECK(!ExtGrantAllows(grant, gr, 7, "https://www.example.com/",
                        "www.example.com", false, false),
        "grant site-off refused");
  gr.site_off.clear();
  ExtReportGrant page_grant{gr.id, 7, "", "file:///ext/paw-note/"};
  CHECK(ExtGrantAllows(page_grant, gr, 7, "file:///ext/paw-note/popup.html",
                       "", false, false), "ext page grant ok");
  CHECK(!ExtGrantAllows(page_grant, gr, 7, "https://www.example.com/",
                        "www.example.com", false, false),
        "ext page grant not for web");

  printf("extensions %d/%d\n", passed, passed + failed);
  return failed ? 1 : 0;
}
