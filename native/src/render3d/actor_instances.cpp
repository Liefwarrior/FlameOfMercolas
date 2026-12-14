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
/// CLIMAX (V5): a hand-made dress with its head.
[[nodiscard]] constexpr std::uint32_t castHead(std::uint32_t key, DressHair cut, DressBeard beard,
                                               DressHat hat) noexcept {
    ActorDress d = ActorDress::fromKey(key);
    d.cut = static_cast<std::uint8_t>(cut);
    d.beard = static_cast<std::uint8_t>(beard);
    d.hat = static_cast<std::uint8_t>(hat);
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
        // CLIMAX (V5): and each his own head. The smuggler keeps the
        // prisoner's locks and beard under the cap; the holdout his own
        // wild grey; the Thin Fellow in Tam Sedge's skin is a clerk -- shorn,
        // clean-shaven, a clerk's round black cap -- never the peasant's
        // curls; Merle a grey full beard under the wool cap.
        case 9101:
            return {own(sim::WardType::Wastrel), Rgba8{214, 222, 236, 255}, castDress(kCoatSeaGrey, 0, 1, 7, 0, 2, kCapLayer)};
        case 9102: return {own(sim::WardType::Wastrel), Rgba8{236, 230, 214, 255}, castDress(0, 0, 6, 1, 0, 1, 0)};
        case 9103:
            return {own(sim::WardType::Serf), Rgba8{214, 220, 226, 255},
                    castHead(castDress(kCoatClerkGrey, 3, 2, 1, 2, kGirthSlight, kCoatLayer), DressHair::Shorn,
                             DressBeard::None, DressHat::ClerkCap)};
        case 9104:
            return {own(sim::WardType::Serf), Rgba8{240, 222, 200, 255},
                    castHead(castDress(kCoatIndigo, 2, kHairSalt, 4, 1, kGirthHeavy,
                                       static_cast<std::uint8_t>(kApronLayer | kCapLayer)),
                             DressHair::Shorn, DressBeard::Full, DressHat::None)};
        case 9111:
            return {own(sim::WardType::Serf), Rgba8{200, 204, 200, 255},
                    castHead(castDress(8, 2, 3, 3, 1, 2, 0), DressHair::Long, DressBeard::None, DressHat::None)};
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

// CLIMAX (V5): F3's inEyeView/otherCoat retired -- see uncloneNeighbours.

/// CLIMAX (V5): WHAT A BODY LOOKS LIKE ACROSS A STREET -- the rig and
/// everything the dress puts on it that reads at six tiles: the coat, what's
/// under it, the hair, the legs, the garments and the head. Not the skin or
/// the girth: from behind, two men in one coat and one cut are one man twice
/// (piers-epi-08's armoured pair) whatever their faces.
[[nodiscard]] std::uint64_t silhouetteOf(const ActorInstance& body) noexcept {
    ActorDress d = ActorDress::fromKey(body.dressKey);
    d.skin = 0;
    d.girth = 0;
    std::uint64_t h = 1469598103934665603ULL;
    for (const char c : actorRigFile(body.rig)) {
        h = (h ^ static_cast<std::uint8_t>(c)) * 1099511628211ULL;
    }
    return h ^ static_cast<std::uint64_t>(d.key()) * 0x9E3779B97F4A7C15ULL;
}

void uncloneNeighbours(const sim::TileQuery& tiles, const render::Camera& eye, std::int32_t band,
                       std::vector<ActorInstance>& out) {
    (void)tiles;
    (void)band;
    // CLIMAX (V5): NO TWO ALIKE WITHIN SIX TILES. A body whose rig and dress
    // read the same as one already placed within kNear (same floor) is
    // re-dressed from the crowd's own tables -- another coat, another head
    // -- until he doesn't; a named man's dress is never the one that gives
    // way. Render-only, a pure function of the roster's order, so a frame
    // draws the same street twice. (Replaces F3's swap to another rig or the
    // placeholder figure, which only looked inside the eye's view.)
    constexpr float kNear = 6.0F;
    constexpr float kEyeReach = 48.0F;
    std::vector<std::uint64_t> shapes(out.size(), 0U);
    for (std::size_t i = 0; i < out.size(); ++i) {
        ActorInstance& later = out[i];
        if (later.rig >= kActorRigCount || actorRigFile(later.rig).empty()) {
            continue;
        }
        const Vec3& at = later.instance.position;
        const float ex = at.x - eye.x;
        const float ez = at.z - eye.y;
        if (ex * ex + ez * ez > kEyeReach * kEyeReach) {
            continue;
        }
        const auto clash = [&](std::uint64_t shape) {
            for (std::size_t j = 0; j < i; ++j) {
                if (shapes[j] != shape) {
                    continue;
                }
                const Vec3& other = out[j].instance.position;
                const float dx = other.x - at.x;
                const float dz = other.z - at.z;
                if (std::fabs(other.y - at.y) < 1.0F && dx * dx + dz * dz < kNear * kNear) {
                    return true;
                }
            }
            return false;
        };
        std::uint64_t shape = silhouetteOf(later);
        const std::string_view file = actorRigFile(later.rig);
        if (clash(shape) && !isNamedDress(file, later.dressKey)) {
            const ActorDress own = ActorDress::fromKey(later.dressKey);
            for (std::uint32_t k = 1; k <= 12 && clash(shape); ++k) {
                const auto salt = static_cast<std::int32_t>((later.dressKey * 0x2545F491U) ^ (k * 0x9E3779B1U) ^
                                                            static_cast<std::uint32_t>(i));
                ActorDress next = actorCrowdDress(file, salt);
                next.skin = own.skin;
                next.girth = own.girth;
                later.dressKey = next.key();
                shape = silhouetteOf(later);
            }
        }
        shapes[i] = shape;
    }
    // P15+ STAGE ROUND 2 (V5): AND NO TWO BEARDS SIDE BY SIDE. Two men
    // shoulder to shoulder in the one full beard are one face twice whatever
    // their hats (the Mission door: Father Maell and the man
    // in the wide hat). The one that isn't named shaves.
    constexpr float kShoulder = 3.5F;
    for (std::size_t i = 0; i < out.size(); ++i) {
        for (std::size_t j = 0; j < i; ++j) {
            ActorInstance& a = out[j];
            ActorInstance& b = out[i];
            if (a.rig >= kActorRigCount || b.rig >= kActorRigCount || actorRigFile(a.rig).empty() ||
                actorRigFile(b.rig).empty()) {
                continue;
            }
            const Vec3& pa = a.instance.position;
            const Vec3& pb = b.instance.position;
            const float dx = pa.x - pb.x;
            const float dz = pa.z - pb.z;
            if (std::fabs(pa.y - pb.y) >= 1.0F || dx * dx + dz * dz >= kShoulder * kShoulder) {
                continue;
            }
            const float ex = pb.x - eye.x;
            const float ez = pb.z - eye.y;
            if (ex * ex + ez * ez > kEyeReach * kEyeReach) {
                continue;
            }
            ActorDress da = ActorDress::fromKey(a.dressKey);
            ActorDress db = ActorDress::fromKey(b.dressKey);
            constexpr auto kShaven = static_cast<std::uint8_t>(DressBeard::None);
            // The full beard is one mesh (the prisoner's) on whichever rig
            // wears it, and the prisoner's own chin.
            const auto fullBeard = [](std::string_view rigFile, const ActorDress& d) {
                return d.beard == static_cast<std::uint8_t>(DressBeard::Full) ||
                       (d.beard == static_cast<std::uint8_t>(DressBeard::Own) && rigFile == "wastrel.glb");
            };
            if (!fullBeard(actorRigFile(a.rig), da) || !fullBeard(actorRigFile(b.rig), db)) {
                continue;
            }
            const std::string_view file = actorRigFile(b.rig);
            if (!isNamedDress(file, b.dressKey)) {
                db.beard = kShaven;
                b.dressKey = db.key();
            } else if (!isNamedDress(file, a.dressKey)) {
                da.beard = kShaven;
                a.dressKey = da.key();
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

std::uint32_t namedDress(std::string_view file, std::string_view name) noexcept {
    // CLIMAX (V5): EVERY NAMED MAN HIS OWN HEAD. Round 4 photographed
    // Gabri, the Thin Fellow, Brann and the Gull's man in one head of curls
    // and one brow -- the peasant export's own. Each named body of the ward
    // and the Gull is dressed here by hand: coat, girth, and the head (cut,
    // beard, hat, colour), never two alike, and never a crowd draw's.
    struct Named {
        std::string_view name;
        std::string_view file;
        std::uint8_t coat, under, hair, skin, legs, girth;
        DressHair cut;
        DressBeard beard;
        DressHat hat;
    };
    static constexpr Named kNamed[] = {
        // Brann the chandler: broad behind his counter, moss-green over
        // linen, his own brown curls and whiskers. No apron, no cap.
        {"Brann", "townsman.glb", 5, 1, 3, 2, 1, kGirthBroad, DressHair::Own, DressBeard::Own,
         DressHat::None},
        // Master Venn, landlord of the Gull: heavy, bald, grey whiskers,
        // russet.
        {"Master Venn", "townsman.glb", 7, 5, kHairGrey, 7, 2, kGirthHeavy, DressHair::Shorn, DressBeard::Chops,
         DressHat::None},
        // Ox Gullbane, Slab-Fist: shorn, a black beard, tar-dark coat, big.
        {"Ox Gullbane", "townsman.glb", kCoatTar, 3, kHairBlack, 4, 2, 5, DressHair::Shorn, DressBeard::Full,
         DressHat::None},
        // Kled Tarbeck, the Patient: long black hair, clean-shaven, slate.
        {"Kled Tarbeck", "townsman.glb", kCoatSlate, 2, kHairBlack, 3, 2, 3, DressHair::Long, DressBeard::None,
         DressHat::None},
        // Father Maell of the Mission: a dun hood up, a grey beard.
        {"Father Maell", "townsman.glb", 8, 7, kHairSalt, 1, 1, 7, DressHair::Shorn, DressBeard::Full,
         DressHat::Hood},
        // The Gull's patrons, one head each.
        {"Bram Marrow", "townsman.glb", 4, 2, 2, 3, 1, 3, DressHair::Own, DressBeard::Full, DressHat::None},
        {"Tarn Wrenhale", "townsman.glb", 10, 1, 3, 4, 3, kGirthBroad, DressHair::Shorn, DressBeard::Own,
         DressHat::Felt},
        {"Wick Hempson", "townsman.glb", 11, 5, kHairAsh, 2, 2, kGirthSlight, DressHair::Long, DressBeard::None,
         DressHat::None},
        // Hobbin keeps the whiskers: Father Maell has the grey full beard and
        // the two stand at the Mission door together.
        {"Hobbin Mastwright", "townsman.glb", 15, 1, kHairSalt, 7, 2, 3, DressHair::Shorn, DressBeard::Chops,
         DressHat::Felt},
        {"Colm Tarbeck", "townsman.glb", 3, 7, kHairBlack, 2, 1, 7, DressHair::Own, DressBeard::None,
         DressHat::None},
        // Watchman Cull, the impound keeper: the Watch's kit, a beard.
        {"Watchman Cull", "watchman.glb", 0, 0, 2, 7, 0, 4, DressHair::Own, DressBeard::Full, DressHat::None},
        // The Gull's women.
        {"Gerta Saltcotte", "townswoman.glb", 2, 7, 3, 2, 0, 3, DressHair::Own, DressBeard::Own, DressHat::Scarf},
        {"Marta Coldquay", "townswoman.glb", 6, 1, kHairGrey, 7, 0, 0, DressHair::Own, DressBeard::Own,
         DressHat::None},
        {"Sella Brinewall", "townswoman.glb", 9, 5, kHairBlack, 5, 0, kGirthSlight, DressHair::Own, DressBeard::Own,
         DressHat::None},
        {"Edda Pierpont", "townswoman.glb", 10, 2, 9, 3, 0, kGirthHeavy, DressHair::Own, DressBeard::Own,
         DressHat::Scarf},
    };
    for (const Named& n : kNamed) {
        if (n.file != file) {
            continue;
        }
        // The name as the roster writes it, or its first word (the ward's
        // "Brann" behind his counter).
        if (!(name == n.name || (name.size() > n.name.size() && name.substr(0, n.name.size()) == n.name &&
                                 name[n.name.size()] == ' '))) {
            continue;
        }
        ActorDress d;
        d.coat = n.coat;
        d.under = n.under;
        d.hair = n.hair;
        d.skin = n.skin;
        d.legs = n.legs;
        d.girth = n.girth;
        d.cut = static_cast<std::uint8_t>(n.cut);
        d.beard = static_cast<std::uint8_t>(n.beard);
        d.hat = static_cast<std::uint8_t>(n.hat);
        return d.key();
    }
    return 0U;
}

bool isNamedDress(std::string_view file, std::uint32_t dressKey) noexcept {
    static constexpr std::string_view kNames[] = {
        "Brann",         "Master Venn",       "Ox Gullbane",  "Kled Tarbeck",  "Father Maell",
        "Bram Marrow",   "Tarn Wrenhale",     "Wick Hempson", "Hobbin Mastwright", "Colm Tarbeck",
        "Watchman Cull", "Gerta Saltcotte",   "Marta Coldquay", "Sella Brinewall", "Edda Pierpont"};
    if (dressKey == 0U) {
        return false;
    }
    for (const std::string_view name : kNames) {
        if (namedDress(file, name) == dressKey) {
            return true;
        }
    }
    return false;
}

std::uint32_t actorDressFor(std::uint8_t rig, std::int32_t actorId, std::string_view name) noexcept {
    const std::string_view file = actorRigFile(rig);
    if (file.empty()) {
        return 0U;
    }
    if (const std::uint32_t named = namedDress(file, name); named != 0U) {
        return named;
    }
    // CLIMAX (V5): a crowd draw that lands on a named man's look exactly
    // takes the next draw -- a stranger in Venn's own coat and whiskers is
    // Venn's double.
    std::uint32_t key = actorCrowdDress(file, actorId).key();
    for (std::uint32_t k = 1; k < 8 && isNamedDress(file, key); ++k) {
        const auto salt = static_cast<std::int32_t>((k * 0x5BD1E995U) & 0x7FFFFFFFU);
        key = actorCrowdDress(file, actorId ^ salt).key();
    }
    return key;
}

namespace {

/// The R3 push: the eye kept kEyeWallClearance off every blocked side and
/// corner of its own (open) tile.
render::Camera pushOffWalls(const render::Camera& eye, const sim::TileQuery& tiles, std::int32_t band) noexcept {
    render::Camera out = eye;
    const auto tx = static_cast<std::int32_t>(std::floor(eye.x));
    const auto ty = static_cast<std::int32_t>(std::floor(eye.y));
    const auto blocked = [&](std::int32_t x, std::int32_t y) {
        return !tiles.inBounds(x, y, band) || tiles.solid(x, y, band) || !tiles.walkable(x, y, band);
    };
    if (blocked(tx, ty)) {
        return out;
    }
    constexpr float c = kEyeWallClearance;
    const float fx = eye.x - static_cast<float>(tx);
    const float fy = eye.y - static_cast<float>(ty);
    float nx = fx;
    float ny = fy;
    // The four sides first: out of the wall's face.
    if (fx < c && blocked(tx - 1, ty)) {
        nx = c;
    }
    if (fx > 1.0F - c && blocked(tx + 1, ty)) {
        nx = 1.0F - c;
    }
    if (fy < c && blocked(tx, ty - 1)) {
        ny = c;
    }
    if (fy > 1.0F - c && blocked(tx, ty + 1)) {
        ny = 1.0F - c;
    }
    // Then a corner post the sides didn't see: off it along the shorter way.
    for (const int sx : {-1, 1}) {
        for (const int sy : {-1, 1}) {
            const float dx = sx < 0 ? nx : 1.0F - nx;
            const float dy = sy < 0 ? ny : 1.0F - ny;
            if (dx < c && dy < c && blocked(tx + sx, ty + sy)) {
                if (c - dx < c - dy) {
                    nx = sx < 0 ? c : 1.0F - c;
                } else {
                    ny = sy < 0 ? c : 1.0F - c;
                }
            }
        }
    }
    out.x = static_cast<float>(tx) + nx;
    out.y = static_cast<float>(ty) + ny;
    return out;
}

}  // namespace

render::Camera clearEyeOfWalls(const render::Camera& eye, const sim::TileQuery& tiles, std::int32_t band) noexcept {
    const auto blocked = [&](std::int32_t x, std::int32_t y) {
        return !tiles.inBounds(x, y, band) || tiles.solid(x, y, band) || !tiles.walkable(x, y, band);
    };
    const auto cellOf = [](float v) { return static_cast<std::int32_t>(std::floor(v)); };
    render::Camera out = eye;
    // P15+ STAGE (round 5's c11, c18): a body stood in a shut doorway or
    // pressed into the bars has its eye in a blocked tile -- that used to be
    // left be, and the frame was the inside of a wall. Now the eye steps
    // back into the open tile beside it nearest where it was.
    if (blocked(cellOf(out.x), cellOf(out.y))) {
        const std::int32_t tx = cellOf(out.x);
        const std::int32_t ty = cellOf(out.y);
        float best = 1e9F;
        bool moved = false;
        render::Camera pick = out;
        for (std::int32_t dy = -1; dy <= 1; ++dy) {
            for (std::int32_t dx = -1; dx <= 1; ++dx) {
                if ((dx == 0 && dy == 0) || blocked(tx + dx, ty + dy)) {
                    continue;
                }
                // The nearest point of that tile, kEyeWallClearance inside it.
                const float lx = static_cast<float>(tx + dx) + kEyeWallClearance;
                const float hx = static_cast<float>(tx + dx + 1) - kEyeWallClearance;
                const float ly = static_cast<float>(ty + dy) + kEyeWallClearance;
                const float hy = static_cast<float>(ty + dy + 1) - kEyeWallClearance;
                const float px = std::clamp(out.x, lx, hx);
                const float py = std::clamp(out.y, ly, hy);
                const float d = (px - out.x) * (px - out.x) + (py - out.y) * (py - out.y);
                if (d < best) {
                    best = d;
                    pick.x = px;
                    pick.y = py;
                    moved = true;
                }
            }
        }
        if (!moved) {
            return out;  // nowhere open beside it (a climb, a ledge): leave it be
        }
        out = pick;
    }
    out = pushOffWalls(out, tiles, band);
    // P15+ STAGE (round 5's c11 sheet3: twenty seconds of beige): NOSE TO A
    // WALL, the eye eases back along the look so the frame holds the wall
    // AND where it meets the floor and its neighbours -- up to kMaxBack, never
    // into another wall behind (pushed off again, and kept only if it's
    // still in an open tile). Render-only, like everything here.
    constexpr float kWantAhead = 0.9F;
    constexpr float kMaxBack = 0.4F;
    const float fx = std::sin(out.yaw);
    const float fy = -std::cos(out.yaw);
    float ahead = kWantAhead;
    for (float s = 0.05F; s < kWantAhead; s += 0.05F) {
        if (blocked(cellOf(out.x + fx * s), cellOf(out.y + fy * s))) {
            ahead = s;
            break;
        }
    }
    if (ahead < kWantAhead) {
        render::Camera back = out;
        const float by = std::min(kMaxBack, kWantAhead - ahead);
        back.x -= fx * by;
        back.y -= fy * by;
        if (!blocked(cellOf(back.x), cellOf(back.y))) {
            back = pushOffWalls(back, tiles, band);
            if (!blocked(cellOf(back.x), cellOf(back.y))) {
                out = back;
            }
        }
    }
    return out;
}

void keepBodiesOffTheEye(std::vector<ActorInstance>& actors, const render::Camera& eye) {
    for (ActorInstance& body : actors) {
        if (body.instance.meshId == kShedSkinMeshId || body.clip == ActorClip::Death) {
            continue;  // on the floor, not standing in the eye
        }
        // CLIMAX (V7): a man getting up off the floor is no corpse -- his
        // head comes up under the lens (fight.png) -- so Recover takes the
        // fighter's ring below like any other clip of the fight.
        Vec3& at = body.instance.position;
        const float below = eye.z - at.y;
        if (below < 0.0F || below > kPersonHeightTiles * 1.2F) {
            continue;  // another floor
        }
        const float dx = at.x - eye.x;
        const float dz = at.z - eye.y;
        const float across = std::sqrt(dx * dx + dz * dz);
        const bool calm = body.clip == ActorClip::Idle || body.clip == ActorClip::Walk;
        float clearance = calm ? kBodyEyeClearance : kFighterEyeClearance;
        // CLIMAX (V7): a body in the eye's frame and this close is a polygon
        // head filling the frame's corner (the chandler's talk) or, in a
        // fight, a skull under the lens (fight.png). A fighter stands back
        // to a ring the frame can hold him at; anybody else steps aside out
        // of the frame, at the depth he stood -- pushing him straight back
        // would only stand him beside whoever the eye is talking to.
        const float fwdX = std::sin(eye.yaw);
        const float fwdZ = -std::cos(eye.yaw);
        const float along = dx * fwdX + dz * fwdZ;
        const float side = dx * fwdZ * -1.0F + dz * fwdX;  // + to the eye's right
        const bool framed = along > 0.0F && std::fabs(side) <= along * eye.hfovTan + 0.45F;
        if (framed && !calm) {
            clearance = kFighterFramedClearance;
        }
        if (framed && calm && across < kBodyFramedClearance) {
            const float outSide = along * eye.hfovTan + 0.55F;
            const float to = side >= 0.0F ? outSide : -outSide;
            // right of the eye is (-fwdZ, fwdX)
            at.x = eye.x + fwdX * along - fwdZ * to;
            at.z = eye.y + fwdZ * along + fwdX * to;
            continue;
        }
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

std::vector<ActorInstance> castLineup(const render::Camera& eye, float surfaceY, float depth, int roster,
                                      const sim::TileQuery* tiles, std::int32_t band) {
    // CLIMAX (V5): EVERY NAMED FACE, SIDE BY SIDE. Roster 0 is the story's
    // men -- Gabri, Brann, the Thin Fellow, Merle, the smuggler, the
    // holdout; roster 1 the Gull's people, landlord to patrons. Each on his
    // own rig in his own dress, exactly as the street and the dungeon draw
    // him.
    struct Man {
        sim::WardType type;
        std::int32_t id;
        std::string_view name;
        std::uint8_t rig;  // kActorRigCount: by type and id
    };
    constexpr std::uint8_t kByType = kActorRigCount;
    const auto own = [](sim::WardType type) { return static_cast<std::uint8_t>(type); };
    const Man kStory[] = {{sim::WardType::PriestOfTheFlame, 9100, "GABRI", own(sim::WardType::PriestOfTheFlame)},
                          {sim::WardType::Shopkeeper, 7001, "Brann", kByType},
                          {sim::WardType::Thief, 9103, "THE THIN FELLOW", kByType},
                          {sim::WardType::Sailor, 9104, "MERLE", kByType},
                          {sim::WardType::Sailor, 9101, "SMUGGLER", kByType},
                          {sim::WardType::Wastrel, 9102, "HOLDOUT", kByType}};
    // The Gull's fourteen, in two rows of seven: the house, then the room.
    const Man kGull[] = {{sim::WardType::Serf, 8001, "Master Venn", own(sim::WardType::Serf)},
                         {sim::WardType::Serf, 8002, "Ox Gullbane", own(sim::WardType::Serf)},
                         {sim::WardType::Serf, 8003, "Kled Tarbeck", own(sim::WardType::Serf)},
                         {sim::WardType::Serf, 8006, "Gerta Saltcotte", kActorRigTownswoman},
                         {sim::WardType::Serf, 8004, "Father Maell", own(sim::WardType::Serf)},
                         {sim::WardType::MilitiaWatch, 8005, "Watchman Cull", own(sim::WardType::MilitiaWatch)},
                         {sim::WardType::Serf, 8007, "Bram Marrow", own(sim::WardType::Serf)},
                         {sim::WardType::Serf, 8008, "Tarn Wrenhale", own(sim::WardType::Serf)},
                         {sim::WardType::Serf, 8009, "Wick Hempson", own(sim::WardType::Serf)},
                         {sim::WardType::Serf, 8010, "Hobbin Mastwright", own(sim::WardType::Serf)},
                         {sim::WardType::Serf, 8011, "Colm Tarbeck", own(sim::WardType::Serf)},
                         {sim::WardType::Serf, 8012, "Marta Coldquay", kActorRigTownswoman},
                         {sim::WardType::Serf, 8013, "Sella Brinewall", kActorRigTownswoman},
                         {sim::WardType::Serf, 8014, "Edda Pierpont", kActorRigTownswoman}};
    constexpr std::size_t kGullCount = sizeof(kGull) / sizeof(kGull[0]);
    // Roster 1 the whole house (two ranks), 2 and 3 its halves in one rank
    // each -- the contact sheet's way to see every face full size.
    const Man* cast = roster == 0 ? kStory : (roster == 3 ? kGull + 7 : kGull);
    const std::size_t count = roster == 0   ? sizeof(kStory) / sizeof(kStory[0])
                              : roster == 1 ? kGullCount
                              : roster == 2 ? std::size_t{7}
                                            : kGullCount - 7;
    const float fx = std::sin(eye.yaw);
    const float fy = -std::cos(eye.yaw);
    const float rx = std::cos(eye.yaw);
    const float ry = std::sin(eye.yaw);
    // Two ranks when the roster won't fit one across the frame: the back
    // rank a step behind, half a place over, so every head shows.
    const std::size_t perRank = count > 7 ? (count + 1) / 2 : count;
    const float spacing = depth > 6.0F ? 1.6F : (count > 7 ? 0.85F : (count == 7 ? 0.74F : 0.95F));
    if (count > 7 && depth < 6.0F) {
        depth += 1.0F;  // two ranks: stand them back so both fit the frame
    }
    const auto spotOf = [&](std::size_t i, float shift, float& px, float& py) {
        const std::size_t rank = i / perRank;
        const std::size_t file = i % perRank;
        const float across = (static_cast<float>(file) - static_cast<float>(perRank - 1) * 0.5F +
                              (rank == 1 ? 0.5F : 0.0F)) *
                                 spacing +
                             shift;
        const float deep = depth + static_cast<float>(rank) * 1.6F;
        px = eye.x + fx * deep + rx * across;
        py = eye.y + fy * deep + ry * across;
    };
    // Nobody stood inside a wall: the row slides along itself, half a step
    // at a time either way, to the first place every one of them has floor.
    float shift = 0.0F;
    if (tiles != nullptr) {
        for (int tryN = 0; tryN < 13; ++tryN) {
            const float s = 0.5F * static_cast<float>((tryN + 1) / 2) * (tryN % 2 == 1 ? 1.0F : -1.0F);
            bool clear = true;
            for (std::size_t i = 0; i < count && clear; ++i) {
                float px = 0.0F;
                float py = 0.0F;
                spotOf(i, s, px, py);
                const auto tx = static_cast<std::int32_t>(std::floor(px));
                const auto ty = static_cast<std::int32_t>(std::floor(py));
                // His tile and a shoulder either side of it on the floor, and
                // in the eye's sight: not in a doorway's jamb, not behind
                // the room's far wall.
                for (const float sh : {-0.3F, 0.0F, 0.3F}) {
                    const auto qx = static_cast<std::int32_t>(std::floor(px + rx * sh));
                    const auto qy = static_cast<std::int32_t>(std::floor(py + ry * sh));
                    clear = clear && tiles->inBounds(qx, qy, band) && tiles->standable(qx, qy, band);
                }
                clear = clear && tiles->lineOfSight(static_cast<std::int32_t>(std::floor(eye.x)),
                                                    static_cast<std::int32_t>(std::floor(eye.y)), tx, ty, band);
            }
            if (clear) {
                shift = s;
                break;
            }
        }
    }
    std::vector<ActorInstance> out;
    for (std::size_t i = 0; i < count; ++i) {
        const Man& man = cast[i];
        float px = 0.0F;
        float py = 0.0F;
        spotOf(i, shift, px, py);
        ActorInstance body;
        body.rig = man.rig == kByType ? actorRigFor(man.type, man.id, man.name) : man.rig;
        body.instance.meshId = actorRigMeshId(actorRigOf(man.type));
        body.instance.position = toScene(px, py, surfaceY);
        body.instance.yaw = eye.yaw + kPi;
        dressBody(body, man.type, man.id, man.name);
        if (man.rig != kByType) {
            body.rig = man.rig;
            body.dressKey = namedDress(actorRigFile(man.rig), man.name);
        }
        if (man.type == sim::WardType::PriestOfTheFlame) {
            body.dressKey = gabriGarb().key();  // as he stands at the bars
            body.instance.tint = Rgba8{244, 240, 230, 255};
        }
        const OutfallRig licensed = outfallRigOf(man.id);
        if (licensed.rig != kActorRigProcedural) {
            body.instance.tint = licensed.tint;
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
        body.instance.yaw = yawOf(actor.facing);
        // P15+ DRESS: a body standing still faces its errand, its mate or
        // off the wall, not the compass (waitingPose).
        waitingPose(actor, session.tiles(), people.actors(),
                    session.talking() && session.wardTalkingTo() == actor.id, px, py, body.instance.yaw);
        // P15+ STAGE: the one you're talking to looks at you, square --
        // not the nearest of the sim's four facings (round 5 talked to
        // Petra's back). Drawn only; the sim's facing is untouched.
        if (session.talking() && session.wardTalkingTo() == actor.id) {
            body.instance.yaw = std::atan2(view.x - px, -(view.y - py));
        }
        body.instance.position = toScene(px, py, render::bandSurface(actor.band));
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
                case sim::FoeTell::Open:
                    // P15+ FEEL: his blade turned on your guard -- caught
                    // off balance, recovering, chest open for the answer.
                    return ActorClip::Recover;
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
        // PHASE 15 R3-STAGE: Tam Sedge's skin, where he shed it, is the
        // stage's now (render3d/outfall_stage.cpp), with the ember's moment.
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
        if (session.talking() && session.wardTalkingTo() < 0 &&
            session.tavern().talkingTo() == actor.id()) {
            body.instance.yaw = std::atan2(view.x - px, -(view.y - py));  // P15+ STAGE: square to you
        }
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
