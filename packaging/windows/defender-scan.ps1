# Windows Defender file scan gate.
# Uses MpCmdRun.exe -Scan -ScanType 3 -File <absolute-path>.
# Fails on detections AND on scans that did not actually run.
# Usage: defender-scan.ps1 -Path dist\MewPaw-Setup-0.2.2-Windows-x64.exe
param(
  [Parameter(Mandatory = $true)][string]$Path
)
$ErrorActionPreference = "Stop"

function Find-MpCmdRun {
  $candidates = @()
  $platform = Join-Path $env:ProgramData "Microsoft\Windows Defender\Platform"
  if (Test-Path $platform) {
    $candidates += Get-ChildItem $platform -Recurse -Filter MpCmdRun.exe -ErrorAction SilentlyContinue
  }
  $legacy = Join-Path ${env:ProgramFiles} "Windows Defender\MpCmdRun.exe"
  if (Test-Path $legacy) { $candidates += Get-Item $legacy }
  return $candidates | Sort-Object FullName -Descending | Select-Object -First 1
}

if (-not (Test-Path -LiteralPath $Path)) { throw "Defender scan target missing: $Path" }
$abs = (Resolve-Path -LiteralPath $Path).Path
$mp = Find-MpCmdRun
if (-not $mp) { throw "MpCmdRun.exe not found - Defender scan gate cannot run" }

try {
  $svc = Get-Service WinDefend -ErrorAction SilentlyContinue
  if ($svc -and $svc.Status -ne "Running") {
    Write-Host "Starting WinDefend (was $($svc.Status))"
    Start-Service WinDefend
  }
} catch {
  Write-Host "WinDefend service check: $_"
}

try {
  Update-MpSignature -ErrorAction Stop
  Write-Host "Defender signatures updated"
} catch {
  Write-Host "Update-MpSignature skipped: $_"
}

# Scan a byte-identical copy on the system drive. GitHub Windows
# runners keep the workspace on D:, and MpCmdRun custom scans of
# relative or non-system paths can return 0x80508023 without scanning.
$scanDir = Join-Path $env:TEMP "mewpaw-defender-scan"
New-Item -ItemType Directory -Force $scanDir | Out-Null
$copy = Join-Path $scanDir ([IO.Path]::GetFileName($abs))
Copy-Item -LiteralPath $abs -Destination $copy -Force
$srcHash = (Get-FileHash -LiteralPath $abs -Algorithm SHA256).Hash
$copyHash = (Get-FileHash -LiteralPath $copy -Algorithm SHA256).Hash
if ($srcHash -ne $copyHash) { throw "Defender scan copy hash mismatch for $abs" }

Write-Host "MpCmdRun scan $abs"
Write-Host "MpCmdRun copy $copy"
$output = & $mp.FullName -Scan -ScanType 3 -File $copy 2>&1 | ForEach-Object { "$_" }
$code = $LASTEXITCODE
$output | ForEach-Object { Write-Host $_ }
Write-Host "MpCmdRun exit $code for $abs"

$log = Join-Path $env:TEMP "MpCmdRun.log"
if (Test-Path $log) {
  Write-Host "=== MpCmdRun.log (tail) ==="
  Get-Content $log -Tail 40 | ForEach-Object { Write-Host $_ }
}

$text = ($output -join "`n")
if ($text -match "(?i)threat|found [1-9][0-9]* threat") {
  throw "Windows Defender detection on $abs"
}
if ($code -eq 2) {
  throw "Windows Defender detection (exit 2) on $abs"
}
if ($code -ne 0) {
  throw "Windows Defender scan failed (exit $code) on $abs"
}
if ($text -notmatch "(?i)scan finished") {
  throw "Windows Defender scan did not finish for $abs"
}
Write-Host "Defender scan clean: $abs"
