# R3-BODIES lane notes

Open canon questions -- nothing here was invented into the game.

1. **Merle's "burn and all".** DUNGEON-DRAFT section 8 rules "Merle is crew, burn and all". I read
   that as how deep he's in, not a mark on him, so Merle has no burn scar on his body. If it's
   meant to be a real burn (hands? face?), say where and I'll put it on him.
2. **What Brann looks like.** notables.json gives his trade (chandler, two sets of books) and
   nothing about his body. He's drawn broad, in a moss-green coat over linen, no apron and no cap,
   so he never reads as Merle (heavy, apron, wool cap) or the Thin Fellow (slight, long grey
   coat). Overrule any of it.
3. **The smuggler's clothes.** The pinned look says shirt sleeves, a knit cap, sea-grey. No licensed
   rig has a sailor's shirt without the dockhand's bear hood, so he's the prisoner's sacking dyed
   sea-grey under the cap. A sailor's smock rig would be better if the asset lane exports one.

Not mine, seen on the way:

- The Outfall entry has a stack of brown planks on a ledge right of centre. With the old licensed
  arms gone it sits just above the right fist and still reads a bit like a hand from the entry
  spawn. That's staging (r3-stage), not the viewmodel.
- The street's queue along the Gull wall is still single file -- that's the sim's placement
  (crowd-flow), and moving bodies render-side would move them through walls. They're dressed one
  by one now and stand up straight, so it reads as people waiting, not a clone column.
- `--guise=dockhand-street` and `--guise=shopkeeper-street` never land (nobody makes way for a
  dockhand or a shopkeeper, so there's no bark to wait for). `--guise=dockhand --hands-up` is the
  frame for those sleeves.
