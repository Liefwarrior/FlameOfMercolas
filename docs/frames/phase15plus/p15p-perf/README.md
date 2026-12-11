# Lane P -- the 60 fps pass

Same pictures, more frames. Everything here was taken by `scripts\perf-check.ps1 -Shots`
on the hidden desktop, RTX 5090 laptop, 1920x1080. The shot is the scripted
line's own end frame; the perf hold runs after it.

The point of these isn't that they look new -- it's that they don't. The
street-16 and taproom shots come out byte for byte the same as the build
from before the culling, the lean draws and the shadow batches (same card),
and the fight's the same as before the flash and load fixes. The "before"
street shot was the Intel iGPU (the game wasn't asking for the NVIDIA card
yet), so it's a few hundred pixels of rounding off -- same street.

| file | what | command (`granadad.exe`, through `run-hidden.ps1`) |
|---|---|---|
| `street-16-before.png` | the Tarwalk at 16, crowd out, iGPU, 5.3 fps | `--smoke=0 --hold --time=16 --width=1920 --height=1080 --scale=1 --perf-seconds=15 --perf-log=street-16.log --screenshot=street-16.png` |
| `street-16-after.png` | the same, after: ~54 fps steady, 45 avg | same as above |
| `street-22-after.png` | the same street at night, lamps lit | `--smoke=0 --hold --time=22 --width=1920 --height=1080 --scale=1 --perf-seconds=15 --perf-log=street-22.log --screenshot=street-22.png` |
| `taproom-after.png` | the Gull at 20 -- still the slowest room | `--threshold=gull --time=20 --width=1920 --height=1080 --scale=1 --perf-seconds=15 --perf-log=taproom.log --screenshot=taproom.png` |
| `fight-after.png` | the door-keeper under the ward, fists up -- clears 60 now | `--world=outfall_dungeon --spawn=102,60,8 --yaw=270 --smoke=0 --hold --width=1920 --height=1080 --scale=1 --perf-seconds=15 --perf-log=fight.log --screenshot=fight.png` |

The whole set, numbers and all: `pwsh -NoProfile -File scripts\perf-check.ps1 -Shots`.

## Round two -- instanced, skinned on the card, rooms culled

Same deal: nothing's supposed to look different. The "before" is the NVIDIA
shot from the end of round one, the "now" is this branch, same command, same
card. The heatmap is the now-frame at a quarter brightness with the
difference painted red (x4) -- if you can't find the red, that's the point.

| scene | pixels that differ | over 8 levels | max | mean per channel |
|---|---|---|---|---|
| street-08 | 10005 of 2073600 | 20 | 48 | 0.0020 |
| street-16 | 14374 | 19 | 33 | 0.0026 |
| street-19 | 3633 | 19 | 32 | 0.0008 |
| street-22 | 16538 | 19 | 37 | 0.0030 |
| taproom | 4013 | 0 | 1 | 0.0007 |

The handful over 8 are one far pole up the street at night (round
(995,455)) -- float rounding in the instanced matrices. The rest is +-1.
The crowd comes out identical: GPU skin, same bind normals as before.

| file | what | command (`granadad.exe`, through `run-hidden.ps1`) |
|---|---|---|
| `lane-street-16-now.png`, `lane-street-16-heat.png` | the Tarwalk at 16 | `--smoke=0 --hold --time=16 --width=1920 --height=1080 --scale=1 --perf-seconds=3 --perf-log=street-16.log --screenshot=street-16.png` |
| `lane-street-22-before.png`, `-now`, `-heat` | the same at 22, lamps lit | `--smoke=0 --hold --time=22 --width=1920 --height=1080 --scale=1 --perf-seconds=3 --perf-log=street-22.log --screenshot=street-22.png` |
| `lane-taproom-before.png`, `-now`, `-heat` | the Gull at 20 | `--threshold=gull --time=20 --width=1920 --height=1080 --scale=1 --perf-seconds=3 --perf-log=taproom.log --screenshot=taproom.png` |
| `room-door-on.png` | in the Gull looking out the open door -- the street's still there. With the room cull on and off, all seven taproom views came out 0 pixels different | `--spawn=153,68,19 --yaw=0 --time=20 --smoke=0 --hold --width=1920 --height=1080 --scale=1 --screenshot=door.png` |

All of it in one go: `pwsh -NoProfile -File scripts\perf-check.ps1 -Shots`.

Numbers (middle of three 20 s runs), min / 1% low / avg: street-08 56.9 /
137.5 / 181, street-16 58.6 / 132 / 163, street-19 36.5 / 94 / 157,
street-22 26.8 / 103 / 173, taproom 103 / 139 / 205. The 1% low's way over 60
everywhere now. The min isn't, and it's the same frame every run: the
world's once-a-second tick right after load, when the whole ward routes at
once. That one's a sim job -- see LANE-NOTES.md.

## Round three -- the ward's tick off the frame

The world ticks once a second, and right after a load (or an hour turn) a
few hundred people all work out a new route on that one tick. That was the
30-40 ms frame. Now the next second's routes get worked out on a worker
thread while this second plays, and the tick just picks up the answers --
the same answers it'd have got itself, so the world comes out the same. Both
twins hold, with the worker on and off.

Same pictures again: against round one's NVIDIA frames, street-08 / 16 / 19
/ 22 differ in 2534 / 3196 / 3245 / 4239 pixels, 19-20 of them over 8 levels
(that far pole again), max 48, mean under 0.001 per channel; the taproom in
198 pixels, max 1. And the same command twice now gives the same picture to
the byte -- the instanced draws used to sort by where the heap put the
models, so a few depth ties flipped between runs.

| file | what | command (`granadad.exe`, through `run-hidden.ps1`) |
|---|---|---|
| `forecast-street-22-now.png`, `forecast-street-22-heat.png` | the Tarwalk at 22, and the diff against round one | `--smoke=0 --hold --time=22 --width=1920 --height=1080 --scale=1 --perf-seconds=3 --perf-log=street-22.log --screenshot=street-22.png` |

Three 20 s runs each, min fps: street-08 122 / 81 / 96, street-16 81 / 80 /
135, street-22 63 / 72 / 106, taproom 82 / 126 / 117. Street-19 71.9 / 56.8 /
39.9, then 103 / 112 / 42 on three more. Those misses are one frame each at a
different moment every run (frame 1762, 3513, 100), in `shadows` or in no
section at all -- the card or the machine, not us. The tick's gone from the
five worst everywhere.

## Round four -- the card's own clock

No new pictures, because nothing on screen changed: the perf log now asks
the card for its own timestamps, and street-16 / 22 and the taproom come
out byte-identical to round three's (0 pixels differ). Five more runs each
of street-19 and -22, and the two misses (26 and 28 ms, one frame each)
show the card did ~2.5 ms of work on that frame and sat idle ~24 ms before
it. The drawing isn't what's slow there. Numbers in PLAY.md 7b.
