# Lane S -- sound

Sound doesn't photograph, so there's one frame here: the new credits card for the Little Robot
pack (CC-BY 3.0 wants the credit where the credits are). Card 4 of 5, two lines, same face as
the rest.

- `credits-little-robot-1080.png` -- 1920x1080:
  `granadad.exe --credits=3 --width=960 --height=540 --scale=2 --screenshot=credits-little-robot-1080.png`
- `credits-little-robot-720.png` -- 1280x720:
  `granadad.exe --credits=3 --width=640 --height=360 --scale=2 --screenshot=credits-little-robot-720.png`

Both run with `GRANADAD_CONTENT_DIR` pointed at this worktree's `content`, on the hidden desktop.

The sounds themselves -- every event, the file it plays, gain and pitch -- are in `content/raws/audio/sound_map.json`
(it hot-reloads: edit, save, and the running game re-reads it within a second), for listening. The quick check without ears:
`granadad.exe --audio-selftest` prints `sound map loaded, N files (M not on disk), UiTick from lr`.
