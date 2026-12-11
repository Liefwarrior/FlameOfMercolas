# Lane S -- sound (Phase 15+)

The weird beeps are gone. Every sound is now picked by event in
`content/raws/audio/sound_map.json`, loaded at boot and re-read live when the file changes.
A fresh checkout (no Kenney, no LOT) gets real sound from the committed Little Robot subset.

## What the beeps were

The game had no oscillator in the play path. The beeps were **Kenney's "Interface Sounds"**
set: `confirmation_*` is a near-pure tone (spectral flatness 0.007, ~820 Hz), `select_*` and
`bong_*` are tonal too, and `tick_*`/`open_*` are bright electronic blips. Those rows were wired
to every UI event, and a few world events borrowed them as placeholders. Inventory by event
(the call sites as of this branch):

| Event (SoundId) | Was | Where it fires | Kind |
|---|---|---|---|
| UiTick | Kenney `tick_001/002/004` | 25 call sites: every list cursor move (menus, journal, court, dialogue, grimoire), quick-slot binds, kit refusals | **beep** |
| UiConfirm | Kenney `confirmation_001-004` | 15 call sites: accept on every list (menus, journal, court, dialogue, map travel, casebook follow, grimoire equip, item use, trade done) | **beep (pure tone)** |
| UiError | Kenney `error_001-008` | 4 call sites: refusals (casebook x2, trade refused, spell refused) | **beep** |
| UiOpen / UiClose | Kenney `open_*` / `close_*` | non-paper panels open/close (talk, keys, wait, options, pause, court) | **beep** |
| UiSelect | Kenney `select_001-008` | a ground item picked up | **beep, placeholder** |
| SkillUp | LOT `combo_chime`, else Kenney `bong_001` | the skill toast | **beep (fallback)** |
| UiConfirm on a morale bolt | Kenney `confirmation_*` | a morale working landing (session_step) | **placeholder** |
| UiTick on a fizzled cast | Kenney `tick_*` | a cast that slipped (session_combat) | **placeholder** |
| Whoosh on the ember | Kenney/LOT whoosh | the ember's shutter on the Thin Fellow | placeholder (no shutter) |
| CoinHandle for coin IN | Kenney `handleCoins` | every purse change, either way | placeholder (no pickup) |
| BookFlip on the pack | Kenney `bookFlip` | opening the pack page | placeholder |
| BookOpen on a search | Kenney `bookOpen` | going through a body/box (rides the grimoire panel) | placeholder |
| Lockpick | nothing | probe, pin set, pick broke, lock opened, lock forced | **silent** |
| Outfall bed | the Harbour bed (wind, gulls' water) | the dungeon reused the street bed | wrong place |
| Outfall steps | the surface table (brick) | the wet dungeon floor | wrong surface |
| UiClick/UiBack/UiToggle/UiQuestion/UiScroll | Kenney Interface rows | not called anywhere today | beep (latent) |
| `SoundBank::synthetic()` blips | generated sines | **tests and the probe only**, never the game | test fixture, kept |
| Harbour/Interior procedural layers | filtered noise (water-lap, wind) | the street and taproom beds | noise bed, not a beep; kept under the real loops |

**Event count:** 71 SoundIds (57 before, 14 appended: CoinGain, ItemTake, PackOpen, SearchOpen,
FootstepWet, AmbienceCave, LockPinSet, LockMiss, LockPickBroke, LockOpened, LockForced,
CastFizzle, EmberOpen, BoltMorale) plus one new bed (Underground). **Beeps left in the shipped
map: 0** -- no Kenney Interface Sounds row is named by it. (The compiled fallback manifest in
`sound_bank.cpp` still lists them; it only runs if the map file is missing or broken, with a
stderr line saying so.)

## How the map works

- `roots`: `lr` = `content/audio/little-robot` (committed), `kenney`, `lot` (gitignored).
- Per event: `tiers` tried in order, the first with any file on disk wins. Licensed tiers sit
  first where they're better; the `lr` tier is last as the fresh-checkout fallback, or first
  where Little Robot is the right sound (UI, coin, pack, search, wet steps, the cave).
- No loadable tier = silence, on purpose. Silence beats a wrong sound.
- `gain`, `volume: [lo, hi]`, `pitch: [lo, hi]` per event; ranges are re-rolled every play.
  `with` fires another event alongside (the ember is the latch + the hard whoosh).
- **Hot swap:** the running game re-reads the map within a second of a save (background
  thread; the frame thread only try-locks and swaps a pointer, and the old bank is freed off
  it). `GRANADAD_AUDIO_WATCH=0` turns it off. No keybind was needed. A new pack drops in by
  adding a root and editing tiers.

## The full table, to audition

lr = Little Robot (committed), K = Kenney, L = LOT. "->" is the fallback order.

| Event | Files | Gain / volume / pitch | Why |
|---|---|---|---|
| UiTick | lr Menu_Select_00 | 0.35 / .85-1 / 1.08-1.18 | quiet tap, a touch high, every cursor move |
| UiConfirm | lr Menu_Select_00 | 0.7 / .9-1 / .90-.96 | same tap, lower and fuller |
| UiSelect | lr Menu_Select_00 | 0.6 / .9-1 / .98-1.04 | |
| UiOpen | lr Menu_Select_00 | 0.5 / .9-1 / .92-.98 | |
| UiClose / UiBack | lr Menu_Select_00 | 0.4 / .9-1 / .80-.86 | |
| UiError | K impactWood_light 0-2 (-6 dB) -> lr Menu_Select_00 | 0.6 / .9-1 / .72-.78 | a knuckle on wood, low; the tap pitched down without Kenney |
| UiClick / UiToggle / UiQuestion / UiScroll | lr Menu_Select_00 | .5/.5/.45/.3, pitched 1.0-1.25 | unused today, ready |
| CoinGain (new) | lr Pickup_Gold_00-04 | 0.7 / .85-1 / .95-1.05 | the purse got heavier |
| CoinHandle (coin out) | K handleCoins 1-2 -> lr Pickup_Gold (-4 dB) | 1 / .9-1 / .9-1 | coins handed over |
| PackOpen (new) | lr Inventory_Open_00 | 0.8 / .9-1 / .97-1.03 | the bag |
| ItemTake (new) | K handleSmallLeather 1-2 -> lr Inventory_Open_00 (-4 dB) | 1 / .9-1 / .96-1.04 | into the pack |
| SearchOpen (new) | lr Inventory_Open_01 (1.8 s rummage) | 0.7 / .9-1 / .95-1.02 | going through a body or a box |
| FootstepStone | L concrete x12 -> K concrete x5 -> lr Dirt x10 (-3 dB) | 1 / .85-1 (+ engine 0.94-1.06) | dirt on cobbles only when nothing else is there |
| FootstepEarth | L earthground x12 -> lr Dirt x10 -> K grass x5 | same | dirt is dirt: LR ahead of Kenney grass |
| FootstepGravel | L gravel -> K concrete -> lr Dirt (-2 dB) | same | |
| FootstepMud | L mud -> lr Dirt -> K grass | same | |
| FootstepWood / Cloth / Ice / Metal | K (and L) as before | same | **silent on a fresh checkout**: dirt on boards or steel would lie |
| FootstepWet (new) | lr Footstep_Water_00-07 -> K sinkWater | 0.8 / .85-1 | the outfall's floor, every step |
| WadeSplash | L water x12 -> lr Footstep_Water (-3 dB) -> K sinkWater | 1 / .85-1 | |
| AmbienceCave (new) | lr Ambience_Cave_00_loop (37 s seamless loop) | bed gain 0.55 | the Underground bed: cave loop + drips, no wind |
| CaseClosed | L victory_sting -> lr Jingle_Achievement_00 (3.6 s) -> K bookPlace | 0.6 | quest-complete feel; LR only when LOT is absent |
| PlayerDown | L hurt_eric_death -> lr Jingle_Lose_00 (-6 dB, 6 s) | 1 | the lose jingle only where your own voice is absent |
| SkillUp | L combo_chime -> K impactBell_heavy_004 (-6 dB) | 1 | the bong (a beep) is gone; the smallest bell stands in |
| LockPinSet (new) | K metalClick | 0.6 / - / 1.10-1.25 | a pin drops |
| LockMiss (new) | K impactMetal_light 0-1 (-10 dB) | 0.35 / - / 1.3-1.5 | the pick slides, faint |
| LockPickBroke (new) | K impactMetal_light 2-4 | 0.8 / - / 1.4-1.6 | a snap |
| LockOpened (new) | K metalLatch -> lr Trap_00 (-6 dB) | 0.9 | **audition Trap_00**: a mechanism springing (sharp clack, ringing metal tail) |
| LockForced (new) | K impactWood_heavy 0-2 -> lr Trap_00 (-3 dB), with MetalLatch | 1 / .9-1 / .92-1 | shoulder into the door |
| CastFizzle (new) | K cloth 1-4 | 0.6 / - / .96-1.04 | the hand moves, nothing comes |
| EmberOpen (new) | K metalLatch, with WhooshHard | 0.8 / - / .85-.9 | the shutter thrown, the flame's rush |
| BoltMorale (new) | L whoosh 1-4 -> K woosh 1-8 | 0.4 / - / .7-.8 | a low breath of air, not a menu click |
| Book*, Door*, Creak, MetalLatch/Click, Knife*, Chop, ClothRustle, CaseNews | K RPG Audio, as before | 1 / .9-1 / .96-1.04 | real foley already; now with variation |
| Punch*, Thud*, Graze, Whoosh*, Sword*, HelmetHit, HitGrave, Sheathe | L then K, as before | 1 / .9-1 / .95-1.05 | |
| PlayerHurt, Ambience Coastal/Stone/Organic, LegendRung, HarbourBell, WaterDrip | as before | | |

**Committed:** 31 files, 0.60 MB (30 OGGs + CREDITS.txt) in `content/audio/little-robot/`.
Not used, on taste: both Dragon growls and all five Goblin voices (no monsters on the quay),
all five Spells (fantasy shimmer; Granadad's workings are "warm the hands", "scald" -- grounded),
Jingle_Win (10 s, too long), Inventory_Open's siblings, Traps 01-02 (same trigger as 00, more tail).

## Wiring changes (small, in session files)

- `session_step.cpp`: bed picks Underground in the outfall; footsteps pass `wetGround`; coin in
  vs out; the morale bolt.
- `session.cpp`: the bed at attach (same three-way pick).
- `session_interact.cpp`: lockpick probe/force sounds; a ground take is ItemTake.
- `session_hud.cpp`: a search opens with SearchOpen. `session_panels.cpp`: the pack opens with
  PackOpen. `session_combat.cpp`: CastFizzle, EmberOpen.

## Licensing

- CC-BY 3.0 credit in `content/audio/little-robot/CREDITS.txt`, the in-game credits (a new card
  before the thanks), and `README.md`. CREDITS.txt links the legal code by URI (CC-BY 3.0 s4(a)
  allows the URI) and lists the changes made, as s4(b) asks.
- `.gitignore` and `.dockerignore` admit `content/audio/`. Kenney/LOT stay ignored. Every
  Kenney/LOT row has an `lr` fallback or falls to silence.

## Open questions for the owner

1. **Death jingle:** Jingle_Lose plays on death only when the LOT death voice is missing. Want it
   on every death, or never? (One edit in the map: move or delete the `lr` tier on PlayerDown.)
2. **Case-close jingle:** same shape -- the LOT victory sting wins when it's there. Prefer the
   Little Robot achievement jingle?
3. **Trap_00 on a lock opening** (fresh checkout only): keep, or silence?
4. **Spells:** no spell sound from the pack fits a grounded working. Want a cast sound per working
   (scald, warm the hands...) from a different pack?
5. **Wood/metal steps on a fresh checkout** are silent. OK, or want a committed wood set?

## 60 fps

Audio never touches the frame with I/O or decoding: the bank decodes at boot, the hot swap
decodes on its own thread, and the frame thread only ever try-locks. `--fps-hold=N` (new, the
windowed game timed after 2 untimed seconds) also prints what audio cost the frame thread:

| Run (hidden desktop, vsync on, audio live) | min fps | avg fps | audio on the frame thread |
|---|---|---|---|
| `--demo=quay --fps-hold=10 --width=960 --height=540 --scale=2 --time=19` (1920x1080) | 7.2 | 10.6 | 105 calls, 2.8 us avg, 40.8 us worst, 0.29 ms total (0.003%) |
| `--demo --fps-hold=10 ... 960x540 x2` (1920x1080) | 6.0 | 10.1 | 101 calls, 1.5 us avg, 3.3 us worst (0.001%) |
| `--demo --fps-hold=10 --width=640 --height=360 --scale=2` (1280x720) | 9.3 | 12.3 | 122 calls, 1.4 us avg, 20.3 us worst (0.002%) |
| no demo, standing on the street, 1920x1080 | 6.4 | 10.0 | -- |

| same quay hold, with lane P's `gpu_preference.cpp` linked in locally (not committed) | 10.1 | 16.2 | 161 calls, 1.5 us avg, 3.9 us worst, 0.23 ms total (0.002%) |

**The game is nowhere near 60 in this lane's build, and audio is not why**: 0.2-0.3 ms of a
10 s hold, worst single call 41 us. The same ~10 fps shows standing still and at 720p. Lane P
found the cause (the laptop puts the exe on the Intel iGPU; their `gpu_preference.cpp` asks for
the RTX) plus renderer work (`rig_skin`, `lean_draw`) -- their in-progress exe measures ~36 fps
headless on this same scene. That's their ground, not this lane's. The demo's first seconds
hold still, so few footstep calls land in these windows; each one is the same ~2 us `playOn`
(a mutex and a voice push), and the cadence gate caps them at ~5 a second.

## Checks

- WSL `build-sound` (gate flags, -Werror): all 1681 doctest cases pass (one run cut off by my own
  3000 s timeout inside the slow Debug ward-actors case, rerun from there: 135/135). Note:
  `content/tests/test_world_reader.cpp` fails to compile under GCC 15 `-Werror=unused-result`
  (pre-existing, not this lane's file).
- Twin gate on the Windows exe: `--tavern --ticks 900` 0x8C76EB3C5DA2BEB8, `--population
  --population-hour 16 --ticks 7200` 0x499B2D62A49840B5 -- both PASS, unmoved.
- `--audio-selftest`: `sound map loaded, 257 files (0 not on disk), UiTick from lr`; a fresh
  checkout (map + little-robot only): `85 files (310 not on disk), UiTick from lr`.
- Standalone pack: 406 entries, 2.5 MB, carries content/audio.
