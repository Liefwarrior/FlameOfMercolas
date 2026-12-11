# Lane P (perf) -- open questions and leftovers

Things this lane hit that nobody has ruled on. Nothing here is canon.

- **Every windowed exe now asks for the discrete GPU** (`granadad.exe` and
  `granadad-workbench.exe`). The tools that open no window don't need it.
- **`run-hidden.ps1` isn't on this branch.** `scripts/perf-check.ps1` looks
  for it beside itself first, then at `C:\repositories\fom-s1\scripts\`. When
  sprint/s1 lands the launcher, the fallback can go.
- **The crowd is lit with its bind-pose normals, and always was.** raylib's
  CPU `UpdateModelAnimation` writes the posed normals to
  `vboId[SHADER_LOC_VERTEX_NORMAL]` -- that's slot 3, the colour buffer, not
  the normal buffer (slot 2) -- so the posed normals never reached the GPU.
  The look the critics signed off on is the bind-normal look, so the GPU
  skin keeps it (`skin_gpu.cpp` / `kSkinSceneVertexShader` pass the bind
  `vertexNormal`). Posing the normals too is one line in that shader, but it
  changes how every body is lit: a look call, not a perf one.
- **The room cull's rule** (`room_portals.cpp`): from a roofed cell, the
  room is every roofed, non-wall cell you reach without crossing a wall,
  floor or ceiling; open doors, posts, rails, tables, barrels and the like
  don't close it. Window glass DOES close it -- the panes are drawn opaque,
  so nothing behind them shows. If a lane ever makes glass see-through, the
  window roles have to become portals (one line in `seeThroughRole`). A
  room over 1536 cells or with more than 48 openings isn't culled at all.
- **The ward's tick, off the frame (ruled: thread it, don't stagger).**
  Every perf log ends its header with the five worst frames and what ate
  them, and `tick` (the world's once-a-second engine tick) is timed apart
  inside `sim`. The repeating stall was the ward's per-second tick: after
  an hour turn (and on the first tick after a load) a few hundred bodies
  route at once, 17-42 ms of A* on one frame.
  What landed (`ward_forecast.hpp`): right after each ward tick the ward is
  copied, on its own thread, and ONE worker thread (started with the world)
  runs the copy's next tick with every route search written down. The real
  tick then asks the memo first: the very same question (both ends, salt,
  gait) gets the very same answer, because `PathFinder::find` is a function
  of those and the tiles, which nothing writes after load. A question the
  forecast never asked is computed the old way. The real tick still runs
  every line in the same order on the same thread, so input lands on the
  same tick it always did and the twins can't move -- checked: both twins,
  the population twin and the save-load twin with `--forecast`, and
  `test_ward_forecast.cpp` (hash for hash every tick, forecast on and off,
  waited-for and racing). The load starts the first second's forecast, so
  the first tick after a load is worked out behind the fade-in.
  Not done: a render-thread snapshot/pipeline. It would only ever overlap
  the ~5 ms of drawing with the sim, never hide a 30 ms tick, and it'd add
  a frame of display lag. Not needed now.
- **Don't start a thread mid-play.** A thread a second for the forecast
  gave a repeatable ~60 ms stall in the next GL flush after the first one
  (it showed up as `shadows`; a `glFinish` probe ate all of it). Delaying the
  thread's work didn't move it; one thread started with the world made it
  go away. Best guess at why: a new thread attaches to every DLL in the
  process, the NVIDIA GL driver's included. Measured, not proved.
- **The one-frame misses aren't the shadows, and they aren't the card.**
  The perf log now carries GPU timestamps (`capture.cpp`, the one file
  allowed to ask the card anything, and only with `--perf-log`): every kept
  frame gets the card's own time for the frame, for the shadow pass, and how
  long the card sat idle before it. On street-19 and -22 the card spends
  ~2.5 ms on a whole frame and ~0.2 ms on the shadow pass, stall frames
  included. On a 20 / 57 ms stall the card was idle for the same 20 / 57 ms
  before the frame: nothing had been handed to it. The CPU sits blocked in
  the driver at the frame's first hand-off (rlgl's batch flush closing the
  shadow pass). Skip the shadow pass entirely and the same ~21 ms stall turns
  up in `pieces`, the next first hand-off. So baking the static casters
  can't touch it -- it'd save at most the 0.2 ms the pass costs the card --
  and I didn't build it. The wait is outside our command stream, most likely
  the present path (the laptop's NVIDIA-to-display copy and the compositor,
  on a desktop nobody's looking at). No shadow-map resize, glFinish, fence or
  readback in the frame. Asking Windows not to throttle a hidden process
  (SetProcessInformation) made no difference, so it's not in.
  Needs a ruling: these runs can't be made visible (the owner's screen), and
  vsync or fullscreen would be a settings call. A run on the real screen
  would tell whether it's the hidden desktop.
