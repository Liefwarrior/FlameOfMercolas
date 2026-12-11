<#
  feel-duel.ps1 -- the 250 ms hand against the Thin Fellow, N tries at one
  difficulty. Screen only: it reads the game window and posts keys/mouse to
  it, nothing else. Run it THROUGH run-hidden.ps1 (as the -Exe pwsh) so the
  game and every press live on the hidden desktop.

  Each try: fresh copy of -Save into a private save dir, a controls file
  that says only `set difficulty <Dial>`, boot, CONTINUE, walk to the
  Parlour door, open it, fight (FeelDuel.cs), close.
#>
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [Parameter(Mandatory = $true)][string]$Save,
    [Parameter(Mandatory = $true)][int]$Dial,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [int]$Tries = 10, [string]$Walk = 'parlour', [int]$ReactMs = 250, [int]$Seconds = 90, [int]$BootMs = 9000, [int]$Seed = 1
)
$ErrorActionPreference = 'Stop'
Add-Type -Path (Join-Path $PSScriptRoot 'FeelDuel.cs')
[void][FeelDuel]::SetProcessDpiAwarenessContext([IntPtr](-4))
$keys = @{ '1'=@(0x02,0x31); 'w'=@(0x11,0x57); 'a'=@(0x1E,0x41); 'e'=@(0x12,0x45); 'esc'=@(0x01,0x1B); 'left'=@(0x4B,0x25) }
function Post($h, $k, $down) {
    $sc = $keys[$k][0]; $vk = $keys[$k][1]
    if ($k -eq 'left') { $sc = $sc -bor 0x100 }  # extended: the arrow, not keypad 4
    $lp = if ($down) { 1 -bor ($sc -shl 16) } else { 1 -bor ($sc -shl 16) -bor (3 -shl 30) }
    [void][FeelDuel]::PostMessage($h, $(if ($down) { 0x100 } else { 0x101 }), [IntPtr]$vk, [IntPtr]$lp)
}
function Hold($h, $k, $ms) { Post $h $k $true; Start-Sleep -Milliseconds $ms; Post $h $k $false; Start-Sleep -Milliseconds 60 }
function Tap($h, $k) { Post $h $k $true; Start-Sleep -Milliseconds 180; Post $h $k $false; Start-Sleep -Milliseconds 140 }

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$exeDir = Split-Path -Parent (Resolve-Path $Exe).Path
$table = Join-Path $OutDir 'results.txt'
"dial=$Dial react=${ReactMs}ms+[-40,+60] tries=$Tries seed=$Seed" | Set-Content $table
$won = 0
for ($i = 0; $i -lt $Tries; $i++) {
    $tryDir = Join-Path $OutDir ("try{0:D2}" -f $i)
    $saves = Join-Path $tryDir 'saves'
    New-Item -ItemType Directory -Force -Path $saves | Out-Null
    Copy-Item $Save (Join-Path $saves 'slot1.granasav') -Force
    $cfg = Join-Path $tryDir 'controls.cfg'
    "set difficulty $Dial" | Set-Content $cfg
    $args = "--width=1280 --height=720 --scale=1 --save-dir=$saves --controls=$cfg"
    $p = Start-Process -FilePath $Exe -ArgumentList $args -WorkingDirectory $exeDir -PassThru `
        -RedirectStandardOutput (Join-Path $tryDir 'game.log') -RedirectStandardError (Join-Path $tryDir 'game.err')
    Start-Sleep -Milliseconds $BootMs
    $h = [FeelDuel]::Find([uint32]$p.Id)
    Tap $h '1'; Start-Sleep -Milliseconds 2500; Tap $h '1'; Start-Sleep -Milliseconds 2500; Tap $h '1'; Start-Sleep -Milliseconds 4000
    $log = [IO.StreamWriter]::new((Join-Path $tryDir 'eye.log'))
    if ($Walk -eq 'grate') {
        # The Grate Arm (the critic's c23 walk): in among the rats, then stand.
        Hold $h 'w' 2200; Start-Sleep -Milliseconds 400; Hold $h 'left' 60; Hold $h 'w' 1400
        [FeelDuel]::Watch([uint32]$p.Id, $tryDir, $Seconds, $log); $r = 'watched'
    } else {
        Hold $h 'w' 1500; Hold $h 'a' 450; Hold $h 'w' 500; Tap $h 'e'; Start-Sleep -Milliseconds 300
        $r = [FeelDuel]::Fight([uint32]$p.Id, $tryDir, $Seconds, $ReactMs, $Seed * 1000 + $i, $log)
    }
    $log.Close()
    if ($r -eq 'won') { $won++ }
    # A try's frames are 3.6 MB each: keep the second try's for the README,
    # drop the rest (C: is not big).
    if ($i -ne 1) { Remove-Item (Join-Path $tryDir '*.bmp') -ErrorAction SilentlyContinue }
    "try $i $r" | Add-Content $table
    [void][FeelDuel]::PostMessage($h, 0x0010, [IntPtr]0, [IntPtr]0)
    if (-not $p.WaitForExit(20000)) { $p.Kill() }
}
"WON $won / $Tries" | Add-Content $table
