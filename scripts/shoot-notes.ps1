<#
shoot-notes.ps1 -- the notes' proof set (Phase 15+, the five tabs on Tab).

Every frame is the real exe on a hidden desktop (run-hidden.ps1), so nothing
lands on your screen. The headless lines open the notes through
`--refocus=notes:TAB[:FILTER[:ROW[:SORT[:log|stock|follow]]]]`, which makes the same
calls Tab, Q/E, the arrows and Enter make. The pad frames attach a virtual
SDL gamepad and press the real buttons.

    pwsh -NoProfile -File scripts\shoot-notes.ps1 -Exe <tree>\build\bin\granadad.exe
    pwsh -NoProfile -File scripts\shoot-notes.ps1 -Exe ... -Width 1920 -Height 1080 -Only 'sheet|pack-compare'

Each run's last lines go to shoot-notes.log beside the frames, so a frame
whose line fell short can't pass as one that didn't.
#>
[CmdletBinding()]
param(
    [string] $Exe,
    [string] $OutDir,
    [string] $Launcher,
    [int] $Width = 1280,
    [int] $Height = 720,
    [string] $Only = '',
    [switch] $SkipPad
)
$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
if (-not $Exe)      { $Exe      = Join-Path $repoRoot 'dist\granadad.exe' }
if (-not $OutDir)   { $OutDir   = Join-Path $repoRoot 'docs\frames\phase15plus\journal' }
if (-not $Launcher) { $Launcher = Join-Path $PSScriptRoot 'run-hidden.ps1' }
if (-not (Test-Path $Launcher)) {
    Write-Host 'No run-hidden.ps1 to launch through -- launching nothing. Pass -Launcher.' -ForegroundColor Red
    exit 1
}
$env:GRANADAD_CONTENT_DIR = Join-Path $repoRoot 'content'
New-Item -ItemType Directory -Force $OutDir | Out-Null
$log = Join-Path $OutDir 'shoot-notes.log'
$size = "--width=$Width --height=$Height --scale=1"

# name, the line
$shots = @(
    @('sheet',              '--flame=away --refocus=notes:sheet'),
    @('pack-all',           '--pack=load --refocus=notes:pack:0:0'),
    @('pack-arms',          '--pack=load --refocus=notes:pack:1:0'),
    @('pack-wear',          '--pack=load --refocus=notes:pack:2:0'),
    @('pack-remedies',      '--pack=load --refocus=notes:pack:3:0'),
    @('pack-odds',          '--pack=load --refocus=notes:pack:4:0'),
    @('pack-sorted-weight', '--pack=load --refocus=notes:pack:0:0:1'),
    @('pack-compare',       '--gear=twohand --refocus=notes:pack:1:0'),
    @('pack-scrolled',      '--refocus=notes:pack:0:40:0:stock'),
    @('pack-empty',         '--refocus=notes:pack:3'),
    @('grimoire-all',       '--flame=away --refocus=notes:grimoire:0:0'),
    @('grimoire-target',    '--flame=away --refocus=notes:grimoire:1:0'),
    @('grimoire-touch',     '--flame=away --refocus=notes:grimoire:2:0'),
    @('grimoire-self',      '--flame=away --refocus=notes:grimoire:3:0'),
    @('grimoire-holding',   '--flame --cast --refocus=notes:grimoire:4:0'),
    @('grimoire-empty',     '--refocus=notes:grimoire:0'),
    @('map',                '--refocus=notes:map'),
    @('casebook-open',      '--case=gull --refocus=notes:casebook:0:0'),
    @('casebook-log',       '--trail --refocus=notes:casebook:0:0:0:log'),
    @('casebook-follow',    '--trail --refocus=notes:casebook:0:0:0:log:follow'),
    @('casebook-closed',    '--refocus=notes:casebook:1'),
    @('casebook-letters',   '--refocus=notes:casebook:2:0')
)
$failed = 0
foreach ($s in $shots) {
    if ($Only -and ($s[0] -notmatch $Only)) { continue }
    $name = "$($s[0])-$($Width)x$($Height)"
    $png = Join-Path $OutDir "$name.png"
    $runLog = Join-Path $OutDir "$name.run.log"
    $args = "--smoke=0 --hold $size $($s[1]) --screenshot=$png"
    pwsh -NoProfile -File $Launcher -Exe $Exe -Arguments:$args -Log $runLog | Out-Null
    $code = $LASTEXITCODE
    $tail = Get-Content $runLog -ErrorAction SilentlyContinue | Select-Object -Last 3
    Add-Content -Path $log -Value ("=== {0} : granadad.exe {1}" -f $name, $args)
    Add-Content -Path $log -Value ($tail -join "`n")
    Add-Content -Path $log -Value ("exit={0}`n" -f $code)
    Remove-Item $runLog -ErrorAction SilentlyContinue
    Write-Host "$name exit=$code"
    if ($code -ne 0) { $failed++ }
}

if (-not $SkipPad -and -not $Only) {
    # The pad: get past the character screen, B puts the opening page down,
    # D-pad up opens the notes, RB turns them. The foot and strip read LB RB.
    $creation = 'wait:600,down,wait:150,down,wait:150,down,wait:150,a,wait:600,up,wait:300,a,wait:800'
    $beats = 'wait:900,b,wait:400,up,wait:700,shot:notes-pad-sheet,rb,wait:600,shot:notes-pad-pack,rb,wait:600,rt,wait:500,shot:notes-pad-grimoire,b'
    $args = "$size --time=16 --padcreation=$creation --padscript=$beats --padshots=$OutDir"
    $runLog = Join-Path $OutDir 'pad.run.log'
    pwsh -NoProfile -File $Launcher -Exe $Exe -Arguments:$args -Log $runLog | Out-Null
    $code = $LASTEXITCODE
    Add-Content -Path $log -Value ("=== pad : granadad.exe {0}" -f $args)
    Add-Content -Path $log -Value ((Get-Content $runLog | Select-String 'padscript' | Select-Object -Last 2) -join "`n")
    Add-Content -Path $log -Value ("exit={0}`n" -f $code)
    Remove-Item $runLog -ErrorAction SilentlyContinue
    Write-Host "pad exit=$code"
    if ($code -ne 0) { $failed++ }
}
Write-Host ("{0} run(s) failed. Log: {1}" -f $failed, $log)
exit $failed
