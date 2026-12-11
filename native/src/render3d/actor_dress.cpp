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
    ActorDress dress;
    // The skin of a port: most of the ward fair to olive, some darker, the
    // export's own peach for a few.
    static constexpr std::uint8_t kSkinPool[] = {0, 2, 2, 7, 7, 3, 3, 1, 4, 5, 6, 2};
    static constexpr std::uint8_t kHairPool[] = {0, 1, 2, 2, 3, 3, 4, 5, 6, 1, 2, 7};
    if (rigFile == "townswoman.glb") {
        static constexpr std::uint8_t kCoatPool[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 2, 7};
        static constexpr std::uint8_t kUnderPool[] = {0, 1, 2, 5, 7, 4, 1};
        static constexpr std::uint8_t kGirthPool[] = {0, 0, 2, 3, 7, 1, 4};
        dress.coat = pick(kCoatPool, d);
        dress.under = pick(kUnderPool, d >> 4U);
        dress.hair = pick(kHairPool, d >> 8U);
        dress.skin = pick(kSkinPool, d >> 12U);
        dress.girth = pick(kGirthPool, d >> 16U);
        // White hair over linen or white is a ghost under a taproom lamp
        // (Sella at the Gull's bar, against the plaster): the old woman
        // keeps her hair and puts on the brown.
        if (dress.hair == 7U && (dress.under == 1U || dress.under == 7U || dress.under == 0U)) {
            dress.under = 6U;
        }
    } else if (rigFile == "townsman.glb") {
        static constexpr std::uint8_t kCoatPool[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 4, 6};
        static constexpr std::uint8_t kUnderPool[] = {0, 1, 2, 5, 7, 3};
        static constexpr std::uint8_t kLegPool[] = {0, 1, 2, 3};
        static constexpr std::uint8_t kGirthPool[] = {0, 0, 2, 3, 3, 4, 5, 7, 1};
        dress.coat = pick(kCoatPool, d);
        dress.under = pick(kUnderPool, d >> 4U);
        dress.hair = pick(kHairPool, d >> 8U);
        dress.skin = pick(kSkinPool, d >> 12U);
        dress.legs = pick(kLegPool, d >> 16U);
        dress.girth = pick(kGirthPool, d >> 20U);
    } else if (rigFile == "wastrel.glb") {
        // Rags are what they are: undyed, dun, slate, black-brown.
        static constexpr std::uint8_t kCoatPool[] = {0, 4, 6, 8, 12, 0};
        static constexpr std::uint8_t kGirthPool[] = {0, 1, 1, 2, 0};
        dress.coat = pick(kCoatPool, d);
        dress.hair = pick(kHairPool, d >> 8U);
        dress.skin = pick(kSkinPool, d >> 12U);
        dress.girth = pick(kGirthPool, d >> 16U);
    } else if (rigFile == "watchman.glb" || rigFile == "dockhand.glb" || rigFile == "knight.glb") {
        // A uniform stays a uniform; the man in it is his own size.
        static constexpr std::uint8_t kGirthPool[] = {0, 3, 4, 2, 0, 5};
        dress.skin = pick(kSkinPool, d >> 12U);
        dress.girth = pick(kGirthPool, d >> 16U);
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

}  // namespace granadad::render3d
