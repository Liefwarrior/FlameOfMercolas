# Makes a build of the game you can hand somebody: a folder and a zip under dist\godot.
#
#   powershell -File godot/tools/export.ps1 -Godot C:\path\to\Godot_v4.8-stable_win64_console.exe
#
# What comes out:
#
#   dist\godot\windows\
#     game\Granadad.exe            the game (and Granadad.console.exe, the same with a console)
#     game\Granadad.pck            everything Godot packs: the scripts, the kit, the cells
#     game\bin\granadad_sim.dll    the sim, and the .gdextension that says where it is
#     game\licensed\audio\...      the Kenney and Lord of Trojia sets, as they're found on this disk
#     content\raws\...             the raws, read off the disk the same as in the repo
#     content\audio\little-robot   the committed sounds
#   dist\godot\Granadad-windows.zip   all of the above
#
# What it wants:
#   - the Godot you run the game with, and its export templates (in the editor: Editor > Manage
#     Export Templates > Download and Install). It says so if they aren't there.
#   - godot\licensed\ as you have it -- the kit, the cells, the audio. A build without them is a
#     build of nothing.
#   - the sim built (tools/build_sim.ps1). It builds it if there's no dll, or with -Rebuild.
#
# Last thing it does is run the build with --headless --check-build: no window, it says what it
# found and goes. That's the proof it'll start somewhere else.
param(
    [string]$Godot = $env:GODOT,
    [string]$Out = "",
    [switch]$Rebuild,
    [switch]$NoZip
)
$ErrorActionPreference = "Stop"

$godotDir = Split-Path -Parent $PSScriptRoot
$repo = Split-Path -Parent $godotDir
if (-not $Out) { $Out = Join-Path $repo "dist\godot\windows" }
if (-not $Godot -or -not (Test-Path $Godot)) {
    throw "Say which Godot: -Godot <path to the exe> (or set GODOT)."
}

# 1. The templates for this Godot.
$version = ((& $Godot --version) -split "\.")[0..2] -join "."   # 4.8.stable
$templates = Join-Path $env:APPDATA "Godot\export_templates\$version"
if (-not (Test-Path (Join-Path $templates "windows_release_x86_64.exe"))) {
    throw "There are no export templates for Godot $version at $templates. In the editor: Editor > Manage Export Templates > Download and Install, then run this again."
}
if (-not (Test-Path (Join-Path $godotDir "licensed\scenes"))) {
    throw "There's no godot\licensed\scenes -- copy the licensed folder in first (see the README, Cells)."
}

# 2. The sim.
$dll = Join-Path $godotDir "bin\granadad_sim.dll"
if ($Rebuild -or -not (Test-Path $dll)) {
    & (Join-Path $PSScriptRoot "build_sim.ps1") -Godot $Godot
}

# 3. Godot packs it.
if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
$game = Join-Path $Out "game"
New-Item -ItemType Directory -Force $game | Out-Null
& $Godot --headless --path $godotDir --import | Out-Null
& $Godot --headless --path $godotDir --export-release "Windows Desktop" (Join-Path $game "Granadad.exe")
if ($LASTEXITCODE -ne 0 -or -not (Test-Path (Join-Path $game "Granadad.pck"))) { throw "the export failed (see above)" }

# 4. What it reads off the disk goes in beside it. The sim's .gdextension is written fresh,
#    pointing at the dll next to it, so it doesn't care where the build's started from.
$bin = Join-Path $game "bin"
New-Item -ItemType Directory -Force $bin | Out-Null
Copy-Item $dll $bin
(Get-Content (Join-Path $godotDir "bin\granadad_sim.gdextension")) -replace '"res://bin/', '"' |
    Set-Content (Join-Path $bin "granadad_sim.gdextension")
$content = Join-Path $Out "content"
New-Item -ItemType Directory -Force (Join-Path $content "audio") | Out-Null
Copy-Item (Join-Path $repo "content\raws") $content -Recurse
Copy-Item (Join-Path $repo "content\audio\little-robot") (Join-Path $content "audio") -Recurse
# the licensed sound sets, from wherever the game would find them on this disk
$map = Get-Content (Join-Path $repo "content\raws\audio\sound_map.json") -Raw | ConvertFrom-Json
foreach ($root in $map.roots.PSObject.Properties) {
    if ($root.Name -eq "lr") { continue }
    $mine = Join-Path $godotDir "licensed\audio\$($root.Name)"
    $old = Join-Path $repo ("content\" + ($root.Value -replace "/", "\"))
    $from = if (Test-Path $mine) { $mine } elseif (Test-Path $old) { $old } else { $null }
    if ($from) {
        $to = Join-Path $game "licensed\audio"
        New-Item -ItemType Directory -Force $to | Out-Null
        Copy-Item $from (Join-Path $to $root.Name) -Recurse
    } else {
        Write-Host "export: no $($root.Name) sounds on this disk, so the build goes without them"
    }
}

# 5. Does it start? No window: it says what it found and quits.
$console = Join-Path $game "Granadad.console.exe"
$exe = if (Test-Path $console) { $console } else { Join-Path $game "Granadad.exe" }
& $exe --headless -- --check-build
if ($LASTEXITCODE -ne 0) { throw "the build's missing something (see above)" }

# 6. The zip.
if (-not $NoZip) {
    $zip = Join-Path (Split-Path -Parent $Out) "Granadad-windows.zip"
    if (Test-Path $zip) { Remove-Item $zip -Force }
    Compress-Archive -Path (Join-Path $Out "*") -DestinationPath $zip
    Write-Host "export: $zip"
}
Write-Host "export: $Out\game\Granadad.exe"
