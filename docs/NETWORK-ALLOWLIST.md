# MewPaw network allowlist (zero telemetry)

MewPaw sends no telemetry, analytics or crash reports. CI
(`src/desktop/tests/ci_gate_test.py`) fails if a phone-home endpoint
appears or a new hardcoded host is added without updating this list.

User-initiated / user-configured only:
- Filter-list updates (signed, hash-verified; can be turned off)
- Signed update manifest check (never silent install, never forced restart)
- Search engine the user picks; suggestions off by default
- Encrypted DNS provider the user picks
- Password breach check the user runs (k-anonymity: only the first 5
  characters of the SHA-1 hash are sent to api.pwnedpasswords.com;
  the password and full hash never leave the device)
- Sites the user visits, downloads the user starts, agent endpoints the user pairs

Hardcoded hosts in the desktop shell are limited to the examples and
the user-initiated services above; see the gate test for the exact set.


Audit-fix: allowlist gate now also scans `src/desktop/*.h` and `src/core/**/*.h` (DoH Quad9/NextDNS, RDAP, private-search providers). All user-initiated or user-selected; no telemetry.
