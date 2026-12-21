// PAW-12 developer core tests: real behaviour, no file-exists checks.
#include "../developer.h"
#include <cmath>
#include <cstdio>
#include <string>
using namespace mewpaw::dev;
static int fails = 0, checks = 0;
#define CHECK(cond) do { checks++; if (!(cond)) { fails++; \
  std::printf("FAIL %d: %s\n", __LINE__, #cond); } } while (0)
int main() {
  auto vps = Viewports();
  CHECK(vps.size() == 3);
  CHECK(ValidViewport(vps[0]) && ValidViewport(vps[2]));
  CHECK(!ValidViewport({"x", 10, 10, 1}));
  CHECK(std::fabs(SyncedScroll(0.5, 844) - 422) < 0.01);
  CHECK(SyncedScroll(2, 100) == 100);
  auto click = SyncedClick(195, 422, vps[0], vps[2]);
  CHECK(std::fabs(click.first - 720) < 1 && std::fabs(click.second - 450) < 1);

  Request r{"POST", "https://example.com/api?x=1", "{\"a\":1}",
            {{"Authorization", "Bearer sekret123"}, {"Content-Type", "application/json"}}, 201};
  CHECK(Replayable(r));
  CHECK(CopyCurl(r).find("sekret123") == std::string::npos);
  CHECK(CopyCurl(r).find("[redacted]") != std::string::npos);
  CHECK(CopyCurl(r, false).find("sekret123") != std::string::npos);
  CHECK(CopyFetch(r).find("fetch(") == 0);
  CHECK(CopyPython(r).find("requests.post") != std::string::npos);
  CHECK(ShellQuote("a'b") == "'a'\\''b'");

  CHECK(CommonPorts().size() >= 8);
  CHECK(PortUrl(5173) == "http://127.0.0.1:5173/");
  CHECK(PortUrl(70000).empty());
  CHECK(IsLocalUrl("http://localhost:3000/x"));
  CHECK(!IsLocalUrl("https://example.com/"));

  std::string pretty;
  CHECK(JsonValid("{\"a\":[1,2,{\"b\":true}],\"c\":null}", &pretty));
  CHECK(pretty.find("\n") != std::string::npos);
  CHECK(!JsonValid("{\"a\":}", nullptr));
  CHECK(!JsonValid("[1,2", nullptr));
  CHECK(YamlToJsonish("name: mewpaw\nport: 8080\n").find("\"name\"") != std::string::npos);

  // {"alg":"none"} . {"sub":"1","exp":100} . sig
  Jwt j = DecodeJwt("eyJhbGciOiJub25lIn0.eyJzdWIiOiIxIiwiZXhwIjoxMDB9.sig");
  CHECK(!j.ok && j.none_alg);
  CHECK(j.payload.find("\"sub\"") != std::string::npos);
  CHECK(j.exp == 100);
  CHECK(JwtExpired(j, 200));
  CHECK(!JwtExpired(j, 50));
  CHECK(!DecodeJwt("not-a-jwt").ok);

  CHECK(Roles().size() == 3);
  CHECK(RoleContainer("Admin") == "dev-role-admin");
  CHECK(RoleContainer("root").empty());

  auto f = AuditHeaders({}, true);
  CHECK(f.size() >= 4);
  auto good = AuditHeaders({{"Strict-Transport-Security", "max-age=1"},
                            {"Content-Security-Policy", "default-src 'self'; frame-ancestors 'none'"},
                            {"X-Content-Type-Options", "nosniff"},
                            {"Referrer-Policy", "no-referrer"}}, true);
  CHECK(good.empty());
  auto cors = AuditHeaders({{"Access-Control-Allow-Origin", "*"},
                            {"Access-Control-Allow-Credentials", "true"}}, false);
  bool danger = false;
  for (auto& x : cors) if (x.level == "danger") danger = true;
  CHECK(danger);
  CHECK(FixesText(good).find("No findings") == 0);

  CHECK(OriginOf("https://Example.com/path?q=1") == "https://example.com");
  CHECK(HardNukePlan("https://example.com").size() == 7);
  CHECK(HardNukePlan("https://example.com/path").empty());
  CHECK(HardNukePlan("not a url").empty());

  CHECK(Profile("offline").offline);
  CHECK(TransferSeconds(Profile("offline"), 1000) == -1);
  CHECK(TransferSeconds(Profile("slow-3g"), 50000) > 1.0);
  CHECK(TransferSeconds(Profile("none"), 50000) == 0);

  CHECK(std::fabs(Contrast("#000000", "#ffffff") - 21.0) < 0.1);
  CHECK(Contrast("#D4AF6A", "#090A0D") > 4.5);
  CHECK(ContrastVerdict(21, false) == "AAA");
  CHECK(ContrastVerdict(2, false) == "Fail");
  CHECK(XRayChecks(16, 8, true, true).size() == 1);
  CHECK(XRayChecks(10, 2, false, false).size() == 4);

  std::string red = Redact("Authorization: Bearer abc123 token=xyz password: hunter2 ok");
  CHECK(red.find("abc123") == std::string::npos);
  CHECK(red.find("xyz") == std::string::npos);
  CHECK(red.find("hunter2") == std::string::npos);
  std::string bundle = BugBundle("https://example.com/?token=sekret",
                                 "error token=sekret", 390, 844, {r});
  CHECK(bundle.find("sekret") == std::string::npos);
  CHECK(bundle.find("390x844") != std::string::npos);

  DoctorInput in; in.gpu = true; in.doh = true; in.sandbox = true;
  in.shield_rules = 137404; in.doh_provider = "cloudflare"; in.version = "0.1.0";
  auto doc = Doctor(in);
  CHECK(doc.size() == 7);
  bool all_ok = true; for (auto& c : doc) all_ok = all_ok && c.ok;
  CHECK(all_ok);
  CHECK(DoctorText(doc).find("0 bytes") != std::string::npos);
  DoctorInput bad; bad.part_orphans = 2;
  bool part_fail = false;
  for (auto& c : Doctor(bad)) if (c.name.find(".part") != std::string::npos) part_fail = !c.ok;
  CHECK(part_fail);

  for (auto os : {"windows", "macos", "linux"}) {
    auto plan = UninstallPlan(os, "/home/u");
    CHECK(plan.size() >= 4);
    bool shared_asks = false;
    for (auto& it : plan) {
      if (it.shared) { shared_asks = it.ask_first; CHECK(!SafeToRemove(it, false)); }
      else CHECK(SafeToRemove(it, false));
    }
    CHECK(shared_asks);
  }
  CHECK(!SafeToRemove({"/", false, false}, true));
  CHECK(UninstallText(UninstallPlan("linux", "/home/u")).find("ask first") != std::string::npos);

  CHECK(DecodeJwt("eyJhbGciOiJub25lIn0.eyJleHAiOjF9.").none_alg);
  CHECK(!DecodeJwt("eyJhbGciOiJub25lIn0.eyJleHAiOjF9.").ok);
  CHECK(YamlToJsonish("a: 1\n- x\n").find("_item") != std::string::npos);
  std::printf("DEV %s %d checks %d failures\n", fails ? "FAIL" : "PASS", checks, fails);
  return fails ? 1 : 0;
}
