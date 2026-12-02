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

namespace granadad::sim {
struct ItemDef;
}  // namespace granadad::sim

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

/// PHASE 9 ROUND 5: THE GEAR ON THE GROUND IS THE GEAR IN THE HAND, AND THE
/// PITCH IS FURNISHED. A weapon on the ground list draws the shared weapon
/// mesh first person and the figure carry (gear_meshes.hpp, pushGearWeapon),
/// laid on its flat along the trestle; a shield the shared shield
/// (pushGearShield), face up, boss to the sky; armour and clothing the folded
/// ground mesh (figure.hpp, buildGearGroundMesh); anything with none of the
/// three keeps its licensed Item piece (groundItemInstances skips the rest,
/// isProceduralGroundGear). A thing on one of the pitch's trestles
/// (stand_surfaces.hpp) lies on its top; the trestles themselves and the
/// pitch's weapon rack with its stock are built here too, from the same
/// table. Every mesh once, in ids of this file's own range
/// (groundGearMeshId); every thing an Instance, lit as a thing on its tile is
/// lit. Render-only, off the room's hashed list, never written back.
inline constexpr std::uint32_t kGroundWeaponMeshSlot = 0U;     // + GearWeapon (16)
inline constexpr std::uint32_t kGroundShieldMeshSlot = 16U;    // + GearShield (8)
inline constexpr std::uint32_t kGroundArmourMeshSlot = 24U;    // + armour model (24)
inline constexpr std::uint32_t kGroundTrestleMeshSlot = 48U;   // + surface row (12)
inline constexpr std::uint32_t kGroundRackMeshSlot = 60U;      // the rack and its stock
[[nodiscard]] constexpr std::uint32_t groundGearMeshId(std::uint32_t slot) noexcept {
    return kGroundGearMeshIdBase + slot;
}
static_assert(!isViewmodelShieldMeshId(groundGearMeshId(0U)) &&
              !isViewmodelShieldMeshId(groundGearMeshId(kGroundGearMeshIdCount - 1U)));
/// Whether a row is drawn by the procedural ground gear (a weapon, a shield,
/// or an armour or clothing model), so its licensed Item piece is not.
[[nodiscard]] bool isProceduralGroundGear(const sim::ItemDef& item) noexcept;
/// The mesh a row lies as on the ground, in tiles, its lowest point on y = 0
/// and centred on x and z, id `meshId`; no vertices for a row that is not
/// procedural ground gear. The raws' drawnCm for such a row is this mesh's
/// height, pinned in test_kit_page.
[[nodiscard]] MeshData groundGearMesh(const sim::ItemDef& item, std::uint32_t meshId);
void putGroundGear(SceneDescription& scene, const render::Session& session,
                   const render::Camera& view, const render::LampGlow* pool, bool perPixel,
                   float maxDistance = 40.0F);

}  // namespace granadad::render3d
