# Audit 1 -- the perf gate that measures what you actually do

The round-4 auditor's point (A2): every perf scene was a still camera on an
empty screen, one run each, and "the fight" never proved anyone swung. So
`scripts\perf-check.ps1` now runs:

- **journal-19** -- the Tab notes up over the dusk street, the whole hold.
- **barter** -- Brann's barter page mid-haggle (`--shop=slide`). The taproom
  has no counter -- the Gull sells across the bar in talk, not on this page --
  so the page is measured where it lives.
- **walk-19** -- the dusk street, walking the whole hold, a quarter turn every
  four seconds, so the camera's never still.
- **fight** -- the door-keeper under the ward, and now you fight him: guard
  on his tell, swing when he's open. The log counts the blows both ways.

Every scene runs three times and the table is the WORST of the three -- the
lowest min, the lowest 1% low, the lowest avg. A scene that's supposed to do
something writes it into its log (`# blows_landed`, `# page_up`,
`# tiles_moved`, ...) and fails if it didn't, every run. A scripted line that
fell short fails too: it measured the wrong place.

## The table

RTX 5090 laptop, 1920x1080, 15 s timed per run, hidden desktop, worst of 3. These are audit1's tree, before perf2 and the merge; the round-5 auditor still had 5 of 11 scenes under 60 at e460f086, and the re-measure on the merged tree is `PERF-TABLE-PENDING` in PLAY.md 7b:

| scene | min | 1% low | avg | verdict | what it did (every run) |
|---|---|---|---|---|---|
| street-08 | 69.1 | 75.5 | 147.8 | ok | |
| street-16 | 57.3 | 67.0 | 142.8 | UNDER | |
| street-19 | 63.9 | 76.5 | 170.2 | ok | |
| street-22 | 86.7 | 90.5 | 103.2 | ok | |
| taproom | 56.2 | 62.8 | 114.8 | UNDER | |
| piers | 85.9 | 99.6 | 151.8 | ok | |
| dungeon | 143.6 | 162.9 | 290.5 | ok | |
| fight | 117.3 | 162.2 | 271.3 | ok | 6 swings, 5 blows landed, 2 taken |
| journal-19 | 144.0 | 220.2 | 379.1 | ok | notes up the whole hold |
| barter | 35.5 | 59.5 | 98.6 | UNDER | |
| walk-19 | 51.1 | 68.0 | 116.5 | UNDER | 22 tiles, 49140 BAM turned |

So the gate fails, and it's right to. What the slowest frames say:

- **barter** -- the worst frame is the tenth: a 12.6 ms sim tick right as the
  page opens, then the page's HUD draw at 4-5 ms a frame after that. The 1% low
  sits right on 60. This is the one to fix first.
- **walk-19** -- 9 ms in `rig` once (a body coming into view for the first
  time), and the shadow pass jumping to 6-7 ms when the camera swings onto a
  new stretch of street.
- **street-16 / taproom** -- one or two frames per run at 16-18 ms, shadows
  and people; the 1% low clears 60. Same story as the lane P notes: a
  one-off frame, not the scene.
- The journal is cheap because the notes page covers the world and the
  client skips the 3D under it.

## Shots

The shot is the scripted line's own end frame, taken BEFORE the hold -- so
the journal and the walk shots would just be the street, and aren't here.

| file | what | command (`granadad.exe`, through `run-hidden.ps1`) |
|---|---|---|
| `perf-barter.png` | Brann's page mid-haggle, 40% against his 43% reach | `--shop=slide --width=1920 --height=1080 --scale=1 --perf-seconds=15 --perf-log=barter.1.log --screenshot=barter.png` |
| `perf-fight.png` | the door-keeper at the stair's foot, before the fight | `--world=outfall_dungeon --spawn=102,60,8 --yaw=270 --smoke=0 --hold --perf-drive=fight --width=1920 --height=1080 --scale=1 --perf-seconds=15 --perf-log=fight.1.log --screenshot=fight.png` |

The other two new scenes:

    --smoke=0 --hold --time=19 --perf-page=journal --width=1920 --height=1080 --scale=1 --perf-seconds=15 --perf-log=journal-19.1.log
    --smoke=0 --hold --time=19 --perf-drive=walk --width=1920 --height=1080 --scale=1 --perf-seconds=15 --perf-log=walk-19.1.log

The whole thing: `pwsh -NoProfile -File scripts\perf-check.ps1 -Shots` (add
`-Runs 1` for a quick pass).
