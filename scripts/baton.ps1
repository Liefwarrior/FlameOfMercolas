# baton.ps1 -- who's working Phase 15 right now, so two agents never work the tree at once.
#
#   pwsh -NoProfile -File scripts\baton.ps1 status  -Who claude|gemini
#   pwsh -NoProfile -File scripts\baton.ps1 take    -Who claude|gemini [-Minutes 45] [-Note "..."]
#   pwsh -NoProfile -File scripts\baton.ps1 beat    -Who claude|gemini [-Minutes 45] [-Note "..."]
#   pwsh -NoProfile -File scripts\baton.ps1 release -Who claude|gemini -Note "where I stopped"
#   pwsh -NoProfile -File scripts\baton.ps1 done    -Who claude|gemini -Note "PR link"
#
# The baton lives OUTSIDE git at C:\repositories\fom-baton.json (both agents run on this PC).
# `status` prints one VERDICT line:
#   VERDICT: TAKE  -- nobody's holding it, the holder released it, or the holder went quiet
#                     (lease run out AND nothing in the tree touched for 45 min). Take it and work.
#   VERDICT: WAIT  -- somebody's working (lease live, or files still moving). Do nothing.
#   VERDICT: DONE  -- the phase is finished. Stop checking.
# Exit codes match: 0 TAKE, 10 WAIT, 20 DONE.
param(
    [Parameter(Position = 0)][ValidateSet('status', 'take', 'beat', 'release', 'done')][string]$Cmd = 'status',
    [ValidateSet('claude', 'gemini')][string]$Who,
    [int]$Minutes = 45,
    [string]$Note = '',
    [switch]$Force
)
$ErrorActionPreference = 'Stop'
$BatonPath = 'C:\repositories\fom-baton.json'
$Tree = Split-Path -Parent $PSScriptRoot
$QuietMinutes = 45
$now = [DateTimeOffset]::Now

function Read-Baton {
    if (Test-Path $BatonPath) { return Get-Content $BatonPath -Raw | ConvertFrom-Json }
    return [pscustomobject]@{ holder = ''; state = 'released'; since = ''; leaseUntil = ''; note = ''; log = @() }
}
function Write-Baton($b) { $b | ConvertTo-Json -Depth 5 | Set-Content -Path $BatonPath -Encoding utf8 }
function Add-Log($b, $line) {
    $log = @($b.log) + @("$($now.ToString('yyyy-MM-dd HH:mm')) $line")
    $b.log = @($log | Select-Object -Last 40)
}
function Get-LastActivity {
    # Newest write anywhere an agent works: source, docs, raws, maps, scripts, the dist exe and stamp.
    $dirs = 'native', 'docs', 'content\raws', 'content\maps', 'scripts', 'tools' | ForEach-Object { Join-Path $Tree $_ }
    $newest = [DateTimeOffset]::MinValue
    foreach ($d in $dirs) {
        if (-not (Test-Path $d)) { continue }
        $f = Get-ChildItem $d -File -Recurse -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($f -and [DateTimeOffset]$f.LastWriteTime -gt $newest) { $newest = [DateTimeOffset]$f.LastWriteTime }
    }
    $top = Get-ChildItem (Join-Path $Tree 'dist'), $Tree -File -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($top -and [DateTimeOffset]$top.LastWriteTime -gt $newest) { $newest = [DateTimeOffset]$top.LastWriteTime }
    return $newest
}

$b = Read-Baton
$activity = Get-LastActivity
$quietFor = [int]($now - $activity).TotalMinutes
$lease = if ($b.leaseUntil) { [DateTimeOffset]::Parse($b.leaseUntil) } else { [DateTimeOffset]::MinValue }
$leaseLive = ($b.state -eq 'working') -and ($now -lt $lease)
$moving = $quietFor -lt $QuietMinutes
$heldByOther = ($b.state -eq 'working') -and ($b.holder -ne $Who)

switch ($Cmd) {
    'status' {
        "holder:   $($b.holder)  state: $($b.state)  since: $($b.since)"
        "lease:    until $($b.leaseUntil)  (live: $leaseLive)"
        "activity: last file write $quietFor min ago (moving: $moving)"
        "note:     $($b.note)"
        if ($b.state -eq 'done') { 'VERDICT: DONE'; exit 20 }
        if ($b.state -eq 'working' -and ($leaseLive -or $moving)) { "VERDICT: WAIT -- $($b.holder) is working"; exit 10 }
        'VERDICT: TAKE'; exit 0
    }
    'take' {
        if (-not $Who) { throw 'take needs -Who' }
        if ($b.state -eq 'done' -and -not $Force) { 'Phase is done. Not taking.'; exit 20 }
        if ($heldByOther -and ($leaseLive -or $moving) -and -not $Force) { "Held by $($b.holder) and still live. Not taking."; exit 10 }
        $prev = "$($b.holder)/$($b.state)"
        $b.holder = $Who; $b.state = 'working'; $b.since = $now.ToString('o')
        $b.leaseUntil = $now.AddMinutes($Minutes).ToString('o'); $b.note = $Note
        Add-Log $b "$Who TAKE (was $prev, quiet $quietFor min) $Note"
        Write-Baton $b; "$Who holds the baton until $($b.leaseUntil)"
    }
    'beat' {
        if ($b.holder -ne $Who -or $b.state -ne 'working') { "$Who doesn't hold the baton ($($b.holder)/$($b.state)). Run status."; exit 10 }
        $b.leaseUntil = $now.AddMinutes($Minutes).ToString('o'); if ($Note) { $b.note = $Note }
        Write-Baton $b; "lease extended to $($b.leaseUntil)"
    }
    'release' {
        if ($b.holder -ne $Who) { "$Who doesn't hold the baton."; exit 10 }
        $b.state = 'released'; $b.leaseUntil = ''; $b.note = $Note
        Add-Log $b "$Who RELEASE $Note"; Write-Baton $b; 'released'
    }
    'done' {
        $b.state = 'done'; $b.holder = $Who; $b.leaseUntil = ''; $b.note = $Note
        Add-Log $b "$Who DONE $Note"; Write-Baton $b; 'phase marked done -- checks stop'
    }
}
