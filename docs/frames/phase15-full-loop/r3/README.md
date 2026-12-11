Two R3 lanes share these folders: the bodies lane (hands, cast, sleeves, the street) and the
staging lane (the Outfall). Their frames sit side by side in `before/` and `after/`; each
half below names its own.

# R3 bodies -- hands, cast, guise sleeves, the street

Round 3 of the director pass flagged four things on bodies: the bare-handed ember viewmodel was a
brown paddle across the dungeon, the dungeon cast were all the same peasant, the guise never showed
on your own arms, and the street was a column of identical townswomen crouched like they were about
to throw a punch. This folder is before and after for each.

- **before/** -- the director's round-3 frames (`5baa1a0d`), plus `sheet-clips.png`, `dng-escape-knife.png`, `std-talk.png` and
  `std-street-08-swing.png` shot off the same commit.
- **after/** -- `lane/p15-r3-bodies` at `90395862` (merged to main in `bb66cce5`).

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

---

# r3 -- staging the Outfall

`before/` is the build the director scored 4/10. `after/` is this lane, `lane/p15-r3-stage` at
`eaffb3f1` (merged to main in `1b26f30c`). Same drives, same
names, 1280x720. Every frame comes from a real scripted drive, nothing posed by hand -- the
command line for each is at the bottom of its `.log`.

Run them with `GRANADAD_CONTENT_DIR` pointed at this tree's `content`, through
`scripts/run-hidden.ps1` so nothing lands on screen:

    granadad.exe <flags> --width=1280 --height=720 --scale=1 --screenshot=<name>.png

| frame | flags | what to look at |
|---|---|---|
| escape | `--smoke=0 --hold --dungeon=escape` | the ember goes off -- the Parlour lit white-gold, him walking off dark with the burn on his face, the skin on the boards at your feet |
| escape-skin | `--smoke=0 --hold --dungeon=escape-skin` | Tam Sedge's skin, split down the back, face hole, empty sleeves flung out -- a real lit thing now, not dither |
| escape-knife | `--smoke=0 --hold --dungeon=escape-knife` | the skin and his sleeve-knife glinting beside it, the table and its lamp |
| entry | `--smoke=0 --hold --dungeon=entry` | where you land -- first line in the band |
| entry-gabri | `--smoke=0 --hold --dungeon=entry-gabri` | Gabri behind the sawn bars, lantern held out through the gap, not in your hand yet |
| entry-hand | `--smoke=0 --hold --dungeon=entry-hand` | his line in the band, lantern in your hand now |
| parlour | `--smoke=0 --hold --dungeon=parlour` | the Thin Fellow's duel opening -- 2.5 tiles, eye level, lamp-lit, band under his chin |
| merle | `--smoke=0 --hold --dungeon=merle` | same for Merle |
| holdout | `--smoke=0 --hold --dungeon=entry --spawn=82,58,9 --yaw=90` | the Holdout from the arm -- barricade, the crew's lantern |
| underhold | `--smoke=0 --hold --dungeon=entry --spawn=69,51,9 --yaw=0` | Under the Hold -- daylight down the breach, the rope, the crate-beds |
| oldstone | `--smoke=0 --hold --dungeon=entry --spawn=93,59,8 --yaw=90` | the Old Stone -- the glowstone's red in the cracked pillar |
| grate | `--smoke=0 --hold --time=20 --trail=outfall --dungeon=grate` | the quay at the sawn grate, trail walked for real -- THE SAWN GRATE / E - GO DOWN on the grate |
| grate-quay | `--smoke=0 --hold --time=20 --spawn=203,62,19 --yaw=0` | the quay paved properly -- no more brown squares |
| grate-quay-down | `--smoke=0 --hold --time=20 --spawn=203,61,19 --yaw=0 --pitch=-35` | looking down on the grate -- frame, bars, the two sawn ones, lit from below, no bare E - LOOK |
| junction | `--smoke=0 --hold --dungeon=entry --spawn=49,58,9 --yaw=180` | the Junction, where the player critic quit -- before it's black past the lamp, now you can read the bars, the brick and the floor |
| junction-n | `--smoke=0 --hold --dungeon=entry --spawn=49,62,9 --yaw=0` | the same room looking back north |
| arrival | `--smoke=0 --hold --dungeon=entry --spawn=47,45,9 --yaw=135` | the grate arm just after you come to |
| holdout-west | `--smoke=0 --hold --dungeon=entry --spawn=107,64,9 --yaw=270` | the Holdout from its far end -- walls and vault read the whole length |
| holdout-east | `--smoke=0 --hold --dungeon=entry --spawn=107,64,9 --yaw=90` | the Holdout's east wall at arm's length -- black (or stars, on the critic's night) before, brick now |
| hold-down2 | `--smoke=0 --hold --dungeon=entry --spawn=92,60,9 --yaw=90 --pitch=-30` | the Holdout floor and its far wall |
| boathouse / boathouse-s | `--smoke=0 --hold --dungeon=entry --spawn=46,46,8 --yaw=0` (and `--yaw=180`) | the Tide-Run by Merle's lift floor, both ways |

Down there it doesn't follow the surface clock anymore: no sun, moon or stars, a low warm fill off
the brick, the lamps and glowstone doing the real work, and the light you carry -- Gabri's
lantern leaking warm while you hold it, a dimmer fill once it's spent. The `before/` shots of
these were taken with the pre-lane build at the same spots.

The flare moment runs 70-82 fps avg at 1920x1080 on this box (`--bench-frames=600` on the escape
drive) -- see the lane report for the full min/avg table.
