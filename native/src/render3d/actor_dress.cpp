#include "granadad/render3d/actor_dress.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace granadad::render3d {

namespace {

constexpr float kPi = 3.14159265358979323846F;

constexpr std::array<Rgba8, kDressCoatCount> kCoats = {{
    {0, 0, 0, 0},
    {150, 52, 40, 255},    // madder red
    {58, 78, 120, 255},    // woad blue
    {176, 140, 64, 255},   // weld yellow
    {112, 86, 60, 255},    // undyed brown fleece
    {78, 96, 58, 255},     // moss green
    {92, 96, 100, 255},    // slate
    {128, 70, 44, 255},    // russet
    {150, 128, 96, 255},   // dun
    {44, 52, 84, 255},     // indigo
    {156, 84, 48, 255},    // rust
    {120, 128, 96, 255},   // sage
    {60, 48, 40, 255},     // black-brown
    {104, 106, 110, 255},  // a clerk's grey
    {54, 48, 44, 255},     // tar
    {88, 102, 112, 255},   // sea-grey
    {232, 228, 218, 255},  // the Flame's white -- Gabri's garb, nobody else's
}};
constexpr std::array<Rgba8, kDressUnderCount> kUnders = {{
    {0, 0, 0, 0},
    {214, 206, 186, 255},  // linen
    {190, 176, 150, 255},  // unbleached
    {150, 150, 146, 255},  // grey
    {160, 172, 182, 255},  // pale blue
    {196, 180, 140, 255},  // oat
    {120, 96, 70, 255},    // brown
    {226, 224, 216, 255},  // white
}};
constexpr std::array<Rgba8, kDressHairCount> kHairs = {{
    {0, 0, 0, 0},
    {34, 28, 24, 255},     // black
    {58, 42, 30, 255},     // dark brown
    {96, 70, 46, 255},     // brown
    {120, 56, 32, 255},    // auburn
    {176, 146, 96, 255},   // fair
    {140, 136, 130, 255},  // grey
    {206, 202, 196, 255},  // white
    // CLIMAX (V5): past index 7 (the key's bit 30).
    {214, 104, 40, 255},   // flame -- Gabri's, novel L2407; nobody else's
    {112, 60, 38, 255},    // chestnut -- brown first, never near the flame
    {150, 132, 104, 255},  // ash blond
    {98, 94, 88, 255},     // salt and pepper
}};
constexpr std::array<Rgba8, kDressSkinCount> kSkins = {{
    {0, 0, 0, 0},
    {240, 218, 204, 255},  // pale
    {236, 196, 166, 255},  // fair
    {206, 164, 124, 255},  // olive
    {184, 138, 100, 255},  // tan
    {140, 98, 70, 255},    // brown
    {100, 70, 50, 255},    // dark
    {222, 176, 142, 255},  // weathered
}};
constexpr std::array<Rgba8, kDressLegCount> kLegs = {{
    {0, 0, 0, 0},
    {84, 66, 50, 255},  // brown
    {48, 46, 46, 255},  // near black
    {70, 78, 90, 255},  // grey-blue
}};
constexpr std::array<float, 8> kGirths = {1.0F, 0.86F, 0.93F, 1.05F, 1.11F, 1.18F, 1.26F, 0.97F};

enum class Role : std::uint8_t { Coat, Under, Hair, Skin, Legs };

/// One role's swatches in one rig: the base first, its other shades after.
struct RoleSwatches {
    std::string_view file;
    Role role;
    std::array<Rgba8, 4> shades;
    std::size_t count;
};

// Read off the exports' own palettes (each role's vertices, by the bones
// they ride): the peasant's red tunic and his shirt sleeves, the woman's red
// dress and her grey blouse and skirt, the prisoner's sacking, the hair
// every Generic rig shares, the skin.
constexpr RoleSwatches kRoles[] = {
    {"townsman.glb", Role::Coat, {{{161, 76, 64, 255}, {142, 58, 46, 255}, {118, 45, 36, 255}, {}}}, 3},
    {"townsman.glb",
     Role::Under,
     {{{198, 196, 194, 255}, {179, 175, 172, 255}, {188, 193, 200, 255}, {173, 178, 185, 255}}},
     4},
    {"townsman.glb", Role::Hair, {{{79, 65, 45, 255}, {}, {}, {}}}, 1},
    {"townsman.glb", Role::Skin, {{{255, 204, 174, 255}, {205, 179, 161, 255}, {}, {}}}, 2},
    {"townsman.glb", Role::Legs, {{{65, 69, 73, 255}, {}, {}, {}}}, 1},
    {"townswoman.glb", Role::Coat, {{{161, 76, 64, 255}, {142, 58, 46, 255}, {118, 45, 36, 255}, {}}}, 3},
    {"townswoman.glb",
     Role::Under,
     {{{173, 178, 185, 255}, {157, 162, 168, 255}, {145, 149, 154, 255}, {133, 137, 141, 255}}},
     4},
    {"townswoman.glb", Role::Hair, {{{79, 65, 45, 255}, {}, {}, {}}}, 1},
    {"townswoman.glb", Role::Skin, {{{255, 204, 174, 255}, {205, 179, 161, 255}, {}, {}}}, 2},
    {"wastrel.glb",
     Role::Coat,
     {{{157, 128, 92, 255}, {131, 106, 76, 255}, {119, 100, 74, 255}, {106, 86, 62, 255}}},
     4},
    {"wastrel.glb", Role::Hair, {{{79, 65, 45, 255}, {58, 47, 33, 255}, {}, {}}}, 2},
    {"wastrel.glb", Role::Skin, {{{255, 204, 174, 255}, {205, 179, 161, 255}, {}, {}}}, 2},
    {"watchman.glb", Role::Skin, {{{255, 204, 174, 255}, {205, 179, 161, 255}, {}, {}}}, 2},
    {"dockhand.glb", Role::Skin, {{{255, 205, 173, 255}, {236, 175, 151, 255}, {}, {}}}, 2},
    // CLIMAX (V5): the quay's preset was a uniform nobody could tell apart
    // from behind -- two of them side by side at Merle's (piers-epi-08).
    // Its blue jerkin is the coat, the tan tunic under it, the fur hood and
    // the breeches its "hair" (one swatch on the export), the leather its
    // legs. Read off the export's palette by the bones each swatch rides.
    {"dockhand.glb", Role::Coat, {{{74, 102, 126, 255}, {}, {}, {}}}, 1},
    {"dockhand.glb", Role::Under, {{{193, 154, 82, 255}, {178, 155, 121, 255}, {123, 99, 74, 255}, {}}}, 3},
    {"dockhand.glb", Role::Hair, {{{96, 85, 71, 255}, {}, {}, {}}}, 1},
    {"dockhand.glb", Role::Legs, {{{71, 53, 41, 255}, {}, {}, {}}}, 1},
};

[[nodiscard]] float luminance(const Rgba8& c) noexcept {
    return 0.30F * static_cast<float>(c.r) + 0.59F * static_cast<float>(c.g) + 0.11F * static_cast<float>(c.b);
}

[[nodiscard]] Rgba8 shaded(const Rgba8& target, float factor) noexcept {
    const auto ch = [factor](std::uint8_t v) {
        return static_cast<std::uint8_t>(std::clamp(static_cast<float>(v) * factor + 0.5F, 0.0F, 255.0F));
    };
    return Rgba8{ch(target.r), ch(target.g), ch(target.b), 255};
}

/// A well-mixed draw on the id under its own salt ("DRES"), independent of
/// the look draw's bits.
[[nodiscard]] constexpr std::uint32_t dressDraw(std::int32_t actorId) noexcept {
    std::uint32_t v = static_cast<std::uint32_t>(actorId) * 0x85EBCA6BU ^ 0x44524553U;
    v ^= v >> 13;
    v *= 0xC2B2AE35U;
    v ^= v >> 16;
    v *= 0x27D4EB2FU;
    v ^= v >> 15;
    return v;
}

template <std::size_t N>
[[nodiscard]] std::uint8_t pick(const std::uint8_t (&from)[N], std::uint32_t bits) noexcept {
    return from[bits % N];
}

// --- the layers' geometry --------------------------------------------------

struct Builder {
    DressLayerMesh* mesh;

    std::uint16_t vertex(float x, float y, float z, float nx, float ny, float nz, const Rgba8& c,
                         const std::array<std::uint8_t, 4>& bones, const std::array<float, 4>& weights) {
        const auto at = static_cast<std::uint16_t>(mesh->vertexCount());
        mesh->positions.insert(mesh->positions.end(), {x, y, z});
        const float len = std::max(1e-6F, std::sqrt(nx * nx + ny * ny + nz * nz));
        mesh->normals.insert(mesh->normals.end(), {nx / len, ny / len, nz / len});
        mesh->colours.insert(mesh->colours.end(), {c.r, c.g, c.b, c.a});
        mesh->bones.insert(mesh->bones.end(), bones.begin(), bones.end());
        float total = 0.0F;
        for (const float w : weights) {
            total += w;
        }
        for (const float w : weights) {
            mesh->weights.push_back(total > 0.0F ? w / total : 0.25F);
        }
        return at;
    }

    /// A triangle wound so its face looks along `outward` (raylib's front
    /// face is counter-clockwise).
    void tri(std::uint16_t a, std::uint16_t b, std::uint16_t c, float ox, float oy, float oz) {
        const float* p = mesh->positions.data();
        const float ux = p[b * 3] - p[a * 3];
        const float uy = p[b * 3 + 1] - p[a * 3 + 1];
        const float uz = p[b * 3 + 2] - p[a * 3 + 2];
        const float vx = p[c * 3] - p[a * 3];
        const float vy = p[c * 3 + 1] - p[a * 3 + 1];
        const float vz = p[c * 3 + 2] - p[a * 3 + 2];
        const float nx = uy * vz - uz * vy;
        const float ny = uz * vx - ux * vz;
        const float nz = ux * vy - uy * vx;
        if (nx * ox + ny * oy + nz * oz >= 0.0F) {
            mesh->indices.insert(mesh->indices.end(), {a, b, c});
        } else {
            mesh->indices.insert(mesh->indices.end(), {a, c, b});
        }
    }
};

[[nodiscard]] Rgba8 tone(const Rgba8& c, float k) noexcept { return shaded(c, k); }

[[nodiscard]] float lerpf(float a, float b, float t) noexcept { return a + (b - a) * t; }

/// A piecewise-linear table, by y descending.
template <std::size_t N>
[[nodiscard]] float byHeight(const float (&ys)[N], const float (&vs)[N], float y) noexcept {
    if (y >= ys[0]) {
        return vs[0];
    }
    for (std::size_t i = 1; i < N; ++i) {
        if (y >= ys[i]) {
            const float t = (ys[i - 1] - y) / (ys[i - 1] - ys[i]);
            return lerpf(vs[i - 1], vs[i], t);
        }
    }
    return vs[N - 1];
}

constexpr std::uint8_t kHips = 0;
constexpr std::uint8_t kSpine2 = 1;
constexpr std::uint8_t kSpine3 = 2;
constexpr std::uint8_t kHead = 3;
constexpr std::uint8_t kLegL = 4;
constexpr std::uint8_t kLegR = 5;
constexpr std::uint8_t kShinL = 6;
constexpr std::uint8_t kShinR = 7;

/// THE CLERK'S LONG COAT: the skirt of it, from the waist to the shin, open
/// down the front, flared, over the tunic's own skirt. The top rides the
/// hips; lower down each side follows its own leg, so a stride opens the
/// front and the back swings.
void buildLongCoat(DressLayerMesh& mesh, const Rgba8& cloth) {
    Builder b{&mesh};
    constexpr float kRowY[] = {1.00F, 0.86F, 0.72F, 0.58F, 0.46F, 0.36F};
    constexpr float kTabY[] = {1.00F, 0.70F, 0.36F};
    constexpr float kHalfW[] = {0.200F, 0.250F, 0.285F};
    constexpr float kFront[] = {0.150F, 0.172F, 0.190F};
    constexpr float kBack[] = {-0.170F, -0.215F, -0.250F};
    constexpr int kRows = sizeof(kRowY) / sizeof(kRowY[0]);
    constexpr int kCols = 22;
    const Rgba8 lining = tone(cloth, 0.55F);
    // Outside then inside: the same rings, the lining a shade in and darker.
    for (int side = 0; side < 2; ++side) {
        const bool inner = side == 1;
        std::uint16_t first = 0;
        for (int r = 0; r < kRows; ++r) {
            const float y = kRowY[r];
            const float t = (kRowY[0] - y) / (kRowY[0] - kRowY[kRows - 1]);
            const float a = byHeight(kTabY, kHalfW, y) - (inner ? 0.006F : 0.0F);
            const float zf = byHeight(kTabY, kFront, y) - (inner ? 0.006F : 0.0F);
            const float zb = byHeight(kTabY, kBack, y) + (inner ? 0.006F : 0.0F);
            const float zMid = 0.5F * (zf + zb);
            const float rz = 0.5F * (zf - zb);
            // The opening widens down the front.
            const float slit = 0.10F + 0.32F * t;
            for (int c = 0; c <= kCols; ++c) {
                const float theta = slit + (2.0F * kPi - 2.0F * slit) * static_cast<float>(c) / kCols;
                const float sx = std::sin(theta);
                const float cz = std::cos(theta);
                const float x = a * sx;
                const float z = zMid + rz * cz;
                // The hem a band darker; a fold every few columns.
                float k = (r == kRows - 1) ? 0.72F : 1.0F;
                k *= (c % 3 == 0) ? 0.92F : 1.0F;
                k *= 0.88F + 0.12F * (1.0F - t);
                const Rgba8 colour = inner ? lining : tone(cloth, k);
                // Each side's leg takes the lower coat, the back less.
                const float front = std::max(0.0F, cz);
                const float legw = t * (0.45F + 0.35F * front);
                const std::uint8_t leg = x >= 0.0F ? kLegL : kLegR;
                const std::uint8_t shin = x >= 0.0F ? kShinL : kShinR;
                const float shinw = r == kRows - 1 ? 0.15F * front : 0.0F;
                const float nx = (inner ? -1.0F : 1.0F) * sx / a;
                const float nz = (inner ? -1.0F : 1.0F) * cz / rz;
                const std::uint16_t v =
                    b.vertex(x, y, z, nx, inner ? 0.0F : 0.15F, nz, colour, {kHips, leg, shin, kHips},
                             {1.0F - legw - shinw, legw, shinw, 0.0F});
                if (r == 0 && c == 0) {
                    first = v;
                }
            }
        }
        // Quads between the rings, faced out (or in, for the lining).
        const int stride = kCols + 1;
        for (int r = 0; r + 1 < kRows; ++r) {
            for (int c = 0; c < kCols; ++c) {
                const auto at = [&](int rr, int cc) { return static_cast<std::uint16_t>(first + rr * stride + cc); };
                const float theta = 2.0F * kPi * (static_cast<float>(c) + 0.5F) / kCols;
                const float ox = (inner ? -1.0F : 1.0F) * std::sin(theta);
                const float oz = (inner ? -1.0F : 1.0F) * std::cos(theta);
                b.tri(at(r, c), at(r + 1, c), at(r + 1, c + 1), ox, 0.0F, oz);
                b.tri(at(r, c), at(r + 1, c + 1), at(r, c + 1), ox, 0.0F, oz);
            }
        }
    }
}

/// A LEATHER APRON: bib to the knee, a neck strap, ties round the waist.
void buildApron(DressLayerMesh& mesh, const Rgba8& leather) {
    Builder b{&mesh};
    constexpr float kRowY[] = {1.30F, 1.18F, 1.06F, 0.96F, 0.84F, 0.70F, 0.56F, 0.44F};
    constexpr float kTabY[] = {1.30F, 1.06F, 0.96F, 0.70F, 0.44F};
    constexpr float kHalfW[] = {0.120F, 0.160F, 0.185F, 0.200F, 0.210F};
    constexpr float kZ[] = {0.158F, 0.160F, 0.166F, 0.175F, 0.182F};
    constexpr int kRows = sizeof(kRowY) / sizeof(kRowY[0]);
    constexpr int kCols = 6;
    for (int side = 0; side < 2; ++side) {
        const bool back = side == 1;
        const auto first = static_cast<std::uint16_t>(mesh.vertexCount());
        for (int r = 0; r < kRows; ++r) {
            const float y = kRowY[r];
            const float w = byHeight(kTabY, kHalfW, y);
            const float zc = byHeight(kTabY, kZ, y) - (back ? 0.007F : 0.0F);
            const float t = std::clamp((0.96F - y) / (0.96F - 0.44F), 0.0F, 1.0F);
            const float up = std::clamp((y - 0.96F) / (1.12F - 0.96F), 0.0F, 1.0F);
            for (int c = 0; c <= kCols; ++c) {
                const float u = -1.0F + 2.0F * static_cast<float>(c) / kCols;
                const float x = w * u;
                const float z = zc - 0.055F * u * u;
                // Worn leather: darker at the hem and the edges, a scuff band.
                float k = 1.0F - 0.18F * u * u - (r == kRows - 1 ? 0.2F : 0.0F) - (r == 4 ? 0.08F : 0.0F);
                const Rgba8 colour = back ? tone(leather, 0.5F) : tone(leather, k);
                const float legw = 0.5F * t;
                const float wl = legw * (0.5F + 0.5F * u);
                const float wr = legw - wl;
                const float s = back ? -1.0F : 1.0F;
                b.vertex(x, y, z, s * 0.35F * u, 0.0F, s * 1.0F, colour, {kHips, kSpine2, kLegL, kLegR},
                         {(1.0F - up) * (1.0F - legw), up, wl, wr});
            }
        }
        const int stride = kCols + 1;
        const float s = back ? -1.0F : 1.0F;
        for (int r = 0; r + 1 < kRows; ++r) {
            for (int c = 0; c < kCols; ++c) {
                const auto at = [&](int rr, int cc) { return static_cast<std::uint16_t>(first + rr * stride + cc); };
                b.tri(at(r, c), at(r + 1, c), at(r + 1, c + 1), 0.0F, 0.0F, s);
                b.tri(at(r, c), at(r + 1, c + 1), at(r, c + 1), 0.0F, 0.0F, s);
            }
        }
    }
    // The neck strap: from the bib's corners up over the collarbones to the
    // back of the neck, a finger wide, both faces.
    const Rgba8 strap = tone(leather, 0.7F);
    for (const float sx : {-1.0F, 1.0F}) {
        const float pts[4][3] = {{sx * 0.110F, 1.30F, 0.152F},
                                 {sx * 0.095F, 1.40F, 0.110F},
                                 {sx * 0.075F, 1.47F, 0.020F},
                                 {sx * 0.050F, 1.48F, -0.060F}};
        const auto first = static_cast<std::uint16_t>(mesh.vertexCount());
        for (const auto& p : pts) {
            for (const float off : {-0.014F, 0.014F}) {
                b.vertex(p[0] + off, p[1], p[2], sx * 0.2F, 1.0F, 0.3F, strap, {kSpine3, kSpine2, kHips, kHips},
                         {1.0F, 0.0F, 0.0F, 0.0F});
            }
        }
        for (int i = 0; i < 3; ++i) {
            const auto a = static_cast<std::uint16_t>(first + i * 2);
            for (const float o : {1.0F, -1.0F}) {
                b.tri(a, static_cast<std::uint16_t>(a + 1), static_cast<std::uint16_t>(a + 3), 0.0F, o, o * 0.5F);
                b.tri(a, static_cast<std::uint16_t>(a + 3), static_cast<std::uint16_t>(a + 2), 0.0F, o, o * 0.5F);
            }
        }
    }
    // The ties: a band round the waist.
    {
        constexpr int kCols2 = 18;
        const auto first = static_cast<std::uint16_t>(mesh.vertexCount());
        for (const float y : {0.985F, 0.955F}) {
            for (int c = 0; c <= kCols2; ++c) {
                const float th = 2.0F * kPi * static_cast<float>(c) / kCols2;
                b.vertex(0.192F * std::sin(th), y, -0.010F + 0.158F * std::cos(th), std::sin(th), 0.0F, std::cos(th),
                         strap, {kHips, kHips, kHips, kHips}, {1.0F, 0.0F, 0.0F, 0.0F});
            }
        }
        for (int c = 0; c < kCols2; ++c) {
            const float th = 2.0F * kPi * (static_cast<float>(c) + 0.5F) / kCols2;
            const auto a = static_cast<std::uint16_t>(first + c);
            const auto d = static_cast<std::uint16_t>(first + kCols2 + 1 + c);
            b.tri(a, d, static_cast<std::uint16_t>(d + 1), std::sin(th), 0.0F, std::cos(th));
            b.tri(a, static_cast<std::uint16_t>(d + 1), static_cast<std::uint16_t>(a + 1), std::sin(th), 0.0F,
                  std::cos(th));
        }
    }
}

/// A BRIMLESS WOOL CAP pulled down snug over the hair, its cuff rolled,
/// worn a little back -- the front edge on the brow, the back on the nape --
/// and a soft peak where the knit gathers. It hugs the skull: a bowl that
/// stands off the head reads as a helmet.
void buildWoolCap(DressLayerMesh& mesh, const Rgba8& wool) {
    Builder b{&mesh};
    constexpr float kCx = 0.0F;
    constexpr float kCy = 1.700F;
    constexpr float kCz = -0.018F;
    constexpr float kRx = 0.184F;
    constexpr float kRy = 0.178F;
    constexpr float kRz = 0.172F;
    constexpr int kCols = 20;
    constexpr int kRows = 7;
    const auto rimY = [](float theta) { return 1.688F + 0.046F * std::cos(theta); };
    const auto first = static_cast<std::uint16_t>(mesh.vertexCount());
    // Rows from the crown (0) to the rim, then the cuff rolled up over it.
    for (int r = 0; r <= kRows + 1; ++r) {
        for (int c = 0; c <= kCols; ++c) {
            const float theta = 2.0F * kPi * static_cast<float>(c) / kCols;
            const float top = kCy + kRy;
            const float rim = rimY(theta);
            float y = 0.0F;
            float swell = 1.02F;
            if (r <= kRows) {
                const float s = static_cast<float>(r) / kRows;
                y = top - (top - rim) * (0.10F + 0.90F * s);
            } else {
                y = rim + 0.042F;  // the cuff's top edge, rolled up
                swell = 1.065F;
            }
            const float q = std::clamp((y - kCy) / kRy, -1.0F, 1.0F);
            const float ring = std::sqrt(std::max(0.0F, 1.0F - q * q));
            const float rr = std::max(ring, r >= kRows ? 0.95F : 0.0F) * swell;
            const float x = kCx + kRx * rr * std::sin(theta);
            const float z = kCz + kRz * rr * std::cos(theta);
            // Knit ribs: the rows alternate a shade; the cuff a shade darker.
            float k = (r % 2 == 0) ? 1.0F : 0.9F;
            if (r >= kRows) {
                k = 0.74F;
            }
            b.vertex(x, y, z, std::sin(theta) * rr, q + 0.2F, std::cos(theta) * rr, tone(wool, k),
                     {kHead, kHead, kHead, kHead}, {1.0F, 0.0F, 0.0F, 0.0F});
        }
    }
    const int stride = kCols + 1;
    for (int r = 0; r < kRows + 1; ++r) {
        for (int c = 0; c < kCols; ++c) {
            const auto at = [&](int rr, int cc) { return static_cast<std::uint16_t>(first + rr * stride + cc); };
            const float theta = 2.0F * kPi * (static_cast<float>(c) + 0.5F) / kCols;
            // The cuff's band faces out and a little down; the crown out
            // and up.
            const float oy = r < kRows ? 0.4F : -0.2F;
            b.tri(at(r, c), at(r + 1, c), at(r + 1, c + 1), std::sin(theta), oy, std::cos(theta));
            b.tri(at(r, c), at(r + 1, c + 1), at(r, c + 1), std::sin(theta), oy, std::cos(theta));
        }
    }
    // The crown: a fan to the gathered peak, a little back of centre.
    const auto pole = b.vertex(kCx, kCy + kRy * 1.10F, kCz - 0.02F, 0.0F, 1.0F, 0.0F, tone(wool, 0.95F),
                               {kHead, kHead, kHead, kHead}, {1.0F, 0.0F, 0.0F, 0.0F});
    for (int c = 0; c < kCols; ++c) {
        b.tri(pole, static_cast<std::uint16_t>(first + c), static_cast<std::uint16_t>(first + c + 1), 0.0F, 1.0F,
              0.0F);
    }
}

}  // namespace

Rgba8 dressCoatColour(std::uint8_t index) noexcept { return kCoats[index % kDressCoatCount]; }
Rgba8 dressUnderColour(std::uint8_t index) noexcept { return kUnders[index % kDressUnderCount]; }
Rgba8 dressHairColour(std::uint8_t index) noexcept { return kHairs[index % kDressHairCount]; }
Rgba8 dressSkinColour(std::uint8_t index) noexcept { return kSkins[index % kDressSkinCount]; }
Rgba8 dressLegColour(std::uint8_t index) noexcept { return kLegs[index % kDressLegCount]; }

float dressGirth(std::uint8_t girth) noexcept { return kGirths[girth % kGirths.size()]; }

std::vector<DressDye> dressDyes(std::string_view rigFile, const ActorDress& dress) {
    std::vector<DressDye> out;
    const auto colourFor = [&dress](Role role) -> Rgba8 {
        switch (role) {
            case Role::Coat: return dress.coat != 0U ? dressCoatColour(dress.coat) : Rgba8{0, 0, 0, 0};
            case Role::Under: return dress.under != 0U ? dressUnderColour(dress.under) : Rgba8{0, 0, 0, 0};
            case Role::Hair: return dress.hair != 0U ? dressHairColour(dress.hair) : Rgba8{0, 0, 0, 0};
            case Role::Skin: return dress.skin != 0U ? dressSkinColour(dress.skin) : Rgba8{0, 0, 0, 0};
            case Role::Legs: return dress.legs != 0U ? dressLegColour(dress.legs) : Rgba8{0, 0, 0, 0};
        }
        return Rgba8{0, 0, 0, 0};
    };
    for (const RoleSwatches& row : kRoles) {
        if (row.file != rigFile) {
            continue;
        }
        const Rgba8 target = colourFor(row.role);
        if (target.a == 0U) {
            continue;
        }
        const float base = std::max(1.0F, luminance(row.shades[0]));
        for (std::size_t s = 0; s < row.count && out.size() < kDressDyeMax; ++s) {
            out.push_back(DressDye{row.shades[s], shaded(target, luminance(row.shades[s]) / base)});
        }
    }
    return out;
}

ActorDress actorCrowdDress(std::string_view rigFile, std::int32_t actorId) noexcept {
    const std::uint32_t d = dressDraw(actorId);
    // CLIMAX (V5): a second draw for the head, under its own salt, so a
    // coat and a haircut don't come in pairs.
    const std::uint32_t h = dressDraw(actorId ^ 0x48454144);
    ActorDress dress;
    // The skin of a port: most of the ward fair to olive, some darker, the
    // export's own peach for a few.
    static constexpr std::uint8_t kSkinPool[] = {0, 2, 2, 7, 7, 3, 3, 1, 4, 5, 6, 2};
    // Never Gabri's flame (8): that head is his.
    static constexpr std::uint8_t kHairPool[] = {0, 1, 2, 2, 3, 3, 4, 5, 6, 1, 2, 7, 9, 10, 11, 3};
    if (rigFile == "townswoman.glb") {
        static constexpr std::uint8_t kCoatPool[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 2, 7};
        static constexpr std::uint8_t kUnderPool[] = {0, 1, 2, 5, 7, 4, 1};
        static constexpr std::uint8_t kGirthPool[] = {0, 0, 2, 3, 7, 1, 4};
        // A woman of the quay: bareheaded mostly, a headscarf for some.
        static constexpr std::uint8_t kHatPool[] = {0, 0, 0, 4, 0, 4, 0};
        dress.coat = pick(kCoatPool, d);
        dress.under = pick(kUnderPool, d >> 4U);
        dress.hair = pick(kHairPool, d >> 8U);
        dress.skin = pick(kSkinPool, d >> 12U);
        dress.girth = pick(kGirthPool, d >> 16U);
        dress.hat = pick(kHatPool, h);
        // White hair over linen or white is a ghost under a taproom lamp
        // (Sella at the Gull's bar, against the plaster): the old woman
        // keeps her hair and puts on the brown.
        if (dress.hair == 7U && (dress.under == 1U || dress.under == 7U || dress.under == 0U)) {
            dress.under = 6U;
        }
    } else if (rigFile == "townsman.glb") {
        // Never Brann's moss green (5) or Gabri's white: a crowd man in
        // either reads as the named one's double (talk.png's doorway).
        static constexpr std::uint8_t kCoatPool[] = {0, 1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 4, 6, 15};
        static constexpr std::uint8_t kUnderPool[] = {0, 1, 2, 5, 7, 3};
        static constexpr std::uint8_t kLegPool[] = {0, 1, 2, 3};
        static constexpr std::uint8_t kGirthPool[] = {0, 0, 2, 3, 3, 4, 5, 7, 1};
        // The head: the curls he came with, cropped, or the long hair; a
        // beard or the whiskers or a clean chin; a hat for some.
        static constexpr std::uint8_t kCutPool[] = {0, 0, 1, 1, 2, 0, 1};
        static constexpr std::uint8_t kBeardPool[] = {0, 1, 2, 1, 2, 0, 1};
        static constexpr std::uint8_t kHatPool[] = {0, 0, 1, 0, 3, 0, 0, 1, 0};
        dress.coat = pick(kCoatPool, d);
        dress.under = pick(kUnderPool, d >> 4U);
        dress.hair = pick(kHairPool, d >> 8U);
        dress.skin = pick(kSkinPool, d >> 12U);
        dress.legs = pick(kLegPool, d >> 16U);
        dress.girth = pick(kGirthPool, d >> 20U);
        dress.cut = pick(kCutPool, h);
        dress.beard = pick(kBeardPool, h >> 4U);
        dress.hat = pick(kHatPool, h >> 8U);
        if (dress.hat == static_cast<std::uint8_t>(DressHat::ClerkCap)) {
            dress.cut = static_cast<std::uint8_t>(DressHair::Shorn);  // a cap that close sits on a cropped skull
        }
    } else if (rigFile == "wastrel.glb") {
        // Rags are what they are: undyed, dun, slate, black-brown.
        static constexpr std::uint8_t kCoatPool[] = {0, 4, 6, 8, 12, 0};
        static constexpr std::uint8_t kGirthPool[] = {0, 1, 1, 2, 0};
        static constexpr std::uint8_t kCutPool[] = {0, 0, 1, 3, 0};
        static constexpr std::uint8_t kBeardPool[] = {0, 0, 1, 3, 0, 1};
        static constexpr std::uint8_t kHatPool[] = {0, 0, 2, 0, 0, 1};
        dress.coat = pick(kCoatPool, d);
        dress.hair = pick(kHairPool, d >> 8U);
        dress.skin = pick(kSkinPool, d >> 12U);
        dress.girth = pick(kGirthPool, d >> 16U);
        dress.cut = pick(kCutPool, h);
        dress.beard = pick(kBeardPool, h >> 4U);
        dress.hat = pick(kHatPool, h >> 8U);
        if (dress.hat == static_cast<std::uint8_t>(DressHat::Hood)) {
            dress.cut = static_cast<std::uint8_t>(DressHair::Shorn);  // under the hood
        }
    } else if (rigFile == "dockhand.glb") {
        // CLIMAX (V5): the quay's own kit, dyed -- jerkin, tunic and hood --
        // so two hands from the boats aren't one man twice.
        static constexpr std::uint8_t kCoatPool[] = {0, 2, 6, 9, 15, 12, 11, 0};
        static constexpr std::uint8_t kUnderPool[] = {0, 2, 5, 6, 1, 0};
        static constexpr std::uint8_t kHoodPool[] = {0, 1, 2, 3, 6, 5, 0, 2};
        static constexpr std::uint8_t kGirthPool[] = {0, 3, 4, 2, 0, 5};
        static constexpr std::uint8_t kChinPool[] = {0, 0, 2, 3, 0};
        dress.coat = pick(kCoatPool, d);
        dress.under = pick(kUnderPool, d >> 4U);
        dress.hair = pick(kHoodPool, d >> 8U);
        dress.skin = pick(kSkinPool, d >> 12U);
        dress.girth = pick(kGirthPool, d >> 16U);
        dress.beard = pick(kChinPool, h >> 4U);
    } else if (rigFile == "watchman.glb" || rigFile == "knight.glb") {
        // A uniform stays a uniform; the man in it is his own size, and his
        // own chin.
        static constexpr std::uint8_t kGirthPool[] = {0, 3, 4, 2, 0, 5};
        static constexpr std::uint8_t kBeardPool[] = {0, 0, 2, 3, 0, 2, 0};
        dress.skin = pick(kSkinPool, d >> 12U);
        dress.girth = pick(kGirthPool, d >> 16U);
        dress.beard = pick(kBeardPool, h >> 4U);
        dress.hair = pick(kHairPool, d >> 8U);
    }
    return dress;
}

DressLayerMesh buildDressLayer(DressLayer layer, Rgba8 cloth) {
    DressLayerMesh mesh;
    switch (layer) {
        case DressLayer::LongCoat:
            buildLongCoat(mesh, cloth.a != 0U ? cloth : dressCoatColour(kCoatClerkGrey));
            break;
        case DressLayer::Apron:
            buildApron(mesh, cloth.a != 0U ? cloth : Rgba8{104, 72, 46, 255});
            break;
        case DressLayer::WoolCap:
            buildWoolCap(mesh, cloth.a != 0U ? cloth : Rgba8{70, 62, 56, 255});
            break;
    }
    return mesh;
}

// --- CLIMAX (V5): THE HEAD -------------------------------------------------

namespace {

/// Each rig's own hair and beard attachments (the exports' bone names; see
/// DressTransplant). A rig not listed has its hair in the head itself.
struct OwnHead {
    std::string_view file;
    std::string_view hair;
    std::string_view beard;
    std::string_view chops;
};
constexpr OwnHead kOwnHeads[] = {
    {"townsman.glb", "SM_Gen_Chr_Attach_Hair_08", "", "SM_Gen_Chr_Attach_Chops_01"},
    {"wastrel.glb", "SM_Gen_Chr_Attach_Hair_07", "SM_Gen_Chr_Attach_Beard_01", ""},
};
constexpr DressTransplant kLongHair{"wastrel.glb", "SM_Gen_Chr_Attach_Hair_07"};
constexpr DressTransplant kCurls{"townsman.glb", "SM_Gen_Chr_Attach_Hair_08"};
constexpr DressTransplant kFullBeard{"wastrel.glb", "SM_Gen_Chr_Attach_Beard_01"};
constexpr DressTransplant kChops{"townsman.glb", "SM_Gen_Chr_Attach_Chops_01"};

[[nodiscard]] const OwnHead* ownHeadOf(std::string_view file) noexcept {
    for (const OwnHead& own : kOwnHeads) {
        if (own.file == file) {
            return &own;
        }
    }
    return nullptr;
}

/// Rigs whose skull takes another rig's hair: the bareheaded ones. The
/// Watch's helmet, the quay's hood and the woman's own long hair would
/// swallow or fight a cut; a beard still hangs below any of them.
[[nodiscard]] bool takesCut(std::string_view file) noexcept {
    return file == "townsman.glb" || file == "wastrel.glb";
}
[[nodiscard]] bool takesBeard(std::string_view file) noexcept {
    return file == "townsman.glb" || file == "wastrel.glb" || file == "watchman.glb" || file == "dockhand.glb" ||
           file == "knight.glb";
}

}  // namespace

std::vector<DressTransplant> dressTransplants(std::string_view rigFile, const ActorDress& dress) {
    std::vector<DressTransplant> out;
    const OwnHead* own = ownHeadOf(rigFile);
    const auto has = [&](std::string_view bone) {
        return own != nullptr && (own->hair == bone || own->beard == bone || own->chops == bone);
    };
    if (takesCut(rigFile)) {
        if (dress.cut == static_cast<std::uint8_t>(DressHair::Long) && !has(kLongHair.bone)) {
            out.push_back(kLongHair);
        } else if (dress.cut == static_cast<std::uint8_t>(DressHair::Curls) && !has(kCurls.bone)) {
            out.push_back(kCurls);
        }
    }
    if (takesBeard(rigFile)) {
        if (dress.beard == static_cast<std::uint8_t>(DressBeard::Full) && !has(kFullBeard.bone)) {
            out.push_back(kFullBeard);
        } else if (dress.beard == static_cast<std::uint8_t>(DressBeard::Chops) && !has(kChops.bone)) {
            out.push_back(kChops);
        }
    }
    return out;
}

std::vector<std::string_view> dressHiddenAttachments(std::string_view rigFile, const ActorDress& dress) {
    std::vector<std::string_view> out;
    const OwnHead* own = ownHeadOf(rigFile);
    if (own == nullptr) {
        return out;
    }
    if (dress.cut != 0U) {
        const bool keep = (dress.cut == static_cast<std::uint8_t>(DressHair::Long) && own->hair == kLongHair.bone) ||
                          (dress.cut == static_cast<std::uint8_t>(DressHair::Curls) && own->hair == kCurls.bone);
        if (!keep && !own->hair.empty()) {
            out.push_back(own->hair);
        }
    }
    if (dress.beard != 0U) {
        const bool full = dress.beard == static_cast<std::uint8_t>(DressBeard::Full);
        const bool chops = dress.beard == static_cast<std::uint8_t>(DressBeard::Chops);
        if (!own->beard.empty() && !(full && own->beard == kFullBeard.bone)) {
            out.push_back(own->beard);
        }
        if (!own->chops.empty() && !(chops && own->chops == kChops.bone)) {
            out.push_back(own->chops);
        }
    }
    return out;
}

Rgba8 dressHairShade(const ActorDress& dress, float y, bool beard) noexcept {
    // The Generic rigs' own hair and beard swatches.
    Rgba8 base = beard ? Rgba8{58, 47, 33, 255} : Rgba8{79, 65, 45, 255};
    if (dress.hair != 0U) {
        base = dressHairColour(dress.hair);
        if (beard) {
            base = shaded(base, 0.82F);
        }
    }
    if (dress.hair == kHairFlame) {
        // "A lighter orange at the base and darkened the longer it went
        // out": the crown bright, the ends at the shoulders a deep red.
        const float t = std::clamp((1.86F - y) / (1.86F - 1.45F), 0.0F, 1.0F);
        const Rgba8 root{226, 112, 38, 255};
        const Rgba8 ends{118, 30, 16, 255};
        const auto mixc = [t](std::uint8_t p, std::uint8_t q) {
            return static_cast<std::uint8_t>(static_cast<float>(p) + (static_cast<float>(q) - static_cast<float>(p)) * t);
        };
        return Rgba8{mixc(root.r, ends.r), mixc(root.g, ends.g), mixc(root.b, ends.b), 255};
    }
    return base;
}

namespace {

/// One ring of a head shell: at height `y`, half-widths `rx` (across) and
/// `rz` (front to back) about `cz`, and the front left open within `open`
/// radians either side of +Z (a hood's face).
struct ShellRing {
    float y;
    float rx;
    float rz;
    float cz;
    float open;
};

/// A closed shell of rings from the crown down, both faces (the lining a
/// shade darker), on `bones`/`weights` blended from the top ring's to the
/// bottom's by height. `cap` closes the crown with a fan.
void buildShell(DressLayerMesh& mesh, const ShellRing* rings, int count, const Rgba8& cloth, bool cap,
                std::uint8_t lowBone, float lowFrom) {
    Builder b{&mesh};
    constexpr int kCols = 22;
    const Rgba8 lining = tone(cloth, 0.5F);
    for (int side = 0; side < 2; ++side) {
        const bool inner = side == 1;
        const float s = inner ? -1.0F : 1.0F;
        const auto first = static_cast<std::uint16_t>(mesh.vertexCount());
        for (int r = 0; r < count; ++r) {
            const ShellRing& ring = rings[r];
            const float off = inner ? 0.006F : 0.0F;
            for (int c = 0; c <= kCols; ++c) {
                const float theta = 2.0F * kPi * static_cast<float>(c) / kCols;
                const float sx = std::sin(theta);
                const float cz = std::cos(theta);
                const float x = (ring.rx - off) * sx;
                const float z = ring.cz + (ring.rz - off) * cz;
                float k = (r % 2 == 0) ? 1.0F : 0.94F;
                k *= 0.84F + 0.16F * static_cast<float>(count - r) / static_cast<float>(count);
                const float low = lowFrom > ring.y ? std::clamp((lowFrom - ring.y) / 0.25F, 0.0F, 1.0F) : 0.0F;
                b.vertex(x, ring.y, z, s * sx / std::max(0.01F, ring.rx), s * 0.25F, s * cz / std::max(0.01F, ring.rz),
                         inner ? lining : tone(cloth, k), {kHead, lowBone, kHead, kHead}, {1.0F - low, low, 0.0F, 0.0F});
            }
        }
        const int stride = kCols + 1;
        for (int r = 0; r + 1 < count; ++r) {
            for (int c = 0; c < kCols; ++c) {
                const float theta = 2.0F * kPi * (static_cast<float>(c) + 0.5F) / kCols;
                const float open = std::max(rings[r].open, rings[r + 1].open);
                const float fromFront = std::fabs(std::remainder(theta, 2.0F * kPi));
                if (open > 0.0F && fromFront < open) {
                    continue;  // the face
                }
                const auto at = [&](int rr, int cc) { return static_cast<std::uint16_t>(first + rr * stride + cc); };
                b.tri(at(r, c), at(r + 1, c), at(r + 1, c + 1), s * std::sin(theta), 0.0F, s * std::cos(theta));
                b.tri(at(r, c), at(r + 1, c + 1), at(r, c + 1), s * std::sin(theta), 0.0F, s * std::cos(theta));
            }
        }
        if (cap) {
            const ShellRing& top = rings[0];
            const auto pole = b.vertex(0.0F, top.y + 0.02F, top.cz, 0.0F, s, 0.0F, inner ? lining : tone(cloth, 1.04F),
                                       {kHead, kHead, kHead, kHead}, {1.0F, 0.0F, 0.0F, 0.0F});
            for (int c = 0; c < kCols; ++c) {
                b.tri(pole, static_cast<std::uint16_t>(first + c), static_cast<std::uint16_t>(first + c + 1), 0.0F, s,
                      0.0F);
            }
        }
    }
}

/// A flat ring (a brim) between radii `inner`..`outer` at `y`, its rim
/// dipping `droop` at the front and back, both faces.
void buildBrim(DressLayerMesh& mesh, float y, float rxIn, float rzIn, float rxOut, float rzOut, float cz,
               float droop, const Rgba8& cloth) {
    Builder b{&mesh};
    constexpr int kCols = 26;
    for (int side = 0; side < 2; ++side) {
        const float s = side == 0 ? 1.0F : -1.0F;
        const float lift = side == 0 ? 0.004F : 0.0F;
        const auto first = static_cast<std::uint16_t>(mesh.vertexCount());
        for (int c = 0; c <= kCols; ++c) {
            const float theta = 2.0F * kPi * static_cast<float>(c) / kCols;
            const float sx = std::sin(theta);
            const float cz2 = std::cos(theta);
            const float dip = droop * cz2 * cz2;
            const Rgba8 top = tone(cloth, side == 0 ? 0.92F : 0.6F);
            b.vertex(rxIn * sx, y + lift, cz + rzIn * cz2, 0.0F, s, 0.0F, top, {kHead, kHead, kHead, kHead},
                     {1.0F, 0.0F, 0.0F, 0.0F});
            b.vertex(rxOut * sx, y + lift - dip, cz + rzOut * cz2, 0.0F, s, 0.0F, tone(top, 0.86F),
                     {kHead, kHead, kHead, kHead}, {1.0F, 0.0F, 0.0F, 0.0F});
        }
        for (int c = 0; c < kCols; ++c) {
            const auto a0 = static_cast<std::uint16_t>(first + c * 2);
            const auto a1 = static_cast<std::uint16_t>(a0 + 1);
            const auto b0 = static_cast<std::uint16_t>(a0 + 2);
            const auto b1 = static_cast<std::uint16_t>(a0 + 3);
            b.tri(a0, a1, b1, 0.0F, s, 0.0F);
            b.tri(a0, b1, b0, 0.0F, s, 0.0F);
        }
    }
}

}  // namespace

float dressFaceDepth(std::string_view rigFile) noexcept {
    // Measured off the bind meshes: the skin's front at x 0.036, y 1.668.
    if (rigFile == "townsman.glb") {
        return 0.125F;
    }
    if (rigFile == "townswoman.glb") {
        return 0.121F;
    }
    return 0.0F;
}

Rgba8 dressIrisColour(std::uint32_t dressKey) noexcept {
    static constexpr Rgba8 kIris[] = {{78, 50, 30, 255},  {96, 66, 38, 255},   {64, 44, 28, 255},
                                      {104, 84, 52, 255}, {92, 104, 112, 255}, {70, 104, 140, 255},
                                      {82, 100, 60, 255}, {84, 58, 34, 255}};
    const std::uint32_t h = (dressKey * 2654435761U) >> 29U;
    return kIris[h & 7U];
}

DressLayerMesh buildDressFace(Rgba8 brow, Rgba8 iris, float faceZ) {
    DressLayerMesh mesh;
    if (faceZ <= 0.0F) {
        return mesh;
    }
    Builder b{&mesh};
    const std::array<std::uint8_t, 4> head{kHead, kHead, kHead, kHead};
    const std::array<float, 4> rigid{1.0F, 0.0F, 0.0F, 0.0F};
    // A quad facing +z (the face's way), corners given clockwise from the
    // top-left as seen from in front.
    const auto quad = [&](float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3, float z,
                          const Rgba8& c) {
        const auto a = b.vertex(x0, y0, z, 0.0F, 0.0F, 1.0F, c, head, rigid);
        const auto bb = b.vertex(x1, y1, z, 0.0F, 0.0F, 1.0F, c, head, rigid);
        const auto cc = b.vertex(x2, y2, z, 0.0F, 0.0F, 1.0F, c, head, rigid);
        const auto d = b.vertex(x3, y3, z, 0.0F, 0.0F, 1.0F, c, head, rigid);
        b.tri(a, cc, bb, 0.0F, 0.0F, 1.0F);
        b.tri(a, d, cc, 0.0F, 0.0F, 1.0F);
    };
    for (const float side : {-1.0F, 1.0F}) {
        const float cx = 0.036F * side;
        // The brow: a short bar over the eye, heavier and lower at the inner
        // end, a touch proud so it shades.
        const float inner = cx - 0.016F * side;
        const float outer = cx + 0.019F * side;
        quad(inner, 1.7065F, outer, 1.7115F, outer, 1.7045F, inner, 1.6975F, faceZ + 0.0045F, brow);
        // The eye: a dark lid line and an iris under it.
        const Rgba8 lid{36, 26, 22, 255};
        quad(cx - 0.012F, 1.6735F, cx + 0.012F, 1.6735F, cx + 0.011F, 1.6695F, cx - 0.011F, 1.6695F,
             faceZ + 0.0030F, lid);
        quad(cx - 0.0055F, 1.6700F, cx + 0.0055F, 1.6700F, cx + 0.0055F, 1.6620F, cx - 0.0055F, 1.6620F,
             faceZ + 0.0025F, iris);
        // A catch-light, a pin of white high in the iris.
        const Rgba8 glint{236, 232, 224, 255};
        quad(cx + 0.0005F, 1.6688F, cx + 0.0030F, 1.6688F, cx + 0.0030F, 1.6668F, cx + 0.0005F, 1.6668F,
             faceZ + 0.0032F, glint);
    }
    return mesh;
}

DressLayerMesh buildDressHat(DressHat hat, Rgba8 cloth) {
    DressLayerMesh mesh;
    switch (hat) {
        case DressHat::None:
            break;
        case DressHat::Felt: {
            // A felt hat, a soft crown pinched a little at the top, a brim a
            // hand wide dipping fore and aft. Sits over a head of hair.
            const Rgba8 felt = cloth.a != 0U ? cloth : Rgba8{74, 60, 46, 255};
            constexpr ShellRing kCrown[] = {{1.925F, 0.120F, 0.135F, -0.020F, 0.0F},
                                            {1.910F, 0.165F, 0.180F, -0.020F, 0.0F},
                                            {1.860F, 0.192F, 0.205F, -0.020F, 0.0F},
                                            {1.800F, 0.204F, 0.214F, -0.020F, 0.0F},
                                            {1.762F, 0.205F, 0.214F, -0.020F, 0.0F}};
            buildShell(mesh, kCrown, 5, felt, true, kHead, 0.0F);
            // The band, darker, round the crown's foot.
            const Rgba8 band = tone(felt, 0.45F);
            constexpr ShellRing kBand[] = {{1.800F, 0.209F, 0.218F, -0.020F, 0.0F},
                                           {1.766F, 0.209F, 0.218F, -0.020F, 0.0F}};
            buildShell(mesh, kBand, 2, band, false, kHead, 0.0F);
            // Wide and soft: the brim of a man out in the weather, not a
            // townsman's bowler.
            buildBrim(mesh, 1.762F, 0.200F, 0.208F, 0.370F, 0.385F, -0.015F, 0.070F, felt);
            break;
        }
        case DressHat::Hood: {
            // Wool, up over the head and down to the shoulders, the face
            // open. Over a shorn skull (the hair under it is hidden).
            const Rgba8 wool = cloth.a != 0U ? cloth : Rgba8{88, 76, 62, 255};
            constexpr ShellRing kHood[] = {{1.905F, 0.110F, 0.120F, -0.030F, 0.0F},
                                           {1.870F, 0.165F, 0.180F, -0.030F, 0.0F},
                                           {1.800F, 0.180F, 0.200F, -0.020F, 0.55F},
                                           {1.700F, 0.182F, 0.205F, -0.010F, 0.80F},
                                           {1.610F, 0.176F, 0.198F, -0.010F, 0.85F},
                                           {1.530F, 0.190F, 0.190F, -0.020F, 0.70F},
                                           {1.470F, 0.250F, 0.200F, -0.030F, 0.45F},
                                           {1.420F, 0.290F, 0.215F, -0.030F, 0.30F}};
            buildShell(mesh, kHood, 8, wool, true, kSpine3, 1.62F);
            break;
        }
        case DressHat::ClerkCap: {
            // A clerk's round cap of black wool, flat-topped and close, on a
            // cropped skull.
            const Rgba8 black = cloth.a != 0U ? cloth : Rgba8{40, 36, 38, 255};
            constexpr ShellRing kCap[] = {{1.835F, 0.118F, 0.124F, -0.005F, 0.0F},
                                          {1.828F, 0.146F, 0.152F, -0.005F, 0.0F},
                                          {1.790F, 0.150F, 0.158F, -0.005F, 0.0F},
                                          {1.738F, 0.148F, 0.156F, -0.005F, 0.0F},
                                          {1.722F, 0.144F, 0.152F, -0.005F, 0.0F}};
            buildShell(mesh, kCap, 5, black, true, kHead, 0.0F);
            break;
        }
        case DressHat::Scarf: {
            // A headscarf tied at the nape, over the hair, low at the back.
            // Dyed cotton taken down a shade: never a white puff on her head.
            const Rgba8 cotton = cloth.a != 0U ? tone(cloth, 0.62F) : Rgba8{132, 70, 52, 255};
            // Over the townswoman's own hair (it rides her head, it can't be
            // hidden), close on the crown, tied flat at the back.
            constexpr ShellRing kScarf[] = {{1.862F, 0.100F, 0.115F, -0.030F, 0.0F},
                                            {1.842F, 0.158F, 0.178F, -0.030F, 0.0F},
                                            {1.775F, 0.178F, 0.205F, -0.040F, 0.0F},
                                            {1.705F, 0.176F, 0.200F, -0.058F, 0.0F},
                                            {1.650F, 0.160F, 0.180F, -0.075F, 0.0F}};
            buildShell(mesh, kScarf, 5, cotton, true, kHead, 0.0F);
            // The knot and its tails at the nape.
            constexpr ShellRing kKnot[] = {{1.660F, 0.030F, 0.025F, -0.235F, 0.0F},
                                           {1.640F, 0.050F, 0.040F, -0.240F, 0.0F},
                                           {1.590F, 0.045F, 0.030F, -0.235F, 0.0F},
                                           {1.540F, 0.030F, 0.018F, -0.225F, 0.0F}};
            buildShell(mesh, kKnot, 4, tone(cotton, 0.85F), true, kHead, 0.0F);
            break;
        }
    }
    return mesh;
}

}  // namespace granadad::render3d
