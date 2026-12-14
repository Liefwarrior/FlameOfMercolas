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
once. That one's a sim job (the once-a-second tick, taken off the frame in round three below).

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

## Round five -- whose frame is it?

No new pictures again. Old build (c2a34033) against this one, same command,
`-Shots`, and street-16 / 19 / 22, the taproom, the barter page and the walk
all come out 0 pixels different (and the old build against itself, also 0).
The walk's shot is its first frame, before it sets off; the shadow change
only changes which draw call a piece goes through, not where it lands.

What's new is a `cpu` column in the perf log: how long the game's own thread
actually ran that frame. Wall high and cpu low = the machine took the core
off us (another build, another copy of the game). Both high = our cost.
Card busy and nothing else = the card.

The audit table's bad numbers were taken with five other lanes building.
They're still building as I write this, so there's no truly quiet run here.
These are the quietest I got (WSL load 2-6, Windows CPU 30-60%, though
other lanes' games kept popping up), min / 1% low / avg, worst of 3:

| scene | before | after | what the worst frames are |
|---|---|---|---|
| barter | 50.7 / 66.4 / 112 | 44.2 / 59 / 113 | runs 1 and 3: 90 / 65 before, 85 / 87 after. The bad run on each side is a 9 ms first tick, or a run that happened while another lane's twin gate held Windows at 100% |
| street-16 | 56.5 / 65.7 / 127 | 55.9 / 63.6 / 120 | ours: cpu 14-16 of 16-18 ms, shadows + pieces + people about 3 ms each, a few frames in a row |
| walk-19 | 52.7 / 67.8 / 118 (load 15) | 86.4 / 100.5 / 149 (load 3, one run) | before: the first ~300 frames, shadows 5-10 ms |

What got fixed:

- **The walk.** Statics get culled by the camera, so every step or turn
  changes what's in a shadow cell. The old cells rebuilt 4 a frame and the
  rest drew every piece one at a time: 400-1800 single draws a frame for
  the first five seconds of any walk. Now a cell draws anything it still
  holds from its batch and only the genuinely new pieces go one at a time,
  so it's about 0-20 single draws per 30 frames. A standing street still
  does 54 draws a frame.
- **The barter page's first tick.** The scripted setup ran ticks back to
  back, so the tick turned up while the forecast worker was halfway through
  it, and the game routed the whole ward again itself (8.5 ms). Now it waits
  for the half-done answer. The first tick after a load is still 4 ms on a
  quiet machine and 9 when it's busy, all of it the worker's cold start.
  Twins hold with the worker on and off.

Vsync: on when you play (capped at the panel's refresh), off in the perf
check so it measures what a frame costs. I didn't add a limiter: it can't
raise a min, only hide what's under it.

Still open: the barter page's HUD is 2.3-3 ms a frame and 4-5 at worst, all
software-drawn panel at 1080p. Street-16 at dusk is three ~3 ms CPU systems
stacked. Neither one's a spike, so the next win there is cutting real work.
