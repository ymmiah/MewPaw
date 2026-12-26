#!/usr/bin/env python3
"""Packaging identity + workflow gates. Run from repo root."""
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[3]


def main() -> int:
    r = subprocess.run(
        [sys.executable, str(ROOT / "scripts/verify_package.py"), "repo"],
        cwd=ROOT,
    )
    if r.returncode != 0:
        return r.returncode
    r = subprocess.run(
        [sys.executable, str(ROOT / "scripts/repair_packaging.py"), "--check"],
        cwd=ROOT,
        capture_output=True,
        text=True,
    )
    print(r.stdout)
    if r.returncode != 0:
        print(r.stderr)
        print("FAIL repair_packaging.py found drift; tree is not consistent")
        return 1
    print("PASS repair_packaging.py reports a consistent tree")
    return 0


if __name__ == "__main__":
    sys.exit(main())
