# start-ide.ps1 -- pull the art, import it, open the Godot editor on the project.
# Run it from the repo root:  .\start-ide.ps1
# Godot's found in this order: -Godot <path>, $env:GODOT, godot.exe beside this script, godot on PATH.
# The exe isn't in the repo (it's 160 MB and GitHub won't have it), so drop yours beside this or point at it.
param([string]$Godot = "")

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

Write-Host "=== Flame of Mercolas: start the IDE ===" -ForegroundColor Cyan

if (-not $Godot) { $Godot = $env:GODOT }
if (-not $Godot -and (Test-Path ".\godot.exe")) { $Godot = (Resolve-Path ".\godot.exe").Path }
if (-not $Godot) {
    $found = Get-Command godot -ErrorAction SilentlyContinue
    if ($found) { $Godot = $found.Source }
}
if (-not $Godot -or -not (Test-Path $Godot)) {
    Write-Host "No Godot. Put godot.exe (4.8) beside this script, set GODOT, or pass -Godot <path>." -ForegroundColor Red
    exit 1
}

# 1: the licensed art, if it isn't here yet
if (-not (Test-Path "godot/licensed")) {
    Write-Host "[1/3] Cloning the licensed art..." -ForegroundColor Yellow
    git clone https://github.com/Liefwarrior/FlameOfMercolas-art godot/licensed
} else {
    Write-Host "[1/3] Licensed art's already here." -ForegroundColor Green
}

# 2: import (builds .godot/imported)
Write-Host "[2/3] Importing..." -ForegroundColor Yellow
& $Godot --headless --path godot --import

# 3: the editor
Write-Host "[3/3] Opening the editor..." -ForegroundColor Yellow
Start-Process $Godot -ArgumentList "--path", "godot"

Write-Host "=== Done ===" -ForegroundColor Cyan
