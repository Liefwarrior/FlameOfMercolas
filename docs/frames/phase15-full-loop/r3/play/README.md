# R3 play fixes -- before and after

The player critic's round, replayed on real keys, on `lane/p15-r3-play` at `a01dd84f` (merged to
main in `41cdfb2f`). Every "after" is the release exe
(`build-r3-play-win\bin\granadad.exe`) on the hidden desktop, driven by the critic's own
hands (`fom-p15-notes\critic-r3-player\r3b\drive-keys.ps1`) off one of the critic's saves.
Every "before" is the critic's own frame, out of `r3b\cNN\`.

## How every after-frame was shot

Same command each time, only the beats file and the save change:

```
$env:GRANADAD_CONTENT_DIR = 'C:\repositories\fom-p15-r3-play\content'
$env:DRIVE_EXEARGS = '--width=1280 --height=720 --scale=1 --save-dir=<dir>'   # <dir> holds the save as slot1.granasav
pwsh -NoProfile -File C:\repositories\fom-s1\scripts\run-hidden.ps1 -Exe pwsh.exe `
  -Arguments:'-NoProfile -File C:\repositories\fom-p15-notes\critic-r3-player\r3b\drive-keys.ps1 -Exe C:\repositories\fom-p15-r3-play\build-r3-play-win\bin\granadad.exe -ScriptFile beats\<beats>.txt -OutDir <out> -BootMs 9000'
```

The beats files are in `beats\`. The saves are `fom-p15-notes\critic-r3-player\r3b\saves\`.

## D5 -- the Thin Fellow's duel (and D1 reach)

Beats `beats\duel.txt`, save `bak-parlour-door-full.granasav`.

| frame | what it shows | beat |
|---|---|---|
| `before\d5-c52-one-blow-and-e.png` | critic c52: one hard swing, E, done -- at three quarters blood | `r3b\s52.txt` |
| `after\d5-00-prompt-names-him.png` | the critic's stand, five off his post: the prompt says CONFRONT now, so E isn't a surprise | `shot:00-door` |
| `after\d5-01-confront-starts-it.png` | his line, once, and the fight's on -- the ember prompt says WEAR HIM DOWN FIRST | `shot:01-confront` |
| `after\d5-02-round-the-table.png` | he walked round the table to get at you instead of jamming behind it | `shot:02-faced` |
| `after\d5-03-square-on.png` | square on, in your swing, still WEAR HIM DOWN FIRST | `shot:h03` |

Straight up: this driver guards and swings on a blind rhythm, it can't read his tell, and he
puts it down. Played to the tell it's winnable from full -- the duel tests do exactly that,
fists and cutlass. That's an open question in LANE-NOTES.

## D9 -- a level-2 death stays on level 2

Same run as D5.

| frame | what it shows | beat |
|---|---|---|
| `after\d9-00-put-down.png` | PUT DOWN IN THE PARLOUR | `shot:h04-held` |
| `after\d9-01-wake-at-the-basin.png` | you come to by the Parlour basin, level 2, not the Holdout's bedroll | `shot:h08-held` |

## D4 -- the face slips

Beats `beats\street.txt`, save `bak-street-priest.granasav`.

| frame | what it shows | beat |
|---|---|---|
| `before\d4-c67-priest-punching.png` | critic c67: a priest throwing punches down an alley | `r3b\s67.txt`, `shot:a05` |
| `before\d4-c67-face-still-on.png` | ...and still AS PRIEST OF THE FLAME | `r3b\s67.txt`, `shot:z2` |
| `after\d4-00-as-priest.png` | the priest, face on | `shot:00-face-on` |
| `after\d4-01-the-face-slips.png` | one punch in front of people: THE FACE SLIPS, the guise tag's gone | `shot:01-swing` |
| `after\d4-02-the-watch-closes.png` | the Watch comes for him, in its own words | `shot:04-watch` |
| `after\d4-03-taken.png` | and he's done for the day | `shot:05-watch2` |

## D6 -- nothing from up top, down here

Beats `beats\map.txt`, save `bak-merle-down.granasav`.

This lane had M refuse down here. The merge went further -- M opens the Outfall's own local map,
its rooms by name -- so the refusal frame is gone; the merged map is what M shows now.

| frame | what it shows | beat |
|---|---|---|
| `before\d6-c16-map-pitchfield.png` | critic c16: M underground opens PITCHFIELD | `r3b\s16.txt`, `shot:j2` |
| `before\d6-c16-chart-street-bearings.png` | critic c16: the chart reads street bearings | `r3b\s16.txt`, `shot:j4` |
| `after\d6-01-lead-from-the-grate.png` | a lead's SHOW IT is reckoned from the quay grate (SW 92), not from a street the tile numbers happen to share | `shot:02-journal-tab` |

## D11 -- the pack names what you're wearing

Beats `beats\pack.txt`, save `bak-street-priest.granasav`.

| frame | what it shows | beat |
|---|---|---|
| `after\d11-trinket-named.png` | WORN, 7: TRINKET RING OF ILLUSION -- used to be a blank row | `shot:00-pack` |

## D15 and the title

Beats `beats\title.txt`, no save.

| frame | what it shows | beat |
|---|---|---|
| `after\d15-title-blurb.png` | NEW GAME: GABRI'S APPRENTICE, OFF THE BOAT AT DAWN. No Wielder. | `shot:00-title` |
| `after\title-01-first-tap-lands.png` | the first DOWN lands (skips the greyed CONTINUE to LOAD) -- couldn't get it to drop a key | `shot:01-one-tap` |

## D17 -- the sack in the Grate Arm mends you

Waiting still mends nothing -- that's the SLEEP/WAIT ruling and a test pins it. So the fix is a
mend point: the pile of sacking in the first room, by the bars. Lie up an hour, get up whole,
before you ever reach the Thin Fellow.

Beats `beats\sack.txt`, save `bak-respawned.granasav` (full HP at the bars, level 1).

| frame | what it shows | beat |
|---|---|---|
| `before\d17-c21-wait-heals-nothing.png` | critic c21: WAITED UNTIL 00:00, the bar where it was | `r3b\s21.txt`, `shot:wait2` |
| `after\d17-00-grate-arm-sacking.png` | the Grate Arm, sacking on the floor ahead | `shot:00-grate-arm` |
| `after\d17-01-lie-up.png` | THE SACKING -- AN HOUR. MENDS YOU / E - LIE UP; pressed at full HP it says YOU'RE WHOLE. THE SACKING CAN WAIT. | `shot:02-lie-up` |

The save's at full HP so the frame only shows the prompt and the refusal. The actual mend
(40 HP up to whole, clock moves an hour, and a plain WAIT still leaves you at 40) is the
`R3-PLAY D17` test.

## Not in frames

- The red edge flash for D1 is lane H's overlay. This branch only has a stub of
  `Session::flashHit`, so there's nothing on screen yet -- the side it picks is tested.
- The Thin Fellow's escape through the gap is r3-stage's.
