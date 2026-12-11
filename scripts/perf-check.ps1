<#
perf-check.ps1 -- the 60 fps gate. Runs the scenes that cost the most, at
1920x1080, on a hidden desktop, and fails a scene whose 1% low (the slowest
hundredth of frames, averaged) is under 60, or that has more than -MaxUnder
single frames under 60 in any one run (3 by default). The owner's rule: one
slow frame in fifteen seconds is fine, a handful isn't. The min is still
printed, and so is the count.

    pwsh -NoProfile -File scripts\perf-check.ps1
    pwsh -NoProfile -File scripts\perf-check.ps1 -Exe dist\granadad.exe -Seconds 20
    pwsh -NoProfile -File scripts\perf-check.ps1 -Scene street-19,fight -Shots
    pwsh -NoProfile -File scripts\perf-check.ps1 -Runs 1     # one pass, quick

Every scene runs -Runs times (3 by default) and the table is the WORST of
them: the lowest min, the lowest 1% low, the lowest avg, the most frames
under the floor. One lucky run doesn't pass a scene.

Some scenes do things, and say so in their log (# lines after the frames),
and the scene fails if they didn't: the walk has to cover ground and turn,
the fight has to land blows (and take some), the journal has to be up for
the whole hold.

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
    [int] $Runs = 3,
    [double] $Floor = 60.0,
    [int] $MaxUnder = 3,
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
# comes for you, and you fight him -- guard on his tell, swing when he's open.
# Then the ones that aren't a still camera on an empty screen: the Tab notes
# up over the dusk street, the barter page mid-haggle at Brann's counter (the
# taproom has no counter -- the Gull sells across the bar in talk, not on
# this page), and a walk through the dusk street turning every corner.
$scenes = [ordered]@{
    'street-08' = '--smoke=0 --hold --time=8'
    'street-16' = '--smoke=0 --hold --time=16'
    'street-19' = '--smoke=0 --hold --time=19'
    'street-22' = '--smoke=0 --hold --time=22'
    'taproom'   = '--threshold=gull --time=20'
    'piers'     = '--threshold=piers --time=9'
    'dungeon'   = '--world=outfall_dungeon --spawn=104,60,9 --yaw=270 --smoke=0 --hold'
    'fight'     = '--world=outfall_dungeon --spawn=102,60,8 --yaw=270 --smoke=0 --hold --perf-drive=fight'
    'journal-19' = '--smoke=0 --hold --time=19 --perf-page=journal'
    'barter'    = '--shop=slide'
    'walk-19'   = '--smoke=0 --hold --time=19 --perf-drive=walk'
}

# What a scene has to prove it did, off the # lines its log ends with. Every
# run of it, not just one.
$proofs = @{
    'fight'      = @{ blows_landed = 1; blows_taken = 1 }
    'journal-19' = @{ page_up = 1 }
    'walk-19'    = @{ tiles_moved = 20; yaw_turned = 16384 }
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
Write-Host "    1920x1080, $Seconds s per scene, floor $Floor fps (1% low; at most $MaxUnder single frames under it per run)"

$rows = @()
$failed = $false
foreach ($name in $scenes.Keys) {
    if ($Scene -and ($Scene -notcontains $name)) { continue }
    $worst = $null
    $notes = @()
    for ($run = 1; $run -le $Runs; $run++) {
        $log = Join-Path $OutDir "$name.$run.log"
        $out = Join-Path $OutDir "$name.$run.out.txt"
        if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
        $cmd = "$($scenes[$name]) --width=1920 --height=1080 --scale=1 --perf-seconds=$Seconds --perf-log=$log"
        if ($Shots -and $run -eq 1) { $cmd += " --screenshot=$(Join-Path $OutDir "$name.png")" }
        & pwsh -NoProfile -File $Launcher -Exe $Exe -Arguments:$cmd -Log $out -TimeoutSec ($Seconds + 180) | Out-Null
        if (-not (Test-Path -LiteralPath $log)) {
            $notes += "run ${run}: NO LOG -- see $out"
            $failed = $true
            continue
        }
        # A scripted line that fell short put the camera somewhere else: that
        # run measured the wrong scene, and the scene fails.
        if ((Test-Path -LiteralPath $out) -and (Select-String -LiteralPath $out -SimpleMatch 'WARNING: scripted run landed' -Quiet)) {
            $notes += "run ${run}: the scripted line fell short -- not this scene; see $out"
            $failed = $true
        }
        $vals = @{}
        foreach ($line in Get-Content -LiteralPath $log) {
            if ($line -match '^# (\w+) ([0-9.]+)$') { $vals[$Matches[1]] = [double]$Matches[2] }
        }
        $renderer = ''
        $first = Get-Content -LiteralPath $log -TotalCount 2 | Select-Object -Last 1
        if ($first -match ' on (.+)$') { $renderer = $Matches[1] }
        if ($proofs.Contains($name)) {
            foreach ($key in $proofs[$name].Keys) {
                $got = if ($vals.Contains($key)) { $vals[$key] } else { -1 }
                if ($got -lt $proofs[$name][$key]) {
                    $notes += "run ${run}: $key $got, wanted at least $($proofs[$name][$key])"
                    $failed = $true
                }
            }
            $did = @($proofs[$name].Keys | Sort-Object | ForEach-Object { "$_ $($vals[$_])" }) -join ', '
            $notes += "run ${run}: $did"
        }
        # Frames under the floor in this run, counted off the log's own rows
        # (frame,ms,...): the summary only keeps the single worst.
        $budgetMs = 1000.0 / $Floor
        $under = 0
        foreach ($line in Get-Content -LiteralPath $log) {
            if ($line -match '^\d+,([0-9.]+),') { if ([double]$Matches[1] -gt $budgetMs) { $under++ } }
        }
        $this = [pscustomobject]@{
            Min = $vals['min_fps']; Low1 = $vals['one_percent_low_fps']; Avg = $vals['avg_fps']; Under = $under
            Frames = [int]$vals['frames']; Renderer = $renderer
            Worst = @(Get-Content -LiteralPath $log | Where-Object { $_ -like '#   frame *' } | Select-Object -First 3)
        }
        if ($null -eq $worst) {
            $worst = $this
        } else {
            # Each number its own worst: the table is a floor, not one run.
            if ($this.Min -lt $worst.Min) { $worst.Min = $this.Min; $worst.Worst = $this.Worst }
            if ($this.Low1 -lt $worst.Low1) { $worst.Low1 = $this.Low1 }
            if ($this.Avg -lt $worst.Avg) { $worst.Avg = $this.Avg }
            if ($this.Frames -lt $worst.Frames) { $worst.Frames = $this.Frames }
            if ($this.Under -gt $worst.Under) { $worst.Under = $this.Under }
        }
    }
    if ($null -eq $worst) {
        Write-Host ("  {0,-10} NO LOG -- {1}" -f $name, ($notes -join '; ')) -ForegroundColor Red
        continue
    }
    $ok = ($worst.Low1 -ge $Floor) -and ($worst.Under -le $MaxUnder)
    if (-not $ok) { $failed = $true }
    $rows += [pscustomobject]@{
        Scene = $name
        Min = [math]::Round($worst.Min, 1)
        Low1 = [math]::Round($worst.Low1, 1)
        Avg = [math]::Round($worst.Avg, 1)
        Frames = $worst.Frames
        Under = $worst.Under
        Verdict = if ($ok) { 'ok' } else { 'UNDER' }
        Renderer = $worst.Renderer
        Worst = $worst.Worst
        Notes = $notes
    }
}

Write-Host ''
Write-Host "  worst of $Runs run(s) per scene"
Write-Host '  scene        min   1%low     avg  frames  under  verdict  renderer'
foreach ($r in $rows) {
    $line = '  {0,-10} {1,6} {2,7} {3,7} {4,7} {5,6}  {6,-7}  {7}' -f $r.Scene, $r.Min, $r.Low1, $r.Avg, $r.Frames, $r.Under, $r.Verdict, $r.Renderer
    if ($r.Verdict -eq 'ok') { Write-Host $line } else { Write-Host $line -ForegroundColor Red }
    # The slowest frames and what ate them. Run it again: a stall at the same
    # frame every time is ours, one that moves is the machine.
    if ($r.Verdict -ne 'ok' -or $r.Under -gt 0) { foreach ($w in $r.Worst) { Write-Host ('               ' + $w.TrimStart('#').Trim()) } }
    foreach ($n in $r.Notes) { Write-Host ('               ' + $n) }
}
Write-Host ''
if ($rows.Count -eq 0) { $failed = $true }
if ($failed) {
    Write-Host "=== UNDER $Floor -- see the per-system ms at the top of each log in $OutDir" -ForegroundColor Red
    exit 1
}
Write-Host "=== PASS -- every scene held $Floor at the 1% low with at most $MaxUnder frames under it, worst of $Runs, and did what it says" -ForegroundColor Green
exit 0
