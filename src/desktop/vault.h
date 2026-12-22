// MewPaw vault: encrypted local credential store.
// Crypto choice (researched 2026-12-17): audited ISC-licensed library
// providing Argon2id key derivation + XChaCha20-Poly1305 AEAD +
// Ed25519 signatures in one small static build. Alternatives compared:
// a large TLS stack (Apache-2.0, no Argon2id, far bigger surface),
// a BSD-licensed C++ toolkit (has both primitives, much larger build),
// and hand-rolled crypto (rejected outright - never roll your own).
// Secrets live only in native memory while unlocked: never sent to
// page JavaScript, never in shell state broadcasts, never to the AI.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <sodium.h>
#include "filterlist.h"  // Sha256Hex

namespace mewpaw {

inline std::string B64(const unsigned char* d, size_t n) {
  std::string out(sodium_base64_ENCODED_LEN(n, sodium_base64_VARIANT_ORIGINAL), '\0');
  sodium_bin2base64(out.data(), out.size(), d, n, sodium_base64_VARIANT_ORIGINAL);
  out.resize(std::strlen(out.c_str()));
  return out;
}
inline std::string B64(const std::string& s) {
  return B64(reinterpret_cast<const unsigned char*>(s.data()), s.size());
}
inline bool UnB64(const std::string& s, std::string* out) {
  std::vector<unsigned char> buf(s.size() + 8);
  size_t len = 0;
  if (sodium_base642bin(buf.data(), buf.size(), s.c_str(), s.size(),
                        nullptr, &len, nullptr,
                        sodium_base64_VARIANT_ORIGINAL) != 0)
    return false;
  out->assign(reinterpret_cast<char*>(buf.data()), len);
  return true;
}
// Hostile-header limits (Shannon D10/D11): imported blobs are
// unauthenticated until the AEAD tag verifies, so every size and
// KDF parameter from the file is capped BEFORE decoding or
// deriving. Budget covers everything this app writes (vault
// 2x128MiB, sync/backup MODERATE 3x256MiB) with headroom, and
// refuses e.g. 10 ops x 1 GiB. SENSITIVE params are refused.
inline constexpr size_t kMaxVaultBlob = 16ull * 1024 * 1024;
inline constexpr size_t kMaxVaultCt = 12ull * 1024 * 1024;
inline constexpr size_t kMaxSyncBlob = 64ull * 1024 * 1024;
inline constexpr size_t kMaxSyncCt = 48ull * 1024 * 1024;
inline bool KdfParamsOk(unsigned long long ops, size_t mem) {
  return ops >= 1 && ops <= 4 &&
         mem >= 8ull * 1024 * 1024 && mem <= 256ull * 1024 * 1024 &&
         ops * (mem / (1024 * 1024)) <= 1024;
}
// Strict unsigned decimal: no sign, no trailing junk, no overflow
// (strtoull alone accepts "3abc", "-1" and saturates silently).
inline bool ParseU64Strict(const std::string& s,
                           unsigned long long* out) {
  if (s.empty() || s.size() > 20) return false;
  unsigned long long v = 0;
  for (char c : s) {
    if (c < '0' || c > '9') return false;
    if (v > (~0ull - (unsigned)(c - '0')) / 10) return false;
    v = v * 10 + (unsigned)(c - '0');
  }
  *out = v;
  return true;
}
inline std::string EscField(const std::string& s) {
  std::string o;
  for (char c : s) {
    if (c == '\\') o += "\\\\";
    else if (c == '\t') o += "\\t";
    else if (c == '\n') o += "\\n";
    else o += c;
  }
  return o;
}
inline std::string UnescField(const std::string& s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '\\' && i + 1 < s.size()) {
      i++;
      o += s[i] == 't' ? '\t' : s[i] == 'n' ? '\n' : s[i];
    } else o += s[i];
  }
  return o;
}

struct VaultEntry {
  std::string id, type = "password";  // password | passkey (metadata only)
  std::string title, site, username, password, notes;
  long long created = 0;
};

class Vault {
 public:
  bool exists = false;
  bool unlocked = false;
  std::vector<VaultEntry> entries;

  static bool InitCrypto() { return sodium_init() >= 0; }

  // Create a new empty vault blob protected by `password`.
  bool Create(const std::string& password, std::string* blob, std::string* why) {
    if (password.size() < 8) { *why = "Use at least 8 characters."; return false; }
    randombytes_buf(salt_, sizeof salt_);
    if (!Derive(password)) { *why = "Key derivation failed (out of memory?)."; return false; }
    entries.clear();
    unlocked = true; exists = true;
    return Serialize(blob, why);
  }
  bool Unlock(const std::string& password, const std::string& blob,
              std::string* why) {
    std::string salt, nonce, ct;
    unsigned long long ops = 0; size_t mem = 0;
    if (!Parse(blob, &salt, &ops, &mem, &nonce, &ct)) {
      *why = "Vault file is damaged or not a MewPaw vault."; return false;
    }
    if (salt.size() != sizeof salt_ ||
        nonce.size() != crypto_aead_xchacha20poly1305_ietf_NPUBBYTES) {
      *why = "Vault file is damaged."; return false;
    }
    std::memcpy(salt_, salt.data(), sizeof salt_);
    ops_ = ops; mem_ = mem;
    if (!Derive(password)) { *why = "Key derivation failed."; return false; }
    std::vector<unsigned char> pt(ct.size());
    unsigned long long ptlen = 0;
    if (crypto_aead_xchacha20poly1305_ietf_decrypt(
            pt.data(), &ptlen, nullptr,
            reinterpret_cast<const unsigned char*>(ct.data()), ct.size(),
            reinterpret_cast<const unsigned char*>(kAd), std::strlen(kAd),
            reinterpret_cast<const unsigned char*>(nonce.data()), key_) != 0) {
      Lock();
      *why = "Wrong password (or vault was tampered with).";
      return false;
    }
    entries.clear();
    std::string text(reinterpret_cast<char*>(pt.data()), (size_t)ptlen);
    sodium_memzero(pt.data(), pt.size());
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      std::string line = text.substr(pos, nl == std::string::npos
                                              ? std::string::npos : nl - pos);
      pos = nl == std::string::npos ? text.size() : nl + 1;
      if (line.empty()) continue;
      std::vector<std::string> f; size_t p = 0;
      while (true) {
        size_t t = line.find('\t', p);
        f.push_back(UnescField(line.substr(
            p, t == std::string::npos ? std::string::npos : t - p)));
        if (t == std::string::npos) break;
        p = t + 1;
      }
      if (f.size() < 8) continue;
      VaultEntry e; e.id = f[0]; e.type = f[1]; e.title = f[2];
      e.site = f[3]; e.username = f[4]; e.password = f[5];
      e.notes = f[6]; e.created = std::atoll(f[7].c_str());
      entries.push_back(e);
    }
    sodium_memzero(text.data(), text.size());
    unlocked = true; exists = true;
    return true;
  }
  bool Serialize(std::string* blob, std::string* why) {
    if (!unlocked) { *why = "Vault is locked."; return false; }
    std::string text;
    for (auto& e : entries) {
      text += EscField(e.id) + "\t" + EscField(e.type) + "\t" +
              EscField(e.title) + "\t" + EscField(e.site) + "\t" +
              EscField(e.username) + "\t" + EscField(e.password) + "\t" +
              EscField(e.notes) + "\t" + std::to_string(e.created) + "\n";
    }
    unsigned char nonce[crypto_aead_xchacha20poly1305_ietf_NPUBBYTES];
    randombytes_buf(nonce, sizeof nonce);
    std::vector<unsigned char> ct(text.size() +
        crypto_aead_xchacha20poly1305_ietf_ABYTES);
    unsigned long long ctlen = 0;
    crypto_aead_xchacha20poly1305_ietf_encrypt(
        ct.data(), &ctlen,
        reinterpret_cast<const unsigned char*>(text.data()), text.size(),
        reinterpret_cast<const unsigned char*>(kAd), std::strlen(kAd),
        nullptr, nonce, key_);
    sodium_memzero(text.data(), text.size());
    *blob = "MEWPAWVAULT1\nsalt=" + B64(salt_, sizeof salt_) +
            "\nops=" + std::to_string(ops_) +
            "\nmem=" + std::to_string(mem_) +
            "\nnonce=" + B64(nonce, sizeof nonce) +
            "\nct=" + B64(ct.data(), (size_t)ctlen) + "\n";
    return true;
  }
  void Lock() {
    sodium_memzero(key_, sizeof key_);
    for (auto& e : entries) {
      sodium_memzero(e.password.data(), e.password.size());
      sodium_memzero(e.notes.data(), e.notes.size());
    }
    entries.clear();
    unlocked = false;
  }
  std::string Add(VaultEntry e, long long now) {
    unsigned char raw[9]; randombytes_buf(raw, sizeof raw);
    e.id = B64(raw, sizeof raw);
    e.created = now;
    entries.push_back(e);
    return e.id;
  }
  bool Delete(const std::string& id) {
    for (size_t i = 0; i < entries.size(); i++)
      if (entries[i].id == id) {
        sodium_memzero(entries[i].password.data(),
                       entries[i].password.size());
        entries.erase(entries.begin() + (long)i);
        return true;
      }
    return false;
  }
  const VaultEntry* Find(const std::string& id) const {
    for (auto& e : entries) if (e.id == id) return &e;
    return nullptr;
  }
  static std::string GeneratePassword(int len = 20) {
    static const char* cs =
        "abcdefghijkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789!@#$%^&*-_=+";
    std::string out;
    for (int i = 0; i < len; i++)
      out += cs[randombytes_uniform((uint32_t)std::strlen(cs))];
    return out;
  }

 private:
  static constexpr const char* kAd = "mewpaw-vault-v1";
  unsigned char salt_[crypto_pwhash_SALTBYTES] = {0};
  unsigned char key_[crypto_aead_xchacha20poly1305_ietf_KEYBYTES] = {0};
  unsigned long long ops_ = 2;          // Argon2id time cost
  size_t mem_ = 128ull * 1024 * 1024;   // Argon2id memory cost (128 MiB)
  bool Derive(const std::string& password) {
    return crypto_pwhash(key_, sizeof key_, password.c_str(),
                         password.size(), salt_, ops_, mem_,
                         crypto_pwhash_ALG_ARGON2ID13) == 0;
  }
  static bool Parse(const std::string& blob, std::string* salt,
                    unsigned long long* ops, size_t* mem,
                    std::string* nonce, std::string* ct) {
    // D10: cap everything unauthenticated before allocating.
    if (blob.size() > kMaxVaultBlob) return false;
    if (blob.rfind("MEWPAWVAULT1\n", 0) != 0) return false;
    auto get = [&](const char* k, std::string* v) {
      std::string key = std::string("\n") + k + "=";
      size_t p = blob.find(key);
      if (p == std::string::npos) return false;
      p += key.size();
      size_t e = blob.find('\n', p);
      *v = blob.substr(p, e == std::string::npos ? std::string::npos : e - p);
      return true;
    };
    std::string s, n, c, o, m;
    if (!get("salt", &s) || !get("nonce", &n) || !get("ct", &c) ||
        !get("ops", &o) || !get("mem", &m)) return false;
    unsigned long long mem_ull = 0;
    if (!ParseU64Strict(o, ops) || !ParseU64Strict(m, &mem_ull) ||
        mem_ull > kMaxSyncBlob) return false;
    *mem = (size_t)mem_ull;
    if (!KdfParamsOk(*ops, *mem)) return false;
    // salt=16B, nonce=24B: base64 fields are tiny; ct capped so
    // decoded size stays under kMaxVaultCt (b64 inflates ~4/3).
    if (s.size() > 64 || n.size() > 64 ||
        c.size() > (kMaxVaultCt / 3) * 4 + 4) return false;
    return UnB64(s, salt) && UnB64(n, nonce) && UnB64(c, ct) &&
           ct->size() <= kMaxVaultCt &&
           ct->size() >= crypto_aead_xchacha20poly1305_ietf_ABYTES;
  }
};

// ---- Signed updater -------------------------------------------------
// Manifest (JSON, flat strings): version, url, sha256, notes,
// signature = base64 Ed25519 over "version\nurl\nsha256\nnotes"
// (notes are signed too, so a mirror cannot swap in scary/fake text).
// The public key below is pinned in the app at build time; it is not
// read from settings, so a tampered settings file cannot swap the
// trust anchor. The matching private key is held offline by the
// release owner and is never committed (see docs/SIGNING.md). With a
// signature that does not verify against this key the updater
// refuses - an unsigned update is never offered.
inline const char* kPinnedUpdatePubkey =
    "FwRhrlMZrElqtlmT6lDNdmvonvVLMR3iMGLLmOUqZvQ=";
struct UpdateManifest {
  std::string version, url, sha256, notes, signature;
};
inline std::string JsonField(const std::string& json, const std::string& key) {
  std::string pat = "\"" + key + "\"";
  size_t p = json.find(pat);
  if (p == std::string::npos) return "";
  p = json.find(':', p + pat.size());
  if (p == std::string::npos) return "";
  p = json.find('"', p);
  if (p == std::string::npos) return "";
  std::string out;
  for (size_t i = p + 1; i < json.size(); i++) {
    if (json[i] == '\\' && i + 1 < json.size()) { out += json[++i]; continue; }
    if (json[i] == '"') break;
    out += json[i];
  }
  return out;
}
inline bool ParseManifest(const std::string& json, UpdateManifest* m) {
  m->version = JsonField(json, "version");
  m->url = JsonField(json, "url");
  m->sha256 = JsonField(json, "sha256");
  m->notes = JsonField(json, "notes");
  m->signature = JsonField(json, "signature");
  return !m->version.empty() && m->url.rfind("https://", 0) == 0 &&
         m->sha256.size() == 64 && !m->signature.empty();
}
inline std::string ManifestSignedText(const UpdateManifest& m) {
  return m.version + "\n" + m.url + "\n" + m.sha256 + "\n" + m.notes;
}
inline bool VerifyManifest(const UpdateManifest& m,
                           const std::string& pubkey_b64, std::string* why) {
  std::string pk, sig;
  if (pubkey_b64.empty()) {
    *why = "No update signing key available - refusing unsigned updates.";
    return false;
  }
  if (!UnB64(pubkey_b64, &pk) || pk.size() != crypto_sign_PUBLICKEYBYTES) {
    *why = "Pinned update key is invalid."; return false;
  }
  if (!UnB64(m.signature, &sig) || sig.size() != crypto_sign_BYTES) {
    *why = "Update signature is malformed - rejected."; return false;
  }
  std::string text = ManifestSignedText(m);
  if (crypto_sign_verify_detached(
          reinterpret_cast<const unsigned char*>(sig.data()),
          reinterpret_cast<const unsigned char*>(text.data()), text.size(),
          reinterpret_cast<const unsigned char*>(pk.data())) != 0) {
    *why = "Update signature does not verify - rejected, nothing downloaded.";
    return false;
  }
  return true;
}
inline int CompareVersions(const std::string& a, const std::string& b) {
  // Numeric dotted compare: returns >0 if a is newer than b.
  size_t pa = 0, pb = 0;
  while (pa < a.size() || pb < b.size()) {
    long na = pa < a.size() ? std::atol(a.c_str() + pa) : 0;
    long nb = pb < b.size() ? std::atol(b.c_str() + pb) : 0;
    if (na != nb) return na > nb ? 1 : -1;
    while (pa < a.size() && a[pa] != '.') pa++;
    while (pb < b.size() && b[pb] != '.') pb++;
    if (pa < a.size()) pa++;
    if (pb < b.size()) pb++;
  }
  return 0;
}


// Anti-replay: an update must be strictly newer than both the
// running version and the highest version ever offered/staged on
// this machine (persisted by the caller), so a mirror cannot replay
// an old signed-but-vulnerable release after a newer one was seen.
inline bool UpdateIsMonotonic(const std::string& offered,
                              const std::string& current,
                              const std::string& highest_seen) {
  if (CompareVersions(offered, current) <= 0) return false;
  if (!highest_seen.empty() &&
      CompareVersions(offered, highest_seen) <= 0) return false;
  return true;
}

// Signed filter lists. A fetched/cached list must carry a trailer:
//   ! MewPaw-Filter-Version: <version>
//   ! MewPaw-Filter-Signature: <base64 Ed25519>
// Signature is over "filter\n<version>\n<sha256hex of body>" where
// body is everything before the trailer lines, verified against the
// same pinned key as updates. Unsigned or tampered lists are refused;
// the bundled starter list ships inside the signed app and is exempt.
inline bool VerifySignedFilterList(const std::string& data,
                                   const std::string& pubkey_b64,
                                   std::string* version_out,
                                   std::string* why);

inline bool VerifySignedFilterList(const std::string& data,
                                   const std::string& pubkey_b64,
                                   std::string* version_out,
                                   std::string* why) {
  const std::string kVer = "! MewPaw-Filter-Version: ";
  const std::string kSig = "! MewPaw-Filter-Signature: ";
  auto vp = data.rfind(kVer);
  auto sp = data.rfind(kSig);
  if (vp == std::string::npos || sp == std::string::npos || sp < vp) {
    *why = "Filter list is unsigned - refused, old list kept.";
    return false;
  }
  auto line = [&](size_t at, size_t len) {
    size_t e = data.find('\n', at);
    std::string v = data.substr(at + len,
        e == std::string::npos ? std::string::npos : e - at - len);
    while (!v.empty() && (v.back() == '\r' || v.back() == ' '))
      v.pop_back();
    return v;
  };
  std::string version = line(vp, kVer.size());
  std::string sig_b64 = line(sp, kSig.size());
  if (version.empty() || sig_b64.empty()) {
    *why = "Filter list signature trailer is malformed - refused.";
    return false;
  }
  // Body is everything before the version trailer line.
  size_t body_end = vp;
  std::string body = data.substr(0, body_end);
  std::string text = "filter\n" + version + "\n" + Sha256Hex(body);
  std::string pk, sig;
  if (!UnB64(pubkey_b64, &pk) || pk.size() != crypto_sign_PUBLICKEYBYTES ||
      !UnB64(sig_b64, &sig) || sig.size() != crypto_sign_BYTES ||
      crypto_sign_verify_detached(
          reinterpret_cast<const unsigned char*>(sig.data()),
          reinterpret_cast<const unsigned char*>(text.data()), text.size(),
          reinterpret_cast<const unsigned char*>(pk.data())) != 0) {
    *why = "Filter list signature does not verify - refused, old list kept.";
    return false;
  }
  if (version_out) *version_out = version;
  return true;
}

}  // namespace mewpaw
