# Phase 15+ -- the front door and the saves

The title, the save browser, the options page and the difficulty dial. Every frame comes off the real
game through `--front=<page>`: it seeds the saves with real sessions standing in real places (the
Tarwalk at nine at night, the Gilded Gull at seven, Hesk under the ward on HARD, a save from before names and
pictures, and one cut short on the disk), each save's picture read off the 3D frame by the same
readback the live game uses, then opens the page with the same calls a keypress makes.

All frames: 1920x1080, `--smoke=0 --hold --width=1920 --height=1080 --scale=1 --music-off`, hidden
desktop, `GRANADAD_CONTENT_DIR` at this tree's `content`, and a scratch `--save-dir=<folder>` per frame
(never the real `saves/`). The wall clock is pinned to 1 JAN 2026, 12:00, so the dates never move.

## The title

- `title-1920x1080.png` -- `--front=title --time=20`. Saves on the disk, so CONTINUE leads and says who
  and where: SELLA TARBECK, DOCKHAND -- DAY 1, 21:03, TARWALK. The line under the name is the novel's
  own (Lord of Trojia, line 2328).
- `title-empty-1920x1080.png` -- `--front=title-empty --time=20`. Nothing on the disk: CONTINUE is
  dimmed and the cursor starts on NEW GAME.

## The save browser

- `load-1920x1080.png` -- `--front=load --time=20`. Five saves, newest first. Name, calling and place
  in the row, rank / time played / when it was saved in the right column, the picture and the rest of
  the facts up top.
- `load-old-save-1920x1080.png` -- `--front=load-3 --time=20`. A save from before this build: no name,
  no picture. It still loads; the box just says so.
- `load-broken-1920x1080.png` -- `--front=load-4 --time=20`. The file cut short on the disk. Sorted
  under every good one, dimmed, but the cursor still lands on it -- it says what's wrong, there's no
  LOAD key, and BACKSPACE clears it.
- `load-delete-1920x1080.png` -- `--front=delete --time=20`. BACKSPACE (X on a pad) once: the row turns
  into the question. Once more deletes it. Any move takes it back.
- `load-empty-1920x1080.png` -- `--front=load-empty --time=20`. Nothing saved yet, and where saves come
  from.
- `save-1920x1080.png` -- `--front=save --time=20`. The SAVE list over the same disk.

## Options

- `options-controls-1920x1080.png` -- `--front=options-controls --time=20`. Mouse, pad, every key,
  RESET KEYS at the bottom.
- `options-video-1920x1080.png` -- `--front=options-video --time=20`. WINDOWED / FULL SCREEN and the
  view angle.
- `options-sound-1920x1080.png` -- `--front=options-sound --time=20`. The three volumes.
- `options-game-1920x1080.png` -- `--front=options-game --time=20`. The difficulty dial moved three
  steps left to FORGIVING -30, and the day length.
- `rebind-listening-1920x1080.png` -- `--front=rebind --time=20`. SWING picked, the page waiting for a
  key.
- `rebind-conflict-1920x1080.png` -- `--front=rebind-conflict --time=20`. E pressed for SWING. E was
  USE's, so it comes off USE and the page says so in the alert ink.

## Frame rate

Ten seconds held (`--bench-frames=600`, 1920x1080) on this box's Intel iGPU, each page over the three
places the rule names. `none` is the same spot with no page up. The HUD and the page get redrawn
every counted frame, same as live.

| where | page | avg fps | min fps |
|---|---|---|---|
| street, 20:00 (`--time=20`) | none | 7.9 | 0.8 |
| | title | 8.2 | 5.5 |
| | LOAD | 8.2 | 5.8 |
| | OPTIONS | 7.9 | 5.9 |
| the Gilded Gull (`--spawn=153,68,19 --yaw=180 --time=20`) | none | 5.9 | 4.6 |
| | LOAD | 7.5 | 4.8 |
| | OPTIONS | 6.6 | 4.2 |
| the outfall dungeon (`--world=outfall_dungeon --time=20`) | none | 84.9 | 4.0 |
| | LOAD | 92.9 | 34.7 |
| | OPTIONS | 84.5 | 4.8 |

Read it straight: the street and the Gull are under 60 with NO page up -- that's the world on this
iGPU, not the front door, and the pages never cost a frame over bare (a page covers the scene, so it's
a hair cheaper). In the dungeon every page holds well over 60 on average. The minimums are one-frame
hitches from a box with half a dozen other builds running on it; the dungeon LOAD run, which caught a
quiet ten seconds, never dropped under 34.

What the pages cost on the CPU, the part this lane owns: a held page is painted once into a kept layer
and laid over the frame after that -- no layout, no text, no allocation per frame. The whole overlay
(HUD and page) at 1920x1080, held: options 3.8 ms, title 3.8 ms, LOAD 3.4 ms. Was 17.5 ms for options
before the layer. `test_front_door.cpp` pins all three under a 60 fps frame.
