# Runs bin\bugs.exe from game\ (or -Game) on a hidden desktop of its own (tools/deskrun.c): nothing appears on the
# user's screen, nothing is heard (BB_MUTE) and the real keyboard is not read (BB_BACKGROUND_INPUT): the game sees
# only the scripted keys of -Keys ("8:Enter 12+3:Right": at 8 s press Enter, at 12 s hold Right for 3 s).
# Our ddraw.dll saves the frames it shows to game\shots every -ShotsEvery seconds (BB_SHOTS); the log is
# game\bin\ddraw_log.txt, printed at the end.
# Usage: powershell -File tools/run_test.ps1 [-Seconds 40] [-ShotsEvery 2] [-LogLevel 2] [-Keys "..."]
#        [-Ini "display.width=1280;game.language=it"] [-WinShots 5] [-KeepSave] [-Sound] [-Game "dist\..."]
#        [-Launcher]   (start through BugsBunny.exe)
# The player's config.pc and saves are put aside and come back after the test (unless -KeepSave).
param([int]$Seconds = 40, [double]$ShotsEvery = 2, [int]$LogLevel = 2, [string]$Keys = "", [string]$Ini = "",
      [hashtable]$Extra = @{}, [int]$WinShots = 0, [switch]$KeepSave, [switch]$Sound, [string]$Game = "",
      [switch]$Launcher)

$root = Split-Path -Parent $PSScriptRoot
$game = if ($Game) { (Resolve-Path $Game).Path } else { Join-Path $root "game" }
$deskrun = Join-Path $root "wrapper\build\tools\Release\deskrun.exe"
$out = Join-Path $root "scratch\test"
New-Item -ItemType Directory -Force $out | Out-Null
if (Get-Process "bugs" -ErrorAction SilentlyContinue) { Write-Error "the game is already running"; exit 1 }

$bin = Join-Path $game "bin"
$saveFiles = Get-ChildItem $bin -File | Where-Object { $_.Name -match '^(config\.pc|Savedata\.dat|Savegame\d\.dat|bugs\.ini)$' }
$backup = Join-Path $out "save.player"
Remove-Item $backup -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $backup | Out-Null
$saveFiles | Copy-Item -Destination $backup

Remove-Item (Join-Path $game "shots\*") -ErrorAction SilentlyContinue
Remove-Item (Join-Path $bin "ddraw_log.txt") -ErrorAction SilentlyContinue
$env:BB_LOG_LEVEL = $LogLevel
$env:BB_SHOTS = $ShotsEvery.ToString([cultureinfo]::InvariantCulture)
$env:BB_BACKGROUND_INPUT = 1
$env:BB_MUTE = if ($Sound) { "0" } else { "1" }
$env:BB_TEST_KEYS = $Keys
foreach ($k in $Extra.Keys) { Set-Item "env:$k" $Extra[$k] }

$iniPath = Join-Path $game "BugsBunnyRevived.ini"
$iniBackup = Get-Content $iniPath -Raw
foreach ($set in ($Ini -split ';' | Where-Object { $_ })) {
    # "section.key=value"
    $sk, $value = $set -split '=', 2
    $section, $key = $sk -split '\.', 2
    $in = $false; $done = $false
    $lines = foreach ($l in (Get-Content $iniPath)) {
        if ($l -match '^\[(.+)\]') { $in = $matches[1] -eq $section }
        if ($in -and -not $done -and $l -match "^$key\s*=") { "$key=$value"; $done = $true } else { $l }
    }
    Set-Content $iniPath $lines
}

Remove-Item (Join-Path $out "win_*.bmp") -ErrorAction SilentlyContinue
if ($Launcher) { & $deskrun $Seconds $WinShots $out (Join-Path $game "BugsBunny.exe") }
else { & $deskrun $Seconds $WinShots $out (Join-Path $bin "bugs.exe") }
"exit code $LASTEXITCODE"
Set-Content $iniPath $iniBackup -NoNewline
if (-not $KeepSave) {
    Get-ChildItem $bin -File | Where-Object { $_.Name -match '^(config\.pc|Savedata\.dat|Savegame\d\.dat|bugs\.ini)$' } | Remove-Item
    Get-ChildItem $backup -File | Copy-Item -Destination $bin
}
foreach ($k in @("BB_LOG_LEVEL", "BB_SHOTS", "BB_BACKGROUND_INPUT", "BB_MUTE", "BB_TEST_KEYS") + @($Extra.Keys)) {
    Remove-Item "env:$k" -ErrorAction SilentlyContinue
}
"--- ddraw_log.txt"
Get-Content (Join-Path $bin "ddraw_log.txt") -Tail 60
"--- shots"
Get-ChildItem (Join-Path $game "shots") -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Name
