# Signing: updates and code

MewPaw has two independent signature layers. Neither is ever faked:
if a layer is not configured, builds are labelled unsigned.

## 1. Update manifest signing (Ed25519, in-app)

- The app pins one Ed25519 **public** key at build time
  (`kPinnedUpdatePubkey` in `src/desktop/vault.h`). It is not read
  from settings, so local tampering cannot swap the trust anchor.
- The matching **private** key is held offline by the release owner
  only. It is never committed, pushed, printed, or stored in CI.
  Local handling: a private directory (mode 700), key file mode 600,
  outside the repository tree.
- A release manifest is signed locally with
  `scripts/sign_update_manifest.py sign ...`; anyone can check it
  with `... verify manifest.json` against the pinned key.
- The updater verifies signature + SHA-256 before offering anything
  and never installs silently.

### Key rotation

1. Generate the new keypair offline (same custody rules).
2. Ship a release, signed under the **old** key, that pins the
   **new** public key. Users update through the old trust anchor.
3. Sign all later manifests with the new private key; retire the old
   private key (destroy copies; keep the old public key in history
   so old manifests remain verifiable).
4. If a private key is ever suspected compromised: stop signing
   with it immediately, rotate as above via a release obtained
   through another trusted channel (store listing / project site),
   and say so plainly in the release notes. There is no silent
   revocation channel - honesty is the mechanism.

## 2. Code signing (operating-system level)

Workflow steps exist but are **gated on secrets being present**.
Until then every artifact is labelled unsigned / not notarised, and
the operating system will warn accordingly. That warning is honest;
do not work around it by claiming otherwise.

- Windows: Authenticode signing step runs only when
  `WINDOWS_SIGNING_CERT_BASE64` and `WINDOWS_SIGNING_CERT_PASSWORD`
  secrets are set. It signs the main executable and any helper /
  bootstrap executables, with a timestamp, then verifies.
- macOS: signing + notarisation steps run only when
  `MACOS_SIGNING_CERT_BASE64`, `MACOS_SIGNING_CERT_PASSWORD`,
  `MACOS_SIGNING_IDENTITY`, and the notarisation credentials
  (`MACOS_NOTARY_KEY_BASE64`, `MACOS_NOTARY_KEY_ID`,
  `MACOS_NOTARY_ISSUER_ID`) secrets are set. Helpers and framework
  are signed inside-out with the entitlements in
  `src/desktop/macos/`, hardened runtime on, then the app is
  notarised and stapled. Without secrets the bundle is ad-hoc
  signed only and labelled not notarised.
- Secrets are entered by the release owner in the repository
  settings; they are never committed or printed. Certificate
  purchase/identity requirements are an owner decision (cost and
  legal-entity rules vary by platform and country).
