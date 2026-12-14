param([string]$Exe, [string]$List, [string]$Out, [string]$Suffix, [int]$Timeout = 180)
$env:GRANADAD_CONTENT_DIR = 'C:\repositories\fom-p15p-stage2\content'
$saves = 'C:\repositories\fom-p15p-stage2\build-shots\saves'
New-Item -ItemType Directory -Force -Path $Out, $saves | Out-Null
foreach ($line in Get-Content $List) {
  if (-not $line.Trim() -or $line.StartsWith('#')) { continue }
  $name, $args2 = $line -split '\|', 2
  $name = $name.Trim(); $args2 = $args2.Trim()
  $png = Join-Path $Out "$name-$Suffix.png"
  if (Test-Path $png) { continue }
  $sd = Join-Path $saves "$name-$Suffix"; New-Item -ItemType Directory -Force -Path $sd | Out-Null
  $a = "$args2 --scale=1 --save-dir=$sd --screenshot=$png"
  $t0 = Get-Date
  pwsh -NoProfile -File C:\repositories\fom-s1\scripts\run-hidden.ps1 -Exe $Exe -Arguments:$a -Log (Join-Path $saves "$name-$Suffix.log") -TimeoutSec $Timeout | Out-Null
  "{0,-24} {1} exit={2} {3:n0}s png={4}" -f $name, $Suffix, $LASTEXITCODE, ((Get-Date)-$t0).TotalSeconds, (Test-Path $png)
}
