# Puts godot\licensed\ -- the Synty packs, the kit index, the built cells, the baked clips, the
# Kenney and LOT sounds -- in its own private repo, with Git LFS holding everything that isn't text.
# The game repo stays public and keeps ignoring godot/licensed/. The art repo just lives in that
# folder, so a machine that has the game gets the art with one clone:
#
#   git clone https://github.com/Liefwarrior/FlameOfMercolas-art godot/licensed
#
# This script is the first time only, run on the PC that has the art:
#
#   powershell -File godot/tools/art_repo.ps1       says what it'd do and how big it is, changes nothing
#   powershell -File godot/tools/art_repo.ps1 -Go   does it: makes the repo, commits, pushes
#
# It wants git, git-lfs (comes with Git for Windows) and gh, signed in as Liefwarrior. The push is
# the whole art folder through LFS, so it's a long one -- start it and walk away.
#
# GitHub's free LFS is 10 GiB stored and 10 GiB downloaded a month. Over that, pushes of new art
# stop till the month turns unless there's a payment method on the account -- so this stops if the
# folder's over 9 GiB and says so. -Force goes past that.
param(
    [string]$Repo = "Liefwarrior/FlameOfMercolas-art",
    [switch]$Go,
    [switch]$Force
)
$ErrorActionPreference = "Stop"

$godotDir = Split-Path -Parent $PSScriptRoot
$repoRoot = Split-Path -Parent $godotDir
$art = Join-Path $godotDir "licensed"
if (-not (Test-Path $art)) { throw "No godot\licensed here -- nothing to put in a repo." }
if (Test-Path (Join-Path $art ".git")) {
    Write-Host "art: godot\licensed is a repo already:"
    git -C $art remote -v
    return
}
foreach ($tool in "git", "git-lfs", "gh") {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { throw "art: needs $tool on the PATH." }
}

# The sounds the old build kept under content\art go in with the rest, where the game looks first
# (sound.gd: licensed\audio\<root>), so the art repo is the one place they're kept.
$map = Get-Content (Join-Path $repoRoot "content\raws\audio\sound_map.json") -Raw | ConvertFrom-Json
$copies = @()
foreach ($root in $map.roots.PSObject.Properties) {
    if ($root.Name -eq "lr") { continue }   # Little Robot is CC0 and already in the game repo
    $mine = Join-Path $art "audio\$($root.Name)"
    $old = Join-Path $repoRoot ("content\" + ($root.Value -replace "/", "\"))
    if (-not (Test-Path $mine) -and (Test-Path $old)) { $copies += , @($old, $mine) }
}

$bytes = (Get-ChildItem $art -Recurse -File -Force | Measure-Object -Property Length -Sum).Sum
foreach ($c in $copies) { $bytes += (Get-ChildItem $c[0] -Recurse -File | Measure-Object -Property Length -Sum).Sum }
$gib = [math]::Round($bytes / 1GB, 2)
Write-Host "art: $gib GiB to push from $art"
foreach ($c in $copies) { Write-Host "art: and $($c[0]) copied in as $($c[1])" }
if ($bytes -gt 9GB -and -not $Force) {
    throw "art: that's over 9 GiB, and GitHub's free LFS is 10. Leave the art where it is, or run with -Force if there's room on the account for it."
}
if (-not $Go) {
    Write-Host "art: nothing changed. Run again with -Go to make $Repo (private) and push it."
    return
}

foreach ($c in $copies) {
    New-Item -ItemType Directory -Force (Split-Path -Parent $c[1]) | Out-Null
    Copy-Item $c[0] $c[1] -Recurse
}

# Everything to LFS, then the text back out of it: the cells, the kit index, Godot's .import
# files and anything else a person might want to diff.
@"
* filter=lfs diff=lfs merge=lfs -text
*.json -filter -diff -merge text
*.import -filter -diff -merge text
*.tres -filter -diff -merge text
*.tscn -filter -diff -merge text
*.txt -filter -diff -merge text
*.md -filter -diff -merge text
*.cfg -filter -diff -merge text
.gitattributes -filter -diff -merge text
.gitignore -filter -diff -merge text
"@ | ForEach-Object { [IO.File]::WriteAllText((Join-Path $art ".gitattributes"), $_ + "`n") }

@"
# Flame of Mercolas -- the licensed art

Private. This is the art the game is built from that can't go in the public repo: Synty's packs,
the Malbers animations, the Kenney and Lord of Trojia sounds, and what the game builds out of them
(the kit index, the cells, the baked clips). Bought for this project -- not for handing round.

It lives at godot/licensed/ in a checkout of the game:

    git clone https://github.com/Liefwarrior/FlameOfMercolas-art godot/licensed

Everything that isn't text is in Git LFS, so it needs git-lfs installed before the clone.
"@ | ForEach-Object { [IO.File]::WriteAllText((Join-Path $art "README.md"), $_ + "`n") }

Push-Location $art
try {
    git init -q -b main
    git lfs install --local | Out-Null
    git add -A
    git commit -q -m "the licensed art, as it stands"
    gh repo create $Repo --private --source . --remote origin --push
    Write-Host "art: pushed to https://github.com/$Repo"
} finally {
    Pop-Location
}
