// Production process sandbox decision logic (pure, unit-tested).
// Research choice: use the engine's own OS sandbox (helper processes
// per platform) - no new dependency or licence. Alternatives compared:
// running unsandboxed (rejected: a renderer compromise would reach the
// user's files), an external sandbox wrapper (rejected: breaks GPU/IPC
// and per-process policy). Fail closed: if the sandbox cannot be
// enabled the browser refuses to start, labelled, unless a developer
// explicitly sets MEWPAW_ALLOW_NO_SANDBOX=1 (labelled in the UI).
#pragma once
#include <string>
namespace mewpaw {
struct SandboxFacts {
  bool helper_present = false;     // macOS helper app / Linux helper
  bool helper_setuid_root = false; // Linux setuid helper installed
  bool running_as_root = false;    // Linux: sandbox refuses root
  bool sandbox_lib_linked = false; // Windows sandbox library linked
  bool explicit_override = false;  // MEWPAW_ALLOW_NO_SANDBOX=1
};
struct SandboxDecision {
  bool enabled = false;
  bool start_allowed = false;
  bool disable_setuid_switch = false;  // Linux namespace mode
  std::string mode;   // windows | macos-helper | linux-setuid |
                      // linux-namespace | off-override | unavailable
  std::string label;  // plain-English, shown in PawShield panel
};
inline SandboxDecision DecideSandbox(const std::string& platform,
                                     const SandboxFacts& f) {
  SandboxDecision d;
  if (f.explicit_override) {
    d.enabled = false; d.start_allowed = true; d.mode = "off-override";
    d.label = "Process sandbox OFF (explicit developer override). "
              "Pages are not isolated from your files.";
    return d;
  }
  if (platform == "windows") {
    if (f.sandbox_lib_linked) {
      d.enabled = true; d.start_allowed = true; d.mode = "windows";
      d.label = "Process sandbox on (restricted renderer processes).";
    } else {
      d.mode = "unavailable";
      d.label = "Process sandbox unavailable (sandbox library not "
                "linked) - refusing to start unsandboxed.";
    }
    return d;
  }
  if (platform == "macos") {
    if (f.helper_present) {
      d.enabled = true; d.start_allowed = true; d.mode = "macos-helper";
      d.label = "Process sandbox on (helper apps).";
    } else {
      d.mode = "unavailable";
      d.label = "Process sandbox unavailable (helper app missing) - "
                "refusing to start unsandboxed.";
    }
    return d;
  }
  // Linux
  if (f.running_as_root) {
    d.mode = "unavailable";
    d.label = "Process sandbox unavailable while running as root - "
              "refusing to start unsandboxed. Run as a normal user.";
    return d;
  }
  if (!f.helper_present) {
    d.mode = "unavailable";
    d.label = "Process sandbox unavailable (sandbox helper missing) - "
              "refusing to start unsandboxed.";
    return d;
  }
  d.enabled = true; d.start_allowed = true;
  if (f.helper_setuid_root) {
    d.mode = "linux-setuid";
    d.label = "Process sandbox on (setuid helper).";
  } else {
    // Helper present but not setuid (e.g. extracted archive): use the
    // kernel user-namespace sandbox instead; still sandboxed.
    d.mode = "linux-namespace"; d.disable_setuid_switch = true;
    d.label = "Process sandbox on (user namespaces).";
  }
  return d;
}
}  // namespace mewpaw
