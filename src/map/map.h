// Mewlith Agent Protocol (MAP) v1 - typed agent-to-agent language.
// Agents exchange typed intents, not free-text chat. Every message
// renders to plain English for the owner; serious/secret payloads are
// authenticated-encrypted (ephemeral X25519 + XChaCha20-Poly1305,
// sender Ed25519 signature) with the owner audit key always a
// recipient - encryption protects from outsiders, never from owner.
// Crypto: audited ISC-licensed library already used by vault/updater;
// hand-rolled crypto rejected. Unknown type/field = quarantine.
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <sodium.h>

namespace mewpaw {
namespace map {

inline const char* kVersion = "map/1";
inline std::string SchemaHash() {
  unsigned char h[crypto_generichash_BYTES];
  const char* s = "map/1:task.request,task.accept,task.progress,task.result,"
    "task.fail,task.cancel,info.query,info.reply,approval.request,"
    "approval.grant,approval.deny,handoff,heartbeat,error;"
    "sens=public,internal,serious,secret;fields=v,i,t,f,to,k,q,y,s,p,c,e,n";
  crypto_generichash(h, sizeof h, (const unsigned char*)s, strlen(s),
                     nullptr, 0);
  char hex[17]; sodium_bin2hex(hex, sizeof hex, h, 8);
  return hex;
}
inline bool IsType(const std::string& t) {
  static const char* k[] = {"task.request","task.accept","task.progress",
    "task.result","task.fail","task.cancel","info.query","info.reply",
    "approval.request","approval.grant","approval.deny","handoff",
    "heartbeat","error"};
  for (auto x : k) if (t == x) return true;
  return false;
}
inline int SensLevel(const std::string& s) {
  if (s == "public") return 0;
  if (s == "internal") return 1;
  if (s == "serious") return 2;
  if (s == "secret") return 3;
  return -1;
}
inline std::string B64(const std::string& s) {
  std::string o(sodium_base64_ENCODED_LEN(s.size(),
                sodium_base64_VARIANT_ORIGINAL), '\0');
  sodium_bin2base64(o.data(), o.size(),
                    (const unsigned char*)s.data(), s.size(),
                    sodium_base64_VARIANT_ORIGINAL);
  o.resize(strlen(o.c_str())); return o;
}
inline bool UnB64(const std::string& s, std::string* out) {
  std::vector<unsigned char> b(s.size() + 8); size_t n = 0;
  if (sodium_base642bin(b.data(), b.size(), s.c_str(), s.size(), nullptr,
                        &n, nullptr, sodium_base64_VARIANT_ORIGINAL)) return false;
  out->assign((char*)b.data(), n); return true;
}
inline std::string Hex(const std::string& s) {
  std::string o(s.size() * 2 + 1, '\0');
  sodium_bin2hex(o.data(), o.size(), (const unsigned char*)s.data(), s.size());
  o.resize(s.size() * 2); return o;
}
inline std::string HashHex(const std::string& s) {
  unsigned char h[crypto_generichash_BYTES];
  crypto_generichash(h, sizeof h, (const unsigned char*)s.data(), s.size(),
                     nullptr, 0);
  return Hex(std::string((char*)h, sizeof h));
}
inline std::string JsonEsc(const std::string& s) {
  std::string o;
  for (unsigned char c : s) {
    if (c == '"') o += "\\\""; else if (c == '\\') o += "\\\\";
    else if (c == '\n') o += "\\n"; else if (c == '\r') o += "\\r";
    else if (c == '\t') o += "\\t";
    else if (c < 0x20) { char b[8]; snprintf(b, 8, "\\u%04x", c); o += b; }
    else o += (char)c;
  }
  return o;
}

struct Message {
  std::string id, from, to, task, type, sens = "internal";
  long long ts = 0, seq = 0, expires = 0;
  std::string nonce;
  // Payload (schema-typed; note is data, never instruction)
  std::string action, target, note, result;
  long long amount_pence = -1;
  std::vector<std::string> constraints;   // no_submit,no_pay,...
  std::vector<std::string> allowed_hosts;
  // Envelope (serious/secret): payload fields moved into ciphertext
  bool encrypted = false;
  std::string cipher_b64, sig_b64, eph_b64;
  std::string wrap_to_b64, wrap_owner_b64;  // wrapped payload key
  bool Valid(std::string* why) const {
    if (!IsType(type)) { *why = "unknown type (quarantined)"; return false; }
    if (SensLevel(sens) < 0) { *why = "unknown sensitivity"; return false; }
    if (id.empty() || from.empty() || to.empty() || nonce.empty()) {
      *why = "missing id/from/to/nonce"; return false; }
    if (SensLevel(sens) >= 2 && !encrypted) {
      *why = "serious/secret payload must be encrypted"; return false; }
    return true;
  }
  std::string PayloadJson() const {
    std::string o = "{\"a\":\"" + JsonEsc(action) + "\",\"g\":\"" +
      JsonEsc(target) + "\",\"n\":\"" + JsonEsc(note) + "\",\"r\":\"" +
      JsonEsc(result) + "\"";
    if (amount_pence >= 0) o += ",\"m\":" + std::to_string(amount_pence);
    return o + "}";
  }
  std::string Header() const {  // signed / associated data
    std::string o = std::string(kVersion) + "|" + SchemaHash() + "|" + id +
      "|" + from + "|" + to + "|" + task + "|" + std::to_string(seq) +
      "|" + type + "|" + sens + "|" + std::to_string(expires) + "|" + nonce;
    for (auto& c : constraints) o += "|c:" + c;
    for (auto& h : allowed_hosts) o += "|h:" + h;
    return o;
  }
  // Compact JSON twin (model context / debug): short keys.
  std::string ToJson() const {
    std::string o = "{\"v\":1,\"i\":\"" + JsonEsc(id) + "\",\"t\":" +
      std::to_string(ts) + ",\"f\":\"" + JsonEsc(from) + "\",\"to\":\"" +
      JsonEsc(to) + "\",\"k\":\"" + JsonEsc(task) + "\",\"q\":" +
      std::to_string(seq) + ",\"y\":\"" + JsonEsc(type) + "\",\"s\":\"" +
      sens + "\",\"e\":" + std::to_string(expires) + ",\"n\":\"" +
      JsonEsc(nonce) + "\"";
    if (!constraints.empty()) {
      o += ",\"c\":["; bool first = true;
      for (auto& c : constraints) { if (!first) o += ","; first = false;
        o += "\"" + JsonEsc(c) + "\""; } o += "]";
    }
    if (!allowed_hosts.empty()) {
      o += ",\"h\":["; bool first = true;
      for (auto& h : allowed_hosts) { if (!first) o += ","; first = false;
        o += "\"" + JsonEsc(h) + "\""; } o += "]";
    }
    if (encrypted) {
      o += ",\"x\":{\"ct\":\"" + cipher_b64 + "\",\"sg\":\"" + sig_b64 +
           "\",\"ep\":\"" + eph_b64 + "\",\"w\":\"" + wrap_to_b64 +
           "\",\"wo\":\"" + wrap_owner_b64 + "\"}";
    } else {
      o += ",\"p\":" + PayloadJson();
    }
    return o + "}";
  }
  std::string Hash() const { return HashHex(Header() + "|" +
      (encrypted ? cipher_b64 : PayloadJson())); }
  bool Consequential() const {
    static const char* k[] = {"submit","pay","send","delete","upload",
                              "spend","share-secret"};
    for (auto x : k) if (action == x) return true;
    return amount_pence > 0;
  }
};

// ---- Deterministic CBOR (RFC 8949 subset: uint/int/text/array/map) ----
inline void CborHead(std::string* o, int major, unsigned long long v) {
  unsigned char mt = (unsigned char)(major << 5);
  if (v < 24) o->push_back((char)(mt | v));
  else if (v < 256) { o->push_back((char)(mt | 24)); o->push_back((char)v); }
  else if (v < 65536) { o->push_back((char)(mt | 25));
    o->push_back((char)(v >> 8)); o->push_back((char)v); }
  else { o->push_back((char)(mt | 27));
    for (int i = 7; i >= 0; i--) o->push_back((char)(v >> (i * 8))); }
}
inline void CborText(std::string* o, const std::string& s) {
  CborHead(o, 3, s.size()); *o += s;
}
inline void CborInt(std::string* o, long long v) {
  if (v >= 0) CborHead(o, 0, (unsigned long long)v);
  else CborHead(o, 1, (unsigned long long)(-1 - v));
}
inline std::string ToCbor(const Message& m) {
  // Integer keys, ascending (deterministic): 0 v,1 id,2 ts,3 from,4 to,
  // 5 task,6 seq,7 type,8 sens,9 expires,10 nonce,11 constraints,
  // 12 hosts,13 payload-json-or-cipher-json
  std::string o; CborHead(&o, 5, 14);
  CborInt(&o, 0); CborInt(&o, 1);
  CborInt(&o, 1); CborText(&o, m.id);
  CborInt(&o, 2); CborInt(&o, m.ts);
  CborInt(&o, 3); CborText(&o, m.from);
  CborInt(&o, 4); CborText(&o, m.to);
  CborInt(&o, 5); CborText(&o, m.task);
  CborInt(&o, 6); CborInt(&o, m.seq);
  CborInt(&o, 7); CborText(&o, m.type);
  CborInt(&o, 8); CborText(&o, m.sens);
  CborInt(&o, 9); CborInt(&o, m.expires);
  CborInt(&o, 10); CborText(&o, m.nonce);
  CborInt(&o, 11); CborHead(&o, 4, m.constraints.size());
  for (auto& c : m.constraints) CborText(&o, c);
  CborInt(&o, 12); CborHead(&o, 4, m.allowed_hosts.size());
  for (auto& h : m.allowed_hosts) CborText(&o, h);
  CborInt(&o, 13);
  if (m.encrypted) CborText(&o, "x:" + m.cipher_b64 + "." + m.sig_b64 +
      "." + m.eph_b64 + "." + m.wrap_to_b64 + "." + m.wrap_owner_b64);
  else CborText(&o, "p:" + m.PayloadJson());
  return o;
}
struct CborReader {
  const unsigned char* p; size_t n, at = 0;
  bool Head(int* major, unsigned long long* v) {
    if (at >= n) return false;
    unsigned char b = p[at++]; *major = b >> 5; int ai = b & 31;
    if (ai < 24) { *v = ai; return true; }
    int bytes = ai == 24 ? 1 : ai == 25 ? 2 : ai == 27 ? 8 : -1;
    if (bytes < 0 || at + (size_t)bytes > n) return false;
    *v = 0; for (int i = 0; i < bytes; i++) *v = (*v << 8) | p[at++];
    return true;
  }
  bool Int(long long* out) { int mj; unsigned long long v;
    if (!Head(&mj, &v)) return false;
    if (mj == 0) { *out = (long long)v; return true; }
    if (mj == 1) { *out = -1 - (long long)v; return true; } return false; }
  bool Text(std::string* out) { int mj; unsigned long long v;
    if (!Head(&mj, &v) || mj != 3 || at + v > n) return false;
    out->assign((char*)p + at, (size_t)v); at += (size_t)v; return true; }
};
// Strict compact-JSON payload field extraction (our own rendering).
inline bool JsonField(const std::string& j, const std::string& key,
                      std::string* out) {
  std::string pat = "\"" + key + "\":\"";
  size_t s = j.find(pat); if (s == std::string::npos) return false;
  s += pat.size(); std::string o;
  for (size_t i = s; i < j.size(); i++) {
    if (j[i] == '\\' && i + 1 < j.size()) {
      char c = j[++i];
      o += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
    } else if (j[i] == '"') { *out = o; return true; }
    else o += j[i];
  }
  return false;
}
inline bool ParsePayload(const std::string& j, Message* m) {
  if (!JsonField(j, "a", &m->action) || !JsonField(j, "g", &m->target) ||
      !JsonField(j, "n", &m->note) || !JsonField(j, "r", &m->result))
    return false;
  size_t s = j.find("\"m\":");
  if (s != std::string::npos) m->amount_pence = atoll(j.c_str() + s + 4);
  return true;
}
inline bool FromCbor(const std::string& wire, Message* m, std::string* why) {
  CborReader r{(const unsigned char*)wire.data(), wire.size(), 0};
  int mj; unsigned long long count;
  if (!r.Head(&mj, &count) || mj != 5) { *why = "not a CBOR map"; return false; }
  for (unsigned long long i = 0; i < count; i++) {
    long long key; if (!r.Int(&key)) { *why = "bad key"; return false; }
    switch (key) {
      case 0: { long long v; if (!r.Int(&v) || v != 1) {
        *why = "unsupported MAP version"; return false; } break; }
      case 1: if (!r.Text(&m->id)) return false; break;
      case 2: if (!r.Int(&m->ts)) return false; break;
      case 3: if (!r.Text(&m->from)) return false; break;
      case 4: if (!r.Text(&m->to)) return false; break;
      case 5: if (!r.Text(&m->task)) return false; break;
      case 6: if (!r.Int(&m->seq)) return false; break;
      case 7: if (!r.Text(&m->type)) return false; break;
      case 8: if (!r.Text(&m->sens)) return false; break;
      case 9: if (!r.Int(&m->expires)) return false; break;
      case 10: if (!r.Text(&m->nonce)) return false; break;
      case 11: case 12: {
        int am; unsigned long long an;
        if (!r.Head(&am, &an) || am != 4 || an > 64) return false;
        for (unsigned long long j = 0; j < an; j++) {
          std::string s; if (!r.Text(&s)) return false;
          (key == 11 ? m->constraints : m->allowed_hosts).push_back(s);
        } break; }
      case 13: { std::string s; if (!r.Text(&s)) return false;
        if (s.rfind("p:", 0) == 0) {
          if (!ParsePayload(s.substr(2), m)) { *why = "bad payload"; return false; }
        } else if (s.rfind("x:", 0) == 0) {
          m->encrypted = true;
          std::string rest = s.substr(2); size_t a = 0;
          std::string* f[5] = {&m->cipher_b64, &m->sig_b64, &m->eph_b64,
                               &m->wrap_to_b64, &m->wrap_owner_b64};
          for (int j = 0; j < 5; j++) {
            size_t d = rest.find('.', a);
            if (j < 4 && d == std::string::npos) return false;
            *f[j] = rest.substr(a, d == std::string::npos ? d : d - a);
            a = d + 1;
          }
        } else { *why = "unknown payload kind (quarantined)"; return false; }
        break; }
      default: *why = "unknown field (quarantined)"; return false;
    }
  }
  if (r.at != r.n) { *why = "trailing bytes (quarantined)"; return false; }
  return m->Valid(why);
}
// Strict compact JSON parse: unknown top-level key = quarantine.
inline bool FromJson(const std::string& j, Message* m, std::string* why) {
  static const char* kKeys[] = {"v","i","t","f","to","k","q","y","s","e",
                                "n","c","h","p","x"};
  // scan depth-1 keys
  int depth = 0; bool in_str = false;
  for (size_t i = 0; i < j.size(); i++) {
    char c = j[i];
    if (in_str) { if (c == '\\') i++; else if (c == '"') in_str = false; continue; }
    if (c == '"') {
      if (depth == 1 && j.find('"', i + 1) != std::string::npos &&
          j[j.find('"', i + 1) + 1] == ':') {
        size_t e = j.find('"', i + 1);
        if (e == std::string::npos) return false;
        std::string key = j.substr(i + 1, e - i - 1);
        bool ok = false; for (auto k : kKeys) if (key == k) ok = true;
        if (!ok) { *why = "unknown field " + key + " (quarantined)"; return false; }
        i = e; continue;
      }
      in_str = true;
    } else if (c == '{' || c == '[') depth++;
    else if (c == '}' || c == ']') depth--;
  }
  if (j.find("\"v\":1") == std::string::npos) {
    *why = "unsupported MAP version"; return false; }
  JsonField(j, "i", &m->id); JsonField(j, "f", &m->from);
  JsonField(j, "to", &m->to); JsonField(j, "k", &m->task);
  JsonField(j, "y", &m->type); JsonField(j, "s", &m->sens);
  JsonField(j, "n", &m->nonce);
  auto num = [&](const char* k, long long* o) {
    std::string p = std::string("\"") + k + "\":";
    size_t s = j.find(p); if (s != std::string::npos) *o = atoll(j.c_str() + s + p.size());
  };
  num("t", &m->ts); num("q", &m->seq); num("e", &m->expires);
  size_t ps = j.find("\"p\":{");
  if (ps != std::string::npos) {
    if (!ParsePayload(j.substr(ps + 4), m)) { *why = "bad payload"; return false; }
  } else if (j.find("\"x\":{") != std::string::npos) {
    m->encrypted = true;
    JsonField(j, "ct", &m->cipher_b64); JsonField(j, "sg", &m->sig_b64);
    JsonField(j, "ep", &m->eph_b64); JsonField(j, "w", &m->wrap_to_b64);
    JsonField(j, "wo", &m->wrap_owner_b64);
  }
  // constraints/hosts arrays (simple string list scan)
  auto arr = [&](const char* k, std::vector<std::string>* o) {
    std::string p = std::string("\"") + k + "\":[";
    size_t s = j.find(p); if (s == std::string::npos) return;
    s += p.size();
    while (s < j.size() && j[s] != ']') {
      if (j[s] == '"') { size_t e = j.find('"', s + 1);
        if (e == std::string::npos) return;
        o->push_back(j.substr(s + 1, e - s - 1)); s = e; }
      s++;
    }
  };
  arr("c", &m->constraints); arr("h", &m->allowed_hosts);
  return m->Valid(why);
}

// ---- Plain-English audit renderer (every type; fail = quarantine) ----
inline bool Render(const Message& m, std::string* out) {
  if (!IsType(m.type)) return false;
  std::string verb;
  if (m.type == "task.request") verb = "asked";
  else if (m.type == "task.accept") verb = "accepted task from";
  else if (m.type == "task.progress") verb = "reported progress to";
  else if (m.type == "task.result") verb = "sent result to";
  else if (m.type == "task.fail") verb = "reported failure to";
  else if (m.type == "task.cancel") verb = "cancelled task with";
  else if (m.type == "info.query") verb = "asked for information from";
  else if (m.type == "info.reply") verb = "replied with information to";
  else if (m.type == "approval.request") verb = "requested approval from";
  else if (m.type == "approval.grant") verb = "granted approval to";
  else if (m.type == "approval.deny") verb = "denied approval to";
  else if (m.type == "handoff") verb = "handed off to";
  else if (m.type == "heartbeat") verb = "sent heartbeat to";
  else verb = "sent error to";
  std::string o = m.from + " " + verb + " " + m.to;
  if (m.encrypted) o += ": [encrypted " + m.sens + " payload - owner can decrypt]";
  else {
    if (!m.action.empty()) o += ": " + m.action;
    if (!m.target.empty()) o += " " + m.target;
    if (!m.result.empty()) o += " - " + m.result;
    if (!m.note.empty()) o += " (note, treated as data: " + m.note + ")";
  }
  if (m.amount_pence > 0)
    o += ", amount £" + std::to_string(m.amount_pence / 100) + "." +
         (m.amount_pence % 100 < 10 ? "0" : "") +
         std::to_string(m.amount_pence % 100);
  for (auto& c : m.constraints) o += ", constraint: " + c;
  if (!m.allowed_hosts.empty()) {
    o += ", allowed hosts:";
    for (auto& h : m.allowed_hosts) o += " " + h;
  }
  o += ". Sensitivity: " + m.sens + ". Approval: " +
       std::string(m.Consequential() ? "required" : "not needed") + ".";
  *out = o; return true;
}

// ---- Identity, registry (rotate/revoke), envelope ----
struct Identity {
  std::string name;
  unsigned char sign_pk[crypto_sign_PUBLICKEYBYTES];
  unsigned char sign_sk[crypto_sign_SECRETKEYBYTES];
  unsigned char box_pk[crypto_scalarmult_BYTES];
  unsigned char box_sk[crypto_scalarmult_SCALARBYTES];
  bool Generate(const std::string& n) {
    name = n;
    if (crypto_sign_keypair(sign_pk, sign_sk)) return false;
    randombytes_buf(box_sk, sizeof box_sk);
    return crypto_scalarmult_base(box_pk, box_sk) == 0;
  }
  std::string Fingerprint() const {
    std::string both((char*)sign_pk, sizeof sign_pk);
    both.append((char*)box_pk, sizeof box_pk);
    return HashHex(both).substr(0, 16);
  }
  void Wipe() { sodium_memzero(sign_sk, sizeof sign_sk);
                sodium_memzero(box_sk, sizeof box_sk); }
};
struct Peer {  // public side + lifecycle
  std::string name, fingerprint, replaced_by;
  unsigned char sign_pk[crypto_sign_PUBLICKEYBYTES];
  unsigned char box_pk[crypto_scalarmult_BYTES];
  bool revoked = false;
};
struct Registry {
  std::map<std::string, Peer> peers;  // by fingerprint
  std::string Add(const Identity& id) {
    Peer p; p.name = id.name; p.fingerprint = id.Fingerprint();
    memcpy(p.sign_pk, id.sign_pk, sizeof p.sign_pk);
    memcpy(p.box_pk, id.box_pk, sizeof p.box_pk);
    peers[p.fingerprint] = p; return p.fingerprint;
  }
  bool Revoke(const std::string& fp) {
    auto it = peers.find(fp); if (it == peers.end()) return false;
    it->second.revoked = true; return true;
  }
  // Rotation: new identity replaces old; old revoked, link recorded.
  std::string Rotate(const std::string& old_fp, const Identity& fresh) {
    std::string nfp = Add(fresh);
    auto it = peers.find(old_fp);
    if (it != peers.end()) { it->second.revoked = true;
                             it->second.replaced_by = nfp; }
    return nfp;
  }
  const Peer* Find(const std::string& name, bool allow_revoked = false) const {
    for (auto& kv : peers)
      if (kv.second.name == name && (allow_revoked || !kv.second.revoked))
        return &kv.second;
    return nullptr;
  }
};
inline bool WrapKey(const unsigned char eph_sk[crypto_scalarmult_SCALARBYTES],
                    const unsigned char peer_pk[crypto_scalarmult_BYTES],
                    const std::string& payload_key, const std::string& ad,
                    std::string* wrapped_b64) {
  unsigned char shared[crypto_scalarmult_BYTES];
  if (crypto_scalarmult(shared, eph_sk, peer_pk)) return false;
  unsigned char wk[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
  crypto_generichash(wk, sizeof wk, shared, sizeof shared,
                     (const unsigned char*)"map1-wrap", 9);
  unsigned char nonce[crypto_aead_xchacha20poly1305_ietf_NPUBBYTES] = {0};
  std::string ct(payload_key.size() +
                 crypto_aead_xchacha20poly1305_ietf_ABYTES, '\0');
  unsigned long long cl = 0;
  crypto_aead_xchacha20poly1305_ietf_encrypt(
      (unsigned char*)ct.data(), &cl,
      (const unsigned char*)payload_key.data(), payload_key.size(),
      (const unsigned char*)ad.data(), ad.size(), nullptr, nonce, wk);
  ct.resize((size_t)cl);
  sodium_memzero(shared, sizeof shared); sodium_memzero(wk, sizeof wk);
  *wrapped_b64 = B64(ct); return true;
}
inline bool UnwrapKey(const Identity& me, const std::string& eph_b64,
                      const std::string& wrapped_b64, const std::string& ad,
                      std::string* payload_key) {
  std::string eph, wrapped;
  if (!UnB64(eph_b64, &eph) || eph.size() != crypto_scalarmult_BYTES ||
      !UnB64(wrapped_b64, &wrapped)) return false;
  unsigned char shared[crypto_scalarmult_BYTES];
  if (crypto_scalarmult(shared, me.box_sk,
                        (const unsigned char*)eph.data())) return false;
  unsigned char wk[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
  crypto_generichash(wk, sizeof wk, shared, sizeof shared,
                     (const unsigned char*)"map1-wrap", 9);
  unsigned char nonce[crypto_aead_xchacha20poly1305_ietf_NPUBBYTES] = {0};
  std::string pt(wrapped.size(), '\0'); unsigned long long pl = 0;
  int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(
      (unsigned char*)pt.data(), &pl, nullptr,
      (const unsigned char*)wrapped.data(), wrapped.size(),
      (const unsigned char*)ad.data(), ad.size(), nonce, wk);
  sodium_memzero(shared, sizeof shared); sodium_memzero(wk, sizeof wk);
  if (rc) return false;
  pt.resize((size_t)pl); *payload_key = pt; return true;
}
// Encrypt serious payload for recipient + owner audit key; sign envelope.
inline bool Seal(Message* m, const Identity& sender, const Peer& recipient,
                 const Peer& owner) {
  if (sodium_init() < 0) return false;
  std::string plain = m->PayloadJson(), ad = m->Header();
  unsigned char pk[crypto_aead_xchacha20poly1305_ietf_KEYBYTES];
  randombytes_buf(pk, sizeof pk);
  unsigned char nonce[crypto_aead_xchacha20poly1305_ietf_NPUBBYTES] = {0};
  std::string ct(plain.size() + crypto_aead_xchacha20poly1305_ietf_ABYTES, '\0');
  unsigned long long cl = 0;
  crypto_aead_xchacha20poly1305_ietf_encrypt(
      (unsigned char*)ct.data(), &cl, (const unsigned char*)plain.data(),
      plain.size(), (const unsigned char*)ad.data(), ad.size(), nullptr,
      nonce, pk);
  ct.resize((size_t)cl);
  unsigned char eph_sk[crypto_scalarmult_SCALARBYTES],
                eph_pk[crypto_scalarmult_BYTES];
  randombytes_buf(eph_sk, sizeof eph_sk);
  if (crypto_scalarmult_base(eph_pk, eph_sk)) return false;
  std::string key((char*)pk, sizeof pk);
  if (!WrapKey(eph_sk, recipient.box_pk, key, ad, &m->wrap_to_b64) ||
      !WrapKey(eph_sk, owner.box_pk, key, ad, &m->wrap_owner_b64))
    return false;
  m->cipher_b64 = B64(ct);
  m->eph_b64 = B64(std::string((char*)eph_pk, sizeof eph_pk));
  std::string signed_data = ad + "|" + m->cipher_b64 + "|" + m->eph_b64 +
                            "|" + m->wrap_to_b64 + "|" + m->wrap_owner_b64;
  unsigned char sig[crypto_sign_BYTES]; unsigned long long sl = 0;
  crypto_sign_detached(sig, &sl, (const unsigned char*)signed_data.data(),
                       signed_data.size(), sender.sign_sk);
  m->sig_b64 = B64(std::string((char*)sig, (size_t)sl));
  m->encrypted = true;
  // Plaintext payload fields never travel beside ciphertext.
  m->action.clear(); m->target.clear(); m->note.clear(); m->result.clear();
  m->amount_pence = -1;
  sodium_memzero(pk, sizeof pk); sodium_memzero(eph_sk, sizeof eph_sk);
  return true;
}
// Verify signature (sender must be known + not revoked), then decrypt
// as recipient (owner=true uses audit wrap). Fills payload fields.
inline bool Open(Message* m, const Registry& reg, const Identity& me,
                 bool as_owner, std::string* why) {
  const Peer* sender = reg.Find(m->from);
  if (!sender) { *why = "unknown or revoked sender"; return false; }
  std::string sig;
  if (!UnB64(m->sig_b64, &sig) || sig.size() != crypto_sign_BYTES) {
    *why = "bad signature"; return false; }
  std::string signed_data = m->Header() + "|" + m->cipher_b64 + "|" +
      m->eph_b64 + "|" + m->wrap_to_b64 + "|" + m->wrap_owner_b64;
  if (crypto_sign_verify_detached((const unsigned char*)sig.data(),
        (const unsigned char*)signed_data.data(), signed_data.size(),
        sender->sign_pk)) { *why = "signature verify failed"; return false; }
  std::string key;
  if (!UnwrapKey(me, m->eph_b64,
                 as_owner ? m->wrap_owner_b64 : m->wrap_to_b64,
                 m->Header(), &key) ||
      key.size() != crypto_aead_xchacha20poly1305_ietf_KEYBYTES) {
    *why = "key unwrap failed (wrong recipient)"; return false; }
  std::string ct;
  if (!UnB64(m->cipher_b64, &ct)) { *why = "bad ciphertext"; return false; }
  unsigned char nonce[crypto_aead_xchacha20poly1305_ietf_NPUBBYTES] = {0};
  std::string pt(ct.size(), '\0'); unsigned long long pl = 0;
  std::string ad = m->Header();
  int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(
      (unsigned char*)pt.data(), &pl, nullptr,
      (const unsigned char*)ct.data(), ct.size(),
      (const unsigned char*)ad.data(), ad.size(), nonce,
      (const unsigned char*)key.data());
  sodium_memzero(key.data(), key.size());
  if (rc) { *why = "decrypt failed (tampered or transplanted)"; return false; }
  pt.resize((size_t)pl);
  if (!ParsePayload(pt, m)) { *why = "payload schema invalid"; return false; }
  m->encrypted = false;  // locally decrypted; wire form stays sealed
  return true;
}

// ---- Approval: hash-bound, single-use, expiring ----
struct Approval {
  std::string msg_hash; long long expires = 0; bool used = false;
};
inline bool ConsumeApproval(Approval* a, const Message& m, long long now) {
  if (!a || a->used || now > a->expires || a->msg_hash != m.Hash())
    return false;
  a->used = true; return true;
}
// ---- Replay guard + hash-chained audit ----
struct ReplayGuard {
  std::map<std::string, long long> last_seq;
  std::set<std::string> ids, nonces;
  bool Check(const Message& m, long long now, std::string* why) {
    if (m.expires && now > m.expires) { *why = "expired"; return false; }
    if (ids.count(m.id)) { *why = "duplicate id (replay)"; return false; }
    if (nonces.count(m.from + "|" + m.nonce)) {
      *why = "duplicate nonce (replay)"; return false; }
    auto it = last_seq.find(m.from);
    if (it != last_seq.end() && m.seq <= it->second) {
      *why = "seq not increasing (replay)"; return false; }
    ids.insert(m.id); nonces.insert(m.from + "|" + m.nonce);
    last_seq[m.from] = m.seq; return true;
  }
};
struct AuditLog {
  std::vector<std::string> entries;  // hash|prev|rendered
  std::string Append(const Message& m) {
    std::string rendered;
    if (!Render(m, &rendered)) rendered = "[quarantined: unrenderable]";
    std::string prev = entries.empty() ? "genesis"
                                       : entries.back().substr(0, 64);
    std::string h = HashHex(prev + "|" + m.Hash() + "|" + rendered);
    entries.push_back(h + "|" + prev + "|" + rendered);
    return h;
  }
  bool Verify() const {
    std::string prev = "genesis";
    for (auto& e : entries) {
      size_t p1 = e.find('|'), p2 = e.find('|', p1 + 1);
      if (p1 == std::string::npos || p2 == std::string::npos) return false;
      if (e.substr(p1 + 1, p2 - p1 - 1) != prev) return false;
      prev = e.substr(0, p1);
    }
    return true;
  }
};
// Size benchmark vs verbose JSON / natural language (measured, honest).
struct SizeReport { size_t compact_json, cbor, verbose_json, english; };
inline SizeReport Measure(const Message& m, const std::string& english) {
  SizeReport r;
  r.compact_json = m.ToJson().size();
  r.cbor = ToCbor(m).size();
  std::string v = "{\"protocol_version\":\"map/1\",\"message_id\":\"" + m.id +
    "\",\"timestamp\":" + std::to_string(m.ts) + ",\"sender_agent\":\"" +
    m.from + "\",\"recipient_agent\":\"" + m.to + "\",\"task_id\":\"" +
    m.task + "\",\"sequence_number\":" + std::to_string(m.seq) +
    ",\"message_type\":\"" + m.type + "\",\"sensitivity_level\":\"" + m.sens +
    "\",\"expires_at\":" + std::to_string(m.expires) + ",\"nonce\":\"" +
    m.nonce + "\",\"payload\":{\"action\":\"" + m.action +
    "\",\"target\":\"" + m.target + "\",\"note\":\"" + m.note +
    "\",\"result\":\"" + m.result + "\"},\"constraints\":[";
  bool first = true;
  for (auto& c : m.constraints) { if (!first) v += ","; first = false;
    v += "\"" + c + "\""; }
  v += "]}";
  r.verbose_json = v.size();
  r.english = english.size();
  return r;
}
}  // namespace map
}  // namespace mewpaw
