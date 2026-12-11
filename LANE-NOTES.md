# Lane P (perf) -- open questions and leftovers

Things this lane hit that nobody has ruled on. Nothing here is canon.

- **The workbench exe has no discrete-GPU export.** `granadad.exe` now
  exports `NvOptimusEnablement` / `AmdPowerXpressRequestHighPerformance`
  (`native/src/client/gpu_preference.cpp`), so a laptop with Optimus runs it
  on the NVIDIA card instead of the Intel one that drives the panel -- that
  alone was 3x. Any other windowed exe (the workbench, the tools) still lands
  on the iGPU. Worth the same two lines if they ever need speed.
- **`run-hidden.ps1` isn't on this branch.** `scripts/perf-check.ps1` looks
  for it beside itself first, then at `C:\repositories\fom-s1\scripts\`. When
  sprint/s1 lands the launcher, the fallback can go.
- **Still under 60 on the 5090 laptop: the street and the taproom.** What's
  left is draw calls in the colour pass (one per placed piece, each with its
  own tints and lamps through the blend shader) and the crowd (raylib CPU
  skinning on the near bodies, one DrawMesh per body part). The next real
  step is instancing the pieces that share a model and paint, and GPU
  skinning for the glb rigs -- both are shader work that changes how the
  look is produced, so they want a ruling (and the critics) first.
- **The taproom draws the whole street behind its walls.** Nothing tells the
  renderer which pieces are inside; a room/portal flag on the description
  would let it skip the town from indoors.
