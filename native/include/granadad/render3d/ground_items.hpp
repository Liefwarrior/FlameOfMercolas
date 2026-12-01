#pragma once

// GROUND ITEMS -- the things lying on tiles, drawn.
//
// KIT BUILD. The room owns a hashed list of what is on the floor
// (sim::Tavern::groundItems(): the raws' authored stands less what was taken,
// plus what was dropped), and this is the one place it reaches the 3D world:
// every entry near the eye becomes a StaticInstance of the Synty static the
// piece catalogue's `items` table names for its item id (PieceRole::Item),
// stood on the tile's centre at the band's surface, lit by the light where
// it lies (the actor rule: ambient + baked + the Gull's flames). The room's
// two fixtures ride the same path off their own hashed state -- the four
// strongboxes at the bed feet while their room has a box (the `strongbox`
// row), the bale in the snug while balesInSnug_ > 0 (the `bale` row) -- so
// the chest and the sack the crosshair already names are things the eye can
// see.
//
// THE PLACEHOLDER RULE HOLDS. No catalogue, or no `items` table, or an id
// the table does not dress: no instance. A file the adapter cannot find: the
// instance is described (and hashed) and drawn as nothing -- the frame is
// what it was before the Kit. The renderer never removes an item from the
// sim; TAKE does, and the next frame has one fewer.
//
// Floats are legal here (render-side); nothing in this file is read by the
// simulation.

#include <map>
#include <vector>

#include "granadad/render/lighting.hpp"
#include "granadad/render3d/scene.hpp"
#include "granadad/render3d/static_pieces.hpp"

namespace granadad::render {
class Session;
struct Camera;
}  // namespace granadad::render

namespace granadad::render3d {

/// Instances this frame: every ground item (and the two fixtures) inside
/// `maxDistance` of the eye, in the room's own list order, then the boxes,
/// then the bale. Pure over the session and the catalogue; appended to
/// SceneDescription::statics by the caller (after WorldScene::refresh wrote
/// the placed pieces, whose piece table the instances index).
/// `pool` and `spill` are WorldScene::pool() and WorldScene::spill(): the
/// light a thing on the ground wears is the light the cobbles under it
/// wear (the auditor's fifth: items read the law's raw glow, so a rope a
/// tile from a lantern outshone the setts it lay on). Null falls back to
/// the law's glow shaped by pooledGlow(). `perPixel` (phase 5): the scene
/// shader lights the thing, so its tint is the catalogue's own and nothing of
/// the light where it lies.
[[nodiscard]] std::vector<StaticInstance> groundItemInstances(
    const render::Session& session, const StaticCatalogue& catalogue, const render::Camera& view,
    float maxDistance = 40.0F, const render::LampGlow* pool = nullptr,
    const std::map<std::uint64_t, render::Rgb>* spill = nullptr, bool perPixel = false);

/// THE TABLE LANTERN'S GLOW (the 2026-10-06 director: at 22:00 the Gull's
/// lantern was dark while the same model on the street wall glowed). A hung
/// lantern's halo is placed with it (static_pieces.cpp, lampPieces: the
/// flame quad off the baked lamp list); a thing on a tile never went near
/// that path. So: one flame halo (PieceRole::Flame, kDrawHalo) per thing
/// whose row is self-lit and names its glass, centred in the glass, sized
/// kLanternFlameWidth in proportion to the hung lantern's scale, by the hour
/// as every lamp's halo is (flameGlowByHour) and faced to `view` as every
/// lamp's halo is (faceHaloToEye). Separate from groundItemInstances so
/// that list stays Item pieces only. Empty when the hour leaves the halo
/// no alpha at all, and with no Flame row.
[[nodiscard]] std::vector<StaticInstance> groundItemHalos(const render::Session& session,
                                                          const StaticCatalogue& catalogue,
                                                          const render::Camera& view, float maxDistance = 40.0F);

/// PHASE 9 ROUND 3: A SHIELD ON THE GROUND IS THE SHIELD IN THE HAND. The
/// buckler and the round shield have no licensed piece that is the object the
/// first-person arm and the figure carry (the planked round with its iron rim
/// and domed boss; the all-iron buckler), so the stands draw THAT mesh --
/// viewmodel.cpp's buildViewmodelShield, laid face up, boss to the sky, its
/// lowest point on the boards -- once as a mesh of its own
/// (groundShieldMeshId) and once per shield on the ground list as an
/// Instance, lit as a thing on that tile is lit. The catalogue has no Item
/// row for either, so the static path draws nothing for them. Off the
/// room's hashed list, never written back.
[[nodiscard]] constexpr std::uint32_t groundShieldMeshId(std::uint8_t shield) noexcept {
    return kViewmodelShieldMeshIdBase + 4U + shield;
}
void putGroundShields(SceneDescription& scene, const render::Session& session,
                      const render::Camera& view, const render::LampGlow* pool, bool perPixel,
                      float maxDistance = 40.0F);

}  // namespace granadad::render3d
