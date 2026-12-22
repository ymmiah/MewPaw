# Generate MSIX tile assets from the shipped logo.png.
# Usage: make-assets.ps1 -Source stage\logo.png -OutDir stage\Assets
param(
  [Parameter(Mandatory = $true)][string]$Source,
  [Parameter(Mandatory = $true)][string]$OutDir
)
$ErrorActionPreference = "Stop"
if (-not (Test-Path $Source)) { throw "logo source missing: $Source" }
New-Item -ItemType Directory -Force $OutDir | Out-Null
Add-Type -AssemblyName System.Drawing
$src = [System.Drawing.Image]::FromFile((Resolve-Path $Source).Path)
try {
  $tiles = @(
    @{ Name = "StoreLogo.png";          W = 50;  H = 50 },
    @{ Name = "Square44x44Logo.png";    W = 44;  H = 44 },
    @{ Name = "Square150x150Logo.png";  W = 150; H = 150 },
    @{ Name = "Square310x310Logo.png";  W = 310; H = 310 },
    @{ Name = "Wide310x150Logo.png";    W = 310; H = 150 }
  )
  foreach ($t in $tiles) {
    $bmp = New-Object System.Drawing.Bitmap($t.W, $t.H)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    try {
      # Midnight background so the emblem reads on every tile.
      $g.Clear([System.Drawing.ColorTranslator]::FromHtml("#0D1117"))
      $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
      $side = [Math]::Min($t.W, $t.H)
      $x = [int](($t.W - $side) / 2); $y = [int](($t.H - $side) / 2)
      $g.DrawImage($src, $x, $y, $side, $side)
      $bmp.Save((Join-Path $OutDir $t.Name), [System.Drawing.Imaging.ImageFormat]::Png)
    } finally { $g.Dispose(); $bmp.Dispose() }
    Write-Host "asset $($t.Name) $($t.W)x$($t.H)"
  }
} finally { $src.Dispose() }
