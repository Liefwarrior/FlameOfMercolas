# climax lane -- before / after

`before\` is the round-4 exe (79a7a26c), `after\` is lane/p15p-climax. Same flags, same content, 1920x1080, shot hidden through `run-hidden.ps1`.

Every frame is:

```
granadad.exe <flags> --width=1920 --height=1080 --scale=1 --screenshot=<dir>\<name>.png
```

with `GRANADAD_CONTENT_DIR` pointed at this worktree's `content`.

| frame | flags | defect |
|---|---|---|
| cr-homeland | `--creation=homeland` | V11 |
| cr-omen | `--creation=omen` | V11 |
| cr-calling | `--creation=calling` | V11 |
| cr-review | `--creation=review` | V11 |
| cr-custom | `--creation=custom` | V11 / P12 (the critic's `--creation=customize` isn't a flag) |
| cr-custom-mid | `--creation=custom-mid` | P12 -- LOOK moved, the bust follows |
| gabri-bars | `--smoke=0 --hold --dungeon=entry-gabri` | V10, P6 |
| gabri-hand | `--smoke=0 --hold --dungeon=entry-hand` | V10 |
| escape | `--smoke=0 --hold --dungeon=escape` | V4 |
| escape-skin | `--smoke=0 --hold --dungeon=escape-skin` | V4 |
| escape-knife | `--smoke=0 --hold --dungeon=escape-knife` | V4 |
| parlour | `--smoke=0 --hold --dungeon=parlour` | V5, P5 |
| merle | `--smoke=0 --hold --dungeon=merle` | V5 |
| boathouse | `--smoke=0 --hold --dungeon=entry --spawn=46,46,8 --yaw=0` | V7, P6 |
| fight | `--world=outfall_dungeon --spawn=102,60,8 --yaw=270 --smoke=0 --hold` | V7 |
| talk | `--shop=talk` | V5, V7 |
| cast-sheet | `--smoke=0 --hold --time=8 --sheet=cast` | V5 |
| piers-epi-08 | `--spawn=119,53,19 --yaw=0 --time=8 --smoke=0 --hold` | V5 |
| guise-watch | `--guise=watchman-street` | V18 |

`after\` only:

| frame | flags |
|---|---|
| cast-gull | `--smoke=0 --hold --time=8 --sheet=cast-gull` |
| cast-house | `--smoke=0 --hold --time=8 --sheet=cast-house` |
| cr-look-0 / 3 / 6 / 9 | `--creation=look-N` -- the NAME step, LOOK stepped N along (P12) |

Played frames (P5 / P6) come off a live run, not a flag: the player critic's `r3saves` save loaded into slot 1 and walked with his `drive.ps1` keys. `play-parlour` is `bak-parlour-door-full.granasav` (keys `s27`), `play-gratearm` and `play-rats` are `slot2.granasav` (keys `s21b`, `s23`). The before `play-gratearm` shot failed in the drive both times; the after one is there.

## Perf

`scripts\perf-check.ps1 -Seconds 10`, min / 1% low fps. This laptop's noisy (other lanes building), so the round-4 exe was re-run beside it:

| scene | round 4 | climax |
|---|---|---|
| street-19 | 39.2 / 50.3 (UNDER, already was) | 71.5 / 77.1 |
| taproom | 59.8 / 66.6 | 60.2 / 66.7 |
| dungeon | 174.2 / 209.5 | 149.8 / 177.9 |
| fight | 115.8 / 175.2 | 83.5 / 164.6 |
| flare (`--dungeon=escape`) | 136.9 / 154.1 | 107.9 / 140.7 |

