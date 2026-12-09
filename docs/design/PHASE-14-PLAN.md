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
- **Four slots** in `saves/` beside the exe -- `autosave.granasav`, `slot1..3.granasav` -- the
  controls file's own rule (no installer, no profile folder, a file you can see and delete).
  `--save-dir=` moves it. Every write goes to `<name>.tmp` and is renamed over the real one.
- **The title** on a plain windowed start: NEW GAME, CONTINUE (the newest save; dim and skipped
  when there's none), LOAD, SETTINGS, QUIT. Drawn on the conversation surface -- two bands, the
  middle of the frame is the street behind it.
- **Pause gains SAVE and LOAD**, between SETTINGS and QUIT, so every row above keeps its digit.
  SAVE opens the slot list (1-3) or says why not, on the card. LOAD opens the list (the
  autosave and 1-3); empty slots are dim and the cursor walks past them.
- **Two questions.** Saving over a full slot turns the row into `SLOT 2 -- WRITE OVER IT? ENTER`;
  loading over play since the last save turns it into `-- LOSE WHAT'S UNSAVED? ENTER`. Second
  press does it, ESC or moving takes it back. From the title there's nothing to lose and it just
  loads.
- **Autosave** on sleep (the bed's R verb and the sleep page) and on the way out (QUIT or the
  window closed). Silent, and silently skipped where a save is refused.
- **The proof**, twice: `test_save_session.cpp` (a live session saved, loaded into a fresh one,
  hash equal, both run ninety-odd seconds with the same hands, still equal -- at 01:00, 08:00,
  20:00), and the save-load twin gate at four hours on both toolchains.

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
| `SESS` | Session | what the build was born from (world, seed, start hour, courier), the errands' flags, a leap's pending landing, the places stood, the street-alarm baselines |

The twin gate writes the same container with one section per registered system, keyed by the
system's own section id (`GULL`, `POPU`, `LEDG`, `DRFT` ...) plus a `CLOK`.

## The load order

1. Read the container. Bad magic, a newer format, a bad checksum, cut short, junk at the end --
   refused, in the container's own words (`SAVE IS DAMAGED`).
2. Every section present, none newer than this build -- or `SAVE IS MISSING A PART` /
   `SAVED BY A NEWER BUILD`.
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

## Captures

All through the real verbs, all into a temp folder (or `--save-dir`) with a fixed date stamp:

- `--title` -- the title over the world, one save on disk.
- `--save-list` -- pause -> SAVE, slot 1 full.
- `--load-list` -- pause -> LOAD, slot 1 and the autosave full.
- `--save-refused` -- the hearing page up, pause -> SAVE, refused, the card saying why.
- `--save-roundtrip` -- the line's session saved, loaded into a fresh one, and the fresh one shot;
  the summary says whether the hashes matched.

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
- **The title is the pause page's other face**, not a new page type -- every key and pad press the
  pause menu answers reaches it through the same doors, and the conversation surface keeps the
  centre clear for free.
- **SAVE and LOAD go above QUIT**, not at the end, so QUIT stays last and moves two digits; the
  rows above it don't move at all.
- **No wall clock in the sim.** The stamp is a number the client hands in.
