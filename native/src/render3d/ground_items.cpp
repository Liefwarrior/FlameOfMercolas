#include "granadad/render3d/ground_items.hpp"

#include "granadad/render3d/chunk_mesher.hpp"
#include "granadad/render3d/figure.hpp"
#include "granadad/render3d/gear_meshes.hpp"
#include "granadad/render3d/shapes.hpp"
#include "granadad/render3d/world_scene.hpp"

#include <algorithm>
#include <cmath>

#include "granadad/render/lighting.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/stand_surfaces.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/tavern.hpp"

namespace granadad::render3d {

namespace {

/// The actor rule's light, for a thing lying where a body would stand --
/// clamped at one, or at `cap` for a lantern's metal after dark
/// (kLampMetalNightCap, the hung lanterns' own rule).
[[nodiscard]] Rgba8 tintFor(const render::SkyState& sky, const render::Rgb& baked,
                            const render::Rgb& dynamic, float cap = 1.0F) noexcept {
    // Clamped by the brightest channel (render::clampLight): the light
    // keeps its hue at saturation.
    // A model's tint is clipped at one per channel by the draw: the clamp
    // is at one, as one colour, so the hue holds in the brightest band.
    const render::Rgb light = render::clampLight(
        render::Rgb{sky.ambient.r + std::max(baked.r, dynamic.r), sky.ambient.g + std::max(baked.g, dynamic.g),
                    sky.ambient.b + std::max(baked.b, dynamic.b)},
        cap);
    const auto ch = [](float l) {
        return static_cast<std::uint8_t>(std::clamp(l * 255.0F, 0.0F, 255.0F));
    };
    return Rgba8{ch(light.r), ch(light.g), ch(light.b), 255};
}

[[nodiscard]] Rgba8 mulTint(const Rgba8& a, const Rgba8& b) noexcept {
    const auto ch = [](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>((static_cast<unsigned>(x) * static_cast<unsigned>(y) + 127U) /
                                         255U);
    };
    return Rgba8{ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), a.a};
}

[[nodiscard]] float planarDistance(const render::Camera& view, float px, float py) noexcept {
    const float dx = px - view.x;
    const float dy = py - view.y;
    return std::sqrt(dx * dx + dy * dy);
}

/// A small, deterministic turn per tile so a row of dropped knives does not
/// lie in parade order: a hash of the tile, never a draw.
[[nodiscard]] float tileYaw(std::int32_t x, std::int32_t y, std::int32_t nth) noexcept {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 0x9E3779B1U ^
                      static_cast<std::uint32_t>(y) * 0x85EBCA77U ^
                      static_cast<std::uint32_t>(nth) * 0xC2B2AE3DU;
    h ^= h >> 15;
    h *= 0x2C1B3C6DU;
    h ^= h >> 12;
    return static_cast<float>(h & 255U) * (6.28318530717958647692F / 256.0F);
}

struct Placed {
    const PieceSpec* spec = nullptr;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t band = 0;
    std::int32_t nth = 0;
    /// A fixture stood against something instead of on its tile's centre
    /// (a strongbox against its bed): an offset off the centre, in tiles,
    /// and a set turn instead of the tile's hashed one.
    float dx = 0.0F;
    float dy = 0.0F;
    bool turned = false;
    float yaw = 0.0F;
};

/// THE BOX AGAINST THE BED, off the stand tile's centre toward the bed, in
/// tiles: half a tile, less the chest's own half-depth at its 0.7 (0.209 m,
/// SM_Gen_Prop_Chest_01's body is +-0.2986 deep), less a centimetre of air.
/// At 0.7 its front stays on the bed's side of the stand tile's centre, so a
/// body standing there to pick it is not standing in it. Pinned against the
/// mesh in test_kit_page.
constexpr float kBoxOffBed = 0.28F;

/// Where a placed thing's origin stands in the scene: the tile's centre (a
/// second thing on the same tile a hand's width off the first, so a knife
/// and a purse read as two things and not one silhouette) at the band's
/// surface plus the row's lift.
[[nodiscard]] Vec3 originOf(const Placed& at) noexcept {
    const float px = static_cast<float>(at.x) + 0.5F;
    const float py = static_cast<float>(at.y) + 0.5F;
    const float nudge = static_cast<float>(at.nth) * 0.22F;
    return toScene(px + nudge + at.dx, py - nudge * 0.5F + at.dy,
                   render::bandSurface(at.band) + at.spec->lift);
}

/// A row with glass of its own to light: self-lit, and the catalogue
/// names the glass the adapter cuts (the table lantern).
[[nodiscard]] bool litGlass(const PieceSpec& spec) noexcept {
    return spec.selfLit && spec.glassBandHi > spec.glassBandLo;
}

/// Every thing on a tile, in the room's own order, then the four
/// strongboxes, then the bale: the one list the instances and the halos
/// are both read off.
[[nodiscard]] std::vector<Placed> placedThings(const render::Session& session, const StaticCatalogue& catalogue) {
    const sim::Tavern& tavern = session.tavern();
    const sim::ItemRegistry& items = tavern.items();
    std::vector<Placed> placed;
    placed.reserve(tavern.groundItems().size() + 5);
    for (const sim::GroundItem& entry : tavern.groundItems()) {
        const sim::ItemDef* thing = items.at(entry.item);
        if (thing == nullptr) {
            continue;
        }
        Placed at;
        // PHASE 9 ROUND 5: the gear drawn procedurally (putGroundGear) has
        // no licensed piece here; it still counts for the nth on its tile.
        at.spec = isProceduralGroundGear(*thing) ? nullptr : catalogue.itemPiece(thing->id);
        at.x = entry.x;
        at.y = entry.y;
        at.band = entry.band;
        // The nth thing on this tile so far, for the nudge and the turn.
        for (const Placed& earlier : placed) {
            if (earlier.x == at.x && earlier.y == at.y && earlier.band == at.band) {
                ++at.nth;
            }
        }
        placed.push_back(at);
    }
    // --- the fixtures: the four strongboxes, the snug's bale ---------------
    // THE BOX AT THE BED'S FOOT (the 2026-10-07 auditor). The sim's box IS
    // the bed cell (a solid CLOTH block the room reaches across from the
    // stand tile), and the chunk mesh draws that cell a storey tall: a box
    // stood on it was inside it, drawn and never seen. It stands on the
    // stand tile's boards now, its back against the bed's face (kBoxOffBed),
    // its latch (local +Z) to the room. A clockwise yaw takes +Z to (-sin,
    // cos) in scene XZ, so the turn that sends it away from the bed, (-ax,
    // -ay), is atan2(ax, -ay). An emptied box is still a box.
    if (const PieceSpec* box = catalogue.itemPiece("strongbox"); box != nullptr) {
        for (std::int32_t room = 0; room < sim::gull::kRoomCount; ++room) {
            const sim::gull::GuestRoom& guest = sim::gull::kRooms[room];
            const std::int32_t ax = guest.bedX - guest.standX;
            const std::int32_t ay = guest.bedY - guest.standY;
            Placed at;
            at.spec = box;
            at.x = guest.standX;
            at.y = guest.standY;
            at.band = sim::gull::kUpperBand;
            at.dx = static_cast<float>(ax) * kBoxOffBed;
            at.dy = static_cast<float>(ay) * kBoxOffBed;
            at.turned = true;
            at.yaw = std::atan2(static_cast<float>(ax), static_cast<float>(-ay));
            if (at.yaw < 0.0F) {
                at.yaw += 6.28318530717958647692F;
            }
            placed.push_back(at);
        }
    }
    if (tavern.balesInSnug() > 0) {
        if (const PieceSpec* sack = catalogue.itemPiece("bale"); sack != nullptr) {
            Placed at;
            at.spec = sack;
            at.x = sim::gull::kBaleX;
            at.y = sim::gull::kBaleY;
            at.band = sim::gull::kGroundBand;
            placed.push_back(at);
        }
    }
    return placed;
}

void describe(std::vector<StaticInstance>& out, const StaticCatalogue& catalogue,
              const Placed& at, const render::Session& session, const render::SkyState& sky,
              const std::vector<render::Lamp>& live, const render::Camera& view,
              float maxDistance, const render::LampGlow* pool,
              const std::map<std::uint64_t, render::Rgb>* spill, bool perPixel) {
    const PieceSpec* spec = at.spec;
    if (spec == nullptr) {
        return;
    }
    const float px = static_cast<float>(at.x) + 0.5F;
    const float py = static_cast<float>(at.y) + 0.5F;
    const float distance = planarDistance(view, px, py);
    if (distance > std::min(maxDistance, spec->maxDistance)) {
        return;
    }
    const int index = catalogue.pieceIndex(spec->role, spec->variant);
    if (index < 0) {
        return;
    }
    StaticInstance piece;
    piece.piece = static_cast<std::uint16_t>(index);
    piece.role = static_cast<std::uint8_t>(PieceRole::Item);
    piece.position = originOf(at);
    piece.yaw = (at.turned ? at.yaw : tileYaw(at.x, at.y, at.nth)) + spec->yawOffset;
    piece.pitch = spec->pitch;
    piece.scale = Vec3{spec->scale, spec->scale, spec->scale};
    // The light where the thing lies: the lamps' pool and a lit pane's
    // candle, the same numbers the cobbles under it wear; the law's own
    // glow shaped by pooledGlow() when no pool was built.
    render::Rgb ground;
    render::Rgb dyn;
    if (pool != nullptr) {
        ground = pool->at(at.x, at.y, at.band);
        ground = render::Rgb{ground.r * sky.haloScale, ground.g * sky.haloScale, ground.b * sky.haloScale};
        dyn = render::dynamicPoolAt(live, at.x, at.y, at.band);
        dyn = render::Rgb{dyn.r * sky.haloScale, dyn.g * sky.haloScale, dyn.b * sky.haloScale};
        if (spill != nullptr && !spill->empty()) {
            const auto found = spill->find(cellKey(at.x, at.y, at.band));
            if (found != spill->end()) {
                ground.r += found->second.r;
                ground.g += found->second.g;
                ground.b += found->second.b;
            }
        }
    } else {
        ground = render::pooledGlow(session.glow().at(at.x, at.y, at.band));
        dyn = render::pooledGlow(render::dynamicGlowAt(live, at.x, at.y, at.band));
    }
    // A self-lit thing is its own light -- and after dark a lantern's
    // metal is lit and capped like the hung lanterns' (kLampMetalNightCap,
    // world_scene.cpp's relight), so its glass is the brightest thing on
    // it. At its full tint the brass out-valued the glass on the Gull's
    // table: a lamp whose dullest part was its light.
    const bool night = sky.daylight < catalogue.knobs().paneDuskBelow;
    const Rgba8 light = perPixel                      ? Rgba8{255, 255, 255, 255}
                        : !spec->selfLit                ? tintFor(sky, ground, dyn)
                        : (night && litGlass(*spec)) ? tintFor(sky, ground, dyn, kLampMetalNightCap)
                                                     : Rgba8{255, 255, 255, 255};
    piece.tint = mulTint(spec->tint, light);
    // A self-lit thing on the ground (the kit's lantern) has glass the
    // adapter cuts out by the same catalogue rule as the hung lantern's
    // (the row shares the file): hot after dark, dark glass by day.
    if (spec->selfLit) {
        piece.pane = night ? Rgba8{255, 240, 205, 255} : Rgba8{64, 60, 48, 255};
    }
    piece.tint2 = piece.tint;
    piece.tint3 = piece.tint;
    piece.tint4 = piece.tint;
    piece.mode = spec->selfLit ? kDrawPlain : kDrawShaded;
    out.push_back(piece);
}

}  // namespace

std::vector<StaticInstance> groundItemInstances(
    const render::Session& session, const StaticCatalogue& catalogue, const render::Camera& view,
    float maxDistance, const render::LampGlow* pool,
    const std::map<std::uint64_t, render::Rgb>* spill, bool perPixel) {
    std::vector<StaticInstance> out;
    if (catalogue.itemIds().empty()) {
        return out;
    }
    // WEATHER: the session's own sky, as the chunks and the people read it.
    const render::SkyState sky = session.sky();
    const std::vector<render::Lamp> live = session.tavernLights();
    for (const Placed& at : placedThings(session, catalogue)) {
        describe(out, catalogue, at, session, sky, live, view, maxDistance, pool, spill, perPixel);
    }
    return out;
}

namespace {

/// The armour and clothing models lane B's folded ground meshes cover, in the
/// order their mesh slots run.
constexpr std::string_view kGroundArmourModels[] = {
    "iron_pot", "wool_cap",    "flat_cap",  "hood",  "gambeson",
    "brigandine", "work_gloves", "gauntlets", "boots", "hobnail_boots",
};

[[nodiscard]] std::string_view modelKeyOf(const sim::ItemDef& item) noexcept {
    return item.model.empty() ? std::string_view(item.id) : std::string_view(item.model);
}

[[nodiscard]] GearShield groundShieldOf(const sim::ItemDef& item) noexcept {
    if (item.slot != sim::ItemSlot::OffHand) {
        return GearShield::None;
    }
    return modelKeyOf(item) == "buckler" ? GearShield::Buckler : GearShield::RoundShield;
}

[[nodiscard]] int armourIndexOf(const sim::ItemDef& item) noexcept {
    const std::string_view key = modelKeyOf(item);
    for (std::size_t i = 0; i < std::size(kGroundArmourModels); ++i) {
        if (key == kGroundArmourModels[i]) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

/// Puts a built mesh's lowest point on y = 0 and its middle over the origin
/// in x and z -- what a thing laid on a tile, or on a trestle, wants.
void settleOnFloor(MeshData& mesh) {
    if (mesh.positions.size() < 3) {
        return;
    }
    float lo[3] = {mesh.positions[0], mesh.positions[1], mesh.positions[2]};
    float hi[3] = {lo[0], lo[1], lo[2]};
    for (std::size_t i = 0; i + 2 < mesh.positions.size(); i += 3) {
        for (std::size_t k = 0; k < 3; ++k) {
            lo[k] = std::min(lo[k], mesh.positions[i + k]);
            hi[k] = std::max(hi[k], mesh.positions[i + k]);
        }
    }
    const float cx = 0.5F * (lo[0] + hi[0]);
    const float cz = 0.5F * (lo[2] + hi[2]);
    for (std::size_t i = 0; i + 2 < mesh.positions.size(); i += 3) {
        mesh.positions[i] -= cx;
        mesh.positions[i + 1] -= lo[1];
        mesh.positions[i + 2] -= cz;
    }
}

constexpr float kHalfTurn = 3.14159265F;
constexpr Rgba8 kTrestleWood{126, 96, 66, 255};
constexpr Rgba8 kTrestleDark{92, 70, 50, 255};

/// One trestle: a plank top `length` by `depth`, its upper face at `top`,
/// on two splayed pairs of legs and a stretcher -- centred on the origin,
/// the length along X.
MeshData trestleMesh(float length, float depth, float top, std::uint32_t meshId) {
    MeshData mesh;
    mesh.id = meshId;
    mesh.version = 1;
    shapes::Builder b{&mesh, 0, false, shapes::Xf{}};
    const float plank = 0.05F;
    // Three boards, a hand's gap between, so it reads as planks.
    const float board = (depth - 0.04F) / 3.0F;
    for (int k = 0; k < 3; ++k) {
        const float z = -0.5F * depth + board * (0.5F + static_cast<float>(k)) + 0.02F * static_cast<float>(k);
        shapes::block(b, Vec3{0.0F, top - 0.5F * plank, z},
                      Vec3{0.5F * length, 0.5F * plank, 0.5F * board - 0.006F},
                      k == 1 ? kTrestleWood : shapes::shaded(kTrestleWood, 0.92F));
    }
    // The trestles: an A of two legs at each end, under a cross bearer.
    for (const float end : {-0.5F * length + 0.25F, 0.5F * length - 0.25F}) {
        shapes::block(b, Vec3{end, top - plank - 0.03F, 0.0F},
                      Vec3{0.05F, 0.03F, 0.5F * depth - 0.02F}, kTrestleDark);
        for (const float side : {-1.0F, 1.0F}) {
            shapes::Builder leg = b;
            leg.xf.r = shapes::rotX(side * 0.22F);
            leg.xf.t = Vec3{end, 0.5F * (top - plank - 0.06F), side * 0.5F * (depth * 0.55F)};
            shapes::block(leg, Vec3{}, Vec3{0.035F, 0.5F * (top - plank - 0.06F) / 0.976F, 0.035F},
                          kTrestleDark);
        }
    }
    // The stretcher between the ends, low.
    shapes::block(b, Vec3{0.0F, 0.22F, 0.0F}, Vec3{0.5F * length - 0.25F, 0.025F, 0.025F},
                  kTrestleDark);
    return mesh;
}

/// The pitch's weapon rack: two posts, two rails, and a shelf of stock --
/// a sword, a club and a dagger standing in it, the shared weapon meshes,
/// so the rack is the same armoury the hand draws from. Centred on the
/// origin, the length along X, the posts' feet on y = 0.
MeshData rackMesh(std::uint32_t meshId) {
    MeshData mesh;
    mesh.id = meshId;
    mesh.version = 1;
    shapes::Builder b{&mesh, 0, false, shapes::Xf{}};
    const float half = 0.9F;
    for (const float x : {-half, half}) {
        shapes::block(b, Vec3{x, 0.75F, 0.0F}, Vec3{0.045F, 0.75F, 0.045F}, kTrestleDark);
    }
    shapes::block(b, Vec3{0.0F, 1.28F, 0.0F}, Vec3{half, 0.035F, 0.04F}, kTrestleWood);
    shapes::block(b, Vec3{0.0F, 0.18F, 0.06F}, Vec3{half, 0.03F, 0.12F}, kTrestleWood);
    const GearWeapon stock[] = {GearWeapon::Sword, GearWeapon::Club, GearWeapon::Sword,
                                GearWeapon::Dagger, GearWeapon::Club};
    float x = -half + 0.3F;
    for (const GearWeapon weapon : stock) {
        // Point down on the bottom shelf, the hilt leaning on the top rail.
        shapes::Builder held = b;
        held.xf.r = shapes::mul(shapes::rotX(0.12F), shapes::rotZ(kHalfTurn));
        held.xf.t = Vec3{x, 0.21F + 0.5F * gearWeaponReach(weapon), 0.02F};
        pushGearWeapon(held, weapon);
        x += 0.32F;
    }
    return mesh;
}

[[nodiscard]] Rgba8 lightAt(const render::Session& session, const render::SkyState& sky,
                            const std::vector<render::Lamp>& live, const render::LampGlow* pool,
                            std::int32_t x, std::int32_t y, std::int32_t band, bool perPixel) {
    if (perPixel) {
        return Rgba8{255, 255, 255, 255};
    }
    render::Rgb ground;
    render::Rgb dyn;
    if (pool != nullptr) {
        ground = pool->at(x, y, band);
        ground = render::Rgb{ground.r * sky.haloScale, ground.g * sky.haloScale, ground.b * sky.haloScale};
        dyn = render::dynamicPoolAt(live, x, y, band);
        dyn = render::Rgb{dyn.r * sky.haloScale, dyn.g * sky.haloScale, dyn.b * sky.haloScale};
    } else {
        ground = render::pooledGlow(session.glow().at(x, y, band));
        dyn = render::pooledGlow(render::dynamicGlowAt(live, x, y, band));
    }
    return tintFor(sky, ground, dyn);
}

}  // namespace

bool isProceduralGroundGear(const sim::ItemDef& item) noexcept {
    return gearWeaponOfModel(modelKeyOf(item)) != GearWeapon::None ||
           groundShieldOf(item) != GearShield::None || armourIndexOf(item) >= 0;
}

MeshData groundGearMesh(const sim::ItemDef& item, std::uint32_t meshId) {
    MeshData mesh;
    mesh.id = meshId;
    mesh.version = 1;
    if (const GearWeapon weapon = gearWeaponOfModel(modelKeyOf(item)); weapon != GearWeapon::None) {
        // Laid on its flat: the business end (+Y) along +X, the flats (+-X)
        // to the sky and the boards.
        shapes::Builder b{&mesh, 0, false, shapes::Xf{}};
        b.xf.r = shapes::rotZ(-0.5F * kHalfTurn);
        pushGearWeapon(b, weapon);
    } else if (const GearShield shield = groundShieldOf(item); shield != GearShield::None) {
        // Face up: the boss (-Z) to the sky (+Y), the top (+Y) away (+Z).
        shapes::Builder b{&mesh, 0, false, shapes::Xf{}};
        b.xf.r = shapes::rotX(0.5F * kHalfTurn);
        pushGearShield(b, shield);
    } else if (armourIndexOf(item) >= 0) {
        mesh = buildGearGroundMesh(modelKeyOf(item), meshId);
    }
    settleOnFloor(mesh);
    mesh.id = meshId;
    mesh.version = 1;
    return mesh;
}

void putGroundGear(SceneDescription& scene, const render::Session& session,
                   const render::Camera& view, const render::LampGlow* pool, bool perPixel,
                   float maxDistance) {
    const sim::Tavern& tavern = session.tavern();
    const render::SkyState sky = session.sky();
    const std::vector<render::Lamp> live = session.tavernLights();
    const auto put = [&scene](std::uint32_t meshId, const auto& build) {
        if (scene.findMesh(meshId) == nullptr) {
            scene.putMesh(build());
        }
    };
    // --- the pitch's trestles and its rack ---------------------------------
    std::uint32_t row = 0;
    for (const render::StandSurface& surface : render::kStandSurfaces) {
        const float length = static_cast<float>(surface.x1 - surface.x0 + 1) - 0.1F;
        const float cx = 0.5F * static_cast<float>(surface.x0 + surface.x1 + 1);
        if (planarDistance(view, cx, static_cast<float>(surface.y0)) > maxDistance) {
            row += static_cast<std::uint32_t>(surface.y1 - surface.y0 + 1);
            continue;
        }
        for (std::int32_t y = surface.y0; y <= surface.y1; ++y, ++row) {
            const std::uint32_t id = groundGearMeshId(kGroundTrestleMeshSlot + row);
            put(id, [&]() { return trestleMesh(length, 0.82F, surface.topTiles, id); });
            Instance at;
            at.meshId = id;
            at.position = toScene(cx, static_cast<float>(y) + 0.5F, render::bandSurface(surface.band));
            at.tint = lightAt(session, sky, live, pool, (surface.x0 + surface.x1) / 2, y, surface.band,
                              perPixel);
            at.surface = kSurfaceLit;
            scene.instances.push_back(at);
        }
        // The rack: behind the first row, its stock standing in it.
        const std::uint32_t rackId = groundGearMeshId(kGroundRackMeshSlot);
        put(rackId, [&]() { return rackMesh(rackId); });
        Instance rack;
        rack.meshId = rackId;
        rack.position = toScene(cx, static_cast<float>(surface.y0) - 0.1F, render::bandSurface(surface.band));
        rack.tint = lightAt(session, sky, live, pool, (surface.x0 + surface.x1) / 2, surface.y0,
                            surface.band, perPixel);
        rack.surface = kSurfaceLit;
        scene.instances.push_back(rack);
    }
    // --- the gear on the ground list ---------------------------------------
    for (const sim::GroundItem& entry : tavern.groundItems()) {
        const sim::ItemDef* thing = tavern.items().at(entry.item);
        if (thing == nullptr || entry.count <= 0 || !isProceduralGroundGear(*thing)) {
            continue;
        }
        const float px = static_cast<float>(entry.x) + 0.5F;
        const float py = static_cast<float>(entry.y) + 0.5F;
        if (planarDistance(view, px, py) > maxDistance) {
            continue;
        }
        std::uint32_t slot = 0;
        if (const GearWeapon weapon = gearWeaponOfModel(modelKeyOf(*thing)); weapon != GearWeapon::None) {
            slot = kGroundWeaponMeshSlot + static_cast<std::uint32_t>(weapon);
        } else if (const GearShield shield = groundShieldOf(*thing); shield != GearShield::None) {
            slot = kGroundShieldMeshSlot + static_cast<std::uint32_t>(shield);
        } else {
            slot = kGroundArmourMeshSlot + static_cast<std::uint32_t>(armourIndexOf(*thing));
        }
        const std::uint32_t meshId = groundGearMeshId(slot);
        put(meshId, [&]() { return groundGearMesh(*thing, meshId); });
        Instance at;
        at.meshId = meshId;
        at.position = toScene(px, py,
                              render::bandSurface(entry.band) +
                                  render::standSurfaceTop(entry.x, entry.y, entry.band));
        // Laid along the trestle, a few degrees off true by its tile, so a
        // row of them reads as set down by hand and not stamped.
        at.yaw = static_cast<float>(((entry.x * 7 + entry.y * 13) % 5) - 2) * 0.06F;
        at.scale = 1.0F;
        at.tint = lightAt(session, sky, live, pool, entry.x, entry.y, entry.band, perPixel);
        at.surface = kSurfaceLit;
        scene.instances.push_back(at);
    }
}

std::vector<StaticInstance> groundItemHalos(const render::Session& session, const StaticCatalogue& catalogue,
                                            const render::Camera& view, float maxDistance) {
    std::vector<StaticInstance> out;
    const PieceSpec* flame = catalogue.piece(PieceRole::Flame);
    if (flame == nullptr || catalogue.itemIds().empty()) {
        return out;
    }
    const int flameIndex = catalogue.pieceIndex(PieceRole::Flame, flame->variant);
    if (flameIndex < 0) {
        return out;
    }
    // The hung lantern's scale is what kLanternFlameWidth is the halo OF:
    // a lantern at another scale wears it in proportion.
    const PieceSpec* hung = catalogue.piece(PieceRole::LampWall);
    const float hungScale = hung != nullptr && hung->scale > 0.0F ? hung->scale : 1.0F;
    const render::SkyState sky = session.sky();
    // The flame's own tint times the lanterns', alpha and all (the placer's
    // mulTint multiplies the alpha too: the hung halo's 210 is the knob's),
    // by the hour (the relight's own rule): full at night, a trace at noon.
    const Rgba8 knob = catalogue.knobs().lanternFlame;
    Rgba8 own = mulTint(flame->tint, knob);
    own.a = static_cast<std::uint8_t>(
        (static_cast<unsigned>(flame->tint.a) * static_cast<unsigned>(knob.a) + 127U) / 255U);
    const Rgba8 glow = flameGlowByHour(own, sky);
    if (glow.a == 0) {
        return out;
    }
    const Vec3 eye = toScene(view.x, view.y, view.z);
    for (const Placed& at : placedThings(session, catalogue)) {
        if (at.spec == nullptr || !litGlass(*at.spec)) {
            continue;
        }
        const float px = static_cast<float>(at.x) + 0.5F;
        const float py = static_cast<float>(at.y) + 0.5F;
        if (planarDistance(view, px, py) > std::min(maxDistance, at.spec->maxDistance)) {
            continue;
        }
        // The flame stands in the middle of its glass: the band's centre in
        // the model's own Y at the row's scale, under the origin (the hung
        // lantern's kLanternFlameDrop is the same point on a hung one).
        const Vec3 origin = originOf(at);
        const float drop = 0.5F * (at.spec->glassBandLo + at.spec->glassBandHi) * at.spec->scale;
        const Vec3 anchor{origin.x, origin.y + drop, origin.z};
        const float w = kLanternFlameWidth * at.spec->scale / hungScale;
        const float h = kLanternFlameHeight * at.spec->scale / hungScale;
        StaticInstance halo;
        halo.piece = static_cast<std::uint16_t>(flameIndex);
        halo.role = static_cast<std::uint8_t>(PieceRole::Flame);
        // flameQuad's own scale, on top of the flame row's.
        halo.scale = Vec3{w / std::max(0.01F, flame->width) * flame->scale,
                          h / std::max(0.01F, flame->height) * flame->scale, -1.0F * flame->scale};
        halo.tint = glow;
        halo.tint2 = glow;
        halo.tint3 = glow;
        halo.tint4 = glow;
        halo.mode = kDrawHalo;
        halo.gradientFrom = 0.0F;
        halo.gradientTo = flame->width;
        halo.gradientFromZ = 0.0F;
        halo.gradientToZ = flame->height;
        faceHaloToEye(halo, *flame, anchor, eye, sky.veil);
        out.push_back(halo);
    }
    return out;
}

}  // namespace granadad::render3d
