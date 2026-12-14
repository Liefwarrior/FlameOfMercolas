# Builds the C++ sim as a Godot extension and puts it at godot/bin/granadad_sim.dll.
#
#   pwsh godot/tools/build_sim.ps1 -Godot C:\path\to\Godot_v4.8-stable_win64_console.exe
#
# What it wants:
#   - the Godot you run the game with (4.7 or newer). It's asked to write out its own
#     gdextension_interface.h, and the glue (native/godot/: granadad_gdext.cpp and a gdext_*.cpp
#     for each part of the sim) is built against that. Nothing of Godot's is kept in the repo and
#     nothing is downloaded for it.
#   - cmake and ninja. The ones Visual Studio ships are found on their own.
#   - clang++ on PATH (llvm-mingw is what it's been built with; the dll comes out needing
#     nothing but Windows).
#   - -Deps <folder>, if you have the sim's dependencies fetched already (<name>-src folders):
#     then the configure never touches the network. Leave it off and CMake fetches them, same
#     as any other build of native/.
#
# The game runs without any of this -- people just walk by the script's path finder.
param(
    [string]$Godot = $env:GODOT,
    [string]$Deps = "",
    [string]$BuildDir = ""
)
$ErrorActionPreference = "Stop"

$godotDir = Split-Path -Parent $PSScriptRoot
$native = Join-Path (Split-Path -Parent $godotDir) "native"
if (-not $BuildDir) { $BuildDir = Join-Path $native "build-godot" }
if (-not $Godot -or -not (Test-Path $Godot)) {
    throw "Say which Godot: -Godot <path to the exe> (or set GODOT)."
}

function Find-Tool([string]$name, [string]$underVs) {
    $found = Get-Command $name -ErrorAction SilentlyContinue
    if ($found) { return $found.Source }
    $vs = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\Common7\IDE\CommonExtensions\Microsoft\CMake\$underVs" -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending | Select-Object -First 1
    if ($vs) { return $vs.FullName }
    throw "Can't find $name. Put it on PATH (Visual Studio's C++ CMake tools have one)."
}
$cmake = Find-Tool "cmake" "CMake\bin\cmake.exe"
$ninja = Find-Tool "ninja" "Ninja\ninja.exe"
if (-not (Get-Command clang++ -ErrorAction SilentlyContinue)) {
    throw "Can't find clang++ on PATH (llvm-mingw is what this has been built with)."
}

# 1. Godot writes its own header out.
$api = Join-Path $BuildDir "godot-api"
New-Item -ItemType Directory -Force $api | Out-Null
$dump = Start-Process -FilePath $Godot -ArgumentList "--headless", "--dump-gdextension-interface" `
    -WorkingDirectory $api -Wait -NoNewWindow -PassThru
if ($dump.ExitCode -ne 0 -or -not (Test-Path (Join-Path $api "gdextension_interface.h"))) {
    throw "Godot didn't write gdextension_interface.h into $api."
}

# 2. Configure: the sim and the glue, no client, no tests.
$conf = @(
    "-S", $native, "-B", $BuildDir, "-G", "Ninja",
    "-DCMAKE_MAKE_PROGRAM=$($ninja -replace '\\', '/')",
    "-DCMAKE_C_COMPILER=clang", "-DCMAKE_CXX_COMPILER=clang++", "-DCMAKE_BUILD_TYPE=Release",
    "-DGRANADAD_BUILD_CLIENT=OFF", "-DGRANADAD_BUILD_TESTS=OFF", "-DGRANADAD_WERROR=OFF",
    "-DGRANADAD_BUILD_GODOT=ON", "-DGRANADAD_GODOT_HEADER_DIR=$($api -replace '\\', '/')"
)
if ($Deps) {
    foreach ($src in Get-ChildItem $Deps -Directory -Filter "*-src") {
        $name = ($src.Name -replace "-src$", "").ToUpper()
        $conf += "-DFETCHCONTENT_SOURCE_DIR_$name=$($src.FullName -replace '\\', '/')"
    }
    $conf += "-DFETCHCONTENT_FULLY_DISCONNECTED=ON"
}
& $cmake @conf
if ($LASTEXITCODE -ne 0) { throw "configure failed" }

# 3. Build it and put it where the game looks.
& $cmake --build $BuildDir --target granadad-godot
if ($LASTEXITCODE -ne 0) { throw "build failed" }
$dll = Join-Path $BuildDir "bin\granadad_sim.dll"
if (-not (Test-Path $dll)) { throw "built, but there's no $dll" }
Copy-Item $dll (Join-Path $godotDir "bin\granadad_sim.dll") -Force

# 4. Ask it the things the game asks.
$check = Start-Process -FilePath $Godot -ArgumentList "--headless", "--path", $godotDir, `
    "--script", "res://tools/sim_check.gd" -Wait -NoNewWindow -PassThru
if ($check.ExitCode -ne 0) { throw "it built, but the check failed (see above)" }
Write-Host "sim: built and at godot\bin\granadad_sim.dll"
