# Builds the release: the game folder made fresh from the disc image (tools/build.py: the disc's own config.pc and empty
# saves, no test leftovers), our ddraw.dll, the launcher, settings and readme.
# Usage: powershell -ExecutionPolicy Bypass -File tools/make_dist.ps1 [-Iso iso\bblit_2001.iso]
# Writes "dist\Bugs Bunny Lost in Time\" and dist\BugsBunnyLostInTime-Revived.zip. Needs Python, 7-Zip and Visual
# Studio 2022 (C++).
param([string]$Iso = "")
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root "dist"
$game = Join-Path $dist "Bugs Bunny Lost in Time"
$zip = Join-Path $dist "BugsBunnyLostInTime-Revived.zip"
$sevenZip = "$env:ProgramFiles\7-Zip\7z.exe"
if (-not (Test-Path $sevenZip)) { throw "7-Zip not found: $sevenZip" }

& (Join-Path $root "build.bat")
if ($LASTEXITCODE) { throw "build failed" }

Remove-Item $dist -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $game | Out-Null
$buildArgs = @((Join-Path $root "tools\build.py"), "--out", $game)
if ($Iso) { $buildArgs += @("--iso", $Iso) }
& python @buildArgs
if ($LASTEXITCODE) { throw "game folder build failed" }

$files = @{
    "wrapper\build\ddraw\Release\ddraw.dll"          = "bin"
    "wrapper\build\launcher\Release\BugsBunny.exe"   = "."
    "wrapper\BugsBunnyRevived.ini"                   = "."
    "docs\README-Revived.txt"                        = "."
}
foreach ($f in $files.Keys) {
    $src = Join-Path $root $f
    if (-not (Test-Path $src)) { throw "missing from the release: $f" }
    Copy-Item $src (Join-Path $game $files[$f])
}
# everything the game reads must be there (the release is complete: no disc, no install)
$needed = "bin\bugs.exe", "bin\ddraw.dll", "bin\config.pc", "bin\Savedata.dat", "bze\title.bze", "bze\Loading.bze",
          "speeches\Speech00.xa", "speeches\Speech05.xa", "track\Track2.xa", "data\default.bmp", "BugsBunny.exe",
          "BugsBunnyRevived.ini"
foreach ($n in $needed) { if (-not (Test-Path (Join-Path $game $n))) { throw "missing from the release: $n" } }

& $sevenZip a -tzip -mx=7 $zip $game | Out-Null
if ($LASTEXITCODE) { throw "zip failed" }
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash
Write-Output "$zip ($([math]::Round((Get-Item $zip).Length / 1MB)) MB) SHA-256 $hash"
