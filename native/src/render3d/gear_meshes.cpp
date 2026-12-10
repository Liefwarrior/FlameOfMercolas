#include "granadad/render3d/gear_meshes.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace granadad::render3d {

namespace {

using shapes::Builder;
using shapes::Ring;
using shapes::Xf;

// The palette of what things are made of.
constexpr Rgba8 kWood{118, 86, 52, 255};
constexpr Rgba8 kIron{96, 100, 108, 255};
constexpr Rgba8 kSteel{178, 184, 194, 255};
constexpr Rgba8 kOak{122, 92, 58, 255};
constexpr Rgba8 kRimIron{62, 64, 70, 255};
constexpr Rgba8 kBossIron{92, 96, 104, 255};
constexpr Rgba8 kStrap{70, 48, 32, 255};

[[nodiscard]] Rgba8 shade(const Rgba8& base, float factor) noexcept {
    const auto ch = [factor](std::uint8_t c) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<float>(c) * factor, 0.0F, 255.0F));
    };
    return Rgba8{ch(base.r), ch(base.g), ch(base.b), base.a};
}

[[nodiscard]] Ring ring(float y, float rx, float rz, const Rgba8& c) noexcept {
    Ring r;
    r.y = y;
    r.rx = rx;
    r.rz = rz;
    r.colour = c;
    return r;
}

/// A builder whose placement is `local` inside `b`'s.
[[nodiscard]] Builder inside(const Builder& b, const Xf& local) noexcept {
    Builder c = b;
    c.xf.r = shapes::mul(b.xf.r, local.r);
    const Vec3 t = shapes::apply(b.xf.r, local.t);
    c.xf.t = Vec3{t.x + b.xf.t.x, t.y + b.xf.t.y, t.z + b.xf.t.z};
    return c;
}

/// A solid of rings standing along the line from `from` to `to` (shapes.hpp
/// alongAxis). `rings` are (distance along it, rx, rz, colour).
void along(Builder& b, const Vec3& from, const Vec3& to, const std::vector<Ring>& rings, int sides,
           bool capBottom = true, bool capTop = true) {
    float length = 0.0F;
    Builder c = inside(b, shapes::alongAxis(from, to, Vec3{0.0F, 1.0F, 0.0F}, length));
    shapes::loft(c, rings, sides, capBottom, capTop);
}

void block(Builder& b, float x0, float y0, float z0, float x1, float y1, float z1, const Rgba8& base) {
    shapes::block(b, Vec3{(x0 + x1) * 0.5F, (y0 + y1) * 0.5F, (z0 + z1) * 0.5F},
                  Vec3{(x1 - x0) * 0.5F, (y1 - y0) * 0.5F, (z1 - z0) * 0.5F}, base);
}

/// One vertex through the builder: placed, coloured, weighted when rigged.
void vertex(Builder& b, const Vec3& local, const Rgba8& c) {
    MeshData& mesh = *b.mesh;
    const Vec3 p = b.xf.point(local);
    mesh.positions.push_back(p.x);
    mesh.positions.push_back(p.y);
    mesh.positions.push_back(p.z);
    mesh.texcoords.push_back(0.0F);
    mesh.texcoords.push_back(0.0F);
    mesh.colours.push_back(c.r);
    mesh.colours.push_back(c.g);
    mesh.colours.push_back(c.b);
    mesh.colours.push_back(c.a);
    if (b.rigged) {
        mesh.bones.push_back(b.bone);
    }
}

/// One flat face (a quad) with its own four vertices, wound so its normal
/// points away from `in` (a point inside the solid): the curved blade below
/// is built of these. A turn of the placement keeps the winding.
void faceAway(Builder& b, const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3, const Vec3& in,
              const Rgba8& colour) {
    MeshData& mesh = *b.mesh;
    const auto base = static_cast<std::uint16_t>(mesh.vertexCount());
    for (const Vec3& v : {p0, p1, p2, p3}) {
        vertex(b, v, colour);
    }
    const Vec3 u{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
    const Vec3 w{p2.x - p0.x, p2.y - p0.y, p2.z - p0.z};
    const Vec3 n{u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x};
    const Vec3 out{(p0.x + p2.x) * 0.5F - in.x, (p0.y + p2.y) * 0.5F - in.y, (p0.z + p2.z) * 0.5F - in.z};
    const bool flip = n.x * out.x + n.y * out.y + n.z * out.z < 0.0F;
    const auto i1 = static_cast<std::uint16_t>(base + (flip ? 2U : 1U));
    const auto i2 = static_cast<std::uint16_t>(base + (flip ? 1U : 2U));
    const auto i3 = static_cast<std::uint16_t>(base + (flip ? 3U : 2U));
    const auto i4 = static_cast<std::uint16_t>(base + (flip ? 2U : 3U));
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
/// middle of the +Z face out, round the edge and back in along the -Z face,
/// so every face is wound outward. Two rings at one place make a hard edge;
/// a ring of radius zero closes a face.
void lathe(Builder& b, const std::vector<Turn>& profile) {
    MeshData& mesh = *b.mesh;
    const std::size_t first = mesh.vertexCount();
    for (const Turn& t : profile) {
        for (const auto& cs : kCircle20) {
            vertex(b, Vec3{t.r * cs[0], t.r * cs[1], t.z}, t.colour);
        }
    }
    for (std::size_t i = 0; i + 1 < profile.size(); ++i) {
        for (std::size_t k = 0; k < 20; ++k) {
            const std::size_t k1 = (k + 1) % 20;
            const auto at = [first](std::size_t row, std::size_t step) {
                return static_cast<std::uint16_t>(first + row * 20 + step);
            };
            for (const std::uint16_t v : {at(i, k), at(i + 1, k), at(i, k1), at(i, k1), at(i + 1, k), at(i + 1, k1)}) {
                mesh.indices.push_back(v);
            }
        }
    }
}

// THE WEAPONS AS AUTHORED: the grip's middle at the origin and the business
// end down -Z; every one but the hatchet with its edge (or striking face)
// to +X, the hatchet with its bit to +Y. pushGearWeapon turns them into the
// header's frame.

void authorClub(Builder& b) {
    // A wrapped grip through the fist, the shaft swelling to a studded head
    // out past it, an iron collar, a leather-wrapped butt.
    const Vec3 butt{0.0F, 0.0F, 0.075F};
    const Vec3 tip{0.0F, 0.0F, -0.66F};
    const Rgba8 wrap = shade(kWood, 0.55F);
    along(b, butt, tip,
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.020F, 0.032F, 0.032F, kIron),
           ring(0.020F, 0.022F, 0.022F, wrap), ring(0.20F, 0.022F, 0.022F, wrap),
           ring(0.20F, 0.021F, 0.021F, kWood), ring(0.36F, 0.026F, 0.026F, kWood),
           ring(0.47F, 0.036F, 0.036F, kIron), ring(0.49F, 0.036F, 0.036F, kWood),
           ring(0.56F, 0.052F, 0.052F, shade(kWood, 0.9F)), ring(0.66F, 0.054F, 0.054F, shade(kWood, 0.82F)),
           ring(0.73F, 0.040F, 0.040F, shade(kWood, 0.78F))},
          6);
    // Iron studs round the head.
    for (const float sx : {-1.0F, 1.0F}) {
        block(b, sx * 0.050F - 0.008F, -0.008F, -0.50F, sx * 0.050F + 0.008F, 0.008F, -0.48F, kIron);
        block(b, -0.008F, sx * 0.050F - 0.008F, -0.54F, 0.008F, sx * 0.050F + 0.008F, -0.52F, kIron);
    }
}

void authorDagger(Builder& b) {
    // A short double-edged blade from a crossguard, a wrapped grip, a pommel.
    const Rgba8 wrap = shade(kWood, 0.55F);
    along(b, Vec3{0.0F, 0.0F, 0.066F}, Vec3{0.0F, 0.0F, -0.054F},
          {ring(0.0F, 0.014F, 0.014F, kIron), ring(0.010F, 0.020F, 0.020F, kIron), ring(0.010F, 0.016F, 0.016F, wrap),
           ring(0.104F, 0.017F, 0.017F, wrap), ring(0.120F, 0.019F, 0.019F, kIron)},
          6);
    block(b, -0.050F, -0.012F, -0.070F, 0.050F, 0.012F, -0.052F, kIron);
    along(b, Vec3{0.0F, 0.0F, -0.066F}, Vec3{0.0F, 0.0F, -0.386F},
          {ring(0.0F, 0.016F, 0.0045F, kSteel), ring(0.15F, 0.0145F, 0.0050F, kSteel),
           ring(0.26F, 0.009F, 0.0040F, shade(kSteel, 1.06F)), ring(0.32F, 0.0015F, 0.0015F, kSteel)},
          4);
}

void authorSword(Builder& b) {
    // The docks' cutlass: a broad blade with a fuller, a disc guard and
    // knuckle bow, a wrapped grip, an iron pommel.
    const Rgba8 wrap = shade(kWood, 0.5F);
    along(b, Vec3{0.0F, 0.0F, 0.078F}, Vec3{0.0F, 0.0F, -0.056F},
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.014F, 0.026F, 0.026F, kIron), ring(0.014F, 0.019F, 0.019F, wrap),
           ring(0.118F, 0.020F, 0.020F, wrap), ring(0.134F, 0.016F, 0.016F, kIron)},
          6);
    along(b, Vec3{0.0F, 0.0F, -0.056F}, Vec3{0.0F, 0.0F, -0.071F},
          {ring(0.0F, 0.060F, 0.060F, shade(kIron, 0.85F)), ring(0.015F, 0.060F, 0.060F, kIron)}, 8);
    block(b, -0.095F, -0.012F, -0.074F, 0.095F, 0.012F, -0.056F, kIron);
    along(b, Vec3{0.0F, 0.0F, -0.071F}, Vec3{0.0F, 0.0F, -0.916F},
          {ring(0.0F, 0.024F, 0.0065F, kSteel), ring(0.30F, 0.026F, 0.0065F, kSteel),
           ring(0.62F, 0.028F, 0.0060F, shade(kSteel, 1.04F)), ring(0.76F, 0.020F, 0.0045F, kSteel),
           ring(0.845F, 0.0015F, 0.0015F, kSteel)},
          4);
    // The fuller, a shade darker down the middle of the flat.
    along(b, Vec3{0.0F, 0.0F, -0.13F}, Vec3{0.0F, 0.0F, -0.78F},
          {ring(0.0F, 0.006F, 0.0072F, shade(kSteel, 0.72F)), ring(0.65F, 0.0045F, 0.0066F, shade(kSteel, 0.72F))},
          4);
}

// PHASE 9: the things the Kit puts in the hand. The same frame as the club
// and the sword: the grip through the fist at the origin, the business end
// down -Z, the flats of a blade facing up.

void authorCutlass(Builder& b) {
    // The docks' own short blade: a wrapped grip, a cup guard over the
    // knuckles and a bow round them, and a single-edged blade that broadens
    // and sweeps back to its point -- a sabre's curve, not a sword's line.
    // (Authored edge to +X, spine to -X; the quarter turn puts the edge to
    // the knuckles.)
    const Rgba8 wrap = shade(kWood, 0.5F);
    along(b, Vec3{0.0F, 0.0F, 0.070F}, Vec3{0.0F, 0.0F, -0.056F},
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.014F, 0.025F, 0.025F, kIron), ring(0.014F, 0.018F, 0.018F, wrap),
           ring(0.112F, 0.019F, 0.019F, wrap), ring(0.126F, 0.016F, 0.016F, kIron)},
          6);
    // The cup: open towards the hand, a bowl over the knuckles' side.
    along(b, Vec3{0.0F, 0.0F, -0.052F}, Vec3{0.0F, 0.0F, -0.090F},
          {ring(0.0F, 0.064F, 0.060F, shade(kIron, 0.78F)), ring(0.024F, 0.070F, 0.066F, shade(kIron, 0.9F)),
           ring(0.038F, 0.040F, 0.040F, kIron), ring(0.038F, 0.020F, 0.020F, kIron)},
          8);
    // The knuckle bow: out of the cup's rim, round outside the fingers, in
    // to the pommel.
    const Vec3 bow[4] = {Vec3{0.052F, 0.0F, -0.064F}, Vec3{0.074F, 0.0F, -0.028F}, Vec3{0.076F, 0.0F, 0.040F},
                         Vec3{0.026F, 0.0F, 0.072F}};
    for (int i = 0; i < 3; ++i) {
        along(b, bow[i], bow[i + 1], {ring(0.0F, 0.0065F, 0.0065F, kIron), ring(0.09F, 0.0065F, 0.0065F, kIron)}, 6);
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
        // Use the prism segment's true 3D centroid across both stations so the
        // inward reference never falls outside the curved, tapering tip.
        const Vec3 inside{
            (edge[i].x + edge[i + 1].x + top[i].x + top[i + 1].x) * 0.25F,
            0.0F,
            (edge[i].z + edge[i + 1].z) * 0.5F,
        };
        faceAway(b, edge[i], edge[i + 1], top[i + 1], top[i], inside, shade(kSteel, 1.06F));
        faceAway(b, under[i], under[i + 1], edge[i + 1], edge[i], inside, shade(kSteel, 0.96F));
        faceAway(b, top[i], top[i + 1], under[i + 1], under[i], inside, shade(kSteel, 0.78F));
    }
}

void authorHatchet(Builder& b) {
    // A short haft to a cleaver head: the iron eye, a broad blade standing
    // up off it, its edge forward, and a stub of a poll under.
    along(b, Vec3{0.0F, 0.0F, 0.075F}, Vec3{0.0F, 0.0F, -0.45F},
          {ring(0.0F, 0.019F, 0.019F, shade(kWood, 0.7F)), ring(0.10F, 0.019F, 0.019F, shade(kWood, 0.55F)),
           ring(0.20F, 0.020F, 0.020F, kWood), ring(0.525F, 0.023F, 0.023F, shade(kWood, 0.9F))},
          6);
    block(b, -0.026F, -0.030F, -0.45F, 0.026F, 0.032F, -0.37F, kIron);
    block(b, -0.012F, 0.032F, -0.47F, 0.012F, 0.140F, -0.35F, kSteel);
    block(b, -0.006F, 0.040F, -0.485F, 0.006F, 0.146F, -0.47F, shade(kSteel, 1.08F));
    block(b, -0.018F, -0.060F, -0.44F, 0.018F, -0.030F, -0.38F, shade(kIron, 0.85F));
}

void authorMace(Builder& b) {
    // The club's wrapped grip to an iron head of six flanges.
    const Rgba8 wrap = shade(kWood, 0.55F);
    along(b, Vec3{0.0F, 0.0F, 0.075F}, Vec3{0.0F, 0.0F, -0.42F},
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.020F, 0.030F, 0.030F, kIron), ring(0.020F, 0.021F, 0.021F, wrap),
           ring(0.17F, 0.021F, 0.021F, wrap), ring(0.17F, 0.020F, 0.020F, kWood), ring(0.495F, 0.022F, 0.022F, kWood)},
          6);
    along(b, Vec3{0.0F, 0.0F, -0.40F}, Vec3{0.0F, 0.0F, -0.58F},
          {ring(0.0F, 0.024F, 0.024F, kIron), ring(0.03F, 0.042F, 0.042F, kIron), ring(0.13F, 0.046F, 0.046F, kIron),
           ring(0.16F, 0.024F, 0.024F, kIron), ring(0.18F, 0.010F, 0.010F, kIron)},
          6);
    // The flanges grow out of the head: each fin runs from inside the
    // head's wall to its outer edge, no daylight between.
    for (const float sgn : {-1.0F, 1.0F}) {
        const float in = sgn * 0.032F;
        const float out = sgn * 0.074F;
        block(b, std::min(in, out), -0.005F, -0.545F, std::max(in, out), 0.005F, -0.435F, shade(kIron, 0.9F));
        block(b, -0.005F, std::min(in, out), -0.545F, 0.005F, std::max(in, out), -0.435F, shade(kIron, 0.9F));
    }
}

void authorMaul(Builder& b) {
    // Two hands' worth: a long haft (the left hand rides it a span above
    // the right) to a sledge head across the line, so even end-on it is a
    // hammer and not a stick.
    along(b, Vec3{0.0F, 0.0F, 0.10F}, Vec3{0.0F, 0.0F, -0.78F},
          {ring(0.0F, 0.022F, 0.022F, shade(kIron, 0.7F)), ring(0.02F, 0.023F, 0.023F, shade(kWood, 0.45F)),
           ring(0.16F, 0.023F, 0.023F, shade(kWood, 0.45F)), ring(0.16F, 0.024F, 0.024F, shade(kWood, 0.62F)),
           ring(0.80F, 0.026F, 0.026F, shade(kWood, 0.58F)), ring(0.80F, 0.031F, 0.031F, kIron),
           ring(0.88F, 0.031F, 0.031F, kIron)},
          6);
    // Black iron, not a toy: a sooty block of a head, its two striking
    // faces a plate proud and a shade darker, an iron band round its waist.
    const Rgba8 head = shade(kIron, 0.74F);
    block(b, -0.118F, -0.058F, -0.855F, 0.118F, 0.058F, -0.725F, head);
    block(b, -0.136F, -0.064F, -0.861F, -0.118F, 0.064F, -0.719F, shade(kIron, 0.56F));
    block(b, 0.118F, -0.064F, -0.861F, 0.136F, 0.064F, -0.719F, shade(kIron, 0.56F));
    block(b, -0.030F, -0.062F, -0.859F, 0.030F, 0.062F, -0.721F, shade(kIron, 0.92F));
}

void authorBoardingAxe(Builder& b) {
    // The same long haft to a broad bearded blade (to +X, the knuckles'
    // side after the quarter turn) and a hooked spike behind: a hook for a
    // rail and an edge for a rope, an axe at a glance.
    along(b, Vec3{0.0F, 0.0F, 0.10F}, Vec3{0.0F, 0.0F, -0.89F},
          {ring(0.0F, 0.020F, 0.020F, kIron), ring(0.02F, 0.021F, 0.021F, shade(kWood, 0.8F)),
           ring(0.50F, 0.022F, 0.022F, kWood), ring(0.99F, 0.022F, 0.022F, shade(kWood, 0.9F))},
          6);
    // The eye and its cap.
    block(b, -0.030F, -0.030F, -0.870F, 0.030F, 0.030F, -0.740F, kIron);
    block(b, -0.018F, -0.018F, -0.892F, 0.018F, 0.018F, -0.870F, shade(kIron, 0.8F));
    // The cheek, the blade, its beard and the bright edge.
    block(b, 0.030F, -0.011F, -0.860F, 0.110F, 0.011F, -0.750F, shade(kIron, 0.92F));
    block(b, 0.110F, -0.008F, -0.905F, 0.205F, 0.008F, -0.700F, shade(kSteel, 0.90F));
    block(b, 0.125F, -0.008F, -0.700F, 0.195F, 0.008F, -0.600F, shade(kSteel, 0.86F));
    block(b, 0.203F, -0.005F, -0.920F, 0.220F, 0.005F, -0.595F, shade(kSteel, 1.10F));
    // The spike behind, hooked a little down the haft.
    along(b, Vec3{-0.028F, 0.0F, -0.805F}, Vec3{-0.175F, 0.0F, -0.770F},
          {ring(0.0F, 0.022F, 0.016F, kIron), ring(0.08F, 0.012F, 0.010F, kIron), ring(0.151F, 0.002F, 0.002F, kIron)},
          6);
}

/// THE SHIELD, about its own centre, its inner face to the eye (+Z) as the
/// arm that carries it sees it. ONE SHIELD LOOK, the figures' and the
/// ground's: a ROUND shield, twenty sides -- oak planks with their seams, a
/// dark iron rim round the edge, a domed iron boss standing out of the outer
/// face (-Z), and behind the boss the dark hollow with the grip bar across
/// it at kGearShieldGrip, where the left hand closes. The buckler is a
/// small all-iron round with its boss. Matte colours: nothing here shines.
void shieldIn(Builder& b, GearShield shield) {
    if (shield == GearShield::None) {
        return;
    }
    const bool round = shield == GearShield::RoundShield;
    const float r = round ? 0.27F : 0.15F;
    const Rgba8 face = round ? kOak : shade(kIron, 0.86F);
    const Rgba8 rim = round ? kRimIron : shade(kRimIron, 0.92F);
    const Rgba8 boss = kBossIron;
    lathe(b, {Turn{0.0F, 0.0F, face}, Turn{0.0F, r * 0.93F, face}, Turn{0.0F, r * 0.93F, rim},
                 Turn{-0.004F, r, rim}, Turn{-0.024F, r, rim}, Turn{-0.030F, r * 0.93F, shade(rim, 0.9F)},
                 Turn{-0.030F, r * 0.93F, shade(face, 0.95F)}, Turn{-0.040F, r * 0.32F, shade(face, 0.95F)},
                 Turn{-0.040F, r * 0.32F, shade(boss, 0.85F)}, Turn{-0.046F, r * 0.27F, boss},
                 Turn{-0.068F, r * 0.22F, boss}, Turn{-0.084F, r * 0.12F, shade(boss, 1.05F)},
                 Turn{-0.089F, 0.0F, shade(boss, 1.08F)}});
    if (round) {
        // The planks' seams down the inner face.
        for (const float x : {-0.180F, -0.090F, 0.090F, 0.180F}) {
            const float chord = std::sqrt(std::max(0.0F, r * r * 0.86F - x * x));
            block(b, x - 0.004F, -chord, 0.0F, x + 0.004F, chord, 0.004F, shade(kOak, 0.56F));
        }
        // Behind the boss the middle seam stops at the hollow.
        const float chord = r * 0.927F;
        block(b, -0.004F, r * 0.30F, 0.0F, 0.004F, chord, 0.004F, shade(kOak, 0.56F));
        block(b, -0.004F, -chord, 0.0F, 0.004F, -r * 0.30F, 0.004F, shade(kOak, 0.56F));
    }
    // Two leather straps across the planks, above and below the grip, each
    // held by a pair of iron rivets; and the grip bar itself, a hand's
    // width of dark wood bridging the boss's hollow on two iron cleats.
    const float hollow = r * 0.26F;
    if (round) {
        for (const float y : {-0.130F, 0.130F}) {
            const float chord = std::sqrt(std::max(0.0F, r * r * 0.80F - y * y));
            block(b, -chord, y - 0.017F, 0.0F, chord, y + 0.017F, 0.005F, kStrap);
            for (const float x : {-chord + 0.03F, chord - 0.03F}) {
                block(b, x - 0.007F, y - 0.007F, 0.004F, x + 0.007F, y + 0.007F, 0.009F, kRimIron);
            }
        }
    }
    const Vec3 g = kGearShieldGrip;
    const float span = hollow + 0.040F;
    along(b, Vec3{-span, g.y, g.z}, Vec3{span, g.y, g.z},
          {ring(0.0F, 0.010F, 0.010F, shade(kWood, 0.50F)), ring(2.0F * span, 0.010F, 0.010F, shade(kWood, 0.50F))},
          6);
    for (const float x : {-span + 0.008F, span - 0.008F}) {
        block(b, x - 0.010F, g.y - 0.014F, 0.002F, x + 0.010F, g.y + 0.014F, g.z + 0.012F, rim);
    }
}


/// The authored frames into the header's: the business end (-Z) up +Y and
/// the edge forward to -Z -- from +X for most, from +Y for the hatchet.
/// Row-major quarter turns, literal.
[[nodiscard]] Xf authoredEdgeX() noexcept {
    Xf xf;
    xf.r.m[0] = 0.0F;
    xf.r.m[1] = 1.0F;
    xf.r.m[2] = 0.0F;
    xf.r.m[3] = 0.0F;
    xf.r.m[4] = 0.0F;
    xf.r.m[5] = -1.0F;
    xf.r.m[6] = -1.0F;
    xf.r.m[7] = 0.0F;
    xf.r.m[8] = 0.0F;
    return xf;
}

[[nodiscard]] Xf authoredEdgeY() noexcept {
    Xf xf;
    xf.r.m[0] = -1.0F;
    xf.r.m[1] = 0.0F;
    xf.r.m[2] = 0.0F;
    xf.r.m[3] = 0.0F;
    xf.r.m[4] = 0.0F;
    xf.r.m[5] = -1.0F;
    xf.r.m[6] = 0.0F;
    xf.r.m[7] = -1.0F;
    xf.r.m[8] = 0.0F;
    return xf;
}

}  // namespace

GearWeapon gearWeaponOfModel(std::string_view model) noexcept {
    struct Row {
        std::string_view key;
        GearWeapon weapon;
    };
    constexpr Row kRows[] = {
        {"cudgel", GearWeapon::Club},       {"knife", GearWeapon::Dagger},   {"dagger", GearWeapon::Dagger},
        {"sword", GearWeapon::Sword},       {"cutlass", GearWeapon::Cutlass}, {"hatchet", GearWeapon::Hatchet},
        {"mace", GearWeapon::Mace},         {"maul", GearWeapon::Maul},       {"boarding_axe", GearWeapon::BoardingAxe},
    };
    for (const Row& row : kRows) {
        if (row.key == model) {
            return row.weapon;
        }
    }
    return GearWeapon::None;
}

GearWeapon gearWeaponOfProp(GearProp prop) noexcept {
    switch (prop) {
        case GearProp::Cudgel:
        case GearProp::Evictor:
            return GearWeapon::Club;
        case GearProp::Knife:
        case GearProp::Dagger:
        case GearProp::SleeveKnife:
            return GearWeapon::Dagger;
        case GearProp::Cutlass:
            return GearWeapon::Cutlass;
        case GearProp::Hatchet:
            return GearWeapon::Hatchet;
        case GearProp::Mace:
            return GearWeapon::Mace;
        case GearProp::Maul:
            return GearWeapon::Maul;
        case GearProp::BoardingAxe:
            return GearWeapon::BoardingAxe;
        case GearProp::None:
        case GearProp::Bottle:
        case GearProp::BoatHook:
            return GearWeapon::None;
    }
    return GearWeapon::None;
}

float gearWeaponReach(GearWeapon weapon) noexcept {
    switch (weapon) {
        case GearWeapon::Club: return 0.59F;
        case GearWeapon::Dagger: return 0.35F;
        case GearWeapon::Sword: return 0.82F;
        case GearWeapon::Cutlass: return 0.71F;
        case GearWeapon::Hatchet: return 0.44F;
        case GearWeapon::Mace: return 0.52F;
        case GearWeapon::Maul: return 0.78F;
        case GearWeapon::BoardingAxe: return 0.83F;
        case GearWeapon::None: return 0.0F;
    }
    return 0.0F;
}

void pushGearWeapon(Builder& b, GearWeapon weapon) {
    if (weapon == GearWeapon::None || b.mesh == nullptr) {
        return;
    }
    Builder a = inside(b, weapon == GearWeapon::Hatchet ? authoredEdgeY() : authoredEdgeX());
    switch (weapon) {
        case GearWeapon::Club: authorClub(a); break;
        case GearWeapon::Dagger: authorDagger(a); break;
        case GearWeapon::Sword: authorSword(a); break;
        case GearWeapon::Cutlass: authorCutlass(a); break;
        case GearWeapon::Hatchet: authorHatchet(a); break;
        case GearWeapon::Mace: authorMace(a); break;
        case GearWeapon::Maul: authorMaul(a); break;
        case GearWeapon::BoardingAxe: authorBoardingAxe(a); break;
        case GearWeapon::None: break;
    }
}

float gearShieldRadius(GearShield shield) noexcept {
    switch (shield) {
        case GearShield::RoundShield: return 0.27F;
        case GearShield::Buckler: return 0.15F;
        case GearShield::None: return 0.0F;
    }
    return 0.0F;
}

void pushGearShield(Builder& b, GearShield shield) {
    if (b.mesh == nullptr) {
        return;
    }
    shieldIn(b, shield);
}

}  // namespace granadad::render3d
