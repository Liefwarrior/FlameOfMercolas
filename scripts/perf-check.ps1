<#
perf-check.ps1 -- the 60 fps gate. Runs the scenes that cost the most, at
1920x1080, on a hidden desktop, and fails if any of them drops under 60 --
the min (the single worst frame) or the 1% low (the slowest hundredth of
frames, averaged).

    pwsh -NoProfile -File scripts\perf-check.ps1
    pwsh -NoProfile -File scripts\perf-check.ps1 -Exe dist\granadad.exe -Seconds 20
    pwsh -NoProfile -File scripts\perf-check.ps1 -Scene street-19,fight -Shots

Every scene is the game's own --perf-log hold: the scripted line puts you
there, then the world runs live for one untimed second (loads) and -Seconds
timed ones, vsync off, HUD and 3D every frame. Each scene writes
<OutDir>\<scene>.log (summary up top, per-system ms, then one CSV row per
frame) and the table at the end is what you paste.

Nothing opens on your screen: every run goes through run-hidden.ps1, and if
that launcher isn't there the script launches nothing and fails.

ASCII ONLY (Windows PowerShell 5.1 reads a BOM-less .ps1 as ANSI). Run it
under pwsh.
#>

[CmdletBinding()]
param(
    [string] $Exe,
    [string] $ContentDir,
    [string] $OutDir,
    [string] $Launcher,
    [int] $Seconds = 15,
    [double] $Floor = 60.0,
    [string[]] $Scene,
    [switch] $Shots
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $Exe)        { $Exe        = Join-Path $repoRoot 'dist\granadad.exe' }
if (-not $ContentDir) { $ContentDir = Join-Path $repoRoot 'content' }
if (-not $OutDir)     { $OutDir     = Join-Path $repoRoot 'dist\perf' }
if (-not $Launcher) {
    foreach ($candidate in @((Join-Path $PSScriptRoot 'run-hidden.ps1'),
                             'C:\repositories\fom-s1\scripts\run-hidden.ps1')) {
        if (Test-Path -LiteralPath $candidate) { $Launcher = $candidate; break }
    }
}
if (-not $Launcher -or -not (Test-Path -LiteralPath $Launcher)) {
    Write-Host 'FAILED: no run-hidden.ps1 to launch through -- launching nothing. Pass -Launcher.' -ForegroundColor Red
    exit 2
}
if (-not (Test-Path -LiteralPath $Exe)) {
    Write-Host "FAILED: $Exe is missing." -ForegroundColor Red
    exit 2
}
$Exe = (Resolve-Path -LiteralPath $Exe).Path
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$OutDir = (Resolve-Path -LiteralPath $OutDir).Path

# The scenes. The street at three hours with the crowd out (16 is the
# population gate's own hour), the taproom, the piers, the outfall dungeon,
# and a fight under the ward: the door-keeper wakes at the stair's foot and
# comes for you.
$scenes = [ordered]@{
    'street-08' = '--smoke=0 --hold --time=8'
    'street-16' = '--smoke=0 --hold --time=16'
    'street-19' = '--smoke=0 --hold --time=19'
    'street-22' = '--smoke=0 --hold --time=22'
    'taproom'   = '--threshold=gull --time=20'
    'piers'     = '--threshold=piers --time=9'
    'dungeon'   = '--world=outfall_dungeon --spawn=104,60,9 --yaw=270 --smoke=0 --hold'
    'fight'     = '--world=outfall_dungeon --spawn=102,60,8 --yaw=270 --smoke=0 --hold'
}

# -Scene a,b through `pwsh -File` arrives as one string; take it apart.
if ($Scene) { $Scene = @($Scene | ForEach-Object { $_ -split ',' } | Where-Object { $_ }) }
foreach ($wanted in @($Scene | Where-Object { $_ })) {
    if (-not $scenes.Contains($wanted)) {
        Write-Host "FAILED: no scene called '$wanted' (have: $($scenes.Keys -join ', '))." -ForegroundColor Red
        exit 2
    }
}

$env:GRANADAD_CONTENT_DIR = $ContentDir
Write-Host "=== perf-check: $Exe"
Write-Host "    content $ContentDir"
Write-Host "    1920x1080, $Seconds s per scene, floor $Floor fps (min and 1% low)"

$rows = @()
$failed = $false
foreach ($name in $scenes.Keys) {
    if ($Scene -and ($Scene -notcontains $name)) { continue }
    $log = Join-Path $OutDir "$name.log"
    $out = Join-Path $OutDir "$name.out.txt"
    if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
    $cmd = "$($scenes[$name]) --width=1920 --height=1080 --scale=1 --perf-seconds=$Seconds --perf-log=$log"
    if ($Shots) { $cmd += " --screenshot=$(Join-Path $OutDir "$name.png")" }
    & pwsh -NoProfile -File $Launcher -Exe $Exe -Arguments:$cmd -Log $out -TimeoutSec ($Seconds + 180) | Out-Null
    if (-not (Test-Path -LiteralPath $log)) {
        Write-Host ("  {0,-10} NO LOG -- see {1}" -f $name, $out) -ForegroundColor Red
        $failed = $true
        continue
    }
    $vals = @{}
    foreach ($line in Get-Content -LiteralPath $log -TotalCount 12) {
        if ($line -match '^# (\w+) ([0-9.]+)$') { $vals[$Matches[1]] = [double]$Matches[2] }
    }
    $renderer = ''
    $first = Get-Content -LiteralPath $log -TotalCount 2 | Select-Object -Last 1
    if ($first -match ' on (.+)$') { $renderer = $Matches[1] }
    $ok = ($vals['min_fps'] -ge $Floor) -and ($vals['one_percent_low_fps'] -ge $Floor)
    if (-not $ok) { $failed = $true }
    $rows += [pscustomobject]@{
        Scene = $name
        Min = [math]::Round($vals['min_fps'], 1)
        Low1 = [math]::Round($vals['one_percent_low_fps'], 1)
        Avg = [math]::Round($vals['avg_fps'], 1)
        Frames = [int]$vals['frames']
        Verdict = if ($ok) { 'ok' } else { 'UNDER' }
        Renderer = $renderer
        Worst = @(Get-Content -LiteralPath $log | Where-Object { $_ -like '#   frame *' } | Select-Object -First 3)
    }
}

Write-Host ''
Write-Host '  scene        min   1%low     avg  frames  verdict  renderer'
foreach ($r in $rows) {
    $line = '  {0,-10} {1,6} {2,7} {3,7} {4,7}  {5,-7}  {6}' -f $r.Scene, $r.Min, $r.Low1, $r.Avg, $r.Frames, $r.Verdict, $r.Renderer
    if ($r.Verdict -eq 'ok') { Write-Host $line } else { Write-Host $line -ForegroundColor Red }
    # The slowest frames and what ate them. Run it again: a stall at the same
    # frame every time is ours, one that moves is the machine.
    if ($r.Verdict -ne 'ok') { foreach ($w in $r.Worst) { Write-Host ('               ' + $w.TrimStart('#').Trim()) } }
}
Write-Host ''
if ($rows.Count -eq 0) { $failed = $true }
if ($failed) {
    Write-Host "=== UNDER $Floor -- see the per-system ms at the top of each log in $OutDir" -ForegroundColor Red
    exit 1
}
Write-Host "=== PASS -- every scene held $Floor or better" -ForegroundColor Green
exit 0
