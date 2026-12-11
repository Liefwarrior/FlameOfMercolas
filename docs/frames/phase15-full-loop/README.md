# Phase 15 -- full loop and polish frames

Proof shots for Phase 15 (OBLIVION-PLAN 8.8, "Full loop and polish"): the expanded pause settings
page, the Ring of Illusion guise picker and street HUD indicator, the nine-room Outfall Dungeon
(entry grate, the Parlour with the Thin Fellow, Merle's lift chamber), the Epilogue and Credits
front pages, and the ten-beat scripted `--playthrough` strip from start to finish with a mid-run
reload.

- **Base ("before"):** `383b1018` (`origin/main`, Phase 14 merged)
- **Branch ("after" and all Phase 15 shots):** `phase/15-full-loop` at `e95bbf94`

**These top-level `p15-*.png` are history, not the game as it stands.** They were shot at
`e95bbf94`, before the three critic rounds. Everything since lives in `r3/` (bodies, stage and
play, each lane merged -- see the SHAs there) and `docs/frames/phase15plus/<lane>/`. Read a
top-level shot as "what Phase 15 first looked like", never as proof of anything current.

Every shot ran at 1280x720 (`--width=1280 --height=720 --scale=1`) on the hidden desktop with
`GRANADAD_CONTENT_DIR` pointing at that tree's `content`.

## Phase 15 feature shots

- `p15-settings.png` -- `--smoke=0 --hold --time=8 --pause=settings`. Shows the `OPTIONS` rows
  (`VOLUME`, `EFFECTS`, `MUSIC`, `DAY` length) with column-aligned values and the contextual
  `LEFT/RIGHT ADJUSTS.` hint. Does not show live audio playback or Gilded Gull door sound triggers
  (covered in `test_settings.cpp`).
- `p15-guise-menu.png` -- `--smoke=0 --hold --time=20 --guise=menu`. Shows the Ring of Illusion
  `ACT AS` front-page overlay with all four guises (`DOCKHAND`, `WATCHMAN`, `PRIEST OF THE FLAME`,
  `SHOPKEEPER`) plus `DROP GUISE`, clear centre viewport, and hidden weapon viewmodel.
- `p15-guise-watchman.png` -- `--smoke=0 --hold --time=20 --guise=watchman`. Shows the live Docks
  street with the `AS WATCHMAN` badge in the top-right corner. Does not show Watch frisk exemption,
  street deference, Flame pierce, or out-of-character break events (covered in `test_persona.cpp`).
- `p15-dungeon-entry.png` -- `--smoke=0 --hold --time=20 --dungeon=entry`. Shows The Grate Arm
  inside `outfall_dungeon` with the sawn grate bars, full hanging lantern framed inside the room,
  zero tavern furniture, suppressed surface compass pull, the contextual `THE SAWN BARS / E -
  EXAMINE` clue reticle, and the ruled entry line (`THE BARS ARE SAWN THROUGH AND SET BACK IN
  RUST-PASTE. NOT A GRATE. A DOOR.`).
- `p15-dungeon-parlour.png` -- `--smoke=0 --hold --time=20 --dungeon=parlour`. Shows the Parlour
  with smuggler stores along the walls, clean combat viewport (reticle silent during boss fights),
  and the Thin Fellow centred in raised-dagger guard stance.
- `p15-dungeon-merle.png` -- `--smoke=0 --hold --time=20 --dungeon=merle`. Shows Merle's lift
  chamber with the four-post timber lift frame, hanging lantern offset cleanly off Merle's shoulder,
  flanking barrels, and Merle ready to fight.
- `p15-epilogue.png` -- `--smoke=0 --hold --time=20 --epilogue`. Shows the `AFTER THE OUTFALL`
  epilogue card band over the dusk sunset harbour waterfront (`(152, 59, 19)` WNW across piers,
  docks crane, and setting sun) with clear centre and zero weapon viewmodel bleed.
- `p15-credits.png` -- `--smoke=0 --hold --time=20 --credits`. Shows the Credits front page with
  `CONTINUE IN THE DISTRICT` and `NEW GAME` over the same dusk sunset harbour waterfront and zero
  viewmodel bleed.

## Ten-beat scripted playthrough (`playthrough/`)

Captured in one run via `--playthrough=playthrough --width=1280 --height=720 --scale=1`
(`10/10 beats, save=178763B, sameHash=yes, continued=yes`).

- `playthrough/01-creation.png` -- Devin sheet applied with the `CHARACTER` tile focused (showing
  Devin's starting skills and ranks alongside `THE CHART`, `THE LETTERS`, and `THE CASEBOOK`).
- `playthrough/02-talk.png` -- Conversation page open with Wenn Bollard on the Docks street.
- `playthrough/03-trade-equip.png` -- Brann's Chandlery trade page open with the cutlass worn and
  the weapon viewmodel cleanly hidden behind the trade modal.
- `playthrough/04-fight-cast-rest.png` -- After a cutlass swing, casting `KNIT THE SKIN`, and
  resting two hours (`10:00`).
- `playthrough/05-save-reload.png` -- Same scene immediately after saving to disk (`178,763` bytes)
  and reloading into a fresh session with identical `simHash`.
- `playthrough/06-dungeon-entry.png` -- Live world transition into The Grate Arm carrying the
  equipped cutlass (solid curved tip), active spell timer, and casebook state.
- `playthrough/07-dungeon-parlour.png` -- Confronting the Thin Fellow in the Parlour (reticle
  suppressed during combat).
- `playthrough/08-dungeon-merle.png` -- After marking the Thin Fellow and picking up the
  `sleeve_knife`, confronting Merle at his lift floor with the lantern framed cleanly off-axis.
- `playthrough/09-epilogue.png` -- Live lift transition back onto the dusk-lit Docks harbour quay
  at `(152, 59, 19)` (angled WNW across the piers, docks crane, and setting sun) carrying the Ring
  of Illusion, `sleeve_knife`, and full surface ledgers as Watchman, with Epilogue open and zero
  weapon viewmodel bleed.
- `playthrough/10-credits.png` -- Credits open over the twilight harbour quay with `CONTINUE IN THE
  DISTRICT` and `NEW GAME` (verified continuing back into live play at the end of the run).

Note (F1 fix round): these frames were taken before the fix round, and back then `--playthrough`
placed the body room to room under the ward and set the trail's last leads straight on the book.
It doesn't now. The trail's walked lead to lead (the `--trail` walk), the quay's walked to the
sawn grate, and under the ward every move from the Grate Arm to Merle's lift is the body's own legs,
down the stair with the use key -- `test_outfall_walk.cpp` checks every step lands next to the last.
G3 took the last thing it set away: Devin's sheet isn't topped up any more. The Old Stone's crossed
on his own blood (the door-keeper drawn to the stair end, the two at the glowstone taken from
behind), hurt's mended at the crew's bedroll or the Parlour's basin like anybody's would be, and
both bosses are duels fought on the guard -- `test_outfall_fight.cpp` runs the same thing on a
fresh MC. The Thin Fellow goes to Gabri's ember, opened in his face with the use key once he's worn
down (or a held blow's broken his guard). The way
out now comes up at Merle's floor in his boathouse (`119, 53, 19`), not on the Tarwalk quay;
09/10 need retaking.

## Standard before / after pairs (`before/` vs `after/`)

Same flags on base (`383b1018`) and branch (`e95bbf94`). All seven are byte-identical (SHA256
verified, `STANDARD_DIFFS=0`) -- nothing in the existing Docks world or HUD moved.

- `before/std-01-time8.png` / `after/std-01-time8.png` -- `--smoke=0 --hold --time=8`
- `before/std-02-time19.png` / `after/std-02-time19.png` -- `--smoke=0 --hold --time=19`
- `before/std-03-time22.png` / `after/std-03-time22.png` -- `--smoke=0 --hold --time=22`
- `before/std-04-gull.png` / `after/std-04-gull.png` -- `--threshold=gull --time=20`
- `before/std-05-piers.png` / `after/std-05-piers.png` -- `--threshold=piers --time=9`
- `before/std-06-pitch-up.png` / `after/std-06-pitch-up.png` -- `--smoke=0 --hold --time=8 --pitch=45`
- `before/std-07-pitch-down.png` / `after/std-07-pitch-down.png` -- `--smoke=0 --hold --time=8 --pitch=-45`
