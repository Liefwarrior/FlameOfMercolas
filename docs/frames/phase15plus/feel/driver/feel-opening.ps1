<#
  feel-opening.ps1 -- boot, make Wren by keys (the critic's create.txt
  route), BEGIN, and keep the first frame of the street. -Boots times, each
  from an empty save dir. Writes openingNN.png, the frame's 8x8 average hash
  and the body's tile from the game's own exit line. Run it through
  run-hidden.ps1 like feel-duel.ps1.
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir,
      [int]$Boots = 5)
$ErrorActionPreference = 'Stop'
Add-Type -Path (Join-Path $PSScriptRoot 'FeelDuel.cs')
Add-Type -AssemblyName System.Drawing
[void][FeelDuel]::SetProcessDpiAwarenessContext([IntPtr](-4))
$sc = @{ 'enter'=0x1C; 'down'=0x150; 'right'=0x14D; 'w'=0x11; 'r'=0x13; 'e'=0x12; 'n'=0x31 }
$vk = @{ 'enter'=0x0D; 'down'=0x28; 'right'=0x27; 'w'=0x57; 'r'=0x52; 'e'=0x45; 'n'=0x4E }
function Post($h, $k, $down) {
    $lp = 1 -bor ($sc[$k] -shl 16); if (-not $down) { $lp = $lp -bor (3 -shl 30) }
    [void][FeelDuel]::PostMessage($h, $(if ($down) { 0x100 } else { 0x101 }), [IntPtr]$vk[$k], [IntPtr]$lp)
}
function Tap($h, $k) { Post $h $k $true; Start-Sleep -Milliseconds 180; Post $h $k $false; Start-Sleep -Milliseconds 140 }
$route = 'w:3000,t:enter,w:6000,t:enter,w:600,t:enter,w:400,type:wren,t:enter,w:300,t:down,t:right,t:right,t:down,t:enter,w:600,' +
         't:down,t:enter,w:600,t:enter,w:600,t:down,t:down,w:300,t:enter,w:700,t:enter'
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$exeDir = Split-Path -Parent (Resolve-Path $Exe).Path
$sum = Join-Path $OutDir 'opening.txt'; "boot hash8x8 body" | Set-Content $sum
for ($i = 0; $i -lt $Boots; $i++) {
    $saves = Join-Path $OutDir ("saves{0:D2}" -f $i); Remove-Item -Recurse -Force $saves -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force -Path $saves | Out-Null
    $glog = Join-Path $OutDir ("game{0:D2}.log" -f $i)
    $p = Start-Process -FilePath $Exe -ArgumentList "--width=1280 --height=720 --scale=1 --save-dir=$saves" `
        -WorkingDirectory $exeDir -PassThru -RedirectStandardOutput $glog -RedirectStandardError "$glog.err"
    Start-Sleep -Milliseconds 6000
    $h = [FeelDuel]::Find([uint32]$p.Id)
    foreach ($b in $route -split ',') {
        $x = $b -split ':'
        switch ($x[0]) {
            'w' { Start-Sleep -Milliseconds ([int]$x[1]) }
            't' { Tap $h $x[1] }
            'type' { foreach ($ch in $x[1].ToCharArray()) { Tap $h ([string]$ch) } }
        }
    }
    # The street: wait for the frame to settle off the creation screen, then keep it.
    Start-Sleep -Milliseconds 2500
    $w = 0; $hh = 0; $buf = [FeelDuel]::Grab($h, [ref]$w, [ref]$hh)
    $bmpPath = Join-Path $OutDir ("opening{0:D2}.bmp" -f $i); [FeelDuel]::SaveBmp($bmpPath, $buf, $w, $hh)
    $img = [System.Drawing.Bitmap]::new($bmpPath)
    $png = Join-Path $OutDir ("opening{0:D2}.png" -f $i); $img.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
    $small = [System.Drawing.Bitmap]::new($img, 8, 8); $img.Dispose(); Remove-Item $bmpPath
    $vals = foreach ($yy in 0..7) { foreach ($xx in 0..7) { $c = $small.GetPixel($xx, $yy); ($c.R + $c.G + $c.B) / 3 } }
    $mean = ($vals | Measure-Object -Average).Average; $bits = ($vals | ForEach-Object { if ($_ -ge $mean) { '1' } else { '0' } }) -join ''
    $hash = [Convert]::ToUInt64($bits, 2).ToString('X16'); $small.Dispose()
    [void][FeelDuel]::PostMessage($h, 0x0010, [IntPtr]0, [IntPtr]0)
    if (-not $p.WaitForExit(20000)) { $p.Kill() }
    $body = (Select-String -Path $glog -Pattern 'body ended at \(([^)]*)\)' | Select-Object -Last 1).Matches.Groups[1].Value
    "boot $i $hash ($body)" | Add-Content $sum
}
