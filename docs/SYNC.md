# MewPaw sync design

Browse safe. Stay private.

## Comparison (2026-12-18)
| Route | Verdict |
|---|---|
| Account + server sync | Rejected as default: data leaves the machine, hosting cost, breach target, account required |
| Full CRDT library | Rejected: heavy dependency for record-shaped data |
| **Local-first + encrypted blobs + MAP pairing** | **Chosen**: no account, no server, works over any file channel or local network |

## How it works
- Records (bookmarks, history, session tabs) carry `updated` stamps
  and tombstones. Merge is union + last-writer-wins; tombstones win
  ties, so deleted bookmarks and cleared history cannot resurrect
  from a stale peer.
- A sync blob is the library payload sealed with a passphrase
  (Argon2id key derivation, XChaCha20-Poly1305 authenticated
  encryption, associated data binds the format). Wrong passphrase or
  tampering fails closed. Hostile key-derivation parameters in a
  crafted file are refused.
- Device-to-device: MAP pairing (fingerprint + short code) then a
  Noise session; the sealed blob travels inside it. Export/import of
  the same sealed file works over USB, email to yourself, anything.
- **The vault is never in a sync payload.** It has its own encrypted
  backup with its own password. Private tabs are never recorded, so
  they can never sync.
- Limits, labelled: live multi-device transport UI and QR rendering
  are pending; sealed-file export/import and the paired-device demo
  work today. No server means no push sync while devices are apart.
