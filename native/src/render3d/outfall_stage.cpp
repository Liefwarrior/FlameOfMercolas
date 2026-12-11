#include "granadad/render3d/outfall_stage.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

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
/// CLIMAX (V10): the sawn bars' line across the culvert (session_outfall_stage.cpp's kBarsY).
constexpr float kBarsLineY = 39.6F;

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

/// CLIMAX (V4): THE HIDE, FLAT. The skin was five stuffed pillows -- a
/// plush doll on the boards. A shed skin has nothing in it: it lies as thin
/// as wet leather, the outline of a man and no volume, the sleeves and legs
/// flattened tubes open at the cuffs, the edges curled up a finger's width
/// where they dried, folds slumped across it, split down the back where he
/// came out, and the face an empty slack hole, scorched where the Flame
/// caught it. A grid over the outline in tiles (a tile is a metre), head
/// toward -Z, middle at the origin.

/// The distance from (px, pz) to the segment a-b.
[[nodiscard]] float segmentDistance(float px, float pz, float ax, float az, float bx, float bz) noexcept {
    const float vx = bx - ax;
    const float vz = bz - az;
    const float t = std::clamp(((px - ax) * vx + (pz - az) * vz) / (vx * vx + vz * vz), 0.0F, 1.0F);
    const float dx = px - (ax + vx * t);
    const float dz = pz - (az + vz * t);
    return std::sqrt(dx * dx + dz * dz);
}

/// A limb of the empty hide: the segment, its half-width at the root and at
/// the open end.
struct HideLimb {
    float ax, az, bx, bz;
    float rootHalf, endHalf;
};

/// The four limbs, flung as they fell: the left sleeve out and up, the
/// right across, the legs slack and splayed.
constexpr HideLimb kHideLimbs[4] = {
    {-0.18F, -0.33F, -0.58F, -0.06F, 0.11F, 0.085F},
    {0.18F, -0.33F, 0.54F, 0.08F, 0.11F, 0.085F},
    {-0.09F, 0.24F, -0.22F, 0.92F, 0.125F, 0.09F},
    {0.1F, 0.24F, 0.33F, 0.86F, 0.125F, 0.09F},
};

/// Signed distance to the hide's outline (negative inside), and which part
/// is nearest: 0 the trunk, 1 the head, 2.. the limbs; `along` the limb's 0..1.
[[nodiscard]] float hideField(float x, float z, int& part, float& along) noexcept {
    // The trunk: a slumped, flattened rounded box, wider than the man was.
    const float tx = std::fabs(x) - 0.17F;
    const float tz = std::fabs(z + 0.04F) - 0.3F;
    float best = std::sqrt(std::max(tx, 0.0F) * std::max(tx, 0.0F) + std::max(tz, 0.0F) * std::max(tz, 0.0F)) +
                 std::min(std::max(tx, tz), 0.0F) - 0.06F;
    part = 0;
    along = 0.0F;
    // The head: an empty bag, fallen a little aside, with a slack neck.
    const float hx = (x - 0.04F) / 0.13F;
    const float hz = (z + 0.6F) / 0.15F;
    const float head = (std::sqrt(hx * hx + hz * hz) - 1.0F) * 0.13F;
    const float neck = segmentDistance(x, z, 0.0F, -0.36F, 0.03F, -0.5F) - 0.06F;
    if (std::min(head, neck) < best) {
        best = std::min(head, neck);
        part = 1;
    }
    for (int i = 0; i < 4; ++i) {
        const HideLimb& l = kHideLimbs[i];
        const float vx = l.bx - l.ax;
        const float vz = l.bz - l.az;
        const float t = std::clamp(((x - l.ax) * vx + (z - l.az) * vz) / (vx * vx + vz * vz), 0.0F, 1.0F);
        const float d = segmentDistance(x, z, l.ax, l.az, l.bx, l.bz) - (l.rootHalf + (l.endHalf - l.rootHalf) * t);
        if (d < best) {
            best = d;
            part = 2 + i;
            along = t;
        }
    }
    // A ragged edge: the hide tore and dried unevenly.
    return best + 0.004F * std::sin(x * 37.0F + z * 23.0F) * std::sin(z * 29.0F - x * 19.0F);
}

/// The hide's colours: sallow on top, raw where it's split or curled, the
/// cuffs and the face a dark nothing, and the scorch the Flame left.
constexpr Rgba8 kHide{50, 39, 31, 255};
constexpr Rgba8 kHideSallow{66, 52, 38, 255};
constexpr Rgba8 kCrease{36, 27, 21, 255};
constexpr Rgba8 kRaw{84, 36, 28, 255};
constexpr Rgba8 kHole{18, 10, 8, 255};
constexpr Rgba8 kScorch{46, 26, 16, 255};

/// The hide's lie at (x, z): nearly flat, folds slumped across the trunk
/// and along the limbs, the edge curled up, an empty tube's low ridge.
[[nodiscard]] float hideHeight(float x, float z) noexcept {
    int part = 0;
    float along = 0.0F;
    const float d = hideField(x, z, part, along);
    const float inside = std::max(0.0F, -d);
    const float curl = 0.018F * std::exp(-inside / 0.018F);  // the dried lip
    const float folds = 0.011F * std::sin(x * 21.0F + z * 9.0F) * std::sin(z * 15.0F - x * 7.0F);
    // The sleeves and legs are still a tube, just: two layers of hide, a
    // low ridge down the middle.
    const float tube = part >= 2 ? 0.012F * std::min(1.0F, inside / 0.05F) : 0.0F;
    // Under the trunk a sag where the ribs were.
    const float slump = part == 0 ? 0.008F * std::min(1.0F, inside / 0.1F) : 0.0F;
    return 0.004F + curl + folds + tube + slump;
}

[[nodiscard]] Rgba8 hideColour(float x, float z) noexcept {
    int part = 0;
    float along = 0.0F;
    const float d = hideField(x, z, part, along);
    const float inside = std::max(0.0F, -d);
    // Mottled: blotched sallow and grey-brown, the creases darker.
    const float mottle = 0.5F + 0.5F * std::sin(x * 9.0F + 1.3F) * std::sin(z * 7.0F - 0.4F);
    Rgba8 c = mixRgb(kHide, kHideSallow, mottle);
    const float fold = std::clamp(0.55F - 0.8F * std::sin(x * 21.0F + z * 9.0F) * std::sin(z * 15.0F - x * 7.0F),
                                  0.0F, 1.0F);
    c = mixRgb(c, kCrease, 0.45F * fold);
    // P15+ STAGE: EMPTIED. Round 5 read it as a pale man lying down: the
    // middle of every part sags dark where nothing fills it any more, and
    // only the dried edges catch the light.
    c = mixRgb(c, kHole, 0.5F * std::clamp((inside - 0.03F) / 0.09F, 0.0F, 1.0F));
    // The curled lip shows its raw underside.
    c = mixRgb(c, kRaw, 0.6F * std::exp(-inside / 0.012F));
    // The cuffs: open, dark inside.
    if (part >= 2) {
        c = mixRgb(c, kHole, std::clamp((along - 0.8F) / 0.2F, 0.0F, 1.0F) * std::min(1.0F, inside / 0.02F));
    }
    // SPLIT DOWN THE BACK: open at the shoulders, closing at the small of it.
    if (part == 0 && z > -0.42F && z < 0.2F) {
        const float u = (z + 0.42F) / 0.62F;
        const float mid = 0.022F * std::sin(u * 7.0F);
        const float half = 0.075F * (1.0F - u) + 0.01F;
        const float off = std::fabs(x - mid);
        if (off < half + 0.02F) {
            c = mixRgb(c, kRaw, std::clamp((half + 0.02F - off) / 0.02F, 0.0F, 1.0F));
        }
        if (off < half) {
            c = mixRgb(c, kHole, std::clamp((half - off) / (0.4F * half), 0.0F, 1.0F));
        }
    }
    // THE FACE: no face. One slack hole where eyes and mouth were, its
    // edge burnt black-brown where the Flame caught him across it.
    if (part == 1) {
        const float fx = (x - 0.05F) / 0.075F;
        const float fz = (z + 0.62F) / 0.095F;
        const float r = std::sqrt(fx * fx + fz * fz);
        c = mixRgb(c, kScorch, std::clamp((1.6F - r) / 0.6F, 0.0F, 1.0F) * 0.85F);
        c = mixRgb(c, kHole, std::clamp((1.0F - r) / 0.25F, 0.0F, 1.0F));
    }
    return c;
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
    /// CLIMAX (V4): the ember's flare this frame, 0..1, and where it went
    /// off -- the room's own lamps flare with it (putOutfallStage).
    float flare = 0.0F;
    Vec3 flareAt{};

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
    // CLIMAX (V10): HE REACHES IT THROUGH THE GAP. Till the lantern's
    // yours, his right arm is out through the sawn bars at the full of the
    // peasant rig's own straight right (punch_r, held at its reach -- the
    // hand a metre before him at chest height), the lantern hung from that
    // hand on your side of the bars. Stood a hand's breadth west of the
    // gap's middle so the arm, not his shoulder, is what's in it.
    const bool holding = !session.emberInHand() && session.dungeon().emberHeld() && !session.dungeon().emberSpent();
    constexpr float kReach = 1.0F;            // punch_r's Hand_R at frame kReachFrame, forward of the feet
    constexpr float kHandSide = 0.10F;        // and to his right
    constexpr float kHandHigh = 1.12F;        // and above them
    constexpr std::uint32_t kReachFrame = 21;  // raylib's 60 fps bake of the 0.8 s clip, key 12 of 24
    // CLIMAX (round 2): the lantern given, he drops the arm and steps back
    // and aside, west into the grey off the quay -- out from behind the
    // gap's middle, where the reticle and its prompt sit on the bars.
    constexpr float kStepAside = 0.46F;
    const float gx = holding ? 47.5F + kHandSide - 0.04F : 47.5F - kStepAside;
    const float gy = (holding ? kBarsLineY - kReach + 0.34F : 38.42F) - 1.9F * away;
    const std::int32_t band = sim::outfall::kLevel1Band;
    const std::uint32_t frame = static_cast<std::uint32_t>(session.body().stepCount());
    const bool talking = session.lastMessage().rfind("GABRI:", 0) == 0;
    // HIS OWN CLOTHES, NOT THE TOWNSMAN'S RED TUNIC (r3-bodies' dress): the
    // Flame's white to the shin over black leather -- sleeves, breeches --
    // broad. CLIMAX (V5): and his own head, the flame-red hair to the
    // shoulders (gabriGarb), never the peasant's curls.
    const ActorDress garb = gabriGarb();
    const ActorClip clip =
        leaving >= 0 ? ActorClip::Walk : (holding ? ActorClip::PunchRight : (talking ? ActorClip::Talk : ActorClip::Idle));
    // P15+ STAGE: the Flame's white in a culvert, not in the noon sun --
    // round 5's gabri-bars had him burnt out to paper. A notch down, and
    // the quay's wash under him halved: the lantern he holds lights him.
    // Round 2: still the brightest thing beside the lantern glass, so the
    // robe is a culvert's white now -- smoke and damp in it -- and sits
    // under the glass it carries.
    body(sim::WardType::PriestOfTheFlame, gx, gy, band, leaving < 0 ? kPi : 0.0F, Rgba8{126, 116, 102, 255}, clip,
         holding && leaving < 0 ? kReachFrame : frame, actorInstanceScale(sim::WardType::PriestOfTheFlame),
         garb.key());
    // A grey wash down the culvert from the quay above him, going as he goes.
    light(toScene(gx, 38.2F, render::bandSurface(band) + 2.2F), Vec3{0.72F, 0.78F, 0.9F}, 3.6F,
          0.45F * (1.0F - away));
    // The lantern: his until the hand-over beat, held out through the gap.
    if (holding) {
        const float scale = actorInstanceScale(sim::WardType::PriestOfTheFlame);
        const Vec3 hand = toScene(gx - kHandSide, gy + kReach * scale, render::bandSurface(band) + kHandHigh * scale);
        // Hung by its ring from the fist: the item's origin is the ring.
        item("lantern", Vec3{hand.x, hand.y - 0.435F + 0.20F, hand.z}, 0.4F, 1.45F, true);
        halo(Vec3{hand.x, hand.y - 0.12F, hand.z}, Rgba8{255, 226, 160, 255}, 0.7F, 0.85F, true);
        // P15+ STAGE: the light hangs at the lantern, a hand from his chest,
        // and the white robe took the whole of it (round 5's gabri-bars).
        // Lit a little in front, toward you, and a notch less: it lights
        // your side of the bars and his face, not a paper cut-out of him.
        light(Vec3{hand.x, hand.y - 0.08F, hand.z + 0.45F}, Vec3{1.0F, 0.84F, 0.58F}, 5.5F, 0.72F, 0x9AB1U, 0.05F);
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
    // CLIMAX (V4): over a full second, and the WHOLE ROOM: the ambient
    // goes white-gold with it, a fill off the ceiling reaches every wall,
    // and the Parlour's own lamps flare (putOutfallStage).
    const float flare = t < 3 ? (ft + 1.0F) / 3.0F : std::exp(-(ft - 3.0F) / 26.0F);
    const Vec3 face = toScene(cx, cy, floor + 1.58F);
    this->flare = flare;
    flareAt = face;
    if (flare > 0.01F) {
        SceneShading& sh = scene.shading;
        const float boost = 1.0F + 5.5F * flare;
        sh.ambientColour = Vec3{sh.ambientColour.x * boost, sh.ambientColour.y * (1.0F + 5.0F * flare),
                                sh.ambientColour.z * (1.0F + 3.6F * flare)};
        sh.ambientGround = Vec3{sh.ambientGround.x * boost, sh.ambientGround.y * (1.0F + 5.0F * flare),
                                sh.ambientGround.z * (1.0F + 3.6F * flare)};
        sh.fogColour = Vec3{sh.fogColour.x + 0.22F * flare, sh.fogColour.y + 0.19F * flare,
                            sh.fogColour.z + 0.12F * flare};
        light(toScene(cx, cy, floor + 2.6F), Vec3{1.0F, 0.88F, 0.62F}, 14.0F, 2.4F * flare);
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
        // CLIMAX (V4): a GLINT -- a hard white point on the blade and a
        // wide soft star round it, catching every few seconds, so the eye
        // goes to it across the room.
        const float glint = 0.55F + 0.45F * std::sin(ft * 0.11F) * std::sin(ft * 0.047F);
        const float catchLight = std::pow(std::max(0.0F, std::sin(ft * 0.045F)), 12.0F);
        const Vec3 edge{at.x, at.y + 0.04F, at.z};
        halo(edge, Rgba8{255, 255, 248, 255}, 0.1F + 0.08F * glint + 0.25F * catchLight, 1.0F, true);
        halo(edge, Rgba8{255, 244, 214, 255}, 0.34F + 0.2F * glint + 0.7F * catchLight,
             0.55F + 0.4F * glint, true);
        light(Vec3{at.x, at.y + 0.25F, at.z}, Vec3{1.0F, 0.96F, 0.88F}, 1.8F, 0.6F * glint + 0.6F * catchLight);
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
    // P15+ STAGE: and a body or a prop, which carries no sky share of its
    // own, takes the same 0.18 (SceneShading::openSky) -- it took the whole
    // fill, and Gabri, the Thin Fellow and the Parlour's table went white.
    sh.openSky = 1.0F / kSkyless;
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
    mesh.version = 3;  // CLIMAX (V4): the flat hide, not the pillows
    constexpr float kStep = 0.03F;
    constexpr float kX0 = -0.72F;
    constexpr float kZ0 = -0.82F;
    constexpr int kCols = 49;  // to +0.72
    constexpr int kRows = 62;  // to +1.01
    std::vector<std::int32_t> index(static_cast<std::size_t>(kCols * kRows), -1);
    for (int r = 0; r < kRows; ++r) {
        for (int c = 0; c < kCols; ++c) {
            const float x = kX0 + kStep * static_cast<float>(c);
            const float z = kZ0 + kStep * static_cast<float>(r);
            int part = 0;
            float along = 0.0F;
            if (hideField(x, z, part, along) > 0.012F) {
                continue;
            }
            const float y = hideHeight(x, z);
            constexpr float e = 0.01F;
            const float nx = -(hideHeight(x + e, z) - hideHeight(x - e, z)) / (2.0F * e);
            const float nz = -(hideHeight(x, z + e) - hideHeight(x, z - e)) / (2.0F * e);
            const float len = std::sqrt(nx * nx + 1.0F + nz * nz);
            index[static_cast<std::size_t>(r * kCols + c)] = static_cast<std::int32_t>(mesh.vertexCount());
            vertex(mesh, x, y, z, Vec3{nx / len, 1.0F / len, nz / len}, hideColour(x, z));
        }
    }
    const auto at = [&](int r, int c) { return index[static_cast<std::size_t>(r * kCols + c)]; };
    for (int r = 0; r + 1 < kRows; ++r) {
        for (int c = 0; c + 1 < kCols; ++c) {
            const std::int32_t a = at(r, c);
            const std::int32_t b = at(r, c + 1);
            const std::int32_t d = at(r + 1, c);
            const std::int32_t e = at(r + 1, c + 1);
            // CCW seen from above (x right, z toward the eye).
            const auto tri = [&mesh](std::int32_t i, std::int32_t j, std::int32_t k) {
                if (i < 0 || j < 0 || k < 0) {
                    return;
                }
                mesh.indices.push_back(static_cast<std::uint16_t>(i));
                mesh.indices.push_back(static_cast<std::uint16_t>(j));
                mesh.indices.push_back(static_cast<std::uint16_t>(k));
            };
            if (a >= 0 && b >= 0 && d >= 0 && e >= 0) {
                tri(a, d, e);
                tri(a, e, b);
            } else {
                tri(a, d, e);
                tri(a, e, b);
                tri(a, d, b);
                tri(b, d, e);
            }
        }
    }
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
    const std::size_t lampsFrom = scene.lights.size();
    stage.props();
    // CLIMAX (V4): the Parlour's lamps flare with the ember.
    if (stage.flare > 0.01F) {
        for (std::size_t i = lampsFrom; i < scene.lights.size(); ++i) {
            ScenePointLight& lamp = scene.lights[i];
            const float dx = lamp.position.x - stage.flareAt.x;
            const float dz = lamp.position.z - stage.flareAt.z;
            if (dx * dx + dz * dz < 12.0F * 12.0F) {
                lamp.peak *= 1.0F + 2.2F * stage.flare;
                lamp.radius *= 1.0F + 0.6F * stage.flare;
                lamp.colour = Vec3{std::min(1.0F, lamp.colour.x + 0.2F * stage.flare),
                                   std::min(1.0F, lamp.colour.y + 0.2F * stage.flare),
                                   std::min(1.0F, lamp.colour.z + 0.14F * stage.flare)};
            }
        }
    }
}

}  // namespace granadad::render3d
