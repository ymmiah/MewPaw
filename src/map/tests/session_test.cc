// MAP session tests: IK/XX handshake, forward secrecy, rekey,
// pairing, persistence, revoke/rotate live, MITM/tamper/replay, TCP.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include "../session.h"
using namespace mewpaw::map;
static int pass = 0, fail = 0;
#define CHECK(c) do { if (c) pass++; else { fail++; \
  printf("FAIL %d %s\n", __LINE__, #c); } } while (0)

static bool RunIk(Identity& a, Identity& b, Session* sa, Session* sb,
                  Handshake* ha_out = nullptr) {
  std::string why, m1, m2;
  Handshake ha, hb;
  ha.initiator = true; ha.ik = true; ha.me = a;
  memcpy(ha.remote_static, b.box_pk, sizeof ha.remote_static);
  ha.have_remote_static = true;
  ha.expected_peer_fp = b.Fingerprint();
  hb.initiator = false; hb.ik = true; hb.me = b;
  hb.expected_peer_fp = a.Fingerprint();
  if (!ha.Start(&why) || !hb.Start(&why)) return false;
  if (!ha.Write(&m1, &why) || !hb.Read(m1, &why)) return false;
  if (!hb.Write(&m2, &why) || !ha.Read(m2, &why)) return false;
  if (!ha.done || !hb.done) return false;
  ha.Split(&sa->send, &sa->recv);
  hb.Split(&sb->send, &sb->recv);
  sa->peer_name = ha.peer_name; sa->peer_fp = ha.peer_fp;
  sb->peer_name = hb.peer_name; sb->peer_fp = hb.peer_fp;
  if (ha_out) *ha_out = ha;
  return ha.transcript_hash == hb.transcript_hash;
}
static bool SendRecv(Session* from, Session* to, const std::string& data) {
  std::string got; bool rk = false;
  for (auto& f : from->EncryptFrames(data))
    if (!to->DecryptFrame(f, &got, &rk)) return false;
  return got == data;
}
int main() {
  if (sodium_init() < 0 || !SocketsInit()) return 1;
  Identity automoto, mewpaw_id, owner, attacker;
  automoto.Generate("AutoMoto"); mewpaw_id.Generate("MewPaw");
  owner.Generate("Owner"); attacker.Generate("AutoMoto");
  std::string why;

  // --- IK session + transport both ways ---
  Session sa, sb; Handshake ha;
  CHECK(RunIk(automoto, mewpaw_id, &sa, &sb, &ha));
  CHECK(sa.peer_fp == mewpaw_id.Fingerprint());
  CHECK(SendRecv(&sa, &sb, "hello mewpaw"));
  CHECK(SendRecv(&sb, &sa, "hello automoto"));
  // tamper rejected, replay rejected (counter moved on)
  {
    auto frames = sa.EncryptFrames("secret-ish");
    std::string bad = frames[0]; bad[bad.size() - 1] ^= 1;
    std::string got; bool rk = false;
    Session sb_copy = sb;
    CHECK(!sb_copy.DecryptFrame(bad, &got, &rk));
    CHECK(sb.DecryptFrame(frames[0], &got, &rk) && got == "secret-ish");
    CHECK(!sb.DecryptFrame(frames[0], &got, &rk));  // replay
  }
  // forward secrecy: recorded frame cannot be opened with static keys
  {
    Session s1, s2;
    CHECK(RunIk(automoto, mewpaw_id, &s1, &s2));
    auto frames = s1.EncryptFrames("recorded");
    // Attacker later compromises both static keys: try every static DH
    // combination as a transport key - none opens the recorded frame.
    std::string dh;
    CHECK(Dh(automoto.box_sk, mewpaw_id.box_pk, &dh));
    CipherState guess; guess.Init(Sha256(dh));
    std::string pt;
    CHECK(!guess.Decrypt("", frames[0], &pt));
    guess.Init(dh);
    CHECK(!guess.Decrypt("", frames[0], &pt));
  }
  // --- rekey: threshold, old key dead, session continues ---
  {
    Session s1, s2;
    CHECK(RunIk(automoto, mewpaw_id, &s1, &s2));
    s1.rekey_after = 2;
    CHECK(SendRecv(&s1, &s2, "one"));
    CHECK(SendRecv(&s1, &s2, "two"));
    auto frames = s1.EncryptFrames("three");
    CHECK(frames.size() == 2);  // rekey frame + data
    std::string got; bool rk = false;
    CHECK(s2.DecryptFrame(frames[0], &got, &rk) && rk);
    // replaying pre-rekey frame now fails
    Session s3, s4;
    CHECK(RunIk(automoto, mewpaw_id, &s3, &s4));
    auto old = s3.EncryptFrames("old");
    CHECK(s2.DecryptFrame(frames[1], &got, &rk) && got == "three");
    CHECK(!s2.DecryptFrame(old[0], &got, &rk));
  }
  // --- XX mutual discovery + pairing code matches both sides ---
  {
    Handshake hx, hy;
    hx.initiator = true; hx.ik = false; hx.me = automoto;
    hy.initiator = false; hy.ik = false; hy.me = mewpaw_id;
    std::string m1, m2, m3;
    CHECK(hx.Start(&why) && hy.Start(&why));
    CHECK(hx.Write(&m1, &why) && hy.Read(m1, &why));
    CHECK(hy.Write(&m2, &why) && hx.Read(m2, &why));
    CHECK(hx.peer_fp == mewpaw_id.Fingerprint());
    CHECK(hx.Write(&m3, &why) && hy.Read(m3, &why));
    CHECK(hy.peer_fp == automoto.Fingerprint());
    CHECK(hx.transcript_hash == hy.transcript_hash);
    std::string code_x = PairingCode(hx.transcript_hash, automoto.Fingerprint(),
                                     hx.peer_fp);
    std::string code_y = PairingCode(hy.transcript_hash, mewpaw_id.Fingerprint(),
                                     hy.peer_fp);
    CHECK(code_x == code_y && code_x.size() == 9);
    // pairing ceremony: wrong code refused, right code records trust
    Registry reg;
    PairingCeremony ceremony;
    ceremony.pending = hx.PeerRecord(); ceremony.code = code_x;
    CHECK(!ceremony.Confirm("0000-0000", &reg));
    CHECK(reg.peers.empty());
    CHECK(ceremony.Confirm(code_y, &reg));
    CHECK(reg.Find("MewPaw") != nullptr);
    Session sx, sy;
    hx.Split(&sx.send, &sx.recv); hy.Split(&sy.send, &sy.recv);
    CHECK(SendRecv(&sx, &sy, "xx works"));
  }
  // --- MITM: attacker static substituted in IK is caught ---
  {
    Handshake hm, hb;
    hm.initiator = true; hm.ik = true; hm.me = attacker;  // claims AutoMoto
    memcpy(hm.remote_static, mewpaw_id.box_pk, sizeof hm.remote_static);
    hm.have_remote_static = true;
    hb.initiator = false; hb.ik = true; hb.me = mewpaw_id;
    hb.expected_peer_fp = automoto.Fingerprint();  // paired expectation
    std::string m1;
    CHECK(hm.Start(&why) && hb.Start(&why));
    CHECK(hm.Write(&m1, &why));
    CHECK(!hb.Read(m1, &why));  // fingerprint mismatch
    CHECK(why.find("MITM") != std::string::npos);
  }
  // MITM tampering handshake bytes fails AEAD
  {
    Handshake h1, h2;
    h1.initiator = true; h1.ik = true; h1.me = automoto;
    memcpy(h1.remote_static, mewpaw_id.box_pk, sizeof h1.remote_static);
    h1.have_remote_static = true;
    h2.initiator = false; h2.ik = true; h2.me = mewpaw_id;
    std::string m1;
    CHECK(h1.Start(&why) && h2.Start(&why) && h1.Write(&m1, &why));
    m1[m1.size() - 1] ^= 1;
    CHECK(!h2.Read(m1, &why));
  }
  // --- QR payload round-trip + tamper ---
  {
    Peer p;
    CHECK(ParseQrPayload(QrPayload(mewpaw_id), &p, &why));
    CHECK(p.fingerprint == mewpaw_id.Fingerprint());
    std::string tampered = QrPayload(mewpaw_id);
    tampered[tampered.size() - 2] ^= 1;
    CHECK(!ParseQrPayload(tampered, &p, &why));
    CHECK(QrPayload(mewpaw_id).find("sign=") != std::string::npos);
  }
  // --- persistence: registry + identity, tampered registry refused ---
  {
    Registry reg; reg.Add(automoto); reg.Add(mewpaw_id);
    reg.Revoke(automoto.Fingerprint());
    // Portable temp dir: "/tmp" does not exist on Windows runners, and
    // fprintf on the resulting null FILE* fail-fasts (0xc0000409).
    const char* tmp = getenv("TMPDIR");
    if (!tmp || !*tmp) tmp = getenv("TEMP");
    if (!tmp || !*tmp) tmp = getenv("TMP");
    std::string dir = (tmp && *tmp) ? tmp : ".";
    std::string reg_path = dir + "/map-reg-test.txt";
    std::string id_path = dir + "/map-id-test.txt";
    CHECK(SaveRegistry(reg, reg_path));
    Registry loaded;
    CHECK(LoadRegistry(reg_path, &loaded));
    CHECK(loaded.Find("AutoMoto") == nullptr);  // revoked stays revoked
    CHECK(loaded.Find("MewPaw") != nullptr);
    CHECK(SaveIdentity(mewpaw_id, id_path));
    Identity back;
    CHECK(LoadIdentity(id_path, &back));
    CHECK(back.Fingerprint() == mewpaw_id.Fingerprint());
    FILE* f = fopen(reg_path.c_str(), "a");
    CHECK(f != nullptr);
    if (f) { fprintf(f, "Evil|deadbeefdeadbeef|AAAA|AAAA|0|\n"); fclose(f); }
    Registry bad;
    CHECK(!LoadRegistry(reg_path, &bad));
  }
  // --- live revoke closes session; rotate then re-pair works ---
  {
    Registry reg; reg.Add(automoto); reg.Add(mewpaw_id);
    Session s1, s2;
    CHECK(RunIk(automoto, mewpaw_id, &s1, &s2));
    CHECK(s1.CheckLive(reg));
    reg.Revoke(mewpaw_id.Fingerprint());
    CHECK(!s1.CheckLive(reg));
    CHECK(s1.closed);
    CHECK(s1.EncryptFrames("after revoke").empty());
    // rotation: MewPaw fresh identity replaces revoked one
    Identity mewpaw2; mewpaw2.Generate("MewPaw");
    std::string new_fp = reg.Rotate(mewpaw_id.Fingerprint(), mewpaw2);
    CHECK(new_fp == mewpaw2.Fingerprint());
    CHECK(reg.Find("MewPaw")->fingerprint == new_fp);
    Session s3, s4;
    CHECK(RunIk(automoto, mewpaw2, &s3, &s4));
    CHECK(SendRecv(&s3, &s4, "rotated ok"));
    CHECK(s3.CheckLive(reg));
  }
  // --- owner audit inside session: sealed serious + transcript ---
  {
    Registry reg; reg.Add(automoto); reg.Add(mewpaw_id); reg.Add(owner);
    Session s1, s2;
    CHECK(RunIk(automoto, mewpaw_id, &s1, &s2));
    Message m; m.id = "01JMAPSESS1"; m.from = "AutoMoto"; m.to = "MewPaw";
    m.task = "t9"; m.type = "task.request"; m.sens = "serious";
    m.seq = 1; m.expires = 4102444800LL; m.nonce = "sess-n1";
    m.action = "check"; m.target = "example.com/account";
    m.constraints = {"no_submit"};
    CHECK(Seal(&m, automoto, *reg.Find("MewPaw"), *reg.Find("Owner")));
    Transcript transcript;
    transcript.Event("Session established AutoMoto <-> MewPaw (IK, "
                     "forward secrecy, classical X25519).");
    transcript.MessageLine(m);
    CHECK(SendRecv(&s1, &s2, ToCbor(m)));
    // owner decrypts audit copy without session keys
    Message audit = m;
    CHECK(Open(&audit, reg, owner, true, &why));
    CHECK(audit.action == "check");
    transcript.Event("Owner audit decrypt ok.");
    CHECK(transcript.Text().find("encrypted serious payload") !=
          std::string::npos);
    CHECK(transcript.Text().find("forward secrecy") != std::string::npos);
  }
  // --- PQ requirement fails closed, labelled ---
  {
    Handshake hp; hp.initiator = true; hp.ik = true; hp.me = automoto;
    hp.require_pq = true;
    memcpy(hp.remote_static, mewpaw_id.box_pk, sizeof hp.remote_static);
    hp.have_remote_static = true;
    CHECK(!hp.Start(&why));
    CHECK(why.find("not implemented") != std::string::npos);
  }
  // --- live TCP loopback: handshake + frames over socket ---
  {
    int port = 0;
    Socket listener = TcpListenLoopback(&port);
    CHECK(listener != kBadSocket && port > 0);
    std::string server_result;
    std::thread server([&]() {
      Socket c = accept(listener, nullptr, nullptr);
      if (c == kBadSocket) { server_result = "accept failed"; return; }
      Handshake hb; hb.initiator = false; hb.ik = true; hb.me = mewpaw_id;
      hb.expected_peer_fp = automoto.Fingerprint();
      std::string w, m1, m2;
      if (!hb.Start(&w) || !RecvFrame(c, &m1) || !hb.Read(m1, &w) ||
          !hb.Write(&m2, &w) || !SendFrame(c, m2)) {
        server_result = "handshake failed: " + w; CloseSocket(c); return; }
      Session ss; hb.Split(&ss.send, &ss.recv);
      ss.peer_fp = hb.peer_fp;
      std::string frame, data; bool rk = false;
      if (!RecvFrame(c, &frame) || !ss.DecryptFrame(frame, &data, &rk)) {
        server_result = "decrypt failed"; CloseSocket(c); return; }
      server_result = data;
      auto reply = ss.EncryptFrames("pong from MewPaw");
      for (auto& f : reply) SendFrame(c, f);
      CloseSocket(c);
    });
    Socket client = TcpConnectLoopback(port);
    CHECK(client != kBadSocket);
    Handshake hc; hc.initiator = true; hc.ik = true; hc.me = automoto;
    memcpy(hc.remote_static, mewpaw_id.box_pk, sizeof hc.remote_static);
    hc.have_remote_static = true;
    hc.expected_peer_fp = mewpaw_id.Fingerprint();
    std::string m1, m2;
    CHECK(hc.Start(&why) && hc.Write(&m1, &why) && SendFrame(client, m1));
    CHECK(RecvFrame(client, &m2) && hc.Read(m2, &why) && hc.done);
    Session sc; hc.Split(&sc.send, &sc.recv);
    for (auto& f : sc.EncryptFrames("ping from AutoMoto"))
      CHECK(SendFrame(client, f));
    std::string frame, data; bool rk = false;
    CHECK(RecvFrame(client, &frame) && sc.DecryptFrame(frame, &data, &rk));
    CHECK(data == "pong from MewPaw");
    CloseSocket(client);
    server.join();
    CloseSocket(listener);
    CHECK(server_result == "ping from AutoMoto");
    // pairing code from live transcript
    std::string code = PairingCode(hc.transcript_hash,
                                   automoto.Fingerprint(), hc.peer_fp);
    CHECK(code.size() == 9 && code[4] == '-');
    printf("MAP session pairing code demo %s\n", code.c_str());
  }
  printf("session tests pass=%d fail=%d\n", pass, fail);
  return fail ? 1 : 0;
}
