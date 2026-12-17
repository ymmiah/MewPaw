#include "../sandbox.h"
#include <cassert>
#include <cstdio>
int main() {
  int n = 0;
  auto check = [&](bool ok) { assert(ok); n++; };
  using mewpaw::DecideSandbox;
  using mewpaw::SandboxFacts;
  SandboxFacts f;
  // Windows: linked -> on; not linked -> fail closed.
  f.sandbox_lib_linked = true;
  auto d = DecideSandbox("windows", f);
  check(d.enabled && d.start_allowed && d.mode == "windows");
  f = SandboxFacts{};
  d = DecideSandbox("windows", f);
  check(!d.enabled && !d.start_allowed && d.mode == "unavailable");
  // macOS: helper present -> on; missing -> fail closed.
  f.helper_present = true;
  d = DecideSandbox("macos", f);
  check(d.enabled && d.start_allowed && d.mode == "macos-helper");
  f = SandboxFacts{};
  d = DecideSandbox("macos", f);
  check(!d.start_allowed);
  // Linux setuid helper -> on, no namespace switch.
  f.helper_present = true; f.helper_setuid_root = true;
  d = DecideSandbox("linux", f);
  check(d.enabled && d.mode == "linux-setuid" && !d.disable_setuid_switch);
  // Linux helper not setuid -> namespace sandbox, still on.
  f.helper_setuid_root = false;
  d = DecideSandbox("linux", f);
  check(d.enabled && d.mode == "linux-namespace" && d.disable_setuid_switch);
  // Linux root -> fail closed even with helper.
  f.running_as_root = true; f.helper_setuid_root = true;
  d = DecideSandbox("linux", f);
  check(!d.enabled && !d.start_allowed);
  // Linux helper missing -> fail closed.
  f = SandboxFacts{};
  d = DecideSandbox("linux", f);
  check(!d.start_allowed);
  // Explicit developer override: allowed, off, labelled.
  f.explicit_override = true;
  d = DecideSandbox("linux", f);
  check(!d.enabled && d.start_allowed && d.mode == "off-override");
  check(d.label.find("OFF") != std::string::npos);
  d = DecideSandbox("windows", f);
  check(d.start_allowed && !d.enabled);
  printf("sandbox tests %d/%d\n", n, n);
  return 0;
}
