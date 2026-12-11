# phase 15+ feel -- the duel for a human

Everything here was played through the real window on a hidden desktop. The
driver reads the game's own window (PrintWindow) and posts keys and mouse to
it. Nothing else: no sim peeking, no test hooks.

## The frames

- `01-teach-guard.png` -- first tell of the first Thin Fellow fight. Red ring,
  the GUARD plate, and he holds his swing till your guard's up.
- `02-teach-now-swing.png` -- his blade turned on yours, the ring's gold, NOW
  -- SWING.
- `03-duel-centred-on-start.png` -- the first frame of the fight. He's on the
  reticle without anybody touching the mouse.
- `04-duel-mid.png` -- the middle of a fight.
- `05-rat-telegraph.png` -- the Grate Arm, nose to the bars, a rat gathering
  to bite from behind: amber along the bottom and up both lower flanks, and
  the squeak with it. Standing still, no hands (`-Walk grate`, from the
  critic's `slot2.granasav`).
- `opening/opening00.png` + `opening/opening.txt` -- five fresh boots, Wren
  made by keys, BEGIN. Every boot lands on the casebook, the same frame hash,
  and the same tile (156,63,z19).

## The win-rate table

The hand sees a change on the screen and acts 250 ms later, plus or minus
(-40..+60 ms). Red ring: guard. Gold ring: let go and swing. The reticle note
going from WEAR HIM DOWN FIRST to NOW: open the ember. From
`bak-parlour-door-full.granasav`, 10 tries a row, 1280x720.

| difficulty | dial | won | per `table/dialN/results.txt` |
|---|---|---|---|
| Forgiving | -50 | 10 / 10 | |
| Fair | 0 | 9 / 10 | the one loss never got into the room (the walk stopped in the doorway) |
| Hard | +50 | 9 / 10 | the one timeout never saw him (an empty parlour) |

So every fight the hand actually got into, it won. That's a hand that never
misses a guard and never swings early, which no person is. The bot table in
`test_duel_feel.cpp` (`--no-skip`) adds the slips back: 8% missed guards and a
5-in-1000 itch to swing gives 100% / 85% / 55%; 12% and 20-in-1000 gives
100% / 68% / 35%. Mashing loses at Fair and Hard every time.

Hard is too soft for a perfect 250 ms hand. The fix is the tell window
shrinking with the dial, which is audit1's A4 -- rerun the table when it lands.

## Commands

From the worktree root, pwsh:

```
# the table (about 40 minutes, one dial after another)
pwsh -NoProfile -File docs\frames\phase15plus\feel\driver\run-table.ps1 `
  -Exe build-feel-win\bin\granadad.exe `
  -Save C:\repositories\fom-p15-notes\critic-p15p-r1-player\r3saves\bak-parlour-door-full.granasav `
  -Out <scratch>\table

# five boots of the opening
$env:GRANADAD_CONTENT_DIR = "$PWD\content"
pwsh -NoProfile -File C:\repositories\fom-s1\scripts\run-hidden.ps1 -Exe (Get-Command pwsh).Source `
  -Arguments:"-NoProfile -ExecutionPolicy Bypass -File $PWD\docs\frames\phase15plus\feel\driver\feel-opening.ps1 -Exe $PWD\build-feel-win\bin\granadad.exe -OutDir <scratch>\opening -Boots 5" `
  -Log <scratch>\opening-runner.log -TimeoutSec 500

# the rat telegraph
pwsh -NoProfile -File C:\repositories\fom-s1\scripts\run-hidden.ps1 -Exe (Get-Command pwsh).Source `
  -Arguments:"-NoProfile -ExecutionPolicy Bypass -File $PWD\docs\frames\phase15plus\feel\driver\feel-duel.ps1 -Exe $PWD\build-feel-win\bin\granadad.exe -Save C:\repositories\fom-p15-notes\critic-p15p-r1-player\r3saves\slot2.granasav -Dial 0 -OutDir <scratch>\rats -Tries 1 -Seconds 30 -Walk grate" `
  -Log <scratch>\rats-runner.log -TimeoutSec 200

# the bot table, no window
cd build-feel-win\bin
.\granadad-tests.exe --source-file="*test_duel_feel.cpp" --no-skip -s
```

The teach and duel frames are `f*.bmp` out of `table\dial0\try01`, saved as PNG.
