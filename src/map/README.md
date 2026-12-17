# Mewlith Agent Protocol (MAP) v1

*Browse safe. Stay private.*

Agents talk to each other in a typed language, not free-text chat.
Every message renders to plain English for the owner. Serious and
secret payloads are authenticated-encrypted, and the owner audit key
is always a recipient: encryption protects from outsiders, network
and page content, never from the owner. There is no secret channel.

## Message

Types: `task.request`, `task.accept`, `task.progress`, `task.result`,
`task.fail`, `task.cancel`, `info.query`, `info.reply`,
`approval.request`, `approval.grant`, `approval.deny`, `handoff`,
`heartbeat`, `error`.

Fields: version, id, timestamp, from, to, task, sequence, type,
sensitivity (`public` / `internal` / `serious` / `secret`), expiry,
nonce, constraints (for example `no_submit`, `no_pay`), allowed
hosts, and a schema-typed payload (action, target, note, result,
amount). Free text lives only in `note` and is treated as data,
never as instruction. Unknown type or field is quarantined, never
guessed. Schema hash is bound into every signed header.

## Encodings

- Compact JSON (short keys) for model context and debugging.
- Deterministic CBOR (integer keys, ascending) on the wire.
- Same message, two renderings. Binary is never fed raw to a model.

Measured on the reference task message in the test suite:
compact JSON 245 bytes, CBOR 179 bytes, verbose JSON 381 bytes,
equivalent English sentence 152 bytes. Honest reading: CBOR is
53% smaller than verbose JSON and compact JSON 36% smaller, but a
one-off English sentence can still be smaller than either. MAP wins
on ambiguity, validation, approval semantics and repeated
structured work, not on every single message size.

## Serious payloads

Ephemeral X25519 key agreement + XChaCha20-Poly1305 authenticated
encryption of the payload under a random payload key. The payload
key is wrapped for the recipient agent and for the owner audit key.
The sender signs header + ciphertext + wraps with Ed25519.
Associated data binds id, sender, recipient, task, sequence, type,
sensitivity, expiry, nonce, constraints and hosts, so ciphertext
cannot be transplanted into another context. Plaintext payload
fields never travel beside ciphertext. Primitives come from the
audited ISC-licensed library already used by the vault and updater;
hand-rolled crypto is rejected.

Identity: each agent has an Ed25519 signing key and an X25519
encryption key, with a short fingerprint. The registry supports
revocation and rotation (old identity revoked, replacement linked).
Revoked or unknown senders fail closed.

## Approval, replay, audit

Consequential actions (submit, pay, send, delete, upload, spend,
share-secret, or any amount) require approval. A grant is bound to
the exact message hash, expires, and is single-use. There is no
skip-all. Replay protection: per-sender increasing sequence,
duplicate id and nonce rejection, expiry window. The audit log is
hash-chained and stores the plain-English rendering; tampering with
an entry breaks verification.

## Status and limits

Built and tested: schema, both encodings, renderer for every type,
envelope seal/open for recipient and owner, wrong-key, tamper,
transplant and forged-sender rejection, approval, replay, audit
chain, revocation and rotation. Desktop demo: `mewpaw --map-demo`
runs a local AutoMoto to MewPaw exchange and prints the audit
rendering.

## Live session and pairing

`src/map/session.h` adds Noise-style IK (initiator knows the
responder static key) and XX (mutual discovery) handshakes:
X25519 + ChaCha20-Poly1305 + SHA-256, prologue bound to the MAP
schema hash. Ephemeral keys are wiped after the handshake, so
recorded sessions stay sealed even if static keys later leak
(forward secrecy, tested). Transport frames are AEAD with a nonce
counter: tampered, replayed or out-of-order frames fail closed.
Sessions rekey after a message threshold (default 1000 per
direction); old keys cannot open new frames. A substituted static
key (man-in-the-middle) is caught by fingerprint expectation from
pairing/registry.

Pairing: a QR payload text carries name, fingerprint and public
keys only (fingerprint must match keys or the payload is refused;
QR rendering is a UI layer). Both devices show a short code
derived from the handshake transcript and both fingerprints; the
owner compares codes and confirms before trust is recorded in the
registry. Wrong code records nothing.

Identity registry and identity persist to disk; a tampered
registry file fails closed, revoked stays revoked across restarts,
and revoking or rotating a peer closes its live session
immediately. Identity secret files are 0600 on POSIX; on Windows
they rely on the user profile ACL (labelled limit). Serious
payloads inside a session still travel as owner-wrapped envelopes,
so the owner audit decrypt works without session keys, and every
event renders into a plain-English transcript.

Desktop demo: `mewpaw --map-session-demo` runs pairing, a Noise IK
session over loopback TCP, a sealed serious message, owner audit,
mid-session rekey and live revoke, printing the transcript.

Post-quantum hybrid (X25519 + ML-KEM-768) is planned, not
implemented: sessions are classical X25519 only, labelled in the
transcript, and a peer requiring PQ fails closed instead of
silently downgrading. External adapters also stay planned.
