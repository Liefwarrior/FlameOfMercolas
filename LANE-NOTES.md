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
- **The one stall left is ours, and it's the sim, not the drawing.** Every
  perf log now ends its header with the five worst frames and what ate them,
  and `tick` (the world's once-a-second engine tick) is timed apart inside
  `sim`. Three runs of each scene: the stall that repeats at the same moment
  is the population's per-second tick -- the first one after load costs
  17-42 ms (the whole ward routes at once), and at night the next few cost
  8-14 ms (frames ~250 and ~430 on street-22, every run). Everything else in
  the top five moves around between runs (machine noise) or stays under
  16 ms (the rig at street-19, ~4.5 ms). No file watcher runs in the game
  (nothing polls a file's time), and the autosave only fires on quit and on
  sleeping at the Gull -- neither touched a hold.
  The route search is already twice as fast with the same routes. Taking the
  rest off one frame means either staggering the replans across seconds or
  running the tick off the render thread. Staggering moves the population
  twin -- that's a sim call, so I stopped there. Threading is engineering
  but big (the renderer reads the ward mid-frame). Needs a ruling.
