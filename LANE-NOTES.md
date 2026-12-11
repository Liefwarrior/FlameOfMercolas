# Lane M -- maps and passage

Phase 15+ UI rework, lane M. Branch `lane/p15p-map`.

## What's here

- **Local map** (`render/map_screen.*`, `render/session_passage.cpp`). The place you're in, drawn off the real tiles,
  through a fog of war that lifts where you've actually looked (`sim/map_fog.*`, 16 tiles, line of sight stops at
  walls). Door marks, passage stages, the stairs / grate / lift underground, room names, your wedge, people you know
  (the dialogue ledger's), and the followed bearing as a dashed ray (the compass's D8, never a marker). Pan, zoom,
  centre. Underground it's one plan per level, and the ward map isn't offered.
- **Ward map** now shows what you know: stood-in places are filled blocks, heard-of ones are hollow outlines with the
  name in dim ink, never-heard-of ones aren't drawn (no name, no door dot, the cursor and the Index skip them).
  Streets are always known. No quest markers anywhere.
- **Paid passage** (`sim/passage.*`, `content/raws/passage/stages.json`). T / X on a stage opens a confirm with the
  fare, hours, arrival time and your purse after. ENTER pays, the hours pass through the wait machinery, you're put
  ashore with the place plate and a line ("THE WATERMAN PUTS YOU ASHORE AT THE LONG QUAY. 21:40.").
- **One call for Lane J**: `drawMapScreen(target, MapScreenState, area, cache)` draws the ward map, the local map or
  the confirm into any rectangle. `Session::mapScreenState()` builds the state.
- **Save**: new optional section `FOGM` (fog layers + the stops a hand has called). SESS untouched.

## Canon

- Boats: DOCKS-GAZETTEER.md K20 "Merle's Boats -- Boathouse and waterman's hire"; barks.json `personal.merle`
  "Every soul this waterman's carried is a fare." Stairs at the Long Quay and the Beaching Strand (gazetteer rows).
- Carts: DOCKS-GAZETTEER.md sec. 2.7 carter rounds (EAST: Long Store dispatch -> dock-load east -> Bond -> market;
  WEST: ... Dawnstalls muster -> Salt Row -> cooperage -> Ropewalk). Novel wagons, Lord of Trojia L2013 / L2045.
- Guise refusal: watermen and carters run the ward's smuggled freight (K20 "Smuggler infrastructure: false floor,
  night tide-runs"; Carter Weyland "Knows the weight of every crate -- including the ones he was paid not to
  weigh"), so a Watch-kin face is turned away: "NO WATERMAN ROWS THE WATCH." / "NO CARTER HAULS THE WATCH."
- Underground names are the dungeon's own (`quests/dungeon_outfall.json` rooms, "MERLE'S LIFT FLOOR").

## Questions for the owner

1. **Which guise forbids passage?** I picked a Watch-kin face (smugglers' hands won't carry the Watch). Should the
   Priest's robe also be refused, or should a Watch face be *allowed* and just cost more?
2. **Does Merle still row after his floor fight?** The boats run off Merle's stair. Once Merle is beaten under the
   ward, does his boathouse keep a waterman at the stair, or do the boats stop? Right now they keep running.
3. **Fares and hours.** Boat 3 C + 1 per 40 tiles, 1 hour + 1 per 90; cart 2 C + 1 per 40, 1 hour + 1 per 60. That
   puts a ride between a ration (2 C) and a room (12 C). On a ward this size a ride is slower than walking. Is that
   the point (it's for when you're hurt or carrying), or should hours be shorter?
4. **How you learn the stops.** Standing at a stage, the hand calls his round, so every stop of that kind becomes
   "heard of". Leads still make places heard of too. OK?
5. **Level names underground.** The local map calls them LEVEL ONE / LEVEL TWO. Is there a canon name for the two
   runs of the outfall?
6. **Walk-time travel.** The old TRAVEL verb (walk-time fast travel) is unbound now -- T/X are passage. Its code
   (`districtMapTravelPlan`, `travelDistrictMapSelection`, `--travel=`) still exists for its tests. Recommend
   deleting it in a follow-up.

## Performance (60 fps bar)

- The map pages are cached as two pictures (base: frame + tiles + fog + blocks + names; composite: base + cursor,
  wedge, detail, clock, confirm). A still map is one copy a frame. Pans, zooms, new fog and new knowledge redraw the
  base; a cursor press redraws only the live layer. Tests prove cached == uncached byte for byte.
- While the map owns the whole frame, the 3D world isn't drawn under it (`Session::mapCoversFrame`).
- `--bench-redraw` (with `--bench-frames=N`) redraws the overlay every bench frame and prints min / avg / 99th
  percentile fps, the slowest frame and how many frames missed 16.7 ms.
- Measured at 1920x1080, 2500 frames (about 12 s) each, overlay redrawn every frame, on the Intel iGPU, with the
  CPU at 97-100% from other lanes' builds and runs:

  | screen | avg fps | 99% of frames at | min fps | frames over 16.7 ms |
  |---|---|---|---|---|
  | local map, street at dusk | 211.9 | 63.0 | 21.1 | 22 of 2500 |
  | local map, the Gull's taproom | 212.5 | 71.4 | 26.1 | 2 of 2500 |
  | local map, the Outfall level one | 211.1 | 77.8 | 42.7 | 8 of 2500 |
  | ward map | 192.1 | 90.0 | 6.4 | 15 of 2500 |
  | passage confirm | 206.6 | 68.3 | 27.1 | 21 of 2500 |

  The average sits at 4.7-5.2 ms a frame, most of it the backend's 8 MB overlay upload. The few slow frames land at
  random frame numbers, run to run, and track the machine being pegged by other lanes -- they're the scheduler, not
  the map. The min column needs a re-run on a quiet box before anyone signs it off.
- Still per frame: the map's state struct (a few dozen small strings for marks and people) is rebuilt to key the
  cache, and the backend re-uploads the whole overlay texture every frame even when it didn't change
  (`render3d/rl/passes.cpp` `Backend::drawOverlay`). Skipping that upload on an unchanged overlay is the perf lane's
  call.
- **Cross-lane finding:** the shipped exe renders on the Intel iGPU ("Intel(R) Graphics") even though this PC has an
  RTX 5090 Laptop GPU -- Optimus picks the iGPU because nothing exports `NvOptimusEnablement` /
  `AmdPowerXpressRequestHighPerformance`. The plain street at dusk benches about 12 fps at 1920x1080 on it. That's
  the perf lane's call, not this one's.
