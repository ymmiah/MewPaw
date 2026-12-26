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
    $candidates += Get-ChildItem $platform -Recurse -Filter MpCmdRun.exe -ErrorAction SilentlyContinue |
      Where-Object { $_.FullName -notmatch '\\X86\\' }
  }
  $legacy = Join-Path ${env:ProgramFiles} "Windows Defender\MpCmdRun.exe"
  if (Test-Path $legacy) { $candidates += Get-Item $legacy }
  if (-not $candidates) {
    $candidates += Get-ChildItem $platform -Recurse -Filter MpCmdRun.exe -ErrorAction SilentlyContinue
  }
  return $candidates | Sort-Object FullName -Descending | Select-Object -First 1
}

function Ensure-DefenderReady {
  foreach ($name in @("WinDefend", "WdNisSvc")) {
    $svc = Get-Service $name -ErrorAction SilentlyContinue
    if (-not $svc) {
      Write-Host "$name service not present"
      continue
    }
    Write-Host "$name status=$($svc.Status) start=$($svc.StartType)"
    if ($svc.Status -ne "Running") {
      try {
        if ($svc.StartType -eq "Disabled") {
          Set-Service $name -StartupType Manual
        }
        Start-Service $name
      } catch {
        Write-Host "Start-Service $name failed: $_"
      }
    }
  }
  $deadline = (Get-Date).AddSeconds(60)
  do {
    $svc = Get-Service WinDefend -ErrorAction SilentlyContinue
    if ($svc -and $svc.Status -eq "Running") {
      try {
        $status = Get-MpComputerStatus
        Write-Host "Defender AMRunningMode=$($status.AMRunningMode) AntivirusEnabled=$($status.AntivirusEnabled)"
        return
      } catch {
        Write-Host "Get-MpComputerStatus not ready: $_"
      }
    }
    Start-Sleep -Seconds 5
  } while ((Get-Date) -lt $deadline)
  throw "WinDefend did not become ready for MpCmdRun scans"
}

if (-not (Test-Path -LiteralPath $Path)) { throw "Defender scan target missing: $Path" }
$abs = (Resolve-Path -LiteralPath $Path).Path
Ensure-DefenderReady
$mp = Find-MpCmdRun
if (-not $mp) { throw "MpCmdRun.exe not found - Defender scan gate cannot run" }
Write-Host "Using $($mp.FullName)"

try {
  & $mp.FullName -SignatureUpdate | Out-Host
} catch {
  Write-Host "SignatureUpdate skipped: $_"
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

$attempts = 4
for ($attempt = 1; $attempt -le $attempts; $attempt++) {
  Write-Host "MpCmdRun scan $abs (attempt $attempt/$attempts)"
  Write-Host "MpCmdRun copy $copy"
  $output = & $mp.FullName -Scan -ScanType 3 -File $copy 2>&1 | ForEach-Object { "$_" }
  $code = $LASTEXITCODE
  $output | ForEach-Object { Write-Host $_ }
  Write-Host "MpCmdRun exit $code for $abs"
  $text = ($output -join "`n")

  $log = Join-Path $env:TEMP "MpCmdRun.log"
  if (Test-Path $log) {
    Write-Host "=== MpCmdRun.log (tail) ==="
    Get-Content $log -Tail 40 -Encoding Unicode -ErrorAction SilentlyContinue |
      ForEach-Object { Write-Host $_ }
  }

  if ($text -match "(?i)found [1-9][0-9]* threat" -or $text -match "(?i)threat\s*:") {
    throw "Windows Defender detection on $abs"
  }
  if ($text -match "0x800106ba" -and $attempt -lt $attempts) {
    Write-Host "WinDefend RPC unavailable; waiting and retrying"
    Ensure-DefenderReady
    Start-Sleep -Seconds 10
    continue
  }
  if ($code -eq 2 -and $text -match "(?i)threat") {
    throw "Windows Defender detection (exit 2) on $abs"
  }
  if ($code -ne 0) {
    throw "Windows Defender scan failed (exit $code) on $abs"
  }
  if ($text -notmatch "(?i)scan finished") {
    throw "Windows Defender scan did not finish for $abs"
  }
  Write-Host "Defender scan clean: $abs"
  exit 0
}
throw "Windows Defender scan failed after $attempts attempts on $abs"
