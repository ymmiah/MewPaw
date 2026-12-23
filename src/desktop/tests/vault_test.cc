#include "../vault.h"
#include "../filterlist.h"
#include <cassert>
#include <cstdio>
int main() {
  int n = 0;
  auto check = [&](bool ok) { assert(ok); n++; };
  check(mewpaw::Vault::InitCrypto());
  mewpaw::Vault v;
  std::string blob, why;
  check(!v.Create("short", &blob, &why));
  check(v.Create("correct horse battery", &blob, &why));
  check(blob.rfind("MEWPAWVAULT1", 0) == 0);
  mewpaw::VaultEntry e;
  e.title = "Mail"; e.site = "mail.example.com";
  e.username = "yasin@example.com"; e.password = "s3cret!\twith\ttabs";
  std::string id = v.Add(e, 123);
  mewpaw::VaultEntry pk;
  pk.type = "passkey"; pk.title = "Bank passkey";
  pk.site = "bank.example.com"; pk.username = "yasin";
  v.Add(pk, 124);
  check(v.Serialize(&blob, &why));
  check(blob.find("s3cret") == std::string::npos);  // encrypted at rest
  check(blob.find("yasin@example.com") == std::string::npos);
  v.Lock();
  check(!v.unlocked && v.entries.empty());
  mewpaw::Vault v2;
  check(!v2.Unlock("wrong password here", blob, &why));
  check(!v2.unlocked);
  check(v2.Unlock("correct horse battery", blob, &why));
  check(v2.entries.size() == 2);
  check(v2.Find(id)->password == "s3cret!\twith\ttabs");
  check(v2.Delete(id) && v2.entries.size() == 1);
  // Tamper: flip a ciphertext character -> unlock must fail.
  std::string bad = blob;
  size_t p = bad.find("ct=");
  bad[p + 10] = bad[p + 10] == 'A' ? 'B' : 'A';
  mewpaw::Vault v3;
  check(!v3.Unlock("correct horse battery", bad, &why));
  // Generator.
  std::string g1 = mewpaw::Vault::GeneratePassword(24);
  check(g1.size() == 24 && g1 != mewpaw::Vault::GeneratePassword(24));
  // Updater: sign a manifest, verify, tamper, reject.
  unsigned char pk2[crypto_sign_PUBLICKEYBYTES];
  unsigned char sk[crypto_sign_SECRETKEYBYTES];
  crypto_sign_keypair(pk2, sk);
  mewpaw::UpdateManifest m;
  m.version = "0.2.0"; m.url = "https://example.com/mewpaw.zip";
  m.sha256 = mewpaw::Sha256Hex("payload");
  std::string text = mewpaw::ManifestSignedText(m);
  unsigned char sig[crypto_sign_BYTES];
  crypto_sign_detached(sig, nullptr,
      reinterpret_cast<const unsigned char*>(text.data()), text.size(), sk);
  m.signature = mewpaw::B64(sig, sizeof sig);
  std::string pub = mewpaw::B64(pk2, sizeof pk2);
  check(mewpaw::VerifyManifest(m, pub, &why));
  check(!mewpaw::VerifyManifest(m, "", &why));  // no pinned key = refuse
  // Pinned production key: valid 32-byte key; a manifest signed by
  // any other key (like the test key above) must be refused.
  std::string pinned_raw;
  check(mewpaw::UnB64(mewpaw::kPinnedUpdatePubkey, &pinned_raw));
  check(pinned_raw.size() == crypto_sign_PUBLICKEYBYTES);
  check(!mewpaw::VerifyManifest(m, mewpaw::kPinnedUpdatePubkey, &why));
  mewpaw::UpdateManifest evil = m;
  evil.url = "https://evil.example.com/mewpaw.zip";
  check(!mewpaw::VerifyManifest(evil, pub, &why));
  std::string json = "{\"version\":\"0.2.0\",\"url\":\"" + m.url +
      "\",\"sha256\":\"" + m.sha256 + "\",\"notes\":\"Fixes\",\"signature\":\"" +
      m.signature + "\"}";
  mewpaw::UpdateManifest parsed;
  check(mewpaw::ParseManifest(json, &parsed) && parsed.version == "0.2.0");
  check(mewpaw::CompareVersions("0.2.0", "0.1.9") > 0);
  check(mewpaw::CompareVersions("1.0.0", "1.0.0") == 0);
  check(mewpaw::CompareVersions("0.9.9", "1.0.0") < 0);
  // D10: hostile headers refused before KDF/allocation.
  auto with_field = [](std::string b, const char* k,
                       const std::string& val) {
    std::string key = std::string("\n") + k + "=";
    size_t p = b.find(key) + key.size();
    size_t e = b.find('\n', p);
    return b.replace(p, e - p, val);
  };
  mewpaw::Vault vh;
  check(!vh.Unlock("correct horse battery",
                   with_field(blob, "ops", "10"), &why));
  check(!vh.Unlock("correct horse battery",
                   with_field(blob, "mem", "1073741824"), &why));
  check(!vh.Unlock("correct horse battery",
                   with_field(blob, "ops", "4"), &why));
  check(!vh.Unlock("correct horse battery",
                   with_field(with_field(blob, "ops", "4"),
                              "mem", "268435456"), &why));
  check(!vh.Unlock("correct horse battery",
                   with_field(blob, "ops", "2abc"), &why));
  check(!vh.Unlock("correct horse battery",
                   with_field(blob, "mem", "-1"), &why));
  check(!vh.Unlock("correct horse battery",
                   with_field(blob, "ct",
                              std::string(20 * 1024 * 1024, 'A')), &why));
  check(!vh.Unlock("correct horse battery",
                   blob + std::string(17 * 1024 * 1024, 'x'), &why));
  check(!vh.unlocked);
  printf("vault+updater: %d/%d passed\n", n, n);
}
