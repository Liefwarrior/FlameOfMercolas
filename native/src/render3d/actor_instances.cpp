#include "granadad/render3d/actor_instances.hpp"

#include <algorithm>
#include <cmath>

#include "granadad/render/lighting.hpp"
#include "granadad/render3d/actor_dress.hpp"
#include "granadad/render3d/chunk_mesher.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/render/voxel_classify.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/sim/human_scale.hpp"

namespace granadad::render3d {

namespace {

constexpr float kPi = 3.14159265358979323846F;
/// The reference person: kStandingHeightTilesQ8 (480 Q8) in tiles, the same
/// height figureScaleOf's default row carries.
constexpr float kPersonHeightTiles = 1.875F;

/// A placeholder's coat, trousers and skin per rig: the sprite sheet's own
/// reading of each kind (a helmet-blue Watch, white-and-red clergy, grey
/// thieves, brown beasts), so a box crowd already sorts by silhouette AND
/// colour at eight tiles. Nothing here is art; it is what stands in for it.
struct Palette {
    Rgba8 coat;
    Rgba8 legs;
    Rgba8 skin;
};

[[nodiscard]] Palette paletteOf(sim::WardType type) noexcept {
    switch (type) {
        case sim::WardType::Shopkeeper: return {{96, 64, 40, 255}, {60, 48, 40, 255}, {214, 170, 130, 255}};
        case sim::WardType::Sailor: return {{52, 72, 110, 255}, {70, 60, 50, 255}, {200, 160, 120, 255}};
        case sim::WardType::Fisher: return {{70, 90, 80, 255}, {60, 60, 50, 255}, {200, 160, 120, 255}};
        case sim::WardType::Carter: return {{110, 84, 50, 255}, {70, 56, 40, 255}, {208, 165, 125, 255}};
        case sim::WardType::MilitiaWatch: return {{40, 60, 130, 255}, {50, 50, 60, 255}, {200, 160, 120, 255}};
        case sim::WardType::Wastrel: return {{80, 76, 66, 255}, {64, 60, 54, 255}, {190, 150, 115, 255}};
        case sim::WardType::Urchin: return {{120, 90, 60, 255}, {80, 66, 50, 255}, {210, 168, 128, 255}};
        case sim::WardType::Thief: return {{72, 72, 78, 255}, {56, 56, 60, 255}, {180, 145, 110, 255}};
        case sim::WardType::PriestOfTheFlame: return {{226, 222, 210, 255}, {170, 40, 40, 255}, {214, 170, 130, 255}};
        case sim::WardType::DiscipleOfTheFlame: return {{220, 216, 204, 255}, {150, 60, 50, 255}, {214, 170, 130, 255}};
        case sim::WardType::AnimalKeeper: return {{100, 90, 60, 255}, {70, 60, 44, 255}, {204, 162, 122, 255}};
        case sim::WardType::Dog: return {{120, 92, 60, 255}, {96, 72, 48, 255}, {130, 100, 66, 255}};
        case sim::WardType::Stray: return {{104, 96, 84, 255}, {80, 74, 64, 255}, {110, 100, 88, 255}};
        case sim::WardType::Cat: return {{70, 66, 62, 255}, {60, 56, 52, 255}, {76, 72, 68, 255}};
        case sim::WardType::Mouse: return {{120, 112, 100, 255}, {110, 100, 90, 255}, {150, 130, 120, 255}};
        case sim::WardType::Serf:
        default: return {{104, 84, 60, 255}, {66, 56, 46, 255}, {204, 162, 122, 255}};
    }
}

/// Per-face shade of the placeholder: a fixed key light from above and a
/// little from the east, baked into the vertex colours (rlsw has no
/// shader). The light where the body STANDS goes into Instance::tint.
[[nodiscard]] Rgba8 shade(const Rgba8& base, float factor) noexcept {
    const auto ch = [factor](std::uint8_t c) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<float>(c) * factor, 0.0F, 255.0F));
    };
    return Rgba8{ch(base.r), ch(base.g), ch(base.b), base.a};
}

void pushVertex(MeshData& mesh, const Vec3& p, const Rgba8& c) {
    mesh.positions.push_back(p.x);
    mesh.positions.push_back(p.y);
    mesh.positions.push_back(p.z);
    mesh.texcoords.push_back(0.0F);
    mesh.texcoords.push_back(0.0F);
    mesh.colours.push_back(c.r);
    mesh.colours.push_back(c.g);
    mesh.colours.push_back(c.b);
    mesh.colours.push_back(c.a);
}

/// A quad from four corners counter-clockwise as seen from outside.
void pushQuad(MeshData& mesh, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
              const Rgba8& colour) {
    const auto base = static_cast<std::uint16_t>(mesh.vertexCount());
    pushVertex(mesh, a, colour);
    pushVertex(mesh, b, colour);
    pushVertex(mesh, c, colour);
    pushVertex(mesh, d, colour);
    mesh.indices.push_back(base);
    mesh.indices.push_back(static_cast<std::uint16_t>(base + 1));
    mesh.indices.push_back(static_cast<std::uint16_t>(base + 2));
    mesh.indices.push_back(base);
    mesh.indices.push_back(static_cast<std::uint16_t>(base + 2));
    mesh.indices.push_back(static_cast<std::uint16_t>(base + 3));
}

/// A closed axis-aligned box [x0,x1] x [y0,y1] x [z0,z1], six faces, the
/// starter cube's own winding, shaded top 1.0 / north-south 0.85 / east-west
/// 0.7 / bottom 0.45.
void pushBox(MeshData& mesh, float x0, float y0, float z0, float x1, float y1, float z1,
             const Rgba8& base) {
    const Vec3 p000{x0, y0, z0}, p100{x1, y0, z0}, p010{x0, y1, z0}, p110{x1, y1, z0};
    const Vec3 p001{x0, y0, z1}, p101{x1, y0, z1}, p011{x0, y1, z1}, p111{x1, y1, z1};
    pushQuad(mesh, p011, p111, p110, p010, shade(base, 1.0F));   // +Y top
    pushQuad(mesh, p000, p100, p101, p001, shade(base, 0.45F));  // -Y bottom
    pushQuad(mesh, p001, p101, p111, p011, shade(base, 0.85F));  // +Z south
    pushQuad(mesh, p100, p000, p010, p110, shade(base, 0.85F));  // -Z north
    pushQuad(mesh, p101, p100, p110, p111, shade(base, 0.72F));  // +X east
    pushQuad(mesh, p000, p001, p011, p010, shade(base, 0.62F));  // -X west
}

/// The light where a body stands, the way the pieces compute it: ambient +
/// the lamps' POOL (lighting.hpp, THE SURFACE POOL -- the same hot core and
/// long skirt the plaster and the cobbles round the body wear), clamped
/// near 1 so a figure in a lamp pool is lit rather than blown out. Folded
/// into a tint (255 = 1.0). It was the law's own raw glow, which at a tile
/// from a lantern is nine tenths of white: a body beside a lamp at night
/// drew in its full daylight coat, the critic's note on the bodies.
[[nodiscard]] Rgba8 tintFor(const render::SkyState& sky, const render::Rgb& baked,
                            const render::Rgb& dynamic) noexcept {
    // Clamped by the brightest channel (render::clampLight): the light
    // keeps its hue at saturation.
    // A model's tint is clipped at one per channel by the draw: the clamp
    // is at one, as one colour, so the hue holds in the brightest band.
    const render::Rgb light = render::clampLight(
        render::Rgb{sky.ambient.r + std::max(baked.r, dynamic.r), sky.ambient.g + std::max(baked.g, dynamic.g),
                    sky.ambient.b + std::max(baked.b, dynamic.b)},
        1.0F);
    const auto ch = [](float l) {
        return static_cast<std::uint8_t>(std::clamp(l * 255.0F, 0.0F, 255.0F));
    };
    return Rgba8{ch(light.r), ch(light.g), ch(light.b), 255};
}

/// The pool where a body stands: the field where the scene built one, the
/// law's glow shaped by pooledGlow() where it did not, and the handful of
/// live lamps under the same shape either way.
[[nodiscard]] Rgba8 bodyTint(const render::SkyState& sky, const render::LampGlow* pool,
                             const std::map<std::uint64_t, render::Rgb>* spill,
                             const render::LampGlow& glow, const std::vector<render::Lamp>& live,
                             std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    if (pool != nullptr) {
        render::Rgb baked = pool->at(x, y, z);
        // The lamps gutter with the wind; a candle behind glass does not.
        baked = render::Rgb{baked.r * sky.haloScale, baked.g * sky.haloScale, baked.b * sky.haloScale};
        render::Rgb dyn = live.empty() ? render::Rgb{} : render::dynamicPoolAt(live, x, y, z);
        dyn = render::Rgb{dyn.r * sky.haloScale, dyn.g * sky.haloScale, dyn.b * sky.haloScale};
        if (spill != nullptr && !spill->empty()) {
            const auto found = spill->find(cellKey(x, y, z));
            if (found != spill->end()) {
                baked.r += found->second.r;
                baked.g += found->second.g;
                baked.b += found->second.b;
            }
        }
        return tintFor(sky, baked, dyn);
    }
    return tintFor(sky, render::pooledGlow(glow.at(x, y, z)),
                   live.empty() ? render::Rgb{} : render::pooledGlow(render::dynamicGlowAt(live, x, y, z)));
}

/// PHASE 15 (F3): the Outfall's people are pinned, not drawn from the ward's
/// hash or a shared licensed rig -- each is who the case says he is. The ids
/// are the dungeon cast's (9101..9104) and the hung (9111..9113). Returns
/// false for anybody else.
[[nodiscard]] bool outfallLookOf(std::int32_t id, ActorLook& look) noexcept {
    const auto pin = [&look](sim::WardType type, std::uint8_t build, std::uint8_t skin, std::uint8_t hairStyle,
                             std::uint8_t hairColour, std::uint8_t coat, std::uint8_t legs, HeadGear head,
                             CoatStyle style, std::uint8_t apron) {
        look = ActorLook{};
        look.type = static_cast<std::uint8_t>(type);
        look.build = build;
        look.skin = skin;
        look.hairStyle = hairStyle;
        look.hairColour = hairColour;
        look.coatColour = coat;
        look.legColour = legs;
        look.headGear = static_cast<std::uint8_t>(head);
        look.coatStyle = static_cast<std::uint8_t>(style);
        look.apron = apron;
    };
    switch (id) {
        // A smuggler of the Cut: shirt sleeves, a knit cap, sea-grey.
        case 9101: pin(sim::WardType::Sailor, 2, 3, 1, 2, 4, 2, HeadGear::KnitCap, CoatStyle::Shirt, 0); return true;
        // The holdout: thin, bareheaded, grey hair gone wild, a coat he's
        // slept in for a month.
        case 9102: pin(sim::WardType::Wastrel, 0, 1, 3, 7, 7, 2, HeadGear::None, CoatStyle::Coat, 0); return true;
        // The Thin Fellow in Tam Sedge's skin: a Weighhouse clerk's long
        // grey coat, pale, slight, hair kept.
        case 9103: pin(sim::WardType::Thief, 0, 0, 1, 1, 0, 2, HeadGear::None, CoatStyle::Coat, 0); return true;
        // Merle: a heavy boatman, a brimless wool cap (G1: the flat cap read
        // as a ball cap), leather apron. No Watch kettle.
        case 9104: pin(sim::WardType::Sailor, 3, 4, 0, 6, 0, 3, HeadGear::KnitCap, CoatStyle::Tunic, 1); return true;
        // The hung: a dockhand, a woman of the ward, Dray's night-watchman.
        case 9111: pin(sim::WardType::Fisher, 1, 2, 1, 2, 2, 0, HeadGear::None, CoatStyle::Shirt, 0); return true;
        case 9112:
            pin(sim::WardType::Serf, 0, 3, 2, 1, 5, 1, HeadGear::None, CoatStyle::Robe, 0);
            look.sex = 1;
            return true;
        case 9113: pin(sim::WardType::Serf, 1, 1, 1, 5, 6, 2, HeadGear::None, CoatStyle::Coat, 0); return true;
        default: return false;
    }
}

/// PHASE 15 G1: WHO THEY ARE IN THE LICENSED ART. The pinned look above is
/// only the fallback now (a build without the lot-3d characters); with them,
/// everybody under the ward wears a real rig, like the ward's own people:
/// rags for the holdout, the peasant's coat for the clerk the Thin Fellow
/// wears, the Watch's own kit on Dray's hung night-watchman. Never the
/// dockhand's bear hood. `tint` is the man's own cast over his coat (the
/// Thin Fellow's grave-cold, Merle's tar and lamp-smoke), multiplied with
/// the light. kActorRigProcedural for anybody without one (the rats).
struct OutfallRig {
    std::uint8_t rig = kActorRigProcedural;
    Rgba8 tint{255, 255, 255, 255};
    /// R3-BODIES: what he wears over the rig (actor_dress.hpp), 0 for the
    /// crowd's draw by id.
    std::uint32_t dress = 0;
};
/// R3-BODIES: a hand-made dress, packed.
[[nodiscard]] constexpr std::uint32_t castDress(std::uint8_t coat, std::uint8_t under, std::uint8_t hair,
                                                std::uint8_t skin, std::uint8_t legs, std::uint8_t girth,
                                                std::uint8_t layers) noexcept {
    ActorDress d;
    d.coat = coat;
    d.under = under;
    d.hair = hair;
    d.skin = skin;
    d.legs = legs;
    d.girth = girth;
    d.layers = layers;
    return d.key();
}
constexpr auto kCoatLayer = static_cast<std::uint8_t>(DressLayer::LongCoat);
constexpr auto kApronLayer = static_cast<std::uint8_t>(DressLayer::Apron);
constexpr auto kCapLayer = static_cast<std::uint8_t>(DressLayer::WoolCap);
[[nodiscard]] OutfallRig outfallRigOf(std::int32_t id) noexcept {
    const auto own = [](sim::WardType type) { return static_cast<std::uint8_t>(type); };
    // R3-BODIES: NO TWO OF THE CAST IN ONE SILHOUETTE. The smuggler is the
    // prisoner's sacking dyed sea-grey under a knit cap, wiry; the Thin
    // Fellow the peasant's frame cut slight, in a clerk's long grey coat to
    // the shin, pale; Merle the same frame gone heavy, an indigo tunic under
    // a leather apron, a brimless wool cap. The holdout keeps his rags, thin
    // and grey. The hung wear the ward's own colours, one each.
    switch (id) {
        case 9101:
            return {own(sim::WardType::Wastrel), Rgba8{214, 222, 236, 255}, castDress(kCoatSeaGrey, 0, 1, 7, 0, 2, kCapLayer)};
        case 9102: return {own(sim::WardType::Wastrel), Rgba8{236, 230, 214, 255}, castDress(0, 0, 6, 1, 0, 1, 0)};
        case 9103:
            return {own(sim::WardType::Serf), Rgba8{214, 220, 226, 255},
                    castDress(kCoatClerkGrey, 3, 2, 1, 2, kGirthSlight, kCoatLayer)};
        case 9104:
            return {own(sim::WardType::Serf), Rgba8{240, 222, 200, 255},
                    castDress(kCoatIndigo, 2, 6, 4, 1, kGirthHeavy, static_cast<std::uint8_t>(kApronLayer | kCapLayer))};
        case 9111: return {own(sim::WardType::Serf), Rgba8{200, 204, 200, 255}, castDress(8, 2, 3, 3, 1, 2, 0)};
        case 9112: return {kActorRigTownswoman, Rgba8{200, 204, 200, 255}, castDress(kCoatSlate, 2, 4, 2, 0, 0, 0)};
        case 9113: return {own(sim::WardType::MilitiaWatch), Rgba8{200, 204, 200, 255}, castDress(0, 0, 0, 7, 0, 3, 0)};
        default: break;
    }
    // The Old Stone's sleeve-knives (9130 + roster index): three coats, never
    // one stamped thrice.
    if (id >= 9130 && id < 9160) {
        switch (id % 3) {
            case 0: return {own(sim::WardType::Wastrel), Rgba8{220, 214, 204, 255}};
            case 1: return {kActorRigTownswoman, Rgba8{214, 210, 206, 255}};
            default: return {own(sim::WardType::Serf), Rgba8{206, 206, 214, 255}};
        }
    }
    return {};
}

[[nodiscard]] Rgba8 tintTimes(const Rgba8& a, const Rgba8& b) noexcept {
    const auto ch = [](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>((static_cast<unsigned>(x) * y + 127U) / 255U);
    };
    return Rgba8{ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), a.a};
}

/// PHASE 15 G1: TAM SEDGE'S SKIN, SHED. Not a body: a man-shaped sheet of
/// sallow hide lying in folds on the boards, the arms empty sleeves, the
/// legs empty, split down the back where he came out of it, and where the
/// face was a slack dark hole. A heightfield over a silhouette, in tiles,
/// head to the north (-Z) at the origin's feet-end... the origin is its
/// middle. Vertex colours only; the light multiplies in.
MeshData buildShedSkin() {
    MeshData mesh;
    mesh.id = kShedSkinMeshId;
    mesh.version = 1;
    const auto segDist = [](float px, float pz, float ax, float az, float bx, float bz) {
        const float vx = bx - ax;
        const float vz = bz - az;
        const float t = std::clamp(((px - ax) * vx + (pz - az) * vz) / (vx * vx + vz * vz), 0.0F, 1.0F);
        const float dx = px - (ax + vx * t);
        const float dz = pz - (az + vz * t);
        return std::sqrt(dx * dx + dz * dz);
    };
    const auto ellipse = [](float px, float pz, float cx, float cz, float rx, float rz) {
        const float dx = (px - cx) / rx;
        const float dz = (pz - cz) / rz;
        return dx * dx + dz * dz;
    };
    // How far inside the hide a point is (> 0 inside, in tiles), and which
    // part of it: 0 trunk, 1 head-bag, 2 sleeve, 3 leg.
    struct Inside {
        float depth;
        int part;
    };
    const auto inside = [&](float x, float z) {
        Inside best{-1.0F, 0};
        const auto take = [&best](float depth, int part) {
            if (depth > best.depth) {
                best = Inside{depth, part};
            }
        };
        // The trunk, slack and wider at the shoulders than a man.
        const float across = 0.25F - 0.04F * (z + 0.5F) - std::fabs(x - 0.02F * std::sin(z * 6.0F));
        take(std::min(across, std::min(z + 0.56F, 0.16F - z)), 0);
        // The head, an empty bag folded over to one side.
        take((1.0F - ellipse(x, z, 0.07F, -0.70F, 0.15F, 0.13F)) * 0.1F, 1);
        // The sleeves: one flung up past the head, one down by the side.
        take(0.075F - segDist(x, z, -0.2F, -0.48F, -0.46F, -0.80F), 2);
        take(0.075F - segDist(x, z, 0.21F, -0.46F, 0.50F, -0.04F), 2);
        take(0.06F - segDist(x, z, -0.46F, -0.80F, -0.52F, -0.92F), 2);  // the empty hand
        take(0.06F - segDist(x, z, 0.50F, -0.04F, 0.58F, 0.06F), 2);
        // The legs, crossed at the knee where they fell.
        take(0.085F - segDist(x, z, -0.10F, 0.10F, 0.02F, 0.52F), 3);
        take(0.075F - segDist(x, z, 0.02F, 0.52F, -0.16F, 0.86F), 3);
        take(0.085F - segDist(x, z, 0.11F, 0.10F, 0.24F, 0.80F), 3);
        return best;
    };
    // Sallow, waxy, a shade under the boards' own light; the folds a
    // little darker, blended corner to corner so it reads as slack hide and
    // not a chequer.
    const Rgba8 hide{150, 136, 114, 255};
    const Rgba8 crease{92, 80, 66, 255};
    const Rgba8 under{78, 40, 36, 255};  // the inside of the hide, at the split
    const Rgba8 hole{18, 14, 12, 255};   // where the face was
    constexpr float kStep = 0.025F;
    constexpr int kCols = 48;  // x: -0.6 .. 0.6
    constexpr int kRows = 80;  // z: -1.0 .. 1.0
    const auto foldAt = [](float x, float z) {
        const float f = std::sin(x * 21.0F + z * 7.0F) * std::sin(z * 15.0F - x * 6.0F);
        return f * f;
    };
    const auto height = [&](float x, float z, const Inside& in) {
        // Flat, with the slack of an empty thing: low ridges where it
        // folded, a little loft at the rims where the hide doubles over.
        const float rim = std::clamp(1.0F - in.depth / 0.05F, 0.0F, 1.0F);
        return 0.012F + 0.022F * foldAt(x, z) + 0.018F * rim;
    };
    const auto mix = [](const Rgba8& a, const Rgba8& b, float t) {
        const auto ch = [t](std::uint8_t p, std::uint8_t q) {
            return static_cast<std::uint8_t>(static_cast<float>(p) + (static_cast<float>(q) - static_cast<float>(p)) * t);
        };
        return Rgba8{ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), 255};
    };
    for (int r = 0; r < kRows; ++r) {
        for (int c = 0; c < kCols; ++c) {
            const float x0 = -0.6F + static_cast<float>(c) * kStep;
            const float z0 = -1.0F + static_cast<float>(r) * kStep;
            const float cx = x0 + kStep * 0.5F;
            const float cz = z0 + kStep * 0.5F;
            const Inside in = inside(cx, cz);
            if (in.depth <= 0.0F) {
                continue;
            }
            // Split down the back, the hide gaping on its red underside.
            const bool split = in.part == 0 && std::fabs(cx - 0.03F * std::sin(cz * 9.0F)) < 0.022F &&
                               cz > -0.54F && cz < 0.12F;
            // No face: the head-bag's mouth, slack and dark.
            const bool mouth = in.part == 1 && ellipse(cx, cz, 0.09F, -0.74F, 0.07F, 0.05F) < 1.0F;
            // The cuffs and the ankles, open.
            const bool cuff = (in.part == 2 || in.part == 3) && in.depth < 0.03F &&
                              (cz < -0.86F || (cx > 0.52F && cz > 0.0F) || cz > 0.80F);
            const auto colourAt = [&](float x, float z) {
                if (mouth || cuff) {
                    return hole;
                }
                if (split) {
                    return under;
                }
                return mix(hide, crease, std::clamp(foldAt(x, z) * 1.6F - 0.2F, 0.0F, 1.0F));
            };
            const float xs[4] = {x0, x0 + kStep, x0 + kStep, x0};
            const float zs[4] = {z0 + kStep, z0 + kStep, z0, z0};
            const auto base = static_cast<std::uint16_t>(mesh.vertexCount());
            for (int k = 0; k < 4; ++k) {
                const float y = height(xs[k], zs[k], in);
                pushVertex(mesh, Vec3{xs[k], y, zs[k]}, colourAt(xs[k], zs[k]));
                const float e = 0.01F;
                const float nx = -(height(xs[k] + e, zs[k], in) - height(xs[k] - e, zs[k], in)) / (2.0F * e);
                const float nz = -(height(xs[k], zs[k] + e, in) - height(xs[k], zs[k] - e, in)) / (2.0F * e);
                const float len = std::sqrt(nx * nx + 1.0F + nz * nz);
                mesh.normals.push_back(nx / len);
                mesh.normals.push_back(1.0F / len);
                mesh.normals.push_back(nz / len);
            }
            // Facing up: CCW seen from above (+Y), the box top's own order.
            for (const int k : {0, 1, 2, 0, 2, 3}) {
                mesh.indices.push_back(static_cast<std::uint16_t>(base + k));
            }
        }
    }
    return mesh;
}

/// PHASE 6: a person is drawn as the procedural figure of their look -- the
/// rest mesh for the look's key, at the kind's height and the id's own jitter.
/// A beast keeps its box.
void dressBody(ActorInstance& body, sim::WardType type, std::int32_t id, std::string_view name) {
    if (!sim::isPerson(type)) {
        return;
    }
    const ActorLook look = actorLookFor(type, id, actorFemale(type, id, name));
    body.lookKey = look.key();
    body.instance.meshId = figureMeshId(look);
    body.instance.scale = actorInstanceScale(type) * actorHeightJitter(id);
    // R3-BODIES: what the licensed body wears -- the crowd's by its id, so
    // no two women of the street come out of one bolt of cloth.
    body.dressKey = actorDressFor(body.rig, id, name);
}

[[nodiscard]] float yawOf(sim::Angle facing) noexcept {
    // BAM 0 is north, increasing clockwise (sim/angle.hpp) -- the scene's
    // own convention, so this is a scale and nothing else.
    return static_cast<float>(facing) * (2.0F * kPi / 65536.0F);
}

[[nodiscard]] float planarDistance(const render::Camera& view, float px, float py) noexcept {
    const float dx = px - view.x;
    const float dy = py - view.y;
    return std::sqrt(dx * dx + dy * dy);
}

/// PHASE 15 (F3): NO TWINS UP CLOSE. A licensed rig is one model in one coat,
/// so two townswomen of the same file in the near view read as one woman
/// stamped twice -- three in a row at the Tarwalk corner, Brann and his
/// double in the shop. Up close, where a face and a coat resolve (in the
/// eye's horizontal view and within kTwinNearEye), each file is worn ONCE:
/// the first body in emission order (the sim's own) keeps it, and every
/// later one goes back to the procedural figure of its own look, which
/// dressBody already gave it. Past that range, out of view, on the frame's
/// edge, on another floor or behind a wall (the sim's own lineOfSight),
/// nothing is touched -- a twin you can't see both halves of isn't a twin.
[[nodiscard]] bool inEyeView(const sim::TileQuery& tiles, const render::Camera& eye, std::int32_t band,
                             const Vec3& at) noexcept {
    if (std::fabs(at.y - render::bandSurface(band)) > 0.5F ||
        !tiles.lineOfSight(static_cast<std::int32_t>(std::floor(eye.x)), static_cast<std::int32_t>(std::floor(eye.y)),
                           static_cast<std::int32_t>(std::floor(at.x)), static_cast<std::int32_t>(std::floor(at.z)),
                           band)) {
        return false;
    }
    const float ex = at.x - eye.x;
    const float ey = at.z - eye.y;
    constexpr float kTwinNearEye = 10.0F;
    const float along = ex * std::sin(eye.yaw) - ey * std::cos(eye.yaw);
    const float across = ex * std::cos(eye.yaw) + ey * std::sin(eye.yaw);
    // Well inside the frame, not on its edge: a shoulder cut by the border
    // isn't a face anybody compares.
    constexpr float kTwinFrame = 0.8F;
    return along > 0.0F && along < kTwinNearEye && std::fabs(across) <= along * eye.hfovTan * kTwinFrame;
}

/// PHASE 15 G1: A TWIN TAKES ANOTHER LICENSED COAT BEFORE THE PLACEHOLDER.
/// The procedural figures beside a licensed one read as two mannequins from
/// one mould (the Tarwalk talk frame: a green pair at the wall), so a man
/// whose file is already worn in view tries the ward's other men's files --
/// the peasant's, the prisoner's rags, the quay's preset -- and only when
/// every one of them is in view too goes back to his own figure. The women
/// have one file, so a second woman still takes hers.
[[nodiscard]] std::uint8_t otherCoat(const sim::TileQuery& tiles, const render::Camera& eye, std::int32_t band,
                                     const std::vector<ActorInstance>& out, std::size_t before,
                                     std::uint8_t worn) {
    static constexpr sim::WardType kMen[] = {sim::WardType::Serf, sim::WardType::Wastrel, sim::WardType::Sailor};
    const std::string_view wornFile = actorRigFile(worn);
    if (wornFile == "townswoman.glb" || wornFile == "watchman.glb") {
        return kActorRigProcedural;
    }
    for (const sim::WardType coat : kMen) {
        const auto rig = static_cast<std::uint8_t>(coat);
        const std::string_view file = actorRigFile(rig);
        if (file == wornFile) {
            continue;
        }
        bool taken = false;
        for (std::size_t j = 0; j < before && !taken; ++j) {
            const ActorInstance& earlier = out[j];
            taken = earlier.rig < kActorRigCount && earlier.skinned && actorRigFile(earlier.rig) == file &&
                    std::fabs(earlier.instance.position.y - out[before].instance.position.y) < 1.0F &&
                    inEyeView(tiles, eye, band, earlier.instance.position);
        }
        if (!taken) {
            return rig;
        }
    }
    return kActorRigProcedural;
}

void uncloneNeighbours(const sim::TileQuery& tiles, const render::Camera& eye, std::int32_t band,
                       std::vector<ActorInstance>& out) {
    for (std::size_t i = 1; i < out.size(); ++i) {
        ActorInstance& later = out[i];
        if (later.rig >= kActorRigCount || !later.skinned || later.lookKey == 0U ||
            !inEyeView(tiles, eye, band, later.instance.position)) {
            continue;
        }
        for (std::size_t j = 0; j < i; ++j) {
            const ActorInstance& earlier = out[j];
            // By FILE, not rig index: a sailor, a fisher and a carter all
            // wear dockhand.glb.
            // R3-BODIES: and by dress -- the same peasant in another coat,
            // another girth and another head of hair is another man.
            if (earlier.rig >= kActorRigCount || !earlier.skinned ||
                actorRigFile(earlier.rig) != actorRigFile(later.rig) || earlier.dressKey != later.dressKey) {
                continue;
            }
            if (std::fabs(earlier.instance.position.y - later.instance.position.y) < 1.0F &&
                inEyeView(tiles, eye, band, earlier.instance.position)) {
                later.rig = otherCoat(tiles, eye, band, out, i, later.rig);
                break;
            }
        }
    }
}

}  // namespace

std::string_view actorRigFile(std::uint8_t rig) noexcept {
    if (rig >= kActorRigCount) {
        return {};
    }
    // The variant looks first: no WardType has these values.
    if (rig == kActorRigTownswoman) {
        // The Generic peasant woman: the other half of the working ward.
        return "townswoman.glb";
    }
    switch (static_cast<sim::WardType>(rig)) {
        // The Knights soldier: helmet and blue. The bouncer borrows it too.
        // (knight.glb is exported and unmapped: the sim has no Watch rank.)
        case sim::WardType::MilitiaWatch:
            return "watchman.glb";
        // The FantasyHero preset: the working quay's own build.
        case sim::WardType::Sailor:
        case sim::WardType::Fisher:
        case sim::WardType::Carter:
            return "dockhand.glb";
        // The Generic prisoner: rags for the ward's poor and its thieves.
        case sim::WardType::Wastrel:
        case sim::WardType::Thief:
            return "wastrel.glb";
        // The Generic peasant: everybody else who walks on two legs. The
        // clergy too, until a robed preset is exported (none is).
        case sim::WardType::Serf:
        case sim::WardType::Shopkeeper:
        case sim::WardType::Urchin:
        case sim::WardType::PriestOfTheFlame:
        case sim::WardType::DiscipleOfTheFlame:
        case sim::WardType::AnimalKeeper:
            return "townsman.glb";
        // No beast rig has been exported; the placeholder stands.
        case sim::WardType::Dog:
        case sim::WardType::Stray:
        case sim::WardType::Cat:
        case sim::WardType::Mouse:
        default:
            return {};
    }
}

namespace {

/// The women's and the men's given names of content/raws/names/names.json
/// (the serf, shopkeeper, wastrel and disciple pools, as anybody reads
/// them), the Gull's roster and the Forty of notables.json, plus the titles
/// a notable carries that say it for them. Sorted once, searched by word.
/// A pool name that reads neither way (Wenn, Joss, the animal keepers'
/// Drover and Fodder, most wastrel nicknames) is on neither list.
constexpr std::string_view kWomensWords[] = {
    "Aldis",    "Annis",    "Berta",    "Bettrys",  "Birdie",   "Bodil",     "Brigga",   "Ceffa",
    "Cressida", "Dagny",    "Dessa",    "Ditta",    "Ebba",     "Edda",      "Elsba",    "Elspet",
    "Emmeline", "Frieda",   "Gerta",    "Grandmother", "Grette", "Haddie",   "Hedda",    "Herdis",
    "Hestia",   "Ilsa",     "Inka",     "Isolde",   "Jessa",    "Jocosa",    "Katrin",   "Kessa",
    "Lavinia",  "Lisbet",   "Mabet",    "Mag",      "Maren",    "Marta",     "Mirabel",  "Mistress",
    "Moll",     "Mother",   "Nedda",    "Nessa",    "Odalys",   "Odda",      "Odile",    "Onna",
    "Pernilla", "Petra",    "Quenna",   "Redda",    "Rilla",    "Rosamund",  "Sabeth",   "Salla",
    "Sanna",    "Sella",    "Sethra",   "Sigga",    "Tama",     "Ulla",      "Ulrika",   "Unna",
    "Ursel",    "Ursuline", "Vanna",    "Vespera",  "Vetta",    "Wendeline", "Widow",    "Willa",
    "Winnifred", "Withy",   "Yette",    "Yseult",   "Ysolt",
};
constexpr std::string_view kMensWords[] = {
    "Adric",    "Aldous",   "Ambrus",   "Ansgar",   "Arno",     "Askel",     "Askold",   "Baker",
    "Benedar",  "Berthold", "Bondsman", "Brakk",    "Bram",     "Brann",     "Bront",    "Calixt",
    "Captain",  "Carter",   "Casker",   "Caspar",   "Cathal",   "Cobb",      "Colm",     "Cooper",
    "Cort",     "Corvin",   "Crell",    "Cull",     "Cutter",   "Dain",      "Delvin",   "Demetrian",
    "Dormund",  "Dovric",   "Dray",     "Elior",    "Evrard",   "Ewald",     "Falk",     "Farold",
    "Father",   "Fenner",   "Fenwick",  "Ferrin",   "Finch",    "Fintan",    "Flint",    "Folke",
    "Foreman",  "Garrin",   "Godric",   "Goodman",  "Gorm",     "Gregor",    "Grieve",   "Haldan",
    "Halvor",   "Harl",     "Hask",     "Hobb",     "Hobbin",   "Hyacinth",  "Ingmar",   "Innocens",
    "Ivo",      "Jarrick",  "Jek",      "Jerome",   "Jorun",    "Jorvath",   "Kettil",   "Kled",
    "Kort",     "Kyrill",   "Leofric",  "Lom",      "Luff",     "Lunt",      "Mace",     "Malachy",
    "Marek",    "Master",   "Merle",    "Mordo",    "Neddry",   "Nils",      "Norrick",  "Norvin",
    "Ondrey",   "Orin",     "Osric",    "Oswin",    "Ottavan",  "Ottmar",    "Ox",       "Perrin",
    "Pettar",   "Piet",     "Pike",     "Quarrel",  "Quintus",  "Ragvald",   "Ranulf",   "Rasp",
    "Rolf",     "Sergeant", "Slavik",   "Squall",   "Stannic",  "Sten",      "Tancred",  "Tarl",
    "Tarn",     "Theodric", "Tobbin",   "Tolley",   "Tolliver", "Torvald",   "Ulf",      "Ulfric",
    "Ulwer",    "Valdo",    "Varn",     "Varric",   "Venn",     "Vess",      "Vetch",    "Vidar",
    "Vinzenz",  "Watchman", "Wick",     "Wilm",     "Wold",     "Wull",      "Yarrow",   "Yohan",
    "Yorrel",
};

[[nodiscard]] bool listed(const std::string_view* words, std::size_t count,
                          std::string_view word) noexcept {
    // Sorted in the source; a binary search per word.
    std::size_t lo = 0;
    std::size_t hi = count;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (words[mid] < word) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo < count && words[lo] == word;
}

}  // namespace

int actorNameSays(std::string_view name) noexcept {
    std::size_t at = 0;
    while (at < name.size()) {
        std::size_t end = name.find(' ', at);
        if (end == std::string_view::npos) {
            end = name.size();
        }
        const std::string_view word = name.substr(at, end - at);
        if (!word.empty()) {
            if (listed(kWomensWords, sizeof(kWomensWords) / sizeof(kWomensWords[0]), word)) {
                return 1;
            }
            if (listed(kMensWords, sizeof(kMensWords) / sizeof(kMensWords[0]), word)) {
                return -1;
            }
        }
        at = end + 1;
    }
    return 0;
}

std::uint8_t actorRigFor(sim::WardType type, std::int32_t actorId, std::string_view name) noexcept {
    if (!actorKindSplits(type)) {
        return actorRigOf(type);
    }
    const int says = actorNameSays(name);
    if (says > 0) {
        return kActorRigTownswoman;
    }
    if (says < 0) {
        return actorRigOf(type);
    }
    return actorRigFor(type, actorId);
}

std::uint32_t actorDressFor(std::uint8_t rig, std::int32_t actorId, std::string_view name) noexcept {
    const std::string_view file = actorRigFile(rig);
    if (file.empty()) {
        return 0U;
    }
    // Brann the chandler: broad behind his counter, a moss-green coat over
    // linen, no apron (Merle's is leather and Merle's alone), no cap. Never
    // the clerk's long coat or the boatman's bulk.
    if (file == "townsman.glb" && name.size() >= 5 && name.substr(0, 5) == "Brann" &&
        (name.size() == 5 || name[5] == ' ')) {
        ActorDress d;
        d.coat = 5;
        d.under = 1;
        d.hair = 3;
        d.skin = 2;
        d.legs = 1;
        d.girth = kGirthBroad;
        return d.key();
    }
    return actorCrowdDress(file, actorId).key();
}

void keepBodiesOffTheEye(std::vector<ActorInstance>& actors, const render::Camera& eye) {
    for (ActorInstance& body : actors) {
        if (body.instance.meshId == kShedSkinMeshId || body.clip == ActorClip::Death ||
            body.clip == ActorClip::Recover) {
            continue;  // on the floor, not standing in the eye
        }
        Vec3& at = body.instance.position;
        const float below = eye.z - at.y;
        if (below < 0.0F || below > kPersonHeightTiles * 1.2F) {
            continue;  // another floor
        }
        const float dx = at.x - eye.x;
        const float dz = at.z - eye.y;
        const float across = std::sqrt(dx * dx + dz * dz);
        const bool calm = body.clip == ActorClip::Idle || body.clip == ActorClip::Walk;
        const float clearance = calm ? kBodyEyeClearance : kFighterEyeClearance;
        if (across >= clearance) {
            continue;
        }
        float ux = std::sin(eye.yaw);
        float uz = -std::cos(eye.yaw);
        if (across > 1.0e-3F) {
            ux = dx / across;
            uz = dz / across;
        }
        at.x = eye.x + ux * clearance;
        at.z = eye.y + uz * clearance;
    }
}

std::vector<ActorInstance> castLineup(const render::Camera& eye, float surfaceY, float depth) {
    struct Man {
        sim::WardType type;
        std::int32_t id;
        std::string_view name;
    };
    constexpr Man kCast[] = {{sim::WardType::Shopkeeper, 7001, "Brann"},
                             {sim::WardType::Sailor, 9101, "SMUGGLER"},
                             {sim::WardType::Thief, 9103, "THE THIN FELLOW"},
                             {sim::WardType::Sailor, 9104, "MERLE"}};
    constexpr std::size_t kCount = sizeof(kCast) / sizeof(kCast[0]);
    const float fx = std::sin(eye.yaw);
    const float fy = -std::cos(eye.yaw);
    const float rx = std::cos(eye.yaw);
    const float ry = std::sin(eye.yaw);
    const float spacing = depth > 6.0F ? 1.6F : 1.1F;
    std::vector<ActorInstance> out;
    for (std::size_t i = 0; i < kCount; ++i) {
        const Man& man = kCast[i];
        const float across = (static_cast<float>(i) - static_cast<float>(kCount - 1) * 0.5F) * spacing;
        ActorInstance body;
        body.rig = actorRigFor(man.type, man.id, man.name);
        body.instance.meshId = actorRigMeshId(actorRigOf(man.type));
        body.instance.position = toScene(eye.x + fx * depth + rx * across, eye.y + fy * depth + ry * across, surfaceY);
        body.instance.yaw = eye.yaw + kPi;
        dressBody(body, man.type, man.id, man.name);
        const OutfallRig licensed = outfallRigOf(man.id);
        body.instance.tint = licensed.tint;
        if (licensed.rig != kActorRigProcedural) {
            body.rig = licensed.rig;
            body.dressKey = licensed.dress;
        }
        body.clip = ActorClip::Idle;
        body.clipFrame = 30U;
        body.skinned = true;
        out.push_back(body);
    }
    return out;
}

bool actorFemale(sim::WardType type, std::int32_t actorId, std::string_view name) noexcept {
    if (!sim::isPerson(type)) {
        return false;
    }
    const int says = actorNameSays(name);
    if (says != 0) {
        return says > 0;
    }
    if (actorKindSplits(type)) {
        return (actorLookDraw(actorId) & 1U) != 0U;
    }
    switch (type) {
        case sim::WardType::Wastrel:
        case sim::WardType::Thief:
        case sim::WardType::DiscipleOfTheFlame:
            return (actorLookDraw(actorId) & 1U) != 0U;
        default:
            return false;
    }
}

float actorInstanceScale(sim::WardType type) noexcept {
    if (!sim::isPerson(type)) {
        return 1.0F;
    }
    return render::figureScaleOf(type).heightTiles / kPersonHeightTiles;
}

std::string_view actorClipName(ActorClip clip) noexcept {
    switch (clip) {
        case ActorClip::Idle: return "idle";
        case ActorClip::Walk: return "walk";
        case ActorClip::PunchLeft: return "punch_l";
        case ActorClip::PunchRight: return "punch_r";
        case ActorClip::Block: return "block";
        case ActorClip::Hit: return "hit";
        case ActorClip::Recover: return "recover";
        case ActorClip::Death: return "death";
        case ActorClip::Talk: return "talk";
    }
    return "idle";
}

ActorClip clipForActivity(sim::Activity activity, std::int32_t swingSeq) noexcept {
    switch (activity) {
        case sim::Activity::Walking:
            return ActorClip::Walk;
        case sim::Activity::Brawling:
        case sim::Activity::Ejecting:
            return (swingSeq & 1) == 0 ? ActorClip::PunchRight : ActorClip::PunchLeft;
        case sim::Activity::Downed:
            return ActorClip::Recover;
        case sim::Activity::Dead:
            return ActorClip::Death;
        case sim::Activity::Away:
        case sim::Activity::Working:
        case sim::Activity::Drinking:
        case sim::Activity::Watching:
        case sim::Activity::Warning:
        default:
            return ActorClip::Idle;
    }
}

MeshData buildActorPlaceholder(std::uint8_t kind) {
    MeshData mesh;
    mesh.id = actorRigMeshId(kind);
    mesh.version = 1;
    const auto type = static_cast<sim::WardType>(kind < kActorKindCount ? kind : 0);
    const Palette palette = paletteOf(type);
    const render::FigureScale figure = render::figureScaleOf(type);
    if (sim::isPerson(type)) {
        // The reference person, 1.875 tall; the instance scales it to the
        // type. Width is the figure table's shoulder width at that height.
        const float h = kPersonHeightTiles;
        const float w = figure.widthTiles * (kPersonHeightTiles / figure.heightTiles);
        const float legTop = h * 0.47F;
        const float torsoTop = h * 0.82F;
        const float headTop = h;
        const float depth = w * 0.5F;
        // Legs: two, so a walker has a gap of daylight between them.
        const float legW = w * 0.22F;
        pushBox(mesh, -w * 0.28F - legW * 0.5F, 0.0F, -depth * 0.4F, -w * 0.28F + legW * 0.5F,
                legTop, depth * 0.4F, palette.legs);
        pushBox(mesh, w * 0.28F - legW * 0.5F, 0.0F, -depth * 0.4F, w * 0.28F + legW * 0.5F,
                legTop, depth * 0.4F, palette.legs);
        // Torso.
        pushBox(mesh, -w * 0.5F, legTop, -depth * 0.5F, w * 0.5F, torsoTop, depth * 0.5F,
                palette.coat);
        // Head.
        const float headW = w * 0.42F;
        pushBox(mesh, -headW * 0.5F, torsoTop, -headW * 0.5F, headW * 0.5F, headTop,
                headW * 0.5F, palette.skin);
        // The nose: a block on the -Z face of the head. This is the facing
        // marker -- what a case checks sits in FRONT of the body.
        const float noseW = headW * 0.3F;
        pushBox(mesh, -noseW * 0.5F, torsoTop + (headTop - torsoTop) * 0.35F,
                -headW * 0.5F - noseW * 0.8F, noseW * 0.5F,
                torsoTop + (headTop - torsoTop) * 0.6F, -headW * 0.5F, shade(palette.skin, 0.8F));
    } else {
        // A beast: a body long along Z with the head forward (-Z), at its
        // own size (no glb to scale against).
        const float h = figure.heightTiles;
        const float length = figure.widthTiles;
        const float w = length * 0.36F;
        const float legTop = h * 0.4F;
        const float legW = w * 0.3F;
        for (const float sx : {-1.0F, 1.0F}) {
            for (const float sz : {-1.0F, 1.0F}) {
                const float cx = sx * (w * 0.5F - legW * 0.5F);
                const float cz = sz * (length * 0.32F);
                pushBox(mesh, cx - legW * 0.5F, 0.0F, cz - legW * 0.5F, cx + legW * 0.5F, legTop,
                        cz + legW * 0.5F, palette.legs);
            }
        }
        pushBox(mesh, -w * 0.5F, legTop, -length * 0.42F, w * 0.5F, h * 0.85F, length * 0.42F,
                palette.coat);
        const float headW = w * 0.8F;
        pushBox(mesh, -headW * 0.5F, h * 0.55F, -length * 0.5F - headW * 0.6F, headW * 0.5F, h,
                -length * 0.42F + headW * 0.1F, palette.skin);
    }
    return mesh;
}

void putActorFigures(SceneDescription& scene, const std::vector<ActorInstance>& actors) {
    for (const ActorInstance& body : actors) {
        if (body.instance.meshId == kShedSkinMeshId) {
            const MeshData* present = scene.findMesh(kShedSkinMeshId);
            if (present == nullptr || present->version != 1) {
                scene.putMesh(buildShedSkin());
            }
            continue;
        }
        if (isFigureMeshId(body.instance.meshId)) {
            const ActorLook look = ActorLook::fromKey(body.lookKey);
            const bool far = isFarFigureMeshId(body.instance.meshId);
            putFigure(scene, look, far);
            // PHASE 9: what the body wears over its clothes, only where it
            // wears anything -- a bare crowd puts exactly the meshes it did.
            if (body.gearKey != 0U) {
                putFigureKit(scene, look, GearLook::fromKey(body.gearKey), far);
            }
        }
    }
}

void dressInGear(ActorInstance& body, const ActorLook& look, const GearLook& gear, bool far) {
    const ActorLook dressed = dressedLook(look, gear);
    body.lookKey = dressed.key();
    body.gearKey = gear.key();
    body.instance.meshId = far ? figureFarMeshId(dressed) : figureMeshId(dressed);
}

bool playerFigureSpot(const sim::TileQuery& tiles, const render::Camera& eye, std::int32_t band, float& px,
                      float& py) {
    // The --sheet rows' own frame: forward is (sin yaw, -cos yaw) in tiles,
    // right is (cos yaw, sin yaw).
    const float fx = std::sin(eye.yaw);
    const float fy = -std::cos(eye.yaw);
    const float rx = std::cos(eye.yaw);
    const float ry = std::sin(eye.yaw);
    const auto tileOf = [](float v) { return static_cast<std::int32_t>(std::floor(v)); };
    const std::int32_t eyeX = tileOf(eye.x);
    const std::int32_t eyeY = tileOf(eye.y);
    // Never nearer than about three tiles: at the default ninety-degree view
    // and the eye's height, nearer puts the boots under the frame.
    constexpr float kDepths[] = {kPlayerFigureDistance, 4.0F, 4.4F, 3.2F};
    constexpr float kSides[] = {0.0F, -1.0F, 1.0F};
    for (const float side : kSides) {
        for (const float depth : kDepths) {
            const float wx = eye.x + fx * depth + rx * side;
            const float wy = eye.y + fy * depth + ry * side;
            const std::int32_t x = tileOf(wx);
            const std::int32_t y = tileOf(wy);
            if ((x == eyeX && y == eyeY) || !tiles.inBounds(x, y, band) || !tiles.standable(x, y, band) ||
                !tiles.lineOfSight(eyeX, eyeY, x, y, band)) {
                continue;
            }
            // On the ray itself (inside the standable tile), so the framing is
            // the distance asked for and not a tile-centre rounding of it.
            px = wx;
            py = wy;
            return true;
        }
    }
    return false;
}

void clearSheetStage(std::vector<ActorInstance>& actors, const render::Camera& eye, float px, float py) {
    const float lx = px - eye.x;
    const float ly = py - eye.y;
    const float reach = std::sqrt(lx * lx + ly * ly);
    const auto crowded = [&](const ActorInstance& body) {
        // Scene x is east, z is south: the tile plane's own (x, y).
        const float bx = body.instance.position.x;
        const float by = body.instance.position.z;
        const float fx = bx - px;
        const float fy = by - py;
        if (fx * fx + fy * fy < kStageFigureClear * kStageFigureClear) {
            return true;
        }
        const float ex = bx - eye.x;
        const float ey = by - eye.y;
        if (ex * ex + ey * ey < kStageEyeClear * kStageEyeClear) {
            return true;
        }
        if (reach > 0.01F) {
            const float along = (ex * lx + ey * ly) / reach;
            const float across = std::fabs(ex * ly - ey * lx) / reach;
            if (along > 0.0F && along < reach && across < kStageLane) {
                return true;
            }
        }
        return false;
    };
    actors.erase(std::remove_if(actors.begin(), actors.end(), crowded), actors.end());
}

ActorInstance playerFigureInstance(const render::Camera& eye, float px, float py, float surfaceY,
                                   const GearLook& gear, float orbitDegrees) {
    ActorInstance body;
    body.rig = kActorRigProcedural;
    body.instance.position = toScene(px, py, surfaceY);
    // Facing the eye -- the yaw whose forward (sin, -cos) runs to it -- and
    // turned to its own right by the three-quarter, the shield arm forward.
    // An orbit of the eye round him is the figure turned back by as much.
    body.instance.yaw = std::atan2(eye.x - px, -(eye.y - py)) + kPlayerFigureThreeQuarter -
                        orbitDegrees * (3.14159265F / 180.0F);
    body.instance.scale = actorInstanceScale(sim::WardType::Sailor);
    body.instance.tint = Rgba8{255, 255, 255, 255};
    dressInGear(body, playerFigureLook(), gear, false);
    body.skinned = true;
    body.clip = ActorClip::Idle;
    // Standing as a man stands with what he carries (figure.hpp, the armed
    // stance); bare-handed, the frame is the plain 30 it always was.
    body.clipFrame = figureStanceFrame(30U, figureStanceOf(gear));
    return body;
}

void putActorRigs(SceneDescription& scene) {
    for (std::uint32_t kind = 0; kind < kActorKindCount; ++kind) {
        const MeshData* present = scene.findMesh(actorRigMeshId(kind));
        if (present != nullptr && present->version == 1) {
            continue;
        }
        scene.putMesh(buildActorPlaceholder(static_cast<std::uint8_t>(kind)));
    }
}

namespace {

/// PHASE 9 ROUND 3, THE GEAR STAGE (SessionConfig::clearStage): the crowd
/// held off the lens of a composed gear frame -- clearSheetStage's own
/// eye-and-lane test, for a frame with no figure in it. Nobody within
/// kGearStageEyeClear of the eye (at three tiles a body still fills a third
/// of the ninety-degree frame and stands over the hands), and nobody ahead
/// of it within kStageLane of the look, short of `laneLength` -- the man on
/// the crosshair, or kGearStageLaneDefault of near street when there is none.
constexpr float kGearStageEyeClear = 3.0F;
constexpr float kGearStageLaneDefault = 4.4F;
/// The frame-edge test's reach and a body's half-breadth with its arms, in
/// tiles.
constexpr float kGearStageEdgeNear = 7.0F;
constexpr float kGearStageShoulder = 0.45F;

/// What the frame is of: the Gull's body nearest down the look within
/// kGearStageSubjectAcross of its line (the man on the crosshair -- the sim's
/// own sightline is the swing's and private to it, so the eye's line is read
/// here, render-side) and everybody in the fight -- never culled -- and how
/// far down the look the lane runs before it reaches him.
constexpr float kGearStageSubjectAcross = 0.6F;
/// A fight's reach and a stride: further down the look nobody is the frame's
/// subject, and the lane keeps its default length.
constexpr float kGearStageSubjectAlong = 3.0F;

struct GearStage {
    bool on = false;
    std::vector<std::int32_t> keep;
    float laneLength = kGearStageLaneDefault;
};

[[nodiscard]] GearStage gearStageOf(const render::Session& session, const render::Camera& view) {
    GearStage stage;
    stage.on = session.config().clearStage;
    if (!stage.on) {
        return stage;
    }
    const sim::Tavern& tavern = session.tavern();
    for (const sim::Fighter& fighter : tavern.currentFight()) {
        stage.keep.push_back(fighter.actorId);
    }
    const float fx = std::sin(view.yaw);
    const float fy = -std::cos(view.yaw);
    float nearest = -1.0F;
    std::int32_t subject = -1;
    for (const sim::Actor& actor : tavern.actors()) {
        if (!actor.present()) {
            continue;
        }
        const float ex = static_cast<float>(actor.x()) / 256.0F - view.x;
        const float ey = static_cast<float>(actor.y()) / 256.0F - view.y;
        const float along = ex * fx + ey * fy;
        const float across = std::fabs(ex * fy - ey * fx);
        if (along > 0.0F && along < kGearStageSubjectAlong && across < kGearStageSubjectAcross &&
            (subject < 0 || along < nearest)) {
            nearest = along;
            subject = actor.id();
        }
    }
    if (subject >= 0) {
        stage.keep.push_back(subject);
        // Stopped half a tile short of him, so his own shoulders are not
        // the lane's.
        stage.laneLength = std::max(0.0F, nearest - 0.5F);
    }
    return stage;
}

[[nodiscard]] bool offGearStage(const GearStage& stage, const render::Camera& eye, float px,
                                float py) noexcept {
    if (!stage.on) {
        return false;
    }
    const float ex = px - eye.x;
    const float ey = py - eye.y;
    if (ex * ex + ey * ey < kGearStageEyeClear * kGearStageEyeClear) {
        return true;
    }
    // Forward is (sin yaw, -cos yaw) in tiles, playerFigureSpot's frame.
    const float fx = std::sin(eye.yaw);
    const float fy = -std::cos(eye.yaw);
    const float along = ex * fx + ey * fy;
    const float across = std::fabs(ex * fy - ey * fx);
    if (along > 0.0F && along < stage.laneLength && across < kStageLane) {
        return true;
    }
    // CUT BY THE FRAME'S SIDE: a near body whose shoulders straddle the
    // view's left or right edge (hfovTan, the half-width at a tile out)
    // reads as half a person at the border -- the taproom frame's sleeve
    // and skirt at the right edge. Inside kGearStageEdgeNear only; further
    // out a body at the edge is small enough to be the room.
    if (along > 0.0F && along < kGearStageEdgeNear) {
        const float edge = along * eye.hfovTan;
        return across + kGearStageShoulder > edge && across - kGearStageShoulder < edge;
    }
    return false;
}

}  // namespace

bool actorOverlapsCameraEye(const render::Camera& view, float px, float py, float surfaceY,
                            float height) noexcept {
    const float dx = px - view.x;
    const float dy = py - view.y;
    if (dx * dx + dy * dy >= kMinActorEyeClear * kMinActorEyeClear) {
        return false;
    }
    return view.z >= surfaceY - 0.15F && view.z <= surfaceY + height + 0.20F;
}

std::vector<ActorInstance> actorInstances(const render::Session& session,
                                          const render::Camera& view,
                                          const ActorSceneParams& params) {
    std::vector<ActorInstance> out;
    // WEATHER: the session's own sky, so a body on a foggy quay is lit as
    // the quay is.
    const render::SkyState sky = session.sky();
    const render::LampGlow& glow = session.glow();
    static const std::vector<render::Lamp> kNoLive;
    const std::int64_t stepCount = session.body().stepCount();
    // PHASE 9 ROUND 3: a composed gear frame's stage (offGearStage).
    const GearStage stage = gearStageOf(session, view);

    // --- the ward ----------------------------------------------------------
    //
    // WHERE BETWEEN THE TWO TILES: the same slide wardSprites computes, off
    // the same counter, so the 2D and the 3D figure stand on the same spot.
    const float slide = static_cast<float>(session.stepsThisSecond()) /
                        static_cast<float>(sim::kStepsPerSecond);
    const sim::WardPopulation& people = session.people();
    out.reserve(people.actors().size() / 4 + 32);
    for (const sim::WardActor& actor : people.actors()) {
        // STREET SENSES leg (b): a person struck down on the brawl floor, or
        // slain, is off the board (visible false) and DRAWN where he fell --
        // floored(), the one other predicate wardSprites reads -- with the
        // Gull's own clips for it: Recover on the floor, Death for a corpse.
        // A caught mouse is neither and stays undrawn.
        const bool down = actor.floored();
        if (!actor.visible() && !down) {
            continue;
        }
        // A floored body lies where it fell: no slide off the tile it was
        // walking from when the blow landed.
        float px = down ? static_cast<float>(actor.x) + 0.5F
                        : static_cast<float>(actor.prevX) +
                              static_cast<float>(actor.x - actor.prevX) * slide + 0.5F;
        float py = down ? static_cast<float>(actor.y) + 0.5F
                        : static_cast<float>(actor.prevY) +
                              static_cast<float>(actor.y - actor.prevY) * slide + 0.5F;
        // Culled BEFORE the nudge now: the nudge looks at every other body
        // within a tile, so it is worth skipping for anyone about to be
        // culled anyway. The un-nudged position is close enough for this
        // check either way -- the nudge moves nothing by more than
        // kPersonalSpaceTiles, negligible against params.maxDistance.
        const float distance = planarDistance(view, px, py);
        if (distance > params.maxDistance || offGearStage(stage, view, px, py)) {
            continue;
        }
        personalSpaceNudge(actor.id, actor.x, actor.y, actor.band, people.actors(), px, py);
        ActorInstance body;
        // The look by kind, name and id; the placeholder by kind alone.
        body.rig = actorRigFor(actor.type, actor.id, people.identity(actor.id).name);
        body.instance.meshId = actorRigMeshId(actorRigOf(actor.type));
        body.instance.textureId = 0;
        body.instance.position = toScene(px, py, render::bandSurface(actor.band));
        body.instance.yaw = yawOf(actor.facing);
        body.instance.scale = actorInstanceScale(actor.type);
        dressBody(body, actor.type, actor.id, people.identity(actor.id).name);
        const float surfaceY = render::bandSurface(actor.band);
        const float height =
            sim::isPerson(actor.type) ? kPersonHeightTiles * body.instance.scale : 0.75F;
        if (actorOverlapsCameraEye(view, px, py, surfaceY, height)) {
            continue;
        }
        body.instance.tint =
            params.perPixel ? Rgba8{255, 255, 255, 255}
                            : bodyTint(sky, params.pool, params.spill, glow, kNoLive, actor.x, actor.y, actor.band);
        body.clip = actor.slain ? ActorClip::Death
                    : down     ? ActorClip::Recover
                    : actor.dead ? ActorClip::Death
                    : (session.talking() && session.wardTalkingTo() == actor.id)
                        ? ActorClip::Talk
                        : wardClip(actor.x != actor.prevX || actor.y != actor.prevY);
        body.clipFrame = actorClipFrame(stepCount, actor.id);
        body.skinned = distance <= params.skinDistance;
        if (!body.skinned && isFigureMeshId(body.instance.meshId)) {
            body.instance.meshId = figureFarMeshId(ActorLook::fromKey(body.lookKey));
        }
        out.push_back(body);
    }

    // --- the Gilded Gull (surface only) or Outfall Dungeon cast --------------
    const std::vector<render::Lamp> live = session.tavernLights();
    if (session.inOutfallDungeon()) {
        const auto emitDungeonActor = [&](std::int32_t tileX, std::int32_t tileY,
                                          std::int32_t band, sim::Angle facing,
                                          sim::WardType type, std::int32_t id,
                                          std::string_view name, ActorClip clip,
                                          sim::Weapon weapon) {
            const float px = static_cast<float>(tileX) + 0.5F;
            const float py = static_cast<float>(tileY) + 0.5F;
            const float distance = planarDistance(view, px, py);
            if (distance > params.maxDistance) {
                return;
            }
            ActorInstance body;
            body.rig = actorRigFor(type, id, name);
            body.instance.meshId = actorRigMeshId(actorRigOf(type));
            body.instance.textureId = 0;
            body.instance.position = toScene(px, py, render::bandSurface(band));
            body.instance.yaw = yawOf(facing);
            body.instance.scale = actorInstanceScale(type);
            dressBody(body, type, id, name);
            // PHASE 15 (F3): his own look on the procedural figure, never a
            // shared rig (the smuggler in the dockhand's bear hood).
            ActorLook pinned;
            if (outfallLookOf(id, pinned)) {
                body.rig = kActorRigProcedural;
                body.lookKey = pinned.key();
                body.instance.meshId = figureMeshId(pinned);
            }
            // G1: and in the licensed art, like the ward's people (the pinned
            // figure stays the fallback the adapter draws without it).
            const OutfallRig licensed = sim::isPerson(type) ? outfallRigOf(id) : OutfallRig{};
            if (licensed.rig != kActorRigProcedural) {
                body.rig = licensed.rig;
                // R3-BODIES: and his own dress over it (the crowd's draw by
                // id for the sleeve-knives).
                body.dressKey = licensed.dress != 0U ? licensed.dress : actorDressFor(body.rig, id, name);
            }
            const float surfaceY = render::bandSurface(band);
            const float height = kPersonHeightTiles * body.instance.scale;
            if (actorOverlapsCameraEye(view, px, py, surfaceY, height)) {
                return;
            }
            body.instance.tint = tintTimes(
                params.perPixel
                    ? Rgba8{255, 255, 255, 255}
                    : bodyTint(sky, params.pool, params.spill, glow, live, tileX, tileY, band),
                licensed.tint);
            body.clip = clip;
            body.clipFrame = actorClipFrame(stepCount, id);
            body.skinned = distance <= params.skinDistance;
            if (!body.skinned && isFigureMeshId(body.instance.meshId)) {
                body.instance.meshId = figureFarMeshId(ActorLook::fromKey(body.lookKey));
            }
            if (licensed.rig == kActorRigProcedural && isFigureMeshId(body.instance.meshId) &&
                weapon != sim::Weapon::Fists) {
                GearLook held;
                held.prop = gearPropOfWeapon(weapon);
                if (held.key() != 0U) {
                    body.gearKey = held.key();
                    body.clipFrame = figureStanceFrame(body.clipFrame, figureStanceOf(held));
                }
            }
            out.push_back(body);
        };
        const sim::OutfallDungeon& dung = session.dungeon();
        emitDungeonActor(sim::outfall::kSmugglersX, sim::outfall::kSmugglersY,
                         sim::outfall::kLevel1Band, sim::kFacingWest, sim::WardType::Sailor,
                         9101, "SMUGGLER", ActorClip::Idle, sim::Weapon::Fists);
        emitDungeonActor(sim::outfall::kHoldoutX, sim::outfall::kHoldoutY,
                         sim::outfall::kLevel1Band, sim::kFacingWest, sim::WardType::Serf,
                         9102, "HOLDOUT", ActorClip::Idle, sim::Weapon::Fists);
        // PHASE 15 (F2): the fighters stand where the fight has them, facing
        // whoever they're after (OutfallDungeon::foes, the sim's own tiles).
        // R3: THE TELL IS WHAT'S DRAWN. A foe who's up holds his guard
        // (Block) and only throws the blow's pose in the half second before
        // it lands (sim::FoeTell::WindUp); a hard blow rocks him (Hit). That
        // pose is the whole of what a player reads to get the guard up --
        // the playthrough's duel reads the same tell, never his clock.
        const auto foeClip = [&](std::size_t i, ActorClip calm) {
            switch (dung.tellOf(i)) {
                case sim::FoeTell::Down:
                    return ActorClip::Death;
                case sim::FoeTell::Posted:
                    return calm;
                case sim::FoeTell::Ready:
                    return ActorClip::Block;
                case sim::FoeTell::WindUp:
                    return ActorClip::PunchRight;
                case sim::FoeTell::Reeling:
                    return ActorClip::Hit;
            }
            return calm;
        };
        const sim::DungeonFoe& thin = dung.foes()[sim::outfall::kThinFellowFoe];
        const sim::DungeonFoe& merle = dung.foes()[sim::outfall::kMerleFoe];
        if (dung.thinFellowState() != sim::DungeonBossState::Settled) {
            emitDungeonActor(thin.x, thin.y, thin.band, thin.facing, sim::WardType::Thief,
                             9103, "THE THIN FELLOW",
                             dung.thinFellowState() == sim::DungeonBossState::Fighting
                                 ? foeClip(sim::outfall::kThinFellowFoe, ActorClip::Block)
                                 : ActorClip::Idle,
                             sim::Weapon::Edged);
        }
        emitDungeonActor(merle.x, merle.y, merle.band,
                         merle.awake ? merle.facing : sim::kFacingSouth, sim::WardType::Sailor,
                         9104, "MERLE",
                         dung.merleState() == sim::DungeonBossState::Settled
                             ? ActorClip::Death
                             : (dung.merleState() == sim::DungeonBossState::Fighting
                                    ? foeClip(sim::outfall::kMerleFoe, ActorClip::Block)
                                    : ActorClip::Idle),
                         sim::Weapon::Blunt);
        // PHASE 15 (F2): the Old Stone's sleeve-knives and the rats -- up and
        // swinging, or where they dropped.
        for (std::size_t i = sim::outfall::kMerleFoe + 1; i < dung.foes().size(); ++i) {
            const sim::DungeonFoe& foe = dung.foes()[i];
            const bool rat = foe.kind == sim::DungeonFoeKind::Rat;
            emitDungeonActor(foe.x, foe.y, foe.band, foe.facing,
                             rat ? sim::WardType::Mouse : sim::WardType::Thief,
                             9130 + static_cast<std::int32_t>(i), foe.name,
                             foeClip(i, ActorClip::Idle), foe.weapon);
        }
        // PHASE 15 (F3): what the Thin Fellow leaves when he goes through
        // the Parlour's gap -- Tam Sedge's skin, empty, on the floor by it.
        // Read off Gabri's ember spent (F2's one escape flag): the Flame
        // caught him, and nothing else sends him through.
        // G1: not a body -- he isn't dead, he got away. A man-shaped sheet
        // of hide on the boards, empty, split, no face (buildShedSkin).
        if (dung.emberSpent()) {
            constexpr std::int32_t kSkinX = 62;
            constexpr std::int32_t kSkinY = 65;
            const float px = static_cast<float>(kSkinX) + 0.5F;
            const float py = static_cast<float>(kSkinY) + 0.2F;
            if (planarDistance(view, px, py) <= params.maxDistance) {
                ActorInstance skin;
                skin.rig = kActorRigProcedural;
                skin.instance.meshId = kShedSkinMeshId;
                skin.instance.position =
                    toScene(px, py, render::bandSurface(sim::outfall::kLevel2Band) + 0.004F);
                skin.instance.yaw = 0.35F;
                skin.instance.scale = 1.0F;
                const Rgba8 lit =
                    params.perPixel ? Rgba8{255, 255, 255, 255}
                                    : bodyTint(sky, params.pool, params.spill, glow, live, kSkinX, kSkinY,
                                               sim::outfall::kLevel2Band);
                skin.instance.tint = lit;
                skin.clip = ActorClip::Idle;
                out.push_back(skin);
            }
        }
        // The Hanging Hall: the ward's unreported missing, hung by the feet
        // from the vault on the ropes static_pieces lays (dungeonProps).
        struct Hung {
            std::int32_t x, y;
            sim::Angle facing;
            std::int32_t id;
        };
        constexpr Hung kHung[3] = {{82, 56, sim::kFacingWest, 9111},
                                   {80, 62, sim::kFacingNorth, 9112},
                                   {79, 58, sim::kFacingEast, 9113}};
        const float vault = render::bandSurface(sim::outfall::kLevel2Band + 1) - render::kFloorSlab;
        for (const Hung& hung : kHung) {
            const std::size_t before = out.size();
            emitDungeonActor(hung.x, hung.y, sim::outfall::kLevel2Band, hung.facing, sim::WardType::Serf, hung.id,
                             "THE HUNG", ActorClip::Idle, sim::Weapon::Fists);
            if (out.size() > before) {
                ActorInstance& body = out.back();
                body.instance.position.y = vault - 0.42F;
                body.instance.roll = kPi;
                body.clipFrame = 0U;
            }
        }
        return out;
    }
    for (const sim::Actor& actor : session.tavern().actors()) {
        if (!actor.present()) {
            continue;
        }
        // Sub-tile Q8 straight out of the simulation (actor.hpp: the position
        // between two tiles is the sim's, not the renderer's).
        const float px = static_cast<float>(actor.x()) / 256.0F;
        const float py = static_cast<float>(actor.y()) / 256.0F;
        const float distance = planarDistance(view, px, py);
        if (distance > params.maxDistance) {
            continue;
        }
        if (offGearStage(stage, view, px, py) &&
            std::find(stage.keep.begin(), stage.keep.end(), actor.id()) == stage.keep.end()) {
            continue;
        }
        const sim::WardType type = render::figureForRole(actor.role(), actor.id());
        ActorInstance body;
        // The Gull's roster: named, so the name's say first, the id draw
        // after (Gerta a woman, Tarn a man, whatever their ids draw).
        body.rig = actorRigFor(type, actor.id(), actor.name());
        body.instance.meshId = actorRigMeshId(actorRigOf(type));
        body.instance.textureId = 0;
        body.instance.position = toScene(px, py, render::bandSurface(actor.band()));
        body.instance.yaw = yawOf(actor.facing());
        body.instance.scale = actorInstanceScale(type);
        dressBody(body, type, actor.id(), actor.name());
        const float surfaceY = render::bandSurface(actor.band());
        const float height =
            sim::isPerson(type) ? kPersonHeightTiles * body.instance.scale : 0.75F;
        if (actorOverlapsCameraEye(view, px, py, surfaceY, height)) {
            continue;
        }
        body.instance.tint = params.perPixel
                                 ? Rgba8{255, 255, 255, 255}
                                 : bodyTint(sky, params.pool, params.spill, glow, live, actor.tileX(),
                                            actor.tileY(), actor.band());
        // VOICE LANE, THE ADDRESS. The one held for the talk is drawn
        // STANDING, whatever his schedule says he was doing: the hold keeps
        // his tile and his face to you (tavern.cpp, stepMovement), and a
        // held man drawn mid-stride in the walk clip, hair over the face,
        // read as a prop with a panel over it. The clip is the one render
        // fact the hold owns; the facing is the sim's, read below as ever.
        // PHASE 6: and while he is held for it he TALKS (the gesturing clip),
        // so the one you are speaking to is seen speaking.
        body.clip = session.tavern().holdsForTalk(actor)
                        ? ActorClip::Talk
                        : clipForActivity(actor.activity(), actor.npcSwingSeq());
        body.clipFrame = actorClipFrame(stepCount, actor.id());
        body.skinned = distance <= params.skinDistance;
        if (!body.skinned && isFigureMeshId(body.instance.meshId)) {
            body.instance.meshId = figureFarMeshId(ActorLook::fromKey(body.lookKey));
        }
        // PHASE 9: what the Gull's own hold is in the hand -- the bouncer's
        // cudgel, the nemesis's knife -- through the same kit the player's
        // figure wears. The sim's Weapon byte, read, never written.
        if (isFigureMeshId(body.instance.meshId)) {
            GearLook held;
            held.prop = gearPropOfWeapon(actor.weapon());
            if (held.key() != 0U) {
                body.gearKey = held.key();
                // And stands, walks and talks holding it, as the player's
                // own figure does.
                body.clipFrame = figureStanceFrame(body.clipFrame, figureStanceOf(held));
                // In a fight, his blow is drawn where the SIM's swing is:
                // the tell is the club drawn back and coming over, the landing
                // the strike, then the follow-through and the cock -- never a
                // clock's loop that can stand him idle on the step he swings.
                // (A bouncer squaring up keeps his Warning activity through
                // the tell when his man is in reach -- tavern.cpp only marks a
                // closing brawler Brawling -- so the fight is read off the
                // fight's own roster and the tell, not the activity alone.)
                bool swinging = actor.npcWindup() > 0 || actor.activity() == sim::Activity::Brawling ||
                                actor.activity() == sim::Activity::Ejecting;
                if (!swinging) {
                    for (const sim::Fighter& fighter : session.tavern().currentFight()) {
                        swinging = swinging || fighter.actorId == actor.id();
                    }
                }
                if (figureStanceOf(held).grip == FigureGrip::OneHand && swinging &&
                    body.clip != ActorClip::Recover && body.clip != ActorClip::Death) {
                    const std::int32_t tell =
                        actor.npcWindupHard() ? sim::kNpcHardWindupSteps : sim::kNpcWindupSteps;
                    const std::int32_t since =
                        (sim::kNpcSwingIntervalSteps - sim::kNpcWindupSteps) - actor.npcSwingTimer();
                    body.clip = ActorClip::PunchRight;
                    body.clipFrame = figureStanceFrame(figureArmedBlowFrame(actor.npcWindup(), tell, since),
                                                       figureStanceOf(held));
                }
            }
        }
        out.push_back(body);
    }
    uncloneNeighbours(session.tiles(), view, session.body().band(), out);
    return out;
}

}  // namespace granadad::render3d
