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
  listing API permissions **and every website pattern the
  extension can run on** (host permissions and content-script
  matches), sensitive items flagged (cookies, history, proxy,
  native messaging, all-sites access, …). Cancel installs
  nothing. Only the host patterns you approved can inject; a
  manifest changed after install gains nothing until you
  reinstall/upgrade and approve again.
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
- Content scripts receive `chrome`/`browser` as lexical bindings
  inside their own wrapper — nothing is published on `window`,
  so page scripts cannot read extension storage or call the
  storage reporter. Storage writes are accepted only under a
  native grant bound to that extension, browser and approved
  host pattern (or the extension's own popup/options page),
  re-checked against the current page and private/site toggles.
- The AutoMoto agent stops for your approval before every
  click and type, as well as submit/pay/send/delete/upload.

## Honest limits

- **Background service workers / persistent pages are declared
  but not run.** Extensions that depend on them will only partly
  work; the install prompt and list say so.
- Most `chrome.*` APIs beyond `storage` and basic `runtime`
  (`id`, `getManifest`, `getURL`) are unavailable:
  `webRequest`/`declarativeNetRequest` blocking, native
  messaging, tabs/bookmarks/history APIs, etc. do not exist here.
- Content scripts run in the **page world** (this engine style
  has no isolated world) and share the DOM and page prototypes,
  so a page that altered built-ins before injection could
  observe values a content script itself reads or writes —
  same honesty as fingerprint injection. Each content-script
  block also holds its own storage snapshot, so blocks on one
  page may not see each other's writes until reload; writes
  themselves persist natively.
- No extension store. Install only files you trust; the
  permission prompt is your check.
- Mobile shells do not have extensions yet.
