#include "granadad/render3d/viewmodel.hpp"

#include <algorithm>
#include <cmath>

#include "granadad/render/lamps.hpp"
#include "granadad/render/lighting.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/render3d/gear_look.hpp"
#include "granadad/render3d/gear_meshes.hpp"
#include "granadad/render3d/shapes.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/tavern.hpp"

namespace granadad::render3d {

static_assert(kViewmodelHardHoldSteps == sim::kHardSwingHoldSteps,
              "the pose functions' default hold is the one-handed grip's");
static_assert(kViewmodelKindCount * 8U <= 256U, "every kind's parts sit under the shields");
static_assert(kViewmodelShieldGrip.z == kGearShieldGrip.z && kViewmodelShieldGrip.y == kGearShieldGrip.y,
              "the hand closes where the shared shield's grip is");

namespace {

constexpr float kPi = 3.14159265358979323846F;

// The placeholder's palette: the player's own skin and coat as the sprite
// sheet reads a serf, plus wood and steel for what the hand holds. Nothing
// here is art; it is what stands in for it until the export runs.
constexpr Rgba8 kSkin{214, 170, 130, 255};
constexpr Rgba8 kSleeve{104, 84, 60, 255};
constexpr Rgba8 kCastGlow{255, 232, 180, 255};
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


/// A rounded segment of a finger or a thumb, `from` to `to`, a hair longer
/// at both ends so the joints close: radius `a` at its root, `b` at its end.
void phalanx(MeshData& mesh, const Vec3& from, const Vec3& to, float a, float b, const Rgba8& colour) {
    const Vec3 d{to.x - from.x, to.y - from.y, to.z - from.z};
    const float length = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    const float over = length > 1e-5F ? 0.0035F / length : 0.0F;
    const Vec3 s0{from.x - d.x * over, from.y - d.y * over, from.z - d.z * over};
    const Vec3 s1{to.x + d.x * over, to.y + d.y * over, to.z + d.z * over};
    const float run = length * (1.0F + 2.0F * over);
    along(mesh, s0, s1,
          {ring(0.0F, a * 0.80F, a * 0.80F, shade(colour, 0.92F)), ring(0.0045F, a, a, colour),
           ring(run - 0.0045F, b, b, colour), ring(run, b * 0.78F, b * 0.78F, shade(colour, 0.94F))},
          6);
}

/// THE HAND, CLOSED ROUND A GRIP of radius `r` along Z through the origin (a
/// bare fist is the same hand round a grip of nothing). The back of the
/// hand, a flat-domed plate, lies along the grip's outer side from the
/// wrist (down -Y) to the KNUCKLE ROW at the top; each finger is three
/// rounded joints that go over the top of the grip from its knuckle, down
/// the far side and tuck under -- the fist WRAPS what it holds -- the little
/// finger shorter; the heel of the palm fills under the grip, and the thumb
/// comes round under it from the forefinger's end and lies across the first
/// two fingers. The wrist runs on down into the cuff. Neutral grey: the tint
/// is the skin, the leather glove or the iron gauntlet, the same form.
void pushHand(MeshData& mesh, float side, float r) {
    const float out = -side;
    const auto at = [out](float u, float y, float z) { return Vec3{out * u, y, z}; };
    const Rgba8 base = kDressBase;
    // The back of the hand, wrist to knuckles: wider and a touch thicker
    // at the knuckle row.
    const float plate = r + 0.016F;
    const float knuckleY = r + 0.006F;
    along(mesh, at(plate, -0.080F, 0.0F), at(plate, knuckleY, 0.0F),
          {ring(0.0F, 0.013F, 0.030F, shade(base, 0.93F)), ring(0.032F, 0.015F, 0.039F, base),
           ring(knuckleY + 0.080F - 0.004F, 0.016F, 0.043F, base),
           ring(knuckleY + 0.080F, 0.012F, 0.040F, shade(base, 1.02F))},
          8);
    // The heel of the palm, under the grip.
    along(mesh, at(r * 0.25F, -0.082F, 0.0F), at(r * 0.25F, -r - 0.003F, 0.0F),
          {ring(0.0F, r * 0.8F + 0.013F, 0.030F, shade(base, 0.90F)), ring(0.040F, r + 0.013F, 0.034F, base),
           ring(0.082F - r - 0.003F, r + 0.010F, 0.032F, shade(base, 0.94F))},
          8);
    // The fingers: knuckle, over the top, down the far side, tucked under.
    const float zs[4] = {-0.0315F, -0.0105F, 0.0105F, 0.0310F};
    const float thick[4] = {0.0094F, 0.0094F, 0.0090F, 0.0080F};
    const float bend = r + 0.0092F;
    for (int i = 0; i < 4; ++i) {
        const float z = zs[i];
        const float f = thick[i];
        const Vec3 knuckle = at(r + 0.020F, knuckleY - 0.002F, z);
        // Round the grip from the outer side (+u) over +Y, by the cosine
        // and sine of each joint's angle -- literals, no libm in a hashed
        // vertex: 108, 186 and 248 degrees, the little finger's shorter
        // joints 177 and 231.
        const bool small = i == 3;
        const Vec3 j1 = at(bend * -0.3090170F, bend * 0.9510565F, z);
        const Vec3 j2 = small ? at(bend * -0.9982810F, bend * 0.0586095F, z)
                              : at(bend * -0.9945219F, bend * -0.1045285F, z);
        const float curl = bend * 0.92F;
        const Vec3 tip = small ? at(curl * -0.6266038F, curl * -0.7793380F, z)
                               : at(curl * -0.3746066F, curl * -0.9271839F, z);
        phalanx(mesh, knuckle, j1, f * 1.10F, f, i == 0 ? shade(base, 1.04F) : base);
        phalanx(mesh, j1, j2, f, f * 0.95F, shade(base, 0.95F));
        phalanx(mesh, j2, tip, f * 0.95F, f * 0.86F, shade(base, 0.90F));
    }
    // The thumb, round under the grip from the forefinger's end and up
    // across the first two fingers.
    const Vec3 t0 = at(r + 0.006F, -0.046F, -0.030F);
    const Vec3 t1 = at(-r * 0.4F, -r - 0.016F, -0.044F);
    const Vec3 t2 = at(-bend - 0.012F, -0.010F, -0.034F);
    const Vec3 t3 = at(-bend - 0.014F, 0.004F, -0.010F);
    phalanx(mesh, t0, t1, 0.0125F, 0.0115F, shade(base, 0.94F));
    phalanx(mesh, t1, t2, 0.0112F, 0.0102F, shade(base, 0.97F));
    phalanx(mesh, t2, t3, 0.0100F, 0.0088F, base);
    // The wrist, on down into the cuff.
    const Vec3 w0 = at(r + 0.012F, -0.060F, 0.0F);
    const Vec3 w1 = at(r + 0.012F, -0.112F, 0.0F);
    along(mesh, w0, w1,
          {ring(0.0F, 0.024F, 0.029F, shade(base, 0.92F)), ring(0.052F, 0.026F, 0.031F, shade(base, 0.90F))}, 6);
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
    along(mesh, Vec3{0.0F, 0.0F, -0.034F}, Vec3{0.0F, 0.0F, 0.074F},
          {ring(0.0F, 0.031F, 0.030F, shade(kDressBase, 0.86F)), ring(0.020F, 0.046F, 0.043F, kDressBase),
           ring(0.090F, 0.053F, 0.050F, shade(kDressBase, 0.94F)), ring(0.090F, 0.057F, 0.054F, shade(kDressBase, 0.78F)),
           ring(0.108F, 0.057F, 0.054F, shade(kDressBase, 0.72F)), ring(0.108F, 0.049F, 0.046F, shade(kDressBase, 0.5F))},
          8, true, false);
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
/// lower corners of the view, knuckles up, turned a little in. R3: a hand's
/// breadth higher than they were, so the guard shows the forearm and its
/// sleeve -- the guise you wear is on your own arms -- and not only the
/// knuckles over the bottom band.
[[nodiscard]] HandPose idlePose(float side) noexcept {
    HandPose pose;
    pose.position = Vec3{side * 0.36F, side < 0.0F ? -0.245F : -0.225F, -0.66F};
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
constexpr ViewmodelRigPlacement kFistsGuard = placementOf(Vec3{0.10F, -1.50F, 0.10F}, 8.0F, 35.0F);
constexpr ViewmodelRigPlacement kFistsBlock = placementOf(Vec3{0.0F, -1.28F, -0.36F}, 0.0F, 10.0F);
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
    // A WRIST BENDS SO FAR: most of the forearm's lean along the grip is
    // taken out, so the forearm leaves the hand from under it, not off at an
    // angle that sets the hand floating off its cuff.
    const Vec3 toward = unit(sub(elbow, wrist), Vec3{0.0F, -0.6F, 0.8F});
    const Vec3 run = unit(sub(toward, times(hand.z, 0.7F * dot(toward, hand.z))), toward);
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

/// The shared model a hand kind holds (gear_meshes.hpp).
[[nodiscard]] GearWeapon gearWeaponOf(ViewmodelKind kind) noexcept {
    switch (kind) {
        case ViewmodelKind::Club: return GearWeapon::Club;
        case ViewmodelKind::Dagger: return GearWeapon::Dagger;
        case ViewmodelKind::Sword: return GearWeapon::Sword;
        case ViewmodelKind::Cutlass: return GearWeapon::Cutlass;
        case ViewmodelKind::Hatchet: return GearWeapon::Hatchet;
        case ViewmodelKind::Mace: return GearWeapon::Mace;
        case ViewmodelKind::Maul: return GearWeapon::Maul;
        case ViewmodelKind::BoardingAxe: return GearWeapon::BoardingAxe;
        case ViewmodelKind::Fists: return GearWeapon::None;
    }
    return GearWeapon::None;
}

/// How far the held thing's business end sits from the middle of the grip,
/// down its -Z: nine tenths of the way to its far end (the point, the middle
/// of a head).
[[nodiscard]] float reachOf(ViewmodelKind kind) noexcept { return gearWeaponReach(gearWeaponOf(kind)); }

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
// PHASE 15 (F3): the ember held low at the left, hanging clear of the frame's
// bottom; raised (a block, a cast) it comes up to the middle -- shown to him.
// The elbow is out to the left so the forearm comes in from the side and
// the lantern hangs clear of it, not behind it.
// R3: LOW IN THE LEFT HAND. The fist on the bail sits in the left third,
// under the eye line, and the cage hangs below it into the lower-left
// quarter -- never across the middle third, where the room is. Held out at
// arm's length, so the cage reads small and whole above the bottom edge;
// the forearm runs back level to the left edge, over the bail, so the
// sleeve never hangs across the cage. Raised it comes in and up, still
// left of the middle third.
// CLIMAX (V10): LOWER AND IN. Held out at arm's length the forearm ran
// level from the left edge a third of the way over the picture
// (gabri-hand.png). Now the fist on the bail sits low, in from the edge,
// the forearm coming UP into it from the bottom-left corner, so the arm is
// a corner and the lantern hangs whole in the lower left quarter.
constexpr ShieldAim kLanternCarry{Vec3{-0.29F, -0.035F, -0.76F}, Vec3{0.40F, 0.0F, 0.92F}, Vec3{-0.40F, -0.34F, -0.42F}};
constexpr ShieldAim kLanternRaise{Vec3{-0.23F, 0.03F, -0.68F}, Vec3{0.30F, 0.0F, 0.95F}, Vec3{-0.36F, -0.30F, -0.38F}};
/// R3: with the ember in the left hand and the hands down, the bare right
/// fist doesn't drop out of the frame -- it stays by the guard, a shade
/// lower and in, ready by the hip in the lower-right quarter, so the frame
/// holds both hands: the light in one, the fist in the other.
constexpr Vec3 kLanternRightLift{-0.015F, -0.012F, 0.0F};
constexpr float kLanternRightTurn = 0.3F;

[[nodiscard]] Frame shieldFrame(const ShieldAim& aim) noexcept {
    // The inner face is the shield's +Z; its +Y stays as near up as it can.
    return frameFacing(aim.at, times(aim.inner, -1.0F), Vec3{0.0F, 1.0F, 0.0F});
}

/// The left hand on a shield's grip: the fist closed over the bar from
/// above, knuckles up the shield, the back of the hand to the eye, the
/// thumb towards the body -- the grip bar showing either side of it.
[[nodiscard]] Frame shieldHandFrame(const Frame& shield) noexcept {
    Frame f;
    f.at = pointIn(shield, kGearShieldGrip);
    f.y = shield.y;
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
    Builder builder;
    builder.mesh = &mesh;
    if (shield == ViewmodelShield::Lantern) {
        // PHASE 15 (F3): GABRI'S EMBER. Authored about the grip, hanging
        // down -Y: the bail the fist closes on, the cap, an iron cage of four
        // posts round amber panes lit from inside, the base. The iron is near
        // black so the part's warm tint (viewmodelInstance) leaves it iron
        // and only the panes glow.
        const Rgba8 iron{46, 44, 42, 255};
        const Rgba8 pane{214, 122, 44, 255};
        const Rgba8 core{255, 226, 150, 255};
        const float z = kViewmodelShieldGrip.z;
        // The cage hangs a bail's length under the fist, so the fist closes
        // on iron and the panes show below it.
        constexpr float kDrop = 0.075F;
        shapes::block(builder, Vec3{0.0F, -kDrop * 0.5F, z}, Vec3{0.004F, kDrop * 0.5F + 0.02F, 0.004F}, iron);
        const auto box = [&builder](float x, float y, float zc, float hx, float hy, float hz, const Rgba8& c) {
            constexpr float k = 0.72F;  // a hand lantern, not a street lamp
            shapes::block(builder, Vec3{x * k, y * k - kDrop, zc}, Vec3{hx * k, hy * k, hz * k}, c);
        };
        box(0.0F, -0.012F, z, 0.020F, 0.004F, 0.004F, iron);   // the bail's bar
        box(0.0F, -0.032F, z, 0.034F, 0.010F, 0.034F, iron);   // cap
        box(0.0F, -0.046F, z, 0.044F, 0.005F, 0.044F, iron);   // brim
        box(0.0F, -0.118F, z, 0.036F, 0.066F, 0.036F, pane);   // panes
        box(0.0F, -0.108F, z, 0.016F, 0.026F, 0.037F, core);   // flame, front
        box(0.0F, -0.108F, z, 0.037F, 0.026F, 0.016F, core);   // and side
        for (const float sx : {-0.040F, 0.040F}) {
            for (const float sz : {-0.040F, 0.040F}) {
                box(sx, -0.118F, z + sz * 0.72F, 0.006F, 0.070F, 0.006F, iron);
            }
        }
        for (const float y : {-0.084F, -0.152F}) {
            box(0.0F, y, z, 0.041F, 0.004F, 0.041F, iron);  // the cage's bands
        }
        box(0.0F, -0.190F, z, 0.046F, 0.008F, 0.046F, iron);   // base
        return mesh;
    }
    pushGearShield(builder, shield == ViewmodelShield::Buckler ? GearShield::Buckler
                             : shield == ViewmodelShield::RoundShield ? GearShield::RoundShield
                                                                     : GearShield::None);
    return mesh;
}

std::string_view viewmodelRigFile(ViewmodelKind kind) noexcept {
    // ROUND 3, ONE ARM STYLE. The licensed clips are a one-handed body's:
    // a maul hung on Hand_R left the other fist floating mid-frame, a shield
    // made a third hand, and the guard frame put a one-hander's hand below
    // the frame with its blade growing out of the corner. Anything in the
    // hand is the placeholder arms, closed round what they hold, in every
    // build; the licensed arms throw the bare punches.
    // R3: AND THE BARE FISTS TOO. The licensed arms framed from a
    // third-person clip drew a flat glove the size of the frame's upper
    // right in their guard, wind-up and block frames (and under Gabri's
    // lantern in every dungeon frame). Every hand state is the placeholder
    // arms now -- one style, posed by the tables, the guise on the sleeve.
    (void)kind;
    return std::string_view{};
}

bool viewmodelBoneClippedNearEye(std::string_view boneName) noexcept {
    return boneName.starts_with("Clavicle_") || boneName.starts_with("Shoulder_") ||
           boneName.starts_with("Elbow_Attachment_");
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
        case ViewmodelPartId::Weapon: {
            // THE ONE MODEL (gear_meshes.hpp), turned from its own frame --
            // the business end up +Y, the edge forward -Z -- into the
            // hand's: the business end down -Z, the edge to the knuckles
            // (+Y), metre for metre.
            Builder builder;
            builder.mesh = &mesh;
            builder.xf.r.m[0] = -1.0F;
            builder.xf.r.m[1] = 0.0F;
            builder.xf.r.m[2] = 0.0F;
            builder.xf.r.m[3] = 0.0F;
            builder.xf.r.m[4] = 0.0F;
            builder.xf.r.m[5] = -1.0F;
            builder.xf.r.m[6] = 0.0F;
            builder.xf.r.m[7] = -1.0F;
            builder.xf.r.m[8] = 0.0F;
            pushGearWeapon(builder, gearWeaponOf(kind));
            break;
        }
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
    // PHASE 15 G1: with Gabri's lantern in the left fist the licensed arms
    // stay up -- you carry a light before you in the dark, and the lantern
    // hangs from that fist (the adapter's drawLanternFromHand). Lowered,
    // the light would go under the frame with the hand.
    {
        ViewmodelPose carried = pose;
        if (shield == ViewmodelShield::Lantern) {
            carried.handsUp = true;
            carried.stanceSteps = ViewmodelMachine::kStanceSteps;
        }
        const float rigDown = loweredAmount(carried);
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
            at.offset.y -= (kind == ViewmodelKind::Fists ? kLoweredDrop : kLoweredDropArmed) * rigDown;
            const float t = static_cast<float>(pose.stateSteps);
            at.offset.y += (1.0F - rigDown) * 0.006F * std::sin(t * (2.0F * kPi / 96.0F));
            at.offset.x += (1.0F - rigDown) * 0.003F * std::sin(t * (2.0F * kPi / 192.0F));
        }
        if (shield == ViewmodelShield::Lantern) {
            // G1: and a hand's height higher, so the light hangs in the
            // lower left of the frame and not under it.
            constexpr float kLanternLift = 0.20F;
            at.offset.y += kLanternLift;
        }
        out.rigOffset = at.offset;
        out.rigYaw = at.yaw;
        out.rigPitch = at.pitch;
        out.rigScale = 1.0F;
        const ViewmodelRigClip clip = viewmodelRigClip(kind, carried, hardHoldSteps);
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
                    // R3: the right fist rides by the hip beside the ember.
                    if (shield == ViewmodelShield::Lantern && side > 0.0F) {
                        const HandPose lowered = loweredPose(side);
                        fist.position = add(idle.position, times(kLanternRightLift, down));
                        fist.rotation = lerp(idle.rotation, lowered.rotation, down * kLanternRightTurn);
                    } else if (down > 0.0F) {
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
        const bool lantern = shield == ViewmodelShield::Lantern;
        const ShieldAim& carry = lantern ? kLanternCarry : round ? kRoundCarry : kBucklerCarry;
        const ShieldAim& raised = lantern ? kLanternRaise : round ? kRoundBlock : kBucklerBlock;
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
                if (lantern) {
                    at = lerp(carry, raised, 1.0F - std::fabs(2.0F * phase - 1.0F));
                }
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
            // hand's, not the shield's). The ember lights itself.
            // R3: a spent ember's lantern is shuttered -- a shade under the
            // hand that holds it.
            const Rgba8 shut{static_cast<std::uint8_t>(tint.r * 3 / 5), static_cast<std::uint8_t>(tint.g * 3 / 5),
                             static_cast<std::uint8_t>(tint.b * 3 / 5), tint.a};
            put(viewmodelShieldMeshId(shield), shieldAt,
                shield != ViewmodelShield::Lantern ? tint
                : dress.lanternDark                ? shut
                                                   : Rgba8{255, 240, 220, 255});
        }
    }
    if (armed) {
        put(viewmodelMeshId(kind, ViewmodelPartId::Weapon), hand[1], tint);
    }
}

ViewmodelInstance viewmodelInstance(const render::Session& session, int forceKind, const Rgba8* lightAt) {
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
    ViewmodelDress dress = viewmodelDressOf(worn.body, worn.hands);
    // PHASE 15 (F3): A FACE WORN THROUGH THE RING IS WORN ON THE ARMS TOO.
    // The street reads the uniform; so does the player, every time the
    // hands come up: the Watch's blue, a priest's white, tarred dock canvas,
    // a shopkeeper's ledger green (the HUD's AS row wears the same).
    const sim::Guise guise = room.presentedGuise();
    switch (guise) {
        case sim::Guise::Watchman: dress.sleeve = Rgba8{40, 60, 130, 255}; break;
        case sim::Guise::Priest: dress.sleeve = Rgba8{228, 224, 212, 255}; break;
        case sim::Guise::Dockhand: dress.sleeve = Rgba8{96, 74, 52, 255}; break;
        case sim::Guise::Shopkeeper: dress.sleeve = Rgba8{70, 104, 64, 255}; break;
        case sim::Guise::Skyrunner: dress.sleeve = Rgba8{58, 52, 70, 255}; break;
        case sim::Guise::None: break;
    }
    // PHASE 15 (F3): under the ward with Gabri's ember unspent, the left hand
    // carries it, whatever else the off hand had.
    // R3-STAGE: and only once Gabri's put it there (Session::emberInHand).
    const bool ember = session.emberInHand();
    // R3-BODIES: and once it is spent the lantern stays in that hand,
    // shuttered and dark, unless the off hand has something else to hold --
    // the hands never just go (with nothing carried, the lowered fists sit
    // under the frame).
    ViewmodelShield shield = ember ? ViewmodelShield::Lantern : viewmodelShieldForItem(other);
    if (!ember && shield == ViewmodelShield::None && session.inOutfallDungeon() &&
        session.dungeon().emberSpent()) {
        shield = ViewmodelShield::Lantern;
        dress.lanternDark = true;
    }
    poseViewmodel(out, kind, session.viewmodel(), lightAt != nullptr ? *lightAt : standingTint(sky, baked, live), shield,
                  room.playerHardHoldSteps(), dress);
    out.guise = static_cast<std::uint8_t>(guise);
    out.visible = true;
    return out;
}

}  // namespace granadad::render3d
