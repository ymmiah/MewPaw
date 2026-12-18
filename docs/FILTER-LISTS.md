# PawShield filter lists + live domain age

## Curated signed list

The bundled list (`src/desktop/lists/pawshield-list.txt`, 137k rules
at v2026.12.18.1) is built by `scripts/build_filter_list.py` from
permissively licensed sources only, then signed with the offline
release key (`scripts/sign_update_manifest.py sign-filter`). The app
verifies the signature against its pinned key on load and refuses
unsigned or replayed (not-newer) fetched lists. Signed auto-update
runs daily by default; `filter_url=off` in settings disables it and
a custom https `filter_url=` overrides the source.

### Licence comparison (checked 2026-12-18)

Chosen — permissive / attribution-only, safe for AGPL + commercial
dual licensing:

| Source | Licence |
|---|---|
| 1Hosts Lite | MPL-2.0 (file-level copyleft; the combined file stays available under MPL-2.0) |
| AdAway hosts | CC BY 3.0 |
| Fanboy Annoyance / Social | CC BY 3.0 |
| FadeMind hosts.extras (2o7Net / Risk / Spam) | MIT |
| Steven Black ad-hoc list | MIT |

Attribution for each source is in the generated list header, as the
licences require. Parts keep their own licences.

Rejected, with reasons:

- The large general ad/tracker lists dual-licensed GPL-3.0-or-later
  OR CC BY-SA 3.0, and the GPL-3.0 filter collections: share-alike
  would force the combined list under those terms and break the
  commercial dual-licence route.
- Non-commercial (CC BY-NC-SA) lists: unusable in a commercial build.
- Threat feeds whose terms changed to auth-key + non-profit /
  commercial-subscription: no longer clean to bundle.
- Aggregator "unified" hosts files: the aggregator is MIT but each
  upstream source keeps its own licence, so only the individually
  permissive components above are taken.

Generic cosmetic rules are trimmed to the 4,000 shortest selectors
(injecting 26k into every page would be ~650 KB of CSS); per-domain
cosmetic rules are all kept and indexed by domain. Network rules are
indexed by domain in the engine: 40,000 lookups against 60,000 rules
take ~40 ms in the test suite.

## Live domain age (RDAP)

- Only the registrable domain is sent (never the page URL, path,
  query or subdomain) to the registry bootstrap redirector, which
  forwards to the authoritative registry for that TLD.
- Results cache on disk: 7 days for a known age, 1 day for unknown.
- Thresholds: red under 7 days, amber under 30, watch under 90.
  Age alone never blocks a legitimate new site; red age plus a brand
  lookalike blocks, amber plus a lookalike warns.
- Unknown stays unknown: no RDAP service for the TLD, a network
  failure or a redacted record all show "unknown", never a guess.
- Turn it off with `rdap=off` in settings; then no query is made.
