# Maps and passage -- lane M frames

Every frame is the real game exe (`granadad.exe`, Windows cross-build), driven by its own flags, run hidden with
`GRANADAD_CONTENT_DIR` pointing at this worktree's `content`. Swap the `--screenshot=` path for your own.

## local-street-fog.png

The local map after a short walk down the Tarwalk to Merle's stair. Only what you actually looked at is lifted out
of the fog -- 16 tiles, and walls stop the look. Door marks with their names, the green diamonds are passage stages
(Merle's boats, the King's Bond carts), the dashed line is the bearing you're following (Mission of the Flame), never
a marker on the place itself.

```
granadad.exe --smoke=0 --hold --time=19 --map-walk=140,63,19;128,62,19;118,60,19 --map-view=local --width=1920 --height=1080 --scale=1 --screenshot=local-street-fog.png
```

## local-street-fog-720.png

Same, at 1280x720, to check the page still holds together small.

```
granadad.exe --smoke=0 --hold --time=19 --map-walk=140,63,19;128,62,19;118,60,19 --map-view=local --width=1280 --height=720 --scale=1 --screenshot=local-street-fog-720.png
```

## local-taproom.png

Walked in off the Tarwalk into the Gilded Gull, zoomed all the way in. Floor, tables, the bar, and the bit of street
you saw on the way in.

```
granadad.exe --smoke=0 --hold --time=20 --map-walk=153,64,19;153,72,19 --map-view=local --map-local-zoom=4 --width=1920 --height=1080 --scale=1 --screenshot=local-taproom.png
```

## local-dungeon-level-one.png

Down the grate into the Outfall and through the junction and the cut to under the hold. One plan per level, the
rooms carry the dungeon's own names, the grate is marked, and the bearing runs east to the Holdout. No ward map down
here -- the pane says so.

```
granadad.exe --dungeon=entry --map-walk=48,57,9;68,58,9;69,45,9 --map-view=local --width=1920 --height=1080 --scale=1 --screenshot=local-dungeon-level-one.png
```

## ward-map.png

The ward map now only shows what you know. Places you've stood in are filled, places you've only heard of are
hollow with their name in dim ink, places you've never heard of aren't there. No quest markers.

```
granadad.exe --smoke=0 --hold --time=19 --map-walk=140,63,19;128,62,19;118,58,19 --map-overlay --width=1920 --height=1080 --scale=1 --screenshot=ward-map.png
```

## passage-confirm.png

Standing at Merle's stair with the Long Quay picked. The waterman's quote: fare, hours, when you're put ashore and
what's left in your purse. ENTER pays, ESC walks away.

```
granadad.exe --smoke=0 --hold --time=19 --map-walk=140,63,19;128,62,19;118,58,19 "--passage=The Long Quay" --width=1920 --height=1080 --scale=1 --screenshot=passage-confirm.png
```

## passage-arrival.png

Paid. An hour gone, 4 C gone, and you're stood on the Long Quay with the waterman's line on the bottom band.

```
granadad.exe --smoke=0 --hold --time=19 --map-walk=140,63,19;128,62,19;118,58,19 "--passage=The Long Quay" --passage-go --width=1920 --height=1080 --scale=1 --screenshot=passage-arrival.png
```

## Frame rate

Add `--bench-frames=2500 --bench-redraw` to any of the map commands above and it'll redraw the page every frame for
about 12 s and print min / avg / 99th percentile fps. On the Intel iGPU at 1920x1080, with the box pegged by other
builds, the map screens average 192-213 fps and 99% of frames land at 63-90 fps or better. The few slow frames are
the machine being busy. The per-screen numbers were in a notes file that has since been folded away, so they're not kept.
