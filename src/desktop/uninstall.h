// MewPaw advanced uninstaller core: optional uninstall PIN and a
// backup that imports into any Chromium browser.
// PIN: OFF by default. Stored only as an Argon2id encoded hash
// (libsodium crypto_pwhash_str). It stops casual uninstall from the
// uninstaller; an OS admin can always delete files manually - that
// limit is stated in Settings/docs, never hidden.
// Backup: bookmarks.html (Netscape, every Chromium browser imports),
// passwords.csv (name,url,username,password,note - the standard
// Chromium password import format; PLAIN TEXT, warned everywhere),
// history.json + bookmarks.json + settings.json, README with import
// steps. Optional encrypted single file: Argon2id +
// XChaCha20-Poly1305, same primitives as vault/sync.
#pragma once
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include <sodium.h>
#include "library.h"
#include "vault.h"  // B64/UnB64, VaultEntry

namespace mewpaw {

inline bool PinValid(const std::string& pin) {
  if (pin.size() < 4 || pin.size() > 16) return false;
  for (char c : pin) if (c < '0' || c > '9') return false;
  return true;
}
inline bool PinHash(const std::string& pin, std::string* encoded,
                    std::string* why) {
  if (!PinValid(pin)) { *why = "PIN must be 4-16 digits."; return false; }
  if (sodium_init() < 0) { *why = "Crypto init failed."; return false; }
  char out[crypto_pwhash_STRBYTES];
  if (crypto_pwhash_str(out, pin.c_str(), pin.size(),
                        crypto_pwhash_OPSLIMIT_MODERATE,
                        crypto_pwhash_MEMLIMIT_MODERATE) != 0) {
    *why = "Key derivation failed (out of memory?)."; return false;
  }
  *encoded = out;
  return true;
}
// Empty stored hash = PIN off (default): uninstall proceeds.
inline bool PinVerify(const std::string& stored,
                      const std::string& pin) {
  if (stored.empty()) return true;
  if (sodium_init() < 0) return false;
  return crypto_pwhash_str_verify(stored.c_str(), pin.c_str(),
                                  pin.size()) == 0;
}

inline std::string CsvField(const std::string& s) {
  if (s.find_first_of(",\"\n\r") == std::string::npos) return s;
  std::string o = "\"";
  for (char c : s) { if (c == '"') o += "\"\""; else o += c; }
  return o + "\"";
}
inline std::string JsonEsc(const std::string& s) {
  std::string o;
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
    else if (c == '\n') o += "\\n";
    else if (c == '\r') o += "\\r";
    else if (c == '\t') o += "\\t";
    else if (c < 0x20) { char b[8]; snprintf(b, 8, "\\u%04x", c); o += b; }
    else o += (char)c;
  }
  return o;
}
// Chromium password import: name,url,username,password,note.
// Passkeys have no password to export (device-held) - skipped,
// counted in README, never faked.
inline std::string PasswordsCsv(const std::vector<VaultEntry>& entries,
                                int* exported, int* skipped) {
  std::string o = "name,url,username,password,note\n";
  *exported = 0; *skipped = 0;
  for (auto& e : entries) {
    if (e.type == "passkey" || e.password.empty()) { (*skipped)++; continue; }
    std::string url = e.site;
    if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0)
      url = "https://" + url;
    o += CsvField(e.title) + "," + CsvField(url) + "," +
         CsvField(e.username) + "," + CsvField(e.password) + "," +
         CsvField(e.notes) + "\n";
    (*exported)++;
  }
  return o;
}

struct BackupOptions {
  bool include_passwords = false;  // explicit opt-in only (D9), never inferred from unlocked
  std::string settings_json = "{}";
  std::string vault_blob;          // encrypted vault copy, optional
};
inline std::map<std::string, std::string> BuildBackup(
    const Library& lib, const std::vector<VaultEntry>& entries,
    const BackupOptions& opt) {
  std::map<std::string, std::string> files;
  files["bookmarks.html"] = lib.ExportBookmarksHtml();
  std::string bj = "{\"bookmarks\":[";
  bool first = true;
  for (auto& b : lib.bookmarks) {
    if (b.deleted) continue;
    if (!first) bj += ",";
    first = false;
    bj += "{\"url\":\"" + JsonEsc(b.url) + "\",\"title\":\"" +
          JsonEsc(b.title) + "\",\"folder\":\"" + JsonEsc(b.folder) +
          "\",\"created\":" + std::to_string(b.created) + "}";
  }
  files["bookmarks.json"] = bj + "]}\n";
  std::string hj = "{\"history\":[";
  first = true;
  for (auto& h : lib.history) {
    if (h.deleted) continue;
    if (!first) hj += ",";
    first = false;
    hj += "{\"url\":\"" + JsonEsc(h.url) + "\",\"title\":\"" +
          JsonEsc(h.title) + "\",\"visited\":" +
          std::to_string(h.visited) + ",\"count\":" +
          std::to_string(h.count) + "}";
  }
  files["history.json"] = hj + "]}\n";
  files["settings.json"] = opt.settings_json;
  int exported = 0, skipped = 0;
  if (opt.include_passwords)
    files["passwords.csv"] = PasswordsCsv(entries, &exported, &skipped);
  if (!opt.vault_blob.empty())
    files["vault.mewpawvault"] = opt.vault_blob;
  files["README.txt"] =
      "MewPaw backup - import into any Chromium browser\n"
      "================================================\n"
      "Bookmarks: open the other browser's bookmark manager, choose\n"
      "Import, select bookmarks.html. Works in every Chromium\n"
      "browser (and Firefox/Safari too).\n"
      "Passwords: open the other browser's password manager, choose\n"
      "Import, select passwords.csv (name,url,username,password,\n"
      "note - the standard Chromium format). WARNING: passwords.csv\n"
      "is PLAIN TEXT. Import it, then delete it securely.\n"
      "history.json / bookmarks.json / settings.json: portable\n"
      "records of your history, bookmarks and MewPaw settings.\n"
      "vault.mewpawvault (if present): your encrypted MewPaw vault,\n"
      "still protected by your vault password.\n" +
      (opt.include_passwords
           ? "Passwords exported: " + std::to_string(exported) +
                 ". Skipped (passkeys stay on your device): " +
                 std::to_string(skipped) + ".\n"
           : std::string("Passwords were NOT exported as CSV (not "
                         "opted in, or vault locked). The encrypted "
                         "vault copy is included if it existed.\n"));
  return files;
}

// Encrypted single-file backup: bundle = name\tlen\n<bytes> repeats.
inline std::string BundleFiles(
    const std::map<std::string, std::string>& files) {
  std::string o;
  for (auto& kv : files)
    o += kv.first + "\t" + std::to_string(kv.second.size()) + "\n" +
         kv.second;
  return o;
}
inline bool UnbundleFiles(const std::string& bundle,
                          std::map<std::string, std::string>* out) {
  size_t pos = 0;
  while (pos < bundle.size()) {
    size_t tab = bundle.find('\t', pos), nl = bundle.find('\n', pos);
    if (tab == std::string::npos || nl == std::string::npos || nl < tab)
      return false;
    std::string name = bundle.substr(pos, tab - pos);
    if (name.empty() || name.find('/') != std::string::npos ||
        name.find("..") != std::string::npos) return false;
    long len = strtol(bundle.substr(tab + 1, nl - tab - 1).c_str(),
                      nullptr, 10);
    if (len < 0 || nl + 1 + (size_t)len > bundle.size()) return false;
    (*out)[name] = bundle.substr(nl + 1, (size_t)len);
    pos = nl + 1 + (size_t)len;
  }
  return true;
}
inline const char* kBackupHeader = "MEWPAW-BACKUP-1";
inline const char* kBackupAd = "mewpaw-backup-v1";
inline bool BackupSeal(const std::map<std::string, std::string>& files,
                       const std::string& passphrase,
                       std::string* blob, std::string* why) {
  if (passphrase.size() < 8) {
    *why = "Use a backup passphrase of at least 8 characters.";
    return false;
  }
  if (sodium_init() < 0) { *why = "Crypto init failed."; return false; }
  unsigned char salt[crypto_pwhash_SALTBYTES];
  unsigned char nonce[crypto_aead_xchacha20poly1305_ietf_NPUBBYTES];
  randombytes_buf(salt, sizeof salt);
  randombytes_buf(nonce, sizeof nonce);
  unsigned char key[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
  const unsigned long long ops = crypto_pwhash_OPSLIMIT_MODERATE;
  const size_t mem = crypto_pwhash_MEMLIMIT_MODERATE;
  if (crypto_pwhash(key, sizeof key, passphrase.data(),
                    passphrase.size(), salt, ops, mem,
                    crypto_pwhash_ALG_ARGON2ID13) != 0) {
    *why = "Key derivation failed (out of memory?)."; return false;
  }
  std::string pt = BundleFiles(files);
  std::vector<unsigned char> ct(
      pt.size() + crypto_aead_xchacha20poly1305_ietf_ABYTES);
  unsigned long long ctlen = 0;
  crypto_aead_xchacha20poly1305_ietf_encrypt(
      ct.data(), &ctlen,
      reinterpret_cast<const unsigned char*>(pt.data()), pt.size(),
      reinterpret_cast<const unsigned char*>(kBackupAd),
      std::strlen(kBackupAd), nullptr, nonce, key);
  sodium_memzero(key, sizeof key);
  *blob = std::string(kBackupHeader) + "\n" + B64(salt, sizeof salt) +
          "\n" + std::to_string(ops) + "\n" + std::to_string(mem) +
          "\n" + B64(nonce, sizeof nonce) + "\n" +
          B64(ct.data(), (size_t)ctlen) + "\n";
  return true;
}
inline bool BackupOpen(const std::string& blob,
                       const std::string& passphrase,
                       std::map<std::string, std::string>* out,
                       std::string* why) {
  // Same hostile-header caps as SyncOpen (D11 shape): cap
  // unauthenticated size/KDF before decoding or deriving.
  if (blob.size() > kMaxSyncBlob) {
    *why = "Backup file is too large - refused."; return false;
  }
  std::vector<std::string> lines;
  size_t pos = 0;
  while (pos < blob.size()) {
    size_t nl = blob.find('\n', pos);
    lines.push_back(blob.substr(
        pos, nl == std::string::npos ? std::string::npos : nl - pos));
    pos = nl == std::string::npos ? blob.size() : nl + 1;
  }
  if (lines.size() != 6 || lines[0] != kBackupHeader) {
    *why = "Not a MewPaw encrypted backup."; return false;
  }
  unsigned long long ops = 0, mem_ull = 0;
  if (!ParseU64Strict(lines[2], &ops) ||
      !ParseU64Strict(lines[3], &mem_ull) || mem_ull > kMaxSyncBlob ||
      !KdfParamsOk(ops, (size_t)mem_ull)) {
    *why = "Backup file has unsafe key parameters - refused.";
    return false;
  }
  size_t mem = (size_t)mem_ull;
  if (lines[1].size() > 64 || lines[4].size() > 64 ||
      lines[5].size() > (kMaxSyncCt / 3) * 4 + 4) {
    *why = "Backup file is too large - refused."; return false;
  }
  std::string salt, nonce, ct;
  if (!UnB64(lines[1], &salt) || !UnB64(lines[4], &nonce) ||
      !UnB64(lines[5], &ct) || ct.size() > kMaxSyncCt ||
      ct.size() < crypto_aead_xchacha20poly1305_ietf_ABYTES ||
      salt.size() != crypto_pwhash_SALTBYTES ||
      nonce.size() != crypto_aead_xchacha20poly1305_ietf_NPUBBYTES) {
    *why = "Backup file is damaged."; return false;
  }
  if (sodium_init() < 0) { *why = "Crypto init failed."; return false; }
  unsigned char key[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
  if (crypto_pwhash(key, sizeof key, passphrase.data(),
                    passphrase.size(),
                    reinterpret_cast<const unsigned char*>(salt.data()),
                    ops, mem, crypto_pwhash_ALG_ARGON2ID13) != 0) {
    *why = "Key derivation failed."; return false;
  }
  std::vector<unsigned char> pt(ct.size());
  unsigned long long ptlen = 0;
  int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(
      pt.data(), &ptlen, nullptr,
      reinterpret_cast<const unsigned char*>(ct.data()), ct.size(),
      reinterpret_cast<const unsigned char*>(kBackupAd),
      std::strlen(kBackupAd),
      reinterpret_cast<const unsigned char*>(nonce.data()), key);
  sodium_memzero(key, sizeof key);
  if (rc != 0) {
    *why = "Wrong passphrase (or backup was tampered with).";
    return false;
  }
  return UnbundleFiles(
      std::string(reinterpret_cast<char*>(pt.data()), (size_t)ptlen),
      out);
}


// Third-party components MewPaw installed. Uninstaller lists each,
// asks keep/remove per component. Bundled MewPaw-only parts default
// to remove; shared/pre-existing system parts default to KEEP and
// are never removed without asking - and OS shared libraries are
// not removed even then (other apps need them; stated plainly).
struct Component {
  const char* id;
  const char* name;
  const char* kind;  // bundled | linked | shared
  bool default_keep;
  bool removable;    // false = listed for honesty, nothing to delete
  const char* note;
};
inline const std::vector<Component>& Components() {
  static const std::vector<Component> k = {
    {"engine", "Chromium engine (CEF)", "bundled", false, true,
     "Installed by MewPaw in its program folder. Keep = copied to "
     "Desktop/MewPaw-kept-components before removal."},
    {"crypto", "libsodium crypto library", "linked", false, false,
     "Statically linked into MewPaw - no separate files exist, so "
     "nothing to keep or remove."},
    {"filters", "Downloaded filter lists", "bundled", false, true,
     "In MewPaw data folder. Keep = copied to "
     "Desktop/MewPaw-kept-components."},
    {"runtime", "System shared libraries / OS frameworks", "shared",
     true, false,
     "Pre-existing and shared with other apps. Default keep. "
     "MewPaw never removes these - other programs need them."},
    {"vc-runtime", "Microsoft Visual C++ runtime (Windows, if present)",
     "shared", true, false,
     "Pre-existing/shared if present. Default keep; never removed "
     "by MewPaw's uninstaller."},
  };
  return k;
}
inline std::string ComponentsText() {
  std::string o;
  for (auto& c : Components())
    o += std::string(c.id) + "\t" + c.name + "\t" + c.kind +
         "\tdefault=" + (c.default_keep ? "keep" : "remove") +
         "\tremovable=" + (c.removable ? "1" : "0") + "\t" + c.note +
         "\n";
  return o;
}

}  // namespace mewpaw
