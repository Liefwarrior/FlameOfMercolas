# Lane J -- the notes

Tab opens the notes. Five full-screen tabs, the four tiles are gone: SHEET, PACK, GRIMOIRE, MAP, CASEBOOK. The world holds still while they're up. Q and E (LB and RB on a pad) flip the tabs and wrap. Left and right (LT and RT) step the sub-tabs. Up and down pick a row, the wheel too, PageUp and PageDown jump. Enter (A) does the row's verb. Esc (B) backs out one layer: out of a case's log to the list, out of the list to the street. Tab or J closes from anywhere, M opens straight onto the map. The mouse clicks the strip, the sub-tabs, the column heads (sort, click again to flip) and the rows (hover picks, click does).

The tabs:

- **SHEET** -- attributes as bars, green when fortified and red when drained, with the difference beside them. The body (health, wind). The Legend's five tracks and their titles. Major, minor and the other skills, each with a bar toward the next point and its governing attribute. No levels anywhere. Standing with every faction, the rank or OUTSIDE, and where the next rung is. The ward's counts: reputation, coin, heat, load, cases closed, letters kept, craftings known.
- **PACK** -- ALL / ARMS / WEAR / REMEDIES / ODDS. Columns NAME, the slot it's on (HAND, OFF-HAND, HEAD, BODY, HANDS, FEET, TRINKET -- anything on you is named in its slot, even a ring the carried list never counted), WT, WORTH, COND. Z sorts (name, weight, worth, condition), a click on a head sorts by it. Load against the limit and coin up top. Focus anything you could wear and the right side reads it against what you've got on, green for better, red for worse. Enter wears, takes up, uses or takes off. X drops. A digit puts it in a quick slot.
- **GRIMOIRE** -- ALL / AT A TARGET / BY TOUCH / ON YOURSELF / HOLDING NOW. Cost in wind, kind, reach, strength, how long it lasts, recovery, difficulty, the skill it needs. Enter readies it, a digit slots it. HOLDING NOW is what's on you this minute and how long it has left.
- **MAP** -- Lane M's ward map, untouched, with the strip over it. Its own keys work as they always did.
- **CASEBOOK** -- OPEN / CLOSED / LETTERS. Every case, the one you follow wears the diamond. Enter steps into the case's log, oldest first, every lead with its day and hour. F follows the picked lead (puts it on the compass). I still opens the journal index. Letters read in the parchment ink.

## Frames

All at 1280x720 unless the name says 1920x1080. Every one is the real exe on a hidden desktop, `GRANADAD_CONTENT_DIR` pointed at this tree's `content`:

    pwsh -NoProfile -File scripts\shoot-notes.ps1 -Exe <tree>\build-journal-win\bin\granadad.exe -Launcher C:\repositories\fom-s1\scripts\run-hidden.ps1
    pwsh -NoProfile -File scripts\shoot-notes.ps1 -Exe ... -Launcher ... -Width 1920 -Height 1080 -Only '^(sheet|pack-compare|pack-scrolled|grimoire-all|map|casebook-log)$'

Each frame is `granadad.exe --smoke=0 --hold --width=1280 --height=720 --scale=1 <line> --screenshot=<name>.png`, the line being:

| Frame | Line | What it shows |
|---|---|---|
| `sheet-*.png` | `--flame=away --refocus=notes:sheet` | The sheet after the Flame's line: FLAME on the Legend, LINKCRAFT moving, the Temple at ACOLYTE |
| `pack-all-1280x720.png` | `--pack=load --refocus=notes:pack:0:0` | The pack line's haul, coat on the BODY, knife in the HAND, a THEIRS item in the detail |
| `pack-arms` / `-wear` / `-remedies` / `-odds` | `--pack=load --refocus=notes:pack:N:0` | The four filters (REMEDIES is empty on this line, so it's also an empty state) |
| `pack-sorted-weight-1280x720.png` | `--pack=load --refocus=notes:pack:0:0:1` | One press of Z: heaviest first, the arrow on WT |
| `pack-compare-*.png` | `--gear=twohand --refocus=notes:pack:1:0` | The diff: the cutlass against the maul in your hand. DMG worse, reach shorter, speed faster, puts the maul down |
| `pack-scrolled-*.png` | `--refocus=notes:pack:0:40:0:stock` | A long list scrolled to the bottom, the up arrow showing. `stock` hands a man at full MIGHT one of everything, lightest first, until the load says no |
| `pack-empty-1280x720.png` | `--refocus=notes:pack:3` | An empty filter says so in its own words |
| `grimoire-all` / `-target` / `-touch` / `-self` | `--flame=away --refocus=notes:grimoire:N:0` | The Flame's sixteen craftings and the three reach filters |
| `grimoire-holding-1280x720.png` | `--flame --cast --refocus=notes:grimoire:4:0` | CLEAR THE HEAD holding on you, WIT +1, the minutes left |
| `grimoire-empty-1280x720.png` | `--refocus=notes:grimoire:0` | Nothing learned yet, and who teaches |
| `map-*.png` | `--refocus=notes:map` | Lane M's map in the shell |
| `casebook-open-1280x720.png` | `--case=gull --refocus=notes:casebook:0:0` | Two cases, the followed one marked |
| `casebook-log-*.png` | `--trail --refocus=notes:casebook:0:0:0:log` | Inside the Bloodletter's log after the trail, scrolled to the newest lead, the compass on it |
| `casebook-follow-1280x720.png` | `--trail --refocus=notes:casebook:0:0:0:log:follow` | F pressed inside the log: the compass answer takes the note row, the foot keeps every label |
| `casebook-closed-1280x720.png` | `--refocus=notes:casebook:1` | Empty state |
| `casebook-letters-1280x720.png` | `--refocus=notes:casebook:2:0` | Empty state |
| `notes-pad-*.png` | the script's pad run (`--padscript=...up,...rb,...rb,rt...`) | The pad's own path: D-pad up opens, RB turns, RT steps the sub-tab (AT A TARGET, empty for a fresh hand). Strip reads LB RB, LT RT |

`--refocus=notes:TAB[:FILTER[:ROW[:SORT[:log|stock|follow]]]]` makes the same calls the keys do. TAB is sheet, pack, grimoire, map or casebook.

## Nothing gets clipped

No label ends in "..". A line too long for its room is shortened on purpose, the way a clerk would: the leading THE goes, then the small words, then the longest word is cut to a stem with a stop (MERCHANT ROW -> MERCH. ROW). A fact's value that doesn't fit wraps under itself instead, and a number keeps its unit with it.

## Speed

The page is drawn once into a picture whenever something on it changes, and copied whole every frame after. While it's up the world isn't drawn under it (not a pixel of it shows). Ten-second holds at 1920x1080, vsync off, laptop 5090 (fps, avg / 1% low / worst single frame):

| page | street, 16:00 crowd | taproom | dungeon |
|---|---|---|---|
| (no page, for scale) | 46 / 41 / 40 | 31 / 16 / 15 | 130 / 99 / 63 |
| SHEET | 315 / 135 / 36 | 311 / 184 / 71 | 235 / 121 / 59 |
| PACK | 314 / 177 / 108 | 306 / 196 / 151 | 307 / 170 / 113 |
| GRIMOIRE | 289 / 125 / 27 | 298 / 159 / 56 | 256 / 158 / 83 |
| MAP | 295 / 151 / 83 | 241 / 111 / 29 | 304 / 133 / 18 |
| CASEBOOK | 317 / 155 / 37 | 280 / 162 / 79 | 334 / 167 / 97 |

Every page sits way over 60 on average and on the 1% low. The worst-frame column is a handful of one-off hitches (a few frames out of ~3000) where drawing the page cost under 2 ms -- it's the uncapped loop stalling on present, not the page. The no-page row is the world itself on this branch, which is another lane's problem.
