#pragma once

// PHASE 15 R3-STAGE -- THE OUTFALL'S STAGED MOMENTS, DRAWN.
//
// What the dungeon's ruled beats look like, appended to the frame after the
// people (SceneRig::refresh): Gabri at the sawn bars with the lantern lit
// off the Flame until it's in your hand; the ember opened in the Thin
// Fellow's face -- a white-gold flare that lights the Parlour, his face
// catching, Tam Sedge's skin dropping empty to the boards, him sliding out
// of it and away through the gap south with the Flame's mark on him, his
// sleeve-knife glinting where it fell; and the few lights the clue props are
// read by. Render only: off the session's own clocks (emberFlareSteps,
// gabriAtBars, ...), never written back, and nothing at all off the
// Outfall's world.

#include "granadad/render3d/scene.hpp"
#include "granadad/render3d/static_pieces.hpp"

namespace granadad::render {
class Session;
}  // namespace granadad::render

namespace granadad::render3d {

/// Tam Sedge's shed skin: a man-shaped sheet of hide, empty, split down the
/// back where he came out of it, the face a slack hole -- smooth, low-poly,
/// lit by the scene's lights (kShedSkinMeshId). Its middle at the origin,
/// head toward -Z.
[[nodiscard]] MeshData buildShedSkinMesh();

/// The stage, appended to `scene` (instances, statics, actors, lights).
void putOutfallStage(SceneDescription& scene, const render::Session& session,
                     const StaticCatalogue& catalogue, bool perPixel);

}  // namespace granadad::render3d
