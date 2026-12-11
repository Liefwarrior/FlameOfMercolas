# Dress -- set dressing pass (V6, V8, V13, V14, V15, V17)

Round 4's director said the places look like placeholder boxes. This pass puts
the hand back in them. Every pair is `<name>-before.jpg` (the critic's own frame,
off 79a7a26c) and `<name>-after.jpg` (this branch), same flags, 1080p. JPEG so
the folder doesn't weigh 100 MB -- the PNGs come straight back from the commands
below.

Every after frame was shot hidden (never on the desktop):

```
$env:GRANADAD_CONTENT_DIR = '<worktree>\content'
pwsh -NoProfile -File scripts\run-hidden.ps1 -Exe build-dress-win\bin\granadad.exe `
  -Arguments:'<flags> --scale=1 --screenshot=<name>.png' -Log <name>.log -TimeoutSec 180
```

| frame | flags | what to look at |
|---|---|---|
| dng-entry | `--smoke=0 --hold --dungeon=entry --width=1920 --height=1080` | V8 -- ashlar, flags, a plank ceiling |
| junction | `--smoke=0 --hold --dungeon=entry --spawn=49,58,9 --yaw=180 --width=1920 --height=1080` | V8 -- the runnel, kerbs, grit |
| junction-n | `--smoke=0 --hold --dungeon=entry --spawn=49,62,9 --yaw=0 --width=1920 --height=1080` | V8 |
| holdout | `--smoke=0 --hold --dungeon=entry --spawn=82,58,9 --yaw=90 --width=1920 --height=1080` | V8 -- no dotted grid on level 2 |
| holdout-w | `--smoke=0 --hold --dungeon=entry --spawn=107,64,9 --yaw=270 --width=1920 --height=1080` | V8 |
| underhold | `--smoke=0 --hold --dungeon=entry --spawn=69,51,9 --yaw=0 --width=1920 --height=1080` | V8 -- joists, not upside-down cobbles |
| oldstone | `--smoke=0 --hold --dungeon=entry --spawn=93,59,8 --yaw=90 --width=1920 --height=1080` | V8 -- level 1 with a ceiling and clutter |
| boathouse | `--smoke=0 --hold --dungeon=entry --spawn=46,46,8 --yaw=0 --width=1920 --height=1080` | V6 -- Merle's boathouse has a roof, a hatch and its ropes |
| parlour | `--smoke=0 --hold --dungeon=parlour --width=1920 --height=1080` | V8 |
| parlour-wide | `--smoke=0 --hold --dungeon=entry --spawn=68,59,8 --yaw=270 --width=1920 --height=1080` | V8 |
| hanging-hall | `--smoke=0 --hold --dungeon=entry --spawn=88,59,8 --yaw=270 --width=1920 --height=1080` | V8 |
| tiderun | `--smoke=0 --hold --dungeon=entry --spawn=46,60,8 --yaw=0 --width=1920 --height=1080` | V8 -- water in the run |
| grate | `--smoke=0 --hold --time=20 --trail=outfall --dungeon=grate --width=1920 --height=1080` | V14 -- dark joints, bars lying on the setts, no floating cleats |
| grate-quay | `--smoke=0 --hold --time=20 --spawn=203,62,19 --yaw=0 --width=1920 --height=1080` | V14 |
| grate-down | `--smoke=0 --hold --time=20 --spawn=203,61,19 --yaw=0 --pitch=-35 --width=1920 --height=1080` | V14 |
| taproom | `--threshold=gull --time=20 --width=1920 --height=1080` | V13 -- wainscot, keg rack, barrel and mugs, slate, a high shelf, bottles that differ; Sella's not a white ghost now |
| taproom-door | `--spawn=153,68,19 --yaw=180 --time=20 --smoke=0 --hold --width=1920 --height=1080` | V13 |
| piers | `--threshold=piers --time=9 --width=1920 --height=1080` | V15 -- the boats sit off the deck |
| piers-yaw | `--threshold=piers --time=9 --yaw=90 --width=1920 --height=1080` | V15 |
| piers-dusk | `--threshold=piers --time=19 --smoke=0 --hold --width=1920 --height=1080` | V15 -- boats only, the sky's untouched (see below) |
| piers-epi | `--spawn=119,53,19 --yaw=0 --time=20 --smoke=0 --hold --width=1920 --height=1080` | V6 -- Merle's shed on the docks, boards and joists, no sky |
| piers-epi-08 | `--spawn=119,53,19 --yaw=0 --time=8 --smoke=0 --hold --width=1920 --height=1080` | V6 at 08:00 |
| st-16-crowd | `--smoke=0 --hold --time=16 --width=1920 --height=1080` | V17 -- the loiterers turn to each other, not to the wall |

## What's still open

- The dusk. A warmer, earlier evening is a two-line change in `skyAt`, but the
  19:00 frame is pinned by the `lit-dusk` golden in `test_light_model`, and
  I'm not re-blessing goldens in a dressing lane. Needs a call.
- The water by Merle's shed sits 0.9 m under the deck. That's `waterSurface`
  doing what it says (harbour water at band 7), not a seam.
- The quay cobbles are still big. Four times the instances to halve them --
  not worth the frame budget for now.
- V17 is render only: the sim still files them one to a cell. They read as
  knots now, but the line's in the sim and the population hash says leave it.
- The Gull's bar is a full-height block, so Gerta behind it is never in shot.
