#include "../uninstall.h"
#include <cassert>
#include <cstdio>
int main() {
  int n = 0;
  auto check = [&](bool ok) { assert(ok); n++; };
  // PIN off by default: empty hash verifies anything (no prompt).
  check(mewpaw::PinVerify("", ""));
  check(!mewpaw::PinValid("12"));
  check(!mewpaw::PinValid("12ab"));
  check(mewpaw::PinValid("1234"));
  std::string hash, why;
  check(!mewpaw::PinHash("12", &hash, &why));
  check(mewpaw::PinHash("2468", &hash, &why));
  check(hash.find("2468") == std::string::npos);  // hashed, not stored
  check(mewpaw::PinVerify(hash, "2468"));
  check(!mewpaw::PinVerify(hash, "0000"));        // wrong PIN blocks
  check(!mewpaw::PinVerify(hash, ""));

  mewpaw::Library lib;
  lib.AddBookmark("https://example.com/", "Example, Inc", "Work", 100);
  lib.AddBookmark("https://news.example/", "News", "Bookmarks", 101);
  lib.RecordHistory("https://example.com/", "Example", 200, false);
  std::vector<mewpaw::VaultEntry> entries;
  mewpaw::VaultEntry e;
  e.title = "Mail"; e.site = "mail.example.com";
  e.username = "yasin@example.com"; e.password = "s3cret,\"quoted\"";
  entries.push_back(e);
  mewpaw::VaultEntry pk;
  pk.type = "passkey"; pk.title = "Bank"; pk.site = "bank.example.com";
  entries.push_back(pk);

  mewpaw::BackupOptions opt;
  opt.include_passwords = true;
  opt.settings_json = "{\"theme\":\"midnight\"}\n";
  opt.vault_blob = "MEWPAWVAULT1-encrypted";
  auto files = mewpaw::BuildBackup(lib, entries, opt);
  check(files.count("bookmarks.html") &&
        files["bookmarks.html"].find("NETSCAPE-Bookmark-file-1") !=
            std::string::npos);
  check(files["bookmarks.html"].find("https://example.com/") !=
        std::string::npos);
  // Chromium CSV: exact header, quoted password, passkey skipped.
  check(files["passwords.csv"].rfind(
            "name,url,username,password,note\n", 0) == 0);
  check(files["passwords.csv"].find(
            "Mail,https://mail.example.com,yasin@example.com,"
            "\"s3cret,\"\"quoted\"\"\",") != std::string::npos);
  check(files["passwords.csv"].find("Bank") == std::string::npos);
  check(files["history.json"].find("example.com") != std::string::npos);
  check(files["bookmarks.json"].find("Work") != std::string::npos);
  check(files["settings.json"].find("midnight") != std::string::npos);
  check(files["README.txt"].find("PLAIN TEXT") != std::string::npos);
  check(files["README.txt"].find("Passwords exported: 1") !=
        std::string::npos);
  check(files["vault.mewpawvault"] == "MEWPAWVAULT1-encrypted");

  // Locked vault: no CSV, README says so.
  opt.include_passwords = false;
  auto locked = mewpaw::BuildBackup(lib, {}, opt);
  check(!locked.count("passwords.csv"));
  check(locked["README.txt"].find("NOT exported") != std::string::npos);

  // Encrypted backup round-trip + wrong passphrase + tamper.
  std::string blob;
  check(!mewpaw::BackupSeal(files, "short", &blob, &why));
  check(mewpaw::BackupSeal(files, "backup-passphrase", &blob, &why));
  check(blob.find("s3cret") == std::string::npos);
  std::map<std::string, std::string> opened;
  check(!mewpaw::BackupOpen(blob, "wrong-passphrase", &opened, &why));
  check(mewpaw::BackupOpen(blob, "backup-passphrase", &opened, &why));
  check(opened == files);
  std::string tampered = blob;
  tampered[tampered.size() - 3] =
      tampered[tampered.size() - 3] == 'A' ? 'B' : 'A';
  check(!mewpaw::BackupOpen(tampered, "backup-passphrase", &opened,
                             &why));
  // Path traversal in bundle refused.
  std::map<std::string, std::string> evil;
  check(!mewpaw::UnbundleFiles("../evil\t3\nabc", &evil));
  auto comps = mewpaw::Components();
  check(comps.size() == 5);
  check(!comps[0].default_keep && comps[0].removable);   // engine
  check(!comps[1].removable);                            // libsodium linked
  check(comps[3].default_keep && !comps[3].removable);   // shared keep
  check(comps[4].default_keep);                          // VC runtime keep
  check(mewpaw::ComponentsText().find("default=keep") != std::string::npos);
  // D9: default options (no opt-in) with entries present -> no CSV.
  mewpaw::BackupOptions def;
  auto def_files = mewpaw::BuildBackup(lib, entries, def);
  check(!def_files.count("passwords.csv"));
  check(def_files["README.txt"].find("NOT exported") !=
        std::string::npos);
  // BackupOpen hostile headers (same caps as sync, D11 shape).
  auto with_line = [](std::string b, int idx,
                      const std::string& val) {
    size_t p = 0;
    for (int i = 0; i < idx; i++) p = b.find('\n', p) + 1;
    size_t e = b.find('\n', p);
    return b.replace(p, e - p, val);
  };
  check(!mewpaw::BackupOpen(with_line(blob, 2, "10"),
                            "backup-passphrase", &opened, &why));
  check(!mewpaw::BackupOpen(with_line(blob, 3, "1073741824"),
                            "backup-passphrase", &opened, &why));
  check(!mewpaw::BackupOpen(with_line(blob, 2, "3abc"),
                            "backup-passphrase", &opened, &why));
  check(!mewpaw::BackupOpen(with_line(blob, 3, "-1"),
                            "backup-passphrase", &opened, &why));
  check(!mewpaw::BackupOpen(
      with_line(blob, 5, std::string(70 * 1024 * 1024, 'A')),
      "backup-passphrase", &opened, &why));
  check(!mewpaw::BackupOpen(blob + "extra\n", "backup-passphrase",
                            &opened, &why));
  printf("uninstall tests %d/%d\n", n, n);
  return 0;
}
