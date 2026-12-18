# Extensions

MewPaw has its own extension host. The pinned engine (CEF 158,
Alloy style) ships no extension API — `LoadExtension` /
`CefExtensionHandler` were Alloy-only and are gone — and switching
engine style would replace the branded shell without giving us an
install UI we control. A full Chromium fork means a permanent
rebase train. So MewPaw implements the honest subset itself.

## What works

- **Load unpacked** Manifest V3 and V2 folders.
- **Install `.crx` / `.zip`** (stored + deflate, single wrapping
  folder stripped; path-traversal entries, oversize archives
  refused: 500 files / 64 MB caps).
- **Permission prompt in plain English** before anything installs,
  sensitive permissions flagged (cookies, history, proxy, native
  messaging, all-sites access, …). Cancel installs nothing.
- **Enable / disable / remove** (remove deletes files + storage).
- **Per-site toggle**: turn an extension off for the current site.
- **Toolbar popup** and **options page** open as tabs with the
  `chrome.storage` / `chrome.runtime` shim.
- **Content scripts** (JS + CSS) on matching pages, match patterns
  including `*://*.example.com/*` and `<all_urls>`.
- **Isolated storage**: each extension's `chrome.storage.local`
  data lives native-side in MewPaw's data folder, keyed per
  extension — never in page storage, never shared between
  extensions.
- **Private tabs off by default**, opt-in per extension.
- **Update check**: if the manifest declares an https
  `update_url`, MewPaw fetches it (isolated context, no cookies),
  compares versions and tells you. Nothing auto-installs;
  installing the new file upgrades in place, keeping storage and
  toggles.
- Bundled samples in `src/desktop/sample-extensions/`:
  **Paw Note** (MV3 popup/options/storage) and **Reading Tint**
  (MV2 content script + CSS). "Try the bundled sample extension"
  in the Extensions panel installs Paw Note through the same
  permission prompt.

## Security boundaries

- Extensions get **no vault access** — there is no API for it.
- Extensions **never run in the AutoMoto agent sandbox tab**.
- Storage writes arrive over a per-process nonce channel and are
  accepted only for installed, enabled extensions.

## Honest limits

- **Background service workers / persistent pages are declared
  but not run.** Extensions that depend on them will only partly
  work; the install prompt and list say so.
- Most `chrome.*` APIs beyond `storage` and basic `runtime`
  (`id`, `getManifest`, `getURL`) are unavailable:
  `webRequest`/`declarativeNetRequest` blocking, native
  messaging, tabs/bookmarks/history APIs, etc. do not exist here.
- Content scripts run in the **page world** (this engine style
  has no isolated world), so a determined page can see them —
  same honesty as fingerprint injection.
- No extension store. Install only files you trust; the
  permission prompt is your check.
- Mobile shells do not have extensions yet.
