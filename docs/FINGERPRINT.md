# PawShield fingerprint levels

## Research comparison
| Approach | How | Cost | Verdict |
|---|---|---|---|
| Engine farbling | Per-site randomised values inside the browser engine | Chromium fork + permanent rebase/security train | Best protection; not feasible in CEF today — labelled future fork gate |
| Uniformity | Every user reports identical values | Engine patches; breakage management | Same fork problem |
| JS injection (chosen) | Patch fingerprint surfaces before page JS, per-site seeded noise | No new dependency; detectable by probing patched functions | Real reduction + per-site unlinkability today, honestly labelled |
| Do nothing | Real values everywhere | Free | Rejected |

## Levels (per-site override, subdomain inherits, persisted)
- **Standard** — reduced user agent, high-entropy client hints stripped.
- **Strong** — deterministic per-site canvas/WebGL/audio noise (stable for
  that site this session, unlinkable across sites/sessions), generic GPU
  strings, font cap, one language, hardware bucketed (4 cores / 4 GB),
  battery/sensors/gamepads off, timer coarsening, WebRTC host
  candidates stripped, all client hints stripped, one Accept-Language.
- **Maximum** — Strong plus canvas/WebGL/audio readback blocked,
  letterboxed window, devicePixelRatio 1, UTC timezone reporting,
  WebRTC off, click-to-play media, optional per-site JavaScript off
  (reopens the tab with JavaScript disabled). Sites may break;
  one tap downgrades in the sidebar.

Injection runs in the renderer at context creation, before page
JavaScript. Level changes are sent to the renderer and applied on
reload.

## Honest limits
- Injected JS is detectable: a determined site can probe patched
  functions and learn protection is on (though not the real values
  behind the noise/blocking).
- True farbling/uniformity needs engine patches (fork gate).
- `Date` string forms and some screen values may still reveal the
  real timezone/size in Maximum; Intl/offset and window size report
  UTC/letterboxed.
- Noise is small by design so pages still render correctly.

## Measured (Linux, bundled test page, real values)
Standard 66/100 → Strong 72/100 → Maximum 77/100 on the built-in
fingerprint test page (sidebar → Fingerprint protection → test page).
Score is an estimate from visible signals only.
