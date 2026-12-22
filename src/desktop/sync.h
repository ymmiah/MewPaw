// MewPaw sync: end-to-end encrypted, local-first, no account/server.
// A sync blob is the library payload (bookmarks/history/session -
// NEVER the vault) sealed with a passphrase via Argon2id +
// XChaCha20-Poly1305, the same audited primitives as the vault.
// Device-to-device transport is MAP pairing + Noise session
// (src/map/session.h): the sealed blob travels inside the session,
// so a network observer sees neither contents nor passphrase.
// Export/import of the same sealed blob works over any file channel.
#pragma once
#include <cstring>
#include <string>
#include <vector>
#include <sodium.h>
#include "library.h"
#include "vault.h"  // B64/UnB64

namespace mewpaw {

inline const char* kSyncHeader = "MEWPAW-SYNC-1";
inline const char* kSyncAd = "mewpaw-sync-v1 vault-excluded";

inline bool SyncSeal(const Library& lib, const std::string& passphrase,
                     std::string* blob, std::string* why) {
  if (passphrase.size() < 8) {
    *why = "Use a sync passphrase of at least 8 characters.";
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
  if (crypto_pwhash(key, sizeof key, passphrase.data(), passphrase.size(),
                    salt, ops, mem, crypto_pwhash_ALG_ARGON2ID13) != 0) {
    *why = "Key derivation failed (out of memory?).";
    return false;
  }
  std::string pt = lib.Serialize();
  std::vector<unsigned char> ct(
      pt.size() + crypto_aead_xchacha20poly1305_ietf_ABYTES);
  unsigned long long ctlen = 0;
  crypto_aead_xchacha20poly1305_ietf_encrypt(
      ct.data(), &ctlen,
      reinterpret_cast<const unsigned char*>(pt.data()), pt.size(),
      reinterpret_cast<const unsigned char*>(kSyncAd), std::strlen(kSyncAd),
      nullptr, nonce, key);
  sodium_memzero(key, sizeof key);
  *blob = std::string(kSyncHeader) + "\n" +
          B64(salt, sizeof salt) + "\n" + std::to_string(ops) + "\n" +
          std::to_string(mem) + "\n" + B64(nonce, sizeof nonce) + "\n" +
          B64(ct.data(), (size_t)ctlen) + "\n";
  return true;
}

inline bool SyncOpen(const std::string& blob,
                     const std::string& passphrase, Library* out,
                     std::string* why) {
  // D11: cap unauthenticated size/KDF before decoding or deriving.
  if (blob.size() > kMaxSyncBlob) {
    *why = "Sync file is too large - refused.";
    return false;
  }
  std::vector<std::string> lines;
  size_t pos = 0;
  while (pos < blob.size()) {
    size_t nl = blob.find('\n', pos);
    lines.push_back(blob.substr(
        pos, nl == std::string::npos ? std::string::npos : nl - pos));
    pos = nl == std::string::npos ? blob.size() : nl + 1;
  }
  if (lines.size() != 6 || lines[0] != kSyncHeader) {
    *why = "Not a MewPaw sync file.";
    return false;
  }
  unsigned long long ops = 0, mem_ull = 0;
  if (!ParseU64Strict(lines[2], &ops) ||
      !ParseU64Strict(lines[3], &mem_ull) || mem_ull > kMaxSyncBlob ||
      !KdfParamsOk(ops, (size_t)mem_ull)) {
    *why = "Sync file has unsafe key parameters - refused.";
    return false;
  }
  size_t mem = (size_t)mem_ull;
  if (lines[1].size() > 64 || lines[4].size() > 64 ||
      lines[5].size() > (kMaxSyncCt / 3) * 4 + 4) {
    *why = "Sync file is too large - refused.";
    return false;
  }
  std::string salt, nonce, ct;
  if (!UnB64(lines[1], &salt) || !UnB64(lines[4], &nonce) ||
      !UnB64(lines[5], &ct) || ct.size() > kMaxSyncCt ||
      ct.size() < crypto_aead_xchacha20poly1305_ietf_ABYTES ||
      salt.size() != crypto_pwhash_SALTBYTES ||
      nonce.size() != crypto_aead_xchacha20poly1305_ietf_NPUBBYTES) {
    *why = "Sync file is damaged.";
    return false;
  }
  unsigned char key[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
  if (crypto_pwhash(key, sizeof key, passphrase.data(), passphrase.size(),
                    reinterpret_cast<const unsigned char*>(salt.data()),
                    ops, mem, crypto_pwhash_ALG_ARGON2ID13) != 0) {
    *why = "Key derivation failed.";
    return false;
  }
  std::vector<unsigned char> pt(ct.size());
  unsigned long long ptlen = 0;
  int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(
      pt.data(), &ptlen, nullptr,
      reinterpret_cast<const unsigned char*>(ct.data()), ct.size(),
      reinterpret_cast<const unsigned char*>(kSyncAd), std::strlen(kSyncAd),
      reinterpret_cast<const unsigned char*>(nonce.data()), key);
  sodium_memzero(key, sizeof key);
  if (rc != 0) {
    *why = "Wrong sync passphrase (or file was tampered with).";
    return false;
  }
  std::string text(reinterpret_cast<char*>(pt.data()), (size_t)ptlen);
  sodium_memzero(pt.data(), pt.size());
  if (!out->Parse(text)) {
    *why = "Sync payload is damaged.";
    return false;
  }
  return true;
}

}  // namespace mewpaw
