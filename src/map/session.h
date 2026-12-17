// MAP live session + pairing (v1.1 layer on map.h).
// Noise-style IK (initiator knows responder static) and XX (mutual
// discovery) handshakes: X25519 + ChaCha20-Poly1305 + SHA-256,
// forward secrecy from ephemeral keys (wiped after handshake),
// transport rekey, replay/tamper rejection by nonce counter + AEAD.
// Pairing: QR payload text + short code from handshake transcript;
// owner compares codes before trust is recorded. Identity registry
// persists to disk; revoke/rotate take effect on live sessions.
// Owner audit: serious payloads still travel as map.h envelopes
// wrapped for the owner audit key - session encryption never hides
// content from the owner. Plain-English transcript for every event.
// Post-quantum hybrid (X25519 + ML-KEM-768) is PLANNED, not
// implemented: sessions are classical X25519 only, labelled as such,
// and a peer requiring PQ fails closed instead of silently downgrading.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "map.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace mewpaw {
namespace map {

inline const char* kPqHybridStatus =
    "planned, not implemented: classical X25519 only; "
    "X25519+ML-KEM-768 hybrid is a future layer";

// ---- SHA-256 / HMAC / Noise HKDF ----
inline std::string Sha256(const std::string& s) {
  unsigned char h[crypto_hash_sha256_BYTES];
  crypto_hash_sha256(h, (const unsigned char*)s.data(), s.size());
  return std::string((char*)h, sizeof h);
}
inline std::string HmacSha256(const std::string& key,
                              const std::string& data) {
  unsigned char out[crypto_auth_hmacsha256_BYTES];
  crypto_auth_hmacsha256_state st;
  crypto_auth_hmacsha256_init(&st, (const unsigned char*)key.data(),
                              key.size());
  crypto_auth_hmacsha256_update(&st, (const unsigned char*)data.data(),
                                data.size());
  crypto_auth_hmacsha256_final(&st, out);
  return std::string((char*)out, sizeof out);
}
// Noise HKDF(salt, ikm, n): temp=HMAC(salt,ikm); out_i=HMAC(temp,
// out_{i-1} || byte(i)).
inline std::vector<std::string> NoiseHkdf(const std::string& salt,
                                          const std::string& ikm, int n) {
  std::string temp = HmacSha256(salt, ikm);
  std::vector<std::string> outs; std::string prev;
  for (int i = 1; i <= n; i++) {
    prev = HmacSha256(temp, prev + std::string(1, (char)i));
    outs.push_back(prev);
  }
  sodium_memzero(temp.data(), temp.size());
  return outs;
}
inline bool Dh(const unsigned char sk[crypto_scalarmult_SCALARBYTES],
               const unsigned char pk[crypto_scalarmult_BYTES],
               std::string* out) {
  unsigned char shared[crypto_scalarmult_BYTES];
  if (crypto_scalarmult(shared, sk, pk)) return false;  // low-order point
  out->assign((char*)shared, sizeof shared);
  sodium_memzero(shared, sizeof shared);
  return true;
}

// ---- CipherState (ChaCha20-Poly1305, Noise nonce format) ----
struct CipherState {
  bool has_key = false;
  unsigned char key[crypto_aead_chacha20poly1305_ietf_KEYBYTES] = {0};
  uint64_t nonce = 0;
  void Init(const std::string& k) {
    memcpy(key, k.data(), sizeof key); nonce = 0; has_key = true;
  }
  void NonceBytes(unsigned char n[crypto_aead_chacha20poly1305_ietf_NPUBBYTES])
      const {
    memset(n, 0, crypto_aead_chacha20poly1305_ietf_NPUBBYTES);
    for (int i = 0; i < 8; i++)
      n[4 + i] = (unsigned char)((nonce >> (i * 8)) & 0xff);
  }
  std::string Encrypt(const std::string& ad, const std::string& pt) {
    if (!has_key) return pt;
    unsigned char n[crypto_aead_chacha20poly1305_ietf_NPUBBYTES];
    NonceBytes(n);
    std::string ct(pt.size() + crypto_aead_chacha20poly1305_ietf_ABYTES, '\0');
    unsigned long long cl = 0;
    crypto_aead_chacha20poly1305_ietf_encrypt(
        (unsigned char*)ct.data(), &cl, (const unsigned char*)pt.data(),
        pt.size(), (const unsigned char*)ad.data(), ad.size(), nullptr, n,
        key);
    ct.resize((size_t)cl); nonce++;
    return ct;
  }
  bool Decrypt(const std::string& ad, const std::string& ct,
               std::string* pt) {
    if (!has_key) { *pt = ct; return true; }
    if (ct.size() < crypto_aead_chacha20poly1305_ietf_ABYTES) return false;
    unsigned char n[crypto_aead_chacha20poly1305_ietf_NPUBBYTES];
    NonceBytes(n);
    std::string out(ct.size(), '\0'); unsigned long long pl = 0;
    int rc = crypto_aead_chacha20poly1305_ietf_decrypt(
        (unsigned char*)out.data(), &pl, nullptr,
        (const unsigned char*)ct.data(), ct.size(),
        (const unsigned char*)ad.data(), ad.size(), n, key);
    if (rc) return false;  // tamper / replay / wrong counter: fail closed
    out.resize((size_t)pl); *pt = out; nonce++;
    return true;
  }
  void Rekey() {
    if (!has_key) return;
    std::string old((char*)key, sizeof key);
    std::string fresh = NoiseHkdf(old, "map1-rekey", 1)[0];
    memcpy(key, fresh.data(), sizeof key);
    sodium_memzero(old.data(), old.size());
    sodium_memzero(fresh.data(), fresh.size());
    nonce = 0;
  }
  void Wipe() { sodium_memzero(key, sizeof key); has_key = false; }
};

// ---- SymmetricState ----
struct SymmetricState {
  std::string h, ck;
  CipherState cipher;
  void Init(const std::string& protocol, const std::string& prologue) {
    if (protocol.size() <= 32) {
      h = protocol + std::string(32 - protocol.size(), '\0');
    } else h = Sha256(protocol);
    ck = h;
    MixHash(prologue);
  }
  void MixHash(const std::string& data) { h = Sha256(h + data); }
  void MixKey(const std::string& ikm) {
    auto outs = NoiseHkdf(ck, ikm, 2);
    ck = outs[0]; cipher.Init(outs[1]);
  }
  std::string EncryptAndHash(const std::string& pt) {
    std::string ct = cipher.Encrypt(h, pt);
    MixHash(ct);
    return ct;
  }
  bool DecryptAndHash(const std::string& ct, std::string* pt) {
    if (!cipher.Decrypt(h, ct, pt)) return false;
    MixHash(ct);
    return true;
  }
  void Split(CipherState* send, CipherState* recv, bool initiator) {
    auto outs = NoiseHkdf(ck, "", 2);
    if (initiator) { send->Init(outs[0]); recv->Init(outs[1]); }
    else { recv->Init(outs[0]); send->Init(outs[1]); }
    sodium_memzero(ck.data(), ck.size());
    cipher.Wipe();
  }
};

// ---- Handshake (IK / XX) ----
struct Handshake {
  bool initiator = true;
  bool ik = true;                 // true=IK, false=XX
  bool require_pq = false;        // fail closed: PQ not implemented
  Identity me;
  bool have_remote_static = false;
  unsigned char remote_static[crypto_scalarmult_BYTES] = {0};
  std::string expected_peer_fp;   // pairing/registry expectation (optional)
  SymmetricState sym;
  int step = 0;
  unsigned char eph_sk[crypto_scalarmult_SCALARBYTES] = {0};
  unsigned char eph_pk[crypto_scalarmult_BYTES] = {0};
  unsigned char remote_eph[crypto_scalarmult_BYTES] = {0};
  std::string peer_name, peer_sign_b64, peer_fp, peer_caps;
  std::string transcript_hash;    // final h, for pairing code
  bool done = false;

  std::string Payload() const {
    return me.name + "\n" + B64(std::string((char*)me.sign_pk,
                                            sizeof me.sign_pk)) +
           "\n" + (require_pq ? "pq-required" : "classical");
  }
  bool ParsePayload(const std::string& p, std::string* why) {
    size_t a = p.find('\n'), b = p.find('\n', a + 1);
    if (a == std::string::npos || b == std::string::npos) {
      *why = "bad handshake payload"; return false; }
    peer_name = p.substr(0, a);
    peer_sign_b64 = p.substr(a + 1, b - a - 1);
    peer_caps = p.substr(b + 1);
    if (peer_name.empty() || peer_name.size() > 64) {
      *why = "bad peer name"; return false; }
    if (peer_caps == "pq-required") {
      *why = "peer requires post-quantum hybrid (" +
             std::string(kPqHybridStatus) + ")"; return false; }
    std::string sign_pk;
    if (!UnB64(peer_sign_b64, &sign_pk) ||
        sign_pk.size() != crypto_sign_PUBLICKEYBYTES) {
      *why = "bad peer signing key"; return false; }
    std::string both = sign_pk +
        std::string((char*)remote_static, sizeof remote_static);
    peer_fp = HashHex(both).substr(0, 16);
    if (!expected_peer_fp.empty() && peer_fp != expected_peer_fp) {
      *why = "peer fingerprint mismatch (possible MITM)"; return false; }
    return true;
  }
  bool Start(std::string* why) {
    if (sodium_init() < 0) { *why = "crypto init failed"; return false; }
    if (require_pq) {
      *why = "post-quantum hybrid required but " +
             std::string(kPqHybridStatus); return false; }
    std::string proto = ik ? "Noise_IK_25519_ChaChaPoly_SHA256"
                           : "Noise_XX_25519_ChaChaPoly_SHA256";
    sym.Init(proto, std::string(kVersion) + "|" + SchemaHash());
    if (ik) {
      if (initiator && !have_remote_static) {
        *why = "IK initiator must know responder static key"; return false; }
      // Pre-message: responder static is mixed into transcript.
      if (initiator) sym.MixHash(std::string((char*)remote_static,
                                             sizeof remote_static));
      else sym.MixHash(std::string((char*)me.box_pk, sizeof me.box_pk));
    }
    return true;
  }
  bool GenEph() {
    randombytes_buf(eph_sk, sizeof eph_sk);
    return crypto_scalarmult_base(eph_pk, eph_sk) == 0;
  }
  // Returns next handshake message, or "" when finished/failed.
  bool Write(std::string* out, std::string* why) {
    std::string dh, msg;
    if (ik && initiator && step == 0) {          // e, es, s, ss, payload
      if (!GenEph()) return false;
      msg.append((char*)eph_pk, sizeof eph_pk); sym.MixHash(msg);
      if (!Dh(eph_sk, remote_static, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      msg += sym.EncryptAndHash(std::string((char*)me.box_pk,
                                            sizeof me.box_pk));
      if (!Dh(me.box_sk, remote_static, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      msg += sym.EncryptAndHash(Payload());
    } else if (ik && !initiator && step == 1) {  // e, ee, se, payload
      if (!GenEph()) return false;
      msg.append((char*)eph_pk, sizeof eph_pk); sym.MixHash(msg);
      if (!Dh(eph_sk, remote_eph, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      if (!Dh(eph_sk, remote_static, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      msg += sym.EncryptAndHash(Payload());
      Finish();
    } else if (!ik && initiator && step == 0) {  // e, payload
      if (!GenEph()) return false;
      msg.append((char*)eph_pk, sizeof eph_pk); sym.MixHash(msg);
      msg += sym.EncryptAndHash(Payload());
    } else if (!ik && !initiator && step == 1) { // e, ee, s, es, payload
      if (!GenEph()) return false;
      msg.append((char*)eph_pk, sizeof eph_pk); sym.MixHash(msg);
      if (!Dh(eph_sk, remote_eph, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      msg += sym.EncryptAndHash(std::string((char*)me.box_pk,
                                            sizeof me.box_pk));
      if (!Dh(me.box_sk, remote_eph, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      msg += sym.EncryptAndHash(Payload());
    } else if (!ik && initiator && step == 2) {  // s, se, payload
      msg += sym.EncryptAndHash(std::string((char*)me.box_pk,
                                            sizeof me.box_pk));
      if (!Dh(me.box_sk, remote_eph, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      msg += sym.EncryptAndHash(Payload());
      Finish();
    } else { *why = "handshake write out of order"; return false; }
    sodium_memzero(dh.data(), dh.size());
    step++;
    *out = msg;
    return true;
  }
  bool Read(const std::string& msg, std::string* why) {
    std::string dh, pt;
    size_t at = 0;
    auto take_eph = [&]() -> bool {
      if (msg.size() < at + sizeof remote_eph) return false;
      memcpy(remote_eph, msg.data() + at, sizeof remote_eph);
      sym.MixHash(msg.substr(at, sizeof remote_eph));
      at += sizeof remote_eph; return true;
    };
    auto take_enc = [&](size_t plain_len, std::string* out) -> bool {
      size_t need = plain_len +
          (sym.cipher.has_key
               ? crypto_aead_chacha20poly1305_ietf_ABYTES : 0);
      if (msg.size() < at + need) return false;
      if (!sym.DecryptAndHash(msg.substr(at, need), out)) return false;
      at += need; return true;
    };
    auto take_static = [&]() -> bool {
      std::string s;
      if (!take_enc(sizeof remote_static, &s)) return false;
      memcpy(remote_static, s.data(), sizeof remote_static);
      have_remote_static = true; return true;
    };
    auto take_payload = [&]() -> bool {
      if (!sym.DecryptAndHash(msg.substr(at), &pt)) return false;
      at = msg.size();
      return ParsePayload(pt, why);
    };
    if (ik && !initiator && step == 0) {
      if (!take_eph()) { *why = "short handshake"; return false; }
      if (!Dh(me.box_sk, remote_eph, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      if (!take_static()) { *why = "static decrypt failed (MITM?)"; return false; }
      if (!Dh(me.box_sk, remote_static, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      if (!take_payload()) { if (why->empty()) *why = "payload decrypt failed"; return false; }
    } else if (ik && initiator && step == 1) {
      if (!take_eph()) { *why = "short handshake"; return false; }
      if (!Dh(eph_sk, remote_eph, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      if (!Dh(me.box_sk, remote_eph, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      if (!take_payload()) { if (why->empty()) *why = "payload decrypt failed"; return false; }
      Finish();
    } else if (!ik && !initiator && step == 0) {
      if (!take_eph()) { *why = "short handshake"; return false; }
      // XX msg1 payload is plaintext (no key yet) and carries no static;
      // identity is only trusted after msg2/msg3 static decryption.
      std::string p1;
      if (!sym.DecryptAndHash(msg.substr(at), &p1)) return false;
    } else if (!ik && initiator && step == 1) {
      if (!take_eph()) { *why = "short handshake"; return false; }
      if (!Dh(eph_sk, remote_eph, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      if (!take_static()) { *why = "static decrypt failed (MITM?)"; return false; }
      if (!Dh(eph_sk, remote_static, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      if (!take_payload()) { if (why->empty()) *why = "payload decrypt failed"; return false; }
    } else if (!ik && !initiator && step == 2) {
      if (!take_static()) { *why = "static decrypt failed (MITM?)"; return false; }
      if (!Dh(eph_sk, remote_static, &dh)) { *why = "DH failed"; return false; }
      sym.MixKey(dh);
      if (!take_payload()) { if (why->empty()) *why = "payload decrypt failed"; return false; }
      Finish();
    } else { *why = "handshake read out of order"; return false; }
    sodium_memzero(dh.data(), dh.size());
    step++;
    return true;
  }
  void Finish() {
    transcript_hash = Hex(sym.h);
    done = true;
    // Forward secrecy: ephemeral secret wiped once session keys split.
    sodium_memzero(eph_sk, sizeof eph_sk);
  }
  // After done: split transport keys. Call once.
  void Split(CipherState* send, CipherState* recv) {
    sym.Split(send, recv, initiator);
  }
  Peer PeerRecord() const {
    Peer p; p.name = peer_name; p.fingerprint = peer_fp;
    std::string sign_pk; UnB64(peer_sign_b64, &sign_pk);
    if (sign_pk.size() == sizeof p.sign_pk)
      memcpy(p.sign_pk, sign_pk.data(), sizeof p.sign_pk);
    memcpy(p.box_pk, remote_static, sizeof p.box_pk);
    return p;
  }
};

// ---- Transport session: frames, rekey, live revoke check ----
struct Session {
  CipherState send, recv;
  std::string peer_name, peer_fp;
  uint64_t msgs_since_rekey = 0;
  uint64_t rekey_after = 1000;   // messages per direction before rekey
  bool closed = false;
  // Frame plaintext: 1-byte kind (0=data,1=rekey) + payload.
  // Returns 1-2 wire frames (rekey frame first when threshold hit).
  std::vector<std::string> EncryptFrames(const std::string& data) {
    std::vector<std::string> frames;
    if (closed) return frames;
    if (msgs_since_rekey >= rekey_after) {
      frames.push_back(send.Encrypt("", std::string(1, '\x01')));
      send.Rekey();
      msgs_since_rekey = 0;
    }
    frames.push_back(send.Encrypt("", std::string(1, '\0') + data));
    msgs_since_rekey++;
    return frames;
  }
  // Returns false on tamper/replay/closed. Rekey frames set *was_rekey.
  bool DecryptFrame(const std::string& frame, std::string* data,
                    bool* was_rekey) {
    *was_rekey = false;
    if (closed) return false;
    std::string pt;
    if (!recv.Decrypt("", frame, &pt) || pt.empty()) return false;
    if (pt[0] == '\x01') {
      recv.Rekey();
      *was_rekey = true;
      data->clear();
      return true;
    }
    if (pt[0] != '\0') return false;
    *data = pt.substr(1);
    return true;
  }
  // Live revoke/rotate: if peer fingerprint is revoked or replaced in
  // the registry, the session closes immediately.
  bool CheckLive(const Registry& reg) {
    auto it = reg.peers.find(peer_fp);
    if (it == reg.peers.end() || it->second.revoked) {
      closed = true;
      send.Wipe(); recv.Wipe();
      return false;
    }
    return true;
  }
  void Close() { closed = true; send.Wipe(); recv.Wipe(); }
};

// ---- Pairing: QR payload + short code + ceremony ----
inline std::string PairingCode(const std::string& transcript_hash,
                               const std::string& fp_a,
                               const std::string& fp_b) {
  std::string lo = fp_a < fp_b ? fp_a : fp_b;
  std::string hi = fp_a < fp_b ? fp_b : fp_a;
  std::string h = Sha256("map1-pair|" + transcript_hash + "|" + lo + "|" + hi);
  uint32_t v = 0;
  for (int i = 0; i < 4; i++) v = (v << 8) | (unsigned char)h[i];
  char buf[16];
  snprintf(buf, sizeof buf, "%04u-%04u", (v / 10000) % 10000, v % 10000);
  return buf;
}
inline std::string QrPayload(const Identity& id) {
  // Text payload for a QR code (rendering is a UI layer; the payload
  // itself is what pairing verifies). Contains public keys only.
  return "mewpaw://pair?v=1&name=" + id.name + "&fp=" + id.Fingerprint() +
         "&sign=" + B64(std::string((char*)id.sign_pk, sizeof id.sign_pk)) +
         "&box=" + B64(std::string((char*)id.box_pk, sizeof id.box_pk));
}
inline bool ParseQrPayload(const std::string& s, Peer* out, std::string* why) {
  auto field = [&](const std::string& k, std::string* v) -> bool {
    std::string pat = k + "=";
    size_t a = s.find(pat);
    if (a == std::string::npos) return false;
    a += pat.size();
    size_t b = s.find('&', a);
    *v = s.substr(a, b == std::string::npos ? b : b - a);
    return !v->empty();
  };
  std::string name, fp, sign_b64, box_b64;
  if (s.rfind("mewpaw://pair?", 0) != 0 || !field("name", &name) ||
      !field("fp", &fp) || !field("sign", &sign_b64) ||
      !field("box", &box_b64)) {
    *why = "not a MewPaw pairing payload"; return false; }
  std::string sign_pk, box_pk;
  if (!UnB64(sign_b64, &sign_pk) ||
      sign_pk.size() != crypto_sign_PUBLICKEYBYTES ||
      !UnB64(box_b64, &box_pk) || box_pk.size() != crypto_scalarmult_BYTES) {
    *why = "pairing payload keys invalid"; return false; }
  if (HashHex(sign_pk + box_pk).substr(0, 16) != fp) {
    *why = "pairing fingerprint does not match keys (tampered QR)";
    return false; }
  out->name = name; out->fingerprint = fp; out->revoked = false;
  memcpy(out->sign_pk, sign_pk.data(), sizeof out->sign_pk);
  memcpy(out->box_pk, box_pk.data(), sizeof out->box_pk);
  return true;
}
struct PairingCeremony {
  Peer pending;
  std::string code;       // shown on both devices; owner compares
  bool confirmed = false;
  // Owner types/confirms the code seen on the other device.
  bool Confirm(const std::string& code_seen_elsewhere, Registry* reg) {
    if (code_seen_elsewhere != code) return false;
    reg->peers[pending.fingerprint] = pending;
    confirmed = true;
    return true;
  }
};

// ---- Persistence: registry + identity (secret file, 0600 POSIX) ----
inline bool SaveRegistry(const Registry& reg, const std::string& path) {
  FILE* f = fopen(path.c_str(), "w");
  if (!f) return false;
  for (auto& kv : reg.peers) {
    const Peer& p = kv.second;
    fprintf(f, "%s|%s|%s|%s|%d|%s\n", p.name.c_str(),
            p.fingerprint.c_str(),
            B64(std::string((char*)p.sign_pk, sizeof p.sign_pk)).c_str(),
            B64(std::string((char*)p.box_pk, sizeof p.box_pk)).c_str(),
            p.revoked ? 1 : 0, p.replaced_by.c_str());
  }
  return fclose(f) == 0;
}
inline bool LoadRegistry(const std::string& path, Registry* reg) {
  FILE* f = fopen(path.c_str(), "r");
  if (!f) return false;
  char line[4096];
  while (fgets(line, sizeof line, f)) {
    std::string s(line);
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
    if (s.empty()) continue;
    std::vector<std::string> parts; size_t at = 0;
    while (true) {
      size_t bar = s.find('|', at);
      parts.push_back(s.substr(at, bar == std::string::npos ? bar : bar - at));
      if (bar == std::string::npos) break;
      at = bar + 1;
    }
    if (parts.size() != 6) { fclose(f); return false; }
    Peer p; p.name = parts[0]; p.fingerprint = parts[1];
    std::string sign_pk, box_pk;
    if (!UnB64(parts[2], &sign_pk) ||
        sign_pk.size() != sizeof p.sign_pk ||
        !UnB64(parts[3], &box_pk) || box_pk.size() != sizeof p.box_pk ||
        HashHex(sign_pk + box_pk).substr(0, 16) != p.fingerprint) {
      fclose(f); return false;  // tampered registry fails closed
    }
    memcpy(p.sign_pk, sign_pk.data(), sizeof p.sign_pk);
    memcpy(p.box_pk, box_pk.data(), sizeof p.box_pk);
    p.revoked = parts[4] == "1";
    p.replaced_by = parts[5];
    reg->peers[p.fingerprint] = p;
  }
  fclose(f);
  return true;
}
// Identity secret keys: file must stay private (0600 on POSIX;
// on Windows it relies on the user profile ACL - labelled limit).
inline bool SaveIdentity(const Identity& id, const std::string& path) {
  FILE* f = fopen(path.c_str(), "w");
  if (!f) return false;
  fprintf(f, "%s\n%s\n%s\n%s\n%s\n", id.name.c_str(),
          B64(std::string((char*)id.sign_pk, sizeof id.sign_pk)).c_str(),
          B64(std::string((char*)id.sign_sk, sizeof id.sign_sk)).c_str(),
          B64(std::string((char*)id.box_pk, sizeof id.box_pk)).c_str(),
          B64(std::string((char*)id.box_sk, sizeof id.box_sk)).c_str());
  bool ok = fclose(f) == 0;
#ifndef _WIN32
  if (ok) chmod(path.c_str(), 0600);
#endif
  return ok;
}
inline bool LoadIdentity(const std::string& path, Identity* id) {
  FILE* f = fopen(path.c_str(), "r");
  if (!f) return false;
  std::vector<std::string> lines; char line[4096];
  while (fgets(line, sizeof line, f)) {
    std::string s(line);
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
    lines.push_back(s);
  }
  fclose(f);
  if (lines.size() != 5) return false;
  std::string sign_pk, sign_sk, box_pk, box_sk;
  if (!UnB64(lines[1], &sign_pk) || sign_pk.size() != sizeof id->sign_pk ||
      !UnB64(lines[2], &sign_sk) || sign_sk.size() != sizeof id->sign_sk ||
      !UnB64(lines[3], &box_pk) || box_pk.size() != sizeof id->box_pk ||
      !UnB64(lines[4], &box_sk) || box_sk.size() != sizeof id->box_sk)
    return false;
  id->name = lines[0];
  memcpy(id->sign_pk, sign_pk.data(), sizeof id->sign_pk);
  memcpy(id->sign_sk, sign_sk.data(), sizeof id->sign_sk);
  memcpy(id->box_pk, box_pk.data(), sizeof id->box_pk);
  memcpy(id->box_sk, box_sk.data(), sizeof id->box_sk);
  return true;
}

// ---- Plain-English transcript ----
struct Transcript {
  std::vector<std::string> lines;
  void Event(const std::string& s) { lines.push_back(s); }
  void MessageLine(const Message& m) {
    std::string r;
    if (Render(m, &r)) lines.push_back(r);
    else lines.push_back("[quarantined message from " + m.from + "]");
  }
  std::string Text() const {
    std::string o;
    for (auto& l : lines) o += l + "\n";
    return o;
  }
};

// ---- Local TCP transport (loopback demo; length-prefixed frames) ----
#ifdef _WIN32
using Socket = SOCKET;
inline const Socket kBadSocket = INVALID_SOCKET;
inline void CloseSocket(Socket s) { closesocket(s); }
inline bool SocketsInit() {
  WSADATA w; return WSAStartup(MAKEWORD(2, 2), &w) == 0;
}
#else
using Socket = int;
inline const Socket kBadSocket = -1;
inline void CloseSocket(Socket s) { close(s); }
inline bool SocketsInit() { return true; }
#endif
inline bool SendAll(Socket s, const std::string& data) {
  size_t sent = 0;
  while (sent < data.size()) {
    int n = (int)send(s, data.data() + sent, (int)(data.size() - sent), 0);
    if (n <= 0) return false;
    sent += (size_t)n;
  }
  return true;
}
inline bool RecvAll(Socket s, size_t want, std::string* out) {
  out->assign(want, '\0'); size_t got = 0;
  while (got < want) {
    int n = (int)recv(s, out->data() + got, (int)(want - got), 0);
    if (n <= 0) return false;
    got += (size_t)n;
  }
  return true;
}
inline bool SendFrame(Socket s, const std::string& frame) {
  if (frame.size() > 1024 * 1024) return false;
  uint32_t len = htonl((uint32_t)frame.size());
  return SendAll(s, std::string((char*)&len, 4)) && SendAll(s, frame);
}
inline bool RecvFrame(Socket s, std::string* frame) {
  std::string hdr;
  if (!RecvAll(s, 4, &hdr)) return false;
  uint32_t len = 0; memcpy(&len, hdr.data(), 4); len = ntohl(len);
  if (len > 1024 * 1024) return false;  // oversize frame refused
  return RecvAll(s, len, frame);
}
inline Socket TcpListenLoopback(int* port_out) {
  Socket s = socket(AF_INET, SOCK_STREAM, 0);
  if (s == kBadSocket) return kBadSocket;
  sockaddr_in addr{}; addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = 0;  // ephemeral
  if (bind(s, (sockaddr*)&addr, sizeof addr) || listen(s, 1)) {
    CloseSocket(s); return kBadSocket; }
#ifdef _WIN32
  int alen = sizeof addr;
#else
  socklen_t alen = sizeof addr;
#endif
  if (getsockname(s, (sockaddr*)&addr, &alen)) {
    CloseSocket(s); return kBadSocket; }
  *port_out = ntohs(addr.sin_port);
  return s;
}
inline Socket TcpConnectLoopback(int port) {
  Socket s = socket(AF_INET, SOCK_STREAM, 0);
  if (s == kBadSocket) return kBadSocket;
  sockaddr_in addr{}; addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  addr.sin_port = htons((uint16_t)port);
  if (connect(s, (sockaddr*)&addr, sizeof addr)) {
    CloseSocket(s); return kBadSocket; }
  return s;
}
}  // namespace map
}  // namespace mewpaw
