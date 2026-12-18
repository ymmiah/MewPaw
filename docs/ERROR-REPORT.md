# Report a problem

Browse safe. Stay private.

Every MewPaw — desktop, Android, iOS — has a **Report problem**
button. It exists so a bug can be reported in under a minute,
without hunting for where reports go.

## What it collects (and what it never does)

Auto-collected, shown to you before anything is sent:

- MewPaw version, operating system and version, device model
  (mobile).
- A short in-app error log: timestamps and error codes from
  failures inside MewPaw (page load errors, blocked phishing,
  download warnings, update failures, agent denials).

Never collected: passwords, vault contents, bookmarks, history,
open tab list, page content. Web addresses are stripped from the
log by default; the current site address is included **only** if
you tick the box. Email addresses, tokens, password-shaped text,
home-directory paths and IP addresses are redacted automatically,
both when the log is written and again when the report is built.

## Your control

1. Describe the problem in your own words.
2. Preview the exact report text and edit it — what you see is
   what would be sent.
3. Optional, off by default: include the current site address;
   attach a screenshot (saved as a file you attach on the form —
   a prefilled link cannot attach files, and the panel says so).
4. Tick the consent box. Nothing is sent before that.

## How it is submitted

- **Default:** MewPaw opens a prefilled issue form for the MewPaw
  project with your report already filled in. You review it there
  and press submit yourself (that form needs your own account
  sign-in there — labelled in the panel). MewPaw stores no token
  and sends nothing by itself.
- **Copy fallback:** copy the report text and paste it anywhere.
- **Desktop direct submit (optional):** if a `MEWPAW_GITHUB_TOKEN`
  environment variable is present, desktop can submit directly to
  the issue tracker API. The token is read from the environment
  only, never stored, logged or shown. Without it, the prefilled
  form is used and the panel labels which route is active.
