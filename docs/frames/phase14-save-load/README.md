# Phase 14 -- save and load frames

Proof shots for Phase 14 (OBLIVION-PLAN 8.7, "Save and load"): the title screen, the redesigned pause
front page, the save and load slot lists, a refused save in custody, a live round trip through disk
into a fresh session, and the `AUTOSAVED` toast.

- **Base ("before"):** `0e6421d3` (`origin/main`, Phase 13 merged)
- **Branch ("after" and the save shots):** `phase/14-save-load` (`94469960` for the frames; `5bdc5b74`
  only changed the gate's whole-file save digest in `native/src/gate/` and touched no render code)

Every shot ran at 1280x720 (`--width=1280 --height=720 --scale=1`) on the hidden desktop with
`GRANADAD_CONTENT_DIR` pointing at that tree's `content`. The save/pause captures wire a scratch
save folder and pin the wall-clock stamp to `1 JAN 2026, 12:00` UTC so the date line is deterministic
across runs.

## Save, load, and front-page shots

- `before-pause.png` / `after-pause.png` -- `--smoke=0 --hold --time=8 --pause`. Shows the old
  full-frame dim modal replaced by the top/bottom front-page bands (clear centre street, zero world
  signage bleed, `5 SAVE` and `6 LOAD` above `7 QUIT GRANADAD`).
- `save-title.png` -- `--smoke=0 --hold --time=20 --title`. The opening title over the live Tarwalk
  street with `CONTINUE -- DAY 1, 20:00, TARWALK.` and cursor on `2 CONTINUE`. Does not show the
  first-launch no-save state (covered in `test_save_session.cpp`).
- `save-list.png` -- `--smoke=0 --hold --time=20 --save-list`. The `SAVE` slot list with slot 1
  occupied (`SAVED 1 JAN 2026, 12:00.` and `SAVING HERE WRITES OVER IT.`) and empty writable slots
  2 and 3. Does not show the second-press overwrite confirm prompt (covered in `test_save_session.cpp`).
- `save-load-list.png` -- `--smoke=0 --hold --time=20 --load-list`. The `LOAD` list with live
  `AUTOSAVE` and `SLOT 1` plus dimmed empty slots and the unsaved-play warning in the header.
- `save-refused.png` -- `--smoke=0 --hold --time=20 --save-refused`. Pause opened while held for
  a hearing: `CAN'T SAVE IN CUSTODY.` shown in amber in the header immediately without pressing
  Enter, with dimmed `5 SAVE` keeping its stable digit prefix.
- `save-roundtrip.png` -- `--smoke=0 --hold --time=20 --save-roundtrip`. Encodes the session to
  disk, loads it back into a brand-new `Session` (same sim hash), and shoots the restored world and
  HUD with no replayed intro page or stale toasts.
- `save-autosave-toast.png` -- `--smoke=0 --hold --time=20 --autosave-toast`. Triggers a live
  autosave on the street and captures the `AUTOSAVED` plate in the top-left corner before the
  post-script settle expires it.

## Standard before / after pairs

Same flags on base and branch. All seven are byte-identical (SHA256 verified) -- nothing in the
world or HUD moved when you are not opening a save page.

- `before-street-morning.png` / `after-street-morning.png` -- `--smoke=0 --hold --time=8`
- `before-street-dusk.png` / `after-street-dusk.png` -- `--smoke=0 --hold --time=19`
- `before-street-night.png` / `after-street-night.png` -- `--smoke=0 --hold --time=22`
- `before-gull.png` / `after-gull.png` -- `--threshold=gull --time=20`
- `before-piers.png` / `after-piers.png` -- `--threshold=piers --time=9`
- `before-pitch-up.png` / `after-pitch-up.png` -- `--smoke=0 --hold --time=8 --pitch=45`
- `before-pitch-down.png` / `after-pitch-down.png` -- `--smoke=0 --hold --time=8 --pitch=-45`
