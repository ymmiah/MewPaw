# Containers + Shred

Named containers are separate identities inside MewPaw. Each one is
its own engine request context with its own on-disk profile, so
cookies, site storage, cache, HSTS and sign-ins never cross from
one container to another. A bank signed in inside **Banking** is
signed out inside **Personal**.

Defaults: Personal (violet, paw), Work (blue, briefcase), Banking
(green, shield), Shopping (amber, cart). Create up to 12, each
with a colour and icon. Colours are keys, not fixed hex: the shell
maps every key to a different shade in Midnight, Cloud and
Electric Violet, so tabs and panels recolour with the theme like
the icon pack.

- **New tab** in any container from the Containers panel.
- **Open this site here** reopens the current page in another
  identity (sign-in does not carry across).
- **Always open this site here** assigns a site (subdomains
  inherit); assigned sites open in their container from the
  address bar, bookmarks, history and popups.
- **Right-click a link** → "Open link in … container", or
  "Shred this site…".
- Private tabs stay separate: memory-only, never a container,
  never recorded.

## Shred

Every shred asks for confirmation first.

- **Shred this site** — cookies (host and parent domains), page
  storage / IndexedDB / cache-storage / service workers, HTTP
  cache and history for that site in the current identity. You
  are signed out of the site here. Single-site HSTS has no engine
  API, so it is only removed by shredding the container.
- **Shred a container** — closes its tabs and deletes its whole
  profile directory: cookies, storage, cache and HSTS all gone,
  plus history for its assigned sites.
- **New identity** — shreds every container and private data,
  clears all history and the session, and opens a fresh start
  tab. Bookmarks and the vault are kept.

## Proof

`mewpaw --shred-demo=http://127.0.0.1:8971/shred.html` against a
local page sets a cookie + localStorage value in Banking, shows
Work cannot see either, shreds the site, and verifies both are
gone (cookie count 1 → 0). Logic tests:
`src/desktop/tests/containers_test.cc` (38 checks, including
hostile container files and history tombstones).

Honest limits: mobile shells do not have containers yet; history
is shared across containers (shredding a container clears its
assigned sites, not every site ever visited in it); container
profiles are not encrypted at rest beyond the operating system
account.
