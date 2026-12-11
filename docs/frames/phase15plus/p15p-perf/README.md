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
