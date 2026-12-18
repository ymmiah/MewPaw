// Standalone: g++ -std=c++17 -o /tmp/search_test search_test.cc
#include "../search.h"
#include "../privacy.h"
#include <cassert>
#include <cstdio>
using namespace mewpaw;
int main() {
  int n = 0;
  auto check = [&](bool ok) { assert(ok); n++; };

  // Engines: full picker, honest labels, desktop default duckduckgo.
  check(SearchEngines().size() == 9);
  SearchSettings def;
  check(def.engine == "duckduckgo");
  check(def.private_engine == "mojeek");  // separate private default
  check(!def.suggestions);                // opt-in, OFF by default
  check(def.myweb_first);
  for (auto& e : SearchEngines()) {
    check(!e.id.empty() && !e.name.empty());
    check(!e.index_source.empty() && !e.who_sees.empty());
    check(e.method == "GET" || e.method == "POST");
    if (e.id != "myweb" && e.id != "custom" && e.method == "GET")
      check(e.url_template.find("%s") != std::string::npos);
  }
  auto* ddg = FindSearchEngine("duckduckgo");
  check(ddg->method == "POST" && ddg->post_field == "q");
  check(ddg->url_template == "https://html.duckduckgo.com/html/");
  check(ddg->suggest_url ==
        "https://duckduckgo.com/ac/?q=%s&type=list");
  check(ddg->index_source.find("syndicated") != std::string::npos);
  check(FindSearchEngine("mojeek")->index_source == "own index");
  check(FindSearchEngine("brave")->index_source == "own index");
  check(FindSearchEngine("startpage")->index_source.find("proxied") !=
        std::string::npos);
  check(FindSearchEngine("ecosia")->index_source.find("ads") !=
        std::string::npos);
  check(FindSearchEngine("myweb")->url_template.empty());
  check(FindSearchEngine("nope") == nullptr);

  // Templates + encoding.
  check(FillTemplate("https://www.mojeek.com/search?q=%s", "a b&c?d") ==
        "https://www.mojeek.com/search?q=a%20b%26c%3Fd");
  check(SearchEncode("café") == "caf%C3%A9");
  check(SearchFormEncode("a b+c") == "a+b%2Bc");

  // POST body + labelled GET fallback + no-referrer.
  auto in1 = ClassifyInput("private search engines");
  check(in1.kind == InputKind::Search);
  auto r1 = BuildSearchRequest(def, in1, false);
  check(r1.method == "POST");
  check(r1.url == "https://html.duckduckgo.com/html/");
  check(r1.body == "q=private+search+engines");
  check(r1.content_type == "application/x-www-form-urlencoded");
  check(r1.referrer_policy == "no-referrer");
  check(r1.fallback_url ==
        "https://duckduckgo.com/?q=private%20search%20engines");
  check(!r1.is_local && r1.warning.empty());

  // Private separation: private tab uses mojeek GET by default,
  // normal tab still duckduckgo; changing one does not move other.
  auto rp = BuildSearchRequest(def, in1, true);
  check(rp.engine_id == "mojeek" && rp.method == "GET");
  check(rp.url ==
        "https://www.mojeek.com/search?q=private%20search%20engines");
  SearchSettings s2 = def;
  s2.engine = "brave";
  check(BuildSearchRequest(s2, in1, true).engine_id == "mojeek");
  s2.private_engine = "myweb";
  auto rmy = BuildSearchRequest(s2, in1, true);
  check(rmy.is_local && rmy.url.empty() && rmy.body.empty());
  check(BuildSearchRequest(s2, in1, false).engine_id == "brave");

  // Bangs: engine, site, unknown stays a query, lone bang is a query.
  auto b1 = ClassifyInput("!mojeek cats and dogs");
  check(b1.kind == InputKind::Search && b1.engine_id == "mojeek" &&
        b1.query == "cats and dogs");
  check(BuildSearchRequest(def, b1, true).engine_id == "mojeek");
  check(ClassifyInput("!ddg x").engine_id == "duckduckgo");
  check(ClassifyInput("!sp x").engine_id == "startpage");
  check(ClassifyInput("!marg x").engine_id == "marginalia");
  check(ClassifyInput("!my x").engine_id == "myweb");
  check(ClassifyInput("!brave x").engine_id == "brave");
  check(ClassifyInput("!qwant x").engine_id == "qwant");
  check(ClassifyInput("!ecosia x").engine_id == "ecosia");
  auto bw = ClassifyInput("!w Ada Lovelace");
  check(bw.site_name == "Wikipedia" && bw.query == "Ada Lovelace");
  check(BuildSearchRequest(def, bw, false).url ==
        "https://en.wikipedia.org/w/index.php?search=Ada%20Lovelace");
  auto bg = ClassifyInput("!gh mewpaw browser");
  check(bg.site_name == "GitHub");
  check(BuildSearchRequest(def, bg, false).url ==
        "https://github.com/search?q=mewpaw%20browser");
  auto bu = ClassifyInput("!unknownthing cats");
  check(bu.kind == InputKind::Search && bu.engine_id.empty() &&
        bu.query == "!unknownthing cats");
  check(ClassifyInput("!ddg").query == "!ddg");
  check(ClassifyInput("!g cats").query == "!g cats");  // no !g bang

  // Classification: URL vs search.
  auto nav = [&](const char* s) {
    return ClassifyInput(s).kind == InputKind::Navigate;
  };
  auto srch = [&](const char* s) {
    return ClassifyInput(s).kind == InputKind::Search;
  };
  check(ClassifyInput("").kind == InputKind::Empty);
  check(ClassifyInput("   ").kind == InputKind::Empty);
  check(nav("example.com"));
  check(ClassifyInput("example.com").url == "https://example.com");
  check(ClassifyInput("sub.example.co.uk/path?q=1").url ==
        "https://sub.example.co.uk/path?q=1");
  check(nav("https://example.com/a b") == false);  // space: search
  check(ClassifyInput("http://example.com/x").url ==
        "http://example.com/x");  // scheme preserved
  check(ClassifyInput("localhost").url == "http://localhost");
  check(ClassifyInput("localhost:8080/app").url ==
        "http://localhost:8080/app");
  check(ClassifyInput("127.0.0.1:3000").url == "http://127.0.0.1:3000");
  check(ClassifyInput("192.168.1.5/admin").url ==
        "http://192.168.1.5/admin");
  check(ClassifyInput("[::1]:8080").url == "http://[::1]:8080");
  check(nav("8.8.8.8"));
  check(srch("hello"));
  check(srch("hello world"));
  check(srch("example"));            // no dot
  check(srch("example.c"));          // one-letter ending
  check(srch("what is example.com"));  // spaces win
  check(srch("user@example.com"));   // not a bare host
  check(srch("exam ple.com"));
  check(srch("-bad-.com"));
  check(srch("under_score.com"));
  // Dangerous schemes typed in the bar become searches, never run.
  check(srch("javascript:alert(1)"));
  check(srch("JavaScript:alert(document.cookie)"));
  check(srch("data:text/html,<script>alert(1)</script>"));
  check(srch("file:///etc/passwd"));
  check(srch("vbscript:msgbox"));
  check(srch("ftp://example.com/file"));
  check(ClassifyInput("about:blank").url == "about:blank");
  // Placeholder is gone from the URL-only helper.
  check(SearchUrlForInput("hello world") ==
        "https://duckduckgo.com/?q=hello%20world");
  check(SearchUrlForInput("example.com") == "https://example.com");
  check(SearchUrlForInput("javascript:alert(1)").find(
            "search.example") == std::string::npos);

  // Custom validation.
  std::string why;
  check(ValidateCustomTemplate("https://search.example.org/?q=%s", &why));
  check(ValidateCustomTemplate("http://localhost:8888/search?q=%s"));
  check(ValidateCustomTemplate("http://127.0.0.1:8888/?q=%s"));
  check(!ValidateCustomTemplate("http://search.example.org/?q=%s"));
  check(!ValidateCustomTemplate("https://search.example.org/"));  // no %s
  check(!ValidateCustomTemplate("javascript:alert(%s)"));
  check(!ValidateCustomTemplate("https://user:pw@x.example.org/?q=%s"));
  check(!ValidateCustomTemplate("https://x.example.org/?q=%s extra"));
  check(!ValidateCustomTemplate(""));
  check(!ValidateCustomTemplate("https://nodot/?q=%s"));
  // Invalid custom falls back with a warning, never silently.
  SearchSettings sc = def;
  sc.engine = "custom";
  sc.custom_name = "Mine";
  sc.custom_template = "http://evil.example.org/?q=%s";
  auto rc = BuildSearchRequest(sc, in1, false);
  check(rc.engine_id == "duckduckgo" && !rc.warning.empty());
  sc.custom_template = "https://search.example.org/find?q=%s";
  rc = BuildSearchRequest(sc, in1, false);
  check(rc.engine_id == "custom" && rc.engine_name == "Mine");
  check(rc.url ==
        "https://search.example.org/find?q=private%20search%20engines");

  // Settings roundtrip + sanitising + unknown ids ignored.
  SearchSettings ss;
  ss.engine = "qwant";
  ss.private_engine = "marginalia";
  ss.suggestions = true;
  ss.myweb_first = false;
  ss.custom_name = "My\nEngine";
  ss.custom_template = "https://s.example.org/?q=%s";
  std::string text = "theme=midnight\n" + ss.Serialise();
  check(text.find("search_engine=qwant") != std::string::npos);
  check(text.find("search_private_engine=marginalia") !=
        std::string::npos);
  check(text.find("My\nEngine") == std::string::npos);  // sanitised
  SearchSettings back;
  back.Parse(text);
  check(back.engine == "qwant" && back.private_engine == "marginalia");
  check(back.suggestions && !back.myweb_first);
  check(back.custom_name == "My Engine");
  check(back.custom_template == "https://s.example.org/?q=%s");
  SearchSettings bad;
  bad.Parse("search_engine=tracking-giant\nsearch_suggestions=yes\n");
  check(bad.engine == "duckduckgo" && !bad.suggestions);
  check(!bad.ParseLine("theme=cloud"));

  // Suggestions gate: off by default, opt-in only, NEVER private,
  // only engines that offer an endpoint, only for searches.
  check(!ShouldFetchSuggestions(def, in1, false));
  SearchSettings so = def;
  so.suggestions = true;
  check(ShouldFetchSuggestions(so, in1, false));
  check(!ShouldFetchSuggestions(so, in1, true));  // private: never
  check(SuggestUrlFor(so, in1) ==
        "https://duckduckgo.com/ac/?q=private%20search%20engines"
        "&type=list");
  SearchSettings sm = so;
  sm.engine = "mojeek";  // no suggest endpoint offered
  check(!ShouldFetchSuggestions(sm, in1, false));
  check(!ShouldFetchSuggestions(
      so, ClassifyInput("example.com"), false));
  check(!ShouldFetchSuggestions(so, ClassifyInput("!w cats"), false));
  check(ShouldFetchSuggestions(so, ClassifyInput("!ddg cats"), false));
  check(!ShouldFetchSuggestions(so, ClassifyInput("!ddg cats"), true));

  // Suggestion parsing (both wire shapes, escapes, junk).
  auto p1 = ParseSuggestions("[\"cat\", [\"cats\", \"cat food\"]]");
  check(p1.size() == 2 && p1[0] == "cats" && p1[1] == "cat food");
  auto p2 = ParseSuggestions(
      "[{\"phrase\":\"cats\"},{\"phrase\":\"caf\\u00e9\"}]");
  check(p2.size() == 2 && p2[1] == "café");
  check(ParseSuggestions("not json").empty());
  check(ParseSuggestions("[]").empty());
  check(ParseSuggestions("[\"x\", []]").empty());

  // Search-result clicks: tracking parameters stripped and the
  // referrer trimmed cross-site (privacy.h, applied on every
  // main-frame navigation in main.cc).
  check(StripTrackingParams(
            "https://shop.example/item?utm_source=search&gclid=abc"
            "&id=7") == "https://shop.example/item?id=7");
  check(TrimReferrer("https://html.duckduckgo.com/html/",
                     "https://shop.example/item") ==
        "https://html.duckduckgo.com/");
  check(TrimReferrer("https://www.mojeek.com/search?q=secret+query",
                     "https://shop.example/") ==
        "https://www.mojeek.com/");  // query never leaks cross-site
  check(CleanNavigationUrl("http://shop.example/?utm_medium=x") ==
        "https://shop.example/");

  printf("search: %d/%d passed\n", n, n);
  return 0;
}
