#include "granadad/render3d/outfall_stage.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "granadad/render/session.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/render3d/actor_dress.hpp"
#include "granadad/render3d/actor_instances.hpp"
#include "granadad/render3d/world_scene.hpp"
#include "granadad/sim/dungeon.hpp"

namespace granadad::render3d {

namespace sim = granadad::sim;

namespace {

constexpr float kPi = 3.14159265358979323846F;
constexpr float kPersonTall = 1.875F;

// --- the skin -------------------------------------------------------------

void vertex(MeshData& mesh, float x, float y, float z, Vec3 n, Rgba8 c) {
    mesh.positions.push_back(x);
    mesh.positions.push_back(y);
    mesh.positions.push_back(z);
    mesh.texcoords.push_back(0.0F);
    mesh.texcoords.push_back(0.0F);
    mesh.normals.push_back(n.x);
    mesh.normals.push_back(n.y);
    mesh.normals.push_back(n.z);
    mesh.colours.push_back(c.r);
    mesh.colours.push_back(c.g);
    mesh.colours.push_back(c.b);
    mesh.colours.push_back(c.a);
}

[[nodiscard]] Rgba8 mixRgb(Rgba8 a, Rgba8 b, float t) noexcept {
    const auto ch = [t](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>(std::lround(static_cast<float>(x) +
                                                     (static_cast<float>(y) - static_cast<float>(x)) * t));
    };
    return Rgba8{ch(a.r, b.r), ch(a.g, b.g), ch(a.b, b.b), 255};
}

/// One part of the hide: a flattened pillow over an ellipse turned `turn`
/// radians, `half` long and `wide` across, `lift` high in its middle,
/// creased. The colour darkens in the creases and toward `cuff` (the open
/// end of a sleeve or a leg, +1 the far end along, 0 none).
struct Pillow {
    float cx, cz;
    float half, wide;
    float turn;
    float lift;
    float cuff;
};

constexpr Rgba8 kHide{164, 134, 104, 255};
constexpr Rgba8 kCrease{104, 80, 62, 255};
constexpr Rgba8 kHole{22, 12, 10, 255};

[[nodiscard]] float crease(float x, float z) noexcept {
    return std::sin(x * 17.0F + z * 6.0F) * std::sin(z * 13.0F - x * 5.0F);
}

[[nodiscard]] float pillowHeight(const Pillow& p, float x, float z) noexcept {
    const float c = std::cos(p.turn);
    const float s = std::sin(p.turn);
    const float lx = (x - p.cx) * c + (z - p.cz) * s;
    const float lz = -(x - p.cx) * s + (z - p.cz) * c;
    const float rho2 = (lz / p.half) * (lz / p.half) + (lx / p.wide) * (lx / p.wide);
    const float body = std::max(0.0F, 1.0F - rho2);
    return 0.004F + p.lift * body * (0.8F + 0.2F * crease(x, z)) + 0.012F * body * crease(x * 1.7F, z * 1.3F);
}

void addPillow(MeshData& mesh, const Pillow& p) {
    constexpr int kRings = 5;
    constexpr int kSegments = 18;
    const float c = std::cos(p.turn);
    const float s = std::sin(p.turn);
    const auto base = static_cast<std::uint16_t>(mesh.vertexCount());
    const auto put = [&](float along, float across) {
        const float x = p.cx + across * c - along * s;
        const float z = p.cz + across * s + along * c;
        const float y = pillowHeight(p, x, z);
        const float e = 0.01F;
        const float nx = -(pillowHeight(p, x + e, z) - pillowHeight(p, x - e, z)) / (2.0F * e);
        const float nz = -(pillowHeight(p, x, z + e) - pillowHeight(p, x, z - e)) / (2.0F * e);
        const float len = std::sqrt(nx * nx + 1.0F + nz * nz);
        const float fold = std::clamp(0.5F - 0.9F * crease(x, z), 0.0F, 1.0F);
        Rgba8 colour = mixRgb(kHide, kCrease, fold * 0.7F);
        if (p.cuff != 0.0F) {
            const float end = std::clamp((along / p.half * p.cuff - 0.72F) / 0.28F, 0.0F, 1.0F);
            colour = mixRgb(colour, kHole, end * 0.85F);
        }
        vertex(mesh, x, y, z, Vec3{nx / len, 1.0F / len, nz / len}, colour);
    };
    put(0.0F, 0.0F);
    for (int r = 1; r <= kRings; ++r) {
        const float rho = static_cast<float>(r) / static_cast<float>(kRings);
        for (int k = 0; k < kSegments; ++k) {
            const float phi = 2.0F * kPi * static_cast<float>(k) / static_cast<float>(kSegments);
            put(p.half * rho * std::cos(phi), p.wide * rho * std::sin(phi));
        }
    }
    // A ring vertex's index; the winding is CCW seen from above.
    const auto at = [&](int r, int k) {
        return static_cast<std::uint16_t>(base + 1 + (r - 1) * kSegments + (k % kSegments));
    };
    // The local frame (along, across) maps to the scene's (z, x), which
    // mirrors the turn: a ring walked by increasing phi runs clockwise seen
    // from above, so its fan is base, k, k + 1.
    for (int k = 0; k < kSegments; ++k) {
        mesh.indices.push_back(base);
        mesh.indices.push_back(at(1, k));
        mesh.indices.push_back(at(1, k + 1));
    }
    for (int r = 1; r < kRings; ++r) {
        for (int k = 0; k < kSegments; ++k) {
            const std::uint16_t a = at(r, k);
            const std::uint16_t b = at(r, k + 1);
            const std::uint16_t cc = at(r + 1, k + 1);
            const std::uint16_t d = at(r + 1, k);
            for (const std::uint16_t i : {a, d, cc, a, cc, b}) {
                mesh.indices.push_back(i);
            }
        }
    }
}

/// A limb from (x0, z0) to (x1, z1), `wide` across, the open end at the far one.
[[nodiscard]] Pillow limb(float x0, float z0, float x1, float z1, float wide, float lift) noexcept {
    const float dx = x1 - x0;
    const float dz = z1 - z0;
    // turn: the angle that takes local +along (scene +Z) onto the limb.
    return Pillow{(x0 + x1) * 0.5F, (z0 + z1) * 0.5F, 0.5F * std::sqrt(dx * dx + dz * dz), wide,
                  std::atan2(-dx, dz), lift, 1.0F};
}

/// A dark opening laid on the hide: a strip down (xs, zs) `w` wide at each
/// point, raw at the lips and black in the middle.
void addGap(MeshData& mesh, const Pillow& under, const float* xs, const float* zs, const float* ws, int count) {
    constexpr Rgba8 kLip{176, 92, 72, 255};
    const Vec3 up{0.0F, 1.0F, 0.0F};
    const auto base = static_cast<std::uint16_t>(mesh.vertexCount());
    for (int i = 0; i < count; ++i) {
        const float x = xs[i];
        const float z = zs[i];
        const float w = ws[i];
        vertex(mesh, x - w, pillowHeight(under, x - w, z) + 0.006F, z, up, kLip);
        vertex(mesh, x, pillowHeight(under, x, z) + 0.004F, z, up, kHole);
        vertex(mesh, x + w, pillowHeight(under, x + w, z) + 0.006F, z, up, kLip);
    }
    for (int i = 0; i + 1 < count; ++i) {
        const auto row = static_cast<std::uint16_t>(base + 3 * i);
        const auto next = static_cast<std::uint16_t>(base + 3 * (i + 1));
        for (int k = 0; k < 2; ++k) {
            const auto l0 = static_cast<std::uint16_t>(row + k);
            const auto r0 = static_cast<std::uint16_t>(row + k + 1);
            const auto l1 = static_cast<std::uint16_t>(next + k);
            const auto r1 = static_cast<std::uint16_t>(next + k + 1);
            for (const std::uint16_t idx : {l0, l1, r1, l0, r1, r0}) {
                mesh.indices.push_back(idx);
            }
        }
    }
}

/// A dark hole on the hide: an ellipse fan over `under`.
void addHole(MeshData& mesh, const Pillow& under, float cx, float cz, float rx, float rz) {
    constexpr int kSegments = 12;
    const Vec3 up{0.0F, 1.0F, 0.0F};
    const auto base = static_cast<std::uint16_t>(mesh.vertexCount());
    vertex(mesh, cx, pillowHeight(under, cx, cz) + 0.003F, cz, up, kHole);
    for (int k = 0; k < kSegments; ++k) {
        const float phi = 2.0F * kPi * static_cast<float>(k) / static_cast<float>(kSegments);
        const float x = cx + rx * std::cos(phi);
        const float z = cz + rz * std::sin(phi);
        vertex(mesh, x, pillowHeight(under, x, z) + 0.006F, z, up, Rgba8{120, 70, 56, 255});
    }
    for (int k = 0; k < kSegments; ++k) {
        mesh.indices.push_back(base);
        mesh.indices.push_back(static_cast<std::uint16_t>(base + 1 + (k + 1) % kSegments));
        mesh.indices.push_back(static_cast<std::uint16_t>(base + 1 + k));
    }
}

// --- the stage ------------------------------------------------------------

[[nodiscard]] float clamp01(float v) noexcept { return std::clamp(v, 0.0F, 1.0F); }

struct Stage {
    SceneDescription& scene;
    const render::Session& session;
    const StaticCatalogue& catalogue;
    bool perPixel;
    render::Camera view;
    Vec3 eye;
    float veil;
    const PieceSpec* flame = nullptr;
    int flameIndex = -1;

    /// A glow facing the eye. `close`: drawn at its own strength up close
    /// too (the flare, a glint) -- the hung lanterns' halos fade within a
    /// few tiles of the eye so a lamp you stand under doesn't white out.
    void halo(Vec3 at, Rgba8 colour, float size, float alpha, bool close = false) {
        if (flame == nullptr || flameIndex < 0 || alpha <= 0.004F) {
            return;
        }
        Rgba8 tint = colour;
        tint.a = static_cast<std::uint8_t>(std::lround(255.0F * clamp01(alpha)));
        StaticInstance h;
        h.piece = static_cast<std::uint16_t>(flameIndex);
        h.role = static_cast<std::uint8_t>(PieceRole::Flame);
        h.scale = Vec3{size / std::max(0.01F, flame->width) * flame->scale,
                       size / std::max(0.01F, flame->height) * flame->scale, -1.0F * flame->scale};
        h.tint = tint;
        h.tint2 = tint;
        h.tint3 = tint;
        h.tint4 = tint;
        h.mode = kDrawHalo;
        h.gradientFrom = 0.0F;
        h.gradientTo = flame->width;
        h.gradientFromZ = 0.0F;
        h.gradientToZ = flame->height;
        faceHaloToEye(h, *flame, at, eye, veil);
        if (close) {
            h.tint.a = tint.a;
            h.tint2.a = tint.a;
            h.tint3.a = tint.a;
            h.tint4.a = tint.a;
        }
        scene.statics.push_back(h);
    }

    void light(Vec3 at, Vec3 colour, float radius, float peak, std::uint32_t flicker = 0U, float depth = 0.0F) {
        if (!perPixel || peak <= 0.01F) {
            return;
        }
        ScenePointLight pl;
        pl.position = at;
        pl.colour = colour;
        pl.radius = radius;
        pl.peak = peak;
        pl.flicker = flicker;
        pl.flickerDepth = depth;
        scene.lights.push_back(pl);
    }

    /// An item row from the catalogue, its base at a scene point. A lantern
    /// stands on its foot (its origin is the ring, 0.3 over the foot at the
    /// row's own scale -- the Parlour table's lantern); anything else lies
    /// at its row's lift, as on the ground.
    bool item(std::string_view id, Vec3 at, float yaw, float scaleBy, bool lit) {
        const PieceSpec* spec = catalogue.itemPiece(id);
        if (spec == nullptr) {
            return false;
        }
        const int index = catalogue.pieceIndex(spec->role, spec->variant);
        if (index < 0) {
            return false;
        }
        StaticInstance piece;
        piece.piece = static_cast<std::uint16_t>(index);
        piece.role = static_cast<std::uint8_t>(PieceRole::Item);
        const float up = spec->selfLit ? 0.3F * scaleBy : spec->lift * scaleBy;
        piece.position = Vec3{at.x, at.y + up, at.z};
        piece.yaw = yaw + spec->yawOffset;
        piece.pitch = spec->pitch;
        const float s = spec->scale * scaleBy;
        piece.scale = Vec3{s, s, s};
        piece.tint = spec->tint;
        piece.tint2 = piece.tint;
        piece.tint3 = piece.tint;
        piece.tint4 = piece.tint;
        if (spec->selfLit) {
            piece.pane = lit ? Rgba8{255, 240, 205, 255} : Rgba8{64, 60, 48, 255};
        }
        piece.mode = spec->selfLit ? kDrawPlain : kDrawShaded;
        scene.statics.push_back(piece);
        return true;
    }

    /// A body on the licensed rig of `kind`, at (px, py) on `band`.
    void body(sim::WardType kind, float px, float py, std::int32_t band, float yaw, Rgba8 tint, ActorClip clip,
              std::uint32_t frame, float scale, std::uint32_t dressKey = 0) {
        if (actorOverlapsCameraEye(view, px, py, render::bandSurface(band), kPersonTall * scale)) {
            return;
        }
        ActorInstance one;
        one.rig = actorRigOf(kind);
        one.instance.meshId = actorRigMeshId(actorRigOf(kind));
        one.instance.position = toScene(px, py, render::bandSurface(band));
        one.instance.yaw = yaw;
        one.instance.scale = scale;
        one.instance.tint = tint;
        one.clip = clip;
        one.clipFrame = frame;
        one.skinned = true;
        one.dressKey = dressKey;  // R3-BODIES' dress (actor_dress.hpp); 0 the rig's own
        scene.actors.push_back(one);
    }

    [[nodiscard]] float near(float px, float py) const noexcept {
        const float dx = px - view.x;
        const float dy = py - view.y;
        return std::sqrt(dx * dx + dy * dy);
    }

    void gabri();
    void ember();
    void props();
    void quayGrate();
    void underground();
};

/// GABRI AT THE BARS. Behind the sawn grate in the culvert up to the quay,
/// in the white over black leather (gabri.json), the lantern lit off the
/// Flame in his hand till the beat that puts it in yours -- then he turns
/// back up the culvert into the dark.
void Stage::gabri() {
    if (!session.gabriAtBars() || session.body().band() != sim::outfall::kLevel1Band) {
        return;
    }
    const std::int64_t leaving = session.gabriLeavingSteps();
    const float away = leaving < 0 ? 0.0F : clamp01(static_cast<float>(leaving) / 120.0F);
    const float gx = 47.5F;
    const float gy = 38.72F - 1.9F * away;
    const std::int32_t band = sim::outfall::kLevel1Band;
    const std::uint32_t frame = static_cast<std::uint32_t>(session.body().stepCount());
    const bool talking = session.lastMessage().rfind("GABRI:", 0) == 0;
    // HIS OWN CLOTHES, NOT THE TOWNSMAN'S RED TUNIC (r3-bodies' dress): the
    // Flame's white to the shin over black leather -- sleeves, breeches --
    // dark-haired, broad. Never the Thin Fellow's grey or Merle's apron.
    ActorDress garb;
    garb.coat = kCoatFlameWhite;
    garb.under = 6;  // brown-black leather sleeves (the nearest under dye)
    garb.hair = 2;   // dark brown
    garb.skin = 2;   // fair
    garb.legs = 2;   // near black
    garb.girth = kGirthBroad;
    garb.layers = static_cast<std::uint8_t>(DressLayer::LongCoat);
    body(sim::WardType::PriestOfTheFlame, gx, gy, band, leaving < 0 ? kPi : 0.0F, Rgba8{244, 240, 230, 255},
         leaving >= 0 ? ActorClip::Walk : (talking ? ActorClip::Talk : ActorClip::Idle), frame,
         actorInstanceScale(sim::WardType::PriestOfTheFlame), garb.key());
    // A grey wash down the culvert from the quay above him, going as he goes.
    light(toScene(gx, 38.2F, render::bandSurface(band) + 2.2F), Vec3{0.72F, 0.78F, 0.9F}, 3.6F,
          0.85F * (1.0F - away));
    // The lantern: his until the hand-over beat, held out at the gap.
    if (!session.emberInHand() && session.dungeon().emberHeld() && !session.dungeon().emberSpent()) {
        // Held out to the gap in the bars at his chest, for you to take.
        const Vec3 hand = toScene(gx + 0.08F, 39.55F, render::bandSurface(band) + 1.22F);
        item("lantern", Vec3{hand.x, hand.y - 0.42F, hand.z}, 0.4F, 1.45F, true);
        halo(Vec3{hand.x, hand.y - 0.22F, hand.z}, Rgba8{255, 226, 160, 255}, 0.7F, 0.85F, true);
        light(hand, Vec3{1.0F, 0.84F, 0.58F}, 5.5F, 1.4F, 0x9AB1U, 0.05F);
    }
}

/// THE EMBER IN HIS FACE. See the header.
void Stage::ember() {
    const sim::OutfallDungeon& dung = session.dungeon();
    if (dung.thinFellowState() != sim::DungeonBossState::Settled) {
        return;
    }
    const sim::DungeonFoe& him = dung.foes()[sim::outfall::kThinFellowFoe];
    const std::int32_t band = him.band;
    if (session.body().band() != band) {
        return;
    }
    const float floor = render::bandSurface(band);
    const float cx = static_cast<float>(him.x) + 0.5F;
    const float cy = static_cast<float>(him.y) + 0.5F;
    // The way he goes: south, through the gap in the Parlour's wall.
    constexpr float kGapX = 62.5F;
    constexpr float kGapY = 66.7F;
    const float toX = kGapX - cx;
    const float toY = kGapY - cy;
    const float run = std::max(0.5F, std::sqrt(toX * toX + toY * toY));
    const float heading = std::atan2(toX / run, -toY / run);
    // The skin, where he shed it, for good: smooth hide on the boards.
    if (near(cx, cy) < 40.0F) {
        if (scene.findMesh(kShedSkinMeshId) == nullptr) {
            scene.putMesh(buildShedSkinMesh());
        }
        Instance skin;
        skin.meshId = kShedSkinMeshId;
        skin.position = toScene(cx + 0.12F * toX / run, cy + 0.12F * toY / run, floor + 0.002F);
        // Head toward the gap: he came out of its back and went that way.
        skin.yaw = heading + 0.25F;
        skin.scale = 1.0F;
        skin.tint = Rgba8{255, 255, 255, 255};
        skin.surface = kSurfaceLit;
        scene.instances.push_back(skin);
    }
    const std::int64_t t = session.emberFlareSteps();
    if (t < 0) {
        return;
    }
    const float ft = static_cast<float>(t);
    // THE FLARE: up in three steps, then down over a second, the Parlour
    // lit white-gold off his face.
    const float flare = t < 3 ? (ft + 1.0F) / 3.0F : std::exp(-(ft - 3.0F) / 30.0F);
    const Vec3 face = toScene(cx, cy, floor + 1.58F);
    if (flare > 0.01F) {
        light(face, Vec3{1.0F, 0.9F, 0.66F}, 5.0F + 4.5F * flare, 3.4F * flare);
        // The bloom burns out fast (flare squared) so he's a dark shape
        // against a lit room by the time he moves; the light lasts longer.
        const float burst = flare * flare;
        halo(face, Rgba8{255, 248, 226, 255}, 0.4F + 0.9F * burst, burst, true);
        halo(face, Rgba8{255, 222, 160, 255}, 1.2F + 2.4F * burst, 0.5F * burst, true);
        halo(face, Rgba8{255, 200, 120, 255}, 4.5F * burst, 0.14F * burst, true);
    }
    // HIS FACE CATCHES: the first beat of it he's still standing in the skin.
    constexpr std::int64_t kShed = 9;
    if (t < kShed) {
        body(sim::WardType::Serf, cx, cy, band, heading + kPi, Rgba8{255, 236, 210, 255}, ActorClip::Hit,
             static_cast<std::uint32_t>(t), actorInstanceScale(sim::WardType::Serf));
    }
    // OUT OF IT AND AWAY: thin and dark, the Flame's mark burning on his
    // face, sliding for the gap at a run and through it.
    constexpr float kSlide = 6.5F / 60.0F;  // tiles a step
    const float gone = (ft - static_cast<float>(kShed)) * kSlide;
    if (t >= kShed - 2 && gone < run) {
        const float along = std::max(0.0F, gone) + 0.35F;
        const float k = std::min(1.0F, along / run);
        const float px = cx + toX * k;
        const float py = cy + toY * k;
        body(sim::WardType::Wastrel, px, py, band, heading, Rgba8{30, 24, 30, 255}, ActorClip::Walk,
             static_cast<std::uint32_t>(t * 2), actorInstanceScale(sim::WardType::Wastrel) * 1.03F);
        // The burn across his face, wrapping the cheek: it shows past his
        // head from behind, and lights his shoulder as he goes.
        const float sx = -toY / run;
        const float sy = toX / run;
        const Vec3 mark = toScene(px + 0.13F * sx + 0.05F * toX / run, py + 0.13F * sy + 0.05F * toY / run,
                                  floor + 1.6F);
        halo(mark, Rgba8{255, 110, 40, 255}, 0.3F, 0.95F, true);
        light(mark, Vec3{1.0F, 0.42F, 0.16F}, 2.2F, 1.0F, 0x51A7U, 0.12F);
    }
    // THE GAP, LIT: the draught's cold light through it, while he goes and
    // a while after.
    const float gapGlow = gone < run ? 1.0F : std::exp(-((gone - run) / kSlide) / 240.0F);
    if (t < 60 * 20) {
        const Vec3 gap = toScene(kGapX, kGapY + 0.1F, floor + 0.95F);
        light(gap, Vec3{0.62F, 0.72F, 0.9F}, 4.2F, 1.1F * gapGlow);
        halo(gap, Rgba8{170, 196, 230, 255}, 1.1F, 0.45F * gapGlow);
    }
    // THE SLEEVE-KNIFE, where it fell, catching the light.
    if (session.sleeveKnifeOnBoards()) {
        // Beside the skin, off its right hand, a little back from it.
        const float kx = cx + 0.55F * (-toY / run) - 0.2F * toX / run;
        const float ky = cy + 0.55F * (toX / run) - 0.2F * toY / run;
        const Vec3 at = toScene(kx, ky, floor + 0.003F);
        if (!item("sleeve_knife", at, heading + 1.1F, 1.25F, false)) {
            (void)item("knife", at, heading + 1.1F, 1.25F, false);
        }
        const float glint = 0.55F + 0.45F * std::sin(ft * 0.11F) * std::sin(ft * 0.047F);
        halo(Vec3{at.x, at.y + 0.06F, at.z}, Rgba8{255, 250, 236, 255}, 0.22F + 0.16F * glint,
             0.45F + 0.5F * glint, true);
        light(Vec3{at.x, at.y + 0.25F, at.z}, Vec3{1.0F, 0.96F, 0.88F}, 1.6F, 0.55F * glint);
    }
}

/// THE CLUES' LIGHTS. Each room's evidence lit where the stage reads it from
/// (the prompts sit on the same points, session_outfall_stage.cpp).
/// UNDER THE WARD THE HOUR DOESN'T REACH. The world pass lights every scene
/// off the surface clock, so the Outfall went black at night and showed
/// stars through any gap. Down here: no sun, no moon, no sky -- a low
/// warm-grey fill off the brick so a room reads by its shapes, the lamps
/// and the glowstone doing the real work, and the light you carry: Gabri's
/// shuttered lantern leaking warm while it's in your hand, a dim fill off
/// your own eyes once it's spent. Moody, but you can see a rat at arm's
/// length and a man at fighting range.
void Stage::underground() {
    if (!perPixel) {
        return;
    }
    SceneShading& sh = scene.shading;
    sh.sunColour = Vec3{0.0F, 0.0F, 0.0F};
    sh.sunDirection = Vec3{0.0F, 1.0F, 0.0F};
    // The shader takes the ambient at 0.18 of itself where no sky reaches
    // (litColour's `vis`), and down here no sky reaches anywhere: these are
    // the fill a room gets, divided by that 0.18.
    constexpr float kSkyless = 1.0F / 0.18F;
    sh.ambientColour = Vec3{0.20F * kSkyless, 0.175F * kSkyless, 0.15F * kSkyless};
    sh.ambientGround = Vec3{0.13F * kSkyless, 0.115F * kSkyless, 0.10F * kSkyless};
    sh.shadowStrength = 0.0F;
    sh.fogDensity = 0.03F;
    sh.fogColour = Vec3{0.018F, 0.016F, 0.014F};
    sh.skyZenith = Vec3{0.0F, 0.0F, 0.0F};
    sh.skyHorizon = Vec3{0.0F, 0.0F, 0.0F};
    sh.sunDisc = Vec3{0.0F, 0.0F, 0.0F};
    sh.moonDisc = Vec3{0.0F, 0.0F, 0.0F};
    sh.stars = 0.0F;
    sh.cloudCover = 0.0F;
    // The carried light, off the left hand, a little ahead and below the eye.
    const float yaw = view.yaw;
    const float fx = std::sin(yaw);
    const float fy = -std::cos(yaw);
    const Vec3 hand = toScene(view.x + 0.45F * fx + 0.22F * fy, view.y + 0.45F * fy - 0.22F * fx, view.z - 0.45F);
    if (session.emberInHand()) {
        light(hand, Vec3{1.0F, 0.8F, 0.54F}, 7.5F, 1.2F, 0x5A3DU, 0.05F);
    } else {
        light(hand, Vec3{0.8F, 0.74F, 0.66F}, 7.0F, 0.8F);
    }
}

/// The sawn grate in the quay (static_pieces.cpp quayOutfall): lit from the
/// drop, a cold glimmer coming up between the sawn bars, and a warm spill
/// off the quay so the irons read against the black.
void Stage::quayGrate() {
    constexpr std::int32_t kQuayBand = 19;
    const float floor = render::bandSurface(kQuayBand);
    if (near(204.0F, 57.5F) > 18.0F) {
        return;
    }
    light(toScene(204.0F, 57.5F, floor - 0.6F), Vec3{0.62F, 0.78F, 0.95F}, 3.2F, 1.1F, 0x7E21U, 0.04F);
    light(toScene(204.0F, 58.9F, floor + 0.9F), Vec3{1.0F, 0.8F, 0.55F}, 3.0F, 0.7F, 0U, 0.0F);
    halo(toScene(204.0F, 57.6F, floor + 0.08F), Rgba8{150, 190, 230, 255}, 0.55F, 0.35F);
}

void Stage::props() {
    const std::int32_t band = session.body().band();
    if (band == sim::outfall::kLevel1Band) {
        const float floor = render::bandSurface(band);
        // Under the Hold: a thin daylight through the choked breach, onto
        // the crate-beds and the rope down from it.
        if (near(69.5F, 43.5F) < 18.0F) {
            const float day = std::clamp(session.sky().daylight, 0.0F, 1.0F);
            const float shaft = 0.35F + 0.65F * day;
            const Vec3 top = toScene(69.5F, 43.3F, floor + 2.6F);
            light(Vec3{top.x, top.y - 0.6F, top.z}, Vec3{0.86F, 0.9F, 1.0F}, 5.5F, 1.3F * shaft);
            for (int i = 0; i < 6; ++i) {
                const float h = 0.25F + 0.42F * static_cast<float>(i);
                halo(toScene(69.5F + 0.04F * static_cast<float>(i), 43.3F, floor + h),
                     Rgba8{214, 224, 240, 255}, 0.75F, 0.16F * shaft);
            }
        }
        // The Holdout: the crew's lantern on its crate by the bedrolls.
        if (near(97.3F, 62.2F) < 11.0F) {
            const Vec3 lamp = toScene(97.3F, 62.2F, floor + 0.62F);
            item("lantern", Vec3{lamp.x, lamp.y, lamp.z}, 0.3F, 1.0F, true);
            halo(Vec3{lamp.x, lamp.y + 0.12F, lamp.z}, Rgba8{255, 210, 140, 255}, 0.42F, 0.85F);
            light(Vec3{lamp.x, lamp.y + 0.25F, lamp.z}, Vec3{1.0F, 0.74F, 0.44F}, 5.0F, 1.1F, 0x77E1U, 0.06F);
        }
    } else if (band == sim::outfall::kLevel2Band) {
        const float floor = render::bandSurface(band);
        // The Parlour: the lamp on his table is lit -- kept like a front
        // room -- and it's what his face is first seen by.
        if (near(62.3F, 58.35F) < 16.0F) {
            light(toScene(62.3F, 58.35F, floor + 1.15F), Vec3{1.0F, 0.78F, 0.5F}, 4.6F, 1.0F, 0x2F0DU, 0.05F);
        }
        // The Old Stone: the cracked glowstone's red, in the crack.
        if (near(100.5F, 57.5F) < 20.0F) {
            const Vec3 crack = toScene(100.72F, 57.5F, floor + 1.25F);
            light(crack, Vec3{1.0F, 0.3F, 0.18F}, 5.5F, 1.2F, 0x3C11U, 0.08F);
            halo(crack, Rgba8{255, 90, 60, 255}, 0.5F, 0.7F);
        }
    }
}

}  // namespace

MeshData buildShedSkinMesh() {
    MeshData mesh;
    mesh.id = kShedSkinMeshId;
    mesh.version = 2;
    // Head toward -Z, middle at the origin, in tiles (a tile is a metre).
    const Pillow torso{0.0F, -0.02F, 0.4F, 0.27F, 0.0F, 0.075F, 0.0F};
    const Pillow head{0.05F, -0.6F, 0.16F, 0.14F, 0.3F, 0.05F, 0.0F};
    addPillow(mesh, torso);
    addPillow(mesh, head);
    // The sleeves flung out, the legs slack: empty, not posed.
    addPillow(mesh, limb(-0.22F, -0.3F, -0.5F, 0.14F, 0.1F, 0.04F));
    addPillow(mesh, limb(0.22F, -0.3F, 0.56F, -0.02F, 0.1F, 0.04F));
    addPillow(mesh, limb(-0.11F, 0.28F, -0.22F, 0.92F, 0.12F, 0.045F));
    addPillow(mesh, limb(0.11F, 0.28F, 0.3F, 0.86F, 0.12F, 0.045F));
    // SPLIT DOWN THE BACK, where he came out: wide open at the shoulders,
    // closing toward the small of the back.
    constexpr int kGap = 9;
    float xs[kGap];
    float zs[kGap];
    float ws[kGap];
    for (int i = 0; i < kGap; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(kGap - 1);
        zs[i] = -0.44F + 0.68F * u;
        xs[i] = 0.025F * std::sin(u * 7.0F);
        ws[i] = 0.09F * (1.0F - u) + 0.014F;
    }
    addGap(mesh, torso, xs, zs, ws, kGap);
    // No face: the head-bag's mouth, slack and dark.
    addHole(mesh, head, 0.06F, -0.62F, 0.085F, 0.065F);
    return mesh;
}

void putOutfallStage(SceneDescription& scene, const render::Session& session, const StaticCatalogue& catalogue,
                     bool perPixel) {
    const sim::TileQuery& tiles = session.tiles();
    const bool docks = tiles.sizeX() == 256 && tiles.sizeY() == 192 && tiles.sizeZ() == 32;
    if (!session.inOutfallDungeon() && !docks) {
        return;
    }
    const render::Camera view = session.camera();
    Stage stage{scene, session, catalogue, perPixel, view, toScene(view.x, view.y, view.z), session.sky().veil};
    stage.flame = catalogue.piece(PieceRole::Flame);
    stage.flameIndex = stage.flame != nullptr ? catalogue.pieceIndex(PieceRole::Flame, stage.flame->variant) : -1;
    if (scene.pieces.empty()) {
        stage.flameIndex = -1;
    }
    if (!session.inOutfallDungeon()) {
        stage.quayGrate();
        return;
    }
    stage.underground();
    stage.gabri();
    stage.ember();
    stage.props();
}

}  // namespace granadad::render3d
