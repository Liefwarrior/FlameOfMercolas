# Phase 14 plan: save and load

Issue: Uncbox #34. Spec: OBLIVION-PLAN section 8.7 ("Save and load"). Base: main at `0e6421d3`
(Phase 13 merged). Built on `phase/14-save-load` in three pieces: the people and the roll's
codecs (`f1fc7692`), the container and the Gull's codecs (`d7874160`), and this -- the session,
the slots, the pages, the gate.

This is what shipped. The format and the load order are the contract; the rest is how it's
reached.

## What shipped

- **A save is the whole state, written down.** Never the inputs replayed. Every owner writes
  its own section with its own codec, and every codec reads everything, checks it, and only then
  commits -- so a section that refuses leaves nothing half-written.
- **A load is a fresh session.** Built from the save's own world, seed, starting hour and
  courier switch, the engine clock put back on the saved tick, every section decoded onto it,
  then the constructor's frame-one snaps run again so nothing already true plays as new. If any
  part refuses, the half-built session is thrown away and the player is still standing where
  they were, with the reason said.
- **Five files** in `saves/` beside the exe -- `autosave.granasav`, `slot1..3.granasav`,
  `autosave-older.granasav` -- the controls file's own rule (no installer, no profile folder, a
  file you can see and delete). "Beside the exe" is worked out off the exe's own path, the same
  lookup the content folder uses, never the working directory, so a shortcut that starts the game
  somewhere else still finds them. `--save-dir=` moves it.
- **Writes are atomic.** The new save goes to `<name>.tmp`, flushed to the disk, then moved over
  the real one in one replace (`MoveFileExW` with `REPLACE_EXISTING | WRITE_THROUGH` on Windows,
  `fsync` then `rename` on POSIX, and the folder synced after). The live save is never deleted to
  make room: a write that fails leaves it byte for byte as it was, and the player is told
  (`COULDN'T WRITE THE SAVE -- SLOT 1 IS AS IT WAS.`, `AUTOSAVE FAILED -- THE LAST ONE IS SAFE.`).
- **The front pages.** The title, the pause menu and both slot lists are one page type
  (`render/front_page.hpp`): a header band across the top (the name, a line or two of detail, a
  note in the alert ink, the keys with their verbs), the rows in a band across the bottom, the
  middle of the frame the street's. Rows are a cell plus a unit of air tall, so the highlight
  never clips a glyph; both bands keep at least two units off their edges.
- **The title** on a plain windowed start: NEW GAME, CONTINUE (the newest save; dim and skipped
  when there's none), LOAD, SETTINGS, QUIT, in one centred column under the name in the HUD's big
  lettering. The street's place signs stand down behind it. A damaged or newer-build autosave is
  said up front -- `AUTOSAVE IS DAMAGED -- CONTINUE LOADS SLOT 1` -- not skipped in silence.
- **Pause gains SAVE and LOAD**, between SETTINGS and QUIT, so every row above keeps its digit.
  The menu's header carries the build, the day, the hour and the place (the corner clock stands
  down while it's up). SAVE is dimmed while it would refuse and still takes the cursor; ENTER on
  it says why, in the note. LOAD opens the list (both autosaves and 1-3); empty slots are dim and
  the cursor walks past them.
- **The lists say each thing once.** A row is the slot and the game time (`SLOT 1  DAY 3 21:40`);
  the header says where and when it was written, for the row under the cursor. An empty slot on
  SAVE reads `EMPTY -- SAVE HERE.` Playtime isn't shown: nothing tracks it, and I'm not inventing
  a number for a row.
- **Two questions.** Saving over a full slot turns the row into `SLOT 2 -- WRITE OVER IT? ENTER`;
  loading over play since the last save turns it into `-- LOSE WHAT'S UNSAVED? ENTER`. Second
  press does it, ESC or moving takes it back. From the title there's nothing to lose and it just
  loads.
- **Autosave** on sleep (the bed's R verb and the sleep page) and on the way out (QUIT or the
  window closed). It says so: `AUTOSAVED` in the toast row (no chime), and a manual save gets
  `SAVED -- SLOT 2` there too once the pause menu is down. Where a save is refused (talking,
  custody) the armed QUIT reads `NOT SAVED -- QUIT ANYWAY? ENTER` instead of `QUIT -- SURE?`.
- **The autosaves rotate by run, not by write.** Every new game and every load is a new run with
  its own id, written into `SESS`. A run's first autosave moves whatever autosave is on disk --
  another run's -- down to `OLDER AUTOSAVE`, then takes the slot; every later one overwrites its
  own in place. So loading an older save and quitting can't eat the newer autosave, and NEW GAME
  never costs the last game anything: it's one row down the LOAD list. NEW GAME writes nothing
  itself, so it asks nothing.
- **The proof**, twice: `test_save_session.cpp` (a live session walked 443 steps -- seven-odd
  seconds -- into 01:00, 08:00 and 20:00, the test checking the hour at the save; saved, loaded
  into a fresh one, hash equal on the spot; then both run 5,400 steps, ninety seconds, with the
  same hands, the hash checked every fifteen; and a save of the loaded one equal byte for byte to
  a save of the original), and the twin gate's save-load runs on both toolchains (below).

## The format

`.granasav` is `sim/savefile.hpp`'s container:

```
"GRANASAV"  u16 format version  revision  i32 day  i32 secondOfDay  place  u64 realTime
u32 section count  CRC32C of the header
then per section: 4-char tag  u8 version  u32 length  bytes  CRC32C
```

Little-endian, no padding, nothing a toolchain can disagree about. The header is what the slot
list reads without decoding a single section. `realTime` is the wall clock in seconds, handed in
by the client -- the sim never asks the machine what time it is; captures and tests stamp a fixed
number so their frames don't move.

## The sections

| Tag | Owner | What |
|---|---|---|
| `CLOK` | Session | the engine tick, the session clock, the seconds elapsed, the movement step inside the second |
| `TVRN` | `Tavern` | the Gull and the player's whole sheet: dialogue, skills, kit, grimoire, fatigue, attributes, shops, ledgers, contracts, radiant board, journal log |
| `WARD` | `Ward` | the compound roll |
| `PEOP` | `WardPopulation` | every body in the ward |
| `BODY` | `PlayerBody` | where you stand, which way you face, mid-leap or not |
| `CASE` | the three `Casebook`s | the quiet tenant, the sheet, the eviction |
| `SESS` | Session | what the build was born from (world, seed, start hour, courier), the run id (the autosave rotation's), the errands' flags, a leap's pending landing, the places stood, the street-alarm baselines, the followed lead, the quick-bar slot, how many times the wheel's how-to has shown |

The twin gate writes the same container with one section per registered system, keyed by the
system's own section id (`GULL`, `POPU`, `LEDG`, `DRFT` ...) plus a `CLOK`.

## The load order

1. Read the container. Bad magic, a newer format, a bad checksum, cut short, junk at the end --
   refused, in the container's own words (`SAVE IS DAMAGED`).
2. Every section present, none newer than this build -- or `SAVE IS MISSING A PART` /
   `SAVED BY A NEWER BUILD`. The container's format number is checked before its checksum, so a
   newer build's file is named as that, not as damage. Each codec's own head (`CK`, `PB`, `CS`,
   `SN` ...) carries a version too; one this build didn't write is refused, never guessed at.
   `test_save_session` bumps every one of them and checks the refusal.
3. A fresh Session from the caller's config with the save's world, seed, start hour and courier
   over it; no opening page, no starter spells.
4. `PhasedEngine::restore_tick(tick)` -- the counter RNG is `mix(seed, salt, tick)`, so seed plus
   tick is the whole of it.
5. `WARD`, then `PEOP`, then `TVRN` (the room borrows the people), then `BODY`, `CASE`, `SESS`,
   then the clock.
6. `seedAfterLoad`: every eased row snapped, the HUD's earned-text edges re-read, and the
   comparison baselines (blows blocked and turned, steel out, hands up, books closed, the last
   join / flee / demand spoken, winded) taken off the loaded state, so a load never fires a
   "you just got hit" for a hit that happened before the save.

## Refusals

- **Saving:** in a conversation, with a pick in a lock, in custody (the officer's hand, the
  hearing, the wait for it), on the title, after the rope. Said out loud and printed on the pause
  card it was pressed on (`CAN'T SAVE IN CUSTODY.`).
- **Loading:** damaged, cut short, a newer build's, a part missing, or bytes from another world
  (a section that won't decode onto the fresh bake). Built BEFORE anything comes down: the
  current game survives a refused load.

## What's left out, and why

- **Pages, cursors, toasts, eases.** A load opens on the world with nothing up. Saving which page
  you had open is a lot of state for no play.
- **The tutor bands' "seen" state.** The `TutorBand` eases and the `*WasOpen_` edges are
  presentation: they decide whether a how-to line is fading in THIS frame, and the snaps after a
  load re-read them off what's open. The one how-to with a real count -- the wheel's, shown twice
  and then never -- is saved, so a load doesn't teach it a third time.
- **Playtime.** Not tracked anywhere, so not on the slot rows.
- **"Entering a settlement" autosave.** There's no such seam: the build is one district, the
  Docks, and its places are named streets (`placeNameAt`), not settlements you enter. The nearest
  real edge is fast-travel arrival; I didn't invent a settlement boundary to hang it on. When a
  second district lands, its gate is the hook.
- **The synthetic gate systems' per-tick draw counters.** `DriftSystem` zeroes them at the top of
  every tick before reading one, so between ticks they carry nothing. Everything else every
  synthetic system holds is saved.
- **Old formats.** Format version 1 is the only one. A newer file is refused, never guessed at.

## The gate

```
granadad-twin-gate --tavern --ward --population --population-hour H --ticks 2400 --save-at 2000
```

Run A straight. Run B to t=2000, every system into one `.granasav`, the engine dropped, a fresh
one built, restored, carried on to 2400. Held to each other on the combined hash and every byte
of the report (B's report is the first life's up to the save, the second's after it). H is 1, 8,
16 and 22; the save lands inside the street assault's window, so a fight mid-swing crosses the
gap. In ctest (`granadad-twin-run-gate-save-load-h1/h8/h16/h22`), printed once in the Docker log,
and run at all four hours in `verify-windows.ps1`.

Two longer ones ride ctest beside them:

- `granadad-twin-run-gate-save-load-population-7200` --
  `--population --population-hour 16 --ticks 7200 --save-at 3600`: two hours of the evening
  district, saved at the hour.
- `granadad-twin-run-gate-save-load-midnight` -- `--tavern --ward --ticks 18600 --save-at 17940`:
  19:00 to 00:10, saved at 23:59, so the day number rolls on the far side of the load.

Every gate section carries a version byte (`kGateSectionVersion`, the clock's included) and the
load reads it: anything else is refused by name. The gate's log prints the save's size and its
CRC32C, and the cross-toolchain fingerprint (`world_hash_report`, now version 2) carries a
save-load block -- the save's bytes and CRC32C, whether it loaded, and the loaded run's hashes --
so `verify-windows` holds Linux and Windows to writing the SAME file, not just each reading back
its own.

## Captures

All through the real verbs, all into a temp folder (or `--save-dir`) with a fixed date stamp,
2026-01-01 12:00 UTC -- round on purpose, so it reads as pinned rather than as the day the shot
was taken:

- `--title` -- the title over the world, one save on disk.
- `--save-list` -- pause -> SAVE, slot 1 full.
- `--load-list` -- pause -> LOAD, slot 1 and the autosave full.
- `--save-refused` -- the hearing page up, pause -> SAVE, refused, the page saying why.
- `--save-roundtrip` -- the line's session saved, loaded into a fresh one, and the fresh one shot;
  the summary says whether the hashes matched.
- `--autosave-toast` -- triggers an autosave and shoots the `AUTOSAVED` toast on screen.
- `--pause` -- gets the same temp save folder so the shot shows the real player pause card with
  SAVE live; the seven standard world shots do not touch it.

The title never shows on `--smoke`, `--threshold`, `--screenshot`, the demo, the case watch, a
pad-scripted run or a frame dump. `--no-title` skips it on a plain start too.

## Baselines

None moves. Phase 14 adds no hashed field: the codecs read and write the state the hashes already
fold, the session's new members are UI, and the gate's new mode is a second way to reach the same
run. `granadad-twin-gate --population --population-hour 16 --ticks 7200` reads
`0x499B2D62A49840B5`, 23,419 bytes, and `--tavern --ticks 900` reads byte-for-byte what main's
own build reads on the same toolchain (3,153 bytes).

## Decisions

- **Load first, tear down second.** The client builds the loaded session before the current one
  goes; a refusal costs nothing.
- **The title is the pause page's other face** -- every key and pad press the pause menu answers
  reaches it through the same doors. All four faces draw as front pages, so the title, the menu
  and the lists read as one register and the centre rule holds on every one.
- **Rotate the autosaves, don't skip them.** The world keeps ticking under the pause menu, so
  "skip the autosave until the loaded game has moved" can't tell a load from a minute of play.
  A run id can.
- **SAVE and LOAD go above QUIT**, not at the end, so QUIT stays last and moves two digits; the
  rows above it don't move at all.
- **No wall clock in the sim.** The stamp is a number the client hands in.
