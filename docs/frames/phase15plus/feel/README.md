# phase 15+ feel -- the duel for a human

Everything here was played through the real window on a hidden desktop. The
driver reads the game's own window (PrintWindow) and posts keys and mouse to
it. Nothing else: no sim peeking, no test hooks.

## The frames

01-04 re-shot again after audit round 5, on lane/p15p-audit2 with wave 4
merged in (stage2 + play2), 1280x720: `try01` of `feel-duel.ps1 ... -Dial 0
-Tries 2` (the table command below, one dial). Frames 30, 34, 7 and 120.
This run lost both tries -- it's here for the HUD, not the score: the
reticle's name and its ember row ("WEAR HIM DOWN FIRST", play2's
keyless row) now stand on one plate, and FISTS / GUARD UP bottom right is
the quickbar's cell, not a band row.

No "THE LONG QUAY" over the bar any more. That was a quay post off the
street's sign table drawn through the rock -- the dungeon's tiles share
numbers with the street's. Under the ward no street sign is named now, and
nothing under the ward is named up top (test_sign_space walks every room,
the grate, the stair, the Tarwalk and the boathouse floor).

The lesson plate lives under the compass now, at every size. Down by the
reticle it covered his torso at 720p while telling you to read him; up top
his whole body and your hands are clear, and it never meets the reticle's
name and prompt or the case / place plate (test_plate_rail pins it).

- `01-teach-guard.png` -- first tell of the first Thin Fellow fight. Red ring,
  the GUARD plate, and he holds his swing till your guard's up.
- `02-teach-now-swing.png` -- his blade turned on yours, the ring's gold, NOW
  -- SWING. The guard's still held, and the GUARD UP band row is gone while
  the plate's up (round 5's A16 -- the old shot had it printed through the
  plate's body line); the quickbar cell bottom right still says it. The plate's up under the compass,
  so he's whole under the ring and the street line's whole at the bottom.
- `02-subtitle-720-zoom.png` -- the street line's plate from 02, 4x: the
  letters and their shadows inside both rails with air (A15; the old frame
  had the rails touching the caps and every shadow breaking the bottom rail).
- `03-duel-centred-on-start.png` -- frame 7 of the fight: his head's on the
  ring without anybody touching the mouse, and the lesson's already up.
- `04-duel-mid.png` -- the middle of a fight, the lesson taught and going.
- Lit sleeves and fists in all four: the black arms in round 4's frames
  were that build, not this one.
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

| difficulty | dial | tell | won | per `table/dialN/results.txt` |
|---|---|---|---|---|
| Forgiving | -50 | 38 steps | 10 / 10 | |
| Fair | 0 | 30 steps | 10 / 10 | |
| Hard | +50 | 19 steps | 4 / 10 | the six losses all ran out of blood in the fight |

Round one's table said 10 / 9 / 9 and it was wrong: every row was really
FAIR. The save carries its own dial and sets it on load, over the controls
file, so `set difficulty` never reached the fight. The driver now sets the dial
on the OPTIONS page's GAME tab like a player would (`dial-page-hard.png` is the
frame it took), and the table above is with audit1's A4 in.

At Hard, A4 alone (26 steps) still let the hand win 10 / 10, so the hard side
of the tell now has its own steeper curve in `foeTellSteps`: 19 steps at +50,
15 at +100. The tries that got it there are in `table/hard-tuning/`: 26 steps
10 / 10, 20 steps 6 / 10, 19 steps 4 / 10, 17 steps 1 / 10. Fair and the gentle
side are A4's untouched, and 0 is still the identity.

It's still a hand that never misses a guard and never swings early, which no
person is. The scripted-hand table in `test_duel_feel.cpp` (`--no-skip`) adds the slips
back. Mashing loses at Fair and Hard every time.

## Commands

From the worktree root, pwsh:

```
# the table (about 40 minutes, one dial after another; -Dials "50" for one row)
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

# the scripted-hand table, no window
cd build-feel-win\bin
.\granadad-tests.exe --source-file="*test_duel_feel.cpp" --no-skip -s
```

The teach and duel frames are `f*.bmp` out of `table\dial0\try01`, saved as PNG.
