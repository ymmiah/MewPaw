# End-to-end Windows package verification.
# Fails on PE/identity/checksum problems, a silent install that cannot
# launch --startup-check, or a Windows Defender detection.
# Usage:
#   verify-windows.ps1 -Dist dist -Stage stage [-Msix path] [-SkipInstall]
param(
  [string]$Dist = "dist",
  [string]$Stage = "stage",
  [string]$Msix = "",
  [switch]$SkipInstall
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not (Test-Path (Join-Path $root "packaging/VERSION"))) {
  $root = (Get-Location).Path
}
$ver = (Get-Content (Join-Path $root "packaging/VERSION") -Raw).Trim()
$setup = Join-Path $Dist "MewPaw-Setup-$ver-Windows-x64.exe"
$portable = Join-Path $Dist "MewPaw-$ver-Windows-x64-portable.zip"
$py = "python"
if (Get-Command python3 -ErrorAction SilentlyContinue) { $py = "python3" }

function Invoke-PyVerify([string]$kind, [string]$path) {
  & $py (Join-Path $root "scripts/verify_package.py") $kind $path
  if ($LASTEXITCODE -ne 0) { throw "verify_package.py $kind failed" }
}

Write-Host "=== Source packaging identity ==="
& $py (Join-Path $root "scripts/verify_package.py") repo
if ($LASTEXITCODE -ne 0) { throw "repo packaging identity failed" }

if (Test-Path $Stage) {
  Write-Host "=== Staged payload identity ==="
  Invoke-PyVerify "windows-stage" $Stage
}

if (-not (Test-Path $setup)) { throw "missing installer $setup" }
if (-not (Test-Path $portable)) { throw "missing portable zip $portable" }

Write-Host "=== Installer / portable PE + zip gates ==="
Invoke-PyVerify "windows-installer" $setup
Invoke-PyVerify "windows-portable" $portable

Write-Host "=== SHA-256 checksums ==="
$sums = Join-Path $Dist "SHA256SUMS-windows.txt"
$lines = @()
foreach ($f in @($setup, $portable)) {
  $h = (Get-FileHash $f -Algorithm SHA256).Hash.ToLower()
  $lines += "$h  $(Split-Path $f -Leaf)"
  Write-Host "$h  $(Split-Path $f -Leaf)"
}
if ($Msix -and (Test-Path $Msix)) {
  Invoke-PyVerify "windows-msix" $Msix
  $h = (Get-FileHash $Msix -Algorithm SHA256).Hash.ToLower()
  $lines += "$h  $(Split-Path $Msix -Leaf)"
}
$lines | Set-Content $sums
Get-Content $sums | ForEach-Object {
  $digest, $name = $_.Split(" ", 2, [System.StringSplitOptions]::RemoveEmptyEntries)
  $got = (Get-FileHash (Join-Path $Dist $name) -Algorithm SHA256).Hash.ToLower()
  if ($got -ne $digest) { throw "checksum mismatch $name" }
}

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

Write-Host "=== Windows Defender CLI scan ==="
$mp = Find-MpCmdRun
if (-not $mp) { throw "MpCmdRun.exe not found - Defender scan gate cannot run" }
$scanTargets = @($setup, $portable)
if (Test-Path (Join-Path $Stage "mewpaw.exe")) {
  $scanTargets += (Join-Path $Stage "mewpaw.exe")
}
if ($Msix -and (Test-Path $Msix)) { $scanTargets += $Msix }
foreach ($target in $scanTargets) {
  Write-Host "MpCmdRun scan $target"
  & $mp.FullName -Scan -ScanType 3 -File $target
  $code = $LASTEXITCODE
  Write-Host "MpCmdRun exit $code for $target"
  if ($code -ne 0) {
    throw "Windows Defender detection or scan failure (exit $code) on $target"
  }
}

if (-not $SkipInstall) {
  Write-Host "=== Silent isolated install + startup-check ==="
  $installDir = Join-Path $env:LOCALAPPDATA "Programs\MewPaw"
  if (Test-Path $installDir) { Remove-Item $installDir -Recurse -Force }
  $p = Start-Process -FilePath $setup -ArgumentList "/S" -Wait -PassThru
  if ($p.ExitCode -ne 0) { throw "silent installer exit $($p.ExitCode)" }
  $installed = Join-Path $installDir "mewpaw.exe"
  if (-not (Test-Path $installed)) { throw "silent install did not produce $installed" }
  $smoke = Start-Process -FilePath $installed -ArgumentList "--startup-check" -Wait -PassThru -NoNewWindow
  if ($smoke.ExitCode -ne 0) { throw "installed mewpaw.exe --startup-check exit $($smoke.ExitCode)" }
  Write-Host "Installed startup-check OK"

  Write-Host "=== Portable extract + startup-check ==="
  $portDir = Join-Path $env:RUNNER_TEMP "mewpaw-portable-verify"
  if (-not $env:RUNNER_TEMP) { $portDir = Join-Path $env:TEMP "mewpaw-portable-verify" }
  if (Test-Path $portDir) { Remove-Item $portDir -Recurse -Force }
  New-Item -ItemType Directory -Force $portDir | Out-Null
  & "$env:ProgramFiles\7-Zip\7z.exe" x $portable "-o$portDir" -y -bso0
  if ($LASTEXITCODE -ne 0) { throw "portable extract failed" }
  $portExe = Join-Path $portDir "mewpaw.exe"
  if (-not (Test-Path $portExe)) { throw "portable extract missing mewpaw.exe" }
  $psmoke = Start-Process -FilePath $portExe -ArgumentList "--startup-check" -Wait -PassThru -NoNewWindow
  if ($psmoke.ExitCode -ne 0) { throw "portable mewpaw.exe --startup-check exit $($psmoke.ExitCode)" }
  Write-Host "Portable startup-check OK"
}

Write-Host "Windows package verification passed"
