param(
  [string]$EnvName = "m5stack-core2",
  [string]$Tag = "",
  [switch]$NoBuild
)

$ErrorActionPreference = "Stop"

function Get-TagOrFallback {
  param([string]$ExplicitTag)

  if ($ExplicitTag -and $ExplicitTag.Trim().Length -gt 0) {
    return $ExplicitTag.Trim()
  }

  try {
    $t = (git describe --tags --abbrev=0 2>$null).Trim()
    if ($t.Length -gt 0) { return $t }
  } catch { }

  $dt = Get-Date -Format "yyyyMMdd-HHmmss"
  return "untagged-$dt"
}

function Require-File {
  param([string]$Path)
  if (-not (Test-Path $Path)) {
    throw "Hiányzó fájl: $Path"
  }
}

function Resolve-PioCmd {
  if (Get-Command pio -ErrorAction SilentlyContinue) { return "pio" }
  if (Get-Command platformio -ErrorAction SilentlyContinue) { return "platformio" }

  throw @"
Nem találom a PlatformIO CLI-t (se 'pio', se 'platformio') ebben a terminálban.

Megoldások:
1) VS Code: PlatformIO oldalsáv -> Quick Access -> "PIO Core CLI" terminál
   és ott futtasd újra: .\release.ps1

2) Ellenőrzés: platformio --version   vagy   pio --version
"@
}

# PlatformIO projekt gyökér ellenőrzés
Require-File ".\platformio.ini"

$relTag = Get-TagOrFallback -ExplicitTag $Tag
$releaseDir = Join-Path ".\releases" $relTag
New-Item -ItemType Directory -Force -Path $releaseDir | Out-Null

Write-Host "== Release készítés ==" -ForegroundColor Cyan
Write-Host "Env:  $EnvName"
Write-Host "Tag:  $relTag"
Write-Host "Kimenet: $releaseDir"
Write-Host ""

$PIO = $null
if (-not $NoBuild) {
  $PIO = Resolve-PioCmd
  Write-Host "CLI:  $PIO"
  Write-Host ""

  Write-Host ">> Build firmware..." -ForegroundColor Yellow
  & $PIO run -e $EnvName

  Write-Host ">> Build LittleFS..." -ForegroundColor Yellow
  & $PIO run -e $EnvName -t buildfs
} else {
  Write-Host ">> NoBuild: build lépés kihagyva (csak másolás)." -ForegroundColor Yellow
}

$buildDir = ".\.pio\build\$EnvName"

$toCopy = @(
  "$buildDir\firmware.bin",
  "$buildDir\bootloader.bin",
  "$buildDir\partitions.bin",
  "$buildDir\littlefs.bin",
  ".\platformio.ini",
  ".\partitions_16mb_littlefs.csv"
)

Write-Host ">> Másolás..." -ForegroundColor Yellow
foreach ($f in $toCopy) {
  if (Test-Path $f) {
    Copy-Item $f $releaseDir -Force
    Write-Host ("  OK   " + $f)
  } else {
    Write-Host ("  SKIP " + $f + " (nincs ilyen fájl)") -ForegroundColor DarkYellow
  }
}

# Commit info
try {
  $commit = (git rev-parse HEAD).Trim()
  $branch = (git rev-parse --abbrev-ref HEAD).Trim()
  $stamp  = Get-Date -Format "yyyy-MM-dd HH:mm:ss"

  @"
Tag:    $relTag
Branch: $branch
Commit: $commit
Date:   $stamp
Env:    $EnvName
CLI:    $PIO
"@ | Out-File (Join-Path $releaseDir "release-info.txt") -Encoding UTF8

  Write-Host "  OK   release-info.txt"
} catch {
  Write-Host "  SKIP release-info.txt (git info nem elérhető)" -ForegroundColor DarkYellow
}

Write-Host ""
Write-Host "KÉSZ ✅  Release mappa: $releaseDir" -ForegroundColor Green
