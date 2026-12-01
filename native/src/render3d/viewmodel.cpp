#include "granadad/render3d/viewmodel.hpp"

#include <algorithm>
#include <cmath>

#include "granadad/render/lamps.hpp"
#include "granadad/render/lighting.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/render3d/gear_look.hpp"
#include "granadad/render3d/shapes.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/tavern.hpp"

namespace granadad::render3d {

static_assert(kViewmodelHardHoldSteps == sim::kHardSwingHoldSteps,
              "the pose functions' default hold is the one-handed grip's");
static_assert(kViewmodelKindCount * 8U <= 256U, "every kind's parts sit under the shields");

namespace {

constexpr float kPi = 3.14159265358979323846F;

// The placeholder's palette: the player's own skin and coat as the sprite
// sheet reads a serf, plus wood and steel for what the hand holds. Nothing
// here is art; it is what stands in for it until the export runs.
constexpr Rgba8 kSkin{214, 170, 130, 255};
constexpr Rgba8 kSleeve{104, 84, 60, 255};
constexpr Rgba8 kWood{118, 86, 52, 255};
constexpr Rgba8 kIron{96, 100, 108, 255};
constexpr Rgba8 kSteel{178, 184, 194, 255};
constexpr Rgba8 kCastGlow{255, 232, 180, 255};
/// ROUND 3: the one shield look (the figures' too): oak, a dark iron rim, an
/// iron boss.
constexpr Rgba8 kOak{122, 92, 58, 255};
constexpr Rgba8 kRimIron{62, 64, 70, 255};
constexpr Rgba8 kBossIron{92, 96, 104, 255};
/// ROUND 3: the hands and the sleeves are this grey, and the part's tint
/// dresses them (ViewmodelDress): the shading below is light and shade only.
constexpr Rgba8 kDressBase{236, 236, 236, 255};

[[nodiscard]] Rgba8 shade(const Rgba8& base, float factor) noexcept {
    const auto ch = [factor](std::uint8_t c) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<float>(c) * factor, 0.0F, 255.0F));
    };
    return Rgba8{ch(base.r), ch(base.g), ch(base.b), base.a};
}

using shapes::Builder;
using shapes::Ring;

[[nodiscard]] Ring ring(float y, float rx, float rz, const Rgba8& c) noexcept {
    Ring r;
    r.y = y;
    r.rx = rx;
    r.rz = rz;
    r.colour = c;
    return r;
}

/// A solid of rings standing along the line from `a` to `b` (shapes.hpp
/// alongAxis). `rings` are (distance along it, rx, rz, colour).
void along(MeshData& mesh, const Vec3& a, const Vec3& b, const std::vector<Ring>& rings, int sides,
           bool capBottom = true, bool capTop = true) {
    float length = 0.0F;
    Builder builder;
    builder.mesh = &mesh;
    builder.xf = shapes::alongAxis(a, b, Vec3{0.0F, 1.0F, 0.0F}, length);
    shapes::loft(builder, rings, sides, capBottom, capTop);
}

void block(MeshData& mesh, float x0, float y0, float z0, float x1, float y1, float z1, const Rgba8& base) {
    Builder builder;
    builder.mesh = &mesh;
    shapes::block(builder, Vec3{(x0 + x1) * 0.5F, (y0 + y1) * 0.5F, (z0 + z1) * 0.5F},
                  Vec3{(x1 - x0) * 0.5F, (y1 - y0) * 0.5F, (z1 - z0) * 0.5F}, base);
}

/// A box from a corner pair given on the hand's OUTWARD axis: `u` grows
/// towards the back of the hand, which is -X for the right hand and +X for
/// the left, so one table of numbers builds both hands without turning a
/// face inside out.
void handBlock(MeshData& mesh, float out, float u0, float u1, float y0, float y1, float z0, float z1, float f) {
    const float x0 = out * u0;
    const float x1 = out * u1;
    block(mesh, std::min(x0, x1), y0, z0, std::max(x0, x1), y1, z1, shade(kDressBase, f));
}

/// THE HAND, CLOSED ROUND A GRIP of radius `r` along Z through the origin (a
/// bare fist is the same hand round a grip of nothing). The back of the hand
/// lies along the grip's outer side from the wrist (down -Y) to the
/// knuckles (up +Y); each finger goes over the top of the grip from its
/// knuckle and down the far side, a curled fist tucking its tips under; the
/// thumb's root wraps under the grip at the forefinger's end (-Z) and its
/// last joint lies across the first two fingers. The wrist runs on down into
/// the sleeve's cuff. Neutral grey: the tint is the skin, the glove, the iron.
void pushHand(MeshData& mesh, float side, float r) {
    const float out = -side;
    const bool fist = r < 0.015F;
    // The back of the hand and the heel of the palm.
    handBlock(mesh, out, r + 0.002F, r + 0.030F, -0.044F, r + 0.002F, -0.043F, 0.041F, 1.0F);
    handBlock(mesh, out, r + 0.000F, r + 0.027F, -0.076F, -0.044F, -0.036F, 0.035F, 0.95F);
    // Four fingers, forefinger first; the little finger narrower and shorter.
    const float zs[4] = {-0.0315F, -0.0105F, 0.0105F, 0.0310F};
    const float half[4] = {0.0098F, 0.0098F, 0.0096F, 0.0086F};
    for (int i = 0; i < 4; ++i) {
        const float z0 = zs[i] - half[i];
        const float z1 = zs[i] + half[i];
        const float reach = i == 3 ? 0.004F : 0.0F;
        // The knuckle and the first joint over the top of the grip.
        handBlock(mesh, out, -r - 0.010F + reach, r + 0.031F, r - 0.003F, r + 0.019F, z0, z1,
                  i == 0 ? 1.06F : 1.02F);
        // The second joint down the far side.
        handBlock(mesh, out, -r - 0.019F + reach, -r + 0.001F, -0.012F + reach, r + 0.011F, z0, z1, 0.88F);
        if (fist) {
            // A fist tucks its finger tips under, into the palm.
            handBlock(mesh, out, -r - 0.012F, -r + 0.012F, -r - 0.012F, -0.008F, z0, z1, 0.80F);
        }
    }
    // The thumb: its root round the underside at the forefinger's end, its
    // last joint across the first two fingers.
    handBlock(mesh, out, -r - 0.022F, r + 0.022F, -r - 0.024F, -r + 0.002F, -0.047F, -0.013F, 0.92F);
    handBlock(mesh, out, -r - 0.036F, -r - 0.016F, -0.020F, 0.005F, -0.046F, -0.008F, 0.97F);
    // The wrist, on down into the cuff.
    const float wx = out * (r + 0.015F);
    along(mesh, Vec3{wx, -0.064F, 0.0F}, Vec3{wx, -0.112F, 0.0F},
          {ring(0.0F, 0.031F, 0.025F, shade(kDressBase, 0.92F)), ring(0.048F, 0.032F, 0.026F, shade(kDressBase, 0.90F))},
          6);
}

/// Where a hand's forearm leaves it, in the hand's own frame: the middle of
/// the wrist, below the back of the hand.
[[nodiscard]] Vec3 wristOf(float side, float r) noexcept { return Vec3{-side * (r + 0.015F), -0.074F, 0.0F}; }

/// THE SLEEVE, from the wrist at the origin down +Z: a turned-back cuff over
/// the wrist, then the cloth widening to past the elbow. Long, so it runs on
/// off the bottom corner of the frame however far out the hand is -- never
/// an open end in view. Neutral grey: the tint is the cloth.
void pushSleeve(MeshData& mesh) {
    const Rgba8 cuff = shade(kDressBase, 0.74F);
    const Rgba8 cloth = shade(kDressBase, 0.96F);
    const Rgba8 fold = shade(kDressBase, 0.80F);
    along(mesh, Vec3{0.0F, 0.0F, -0.014F}, Vec3{0.0F, 0.0F, 1.20F},
          {ring(0.0F, 0.034F, 0.030F, shade(cuff, 0.8F)), ring(0.012F, 0.044F, 0.040F, cuff),
           ring(0.064F, 0.046F, 0.042F, cuff), ring(0.064F, 0.040F, 0.037F, cloth),
           ring(0.20F, 0.045F, 0.041F, cloth), ring(0.25F, 0.049F, 0.045F, fold),
           ring(0.29F, 0.046F, 0.042F, cloth), ring(0.40F, 0.050F, 0.046F, cloth),
           ring(0.45F, 0.054F, 0.050F, fold), ring(0.50F, 0.052F, 0.048F, cloth),
           ring(1.214F, 0.066F, 0.062F, cloth)},
          8);
}

/// THE GLOVE'S CUFF, on the forearm's own frame: a flared cone from the
/// wrist up over the sleeve's cuff, a rolled edge at its mouth -- iron for
/// gauntlets, leather for work gloves, by the tint. Drawn only when the HANDS
/// row is worn.
void pushCuff(MeshData& mesh) {
    along(mesh, Vec3{0.0F, 0.0F, -0.030F}, Vec3{0.0F, 0.0F, 0.112F},
          {ring(0.0F, 0.036F, 0.032F, shade(kDressBase, 0.86F)), ring(0.026F, 0.049F, 0.045F, kDressBase),
           ring(0.118F, 0.062F, 0.058F, shade(kDressBase, 0.94F)), ring(0.118F, 0.067F, 0.063F, shade(kDressBase, 0.78F)),
           ring(0.142F, 0.067F, 0.063F, shade(kDressBase, 0.72F)), ring(0.142F, 0.055F, 0.051F, shade(kDressBase, 0.5F))},
          8, true, false);
}

/// One flat face (a quad, or a triangle when `d` repeats `c`) with its own
/// four vertices, wound so its normal points away from `inside`: the
/// curved blade below is built of these.
void faceAway(MeshData& mesh, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& inside,
              const Rgba8& colour) {
    const auto base = static_cast<std::uint16_t>(mesh.vertexCount());
    for (const Vec3& v : {a, b, c, d}) {
        mesh.positions.push_back(v.x);
        mesh.positions.push_back(v.y);
        mesh.positions.push_back(v.z);
        mesh.texcoords.push_back(0.0F);
        mesh.texcoords.push_back(0.0F);
        mesh.colours.push_back(colour.r);
        mesh.colours.push_back(colour.g);
        mesh.colours.push_back(colour.b);
        mesh.colours.push_back(colour.a);
    }
    const Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z};
    const Vec3 w{c.x - a.x, c.y - a.y, c.z - a.z};
    const Vec3 n{u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x};
    const Vec3 out{(a.x + c.x) * 0.5F - inside.x, (a.y + c.y) * 0.5F - inside.y, (a.z + c.z) * 0.5F - inside.z};
    const bool flip = n.x * out.x + n.y * out.y + n.z * out.z < 0.0F;
    const std::uint16_t i1 = flip ? static_cast<std::uint16_t>(base + 2U) : static_cast<std::uint16_t>(base + 1U);
    const std::uint16_t i2 = flip ? static_cast<std::uint16_t>(base + 1U) : static_cast<std::uint16_t>(base + 2U);
    const std::uint16_t i3 = flip ? static_cast<std::uint16_t>(base + 3U) : static_cast<std::uint16_t>(base + 2U);
    const std::uint16_t i4 = flip ? static_cast<std::uint16_t>(base + 2U) : static_cast<std::uint16_t>(base + 3U);
    for (const std::uint16_t i : {base, i1, i2, base, i3, i4}) {
        mesh.indices.push_back(i);
    }
}

/// The unit circle in twenty steps, as literals (no libm in a hashed
/// vertex: the same bytes on every machine).
constexpr float kCircle20[20][2] = {
    {1.000000000F, 0.000000000F},   {0.951056516F, 0.309016994F},   {0.809016994F, 0.587785252F},
    {0.587785252F, 0.809016994F},   {0.309016994F, 0.951056516F},   {0.000000000F, 1.000000000F},
    {-0.309016994F, 0.951056516F},  {-0.587785252F, 0.809016994F},  {-0.809016994F, 0.587785252F},
    {-0.951056516F, 0.309016994F},  {-1.000000000F, 0.000000000F},  {-0.951056516F, -0.309016994F},
    {-0.809016994F, -0.587785252F}, {-0.587785252F, -0.809016994F}, {-0.309016994F, -0.951056516F},
    {0.000000000F, -1.000000000F},  {0.309016994F, -0.951056516F},  {0.587785252F, -0.809016994F},
    {0.809016994F, -0.587785252F},  {0.951056516F, -0.309016994F}};

/// One ring of a lathe about Z: its height, radius and colour.
struct Turn {
    float z;
    float r;
    Rgba8 colour;
};

/// A solid of revolution about Z, twenty sides: the profile runs from the
/// middle of the inner (+Z) face out, round the edge and back in along the
/// outer face, so every face is wound outward. Two rings at one place make
/// a hard edge; a ring of radius zero closes a face.
void lathe(MeshData& mesh, const std::vector<Turn>& profile) {
    const std::size_t first = mesh.vertexCount();
    for (const Turn& t : profile) {
        for (const auto& cs : kCircle20) {
            mesh.positions.push_back(t.r * cs[0]);
            mesh.positions.push_back(t.r * cs[1]);
            mesh.positions.push_back(t.z);
            mesh.texcoords.push_back(0.0F);
            mesh.texcoords.push_back(0.0F);
            mesh.colours.push_back(t.colour.r);
            mesh.colours.push_back(t.colour.g);
            mesh.colours.push_back(t.colour.b);
            mesh.colours.push_back(t.colour.a);
        }
    }
    for (std::size_t i = 0; i + 1 < profile.size(); ++i) {
        for (std::size_t k = 0; k < 20; ++k) {
            const std::size_t k1 = (k + 1) % 20;
            const auto at = [first](std::size_t ring, std::size_t step) {
                return static_cast<std::uint16_t>(first + ring * 20 + step);
            };
            for (const std::uint16_t v : {at(i, k), at(i + 1, k), at(i, k1), at(i, k1), at(i + 1, k), at(i + 1, k1)}) {
                mesh.indices.push_back(v);
            }
        }
    }
}

/// Every vertex from `from` on turned a quarter about Z, +X onto +Y: the
/// weapons below were authored with their flats up, and a hammer grip holds
/// a blade with its edge towards the knuckles (+Y), its flats to the sides.
void quarterTurn(MeshData& mesh, std::size_t from) {
    for (std::size_t i = from * 3; i + 2 < mesh.positions.size(); i += 3) {
        const float x = mesh.positions[i];
        mesh.positions[i] = -mesh.positions[i + 1];
        mesh.positions[i + 1] = x;
    }
}

void pushClub(MeshData& mesh) {
    // A wrapped grip through the fist, the shaft swelling to a studded head
    // out past it, an iron collar, a leather-wrapped butt.
    const Vec3 butt{0.0F, 0.0F, 0.075F};
    const Vec3 tip{0.0F, 0.0F, -0.66F};
    const Rgba8 wrap = shade(kWood, 0.55F);
    along(mesh, butt, tip,
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.020F, 0.032F, 0.032F, kIron),
           ring(0.020F, 0.022F, 0.022F, wrap), ring(0.20F, 0.022F, 0.022F, wrap),
           ring(0.20F, 0.021F, 0.021F, kWood), ring(0.36F, 0.026F, 0.026F, kWood),
           ring(0.47F, 0.036F, 0.036F, kIron), ring(0.49F, 0.036F, 0.036F, kWood),
           ring(0.56F, 0.052F, 0.052F, shade(kWood, 0.9F)), ring(0.66F, 0.054F, 0.054F, shade(kWood, 0.82F)),
           ring(0.73F, 0.040F, 0.040F, shade(kWood, 0.78F))},
          6);
    // Iron studs round the head.
    for (const float sx : {-1.0F, 1.0F}) {
        block(mesh, sx * 0.050F - 0.008F, -0.008F, -0.50F, sx * 0.050F + 0.008F, 0.008F, -0.48F, kIron);
        block(mesh, -0.008F, sx * 0.050F - 0.008F, -0.54F, 0.008F, sx * 0.050F + 0.008F, -0.52F, kIron);
    }
}

void pushDagger(MeshData& mesh) {
    // A short double-edged blade from a crossguard, a wrapped grip, a pommel.
    const Rgba8 wrap = shade(kWood, 0.55F);
    along(mesh, Vec3{0.0F, 0.0F, 0.066F}, Vec3{0.0F, 0.0F, -0.054F},
          {ring(0.0F, 0.014F, 0.014F, kIron), ring(0.010F, 0.020F, 0.020F, kIron), ring(0.010F, 0.016F, 0.016F, wrap),
           ring(0.104F, 0.017F, 0.017F, wrap), ring(0.120F, 0.019F, 0.019F, kIron)},
          6);
    block(mesh, -0.050F, -0.012F, -0.070F, 0.050F, 0.012F, -0.052F, kIron);
    along(mesh, Vec3{0.0F, 0.0F, -0.066F}, Vec3{0.0F, 0.0F, -0.386F},
          {ring(0.0F, 0.016F, 0.0045F, kSteel), ring(0.15F, 0.0145F, 0.0050F, kSteel),
           ring(0.26F, 0.009F, 0.0040F, shade(kSteel, 1.06F)), ring(0.32F, 0.0015F, 0.0015F, kSteel)},
          4);
}

void pushSword(MeshData& mesh) {
    // The docks' cutlass: a broad blade with a fuller, a disc guard and
    // knuckle bow, a wrapped grip, an iron pommel.
    const Rgba8 wrap = shade(kWood, 0.5F);
    along(mesh, Vec3{0.0F, 0.0F, 0.078F}, Vec3{0.0F, 0.0F, -0.056F},
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.014F, 0.026F, 0.026F, kIron), ring(0.014F, 0.019F, 0.019F, wrap),
           ring(0.118F, 0.020F, 0.020F, wrap), ring(0.134F, 0.016F, 0.016F, kIron)},
          6);
    along(mesh, Vec3{0.0F, 0.0F, -0.056F}, Vec3{0.0F, 0.0F, -0.071F},
          {ring(0.0F, 0.060F, 0.060F, shade(kIron, 0.85F)), ring(0.015F, 0.060F, 0.060F, kIron)}, 8);
    block(mesh, -0.095F, -0.012F, -0.074F, 0.095F, 0.012F, -0.056F, kIron);
    along(mesh, Vec3{0.0F, 0.0F, -0.071F}, Vec3{0.0F, 0.0F, -0.916F},
          {ring(0.0F, 0.024F, 0.0065F, kSteel), ring(0.30F, 0.026F, 0.0065F, kSteel),
           ring(0.62F, 0.028F, 0.0060F, shade(kSteel, 1.04F)), ring(0.76F, 0.020F, 0.0045F, kSteel),
           ring(0.845F, 0.0015F, 0.0015F, kSteel)},
          4);
    // The fuller, a shade darker down the middle of the flat.
    along(mesh, Vec3{0.0F, 0.0F, -0.13F}, Vec3{0.0F, 0.0F, -0.78F},
          {ring(0.0F, 0.006F, 0.0072F, shade(kSteel, 0.72F)), ring(0.65F, 0.0045F, 0.0066F, shade(kSteel, 0.72F))},
          4);
}

// PHASE 9: the things the Kit puts in the hand. The same frame as the club
// and the sword: the grip through the fist at the origin, the business end
// down -Z, the flats of a blade facing up.

void pushCutlass(MeshData& mesh) {
    // The docks' own short blade: a wrapped grip, a cup guard over the
    // knuckles and a bow round them, and a single-edged blade that broadens
    // and sweeps back to its point -- a sabre's curve, not a sword's line.
    // (Authored edge to +X, spine to -X; the quarter turn puts the edge to
    // the knuckles.)
    const Rgba8 wrap = shade(kWood, 0.5F);
    along(mesh, Vec3{0.0F, 0.0F, 0.070F}, Vec3{0.0F, 0.0F, -0.056F},
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.014F, 0.025F, 0.025F, kIron), ring(0.014F, 0.018F, 0.018F, wrap),
           ring(0.112F, 0.019F, 0.019F, wrap), ring(0.126F, 0.016F, 0.016F, kIron)},
          6);
    // The cup: open towards the hand, a bowl over the knuckles' side.
    along(mesh, Vec3{0.0F, 0.0F, -0.052F}, Vec3{0.0F, 0.0F, -0.090F},
          {ring(0.0F, 0.064F, 0.060F, shade(kIron, 0.78F)), ring(0.024F, 0.070F, 0.066F, shade(kIron, 0.9F)),
           ring(0.038F, 0.040F, 0.040F, kIron), ring(0.038F, 0.020F, 0.020F, kIron)},
          8);
    // The knuckle bow: out of the cup's rim, round outside the fingers, in
    // to the pommel.
    const Vec3 bow[4] = {Vec3{0.052F, 0.0F, -0.064F}, Vec3{0.074F, 0.0F, -0.028F}, Vec3{0.076F, 0.0F, 0.040F},
                         Vec3{0.026F, 0.0F, 0.072F}};
    for (int i = 0; i < 3; ++i) {
        along(mesh, bow[i], bow[i + 1], {ring(0.0F, 0.0065F, 0.0065F, kIron), ring(0.09F, 0.0065F, 0.0065F, kIron)}, 6);
    }
    // The blade, station by station: the edge (+X), and the spine's two
    // corners, the centre line sweeping back towards the spine as it goes.
    constexpr int kStations = 9;
    Vec3 edge[kStations];
    Vec3 top[kStations];
    Vec3 under[kStations];
    for (int i = 0; i < kStations; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kStations - 1);
        const float z = -0.086F - 0.70F * t;
        const float spine = -0.012F - 0.060F * t * t;
        const float width = t < 0.78F ? 0.026F + 0.014F * t : (0.026F + 0.014F * 0.78F) * (1.0F - t) / 0.22F;
        const float thick = 0.0034F * (1.0F - 0.6F * t);
        edge[i] = Vec3{spine + width, 0.0F, z};
        top[i] = Vec3{spine, thick, z};
        under[i] = Vec3{spine, -thick, z};
    }
    for (int i = 0; i + 1 < kStations; ++i) {
        const Vec3 inside{(edge[i].x + top[i].x) * 0.5F + 0.002F, 0.0F, (edge[i].z + edge[i + 1].z) * 0.5F};
        faceAway(mesh, edge[i], edge[i + 1], top[i + 1], top[i], inside, shade(kSteel, 1.06F));
        faceAway(mesh, under[i], under[i + 1], edge[i + 1], edge[i], inside, shade(kSteel, 0.96F));
        faceAway(mesh, top[i], top[i + 1], under[i + 1], under[i], inside, shade(kSteel, 0.78F));
    }
}

void pushHatchet(MeshData& mesh) {
    // A short haft to a cleaver head: the iron eye, a broad blade standing
    // up off it, its edge forward, and a stub of a poll under.
    along(mesh, Vec3{0.0F, 0.0F, 0.075F}, Vec3{0.0F, 0.0F, -0.45F},
          {ring(0.0F, 0.019F, 0.019F, shade(kWood, 0.7F)), ring(0.10F, 0.019F, 0.019F, shade(kWood, 0.55F)),
           ring(0.20F, 0.020F, 0.020F, kWood), ring(0.525F, 0.023F, 0.023F, shade(kWood, 0.9F))},
          6);
    block(mesh, -0.026F, -0.030F, -0.45F, 0.026F, 0.032F, -0.37F, kIron);
    block(mesh, -0.012F, 0.032F, -0.47F, 0.012F, 0.140F, -0.35F, kSteel);
    block(mesh, -0.006F, 0.040F, -0.485F, 0.006F, 0.146F, -0.47F, shade(kSteel, 1.08F));
    block(mesh, -0.018F, -0.060F, -0.44F, 0.018F, -0.030F, -0.38F, shade(kIron, 0.85F));
}

void pushMace(MeshData& mesh) {
    // The club's wrapped grip to an iron head of six flanges.
    const Rgba8 wrap = shade(kWood, 0.55F);
    along(mesh, Vec3{0.0F, 0.0F, 0.075F}, Vec3{0.0F, 0.0F, -0.42F},
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.020F, 0.030F, 0.030F, kIron), ring(0.020F, 0.021F, 0.021F, wrap),
           ring(0.17F, 0.021F, 0.021F, wrap), ring(0.17F, 0.020F, 0.020F, kWood), ring(0.495F, 0.022F, 0.022F, kWood)},
          6);
    along(mesh, Vec3{0.0F, 0.0F, -0.40F}, Vec3{0.0F, 0.0F, -0.58F},
          {ring(0.0F, 0.024F, 0.024F, kIron), ring(0.03F, 0.042F, 0.042F, kIron), ring(0.13F, 0.046F, 0.046F, kIron),
           ring(0.16F, 0.024F, 0.024F, kIron), ring(0.18F, 0.010F, 0.010F, kIron)},
          6);
    // The flanges grow out of the head: each fin runs from inside the
    // head's wall to its outer edge, no daylight between.
    for (const float sgn : {-1.0F, 1.0F}) {
        const float in = sgn * 0.032F;
        const float out = sgn * 0.074F;
        block(mesh, std::min(in, out), -0.005F, -0.545F, std::max(in, out), 0.005F, -0.435F, shade(kIron, 0.9F));
        block(mesh, -0.005F, std::min(in, out), -0.545F, 0.005F, std::max(in, out), -0.435F, shade(kIron, 0.9F));
    }
}

void pushMaul(MeshData& mesh) {
    // Two hands' worth: a long haft (the left hand rides it a span above
    // the right) to a sledge head across the line, so even end-on it is a
    // hammer and not a stick.
    along(mesh, Vec3{0.0F, 0.0F, 0.10F}, Vec3{0.0F, 0.0F, -0.78F},
          {ring(0.0F, 0.022F, 0.022F, shade(kIron, 0.7F)), ring(0.02F, 0.023F, 0.023F, shade(kWood, 0.45F)),
           ring(0.16F, 0.023F, 0.023F, shade(kWood, 0.45F)), ring(0.16F, 0.024F, 0.024F, shade(kWood, 0.62F)),
           ring(0.80F, 0.026F, 0.026F, shade(kWood, 0.58F)), ring(0.80F, 0.031F, 0.031F, kIron),
           ring(0.88F, 0.031F, 0.031F, kIron)},
          6);
    // Black iron, not a toy: a sooty block of a head, its two striking
    // faces a plate proud and a shade darker, an iron band round its waist.
    const Rgba8 head = shade(kIron, 0.74F);
    block(mesh, -0.118F, -0.058F, -0.855F, 0.118F, 0.058F, -0.725F, head);
    block(mesh, -0.136F, -0.064F, -0.861F, -0.118F, 0.064F, -0.719F, shade(kIron, 0.56F));
    block(mesh, 0.118F, -0.064F, -0.861F, 0.136F, 0.064F, -0.719F, shade(kIron, 0.56F));
    block(mesh, -0.030F, -0.062F, -0.859F, 0.030F, 0.062F, -0.721F, shade(kIron, 0.92F));
}

void pushBoardingAxe(MeshData& mesh) {
    // The same long haft to a broad bearded blade (to +X, the knuckles'
    // side after the quarter turn) and a hooked spike behind: a hook for a
    // rail and an edge for a rope, an axe at a glance.
    along(mesh, Vec3{0.0F, 0.0F, 0.10F}, Vec3{0.0F, 0.0F, -0.89F},
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.02F, 0.021F, 0.021F, shade(kWood, 0.8F)),
           ring(0.50F, 0.022F, 0.022F, kWood), ring(0.99F, 0.022F, 0.022F, shade(kWood, 0.9F))},
          6);
    // The eye and its cap.
    block(mesh, -0.030F, -0.030F, -0.870F, 0.030F, 0.030F, -0.740F, kIron);
    block(mesh, -0.018F, -0.018F, -0.892F, 0.018F, 0.018F, -0.870F, shade(kIron, 0.8F));
    // The cheek, the blade, its beard and the bright edge.
    block(mesh, 0.030F, -0.011F, -0.860F, 0.110F, 0.011F, -0.750F, shade(kIron, 0.92F));
    block(mesh, 0.110F, -0.008F, -0.905F, 0.205F, 0.008F, -0.700F, shade(kSteel, 0.90F));
    block(mesh, 0.125F, -0.008F, -0.700F, 0.195F, 0.008F, -0.600F, shade(kSteel, 0.86F));
    block(mesh, 0.203F, -0.005F, -0.920F, 0.220F, 0.005F, -0.595F, shade(kSteel, 1.10F));
    // The spike behind, hooked a little down the haft.
    along(mesh, Vec3{-0.028F, 0.0F, -0.805F}, Vec3{-0.175F, 0.0F, -0.770F},
          {ring(0.0F, 0.022F, 0.016F, kIron), ring(0.08F, 0.012F, 0.010F, kIron), ring(0.151F, 0.002F, 0.002F, kIron)},
          6);
}

/// THE SHIELD, about its own centre, its inner face to the eye (+Z) as the
/// arm that carries it sees it. ONE SHIELD LOOK, the figures' and the
/// ground's: a ROUND shield, twenty sides -- oak planks with their seams, a
/// dark iron rim round the edge, a domed iron boss standing out of the outer
/// face (-Z), and behind the boss the dark hollow with the grip bar across
/// it at kViewmodelShieldGrip, where the left hand closes. The buckler is a
/// small all-iron round with its boss. Matte colours: nothing here shines.
void pushShield(MeshData& mesh, ViewmodelShield shield) {
    if (shield == ViewmodelShield::None) {
        return;
    }
    const bool round = shield == ViewmodelShield::RoundShield;
    const float r = round ? 0.27F : 0.15F;
    const Rgba8 face = round ? kOak : shade(kIron, 0.86F);
    const Rgba8 rim = round ? kRimIron : shade(kRimIron, 0.92F);
    const Rgba8 boss = kBossIron;
    lathe(mesh, {Turn{0.0F, 0.0F, face}, Turn{0.0F, r * 0.93F, face}, Turn{0.0F, r * 0.93F, rim},
                 Turn{-0.004F, r, rim}, Turn{-0.024F, r, rim}, Turn{-0.030F, r * 0.93F, shade(rim, 0.9F)},
                 Turn{-0.030F, r * 0.93F, shade(face, 0.95F)}, Turn{-0.040F, r * 0.32F, shade(face, 0.95F)},
                 Turn{-0.040F, r * 0.32F, shade(boss, 0.85F)}, Turn{-0.046F, r * 0.27F, boss},
                 Turn{-0.068F, r * 0.22F, boss}, Turn{-0.084F, r * 0.12F, shade(boss, 1.05F)},
                 Turn{-0.089F, 0.0F, shade(boss, 1.08F)}});
    if (round) {
        // The planks' seams down the inner face.
        for (const float x : {-0.180F, -0.090F, 0.090F, 0.180F}) {
            const float chord = std::sqrt(std::max(0.0F, r * r * 0.86F - x * x));
            block(mesh, x - 0.004F, -chord, 0.0F, x + 0.004F, chord, 0.004F, shade(kOak, 0.56F));
        }
        // Behind the boss the middle seam stops at the hollow.
        const float chord = r * 0.927F;
        block(mesh, -0.004F, r * 0.30F, 0.0F, 0.004F, chord, 0.004F, shade(kOak, 0.56F));
        block(mesh, -0.004F, -chord, 0.0F, 0.004F, -r * 0.30F, 0.004F, shade(kOak, 0.56F));
    }
    // The hollow behind the boss, and the grip bar across it.
    const float hollow = r * 0.26F;
    block(mesh, -hollow, -hollow, 0.0F, hollow, hollow, 0.003F, Rgba8{30, 26, 22, 255});
    const Vec3 g = kViewmodelShieldGrip;
    block(mesh, -hollow - 0.026F, g.y - 0.011F, 0.004F, hollow + 0.026F, g.y + 0.011F, g.z + 0.010F,
          shade(kWood, 0.48F));
    for (const float x : {-hollow - 0.016F, hollow + 0.016F}) {
        block(mesh, x - 0.008F, g.y - 0.014F, 0.003F, x + 0.008F, g.y + 0.014F, g.z + 0.013F, rim);
    }
}

/// The light where the body stands, the actor rule: ambient + max(baked,
/// dynamic), clamped near 1 so a hand in a lamp pool is lit, not blown out.
[[nodiscard]] Rgba8 standingTint(const render::SkyState& sky, const render::Rgb& baked,
                                 const render::Rgb& dynamic) noexcept {
    const auto ch = [](float ambient, float b, float d) {
        const float light = std::min(1.15F, ambient + std::max(b, d));
        return static_cast<std::uint8_t>(std::clamp(light * 255.0F, 0.0F, 255.0F));
    };
    return Rgba8{ch(sky.ambient.r, baked.r, dynamic.r), ch(sky.ambient.g, baked.g, dynamic.g),
                 ch(sky.ambient.b, baked.b, dynamic.b), 255};
}

[[nodiscard]] Vec3 lerp(const Vec3& a, const Vec3& b, float t) noexcept {
    return Vec3{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

[[nodiscard]] Vec3 add(const Vec3& a, const Vec3& b) noexcept {
    return Vec3{a.x + b.x, a.y + b.y, a.z + b.z};
}

[[nodiscard]] float clamp01(float v) noexcept { return std::clamp(v, 0.0F, 1.0F); }

[[nodiscard]] float easeOut(float k) noexcept { return 1.0F - (1.0F - k) * (1.0F - k); }

[[nodiscard]] float smooth(float k) noexcept { return k * k * (3.0F - 2.0F * k); }

/// One hand's transform: where the fist is and how it is turned.
struct HandPose {
    Vec3 position;
    Vec3 rotation;
};

/// The rest pose for a side (-1 left, +1 right): the fists raised at the
/// lower corners of the view, knuckles up, turned a little in.
[[nodiscard]] HandPose idlePose(float side) noexcept {
    HandPose pose;
    pose.position = Vec3{side * 0.36F, side < 0.0F ? -0.29F : -0.27F, -0.66F};
    pose.rotation = Vec3{0.35F, side * 0.25F, 0.0F};
    return pose;
}

/// The wind-up of the striking hand at a charge fraction: pulled back
/// towards the eye, up and out, cocked at the wrist.
[[nodiscard]] HandPose windupPose(float side, float f) noexcept {
    HandPose pose = idlePose(side);
    pose.position = add(pose.position, Vec3{side * 0.10F * f, 0.10F * f, 0.18F * f});
    pose.rotation = add(pose.rotation, Vec3{0.55F * f, 0.0F, side * 0.15F * f});
    return pose;
}

/// The other hand while one charges: comes in a little, as a guard.
[[nodiscard]] HandPose guardPose(float side, float f) noexcept {
    HandPose pose = idlePose(side);
    pose.position = add(pose.position, Vec3{-side * 0.05F * f, 0.05F * f, -0.02F * f});
    return pose;
}

/// STANCE (combat feel): the hands DOWN -- fighting mode off. The arms hang
/// at the sides, dropped and let out, so only the top of each fist shows at
/// the bottom edge of the frame (the fist's top-front corner lands near row
/// 169 of 180 under the 55-degree field): the tell that the hands exist, and
/// the raise on the first Attack press is the whole fighting-mode moment.
[[nodiscard]] HandPose loweredPose(float side) noexcept {
    HandPose pose;
    pose.position = Vec3{side * 0.34F, side < 0.0F ? -0.39F : -0.375F, -0.64F};
    pose.rotation = Vec3{0.10F, side * 0.25F, side * 0.12F};
    return pose;
}

constexpr float kDegToRad = kPi / 180.0F;

/// The framings, solved off the clips' joint positions (the block clip's
/// guard frame for the fists, its blade-across frame for the sword, the
/// spell clip's raised off hand for the cast) and tuned on frames. Yaw is
/// the half turn less the body's own turn to the left: the sword's hip
/// stance and the cast's thrown hand both come round into frame when the
/// body faces a little left of the eye's line.
[[nodiscard]] constexpr ViewmodelRigPlacement placementOf(Vec3 offset, float turnLeftDegrees,
                                                          float pitchDegrees) noexcept {
    return ViewmodelRigPlacement{offset, kViewmodelRigYaw - turnLeftDegrees * kDegToRad,
                                 pitchDegrees * kDegToRad};
}
constexpr ViewmodelRigPlacement kFistsGuard = placementOf(Vec3{0.10F, -1.34F, 0.14F}, 8.0F, 35.0F);
constexpr ViewmodelRigPlacement kFistsBlock = placementOf(Vec3{0.0F, -1.22F, -0.41F}, 0.0F, 10.0F);
/// The punches lunge: the shoulder comes half a metre forward through the
/// clip, so the rig sits further back and barely leans for them, the
/// shoulders behind the near plane in every frame and the fist flying in
/// from the lower right to the middle rather than up through the eye.
constexpr ViewmodelRigPlacement kFistsPunch = placementOf(Vec3{0.0F, -1.27F, 0.45F}, 0.0F, 10.0F);
constexpr ViewmodelRigPlacement kSwordGuard = placementOf(Vec3{0.40F, -2.04F, 0.28F}, 10.0F, 70.0F);
constexpr ViewmodelRigPlacement kSwordBlock = placementOf(Vec3{0.30F, -1.96F, 0.28F}, 10.0F, 75.0F);
constexpr ViewmodelRigPlacement kCastPlacement = placementOf(Vec3{0.30F, -1.88F, -0.24F}, 20.0F, -10.0F);
/// The swing's last third eases the placement back to the guard, so the
/// fall back to Idle lands on the framing it left.
constexpr float kSwingReturnFrom = 0.7F;
/// HANDS DOWN: the rig drops this far below its guard framing, so the arms
/// at the hips are under the bottom edge -- Oblivion's sheathed state shows
/// nothing, and the block clip's first frame at the guard framing put a
/// forearm across the near plane instead. The stance flip eases the rig
/// back up while the clip raises the hands, so the guard rises into view.
constexpr float kLoweredDrop = 0.9F;
/// A HELD THING with the hands down drops half as far: the hilt and the guard
/// stay in the bottom of the frame, carried at the side, where bare fists
/// show nothing at all.
constexpr float kLoweredDropArmed = 0.32F;
[[nodiscard]] ViewmodelRigPlacement lerp(const ViewmodelRigPlacement& a, const ViewmodelRigPlacement& b,
                                         float t) noexcept {
    ViewmodelRigPlacement out;
    out.offset = Vec3{a.offset.x + (b.offset.x - a.offset.x) * t, a.offset.y + (b.offset.y - a.offset.y) * t,
                      a.offset.z + (b.offset.z - a.offset.z) * t};
    out.yaw = a.yaw + (b.yaw - a.yaw) * t;
    out.pitch = a.pitch + (b.pitch - a.pitch) * t;
    return out;
}


/// How far down the hands are, 0 raised .. 1 hanging: non-zero only in
/// Idle (every other state has them up by the sim's own rules), easing
/// across a stance flip over ViewmodelMachine::kStanceSteps.
[[nodiscard]] float loweredAmount(const ViewmodelPose& pose) noexcept {
    if (pose.state != ViewmodelState::Idle) {
        return 0.0F;
    }
    const float target = pose.handsUp ? 0.0F : 1.0F;
    if (pose.stanceSteps >= ViewmodelMachine::kStanceSteps) {
        return target;
    }
    const float e = smooth(static_cast<float>(pose.stanceSteps) /
                           static_cast<float>(ViewmodelMachine::kStanceSteps));
    const float from = 1.0F - target;
    return from + (target - from) * e;
}

// ROUND 3: THE HANDS BY WHAT THEY HOLD. Every placeholder hand is a FRAME in
// view space -- an origin (the middle of its grip) and where its three axes
// point -- turned into the part's pitch/yaw/roll at the end. An armed hand's
// frame comes from an AIM: where the grip is, which way the thing in it
// points (the hand's -Z), and the elbow its forearm runs to; the knuckles
// (+Y) then face away from the forearm, so the hand turns about the grip to
// sit on its own wrist instead of being bent back off it.

[[nodiscard]] Vec3 sub(const Vec3& a, const Vec3& b) noexcept { return Vec3{a.x - b.x, a.y - b.y, a.z - b.z}; }

[[nodiscard]] Vec3 times(const Vec3& a, float k) noexcept { return Vec3{a.x * k, a.y * k, a.z * k}; }

[[nodiscard]] float dot(const Vec3& a, const Vec3& b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }

[[nodiscard]] Vec3 cross(const Vec3& a, const Vec3& b) noexcept {
    return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

[[nodiscard]] Vec3 unit(const Vec3& v, const Vec3& fallback) noexcept {
    const float length = std::sqrt(dot(v, v));
    return length > 1e-6F ? times(v, 1.0F / length) : fallback;
}

/// A local vector turned by a part's rotation: roll (Z), then pitch (X),
/// then yaw (Y) -- scene.hpp's order, the adapter's partTransform.
[[nodiscard]] Vec3 turned(const Vec3& rotation, const Vec3& v) noexcept {
    const float cz = std::cos(rotation.z);
    const float sz = std::sin(rotation.z);
    const Vec3 a{v.x * cz - v.y * sz, v.x * sz + v.y * cz, v.z};
    const float cx = std::cos(rotation.x);
    const float sx = std::sin(rotation.x);
    const Vec3 b{a.x, a.y * cx - a.z * sx, a.y * sx + a.z * cx};
    const float cy = std::cos(rotation.y);
    const float sy = std::sin(rotation.y);
    return Vec3{b.x * cy + b.z * sy, b.y, -b.x * sy + b.z * cy};
}

/// A frame: its origin in view space and where its local axes point.
struct Frame {
    Vec3 at;
    Vec3 x{1.0F, 0.0F, 0.0F};
    Vec3 y{0.0F, 1.0F, 0.0F};
    Vec3 z{0.0F, 0.0F, 1.0F};
};

[[nodiscard]] Vec3 pointIn(const Frame& f, const Vec3& local) noexcept {
    return add(f.at, add(add(times(f.x, local.x), times(f.y, local.y)), times(f.z, local.z)));
}

/// The pitch/yaw/roll that turns the local axes onto the frame's (the
/// inverse of turned()): R = Ry(yaw) Rx(pitch) Rz(roll), so the local +Z
/// lands on (cos p sin y, -sin p, cos p cos y), and the roll is read off
/// where +X and +Y land in height.
[[nodiscard]] HandPose poseOf(const Frame& f) noexcept {
    HandPose pose;
    pose.position = f.at;
    const float pitch = std::asin(std::clamp(-f.z.y, -1.0F, 1.0F));
    if (std::cos(pitch) > 1e-4F) {
        pose.rotation = Vec3{pitch, std::atan2(f.z.x, f.z.z), std::atan2(f.x.y, f.y.y)};
    } else {
        pose.rotation = Vec3{pitch, 0.0F, std::atan2(-f.y.x, f.x.x)};
    }
    return pose;
}

/// A frame from a forward axis (its -Z) and an approximate up (its +Y).
[[nodiscard]] Frame frameFacing(const Vec3& at, const Vec3& forward, const Vec3& up) noexcept {
    Frame f;
    f.at = at;
    const Vec3 ahead = unit(forward, Vec3{0.0F, 0.0F, -1.0F});
    Vec3 top = sub(up, times(ahead, dot(up, ahead)));
    top = unit(top, unit(cross(ahead, Vec3{1.0F, 0.0F, 0.0F}), Vec3{0.0F, 1.0F, 0.0F}));
    f.z = times(ahead, -1.0F);
    f.y = top;
    f.x = cross(f.y, f.z);
    return f;
}

/// A hand's AIM: the grip's middle, the way the held thing points from it,
/// the elbow its forearm runs to.
struct Aim {
    Vec3 at;
    Vec3 tip;
    Vec3 elbow;
};

[[nodiscard]] Aim lerp(const Aim& a, const Aim& b, float t) noexcept {
    return Aim{lerp(a.at, b.at, t), unit(lerp(a.tip, b.tip, t), b.tip), lerp(a.elbow, b.elbow, t)};
}

[[nodiscard]] Aim moved(const Aim& a, const Vec3& by) noexcept { return Aim{add(a.at, by), a.tip, a.elbow}; }

/// The grip frame for an aim: -Z down the held thing, +Y (the knuckles) as
/// far from the forearm as the grip allows.
[[nodiscard]] Frame gripFrame(const Aim& aim) noexcept {
    const Vec3 tip = unit(aim.tip, Vec3{0.0F, 1.0F, 0.0F});
    const Vec3 away = times(unit(sub(aim.elbow, aim.at), Vec3{0.0F, -1.0F, 0.0F}), -1.0F);
    return frameFacing(aim.at, tip, away);
}

/// The frame a phase 6 fist pose puts the hand in: the old fist's knuckles
/// were its -Z, its thumb its inner side (-X on the right), so those are
/// this hand's +Y and -Z.
[[nodiscard]] Frame fistFrame(const HandPose& pose, float side) noexcept {
    const Vec3 thumb = turned(pose.rotation, Vec3{-side, 0.0F, 0.0F});
    const Vec3 knuckles = turned(pose.rotation, Vec3{0.0F, 0.0F, -1.0F});
    return frameFacing(pose.position, thumb, knuckles);
}

/// The forearm's frame: from the wrist (a point of the hand's frame) down
/// its +Z to the elbow and on.
[[nodiscard]] Frame forearmFrame(const Frame& hand, float side, float grip, const Vec3& elbow) noexcept {
    const Vec3 wrist = pointIn(hand, wristOf(side, grip));
    const Vec3 run = unit(sub(elbow, wrist), Vec3{0.0F, -0.6F, 0.8F});
    // +Y of the sleeve: the hand's back, kept square to the sleeve.
    return frameFacing(wrist, times(run, -1.0F), times(hand.x, -side));
}

/// The grip radius a kind's hand closes round: a haft, a hilt, or nothing.
[[nodiscard]] float gripRadiusOf(ViewmodelKind kind, ViewmodelPartId part) noexcept {
    if (kind == ViewmodelKind::Fists) {
        return 0.009F;
    }
    if (viewmodelTwoHanded(kind)) {
        return 0.024F;
    }
    return part == ViewmodelPartId::RightFist ? 0.020F : 0.009F;
}

// THE ARMED TABLES, view space (+X right, +Y up, -Z ahead; tiles). A one-
// handed weapon: carried with the hands DOWN low on the right, blade forward
// and up, the whole of it in the frame; raised to the guard, the blade up
// before the right eye; pulled up and back over the shoulder for the wind-
// up; cut down and across ONTO the reticle (contactAim); held across the
// bottom of the frame to block -- under the face of whoever is on the
// reticle, never over it.
constexpr Aim kOneDown{Vec3{0.27F, -0.25F, -0.64F}, Vec3{0.18F, 0.48F, -0.86F}, Vec3{0.66F, -0.62F, -0.32F}};
constexpr Aim kOneGuard{Vec3{0.25F, -0.19F, -0.64F}, Vec3{0.08F, 0.80F, -0.60F}, Vec3{0.64F, -0.56F, -0.32F}};
constexpr Aim kOneWindup{Vec3{0.33F, -0.07F, -0.60F}, Vec3{0.30F, 0.84F, 0.44F}, Vec3{0.70F, -0.48F, -0.26F}};
constexpr Aim kOneParry{Vec3{0.26F, -0.27F, -0.60F}, Vec3{-0.94F, 0.30F, -0.16F}, Vec3{0.62F, -0.62F, -0.26F}};
// A two-hander: the right hand low on the haft and the left a span up it,
// the head up -- carried at the right with the hands down, raised a little
// at the guard (still at the right), heaved back over the right shoulder
// with the head up in the frame's top right corner, brought down and across
// ONTO the reticle (contactAim), and held across the bottom of the frame
// to block. Only the blow itself crosses the middle: at rest, wound up or
// guarding, the man on the reticle is seen.
constexpr Aim kTwoDown{Vec3{0.30F, -0.29F, -0.62F}, Vec3{0.12F, 0.68F, -0.72F}, Vec3{0.66F, -0.64F, -0.32F}};
constexpr Aim kTwoGuard{Vec3{0.27F, -0.25F, -0.64F}, Vec3{0.06F, 0.78F, -0.62F}, Vec3{0.64F, -0.60F, -0.32F}};
constexpr Aim kTwoWindup{Vec3{0.22F, -0.20F, -0.74F}, Vec3{0.66F, 0.70F, -0.27F}, Vec3{0.62F, -0.56F, -0.40F}};
constexpr Aim kTwoParry{Vec3{0.30F, -0.26F, -0.60F}, Vec3{-0.95F, 0.15F, -0.15F}, Vec3{0.62F, -0.62F, -0.26F}};
/// How far up the haft the left hand closes, and where its elbow sits from
/// it: below, a little in and back, so the forearm on a haft comes up from
/// the bottom edge under the hand rather than across the whole frame.
constexpr float kTwoHandSpan = 0.24F;
constexpr Vec3 kTwoLeftElbowFrom{-0.30F, -0.66F, 0.25F};
// The other hand, empty, beside a one-hander: a loose fist at the lower
// left, thumb up -- down at the hip with the hands down -- that comes in a
// little as a guard, and opens forward at the middle for a cast.
constexpr Aim kLeftDown{Vec3{-0.35F, -0.37F, -0.64F}, Vec3{0.18F, 0.86F, -0.48F}, Vec3{-0.64F, -0.66F, -0.32F}};
constexpr Aim kLeftGuard{Vec3{-0.33F, -0.26F, -0.66F}, Vec3{0.24F, 0.92F, -0.30F}, Vec3{-0.62F, -0.58F, -0.32F}};
constexpr Aim kLeftWard{Vec3{-0.24F, -0.18F, -0.62F}, Vec3{0.34F, 0.90F, -0.26F}, Vec3{-0.58F, -0.58F, -0.28F}};
constexpr Aim kLeftCast{Vec3{-0.11F, -0.05F, -0.86F}, Vec3{0.18F, 0.95F, -0.25F}, Vec3{-0.50F, -0.56F, -0.36F}};

/// How far the held thing's business end sits from the middle of the grip,
/// down its -Z: nine tenths of the way to its far end (the point, the middle
/// of a head).
[[nodiscard]] float reachOf(ViewmodelKind kind) noexcept {
    switch (kind) {
        case ViewmodelKind::Club: return 0.59F;
        case ViewmodelKind::Dagger: return 0.35F;
        case ViewmodelKind::Sword: return 0.82F;
        case ViewmodelKind::Cutlass: return 0.71F;
        case ViewmodelKind::Hatchet: return 0.44F;
        case ViewmodelKind::Mace: return 0.52F;
        case ViewmodelKind::Maul: return 0.78F;
        case ViewmodelKind::BoardingAxe: return 0.83F;
        case ViewmodelKind::Fists: return 0.0F;
    }
    return 0.0F;
}

/// THE BLOW LANDS ON THE RETICLE. A swing's far point: the hand out at the
/// right at shoulder height, so the blade lies ACROSS the picture rather
/// than down the eye's line (a two-hander's hands lower, both on it), the
/// held thing laid from it so its business end sits on the eye's line a
/// hair under the reticle -- on the chest or the face of whoever stands
/// there -- whatever its length.
[[nodiscard]] Aim contactAim(ViewmodelKind kind) noexcept {
    const bool two = viewmodelTwoHanded(kind);
    Aim aim;
    aim.at = two ? Vec3{0.17F, -0.21F, -0.66F} : Vec3{0.30F, 0.00F, -0.56F};
    aim.elbow = two ? Vec3{0.50F, -0.60F, -0.36F} : Vec3{0.62F, -0.42F, -0.30F};
    const Vec3 ray = unit(Vec3{0.0185F, -0.0208F, -1.0F}, Vec3{0.0F, 0.0F, -1.0F});
    const float reach = reachOf(kind);
    const float along = dot(ray, aim.at);
    const float spare = along * along - dot(aim.at, aim.at) + reach * reach;
    const float t = along + std::sqrt(std::max(0.0F, spare));
    aim.tip = unit(sub(times(ray, t), aim.at), Vec3{0.0F, 0.0F, -1.0F});
    return aim;
}

/// A shield's pose: its centre, which way its inner face looks (at the eye,
/// turned), and the elbow of the arm through it.
struct ShieldAim {
    Vec3 at;
    Vec3 inner;
    Vec3 elbow;
};

[[nodiscard]] ShieldAim lerp(const ShieldAim& a, const ShieldAim& b, float t) noexcept {
    return ShieldAim{lerp(a.at, b.at, t), unit(lerp(a.inner, b.inner, t), b.inner), lerp(a.elbow, b.elbow, t)};
}

// THE SHIELD, carried ready at the lower left whatever the stance -- its
// rim, its inner face and the hand on its grip in the frame's lower-left
// corner, turned in so the face reads -- and up at the left of the middle
// to block, the inner face square to the eye and its right rim short of the
// reticle, so the face across the way stays in view. The buckler is a fist's
// width, carried closer and higher.
constexpr ShieldAim kRoundCarry{Vec3{-0.49F, -0.31F, -0.88F}, Vec3{0.84F, 0.24F, 0.48F}, Vec3{-0.12F, -0.66F, -0.45F}};
constexpr ShieldAim kRoundBlock{Vec3{-0.36F, -0.08F, -0.70F}, Vec3{0.14F, 0.06F, 0.99F}, Vec3{-0.30F, -0.66F, -0.24F}};
constexpr ShieldAim kBucklerCarry{Vec3{-0.36F, -0.25F, -0.74F}, Vec3{0.82F, 0.24F, 0.52F}, Vec3{-0.12F, -0.66F, -0.42F}};
constexpr ShieldAim kBucklerBlock{Vec3{-0.24F, -0.07F, -0.60F}, Vec3{0.16F, 0.08F, 0.98F}, Vec3{-0.32F, -0.64F, -0.24F}};

[[nodiscard]] Frame shieldFrame(const ShieldAim& aim) noexcept {
    // The inner face is the shield's +Z; its +Y stays as near up as it can.
    return frameFacing(aim.at, times(aim.inner, -1.0F), Vec3{0.0F, 1.0F, 0.0F});
}

/// The left hand on a shield's grip: knuckles into the boss, the back of
/// the hand up, the thumb towards the body.
[[nodiscard]] Frame shieldHandFrame(const Frame& shield) noexcept {
    Frame f;
    f.at = pointIn(shield, kViewmodelShieldGrip);
    f.y = times(shield.z, -1.0F);
    f.z = times(shield.x, -1.0F);
    f.x = cross(f.y, f.z);
    return f;
}

[[nodiscard]] Rgba8 dressed(const Rgba8& light, const Rgba8& cloth) noexcept {
    const auto ch = [](std::uint8_t a, std::uint8_t b) {
        return static_cast<std::uint8_t>((static_cast<unsigned>(a) * static_cast<unsigned>(b) + 127U) / 255U);
    };
    return Rgba8{ch(light.r, cloth.r), ch(light.g, cloth.g), ch(light.b, cloth.b), 255};
}

}  // namespace

ViewmodelKind viewmodelKindOf(sim::Weapon weapon) noexcept {
    switch (weapon) {
        case sim::Weapon::Improvised:
        case sim::Weapon::Blunt:
        case sim::Weapon::Evictor:
            return ViewmodelKind::Club;
        case sim::Weapon::Edged:
            return ViewmodelKind::Sword;
        case sim::Weapon::Fists:
            return ViewmodelKind::Fists;
    }
    return ViewmodelKind::Fists;
}

std::string_view viewmodelKindName(ViewmodelKind kind) noexcept {
    switch (kind) {
        case ViewmodelKind::Fists: return "fists";
        case ViewmodelKind::Club: return "club";
        case ViewmodelKind::Dagger: return "dagger";
        case ViewmodelKind::Sword: return "sword";
        case ViewmodelKind::Cutlass: return "cutlass";
        case ViewmodelKind::Hatchet: return "hatchet";
        case ViewmodelKind::Mace: return "mace";
        case ViewmodelKind::Maul: return "maul";
        case ViewmodelKind::BoardingAxe: return "boarding_axe";
    }
    return "fists";
}

int viewmodelKindFromName(std::string_view name) noexcept {
    for (std::size_t k = 0; k < kViewmodelKindCount; ++k) {
        if (viewmodelKindName(static_cast<ViewmodelKind>(k)) == name) {
            return static_cast<int>(k);
        }
    }
    return -1;
}

bool viewmodelKindOfModel(std::string_view model, ViewmodelKind& out) noexcept {
    struct Row {
        std::string_view key;
        ViewmodelKind kind;
    };
    // The render keys a hand model is drawn for. The cudgel keeps the club;
    // the knife and the dagger share the dagger; everything else is a kind
    // of its own.
    constexpr Row kRows[] = {
        {"cudgel", ViewmodelKind::Club},        {"knife", ViewmodelKind::Dagger},
        {"dagger", ViewmodelKind::Dagger},      {"cutlass", ViewmodelKind::Cutlass},
        {"hatchet", ViewmodelKind::Hatchet},    {"mace", ViewmodelKind::Mace},
        {"maul", ViewmodelKind::Maul},          {"boarding_axe", ViewmodelKind::BoardingAxe},
    };
    for (const Row& row : kRows) {
        if (row.key == model) {
            out = row.kind;
            return true;
        }
    }
    return false;
}

ViewmodelKind viewmodelKindForItem(const sim::ItemDef* item) noexcept {
    if (item == nullptr) {
        return ViewmodelKind::Fists;
    }
    const std::string_view key = item->model.empty() ? std::string_view(item->id) : std::string_view(item->model);
    ViewmodelKind kind = ViewmodelKind::Fists;
    if (viewmodelKindOfModel(key, kind)) {
        return kind;
    }
    return viewmodelKindOf(item->weaponClass);
}

bool viewmodelTwoHanded(ViewmodelKind kind) noexcept {
    switch (kind) {
        case ViewmodelKind::Maul:
        case ViewmodelKind::BoardingAxe:
            return true;
        case ViewmodelKind::Fists:
        case ViewmodelKind::Club:
        case ViewmodelKind::Dagger:
        case ViewmodelKind::Sword:
        case ViewmodelKind::Cutlass:
        case ViewmodelKind::Hatchet:
        case ViewmodelKind::Mace:
            return false;
    }
    return false;
}

ViewmodelShield viewmodelShieldForItem(const sim::ItemDef* item) noexcept {
    if (item == nullptr || item->slot != sim::ItemSlot::OffHand) {
        return ViewmodelShield::None;
    }
    const std::string_view key = item->model.empty() ? std::string_view(item->id) : std::string_view(item->model);
    return key == "buckler" ? ViewmodelShield::Buckler : ViewmodelShield::RoundShield;
}

MeshData buildViewmodelShield(ViewmodelShield shield) {
    MeshData mesh;
    mesh.id = viewmodelShieldMeshId(shield);
    mesh.version = 1;
    pushShield(mesh, shield);
    return mesh;
}

std::string_view viewmodelRigFile(ViewmodelKind kind) noexcept {
    // ROUND 3, ONE ARM STYLE. The licensed clips are a one-handed body's:
    // a maul hung on Hand_R left the other fist floating mid-frame, a shield
    // made a third hand, and the guard frame put a one-hander's hand below
    // the frame with its blade growing out of the corner. Anything in the
    // hand is the placeholder arms, closed round what they hold, in every
    // build; the licensed arms throw the bare punches.
    return kind == ViewmodelKind::Fists ? "viewmodel_fists.glb" : std::string_view{};
}

ViewmodelDress viewmodelDressOf(GearBody body, GearHands hands) noexcept {
    // The figures' own kit palette (figure.cpp): the same cloth and iron on
    // the arms the eye sees as on the body in the street.
    ViewmodelDress dress;
    switch (body) {
        case GearBody::Gambeson:
            dress.sleeve = Rgba8{192, 178, 146, 255};
            break;
        case GearBody::Brigandine:
            dress.sleeve = Rgba8{110, 46, 40, 255};
            break;
        case GearBody::None:
        case GearBody::Coat:
            break;
    }
    switch (hands) {
        case GearHands::WorkGloves:
            dress.hands = Rgba8{124, 92, 60, 255};
            dress.gloved = true;
            break;
        case GearHands::Gauntlets:
            dress.hands = Rgba8{126, 132, 142, 255};
            dress.gloved = true;
            break;
        case GearHands::None:
            break;
    }
    return dress;
}

std::string_view viewmodelRigFileOf(std::uint8_t kind) noexcept {
    return kind < kViewmodelKindCount ? viewmodelRigFile(static_cast<ViewmodelKind>(kind))
                                      : std::string_view{};
}


ViewmodelRigPlacement viewmodelGuardPlacement(ViewmodelKind kind) noexcept {
    return kind == ViewmodelKind::Fists ? kFistsGuard : kSwordGuard;
}

ViewmodelRigPlacement viewmodelBlockPlacement(ViewmodelKind kind) noexcept {
    return kind == ViewmodelKind::Fists ? kFistsBlock : kSwordBlock;
}

ViewmodelRigPlacement viewmodelCastPlacement(ViewmodelKind kind) noexcept {
    (void)kind;
    return kCastPlacement;
}

ViewmodelRigPlacement viewmodelSwingPlacement(ViewmodelKind kind) noexcept {
    return kind == ViewmodelKind::Fists ? kFistsPunch : kSwordGuard;
}

ViewmodelRigClip viewmodelRigClip(ViewmodelKind kind, const ViewmodelPose& pose,
                                  std::int32_t hardHoldSteps) noexcept {
    const float holdSteps = static_cast<float>(std::max<std::int32_t>(1, hardHoldSteps));
    const bool armed = kind != ViewmodelKind::Fists;
    const float guard = armed ? kViewmodelSwordGuardFrame : kViewmodelGuardFrame;
    const float hold = armed ? kViewmodelSwordBlockHoldFrame : kViewmodelBlockHoldFrame;
    // The striking hand, the placeholder's own rule: a weapon is always in
    // the right hand; bare fists alternate, the first swing the right.
    const bool inFlight =
        pose.state == ViewmodelState::SwingLight || pose.state == ViewmodelState::SwingHard;
    const std::int32_t swingNumber = inFlight ? pose.swingSeq : pose.swingSeq + 1;
    const bool rightHand = armed || (swingNumber & 1) != 0;
    // The clip indices are the export's: 1/2 the two punches (right, left)
    // for the fists and a charge pose / the sword cut for the sword; 3/4
    // the same two punches again, or the sword cut and the swipe up. A
    // weapon's cock and swing are one clip (the swipe up, index 4) so the
    // strike carries straight on from the hold.
    const std::uint8_t swingClip = armed ? 4U : (rightHand ? 3U : 4U);
    const std::uint8_t cockClip = armed ? 4U : (rightHand ? 1U : 2U);
    const std::int32_t length = render::viewmodelStateSteps(pose.state);
    const float progress =
        length > 0 ? clamp01(static_cast<float>(pose.stateSteps) / static_cast<float>(length)) : 0.0F;
    ViewmodelRigClip out;
    switch (pose.state) {
        case ViewmodelState::Idle: {
            // The guard frame with the hands up, the first frame (the hips)
            // with them down, the clip's own motion between.
            out.clip = 5U;
            out.frame = guard * (1.0F - loweredAmount(pose));
            break;
        }
        case ViewmodelState::Charging: {
            out.clip = cockClip;
            out.frame = kViewmodelCockFrame * clamp01(static_cast<float>(pose.chargeSteps) / holdSteps);
            break;
        }
        case ViewmodelState::ChargedHard:
            out.clip = cockClip;
            out.frame = kViewmodelCockFrame;
            break;
        case ViewmodelState::SwingLight:
        case ViewmodelState::SwingHard:
            out.clip = swingClip;
            out.frame = kViewmodelCockFrame + (1.0F - kViewmodelCockFrame) * progress;
            break;
        case ViewmodelState::Block: {
            const float e = smooth(clamp01(static_cast<float>(pose.stateSteps) /
                                           static_cast<float>(kViewmodelEaseSteps)));
            out.clip = 5U;
            out.frame = guard + (hold - guard) * e;
            break;
        }
        case ViewmodelState::Cast:
            out.clip = 6U;
            out.frame = progress;
            break;
        case ViewmodelState::Hit:
            out.clip = 7U;
            out.frame = progress;
            break;
    }
    return out;
}

MeshData buildViewmodelPart(ViewmodelKind kind, ViewmodelPartId part) {
    MeshData mesh;
    mesh.id = viewmodelMeshId(kind, part);
    mesh.version = 1;
    switch (part) {
        case ViewmodelPartId::LeftArm:
        case ViewmodelPartId::RightArm:
            pushSleeve(mesh);
            break;
        case ViewmodelPartId::LeftCuff:
        case ViewmodelPartId::RightCuff:
            pushCuff(mesh);
            break;
        case ViewmodelPartId::LeftFist:
            pushHand(mesh, -1.0F, gripRadiusOf(kind, part));
            break;
        case ViewmodelPartId::RightFist:
            pushHand(mesh, 1.0F, gripRadiusOf(kind, part));
            break;
        case ViewmodelPartId::Weapon:
            switch (kind) {
                case ViewmodelKind::Club:
                    pushClub(mesh);
                    break;
                case ViewmodelKind::Dagger:
                    pushDagger(mesh);
                    break;
                case ViewmodelKind::Sword:
                    pushSword(mesh);
                    break;
                case ViewmodelKind::Cutlass:
                    pushCutlass(mesh);
                    break;
                case ViewmodelKind::Hatchet:
                    pushHatchet(mesh);
                    break;
                case ViewmodelKind::Mace:
                    pushMace(mesh);
                    break;
                case ViewmodelKind::Maul:
                    pushMaul(mesh);
                    break;
                case ViewmodelKind::BoardingAxe:
                    pushBoardingAxe(mesh);
                    break;
                case ViewmodelKind::Fists:
                    break;  // bare hands: an empty mesh, never put
            }
            // Edge (or striking face) to the knuckles; the hatchet was
            // authored that way already.
            if (kind != ViewmodelKind::Hatchet) {
                quarterTurn(mesh, 0);
            }
            break;
    }
    return mesh;
}

void putViewmodelMeshes(SceneDescription& scene) {
    for (std::uint32_t k = 0; k < kViewmodelKindCount; ++k) {
        const auto kind = static_cast<ViewmodelKind>(k);
        for (std::uint32_t p = 0; p < kViewmodelPartCount; ++p) {
            const auto part = static_cast<ViewmodelPartId>(p);
            if (!viewmodelHasPart(kind, part)) {
                continue;
            }
            const MeshData* present = scene.findMesh(viewmodelMeshId(kind, part));
            if (present != nullptr && present->version == 1) {
                continue;
            }
            scene.putMesh(buildViewmodelPart(kind, part));
        }
    }
    // PHASE 9: the shields, one each, whatever the hand holds.
    for (std::uint32_t s = 1; s <= kViewmodelShieldCount; ++s) {
        const auto shield = static_cast<ViewmodelShield>(s);
        const MeshData* present = scene.findMesh(viewmodelShieldMeshId(shield));
        if (present != nullptr && present->version == 1) {
            continue;
        }
        scene.putMesh(buildViewmodelShield(shield));
    }
}

void poseViewmodel(ViewmodelInstance& out, ViewmodelKind kind, const ViewmodelPose& pose,
                   const Rgba8& tint, ViewmodelShield shield, std::int32_t hardHoldSteps,
                   const ViewmodelDress& dress) {
    out.kind = static_cast<std::uint8_t>(kind);
    out.shield = static_cast<std::uint8_t>(shield);
    out.state = pose.state;
    out.stateSteps = pose.stateSteps;
    out.fovyDegrees = kViewmodelFovyDegrees;
    const float down = loweredAmount(pose);
    out.tint = tint;
    out.parts.clear();

    // THE GLB PATH: the framing for the state (the guard, pushed to the
    // block over its ease, swung to the cast and back over its window --
    // a one-shot returns to the guard by its own end, so the fall back to
    // Idle lands without a jump), the clip and the frame the policy picks.
    {
        const ViewmodelRigPlacement guard = viewmodelGuardPlacement(kind);
        ViewmodelRigPlacement at = guard;
        if (pose.state == ViewmodelState::Block) {
            const float e = smooth(clamp01(static_cast<float>(pose.stateSteps) /
                                           static_cast<float>(kViewmodelEaseSteps)));
            at = lerp(guard, viewmodelBlockPlacement(kind), e);
        } else if (pose.state == ViewmodelState::Charging) {
            const float e = smooth(clamp01(static_cast<float>(pose.stateSteps) /
                                           static_cast<float>(kViewmodelEaseSteps)));
            at = lerp(guard, viewmodelSwingPlacement(kind), e);
        } else if (pose.state == ViewmodelState::ChargedHard) {
            at = viewmodelSwingPlacement(kind);
        } else if (pose.state == ViewmodelState::SwingLight || pose.state == ViewmodelState::SwingHard) {
            const std::int32_t window = render::viewmodelStateSteps(pose.state);
            const float k = window > 0 ? clamp01(static_cast<float>(pose.stateSteps) /
                                                 static_cast<float>(window))
                                       : 0.0F;
            const float back = k > kSwingReturnFrom
                                   ? smooth((k - kSwingReturnFrom) / (1.0F - kSwingReturnFrom))
                                   : 0.0F;
            at = lerp(viewmodelSwingPlacement(kind), guard, back);
        } else if (pose.state == ViewmodelState::Cast) {
            const std::int32_t window = render::viewmodelStateSteps(pose.state);
            const float k = window > 0 ? clamp01(static_cast<float>(pose.stateSteps) /
                                                 static_cast<float>(window))
                                       : 0.0F;
            float e = 1.0F;
            if (k < 0.3F) {
                e = easeOut(k / 0.3F);
            } else if (k > 0.6F) {
                e = 1.0F - smooth((k - 0.6F) / 0.4F);
            }
            at = lerp(guard, viewmodelCastPlacement(kind), e);
        } else if (pose.state == ViewmodelState::Idle) {
            // Down: the rig sinks under the bottom edge with the stance,
            // eased like the clip. Up: the breathing sway, from rest at
            // re-entry.
            at.offset.y -= (kind == ViewmodelKind::Fists ? kLoweredDrop : kLoweredDropArmed) * down;
            const float t = static_cast<float>(pose.stateSteps);
            at.offset.y += (1.0F - down) * 0.006F * std::sin(t * (2.0F * kPi / 96.0F));
            at.offset.x += (1.0F - down) * 0.003F * std::sin(t * (2.0F * kPi / 192.0F));
        }
        out.rigOffset = at.offset;
        out.rigYaw = at.yaw;
        out.rigPitch = at.pitch;
        out.rigScale = 1.0F;
        const ViewmodelRigClip clip = viewmodelRigClip(kind, pose, hardHoldSteps);
        out.rigClip = clip.clip;
        out.rigFrame = clip.frame;
    }

    // Which hand strikes: bare fists alternate per swing -- the first swing
    // is the right, the second the left -- and a wind-up belongs to the
    // swing it is about to throw, so the charge before swing N cocks the
    // hand swing N will use. A held weapon is always in the right hand, and
    // the left does the guarding and the casting.
    const bool armed = kind != ViewmodelKind::Fists;
    const bool inFlight =
        pose.state == ViewmodelState::SwingLight || pose.state == ViewmodelState::SwingHard;
    const std::int32_t swingNumber = inFlight ? pose.swingSeq : pose.swingSeq + 1;
    const float strike = (armed || (swingNumber & 1) != 0) ? 1.0F : -1.0F;
    // The wind-up fills at the held grip's own hard hold (a two-hander's is
    // longer), so the hand is cocked all the way exactly when the room says
    // the swing is hard.
    const float chargeFraction = clamp01(static_cast<float>(pose.chargeSteps) /
                                         static_cast<float>(std::max<std::int32_t>(1, hardHoldSteps)));
    const std::int32_t length = render::viewmodelStateSteps(pose.state);
    float phase = 0.0F;
    if (pose.state == ViewmodelState::Charging || pose.state == ViewmodelState::ChargedHard) {
        phase = pose.state == ViewmodelState::ChargedHard ? 1.0F : chargeFraction;
    } else if (length > 0) {
        phase = clamp01(static_cast<float>(pose.stateSteps) / static_cast<float>(length));
    }
    out.phase = phase;

    const bool twoHanded = viewmodelTwoHanded(kind);
    const bool carrying = shield != ViewmodelShield::None;
    const float breathe = std::sin(static_cast<float>(pose.stateSteps) * (2.0F * kPi / 96.0F));
    const float drift = std::sin(static_cast<float>(pose.stateSteps) * (2.0F * kPi / 192.0F));
    const float blockEase = smooth(clamp01(static_cast<float>(pose.stateSteps) / 6.0F));
    const float hitBack = 1.0F - phase;
    // The swing's out-and-back: out to the far point over its first third,
    // eased home after.
    constexpr float kOut = 0.33F;
    const bool hard = pose.state == ViewmodelState::SwingHard;
    const float swingOut = phase < kOut ? easeOut(phase / kOut) : 0.0F;
    const float swingHome = phase < kOut ? 0.0F : smooth((phase - kOut) / (1.0F - kOut));
    // AN ARMED BLOW: from the wind-up (all of it for a hard swing, part of
    // it for a light one) down and across ONTO the reticle by the end of the
    // first third, carried a little on through it to half way, then home.
    constexpr float kThrough = 0.55F;
    const auto swung = [&](const Aim& rest, const Aim& windup, const Aim& far) {
        const Aim from = lerp(rest, windup, hard ? 1.0F : 0.5F);
        Aim on = far;
        on.at = add(far.at, Vec3{-0.02F, -0.03F, 0.0F});
        on.tip = unit(add(far.tip, Vec3{-0.06F, -0.16F, 0.0F}), far.tip);
        if (phase < kOut) {
            return lerp(from, far, swingOut);
        }
        if (phase < kThrough) {
            return lerp(far, on, smooth((phase - kOut) / (kThrough - kOut)));
        }
        return lerp(on, rest, smooth((phase - kThrough) / (1.0F - kThrough)));
    };

    Frame hand[2];  // [0] = left, [1] = right
    Rgba8 handTint[2] = {dressed(tint, dress.hands), dressed(tint, dress.hands)};
    Vec3 elbow[2] = {Vec3{-0.60F, -0.62F, -0.28F}, Vec3{0.60F, -0.62F, -0.28F}};
    // The cast's open-and-back over its window, and its glow.
    float castOut = 0.0F;
    if (pose.state == ViewmodelState::Cast) {
        castOut = 1.0F;
        if (phase < 0.3F) {
            castOut = easeOut(phase / 0.3F);
        } else if (phase > 0.6F) {
            castOut = 1.0F - smooth((phase - 0.6F) / 0.4F);
        }
        const auto glow = [castOut](std::uint8_t lit, std::uint8_t warm) {
            return static_cast<std::uint8_t>(static_cast<float>(lit) +
                                             (static_cast<float>(warm) - static_cast<float>(lit)) * castOut);
        };
        const Rgba8 lit = handTint[0];
        handTint[0] = Rgba8{glow(lit.r, kCastGlow.r), glow(lit.g, kCastGlow.g), glow(lit.b, kCastGlow.b), 255};
    }

    if (!armed) {
        // BARE FISTS: phase 6's tables, place and turn, for both hands.
        for (int i = 0; i < 2; ++i) {
            const float side = i == 0 ? -1.0F : 1.0F;
            const bool striking = side == strike;
            const HandPose idle = idlePose(side);
            HandPose fist = idle;
            switch (pose.state) {
                case ViewmodelState::Idle: {
                    // STANCE: the raised rest with the hands up, the arms
                    // hanging with them down, eased across a flip. Then a slow
                    // breathing sway, from rest at re-entry.
                    if (down > 0.0F) {
                        const HandPose lowered = loweredPose(side);
                        fist.position = lerp(idle.position, lowered.position, down);
                        fist.rotation = lerp(idle.rotation, lowered.rotation, down);
                    }
                    fist.position.y += 0.008F * breathe;
                    fist.position.x += side * 0.004F * drift;
                    break;
                }
                case ViewmodelState::Charging:
                    fist = striking ? windupPose(side, chargeFraction) : guardPose(side, chargeFraction);
                    break;
                case ViewmodelState::ChargedHard: {
                    fist = striking ? windupPose(side, 1.0F) : guardPose(side, 1.0F);
                    // The tremor of a hold at the top: a hair up and down.
                    fist.position.y += striking ? ((pose.stateSteps & 1) != 0 ? 0.005F : -0.005F) : 0.0F;
                    break;
                }
                case ViewmodelState::SwingLight:
                case ViewmodelState::SwingHard: {
                    if (striking) {
                        const HandPose from = windupPose(side, hard ? 1.0F : 0.4F);
                        HandPose target;
                        target.position = hard ? Vec3{side * 0.03F, 0.01F, -1.22F} : Vec3{side * 0.06F, -0.04F, -1.05F};
                        target.rotation = hard ? Vec3{-0.20F, 0.0F, side * 0.70F} : Vec3{-0.15F, 0.0F, 0.0F};
                        if (phase < kOut) {
                            fist.position = lerp(from.position, target.position, swingOut);
                            fist.rotation = lerp(from.rotation, target.rotation, swingOut);
                        } else {
                            fist.position = lerp(target.position, idle.position, swingHome);
                            fist.rotation = lerp(target.rotation, idle.rotation, swingHome);
                        }
                    } else {
                        // The other hand rides up a touch through the middle.
                        fist.position.y += 0.03F * (1.0F - std::fabs(2.0F * phase - 1.0F));
                    }
                    break;
                }
                case ViewmodelState::Block: {
                    HandPose target;
                    target.position = Vec3{side * 0.17F, 0.02F, -0.56F};
                    target.rotation = Vec3{1.0F, side * 0.15F, side * 0.45F};
                    fist.position = lerp(idle.position, target.position, blockEase);
                    fist.rotation = lerp(idle.rotation, target.rotation, blockEase);
                    break;
                }
                case ViewmodelState::Cast: {
                    // The off hand opens forward at the centre and glows.
                    if (side < 0.0F) {
                        HandPose target;
                        target.position = Vec3{-0.11F, -0.05F, -0.86F};
                        target.rotation = Vec3{0.15F, -0.10F, -0.20F};
                        fist.position = lerp(idle.position, target.position, castOut);
                        fist.rotation = lerp(idle.rotation, target.rotation, castOut);
                    }
                    break;
                }
                case ViewmodelState::Hit: {
                    // Both hands jerk down and back, and settle over the flinch.
                    fist.position = add(idle.position, Vec3{0.0F, -0.16F * hitBack, 0.12F * hitBack});
                    fist.rotation = add(idle.rotation, Vec3{-0.30F * hitBack, 0.0F, side * 0.25F * hitBack});
                    break;
                }
            }
            hand[i] = fistFrame(fist, side);
            // A punch's forearm runs straight back to the shoulder's corner.
            elbow[i] = Vec3{side * 0.58F, -0.64F, -0.26F};
        }
    } else {
        // AN ARMED RIGHT HAND, by its tables.
        const Aim& rest = twoHanded ? kTwoGuard : kOneGuard;
        const Aim& low = twoHanded ? kTwoDown : kOneDown;
        const Aim& windup = twoHanded ? kTwoWindup : kOneWindup;
        Aim right = rest;
        switch (pose.state) {
            case ViewmodelState::Idle:
                right = lerp(rest, low, down);
                right.at.y += 0.006F * breathe;
                right.at.x += 0.003F * drift;
                break;
            case ViewmodelState::Charging:
                right = lerp(rest, windup, chargeFraction);
                break;
            case ViewmodelState::ChargedHard:
                right = moved(windup, Vec3{0.0F, (pose.stateSteps & 1) != 0 ? 0.005F : -0.005F, 0.0F});
                break;
            case ViewmodelState::SwingLight:
            case ViewmodelState::SwingHard:
                right = swung(rest, windup, contactAim(kind));
                break;
            case ViewmodelState::Block:
                // With a shield the weapon is kept ready behind it; without
                // one the weapon itself comes across.
                if (!carrying) {
                    // Down and forward first, then across: the weapon
                    // comes to the parry under the reticle, never over it.
                    const Aim under{Vec3{0.28F, -0.33F, -0.60F}, Vec3{0.30F, -0.20F, -0.93F}, Vec3{0.64F, -0.64F, -0.28F}};
                    const Aim& parry = twoHanded ? kTwoParry : kOneParry;
                    right = blockEase < 0.5F ? lerp(rest, under, 2.0F * blockEase)
                                             : lerp(under, parry, 2.0F * blockEase - 1.0F);
                }
                break;
            case ViewmodelState::Cast:
                break;
            case ViewmodelState::Hit:
                right = moved(rest, Vec3{0.0F, -0.14F * hitBack, 0.10F * hitBack});
                right.tip = unit(add(right.tip, Vec3{0.0F, -0.35F * hitBack, 0.0F}), right.tip);
                break;
        }
        hand[1] = gripFrame(right);
        elbow[1] = right.elbow;

        // THE LEFT HAND: on the haft, or empty beside a one-hander.
        if (twoHanded && pose.state != ViewmodelState::Cast) {
            Aim left = right;
            left.at = add(right.at, times(unit(right.tip, Vec3{0.0F, 1.0F, 0.0F}), kTwoHandSpan));
            // A hand raised high on the haft has its elbow under it, not
            // off at the far corner.
            const float under = clamp01((left.at.y + 0.10F) / 0.25F);
            left.elbow = Vec3{left.at.x + kTwoLeftElbowFrom.x * (1.0F - 0.7F * under), kTwoLeftElbowFrom.y,
                              left.at.z + kTwoLeftElbowFrom.z};
            hand[0] = gripFrame(left);
            elbow[0] = left.elbow;
        } else {
            Aim left = kLeftGuard;
            switch (pose.state) {
                case ViewmodelState::Idle:
                    left = lerp(kLeftGuard, kLeftDown, down);
                    left.at.y += 0.008F * breathe;
                    left.at.x -= 0.004F * drift;
                    break;
                case ViewmodelState::Charging:
                    left = lerp(kLeftGuard, kLeftWard, 0.5F * chargeFraction);
                    break;
                case ViewmodelState::ChargedHard:
                    left = lerp(kLeftGuard, kLeftWard, 0.5F);
                    break;
                case ViewmodelState::SwingLight:
                case ViewmodelState::SwingHard:
                    left = moved(kLeftGuard, Vec3{0.0F, 0.03F * (1.0F - std::fabs(2.0F * phase - 1.0F)), 0.0F});
                    break;
                case ViewmodelState::Block:
                    left = lerp(kLeftGuard, kLeftWard, blockEase);
                    break;
                case ViewmodelState::Cast:
                    left = lerp(twoHanded ? kLeftDown : kLeftGuard, kLeftCast, castOut);
                    break;
                case ViewmodelState::Hit:
                    left = moved(kLeftGuard, Vec3{0.0F, -0.16F * hitBack, 0.12F * hitBack});
                    break;
            }
            hand[0] = gripFrame(left);
            elbow[0] = left.elbow;
        }
    }

    // THE SHIELD takes the left hand onto its grip, whatever the right holds.
    Frame shieldAt;
    if (carrying) {
        const bool round = shield == ViewmodelShield::RoundShield;
        const ShieldAim& carry = round ? kRoundCarry : kBucklerCarry;
        const ShieldAim& raised = round ? kRoundBlock : kBucklerBlock;
        ShieldAim at = carry;
        switch (pose.state) {
            case ViewmodelState::Idle:
                at.at.y += 0.005F * breathe - 0.03F * down;
                break;
            case ViewmodelState::Charging:
            case ViewmodelState::ChargedHard: {
                const float f = pose.state == ViewmodelState::ChargedHard ? 1.0F : chargeFraction;
                at.at = add(at.at, Vec3{0.03F * f, 0.02F * f, 0.0F});
                break;
            }
            case ViewmodelState::SwingLight:
            case ViewmodelState::SwingHard:
                at.at.y += 0.02F * (1.0F - std::fabs(2.0F * phase - 1.0F));
                break;
            case ViewmodelState::Block:
                at = lerp(carry, raised, blockEase);
                break;
            case ViewmodelState::Cast:
                break;
            case ViewmodelState::Hit:
                at.at = add(at.at, Vec3{0.0F, -0.12F * hitBack, 0.08F * hitBack});
                break;
        }
        shieldAt = shieldFrame(at);
        hand[0] = shieldHandFrame(shieldAt);
        elbow[0] = at.elbow;
    }

    const auto put = [&out](std::uint32_t meshId, const Frame& frame, const Rgba8& partTint) {
        const HandPose placed = poseOf(frame);
        ViewmodelPart p;
        p.meshId = meshId;
        p.position = placed.position;
        p.rotation = placed.rotation;
        p.scale = 1.0F;
        p.tint = partTint;
        out.parts.push_back(p);
    };
    const Rgba8 sleeveTint = dressed(tint, dress.sleeve);
    const ViewmodelPartId armOf[2] = {ViewmodelPartId::LeftArm, ViewmodelPartId::RightArm};
    const ViewmodelPartId cuffOf[2] = {ViewmodelPartId::LeftCuff, ViewmodelPartId::RightCuff};
    const ViewmodelPartId handOf[2] = {ViewmodelPartId::LeftFist, ViewmodelPartId::RightFist};
    // Left before right, the forearm before the hand; the depth buffer sorts
    // the rest. ONE LEFT HAND: with a shield it is the hand on the grip.
    for (int i = 0; i < 2; ++i) {
        const float side = i == 0 ? -1.0F : 1.0F;
        const float grip = gripRadiusOf(kind, handOf[i]);
        const Frame forearm = forearmFrame(hand[i], side, grip, elbow[i]);
        put(viewmodelMeshId(kind, armOf[i]), forearm, sleeveTint);
        if (dress.gloved) {
            put(viewmodelMeshId(kind, cuffOf[i]), forearm, handTint[i]);
        }
        put(viewmodelMeshId(kind, handOf[i]), hand[i], handTint[i]);
        if (i == 0 && carrying) {
            // The shield is lit by the standing light (a cast's glow is the
            // hand's, not the shield's).
            put(viewmodelShieldMeshId(shield), shieldAt, tint);
        }
    }
    if (armed) {
        put(viewmodelMeshId(kind, ViewmodelPartId::Weapon), hand[1], tint);
    }
}

ViewmodelInstance viewmodelInstance(const render::Session& session, int forceKind) {
    const sim::PlayerBody& body = session.body();
    const render::SkyState sky = render::skyAt(session.timeOfDay());
    const render::Rgb baked = session.glow().at(body.tileX(), body.tileY(), body.band());
    const render::Rgb live =
        render::dynamicGlowAt(session.tavernLights(), body.tileX(), body.tileY(), body.band());
    ViewmodelInstance out;
    // PHASE 9: the hand model is the THING in the hand -- the Kit's worn
    // hand row -- and the room's own Weapon byte only when the hand row is
    // bare (a weapon granted as a byte, with no registry to be a row of).
    const sim::Tavern& room = session.tavern();
    const sim::ItemDef* held = room.items().at(room.kit().worn(sim::ItemSlot::Hand));
    const sim::ItemDef* other = room.items().at(room.kit().worn(sim::ItemSlot::OffHand));
    const ViewmodelKind kind =
        forceKind >= 0 && forceKind < static_cast<int>(kViewmodelKindCount)
            ? static_cast<ViewmodelKind>(forceKind)
            : (held != nullptr ? viewmodelKindForItem(held) : viewmodelKindOf(room.playerHeldWeapon()));
    const GearLook worn = gearLookOf(room.kit(), room.items());
    poseViewmodel(out, kind, session.viewmodel(), standingTint(sky, baked, live), viewmodelShieldForItem(other),
                  room.playerHardHoldSteps(), viewmodelDressOf(worn.body, worn.hands));
    out.visible = true;
    return out;
}

}  // namespace granadad::render3d
