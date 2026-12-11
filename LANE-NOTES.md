# lane/p15p-climax -- notes and open questions

Stuff this lane decided without a ruling, or found and left for the lane that owns it.

## Needs a ruling (not canon -- my picks)

- **Creation bust costumes.** The homeland / calling / omen layers on the creation bust are my own reads, not from the docs or the novel:
  - Trojian -- red cloak, bronze pin. Mercian -- green hood down, bow strap. Reman -- faded blue scarf. Frandian -- sheepskin collar.
  - Callings: dockhand smock + hook, deckhand striped jersey + rope, watch runner tabard + whistle, netter net, mudlark rags + probe, roof tenant patched coat + candle, almsbearer bowl, stallkeep green apron + purse, copy clerk black coat + quill.
  - Omens: Eclipse -- dark crescent under the eye + black disc on a cord. Offering Night -- soot on the cheek + ember charm. Almighty -- six beads.
  - All of it lives in `native/src/render/creation_portrait.cpp` (`homelandLayer` / `callingLayer` / `omenLayer`), so swapping any of it is a one-liner each.
- **Gabri's prompt note** reads YOUR MASTER. That's from the brief ("Gabri is the MC's master"), not a line from the novel -- if he's got an epithet, swap it in `session_interact.cpp`.

## For other lanes

- **dress -- the beige lump at the Grate Arm (player critic P5, c19/c21).** It's not the hands. It's `prop_sack` (`SM_Gen_Prop_Sack_Stack_01`), the mend-point sack stack from a01dd84f, sitting 4.8 m out on the floor, untinted cream. From the default eye it lines up on the fist and the lantern and reads as stuck to them. Tinting it hessian (or moving it off the eye line) would kill it.
- **audit -- dead code.** `buildShedSkin` in `actor_instances.cpp` isn't called any more -- the stage builds its own hide mesh (`buildShedSkinMesh` in `outfall_stage.cpp`).
- **CPU path.** `drawActor` (the CPU fallback) doesn't draw the head pieces (cut / beard / hat), so the distinct heads only show on the GPU path.
- **perf -- street-19** was already under 60 fps min before this lane (40.9 min on the round-4 exe). Not mine to chase, but flagging it.

## Left open here

- **V7 boathouse.** The eye now stands 0.44 off walls, bars and posts in the tile grid, but the pit prop in `boathouse` is a placed static, not a tile -- it still fills the right of the frame. Pushing the eye off placed props needs the prop footprints on the render side; didn't get there.
- **P12.** LOOK drives the bust on the custom page (`appearanceIndex_` -> the ward type's face), but there's no capture flag that steps LOOK, so the before/after pair only shows the bust is there -- flip LOOK in the game to see it change.

- The in-hand lantern is the licensed camp lantern, but at the hand-over beat it's half under the subtitle row. Lifting it any higher puts it across the bars.
- The skin reads as a flat lit hide under the flare, but it's still on the pale side once the light's on it -- darker base colours get washed back up by the flare.
- `--guise=*-street` now lands, but it frames whoever made way, and that's often a wastrel in a doorway, not the dockhand it stood beside first.
