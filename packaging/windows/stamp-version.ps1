# Stamp MewPaw identity onto a PE file (typically the CEF bootstrap
# copied to mewpaw.exe). Keeps the existing application manifest.
# Usage: stamp-version.ps1 -Path stage\mewpaw.exe -Version 0.2.2
param(
  [Parameter(Mandatory = $true)][string]$Path,
  [Parameter(Mandatory = $true)][string]$Version,
  [string]$ProductName = "MewPaw",
  [string]$CompanyName = "Yasin Mohammed Miah",
  [string]$FileDescription = "MewPaw - privacy-first browser by Mewlith",
  [string]$OriginalFilename = "mewpaw.exe",
  [string]$InternalName = "mewpaw",
  [string]$LegalCopyright = "Copyright (c) 2026 Yasin Mohammed Miah"
)
$ErrorActionPreference = "Stop"
if (-not (Test-Path $Path)) { throw "stamp target missing: $Path" }

$parts = $Version.Split(".")
while ($parts.Count -lt 4) { $parts += "0" }
$verCsv = ($parts[0..3] -join ",")
$verDot = ($parts[0..3] -join ".")

Add-Type -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public static class MewPawPeStamp {
  [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
  static extern IntPtr BeginUpdateResource(string pFileName, bool bDeleteExistingResources);
  [DllImport("kernel32.dll", SetLastError = true)]
  static extern bool UpdateResource(IntPtr hUpdate, IntPtr lpType, IntPtr lpName, ushort wLanguage, byte[] lpData, uint cbData);
  [DllImport("kernel32.dll", SetLastError = true)]
  static extern bool EndUpdateResource(IntPtr hUpdate, bool fDiscard);

  static readonly IntPtr RT_VERSION = (IntPtr)16;

  static void Align(List<byte> buf) {
    while ((buf.Count % 4) != 0) buf.Add(0);
  }

  static void W(List<byte> buf, ushort v) {
    buf.Add((byte)(v & 0xff));
    buf.Add((byte)(v >> 8));
  }

  static void D(List<byte> buf, uint v) {
    buf.Add((byte)(v & 0xff));
    buf.Add((byte)((v >> 8) & 0xff));
    buf.Add((byte)((v >> 16) & 0xff));
    buf.Add((byte)((v >> 24) & 0xff));
  }

  static void WStr(List<byte> buf, string s) {
    foreach (char c in s) W(buf, c);
    W(buf, 0);
  }

  static byte[] StringEntry(string key, string value) {
    var buf = new List<byte>();
    W(buf, 0); W(buf, 0); W(buf, 1); // lengths patched later
    WStr(buf, key);
    Align(buf);
    WStr(buf, value ?? "");
    Align(buf);
    ushort wLength = (ushort)buf.Count;
    ushort wValueLength = (ushort)((value ?? "").Length + 1);
    buf[0] = (byte)(wLength & 0xff); buf[1] = (byte)(wLength >> 8);
    buf[2] = (byte)(wValueLength & 0xff); buf[3] = (byte)(wValueLength >> 8);
    return buf.ToArray();
  }

  static byte[] Block(string key, ushort valueLength, ushort type, byte[] value, byte[][] children) {
    var buf = new List<byte>();
    W(buf, 0); W(buf, valueLength); W(buf, type);
    WStr(buf, key);
    Align(buf);
    if (value != null) {
      buf.AddRange(value);
      Align(buf);
    }
    if (children != null) {
      foreach (var child in children) {
        buf.AddRange(child);
        Align(buf);
      }
    }
    ushort wLength = (ushort)buf.Count;
    buf[0] = (byte)(wLength & 0xff); buf[1] = (byte)(wLength >> 8);
    return buf.ToArray();
  }

  public static byte[] Build(string fileVersion, string product, string company,
      string description, string original, string internalName, string copyright,
      ushort v0, ushort v1, ushort v2, ushort v3) {
    var fixedInfo = new List<byte>();
    D(fixedInfo, 0xFEEF04BD);
    D(fixedInfo, 0x00010000);
    D(fixedInfo, ((uint)v0 << 16) | v1);
    D(fixedInfo, ((uint)v2 << 16) | v3);
    D(fixedInfo, ((uint)v0 << 16) | v1);
    D(fixedInfo, ((uint)v2 << 16) | v3);
    D(fixedInfo, 0x3F);
    D(fixedInfo, 0);
    D(fixedInfo, 0x00040004); // VOS_NT_WINDOWS32
    D(fixedInfo, 0x00000001); // VFT_APP
    D(fixedInfo, 0);
    D(fixedInfo, 0);
    D(fixedInfo, 0);

    var strings = new List<byte[]>();
    strings.Add(StringEntry("Comments", "https://github.com/ymmiah/MewPaw"));
    strings.Add(StringEntry("CompanyName", company));
    strings.Add(StringEntry("FileDescription", description));
    strings.Add(StringEntry("FileVersion", fileVersion));
    strings.Add(StringEntry("InternalName", internalName));
    strings.Add(StringEntry("LegalCopyright", copyright));
    strings.Add(StringEntry("OriginalFilename", original));
    strings.Add(StringEntry("ProductName", product));
    strings.Add(StringEntry("ProductVersion", fileVersion));

    var table = Block("040904B0", 0, 1, null, strings.ToArray());
    var sfi = Block("StringFileInfo", 0, 1, null, new[] { table });
    var trans = new List<byte>();
    W(trans, 0x0409); W(trans, 0x04B0);
    var varChild = Block("Translation", 4, 0, trans.ToArray(), null);
    var vfi = Block("VarFileInfo", 0, 1, null, new[] { varChild });
    return Block("VS_VERSION_INFO", 52, 0, fixedInfo.ToArray(), new[] { sfi, vfi });
  }

  public static void Stamp(string path, byte[] data) {
    IntPtr h = BeginUpdateResource(path, false);
    if (h == IntPtr.Zero) throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
    if (!UpdateResource(h, RT_VERSION, (IntPtr)1, 0x0409, data, (uint)data.Length)) {
      int err = Marshal.GetLastWin32Error();
      EndUpdateResource(h, true);
      throw new System.ComponentModel.Win32Exception(err);
    }
    if (!EndUpdateResource(h, false))
      throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
  }
}
"@

$blob = [MewPawPeStamp]::Build(
  $verDot, $ProductName, $CompanyName, $FileDescription,
  $OriginalFilename, $InternalName, $LegalCopyright,
  [uint16]$parts[0], [uint16]$parts[1], [uint16]$parts[2], [uint16]$parts[3]
)
[MewPawPeStamp]::Stamp((Resolve-Path $Path), $blob)
Write-Host "Stamped $Path as $ProductName $verDot ($OriginalFilename)"
