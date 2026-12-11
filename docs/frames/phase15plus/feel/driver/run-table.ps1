# The win-rate table: 10 tries each at Forgiving (-50), Fair (0), Hard (+50),
# one after another so no run steals the other's frames.
param([string]$Exe, [string]$Save, [string]$Out, [int]$Tries = 10, [string]$Dials = "-50,0,50")
$env:GRANADAD_CONTENT_DIR = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..\..\..\content')).Path
$pw = (Get-Command pwsh).Source
foreach ($dial in ($Dials -split "," | ForEach-Object { [int]$_ })) {
    $dir = Join-Path $Out "dial$dial"
    $inner = "-NoProfile -ExecutionPolicy Bypass -File $PSScriptRoot\feel-duel.ps1 -Exe $Exe -Save $Save -Dial $dial -OutDir $dir -Tries $Tries -Seconds 90 -Seed 7"
    pwsh -NoProfile -File C:\repositories\fom-s1\scripts\run-hidden.ps1 -Exe $pw -Arguments:$inner -Log "$dir-runner.log" -TimeoutSec ($Tries * 150)
    Get-Content (Join-Path $dir 'results.txt') | Select-Object -Last 1
}
