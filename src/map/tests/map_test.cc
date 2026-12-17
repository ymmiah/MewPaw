// MAP v1 tests: schema, CBOR/JSON, render, crypto, approval, replay.
#include <cstdio>
#include <cstring>
#include "../map.h"
using namespace mewpaw::map;
static int pass = 0, fail = 0;
#define CHECK(c) do { if (c) pass++; else { fail++; \
  printf("FAIL %d %s\n", __LINE__, #c); } } while (0)
static Message Base() {
  Message m; m.id = "01JMAP0001"; m.from = "AutoMoto"; m.to = "MewPaw";
  m.task = "t1"; m.type = "task.request"; m.sens = "internal";
  m.ts = 1000; m.seq = 1; m.expires = 2000; m.nonce = "n1";
  m.action = "check"; m.target = "example.com/account";
  m.note = "flag mismatch over 5"; m.constraints = {"no_submit"};
  m.allowed_hosts = {"example.com"};
  return m;
}
int main() {
  if (sodium_init() < 0) return 1;
  Message m = Base(); std::string why, out;
  CHECK(m.Valid(&why));
  CHECK(Render(m, &out));
  CHECK(out.find("AutoMoto asked MewPaw") == 0);
  CHECK(out.find("no_submit") != std::string::npos);
  CHECK(out.find("Sensitivity: internal") != std::string::npos);
  // every type renders
  const char* types[] = {"task.request","task.accept","task.progress",
    "task.result","task.fail","task.cancel","info.query","info.reply",
    "approval.request","approval.grant","approval.deny","handoff",
    "heartbeat","error"};
  for (auto t : types) { Message x = Base(); x.type = t;
    CHECK(Render(x, &out)); }
  // unknown type quarantined
  Message bad = Base(); bad.type = "task.exfiltrate";
  CHECK(!bad.Valid(&why)); CHECK(!Render(bad, &out));
  // serious plaintext refused
  Message sp = Base(); sp.sens = "serious"; CHECK(!sp.Valid(&why));
  // JSON round-trip + unknown field quarantine
  Message mj; CHECK(FromJson(m.ToJson(), &mj, &why));
  CHECK(mj.action == "check" && mj.constraints.size() == 1 &&
        mj.allowed_hosts.size() == 1 && mj.seq == 1);
  Message mq; std::string evil = m.ToJson();
  evil.insert(evil.size() - 1, ",\"zz\":\"x\"");
  CHECK(!FromJson(evil, &mq, &why));
  // CBOR round-trip, deterministic, smaller than compact JSON
  std::string wire = ToCbor(m);
  CHECK(wire == ToCbor(m));
  Message mc; CHECK(FromCbor(wire, &mc, &why));
  CHECK(mc.target == m.target && mc.note == m.note && mc.type == m.type);
  CHECK(wire.size() < m.ToJson().size());
  // CBOR tamper/truncate/unknown-key quarantine
  Message mt; CHECK(!FromCbor(wire.substr(0, wire.size() - 3), &mt, &why));
  std::string unk = wire; unk[1] = 99;  // first key -> unknown
  Message mu; CHECK(!FromCbor(unk, &mu, &why));
  // identities + registry
  Identity automoto, mewpaw, owner, stranger;
  CHECK(automoto.Generate("AutoMoto")); CHECK(mewpaw.Generate("MewPaw"));
  CHECK(owner.Generate("Owner")); CHECK(stranger.Generate("Stranger"));
  Registry reg; reg.Add(automoto); reg.Add(mewpaw); reg.Add(owner);
  CHECK(automoto.Fingerprint().size() == 16);
  CHECK(reg.Find("AutoMoto") != nullptr);
  // seal serious -> recipient opens, owner audit opens, stranger fails
  Message s = Base(); s.sens = "serious"; s.action = "check";
  s.note = "invoice total secret-ish";
  CHECK(Seal(&s, automoto, *reg.Find("MewPaw"), *reg.Find("Owner")));
  CHECK(s.encrypted && s.note.empty() && s.action.empty());
  CHECK(s.ToJson().find("invoice") == std::string::npos);
  CHECK(Render(s, &out) && out.find("owner can decrypt") != std::string::npos);
  Message opened = s; CHECK(Open(&opened, reg, mewpaw, false, &why));
  CHECK(opened.note == "invoice total secret-ish");
  Message audit = s; CHECK(Open(&audit, reg, owner, true, &why));
  CHECK(audit.action == "check");
  Message wrong = s; CHECK(!Open(&wrong, reg, stranger, false, &why));
  Message wrong2 = s; CHECK(!Open(&wrong2, reg, stranger, true, &why));
  // tampered ciphertext fails (signature covers it)
  Message tam = s; tam.cipher_b64[0] = tam.cipher_b64[0] == 'A' ? 'B' : 'A';
  CHECK(!Open(&tam, reg, mewpaw, false, &why));
  // transplanted to another task fails (header bound)
  Message tr = s; tr.task = "other-task";
  CHECK(!Open(&tr, reg, mewpaw, false, &why));
  // forged sender (stranger signs as AutoMoto) fails
  Message forge = Base(); forge.sens = "secret";
  Registry reg2 = reg; reg2.Add(stranger);
  CHECK(Seal(&forge, stranger, *reg.Find("MewPaw"), *reg.Find("Owner")));
  CHECK(!Open(&forge, reg, mewpaw, false, &why));
  // encrypted CBOR/JSON round-trip then open
  Message sc; CHECK(FromCbor(ToCbor(s), &sc, &why));
  CHECK(Open(&sc, reg, mewpaw, false, &why));
  Message sj; CHECK(FromJson(s.ToJson(), &sj, &why));
  CHECK(Open(&sj, reg, owner, true, &why));
  // revoke: sender no longer trusted; rotation replaces + revokes old
  Registry reg3 = reg;
  CHECK(reg3.Revoke(automoto.Fingerprint()));
  Message rv = s; CHECK(!Open(&rv, reg3, mewpaw, false, &why));
  Identity automoto2; CHECK(automoto2.Generate("AutoMoto"));
  std::string nfp = reg3.Rotate(automoto.Fingerprint(), automoto2);
  CHECK(reg3.Find("AutoMoto") != nullptr &&
        reg3.Find("AutoMoto")->fingerprint == nfp);
  // approval hash-bound single-use expiry
  Message pay = Base(); pay.action = "pay"; pay.amount_pence = 1250;
  CHECK(pay.Consequential());
  Approval a{pay.Hash(), 2000, false};
  Message other = Base(); other.action = "pay"; other.amount_pence = 9999;
  CHECK(!ConsumeApproval(&a, other, 1500));
  CHECK(ConsumeApproval(&a, pay, 1500));
  CHECK(!ConsumeApproval(&a, pay, 1500));  // single-use
  Approval exp{pay.Hash(), 1000, false};
  CHECK(!ConsumeApproval(&exp, pay, 1500));
  // replay guard
  ReplayGuard g; Message r1 = Base();
  CHECK(g.Check(r1, 1500, &why));
  CHECK(!g.Check(r1, 1500, &why));                 // duplicate id
  Message r2 = Base(); r2.id = "id2"; r2.seq = 1; r2.nonce = "n2";
  CHECK(!g.Check(r2, 1500, &why));                 // seq replay
  Message r3 = Base(); r3.id = "id3"; r3.seq = 2;  // nonce reuse
  CHECK(!g.Check(r3, 1500, &why));
  Message r4 = Base(); r4.id = "id4"; r4.seq = 2; r4.nonce = "n4";
  r4.expires = 1200; CHECK(!g.Check(r4, 1500, &why));  // expired
  r4.expires = 2000; CHECK(g.Check(r4, 1500, &why));
  // hash-chained audit + tamper detection
  AuditLog log; log.Append(m); log.Append(s); log.Append(pay);
  CHECK(log.Verify());
  log.entries[1] = std::string(64, '0') + log.entries[1].substr(64);
  CHECK(!log.Verify());
  // size measured: compact + CBOR vs verbose; english honest
  std::string english = "AutoMoto, please ask MewPaw to open "
    "example.com/account and check the invoice total, flagging any "
    "mismatch over five pounds, and do not submit anything.";
  SizeReport sr = Measure(m, english);
  printf("MAP sizes compact=%zu cbor=%zu verbose=%zu english=%zu\n",
         sr.compact_json, sr.cbor, sr.verbose_json, sr.english);
  CHECK(sr.compact_json * 100 <= sr.verbose_json * 75);
  CHECK(sr.cbor < sr.compact_json);
  printf("MAP tests %d/%d\n", pass, pass + fail);
  return fail ? 1 : 0;
}
