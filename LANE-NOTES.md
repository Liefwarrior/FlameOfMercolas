# LANE-NOTES -- p15 r3-stage

Open questions this lane couldn't rule on. Nothing here is canon; it's what's waiting on Eli.

1. **Gabri's body.** He's drawn on the townsman rig (`actorRigOf(PriestOfTheFlame)`), the same
   red-tunic body the Thin Fellow and Merle wear down there. The Priest of the Flame has no robed
   preset and `knight.glb` isn't mapped to anyone. Three men in one tunic in one dungeon is a
   look problem -- r3-bodies owns rigs and guises, so it's flagged for them, not fixed here.
2. **The prompt is aimed, the key isn't.** THE SAWN BARS / CLIMB, THE SAWN GRATE / GO DOWN, the
   skin's EXAMINE and the six clue prompts now only show when you're looking at the thing.
   `interact()` and `examine()` still act on whatever's in reach regardless of aim (the tests and
   the playthrough lean on that). Should the key follow the reticle too?
3. **You arrive facing south.** Coming down the grate you land at 47,42 looking down the arm,
   back to the bars -- Gabri's behind you and the band has to tell you he's there. Turning the
   arrival to face the bars would be a sim/save change (DUNG facing), so it's left alone.
4. **The culvert behind the bars** (gen local 1..3, 13..17, brick floor) is new geometry so
   there's something to see through the bars and somewhere for Gabri to stand. No canon names it.
5. **Moved things, no canon touched:** the Old Stone's glowstone pillar went from gen local 66,22
   to 69,25 (global 101,57) so it's lit from the doorway; the 13 hanging lamps moved off the walk
   lines and now hang 0.02 below the vault at half scale (out of the compass band). The lamps
   sidecar was rebaked with `granadad-bake-lamps`.
6. **The quay checker** (docks Tarwalk C, 196..223 x 58..65, band 19) is still a brick/dirt
   checker in `docks_surface.trojsav`. It's paved over render-only because the population twin
   walks that map. If the map's ever rebaked, fix it in `gen_docks_surface.py` and drop
   `floorMaterial()` in static_pieces.cpp.
7. **Sky in the rooms.** The Holdout and Tide-Run stars came from the world pass lighting the
   Outfall off the surface clock -- at night, ambient near zero and a starry sky shader behind
   anything the eye didn't reach. outfall_stage.cpp now gives the Outfall its own light (no sky,
   fixed fill, carried light). The generator's ceilings and walls are closed (z+2 is solid
   rock, every carve sits inside the 96x64 brick block); I couldn't find a real hole. If a
   critic still sees one, it'll now show as black, so send me the spot.
8. **Surface names underground.** The district plate (`session_hud.cpp`, placeNameAt on the
   body's tiles) read the Docks gazetteer with Outfall coordinates. Fixed: no plate below.
   Still the same in `session_journal.cpp` `journalPlaceAt` -- a journal entry written down
   there gets whatever docks place is at those numbers. The entries don't carry which world
   they were written in, so that's a journal-lane fix.
