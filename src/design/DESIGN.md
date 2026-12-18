# MewPaw Design System

**Browse safe. Stay private.**

One design, every operating system. Windows, macOS, Linux, Android and iOS
share the same identity, layout, components, colours, logo and sounds.
Platform adaptations happen only where the operating system requires them —
never as a redesign.

Machine-readable source of truth: [`tokens.json`](tokens.json) in this
folder. Every platform implementation reads its colours, spacing, radii,
typography and component sizes from those tokens. No platform hard-codes its
own palette.

## Brand

- Name: **MewPaw.** (wordmark with violet full stop)
- Tagline: *Browse safe. Stay private.*
- Logo: the same paw-shield logo everywhere — app icon, top bar, PawShield
  sidebar, tool dock, start page, splash, update popup, store listings.
  Never redrawn, recoloured, stretched or replaced per platform.
  Clear space ¼ logo width; minimum size 24px.
- Sounds, same on every OS, mutable, never looping: launch, brand sting,
  security alert, update chime (assets in `app/assets/`).
- Launch animation: paw stamp, violet ring sweep, wordmark + tagline,
  about 1.15s, skippable, removed under reduced-motion.

## Themes

Three themes, inspired by our AI product line, identical on every OS.
Theme choice persists per user and syncs with settings where sync exists.

| Token | Midnight (default) | Cloud | Electric Violet |
|---|---|---|---|
| bg | `#0D1117` | `#F3F4F6` | `#1B1035` |
| panel | `#121826` | `#FFFFFF` | `#25174A` |
| panel2 | `#171F31` | `#EEF0FF` | `#2E1C5C` |
| text | `#F3F4F6` | `#0D1117` | `#F3F4F6` |
| muted | `#9AA7BD` | `#5B6474` | `#C4B5FD` |
| accent | `#8B5CF6` | `#8B5CF6` | `#8B5CF6` |
| accent2 | `#A78BFA` | `#7C3AED` | `#C4B5FD` |
| border | `#26314A` | `#D8DCE8` | `#4C2F8F` |
| input | `#0A0E16` | `#FFFFFF` | `#170B30` |
| good | `#34D399` | `#059669` | `#34D399` |

Accent is Electric Violet `#8B5CF6` in all three themes. Theme switcher is
three dots (Midnight / Cloud / Violet) in the top bar on desktop, in the
More menu on mobile — same dots, same order.

## Typography and spacing

- Font: Inter, falling back to the OS system font. Same scale everywhere:
  caption 11, small 12.5, body 13.5, address 14.5, title 17, brand 19,
  score 30 (px, scaled by OS text-size settings).
- Weights: 400 / 500 / 700, brand 800.
- Spacing scale: 4 / 6 / 10 / 14 / 16 / 18.
- Radii: tabs 12 top, cards 16, dock 20, pills fully round, buttons 13.

## Components (same on every OS)

### Top bar
Tabs row above navigation row. Brand left (logo + MewPaw.), back / forward /
reload, address pill flexing to fill, PawShield pill, theme dots, menu.

### Tabs
Rounded-top tabs, max width 230px desktop, active tab on input background
with a 2px accent top inset, close × on tab, + after the last tab.

### Address pill
42px high, fully round, 1.5px border, lock icon + address + reload inside.
Focus: accent border with a soft accent ring.

### PawShield pill
Fully round, accent border, accent-tinted background, shield + "PawShield"
+ score badge (accent background, white text). Opens the PawShield panel.

### PawShield sidebar / sheet
320px right sidebar on desktop, full-screen sheet on mobile — same content
in the same order: logo + PawShield / Privacy Report + host, score ring
(104px, score / 100), trackers blocked, cookies, fingerprinting, allowed,
verdict, breakdown bars (Analytics / Advertising / Third-party), per-site
tracking toggle, Ask AutoMoto, sound mute.

### Tool dock
Centred bottom pill: Eyedropper, OSINT, Network, Screenshot, Magnifier,
Reader, PawShield (logo). 20px line icons in accent2, 11px labels.
On narrow screens it scrolls horizontally or moves into the More sheet —
same tools, same order.

### Ask AutoMoto
Card with logo, "Ask AutoMoto / AI Privacy Assistant", pill input, round
accent send button, suggestion chips ("Why blocked?", "Is this site
safe?"). On mobile it is a violet pill above the bottom bar that expands
into the same card.

### Splash and update popup
Splash: logo stamp + ring + wordmark + tagline. Update popup: 280px card,
logo, version text, Update / Later / Skip, update chime.

## Responsive breakpoints

| Range | Layout |
|---|---|
| Mobile ≤767px | Single column. Brand + address pill + PawShield pill on top; bottom bar **Tabs / Share / PawShield / More**; Ask AutoMoto pill above bottom bar; PawShield as sheet |
| Tablet 768–1023px | Desktop layout, PawShield sidebar as overlay, tool dock centred |
| Desktop ≥1024px | Tabs + top bar, content centre, PawShield sidebar right, tool dock centred |

### Silk scroller

Every scrollable shell surface (PawShield sidebar, tool/agent panels, start
and warning pages) uses a custom overlay silk scroller — the native bar is
hidden, because `scrollbar-width`/`scrollbar-color` disables
`::-webkit-scrollbar` styling in Chromium/CEF and fell back to the old
white native bar. Floating glass pill track (16px, 20px on hover), gradient
thumb with shine and glow, drag + track-click, idle fade, wheel inertia
with edge chaining, keyboard-focusable panels, instant scrolling under
reduced-motion. Thumb colours are per theme and clearly different:
Midnight `#f5f3ff → #a78bfa → #6d28d9`, Cloud `#c4b5fd → #7c3aed → #2e1065`,
Electric Violet `#ffffff → #f5d0fe → #c084fc`.

## Platform adaptations (only where the OS requires)

- **Windows / Linux:** OS window controls in the title-bar area. Nothing
  else changes.
- **macOS:** traffic-light controls on the left. Same top bar, sidebar, dock.
- **Android:** system back gesture, bottom bar layout, safe-area insets.
  Same colours, logo, PawShield sheet, Ask AutoMoto.
- **iOS:** system web engine is a platform limit, so PawShield is reduced
  and labelled honestly in-app. Layout follows the mobile design: bottom
  bar Tabs / Share / PawShield / More, safe-area insets, same identity.

No platform gets its own colours, logo variant, component order or naming.
If a platform cannot do something, it is labelled in the UI — never faked,
never silently different.

## Implementation status

- Desktop (`src/desktop/ui.html`) already implements these tokens: the CSS
  variables match `tokens.json` theme-for-theme (verified 2026-12-17).
  Next step is generating the CSS variables from `tokens.json` at build
  time so they cannot drift.
- Android and iOS shells must consume `tokens.json` directly (generated
  colour/spacing constants), not copy values by hand.
- Any design change starts in `tokens.json` + this file, then propagates
  to every platform in the same change.
