#!/usr/bin/env python3
"""Sign or verify a MewPaw update manifest (Ed25519).

The private key is held OFFLINE by the release owner. It must never
be committed, pushed, printed, or put in CI. This script reads it
from a local path only (default: ~/workspace/mewpaw/private/
update-signing-key.pem, or $MEWPAW_UPDATE_KEY) and never echoes it.

Sign:
  sign_update_manifest.py sign --version 0.2.0 \
      --url https://example.com/mewpaw-0.2.0.zip \
      --file mewpaw-0.2.0.zip --notes "What changed" > manifest.json
Verify (against the public key pinned in src/desktop/vault.h):
  sign_update_manifest.py verify manifest.json
"""
import argparse, base64, hashlib, json, os, pathlib, re, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent

def pinned_pubkey_b64() -> str:
    text = (ROOT / "src/desktop/vault.h").read_text()
    m = re.search(r'kPinnedUpdatePubkey\s*=\s*"([A-Za-z0-9+/=]+)"', text)
    if not m:
        sys.exit("pinned public key not found in src/desktop/vault.h")
    return m.group(1)

def signed_text(m: dict) -> bytes:
    # Notes are signed too: a mirror cannot swap in fake release text.
    return f"{m['version']}\n{m['url']}\n{m['sha256']}\n{m.get('notes','')}".encode()

def sign_filter(args) -> int:
    """Append signed trailer to a filter list (pinned-key verified
    in-app; unsigned fetched lists are refused)."""
    key = pathlib.Path(args.key or os.environ.get(
        "MEWPAW_UPDATE_KEY",
        str(pathlib.Path.home() / "workspace/mewpaw/private/update-signing-key.pem")))
    if not key.is_file():
        sys.exit(f"private key not found at {key} (held offline, never in repo)")
    if oct(key.stat().st_mode)[-3:] not in ("600", "400"):
        sys.exit(f"refusing: {key} permissions must be 600")
    body = pathlib.Path(args.file).read_bytes()
    if not body.endswith(b"\n"):
        body += b"\n"
    msg = f"filter\n{args.version}\n{hashlib.sha256(body).hexdigest()}".encode()
    with tempfile.NamedTemporaryFile(delete=False) as tf:
        tf.write(msg); msg_path = tf.name
    try:
        sig = subprocess.run(
            ["openssl", "pkeyutl", "-sign", "-inkey", str(key),
             "-rawin", "-in", msg_path],
            capture_output=True, check=True).stdout
    finally:
        os.unlink(msg_path)
    if len(sig) != 64:
        sys.exit("unexpected signature length")
    out = body + f"! MewPaw-Filter-Version: {args.version}\n".encode() + \
        f"! MewPaw-Filter-Signature: {base64.b64encode(sig).decode()}\n".encode()
    sys.stdout.buffer.write(out)
    return 0

def sign(args) -> int:
    key = pathlib.Path(args.key or os.environ.get(
        "MEWPAW_UPDATE_KEY",
        str(pathlib.Path.home() / "workspace/mewpaw/private/update-signing-key.pem")))
    if not key.is_file():
        sys.exit(f"private key not found at {key} (held offline, never in repo)")
    if oct(key.stat().st_mode)[-3:] not in ("600", "400"):
        sys.exit(f"refusing: {key} permissions must be 600")
    data = pathlib.Path(args.file).read_bytes()
    m = {"version": args.version, "url": args.url,
         "sha256": hashlib.sha256(data).hexdigest(),
         "notes": args.notes}
    if not m["url"].startswith("https://"):
        sys.exit("update url must be https://")
    with tempfile.NamedTemporaryFile(delete=False) as tf:
        tf.write(signed_text(m)); msg = tf.name
    try:
        sig = subprocess.run(
            ["openssl", "pkeyutl", "-sign", "-inkey", str(key),
             "-rawin", "-in", msg],
            capture_output=True, check=True).stdout
    finally:
        os.unlink(msg)
    if len(sig) != 64:
        sys.exit("unexpected signature length")
    m["signature"] = base64.b64encode(sig).decode()
    print(json.dumps(m, indent=2))
    return 0

def verify(args) -> int:
    m = json.loads(pathlib.Path(args.manifest).read_text())
    raw = base64.b64decode(pinned_pubkey_b64())
    if len(raw) != 32:
        sys.exit("pinned public key is malformed")
    # SPKI DER prefix for Ed25519 + raw key.
    spki = bytes.fromhex("302a300506032b6570032100") + raw
    with tempfile.TemporaryDirectory() as td:
        pub = pathlib.Path(td) / "pub.der"; pub.write_bytes(spki)
        msg = pathlib.Path(td) / "msg"; msg.write_bytes(signed_text(m))
        sig = pathlib.Path(td) / "sig"
        sig.write_bytes(base64.b64decode(m["signature"]))
        r = subprocess.run(
            ["openssl", "pkeyutl", "-verify", "-pubin", "-keyform", "DER",
             "-inkey", str(pub), "-rawin", "-in", str(msg),
             "-sigfile", str(sig)], capture_output=True)
    if r.returncode != 0:
        print("REJECTED: signature does not verify against pinned key")
        return 1
    print(f"OK: manifest {m['version']} verifies against pinned key")
    return 0

if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("sign")
    s.add_argument("--version", required=True)
    s.add_argument("--url", required=True)
    s.add_argument("--file", required=True)
    s.add_argument("--notes", default="")
    s.add_argument("--key", default="")
    s.set_defaults(fn=sign)
    v = sub.add_parser("verify")
    v.add_argument("manifest")
    v.set_defaults(fn=verify)
    f = sub.add_parser("sign-filter")
    f.add_argument("--version", required=True)
    f.add_argument("--file", required=True)
    f.add_argument("--key", default="")
    f.set_defaults(fn=sign_filter)
    a = ap.parse_args()
    sys.exit(a.fn(a))
