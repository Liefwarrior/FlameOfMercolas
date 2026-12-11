# stage2 -- before and after

Round 5's director and player critics, the world / staging / lighting half.
Every pair here is the same command line on two builds: `*-before.png` is
547e6d1f (the branch point), `*-after.png` is this branch's head. All shot on
a hidden desktop with `shoot.ps1` (it adds `--scale=1 --save-dir=...
--screenshot=...` and runs `run-hidden.ps1`):

```
pwsh -NoProfile -File docs\frames\phase15plus\stage2\shoot.ps1 -Exe <granadad.exe> -List docs\frames\phase15plus\stage2\shots.txt -Out <dir> -Suffix after
```

| shot | what to look at | command (after the name in shots.txt) |
| --- | --- | --- |
| st-19-e, st-22-e, st-08-e | 1. no TARWALK plate hanging in mid-air over the street; door names sit on the wall over the door | `--smoke=0 --hold --time=19 --yaw=90 --width=1920 --height=1080` (08, 22 the same) |
| grate | 1. no THE LONG PIERS plate over the water | `--smoke=0 --hold --time=20 --trail=outfall --dungeon=grate` |
| st-talk, street-hand-720 | 2. the eye eases onto whoever's talking, head and shoulders up the middle, and they face you | `--smoke=0 --hold --time=8 --talk`, `--street=hand --width=1280 --height=720` |
| taproom, st-22-e | 3. white plaster and cloth hold detail; the Gull's front at night isn't flooded | `--threshold=gull --time=20` |
| gull-wall | 3 + 7. nose to the Gull's plaster (the player critic's c11): the eye backs off and the wall isn't flat | `--smoke=0 --hold --time=8 --spawn=151,72,19 --yaw=0 --width=1280 --height=720` |
| gabri-bars, gabri-hand | 4. Gabri isn't burnt out, and the reticle names him, not the bars, when you look at him | `--smoke=0 --hold --dungeon=entry-gabri`, `--dungeon=entry-hand` |
| escape-skin, escape-knife | 4. the skin reads as an emptied hide; no black shards on the Parlour's south wall | `--smoke=0 --hold --dungeon=escape-skin`, `--dungeon=escape-knife` |
| spawn | 5. the first frame (unchanged -- it already looks down the Tarwalk at the crowd and the Gull's lantern; the critic's walls were the forced `--yaw=0` / `--yaw=180` compass shots) | `--smoke=0 --hold --time=8 --width=1920 --height=1080` |
| piers, saltgate-720 | 6. work left lying about: creels, coils, nets, a spilt cask, a tally board, gull marks; crates in three woods | `--threshold=piers --time=9`, `--threshold=saltgate --time=9 --width=1280 --height=720` |
| aim-npc | 6. the loiterers by the Gull | `--spawn=153,64,19 --yaw=240 --time=8` |

The three lit goldens (`native/tests/golden/lit-*.png`) were reblessed for item 3: `golden-lit-before-after.png` is old on the left, new on the right, morning / dusk / night. Blessed under WSL GCC on llvmpipe with `GRANADAD_BLESS_GOLDEN=1 ./granadad-tests --source-file=*test_light_model.cpp`.

## round 2

Shot from the merged wave-4 build (`*-before.png`, 6a53a2f2) and this branch (`*-after.png`), the `r2-` frames, list in `shots2.txt`:

```
pwsh -NoProfile -File docs\frames\phase15plus\stage2\shoot.ps1 -Exe <granadad.exe> -List docs\frames\phase15plus\stage2\shots2.txt -Out <dir> -Suffix after
```

| shot | what to look at | command |
| --- | --- | --- |
| r2-taproom-720 | 1. the Gull's plaster is a warm mid tone, darker at the ceiling and the wainscot (back wall p95 luma 187 -> 172, clean patch 157 -> 143) | `--smoke=0 --hold --threshold=gull --time=20 --width=1280 --height=720` |
| r2-st-19-720 | 2. no GILDED GULL plate pinned to the screen edge; a name near the edge is dropped | `--smoke=0 --hold --time=19 --width=1280 --height=720` |
| r2-gull-door, r2-gull-street-door | 3. an open door hangs swung back against the room wall, not shut in the frame | `--smoke=0 --hold --time=12 --spawn=153,62,19 --yaw=180 --width=1280 --height=720`, and the st-19 line |
| r2-piers, r2-pier-east | 4. a kerb and a dark skirt where the deck meets the water, soft shadows on the boat, the shed has a door, a hatch, posts and a stain band | `--threshold=piers --time=9 --width=1920 --height=1080`, `--smoke=0 --hold --time=9 --spawn=156,55,19 --yaw=100 --width=1280 --height=720` |
| r2-gabri-bars | 5. Gabri's robe sits under the lantern glass (robe p95 198 -> 178) | `--smoke=0 --hold --dungeon=entry-gabri --width=1920 --height=1080` |
| r2-st-22-720 | 6/V14. the setts bed in grit, no black holes between them | `--smoke=0 --hold --time=22 --width=1280 --height=720` |
| r2-tiderun | 6/V8. the Tide-run has water down its middle | `--smoke=0 --hold --dungeon=entry --spawn=46,60,8 --yaw=0 --width=1920 --height=1080` |
| r2-mission-door | 6/V5. the man in the hat and Father Maell are two faces | `--flame --quickbar --radial=3 --width=1280 --height=720` |