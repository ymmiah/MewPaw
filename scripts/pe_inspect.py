#!/usr/bin/env python3
"""Minimal PE / NSIS inspector used by packaging gates.

Reads VersionInfo strings, the application manifest, Authenticode
presence, and the NSIS firstheader. No third-party modules.
"""
from __future__ import annotations

import argparse
import struct
import sys
from pathlib import Path


class PeError(Exception):
    pass


def _u16(data: bytes, off: int) -> int:
    return struct.unpack_from("<H", data, off)[0]


def _u32(data: bytes, off: int) -> int:
    return struct.unpack_from("<I", data, off)[0]


def parse_pe(data: bytes) -> dict:
    if len(data) < 64 or data[:2] != b"MZ":
        raise PeError("not an MZ executable")
    e_lfanew = _u32(data, 0x3C)
    if e_lfanew + 24 > len(data) or data[e_lfanew : e_lfanew + 4] != b"PE\0\0":
        raise PeError("missing PE signature")
    machine, nsec, _ts, _sym, _nsym, optsz, chars = struct.unpack_from(
        "<HHIIIHH", data, e_lfanew + 4
    )
    magic = _u16(data, e_lfanew + 24)
    if magic == 0x10B:
        pe32plus = False
        dd_off = e_lfanew + 24 + 96
        checksum = _u32(data, e_lfanew + 24 + 64)
        subsystem = _u16(data, e_lfanew + 24 + 68)
    elif magic == 0x20B:
        pe32plus = True
        dd_off = e_lfanew + 24 + 112
        checksum = _u32(data, e_lfanew + 24 + 64)
        subsystem = _u16(data, e_lfanew + 24 + 68)
    else:
        raise PeError(f"unknown optional header magic 0x{magic:x}")
    num_rva = _u32(data, dd_off - 4)
    dirs = []
    for i in range(min(num_rva, 16)):
        dirs.append(struct.unpack_from("<II", data, dd_off + i * 8))
    sections = []
    sec_off = e_lfanew + 24 + optsz
    for i in range(nsec):
        off = sec_off + i * 40
        name = data[off : off + 8].split(b"\0", 1)[0].decode("ascii", "replace")
        vsz, va, rsz, raw = struct.unpack_from("<IIII", data, off + 8)
        sections.append(
            {"name": name, "va": va, "vsz": vsz, "raw": raw, "rsz": rsz}
        )
    last = 0
    for s in sections:
        last = max(last, s["raw"] + s["rsz"])
    cert = dirs[4] if len(dirs) > 4 else (0, 0)
    return {
        "machine": machine,
        "pe32plus": pe32plus,
        "characteristics": chars,
        "subsystem": subsystem,
        "checksum": checksum,
        "sections": sections,
        "overlay_off": last,
        "overlay_size": max(0, len(data) - last),
        "cert_off": cert[0],
        "cert_size": cert[1],
        "size": len(data),
    }


def _rva_to_off(sections: list, rva: int) -> int | None:
    for s in sections:
        span = max(s["vsz"], s["rsz"])
        if s["va"] <= rva < s["va"] + span:
            return s["raw"] + (rva - s["va"])
    return None


def _utf16_strings(blob: bytes) -> list[str]:
    out = []
    i = 0
    n = len(blob)
    while i + 1 < n:
        if blob[i + 1] == 0 and 32 <= blob[i] < 127:
            chars = []
            j = i
            while j + 1 < n and blob[j + 1] == 0 and 32 <= blob[j] < 127:
                chars.append(chr(blob[j]))
                j += 2
            if len(chars) >= 2:
                out.append("".join(chars))
            i = j
        else:
            i += 1
    return out


def version_strings(data: bytes) -> dict[str, str]:
    """Best-effort VersionInfo key/value pairs from UTF-16 resources."""
    keys = [
        "Comments",
        "CompanyName",
        "FileDescription",
        "FileVersion",
        "InternalName",
        "LegalCopyright",
        "OriginalFilename",
        "ProductName",
        "ProductVersion",
    ]
    found: dict[str, str] = {}
    strings = _utf16_strings(data)
    for i, s in enumerate(strings):
        if s in keys and i + 1 < len(strings) and strings[i + 1] not in keys:
            found[s] = strings[i + 1]
    return found


def manifest_xml(data: bytes) -> str:
    start = data.find(b"<assembly")
    if start < 0:
        return ""
    end = data.find(b"</assembly>", start)
    if end < 0:
        return ""
    return data[start : end + len(b"</assembly>")].decode("utf-8", "replace")


def nsis_firstheader(data: bytes, overlay_off: int) -> dict | None:
    # NSIS scans 512-byte aligned blocks for 0xDEADBEEF + NullsoftInst.
    magic = b"\xef\xbe\xad\xdeNullsoftInst"
    start = overlay_off - (overlay_off % 512)
    for off in range(max(0, start - 512), min(len(data) - 28, start + 4096), 512):
        if data[off + 4 : off + 20] == magic:
            flags, sig, nsinst, hdr_len, all_len = struct.unpack_from(
                "<IIIII", data, off
            )
            # sig is 0xDEADBEEF as uint32 LE already consumed; re-read cleanly
            flags = _u32(data, off)
            header_len = _u32(data, off + 20)
            total_len = _u32(data, off + 24)
            return {
                "offset": off,
                "flags": flags,
                "header_len": header_len,
                "total_len": total_len,
            }
    # Fallback: search anywhere aligned
    idx = data.find(magic)
    if idx >= 4 and (idx - 4) % 512 == 0:
        off = idx - 4
        return {
            "offset": off,
            "flags": _u32(data, off),
            "header_len": _u32(data, off + 20),
            "total_len": _u32(data, off + 24),
        }
    return None


def inspect_file(path: Path) -> dict:
    data = path.read_bytes()
    info = parse_pe(data)
    info["path"] = str(path)
    info["version"] = version_strings(data)
    info["manifest"] = manifest_xml(data)
    info["nsis"] = nsis_firstheader(data, info["overlay_off"])
    info["as_invoker"] = 'level="asInvoker"' in info["manifest"] or "level='asInvoker'" in info["manifest"]
    info["require_admin"] = "requireAdministrator" in info["manifest"]
    return info


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("exe")
    args = ap.parse_args()
    try:
        info = inspect_file(Path(args.exe))
    except PeError as exc:
        print(f"FAIL {exc}")
        return 1
    print(f"path={info['path']}")
    print(f"size={info['size']} machine=0x{info['machine']:04x} pe32plus={info['pe32plus']}")
    print(f"overlay={info['overlay_size']} signed={bool(info['cert_size'])}")
    print(f"asInvoker={info['as_invoker']} requireAdministrator={info['require_admin']}")
    for k, v in info["version"].items():
        print(f"  {k}={v}")
    if info["nsis"]:
        print(f"nsis firstheader @ {info['nsis']['offset']} total={info['nsis']['total_len']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
