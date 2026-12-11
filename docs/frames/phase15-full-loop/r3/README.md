# R3 bodies -- hands, cast, guise sleeves, the street

Round 3 of the director pass flagged four things on bodies: the bare-handed ember viewmodel was a
brown paddle across the dungeon, the dungeon cast were all the same peasant, the guise never showed
on your own arms, and the street was a column of identical townswomen crouched like they were about
to throw a punch. This folder is before and after for each.

- **before/** -- the director's round-3 frames (`5baa1a0d`), plus `sheet-clips.png`, `dng-escape-knife.png`, `std-talk.png` and
  `std-street-08-swing.png` shot off the same commit.
- **after/** -- `lane/p15-r3-bodies`.

Every shot is 1280x720 on the hidden desktop, `GRANADAD_CONTENT_DIR` at the tree's own `content`,
licensed art in. Each line below is the flags; the shots add
`--width=1280 --height=720 --scale=1 --screenshot=<name>.png`.

## The hands

The licensed fists rig is gone -- it drew that flat brown hand over the upper right in every
dungeon shot. Every hand state is the placeholder arms now, same as the cutlass: skinned, lit,
the sleeve in your coat or your guise. The ember rides low in the left hand, held out with the
forearm level from the left edge so the cage hangs clear under the fist. The right fist sits in
the lower-right quarter. Nothing crosses the middle third. The raised guard also sits a hand's
breadth higher than before, so you see forearm and sleeve, not just knuckles over the band.

- `dng-entry.png` -- `--dungeon=entry` (before and after). Lantern low left, fist lower right.
  The brown plank stack right of centre is the room's, not a hand.
- `dng-entry-up.png` -- `--dungeon=entry --hands-up`. Guard up with the ember.
- `dng-entry-cutlass.png` -- `--dungeon=entry --hands=cutlass`.
- `dng-entry-cutlass-up.png` -- `--dungeon=entry --hands=cutlass --hands-up`.
- `std-street-08-up.png` -- `--smoke=0 --hold --time=8 --hands-up`. Both fists, both sleeves.
- `std-street-08-swing.png` -- `--smoke=0 --hold --time=8 --charge=20 --settle-steps=0` (before
  and after). The wind-up on the placeholder arms instead of the licensed plane.

- `dng-escape-knife.png` -- `--dungeon=escape-knife` (before and after). After the ember's spent in
  the Thin Fellow's face. Before, the hands were just gone -- nothing carried, so the lowered fists
  sat under the frame. Now the lantern stays in the left hand, shuttered and dark (a shade under the
  hand holding it), and the right fist rides beside it. Hold anything else in the off hand and that
  takes the lantern's place.

`--hands-up` is new and verification only: it raises the guard before the shutter, no fight needed.

## The cast

Nobody under the ward is the Serf peasant in the Serf's red tunic any more. Each of the story's
men has his own rig and his own dress over it:

- **Brann** -- the peasant, broad, moss-green coat over linen, no apron, no cap.
- **The Cut's smuggler** -- the prisoner's sacking dyed sea-grey, wiry, a knit cap.
- **The Thin Fellow** -- slight, pale, a clerk's long grey coat to the shin.
- **Merle** -- heavy, an indigo tunic under a leather apron, a brimless wool cap.

The dress is new: palette dyes in the scene shader (the rigs' swatches swapped per body, no
texture copies), girth across the shoulders and belly, and garment layers -- the long coat, the
apron, the cap -- built in the rigs' bind pose and skinned to their bones.

- `cast.png` -- `--smoke=0 --hold --time=8 --sheet=cast`. Brann, smuggler, Thin Fellow, Merle, left
  to right, four tiles off.
- `cast-far.png` -- `--smoke=0 --hold --time=8 --sheet=cast-far`. The same four at ten tiles. The
  Thin Fellow is the long grey coat, Merle the apron and bulk, at a glance.
- `dng-parlour.png`, `dng-merle.png` -- `--dungeon=parlour`, `--dungeon=merle` (before and after).
  The Thin Fellow and Merle in their own clothes, at arm's length (see below).

## Nobody inside your head

Stand close to somebody -- a talk at the elbow, a boss in the clinch -- and the near plane used to
slice their head open. Now any standing body is drawn no closer than 0.85 tiles across the floor,
1.4 if it's in a fight clip (the guard and the head lean a good half tile past the feet). Drawn
only: the sim's people stay exactly where they are, and the twins don't move. The dead and the
downed stay where they fell.

- `dng-parlour.png` -- the Thin Fellow at arm's length, face and dagger hand, instead of a scalp.
- `dng-merle.png` -- Merle's face under the cap instead of the inside of his hair.
- `std-talk.png` -- `--smoke=0 --hold --time=8 --talk`. A talk on the street, for the crowd and
  the speaker standing up.

`--sheet=cast` and `--sheet=cast-far` are verification only.

## The guise on your arms

- `guise-priest-block.png` -- `--guise=priest-street --block` (before and after). The priest's
  white on both sleeves, guard up, and Pell in the middle of the frame making way.
- `guise-watchman.png` -- `--guise=watchman-street` (before and after). The reticle is on the one who
  made way (Quenna, at her stall), not a crate, and not a watchman stood in front of her. The
  drive skips any spot with somebody else in the line.
- `guise-watchman-up.png` -- `--guise=watchman-street --hands-up`. Watch blue on the guard.
- `guise-dockhand-up.png` -- `--guise=dockhand --hands-up`. Dock canvas.
- `guise-shopkeeper-up.png` -- `--guise=shopkeeper --hands-up`. Ledger green.

Nobody makes way for a dockhand or a shopkeeper, so those two have no `-street` bark to wait for.

## The street

- `std-street-08.png` -- `--smoke=0 --hold --time=8` (before and after). Every body in the crowd
  wears its own dress, drawn off its id -- coat, what's under it, hair, skin, build -- render side
  only, so the twins don't move. The Watch keeps its uniform. And everybody stands: the export's
  idle clip is a fighter's crouch, so the rigs get a standing idle built off their own bind pose --
  arms down, elbows soft, a slow breath.
- `sheet-clips.png` -- `--smoke=0 --hold --time=8 --sheet=clips` (before and after). The clip
  sheet: the idle and the talk stand up now. The fight clips are the export's own.

The queue along the Gull wall is still single file. That's where the sim puts them; it's just
people waiting now, not one woman stamped five times.
