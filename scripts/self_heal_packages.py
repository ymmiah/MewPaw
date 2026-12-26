#!/usr/bin/env python3
"""Classify a failed GitHub Actions run for the self-heal workflow.

Prints one of:
  TRANSIENT  - safe to retry (network, runner, artifact upload)
  DRIFT      - packaging/version drift; repair_packaging.py may fix
  HARD       - real code/test/security/Defender failure; open an issue

Never weakens gates. Reads logs from --log-file or stdin.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

TRANSIENT = [
    r"The runner has received a shutdown signal",
    r"The hosted runner lost communication",
    r"No space left on device",
    r"Failed to download action",
    r"HttpError:.*5\d\d",
    r"ECONNRESET",
    r"ETIMEDOUT",
    r"TLS handshake timeout",
    r"temporary failure",
    r"upload-artifact.*failed",
    r"Unable to download artifact",
    r"Resource not accessible by integration",
    r"429",
    r"503 Service",
    r"CEF download failed",
    r"curl: \(\d+\)",
    r"Connection reset by peer",
    r"The operation was canceled",
]

DRIFT = [
    r"kVersion",
    r"VERSION mismatch",
    r"versionName",
    r"VIProductVersion",
    r"OriginalFilename",
    r"packaging/VERSION",
    r"repair_packaging",
    r"SHA256SUMS",
    r"checksum mismatch",
    r"filename .* ==",
    r"stage has",
    r"Required file missing",
    r"Sandbox/runtime helper missing",
    r"payload missing",
    r"locales are not double-nested",
    r"MSIX version maps",
]

HARD = [
    r"Windows Defender detection",
    r"MpCmdRun exit [^0]",
    r"startup-check exit",
    r"ctest failed",
    r"CMake configure failed",
    r"CMake build failed",
    r"makensis failed",
    r"FAIL ",
    r"security",
    r"signature verify failed",
]


def classify(text: str) -> str:
    if any(re.search(p, text, re.I) for p in HARD) and not any(
        re.search(p, text, re.I) for p in TRANSIENT
    ):
        # Defender / tests / compiler always win over a coincidental 503.
        if any(re.search(p, text, re.I) for p in [
            r"Windows Defender detection",
            r"startup-check exit",
            r"ctest failed",
            r"CMake build failed",
            r"makensis failed",
        ]):
            return "HARD"
    if any(re.search(p, text, re.I) for p in TRANSIENT):
        return "TRANSIENT"
    if any(re.search(p, text, re.I) for p in DRIFT):
        return "DRIFT"
    return "HARD"


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--log-file")
    args = ap.parse_args()
    text = Path(args.log_file).read_text(errors="replace") if args.log_file else sys.stdin.read()
    kind = classify(text)
    print(kind)
    return 0


if __name__ == "__main__":
    sys.exit(main())
