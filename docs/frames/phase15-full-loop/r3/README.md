# r3 -- staging the Outfall

`before/` is the build the director scored 4/10. `after/` is this lane. Same drives, same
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

The flare moment runs 70-82 fps avg at 1920x1080 on this box (`--bench-frames=600` on the escape
drive) -- see the lane report for the full min/avg table.
