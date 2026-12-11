// THE VIEWMODEL + HUD LANE, ASSERTED.
//
// Three claims, each a case the docker gate names:
//
//   1. THE HANDS FOLLOW THE FIGHT. Session::viewmodel() -- the machine
//      stepped beside the sim -- reads Idle at rest, Charging with the real
//      charge count while the Attack key is held, ChargedHard at the hold
//      threshold, the swing at the tier the ROOM resolved (hard off a held
//      release, light off a tap) for exactly kSwingSteps, the guard while
//      the room says the guard is up, the cast when the room let the hand
//      try (and NOT on a refusal), and the flinch on an unguarded blow.
//   2. THE HUD COMPOSITES BYTE FOR BYTE. The terminal register drawn into
//      its Framebuffer, uploaded and drawn over a real 3D frame of the
//      Docks on llvmpipe: every pixel the overlay covers opaquely is the
//      overlay's own bytes, every clear pixel is the world's own bytes, and
//      a wash in between is the lerp within rlsw's truncation. The eighteen
//      pixel-exact HUD/page files never see the 3D pass at all -- they keep
//      drawing into the Framebuffer -- so this is the one place the
//      COMPOSITE is held to the same standard.
//   3. THE FISTS DRAW OVER THE WORLD. Headless on llvmpipe: the raised
//      placeholder fists put pixels in the lower corners of the Docks frame,
//      and in front of a wall thirty hundredths of a tile from the eye --
//      the depth squeeze the adapter does in the projection, proved on the
//      pixels rather than trusted.
//
// Plus the description side (kinds off the held weapon, mesh ids in their
// range, the hash moving with the hands) and the washes riding the overlay.
// Placeholder arms throughout: no licensed glb exists in this container.

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <utility>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/viewmodel_machine.hpp"
#include "granadad/render3d/actor_instances.hpp"
#include "granadad/render3d/backend.hpp"
#include "granadad/render3d/scene.hpp"
#include "granadad/render3d/viewmodel.hpp"
#include "granadad/render3d/world_scene.hpp"
#include "granadad/sim/brawl.hpp"
#include "granadad/sim/player.hpp"
#include "granadad/sim/spellforge.hpp"
#include "granadad/sim/tavern.hpp"

using namespace granadad::render3d;
namespace render = granadad::render;
namespace sim = granadad::sim;

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 180;

render::SessionConfig sessionConfig(int hour) {
    render::SessionConfig config;
    config.width = kWidth;
    config.height = kHeight;
    config.timeOfDay = hour * 3600;
    config.timeOfDayGiven = true;
    return config;
}

BackendConfig headlessConfig() {
    BackendConfig config;
    config.width = kWidth;
    config.height = kHeight;
    config.windowScale = 1;
    config.headless = true;
    config.vsync = false;
    return config;
}

render::Framebuffer drawOnce(Backend& video, const SceneDescription& scene,
                             const render::Framebuffer* overlay, SceneStats* stats) {
    video.beginFrame(scene.clearColour);
    const SceneStats drawn = video.drawScene(scene);
    if (stats != nullptr) {
        *stats = drawn;
    }
    if (overlay != nullptr) {
        video.drawOverlay(*overlay);
    }
    render::Framebuffer shot(1, 1);
    video.endFrame(&shot);
    return shot;
}

std::uint32_t pixelAt(const render::Framebuffer& frame, int x, int y) {
    return frame.pixels()[frame.index(x, y)];
}

int channel(std::uint32_t pixel, int shift) { return static_cast<int>((pixel >> shift) & 0xFFU); }

int channelDistance(std::uint32_t a, std::uint32_t b) {
    int worst = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const int d = std::abs(channel(a, shift) - channel(b, shift));
        worst = d > worst ? d : worst;
    }
    return worst;
}

/// The whole 3D stack for a session, as the client composes it: the Docks
/// by chunk, the sky, the people, the hands, the camera off the body.
struct Stack {
    std::unique_ptr<WorldScene> docks;
    SceneDescription scene;

    explicit Stack(const render::Session& session) {
        docks = std::make_unique<WorldScene>(session.tiles(), session.atlas(),
                                             &session.glow());
        refresh(session);
    }

    void refresh(const render::Session& session) {
        WorldSceneParams params;
        params.timeOfDaySeconds = session.timeOfDay();
        params.dynamicLamps = session.tavernLights();
        docks->refresh(scene, session.camera(), static_cast<float>(kWidth) / static_cast<float>(kHeight),
                       params);
        putActorRigs(scene);
        scene.actors = actorInstances(session, session.camera());
        putActorFigures(scene, scene.actors);
        putViewmodelMeshes(scene);
        scene.viewmodel = viewmodelInstance(session);
    }
};

/// The overlay the client draws: the terminal register on a transparent
/// ground.
render::Framebuffer overlayOf(const render::Session& session) {
    render::Framebuffer overlay(kWidth, kHeight);
    session.drawFrame(overlay);
    return overlay;
}

/// Classifies every pixel of a composite against the overlay and the bare
/// world: opaque overlay pixels must be the overlay's bytes EXACTLY, clear
/// pixels the world's EXACTLY, and partial ones the straight-alpha lerp
/// within rlsw's byte truncation. Returns the worst miss in each class.
struct CompositeReport {
    std::size_t opaque = 0;
    std::size_t clear = 0;
    std::size_t partial = 0;
    int worstOpaque = 0;
    int worstClear = 0;
    int worstPartial = 0;
};

CompositeReport classify(const render::Framebuffer& composite, const render::Framebuffer& world,
                         const render::Framebuffer& overlay) {
    CompositeReport report;
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const std::uint32_t ov = pixelAt(overlay, x, y);
            const std::uint32_t got = pixelAt(composite, x, y) & 0x00FFFFFFU;
            const std::uint32_t under = pixelAt(world, x, y) & 0x00FFFFFFU;
            const int alpha = channel(ov, 24);
            if (alpha == 255) {
                ++report.opaque;
                report.worstOpaque =
                    std::max(report.worstOpaque, channelDistance(got, ov & 0x00FFFFFFU));
            } else if (alpha == 0) {
                ++report.clear;
                report.worstClear = std::max(report.worstClear, channelDistance(got, under));
            } else {
                ++report.partial;
                int worst = 0;
                for (int shift = 0; shift < 24; shift += 8) {
                    const int expected =
                        (channel(ov, shift) * alpha + channel(under, shift) * (255 - alpha)) / 255;
                    worst = std::max(worst, std::abs(channel(got, shift) - expected));
                }
                report.worstPartial = std::max(report.worstPartial, worst);
            }
        }
    }
    return report;
}

const ViewmodelPart* partOf(const ViewmodelInstance& hands, ViewmodelPartId part) {
    for (const ViewmodelPart& p : hands.parts) {
        if (p.meshId == viewmodelMeshId(static_cast<ViewmodelKind>(hands.kind), part)) {
            return &p;
        }
    }
    return nullptr;
}

/// A part's local point in view space: its roll (Z), pitch (X), yaw (Y),
/// then its place -- scene.hpp's order, the adapter's partTransform.
Vec3 placed(const ViewmodelPart& part, const Vec3& v) {
    const float cz = std::cos(part.rotation.z);
    const float sz = std::sin(part.rotation.z);
    const Vec3 a{v.x * cz - v.y * sz, v.x * sz + v.y * cz, v.z};
    const float cx = std::cos(part.rotation.x);
    const float sx = std::sin(part.rotation.x);
    const Vec3 b{a.x, a.y * cx - a.z * sx, a.y * sx + a.z * cx};
    const float cy = std::cos(part.rotation.y);
    const float sy = std::sin(part.rotation.y);
    return Vec3{part.position.x + b.x * cy + b.z * sy, part.position.y + b.y,
                part.position.z - b.x * sy + b.z * cy};
}

/// A local direction turned by a part (no place).
Vec3 turnedBy(const ViewmodelPart& part, const Vec3& v) {
    ViewmodelPart still = part;
    still.position = Vec3{};
    return placed(still, v);
}

/// Where a view-space point lands on the hands' 55-degree, 16:9 picture:
/// -1..1 across and up, the frame's edges at +-1.
struct Ndc {
    float x = 0.0F;
    float y = 0.0F;
};
Ndc projected(const Vec3& p) {
    const float tanHalf = std::tan(kViewmodelFovyDegrees * 0.5F * 3.14159265358979323846F / 180.0F);
    const float depth = std::max(1e-4F, -p.z);
    return Ndc{p.x / (depth * tanHalf * 16.0F / 9.0F), p.y / (depth * tanHalf)};
}

/// The far end of a part's mesh down its -Z (a blade's point, a head's far
/// face).
float farEndOf(const MeshData& mesh) {
    float farZ = 0.0F;
    for (std::size_t v = 2; v < mesh.positions.size(); v += 3) {
        farZ = std::min(farZ, mesh.positions[v]);
    }
    return farZ;
}

/// True when some triangle of the hands, wholly in front of the near plane,
/// covers the picture point `at` (-1..1 across and up).
bool covers(const ViewmodelInstance& hands, const SceneDescription& meshes, const Ndc& at) {
    for (const ViewmodelPart& part : hands.parts) {
        const MeshData* mesh = meshes.findMesh(part.meshId);
        if (mesh == nullptr) {
            continue;
        }
        for (std::size_t t = 0; t + 2 < mesh->indices.size(); t += 3) {
            Ndc c[3];
            bool front = true;
            for (std::size_t k = 0; k < 3; ++k) {
                const std::size_t v = mesh->indices[t + k];
                const Vec3 p = placed(part, Vec3{mesh->positions[v * 3], mesh->positions[v * 3 + 1],
                                                 mesh->positions[v * 3 + 2]});
                front = front && p.z < -0.05F;
                c[k] = projected(p);
            }
            if (!front) {
                continue;
            }
            const auto side = [&at](const Ndc& a, const Ndc& b) {
                return (b.x - a.x) * (at.y - a.y) - (b.y - a.y) * (at.x - a.x);
            };
            const float d0 = side(c[0], c[1]);
            const float d1 = side(c[1], c[2]);
            const float d2 = side(c[2], c[0]);
            const bool anyNeg = d0 < 0.0F || d1 < 0.0F || d2 < 0.0F;
            const bool anyPos = d0 > 0.0F || d1 > 0.0F || d2 > 0.0F;
            if (!(anyNeg && anyPos)) {
                return true;
            }
        }
    }
    return false;
}

const ViewmodelPart* shieldOf(const ViewmodelInstance& hands) {
    for (const ViewmodelPart& part : hands.parts) {
        if (isViewmodelShieldMeshId(part.meshId)) {
            return &part;
        }
    }
    return nullptr;
}

/// A big grey wall quad `distance` tiles north of the origin, facing the
/// eye, in the starter/debug id range.
MeshData wallMesh(float distance) {
    MeshData wall;
    wall.id = 950;
    wall.version = 1;
    const float z = -distance;
    const Vec3 corners[4] = {{-3.0F, -3.0F, z}, {3.0F, -3.0F, z}, {3.0F, 3.0F, z}, {-3.0F, 3.0F, z}};
    for (const Vec3& c : corners) {
        wall.positions.push_back(c.x);
        wall.positions.push_back(c.y);
        wall.positions.push_back(c.z);
        wall.texcoords.push_back(0.0F);
        wall.texcoords.push_back(0.0F);
        wall.colours.push_back(120);
        wall.colours.push_back(120);
        wall.colours.push_back(124);
        wall.colours.push_back(255);
    }
    // CCW seen from the eye at the origin looking down -Z.
    wall.indices = {0, 1, 2, 0, 2, 3};
    return wall;
}

}  // namespace

TEST_CASE("the viewmodel clip follows the combat state machine") {
    render::Session session(sessionConfig(8));
    const sim::MoveInput still{};
    const sim::Tavern& room = session.tavern();

    // At rest: idle, and the counter runs.
    session.stepMany(still, 3);
    CHECK(session.viewmodel().state == ViewmodelState::Idle);
    CHECK(session.viewmodel().stateSteps >= 2);
    CHECK(session.viewmodel().swingSeq == 0);

    // The hold: Charging with the room's own charge count, step for step.
    session.attackDown();
    session.stepMany(still, 3);
    CHECK(room.playerChargeSteps() == 3);
    CHECK(session.viewmodel().state == ViewmodelState::Charging);
    CHECK(session.viewmodel().chargeSteps == 3);
    CHECK(session.viewmodel().stateSteps == 2);
    // ...up to the hard threshold, where it reads ChargedHard and holds.
    session.stepMany(still, sim::kHardSwingHoldSteps - 3);
    REQUIRE(room.playerChargeHard());
    CHECK(session.viewmodel().state == ViewmodelState::ChargedHard);
    CHECK(session.viewmodel().chargeSteps == sim::kHardSwingHoldSteps);
    session.stepMany(still, 5);
    CHECK(session.viewmodel().state == ViewmodelState::ChargedHard);
    CHECK(session.viewmodel().chargeSteps == sim::kHardSwingHoldSteps);

    // The release: the HARD swing, for exactly kSwingSteps, then the hand
    // falls back to idle (the room is in recovery: no charge, no guard).
    session.attackUp();
    session.step(still);
    CHECK(session.viewmodel().state == ViewmodelState::SwingHard);
    CHECK(session.viewmodel().stateSteps == 0);
    CHECK(session.viewmodel().swingSeq == 1);
    session.stepMany(still, ViewmodelMachine::kSwingSteps - 1);
    CHECK(session.viewmodel().state == ViewmodelState::SwingHard);
    CHECK(session.viewmodel().stateSteps == ViewmodelMachine::kSwingSteps - 1);
    session.step(still);
    CHECK(session.viewmodel().state == ViewmodelState::Idle);
    CHECK(session.viewmodel().chargeSteps == 0);

    // A tap after the lockout: the LIGHT swing, the other hand.
    session.stepMany(still, sim::kHardSwingRecoverySteps);
    REQUIRE(room.playerCombatIdle());
    session.punch();
    session.step(still);
    CHECK(session.viewmodel().state == ViewmodelState::SwingLight);
    CHECK(session.viewmodel().swingSeq == 2);
    {
        // Swing one was the right hand, swing two is the left: the left
        // fist is the one out towards the centre now.
        ViewmodelInstance hands;
        poseViewmodel(hands, ViewmodelKind::Fists, session.viewmodel(), Rgba8{});
        const ViewmodelPart* left = partOf(hands, ViewmodelPartId::LeftFist);
        const ViewmodelPart* right = partOf(hands, ViewmodelPartId::RightFist);
        REQUIRE(left != nullptr);
        REQUIRE(right != nullptr);
        // Six steps in: the striking fist is out past the resting one.
        session.stepMany(still, 6);
        poseViewmodel(hands, ViewmodelKind::Fists, session.viewmodel(), Rgba8{});
        left = partOf(hands, ViewmodelPartId::LeftFist);
        right = partOf(hands, ViewmodelPartId::RightFist);
        CHECK(left->position.z < right->position.z);
        CHECK(std::fabs(left->position.x) < std::fabs(right->position.x));
    }
    session.stepMany(still, ViewmodelMachine::kSwingSteps);
    CHECK(session.viewmodel().state == ViewmodelState::Idle);

    // The guard: held while the room says so, and the room only says so
    // once the hand is free again.
    session.stepMany(still, sim::kSwingRecoverySteps);
    REQUIRE(room.playerCombatIdle());
    session.setBlocking(true);
    session.step(still);
    REQUIRE(room.playerBlocking());
    CHECK(session.viewmodel().state == ViewmodelState::Block);
    session.stepMany(still, 10);
    CHECK(session.viewmodel().state == ViewmodelState::Block);
    CHECK(session.viewmodel().stateSteps == 10);
    session.setBlocking(false);
    session.step(still);
    CHECK(session.viewmodel().state == ViewmodelState::Idle);

    // A blow taken, unguarded: the flinch, over everything, for kHitSteps.
    const std::int32_t hpBefore = room.playerHp();
    session.tavern().injurePlayer(3);
    REQUIRE(room.playerHp() < hpBefore);
    session.step(still);
    CHECK(session.viewmodel().state == ViewmodelState::Hit);
    session.stepMany(still, ViewmodelMachine::kHitSteps - 1);
    CHECK(session.viewmodel().state == ViewmodelState::Hit);
    session.step(still);
    CHECK(session.viewmodel().state == ViewmodelState::Idle);

    // A cast REFUSED (the grimoire is empty at spawn) moves nothing...
    session.castEquipped();
    CHECK_FALSE(session.lastMessage().empty());
    session.step(still);
    CHECK(session.viewmodel().state == ViewmodelState::Idle);
    // ...and a cast the room let the hand try -- opened or slipped, the
    // recovery clock says it was thrown -- plays the gesture.
    const sim::Spell* spell = room.spellbook().find("steady_the_hand");
    REQUIRE(spell != nullptr);
    REQUIRE(session.tavern().dialogue().grimoire().learn(*spell));
    REQUIRE(session.tavern().equipSpellAt(0));
    session.castEquipped();
    REQUIRE(room.castCooldownLeft() > 0);
    session.step(still);
    CHECK(session.viewmodel().state == ViewmodelState::Cast);
    session.stepMany(still, ViewmodelMachine::kCastSteps - 1);
    CHECK(session.viewmodel().state == ViewmodelState::Cast);
    session.step(still);
    CHECK(session.viewmodel().state == ViewmodelState::Idle);
}

TEST_CASE("the viewmodel is described from the sim's own hand and hashes") {
    // The kind table and the asset lane's file names.
    CHECK(viewmodelKindOf(sim::Weapon::Fists) == ViewmodelKind::Fists);
    CHECK(viewmodelKindOf(sim::Weapon::Improvised) == ViewmodelKind::Club);
    CHECK(viewmodelKindOf(sim::Weapon::Blunt) == ViewmodelKind::Club);
    CHECK(viewmodelKindOf(sim::Weapon::Evictor) == ViewmodelKind::Club);
    CHECK(viewmodelKindOf(sim::Weapon::Edged) == ViewmodelKind::Sword);
    // ROUND 3, ONE ARM STYLE: anything in the hand is the placeholder arms
    // in every build, so no kind has an arms file of its own or a weapon
    // file to hang. R3-BODIES: and bare fists too -- the licensed arms drew
    // a flat brown paddle across the dungeon's view; the placeholder arms
    // wear the guise's sleeve and carry the ember low in the left.
    for (std::size_t k = 0; k < kViewmodelKindCount; ++k) {
        CHECK(viewmodelRigFile(static_cast<ViewmodelKind>(k)).empty());
    }
    for (std::size_t k = 0; k < kViewmodelKindCount; ++k) {
        const auto kind = static_cast<std::uint8_t>(k);
        CHECK(viewmodelRigFileOf(kind) == viewmodelRigFile(static_cast<ViewmodelKind>(kind)));
    }
    CHECK(viewmodelRigFileOf(200).empty());
    for (std::size_t s = 0; s < render::kViewmodelStateCount; ++s) {
        CHECK_FALSE(
            render::viewmodelStateName(static_cast<ViewmodelState>(static_cast<std::uint8_t>(s)))
                .empty());
    }
    CHECK(render::viewmodelStateName(ViewmodelState::ChargedHard) == "charged_hard");
    CHECK(render::viewmodelStateName(ViewmodelState::SwingHard) == "swing_hard");

    // Every kind's parts, once, in the viewmodel range, closed and small.
    SceneDescription scene;
    putViewmodelMeshes(scene);
    const std::size_t meshCount = scene.meshes.size();
    // Four arm parts and two glove cuffs per kind, a weapon for all but
    // fists -- and, phase 9, the two shields (phase 15: and Gabri's ember).
    CHECK(meshCount == kViewmodelKindCount * 6U + (kViewmodelKindCount - 1U) + kViewmodelShieldCount);
    std::set<std::uint32_t> ids;
    for (const MeshData& mesh : scene.meshes) {
        CHECK(mesh.id >= kViewmodelMeshIdBase);
        CHECK(mesh.id < kViewmodelShieldMeshIdBase + kViewmodelShieldMeshIdCount);
        CHECK((mesh.id < kViewmodelMeshIdBase + kViewmodelKindCount * 8U || isViewmodelShieldMeshId(mesh.id)));
        CHECK(mesh.version == 1);
        CHECK(ids.insert(mesh.id).second);
        CHECK(mesh.triangleCount() > 0);
        CHECK(mesh.vertexCount() < 800U);  // a hand closes round its grip finger by finger; a shield is round
        CHECK(mesh.colours.size() == mesh.vertexCount() * 4);
        for (const std::uint16_t index : mesh.indices) {
            CHECK(index < mesh.vertexCount());
        }
    }
    putViewmodelMeshes(scene);
    CHECK(scene.meshes.size() == meshCount);  // idempotent

    // A session's hands: bare at spawn, four parts, fists below the eye
    // line and in front of it, right on the right -- and DOWN, because the
    // room's own stance (Tavern::playerHandsUp, STANCE & ROOM BUILD) is
    // down until the first Attack press: the fists hang below the raised
    // rest the pose tables call idle, and the licensed rig drops with them.
    render::Session session(sessionConfig(8));
    session.step(sim::MoveInput{});
    CHECK_FALSE(session.tavern().playerHandsUp());
    CHECK_FALSE(session.viewmodel().handsUp);
    ViewmodelInstance hands = viewmodelInstance(session);
    CHECK(hands.visible);
    CHECK(hands.kind == static_cast<std::uint8_t>(ViewmodelKind::Fists));
    CHECK(hands.state == ViewmodelState::Idle);
    CHECK(hands.parts.size() == 4U);
    CHECK(hands.fovyDegrees == doctest::Approx(kViewmodelFovyDegrees));
    CHECK(hands.tint.a == 255);
    for (const ViewmodelPart& part : hands.parts) {
        CHECK(scene.findMesh(part.meshId) != nullptr);
        CHECK(part.position.y < 0.0F);
        CHECK(part.position.z < 0.0F);
    }
    REQUIRE(partOf(hands, ViewmodelPartId::RightFist) != nullptr);
    REQUIRE(partOf(hands, ViewmodelPartId::LeftFist) != nullptr);
    const Vec3 downRight = partOf(hands, ViewmodelPartId::RightFist)->position;
    const Vec3 downLeft = partOf(hands, ViewmodelPartId::LeftFist)->position;
    CHECK(downRight.x > 0.0F);
    CHECK(downLeft.x < 0.0F);
    CHECK(partOf(hands, ViewmodelPartId::Weapon) == nullptr);
    // The glb path with the hands down: the block clip at its first frame
    // (the hips), at the guard framing -- the clip's own motion lowers them.
    CHECK(hands.rigClip == 5U);
    CHECK(hands.rigFrame == doctest::Approx(0.0F));
    CHECK(hands.rigPitch == doctest::Approx(viewmodelGuardPlacement(ViewmodelKind::Fists).pitch));
    // And the rig itself sunk under the frame's bottom edge.
    CHECK(hands.rigOffset.y < viewmodelGuardPlacement(ViewmodelKind::Fists).offset.y - 0.5F);

    // THE RAISED REST: the pose tables' own idle with the hands up, at
    // re-entry -- what a hand-built pose is (handsUp defaults to up, the
    // stance ease saturated), and what every comparison below is against.
    ViewmodelPose raised;
    ViewmodelInstance rest;
    poseViewmodel(rest, ViewmodelKind::Fists, raised, Rgba8{});
    CHECK(rest.rigOffset.y == doctest::Approx(viewmodelGuardPlacement(ViewmodelKind::Fists).offset.y));
    CHECK(rest.rigClip == 5U);
    CHECK(rest.rigFrame == doctest::Approx(kViewmodelGuardFrame));
    REQUIRE(partOf(rest, ViewmodelPartId::RightFist) != nullptr);
    REQUIRE(partOf(rest, ViewmodelPartId::LeftFist) != nullptr);
    const Vec3 restRight = partOf(rest, ViewmodelPartId::RightFist)->position;
    const Vec3 restLeft = partOf(rest, ViewmodelPartId::LeftFist)->position;
    CHECK(restRight.x > 0.0F);
    CHECK(restLeft.x < 0.0F);
    CHECK(downRight.y < restRight.y - 0.08F);
    CHECK(downLeft.y < restLeft.y - 0.08F);

    // A GUARD PRESSED AND RELEASED puts the hands UP by the room's own rule
    // (a guard raises them, a release does not lower them): the fists rise
    // to the raised rest over the stance ease and stay there. LOWER HANDS
    // drops them again the same way. The row and the hands read one bit.
    session.setBlocking(true);
    session.step(sim::MoveInput{});
    CHECK(session.tavern().playerHandsUp());
    CHECK(session.viewmodel().handsUp);
    session.setBlocking(false);
    session.stepMany(sim::MoveInput{}, ViewmodelMachine::kStanceSteps + 4);
    CHECK(session.viewmodel().state == ViewmodelState::Idle);
    CHECK(session.viewmodel().handsUp);
    hands = viewmodelInstance(session);
    REQUIRE(partOf(hands, ViewmodelPartId::RightFist) != nullptr);
    CHECK(std::fabs(partOf(hands, ViewmodelPartId::RightFist)->position.y - restRight.y) < 0.02F);
    CHECK(hands.rigFrame == doctest::Approx(kViewmodelGuardFrame));
    CHECK(std::fabs(hands.rigOffset.y - viewmodelGuardPlacement(ViewmodelKind::Fists).offset.y) < 0.01F);
    session.tavern().lowerPlayerHands();
    session.step(sim::MoveInput{});
    CHECK_FALSE(session.viewmodel().handsUp);
    CHECK(session.viewmodel().stanceSteps == 0);
    // Half way through the ease the fist is between the two rests.
    session.stepMany(sim::MoveInput{}, ViewmodelMachine::kStanceSteps / 2);
    hands = viewmodelInstance(session);
    REQUIRE(partOf(hands, ViewmodelPartId::RightFist) != nullptr);
    CHECK(partOf(hands, ViewmodelPartId::RightFist)->position.y < restRight.y - 0.02F);
    CHECK(partOf(hands, ViewmodelPartId::RightFist)->position.y > downRight.y + 0.02F);
    session.stepMany(sim::MoveInput{}, ViewmodelMachine::kStanceSteps);
    hands = viewmodelInstance(session);
    REQUIRE(partOf(hands, ViewmodelPartId::RightFist) != nullptr);
    CHECK(partOf(hands, ViewmodelPartId::RightFist)->position.y < restRight.y - 0.08F);
    CHECK(hands.rigFrame == doctest::Approx(0.0F));

    // The hash covers the hands: the same session twice is the same digest,
    // one step of a charge is another.
    scene.viewmodel = hands;
    const std::uint64_t restA = sceneHash(scene);
    scene.viewmodel = viewmodelInstance(session);
    CHECK(sceneHash(scene) == restA);
    session.attackDown();
    session.step(sim::MoveInput{});
    scene.viewmodel = viewmodelInstance(session);
    CHECK(scene.viewmodel.state == ViewmodelState::Charging);
    CHECK(sceneHash(scene) != restA);
    scene.viewmodel.visible = false;
    const std::uint64_t hidden = sceneHash(scene);
    scene.viewmodel.visible = true;
    CHECK(sceneHash(scene) != hidden);

    // The held weapon swaps the hand model: the Evictor is a club in the
    // right hand, sharing the right fist's place, and a fifth part.
    REQUIRE(session.tavern().grantPlayerWeapon(sim::kEvictorWeaponId));
    hands = viewmodelInstance(session);
    CHECK(hands.kind == static_cast<std::uint8_t>(ViewmodelKind::Club));
    CHECK(hands.parts.size() == 5U);
    const ViewmodelPart* weapon = partOf(hands, ViewmodelPartId::Weapon);
    const ViewmodelPart* armedRight = partOf(hands, ViewmodelPartId::RightFist);
    REQUIRE(weapon != nullptr);
    REQUIRE(armedRight != nullptr);
    CHECK(weapon->position.x == armedRight->position.x);
    CHECK(weapon->position.y == armedRight->position.y);
    CHECK(weapon->position.z == armedRight->position.z);
    CHECK(weapon->rotation.x == armedRight->rotation.x);

    // The pose tables, on their own clock: a hard swing at its far point
    // reaches further than a light one; the guard brings both fists up
    // to the middle; the flinch drops them; the cast reaches the off hand
    // out and lights it.
    ViewmodelPose pose;
    pose.swingSeq = 1;
    pose.state = ViewmodelState::SwingLight;
    pose.stateSteps = 6;
    ViewmodelInstance light;
    poseViewmodel(light, ViewmodelKind::Fists, pose, Rgba8{});
    pose.state = ViewmodelState::SwingHard;
    ViewmodelInstance hard;
    poseViewmodel(hard, ViewmodelKind::Fists, pose, Rgba8{});
    CHECK(partOf(hard, ViewmodelPartId::RightFist)->position.z <
          partOf(light, ViewmodelPartId::RightFist)->position.z);
    CHECK(partOf(light, ViewmodelPartId::RightFist)->position.z < restRight.z);
    pose.state = ViewmodelState::Block;
    pose.stateSteps = 6;
    ViewmodelInstance guard;
    poseViewmodel(guard, ViewmodelKind::Fists, pose, Rgba8{});
    CHECK(std::fabs(partOf(guard, ViewmodelPartId::LeftFist)->position.x) < 0.2F);
    CHECK(std::fabs(partOf(guard, ViewmodelPartId::RightFist)->position.x) < 0.2F);
    CHECK(partOf(guard, ViewmodelPartId::RightFist)->position.y > restRight.y);
    pose.state = ViewmodelState::Hit;
    pose.stateSteps = 0;
    ViewmodelInstance flinch;
    poseViewmodel(flinch, ViewmodelKind::Fists, pose, Rgba8{});
    CHECK(partOf(flinch, ViewmodelPartId::RightFist)->position.y < restRight.y - 0.1F);
    pose.state = ViewmodelState::Cast;
    pose.stateSteps = 8;
    ViewmodelInstance cast;
    poseViewmodel(cast, ViewmodelKind::Fists, pose, Rgba8{100, 100, 100, 255});
    CHECK(partOf(cast, ViewmodelPartId::LeftFist)->position.z < restLeft.z);
    ViewmodelInstance calm;
    poseViewmodel(calm, ViewmodelKind::Fists, ViewmodelPose{}, Rgba8{100, 100, 100, 255});
    CHECK(partOf(cast, ViewmodelPartId::LeftFist)->tint.r > partOf(calm, ViewmodelPartId::LeftFist)->tint.r);  // the glow
    CHECK(partOf(cast, ViewmodelPartId::RightFist)->tint.r == partOf(calm, ViewmodelPartId::RightFist)->tint.r);
    // The hands wear the standing light AND the skin: the default dress is
    // the player's own (the figure's skin, its blue tunic on the sleeves).
    const ViewmodelDress plain;
    CHECK(partOf(calm, ViewmodelPartId::RightFist)->tint.r == (100 * plain.hands.r + 127) / 255);
    CHECK(partOf(calm, ViewmodelPartId::RightArm)->tint.b == (100 * plain.sleeve.b + 127) / 255);
}

TEST_CASE("the HUD overlay composites byte-identically over a 3D frame") {
    if (!Backend::headlessCapable()) {
        MESSAGE("skipped: this build is not on raylib's SDL platform, so it has no headless context");
        return;
    }
    // A real session, walked one step (the opening page closes) and left
    // to settle, so the overlay is the HUD proper: the reticle, the
    // compass, the clock, the bottom band -- opaque glyphs and plates over
    // a mostly clear ground.
    render::Session session(sessionConfig(20));
    sim::MoveInput forward;
    forward.forward = 1;
    session.step(forward);
    session.stepMany(sim::MoveInput{}, 20);
    const render::Framebuffer overlay = overlayOf(session);
    Stack stack(session);

    std::unique_ptr<Backend> video = Backend::open(headlessConfig());
    REQUIRE(video != nullptr);
    const render::Framebuffer world = drawOnce(*video, stack.scene, nullptr, nullptr);
    SceneStats stats;
    const render::Framebuffer composite = drawOnce(*video, stack.scene, &overlay, &stats);
    REQUIRE(composite.width() == kWidth);
    REQUIRE(composite.height() == kHeight);
    CHECK(stats.viewmodelPartsDrawn == stack.scene.viewmodel.parts.size());

    const CompositeReport report = classify(composite, world, overlay);
    MESSAGE("HUD overlay: " << report.opaque << " opaque, " << report.clear << " clear, "
                            << report.partial << " partial; worst miss opaque "
                            << report.worstOpaque << ", clear " << report.worstClear
                            << ", partial " << report.worstPartial);
    // A HUD is on it, and most of the world shows through.
    CHECK(report.opaque + report.partial > 200U);
    CHECK(report.clear > static_cast<std::size_t>(kWidth * kHeight) / 2);
    // BYTE FOR BYTE where the overlay is opaque and where it is clear:
    // 255 * (1/255) is exactly 1.0f, so rlsw's src*a + dst*(1-a) is src
    // there and dst here, and its byte store truncates back to the byte it
    // started from -- checked for every value, not assumed.
    CHECK(report.worstOpaque == 0);
    CHECK(report.worstClear == 0);
    CHECK(report.worstPartial <= 2);
    // The overlay's own placement at a window the frame's own size is 1:1.
    const OverlayPlacement placement = video->overlayPlacement(kWidth, kHeight);
    CHECK(placement.scale == 1);
    CHECK(placement.offsetX == 0);
    CHECK(placement.offsetY == 0);
    // And the same composite draws the same bytes again.
    const render::Framebuffer again = drawOnce(*video, stack.scene, &overlay, nullptr);
    CHECK(again.pixels() == composite.pixels());

    // THE SAME CLAIM WHERE IT CANNOT PASS BY ACCIDENT: a page's plate and
    // its glyphs, drawn at full alpha through the Framebuffer's own
    // primitives (the ones every HUD/page drawer uses), over the same
    // Docks frame -- thousands of opaque pixels, every one the overlay's
    // own bytes, whatever the world under them was.
    render::Framebuffer page(kWidth, kHeight);
    page.clearTransparent();
    page.fillRect(40, 30, 240, 120, render::Rgb{0.05F, 0.05F, 0.06F}, 1.0F);
    page.fillRect(40, 30, 240, 2, render::Rgb{0.86F, 0.82F, 0.72F}, 1.0F);
    page.fillRect(40, 148, 240, 2, render::Rgb{0.86F, 0.82F, 0.72F}, 1.0F);
    const render::Rgb bone{0.86F, 0.82F, 0.72F};
    const render::Rgb warm{0.95F, 0.55F, 0.20F};
    (void)render::drawText(page, 52, 44, "PUT DOWN IN THE GILDED GULL.", bone, 1.0F, 1);
    (void)render::drawText(page, 52, 56, "BY CANNIC. BY STEEL.", warm, 1.0F, 1);
    // A half wash beside it, the way a punch wash draws.
    page.fillRect(0, 160, kWidth, 20, render::Rgb{0.58F, 0.10F, 0.08F}, 0.5F);
    const render::Framebuffer paged = drawOnce(*video, stack.scene, &page, nullptr);
    const CompositeReport plate = classify(paged, world, page);
    MESSAGE("plate overlay: " << plate.opaque << " opaque, " << plate.partial
                              << " partial; worst miss opaque " << plate.worstOpaque
                              << ", clear " << plate.worstClear << ", partial "
                              << plate.worstPartial);
    CHECK(plate.opaque > 20000U);
    CHECK(plate.partial > 5000U);
    CHECK(plate.worstOpaque == 0);
    CHECK(plate.worstClear == 0);
    CHECK(plate.worstPartial <= 2);
}

TEST_CASE("the raised fists render over the Docks and in front of the nearest wall") {
    if (!Backend::headlessCapable()) {
        MESSAGE("skipped: this build is not on raylib's SDL platform, so it has no headless context");
        return;
    }
    std::unique_ptr<Backend> video = Backend::open(headlessConfig());
    REQUIRE(video != nullptr);

    // THE WALL. A grey plane thirty hundredths of a tile from the eye,
    // filling the view: without the hands the frame is nothing but wall;
    // with them the fists show in the lower corners -- at 0.66 tiles they
    // are BEHIND the wall by distance, and in front of it on the picture,
    // which is the depth squeeze doing its one job.
    SceneDescription near;
    near.clearColour = Rgba8{10, 10, 10, 255};
    render::Camera eye;
    eye.x = 0.0F;
    eye.y = 0.0F;
    eye.z = 0.0F;
    eye.yaw = 0.0F;
    eye.pitch = 0.0F;
    eye.hfovTan = 1.0F;
    near.camera = cameraFrom(eye, static_cast<float>(kWidth) / static_cast<float>(kHeight));
    near.putMesh(wallMesh(0.30F));
    Instance wall;
    wall.meshId = 950;
    near.instances.push_back(wall);
    const render::Framebuffer wallOnly = drawOnce(*video, near, nullptr, nullptr);
    const std::uint32_t wallColour = pixelAt(wallOnly, kWidth / 2, kHeight / 2);
    CHECK(channelDistance(wallColour, 0xFF7C7878U) <= 1);
    for (int y = 0; y < kHeight; y += 9) {
        for (int x = 0; x < kWidth; x += 16) {
            CHECK(channelDistance(pixelAt(wallOnly, x, y), wallColour) <= 1);
        }
    }

    putViewmodelMeshes(near);
    ViewmodelPose rest;
    poseViewmodel(near.viewmodel, ViewmodelKind::Fists, rest, Rgba8{});
    near.viewmodel.visible = true;
    SceneStats stats;
    const render::Framebuffer withHands = drawOnce(*video, near, nullptr, &stats);
    CHECK(stats.viewmodelPartsDrawn == 4U);
    CHECK_FALSE(stats.viewmodelSkinned);
    std::size_t handPixels = 0;
    std::size_t upperPixels = 0;
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            if (pixelAt(withHands, x, y) != pixelAt(wallOnly, x, y)) {
                ++handPixels;
                if (y < kHeight / 3) {
                    ++upperPixels;
                }
            }
        }
    }
    MESSAGE("hand pixels over the wall: " << handPixels << " (" << upperPixels << " in the top third)");
    CHECK(handPixels > 1500U);
    CHECK(handPixels < static_cast<std::size_t>(kWidth * kHeight) / 3);
    CHECK(upperPixels == 0U);
    // The fists themselves, where the pose puts them: a 55-degree vertical
    // field at 16:9, the right fist at view (0.36, -0.225, -0.66) projects
    // to about (254, 149) and the left to about (66, 151) -- R3-BODIES: a
    // hand's breadth higher than they sat, so the guard shows its sleeve.
    // Skin, not wall.
    for (const auto& at : {std::pair<int, int>{254, 149}, std::pair<int, int>{66, 151}}) {
        const std::uint32_t p = pixelAt(withHands, at.first, at.second);
        CHECK(channelDistance(p, wallColour) > 20);
        CHECK(channel(p, 0) > channel(p, 8));   // r > g
        CHECK(channel(p, 8) > channel(p, 16));  // g > b
    }
    // Byte for byte again.
    const render::Framebuffer again = drawOnce(*video, near, nullptr, nullptr);
    CHECK(again.pixels() == withHands.pixels());

    // THE DOCKS. The real district at eight in the morning from the spawn,
    // with the people, with the hands: the fists put pixels in the bottom
    // half that the world and the crowd alone did not.
    render::Session session(sessionConfig(8));
    session.stepMany(sim::MoveInput{}, 2);
    // STANCE: the hands come UP by the room's own rule (a guard raises
    // them) and settle at the raised rest before the picture is taken --
    // this case is about the RAISED fists; the lowered ones are measured
    // after it.
    session.setBlocking(true);
    session.step(sim::MoveInput{});
    session.setBlocking(false);
    session.stepMany(sim::MoveInput{}, ViewmodelMachine::kStanceSteps + 4);
    REQUIRE(session.tavern().playerHandsUp());
    REQUIRE(session.viewmodel().state == ViewmodelState::Idle);
    REQUIRE(session.viewmodel().handsUp);
    Stack stack(session);
    REQUIRE(stack.scene.viewmodel.visible);
    SceneStats docksStats;
    const render::Framebuffer docks = drawOnce(*video, stack.scene, nullptr, &docksStats);
    CHECK(docksStats.viewmodelPartsDrawn == 4U);
    SceneDescription bare = stack.scene;
    bare.viewmodel.visible = false;
    SceneStats bareStats;
    const render::Framebuffer noHands = drawOnce(*video, bare, nullptr, &bareStats);
    CHECK(bareStats.viewmodelPartsDrawn == 0U);
    CHECK(bareStats.instancesDrawn + 4U == docksStats.instancesDrawn);
    std::size_t lower = 0;
    std::size_t upper = 0;
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            if (pixelAt(docks, x, y) != pixelAt(noHands, x, y)) {
                if (y >= kHeight / 2) {
                    ++lower;
                } else {
                    ++upper;
                }
            }
        }
    }
    MESSAGE("hand pixels over the Docks: " << lower << " in the lower half, " << upper << " above");
    CHECK(lower > 1500U);
    CHECK(upper < 200U);

    // THE HANDS DOWN. LOWER HANDS, the stance ease played out, the same
    // picture: the fists hang below the frame with only the knuckles
    // showing at the bottom edge -- fewer pixels than raised, every one of
    // them in the bottom quarter, none above it.
    session.tavern().lowerPlayerHands();
    session.stepMany(sim::MoveInput{}, ViewmodelMachine::kStanceSteps + 4);
    REQUIRE_FALSE(session.viewmodel().handsUp);
    stack.refresh(session);
    REQUIRE(stack.scene.viewmodel.visible);
    const render::Framebuffer docksDown = drawOnce(*video, stack.scene, nullptr, nullptr);
    SceneDescription bareDown = stack.scene;
    bareDown.viewmodel.visible = false;
    const render::Framebuffer noHandsDown = drawOnce(*video, bareDown, nullptr, nullptr);
    std::size_t down = 0;
    std::size_t downHigh = 0;
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            if (pixelAt(docksDown, x, y) != pixelAt(noHandsDown, x, y)) {
                ++down;
                if (y < kHeight * 3 / 4) {
                    ++downHigh;
                }
            }
        }
    }
    MESSAGE("hand pixels over the Docks, hands down: " << down << " (" << downHigh
                                                        << " above the bottom quarter)");
    CHECK(down > 0U);
    CHECK(down < lower);
    CHECK(downHigh == 0U);
}

TEST_CASE("the washes are overlay pixels over the 3D frame") {
    if (!Backend::headlessCapable()) {
        MESSAGE("skipped: this build is not on raylib's SDL platform, so it has no headless context");
        return;
    }
    // A blow landing on the player fires the blooded wash -- a low-alpha
    // fill of the whole frame drawn into the Framebuffer before the HUD --
    // which is now an overlay pixel with partial alpha over the world, and
    // the composite honours it. The death ceremony's veil and epitaph draw
    // into the same target (Session::composeDeathCeremony, last in
    // drawFrame), so they ride the same pass.
    render::Session session(sessionConfig(20));
    sim::MoveInput forward;
    forward.forward = 1;
    session.step(forward);
    session.stepMany(sim::MoveInput{}, 20);
    const render::Framebuffer calm = overlayOf(session);
    session.tavern().injurePlayer(4);
    session.step(sim::MoveInput{});
    CHECK(session.viewmodel().state == ViewmodelState::Hit);
    const render::Framebuffer washed = overlayOf(session);
    // An open patch of the frame: the first pixel in the middle rows that
    // the calm overlay left clear, which the wash must now cover partway.
    int px = -1;
    int py = -1;
    for (int y = kHeight / 3; y < kHeight * 2 / 3 && px < 0; ++y) {
        for (int x = 8; x < kWidth / 3; ++x) {
            if (channel(pixelAt(calm, x, y), 24) == 0) {
                px = x;
                py = y;
                break;
            }
        }
    }
    REQUIRE(px >= 0);
    const std::uint32_t wash = pixelAt(washed, px, py);
    const int washAlpha = channel(wash, 24);
    CHECK(washAlpha > 0);
    CHECK(washAlpha < 255);
    // ...and it is the blooded wash's own colour (0.58, 0.10, 0.08).
    CHECK(std::abs(channel(wash, 0) - 148) <= 2);
    CHECK(std::abs(channel(wash, 8) - 26) <= 2);
    CHECK(std::abs(channel(wash, 16) - 20) <= 2);

    Stack stack(session);
    std::unique_ptr<Backend> video = Backend::open(headlessConfig());
    REQUIRE(video != nullptr);
    const render::Framebuffer world = drawOnce(*video, stack.scene, nullptr, nullptr);
    const render::Framebuffer composite = drawOnce(*video, stack.scene, &washed, nullptr);
    const CompositeReport report = classify(composite, world, washed);
    MESSAGE("washed overlay: " << report.partial << " partial pixels, worst partial miss "
                               << report.worstPartial);
    CHECK(report.partial > static_cast<std::size_t>(kWidth * kHeight) / 2);
    CHECK(report.worstOpaque == 0);
    CHECK(report.worstPartial <= 2);
    // And the composite moved under the wash at the open patch.
    CHECK(pixelAt(composite, px, py) != pixelAt(world, px, py));
}

TEST_CASE("the framing and the clip policy are pure per kind and state") {
    // THE FRAMING. The guard leans the rig back about the eye (a positive
    // pitch: what is in front lifts) with its feet below and a little
    // behind the eye for the fists, and further below, turned a hair left,
    // for the sword, whose guard is the blade across the chest. The block
    // pushes the fists' rig toward the eye; the cast drops and turns it so
    // the thrown off hand lands centre-frame. Each is its own place.
    const ViewmodelRigPlacement fistsGuard = viewmodelGuardPlacement(ViewmodelKind::Fists);
    CHECK(fistsGuard.pitch > 0.5F);
    CHECK(fistsGuard.offset.y < -1.0F);
    CHECK(fistsGuard.yaw <= kViewmodelRigYaw);
    CHECK(fistsGuard.yaw > kViewmodelRigYaw - 0.3F);
    const ViewmodelRigPlacement fistsBlock = viewmodelBlockPlacement(ViewmodelKind::Fists);
    CHECK(fistsBlock.offset.z < fistsGuard.offset.z - 0.3F);
    // The punch steps the rig back and levels it; a weapon keeps its guard.
    const ViewmodelRigPlacement fistsPunch = viewmodelSwingPlacement(ViewmodelKind::Fists);
    CHECK(fistsPunch.offset.z > fistsGuard.offset.z + 0.2F);
    CHECK(fistsPunch.pitch < fistsGuard.pitch);
    CHECK(viewmodelSwingPlacement(ViewmodelKind::Sword).pitch ==
          doctest::Approx(viewmodelGuardPlacement(ViewmodelKind::Sword).pitch));
    const ViewmodelRigPlacement swordGuard = viewmodelGuardPlacement(ViewmodelKind::Sword);
    CHECK(swordGuard.pitch > fistsGuard.pitch);
    CHECK(swordGuard.offset.y < fistsGuard.offset.y);
    CHECK(swordGuard.yaw < kViewmodelRigYaw);
    const ViewmodelRigPlacement cast = viewmodelCastPlacement(ViewmodelKind::Fists);
    CHECK(cast.yaw < kViewmodelRigYaw);
    CHECK(cast.offset.y < -1.5F);
    CHECK(viewmodelGuardPlacement(ViewmodelKind::Club).offset.y ==
          viewmodelGuardPlacement(ViewmodelKind::Sword).offset.y);

    // THE CLIP POLICY, state by state, off hand-built poses. Idle up holds
    // the block clip's guard frame; Idle down its first frame (the hips);
    // half way through a stance flip, half way between. A charge scrubs the
    // punch's cock by the real charge fraction and the hold sits at the
    // cock; the swing runs from the cock to the clip's end over its own
    // steps; the block eases from the guard frame to the hold; a cast and
    // a hit play their own clips through. Bare fists alternate the two
    // punches by swing parity; a weapon's cock and swing are the one
    // swipe-up clip.
    ViewmodelPose pose;
    ViewmodelRigClip clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.clip == 5U);
    CHECK(clip.frame == doctest::Approx(kViewmodelGuardFrame));
    pose.handsUp = false;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.clip == 5U);
    CHECK(clip.frame == doctest::Approx(0.0F));
    pose.stanceSteps = ViewmodelMachine::kStanceSteps / 2;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.frame > 0.0F);
    CHECK(clip.frame < kViewmodelGuardFrame);
    pose = ViewmodelPose{};
    clip = viewmodelRigClip(ViewmodelKind::Sword, pose);
    CHECK(clip.clip == 5U);
    CHECK(clip.frame == doctest::Approx(kViewmodelSwordGuardFrame));

    pose.state = ViewmodelState::Charging;
    pose.chargeSteps = sim::kHardSwingHoldSteps / 2;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.clip == 1U);  // the right punch: the first swing is the right
    CHECK(clip.frame == doctest::Approx(kViewmodelCockFrame * static_cast<float>(pose.chargeSteps) /
                                        static_cast<float>(sim::kHardSwingHoldSteps)));
    pose.swingSeq = 1;       // the second swing will be the left
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.clip == 2U);
    pose.state = ViewmodelState::ChargedHard;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.frame == doctest::Approx(kViewmodelCockFrame));
    clip = viewmodelRigClip(ViewmodelKind::Sword, pose);
    CHECK(clip.clip == 4U);
    CHECK(clip.frame == doctest::Approx(kViewmodelCockFrame));

    pose = ViewmodelPose{};
    pose.state = ViewmodelState::SwingLight;
    pose.swingSeq = 1;  // in flight: this IS the first (right) swing
    pose.stateSteps = 0;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.clip == 3U);
    CHECK(clip.frame == doctest::Approx(kViewmodelCockFrame));
    pose.stateSteps = ViewmodelMachine::kSwingSteps;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.frame == doctest::Approx(1.0F));
    pose.swingSeq = 2;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.clip == 4U);
    pose.state = ViewmodelState::SwingHard;
    clip = viewmodelRigClip(ViewmodelKind::Sword, pose);
    CHECK(clip.clip == 4U);
    CHECK(clip.frame == doctest::Approx(1.0F));

    pose = ViewmodelPose{};
    pose.state = ViewmodelState::Block;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.clip == 5U);
    CHECK(clip.frame == doctest::Approx(kViewmodelGuardFrame));
    pose.stateSteps = kViewmodelEaseSteps;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.frame == doctest::Approx(kViewmodelBlockHoldFrame));
    clip = viewmodelRigClip(ViewmodelKind::Sword, pose);
    CHECK(clip.frame == doctest::Approx(kViewmodelSwordBlockHoldFrame));

    pose = ViewmodelPose{};
    pose.state = ViewmodelState::Cast;
    pose.stateSteps = ViewmodelMachine::kCastSteps / 2;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.clip == 6U);
    CHECK(clip.frame == doctest::Approx(0.5F));
    pose.state = ViewmodelState::Hit;
    pose.stateSteps = ViewmodelMachine::kHitSteps;
    clip = viewmodelRigClip(ViewmodelKind::Fists, pose);
    CHECK(clip.clip == 7U);
    CHECK(clip.frame == doctest::Approx(1.0F));

    // THE CAST RAISES THE STANCE: posed with the hands DOWN, a cast at its
    // middle still sits at the cast framing, not at the guard, and a cast
    // at its end has come back to the guard so Idle lands without a jump.
    ViewmodelPose castDown;
    castDown.handsUp = false;
    castDown.state = ViewmodelState::Cast;
    castDown.stateSteps = ViewmodelMachine::kCastSteps / 2;
    ViewmodelInstance mid;
    poseViewmodel(mid, ViewmodelKind::Fists, castDown, Rgba8{});
    CHECK(mid.rigOffset.y == doctest::Approx(cast.offset.y));
    CHECK(mid.rigYaw == doctest::Approx(cast.yaw));
    CHECK(mid.rigPitch == doctest::Approx(cast.pitch));
    CHECK(mid.rigClip == 6U);
    castDown.stateSteps = ViewmodelMachine::kCastSteps;
    ViewmodelInstance end;
    poseViewmodel(end, ViewmodelKind::Fists, castDown, Rgba8{});
    CHECK(end.rigOffset.y == doctest::Approx(fistsGuard.offset.y));
    CHECK(end.rigPitch == doctest::Approx(fistsGuard.pitch));

    // A charge eases the rig to the swing placement, the hold sits there,
    // and a swing comes back to the guard over its last third.
    ViewmodelPose charging;
    charging.state = ViewmodelState::Charging;
    charging.stateSteps = kViewmodelEaseSteps;
    ViewmodelInstance cocked;
    poseViewmodel(cocked, ViewmodelKind::Fists, charging, Rgba8{});
    CHECK(cocked.rigOffset.z == doctest::Approx(fistsPunch.offset.z));
    CHECK(cocked.rigPitch == doctest::Approx(fistsPunch.pitch));
    ViewmodelPose swinging;
    swinging.state = ViewmodelState::SwingLight;
    swinging.swingSeq = 1;
    swinging.stateSteps = ViewmodelMachine::kSwingSteps / 2;
    ViewmodelInstance flying;
    poseViewmodel(flying, ViewmodelKind::Fists, swinging, Rgba8{});
    CHECK(flying.rigOffset.z == doctest::Approx(fistsPunch.offset.z));
    swinging.stateSteps = ViewmodelMachine::kSwingSteps;
    ViewmodelInstance landed;
    poseViewmodel(landed, ViewmodelKind::Fists, swinging, Rgba8{});
    CHECK(landed.rigOffset.z == doctest::Approx(fistsGuard.offset.z));
    CHECK(landed.rigPitch == doctest::Approx(fistsGuard.pitch));

    // The block's push eases in over its steps.
    ViewmodelPose blocking;
    blocking.state = ViewmodelState::Block;
    blocking.stateSteps = kViewmodelEaseSteps;
    ViewmodelInstance held;
    poseViewmodel(held, ViewmodelKind::Sword, blocking, Rgba8{});
    CHECK(held.rigOffset.y == doctest::Approx(viewmodelBlockPlacement(ViewmodelKind::Sword).offset.y));
    ViewmodelInstance bare;
    poseViewmodel(bare, ViewmodelKind::Fists, blocking, Rgba8{});
    CHECK(bare.rigOffset.z == doctest::Approx(fistsBlock.offset.z));

    // And the hash reads all of it: a pitch, a clip or a frame moved is a
    // different digest.
    SceneDescription scene;
    scene.viewmodel = held;
    const std::uint64_t base = sceneHash(scene);
    scene.viewmodel.rigPitch += 0.01F;
    CHECK(sceneHash(scene) != base);
    scene.viewmodel = held;
    scene.viewmodel.rigClip = 6U;
    CHECK(sceneHash(scene) != base);
    scene.viewmodel = held;
    scene.viewmodel.rigFrame += 0.01F;
    CHECK(sceneHash(scene) != base);
    scene.viewmodel = held;
    CHECK(sceneHash(scene) == base);
}

TEST_CASE("phase 9: the hand model is the thing in the hand, and the shield shows only with a shield worn") {
    // KEYED BY ITEM. Bare is fists; every phase 9 hand row (it names its
    // model) is a kind of its own past phase 6's four, named as its model
    // is, with a licensed file to hang and a placeholder to draw; a
    // model-less row the table names by its id is that kind; a model-less
    // row it does not name falls back to its class, as phase 6 did.
    CHECK(viewmodelKindForItem(nullptr) == ViewmodelKind::Fists);
    render::Session session(sessionConfig(8));
    const sim::ItemRegistry& items = session.tavern().items();
    REQUIRE(items.loaded());
    std::set<std::uint8_t> kinds;
    std::size_t gearHands = 0;
    for (const sim::ItemDef& item : items.items()) {
        if (item.slot != sim::ItemSlot::Hand || item.model.empty()) {
            continue;
        }
        INFO(item.id);
        const ViewmodelKind kind = viewmodelKindForItem(&item);
        CHECK(static_cast<std::size_t>(kind) >= 4U);
        CHECK(static_cast<std::size_t>(kind) < kViewmodelKindCount);
        CHECK(kinds.insert(static_cast<std::uint8_t>(kind)).second);
        CHECK(viewmodelKindName(kind) == item.model);
        CHECK(viewmodelKindFromName(item.model) == static_cast<int>(kind));
        // ONE ARM STYLE: every held thing is the placeholder arms closed
        // round it, in every build.
        CHECK(viewmodelRigFile(kind).empty());
        CHECK(viewmodelHasPart(kind, ViewmodelPartId::Weapon));
        CHECK(viewmodelTwoHanded(kind) == (item.grip == sim::WeaponGrip::TwoHanded));
        ++gearHands;
    }
    CHECK(gearHands >= 3U);
    for (const char* id : {"the_evictor", "bottle", "boat_hook"}) {
        const sim::ItemDef* item = items.find(id);
        INFO(id);
        REQUIRE(item != nullptr);
        CHECK(item->model.empty());
        CHECK(viewmodelKindForItem(item) == viewmodelKindOf(item->weaponClass));
    }
    CHECK(viewmodelKindForItem(items.find("cutlass")) == ViewmodelKind::Cutlass);
    CHECK(viewmodelKindForItem(items.find("mace")) == ViewmodelKind::Mace);
    CHECK(viewmodelKindForItem(items.find("knife")) == ViewmodelKind::Dagger);
    CHECK(viewmodelKindForItem(items.find("cudgel")) == ViewmodelKind::Club);
    // Every kind's name round-trips (the client's --hands= reads them).
    for (std::size_t k = 0; k < kViewmodelKindCount; ++k) {
        const auto kind = static_cast<ViewmodelKind>(k);
        CHECK(viewmodelKindFromName(viewmodelKindName(kind)) == static_cast<int>(k));
    }
    CHECK(viewmodelKindFromName("halberd") == -1);

    // THE SHIELD. Bare hands carry no shield part; a buckler is one more
    // part, on the left fist's own place, in the shield range, and hashed.
    ViewmodelPose raised;
    ViewmodelInstance bare;
    poseViewmodel(bare, ViewmodelKind::Fists, raised, Rgba8{});
    CHECK(bare.shield == 0U);
    for (const ViewmodelPart& part : bare.parts) {
        CHECK_FALSE(isViewmodelShieldMeshId(part.meshId));
    }
    ViewmodelInstance guarded;
    poseViewmodel(guarded, ViewmodelKind::Fists, raised, Rgba8{}, ViewmodelShield::Buckler);
    CHECK(guarded.shield == static_cast<std::uint8_t>(ViewmodelShield::Buckler));
    // ONE LEFT HAND: the shield is one more part, and the left hand is the
    // one holding its grip -- not a second hand beside it.
    REQUIRE(guarded.parts.size() == bare.parts.size() + 1U);
    const ViewmodelPart* shield = shieldOf(guarded);
    REQUIRE(shield != nullptr);
    CHECK(shield->meshId == viewmodelShieldMeshId(ViewmodelShield::Buckler));
    REQUIRE(partOf(guarded, ViewmodelPartId::LeftFist) != nullptr);
    const Vec3 grip = placed(*shield, kViewmodelShieldGrip);
    const Vec3 held = partOf(guarded, ViewmodelPartId::LeftFist)->position;
    CHECK(std::fabs(held.x - grip.x) < 1e-4F);
    CHECK(std::fabs(held.y - grip.y) < 1e-4F);
    CHECK(std::fabs(held.z - grip.z) < 1e-4F);
    // CARRIED, AND SEEN: the shield sits at the lower left with its inner
    // face to the eye, and most of its rim is in the frame -- not a sliver
    // at the edge.
    for (const ViewmodelShield kindOf : {ViewmodelShield::Buckler, ViewmodelShield::RoundShield}) {
        for (const bool handsUp : {true, false}) {
            ViewmodelPose carry;
            carry.handsUp = handsUp;
            ViewmodelInstance h;
            poseViewmodel(h, ViewmodelKind::Mace, carry, Rgba8{}, kindOf);
            const ViewmodelPart* s = shieldOf(h);
            REQUIRE(s != nullptr);
            const Ndc middle = projected(s->position);
            CHECK(middle.x < -0.3F);
            CHECK(middle.y < -0.3F);
            // The inner face looks back at the eye (and turned in, so it
            // reads as a face, not an edge).
            const Vec3 inner = turnedBy(*s, Vec3{0.0F, 0.0F, 1.0F});
            const Vec3 toEye = Vec3{-s->position.x, -s->position.y, -s->position.z};
            const float facing = (inner.x * toEye.x + inner.y * toEye.y + inner.z * toEye.z) /
                                 std::sqrt(toEye.x * toEye.x + toEye.y * toEye.y + toEye.z * toEye.z);
            CHECK(facing > 0.45F);
            const float r = kindOf == ViewmodelShield::RoundShield ? 0.27F : 0.15F;
            int seen = 0;
            for (int a = 0; a < 16; ++a) {
                const float t = static_cast<float>(a) * 3.14159265358979323846F / 8.0F;
                const Ndc rim = projected(placed(*s, Vec3{r * std::cos(t), r * std::sin(t), 0.0F}));
                seen += (std::fabs(rim.x) < 1.0F && std::fabs(rim.y) < 1.0F) ? 1 : 0;
            }
            INFO("shield ", static_cast<int>(kindOf), " up ", handsUp, " rim points in frame ", seen);
            CHECK(seen >= 7);
        }
    }
    SceneDescription withShield;
    SceneDescription without;
    putViewmodelMeshes(withShield);
    putViewmodelMeshes(without);
    REQUIRE(withShield.findMesh(viewmodelShieldMeshId(ViewmodelShield::Buckler)) != nullptr);
    REQUIRE(withShield.findMesh(viewmodelShieldMeshId(ViewmodelShield::RoundShield)) != nullptr);
    CHECK(buildViewmodelShield(ViewmodelShield::None).vertexCount() == 0U);
    withShield.viewmodel = guarded;
    without.viewmodel = bare;
    CHECK(sceneHash(withShield) != sceneHash(without));
    // The block brings the shield up with the fist.
    ViewmodelPose blocking;
    blocking.state = ViewmodelState::Block;
    blocking.stateSteps = 6;
    ViewmodelInstance up;
    poseViewmodel(up, ViewmodelKind::Fists, blocking, Rgba8{}, ViewmodelShield::RoundShield);
    const ViewmodelPart* raisedShield = nullptr;
    for (const ViewmodelPart& part : up.parts) {
        if (isViewmodelShieldMeshId(part.meshId)) {
            raisedShield = &part;
        }
    }
    REQUIRE(raisedShield != nullptr);
    CHECK(raisedShield->position.y > shield->position.y);
    // UP ACROSS THE LEFT OF THE MIDDLE: the raised shield's middle is left of
    // the centre and about eye height, and it spans a good part of the frame.
    {
        const Ndc middle = projected(raisedShield->position);
        CHECK(middle.x < 0.0F);
        CHECK(middle.x > -0.7F);
        CHECK(std::fabs(middle.y) < 0.35F);
        const Ndc top = projected(placed(*raisedShield, Vec3{0.0F, 0.27F, 0.0F}));
        CHECK(top.y - middle.y > 0.5F);
    }

    // THROUGH THE ROOM'S OWN VERBS: a buckler worn shows; a maul then put
    // in the hand bares it (the sim's two-hand rule) and puts BOTH fists on
    // the haft, the left a hand's span up it from the right.
    sim::Tavern& room = session.tavern();
    REQUIRE(room.giveItem("buckler"));
    (void)room.wearItem(items.indexOf("buckler"));
    REQUIRE(room.kit().worn(sim::ItemSlot::OffHand) == items.indexOf("buckler"));
    ViewmodelInstance worn = viewmodelInstance(session);
    CHECK(worn.shield == static_cast<std::uint8_t>(ViewmodelShield::Buckler));
    CHECK(worn.kind == static_cast<std::uint8_t>(ViewmodelKind::Fists));
    REQUIRE(room.giveItem("maul"));
    (void)room.wearItem(items.indexOf("maul"));
    REQUIRE(room.kit().worn(sim::ItemSlot::Hand) == items.indexOf("maul"));
    CHECK(room.kit().worn(sim::ItemSlot::OffHand) == -1);
    worn = viewmodelInstance(session);
    CHECK(worn.kind == static_cast<std::uint8_t>(ViewmodelKind::Maul));
    CHECK(worn.shield == 0U);
    const ViewmodelPart* left = partOf(worn, ViewmodelPartId::LeftFist);
    const ViewmodelPart* right = partOf(worn, ViewmodelPartId::RightFist);
    REQUIRE(left != nullptr);
    REQUIRE(right != nullptr);
    const float dx = left->position.x - right->position.x;
    const float dy = left->position.y - right->position.y;
    const float dz = left->position.z - right->position.z;
    CHECK(std::sqrt(dx * dx + dy * dy + dz * dz) == doctest::Approx(0.24F).epsilon(0.01));
    CHECK(left->position.z < right->position.z);  // up the haft, away from the eye
    // Both hands close round the one haft: their grip axes are the same line.
    const Vec3 leftAxis = turnedBy(*left, Vec3{0.0F, 0.0F, -1.0F});
    const Vec3 rightAxis = turnedBy(*right, Vec3{0.0F, 0.0F, -1.0F});
    CHECK(leftAxis.x == doctest::Approx(rightAxis.x).epsilon(0.001));
    CHECK(leftAxis.y == doctest::Approx(rightAxis.y).epsilon(0.001));
    CHECK(leftAxis.z == doctest::Approx(rightAxis.z).epsilon(0.001));
    CHECK(dx == doctest::Approx(rightAxis.x * 0.24F).epsilon(0.01));
    // Carried at the right with the head up: the left hand above the right.
    CHECK(left->position.y > right->position.y);

    // EVERY KIND'S LEFT HAND, with and without each shield, in every state
    // and both stances: exactly one left hand, and with a shield exactly one
    // shield with that hand ON ITS GRIP (never a fist floating beside it); a
    // two-hander's left hand on the haft a span up from the right. And
    // NOTHING THE EYE SEES CROSSES THE NEAR PLANE: every edge of every part
    // that passes the hands' 0.05 near plane does so outside the picture,
    // and the held thing's far end is inside the frame at rest.
    SceneDescription meshes;
    putViewmodelMeshes(meshes);
    const float nearPlane = 0.05F;
    const float tanHalf = std::tan(kViewmodelFovyDegrees * 0.5F * 3.14159265358979323846F / 180.0F);
    for (std::size_t k = 0; k < kViewmodelKindCount; ++k) {
        const auto kind = static_cast<ViewmodelKind>(k);
        for (const ViewmodelShield with :
             {ViewmodelShield::None, ViewmodelShield::Buckler, ViewmodelShield::RoundShield}) {
            for (std::size_t st = 0; st < render::kViewmodelStateCount; ++st) {
                const auto state = static_cast<ViewmodelState>(static_cast<std::uint8_t>(st));
                for (const std::int32_t steps : {0, 4, 9, 16}) {
                    for (const bool handsUp : {true, false}) {
                        ViewmodelPose p;
                        p.state = state;
                        p.stateSteps = steps;
                        p.chargeSteps = state == ViewmodelState::ChargedHard ? kViewmodelHardHoldSteps : steps;
                        p.swingSeq = 1;
                        p.handsUp = handsUp;
                        ViewmodelDress gloved;
                        gloved.gloved = true;
                        ViewmodelInstance h;
                        poseViewmodel(h, kind, p, Rgba8{}, with, kViewmodelHardHoldSteps, gloved);
                        INFO(viewmodelKindName(kind), " shield ", static_cast<int>(with), " state ",
                             static_cast<int>(state), " steps ", steps, " up ", handsUp);
                        std::size_t lefts = 0;
                        std::size_t shields = 0;
                        for (const ViewmodelPart& part : h.parts) {
                            lefts += part.meshId == viewmodelMeshId(kind, ViewmodelPartId::LeftFist) ? 1U : 0U;
                            shields += isViewmodelShieldMeshId(part.meshId) ? 1U : 0U;
                        }
                        CHECK(lefts == 1U);
                        CHECK(shields == (with == ViewmodelShield::None ? 0U : 1U));
                        const ViewmodelPart* r = partOf(h, ViewmodelPartId::RightFist);
                        const ViewmodelPart* l = partOf(h, ViewmodelPartId::LeftFist);
                        REQUIRE(r != nullptr);
                        REQUIRE(l != nullptr);
                        if (const ViewmodelPart* s = shieldOf(h)) {
                            const Vec3 g = placed(*s, kViewmodelShieldGrip);
                            CHECK(std::fabs(l->position.x - g.x) + std::fabs(l->position.y - g.y) +
                                      std::fabs(l->position.z - g.z) < 1e-3F);
                        } else if (viewmodelTwoHanded(kind) && state != ViewmodelState::Cast) {
                            const float ex = l->position.x - r->position.x;
                            const float ey = l->position.y - r->position.y;
                            const float ez = l->position.z - r->position.z;
                            CHECK(std::sqrt(ex * ex + ey * ey + ez * ez) == doctest::Approx(0.24F).epsilon(0.01));
                        }
                        int cut = 0;
                        for (const ViewmodelPart& part : h.parts) {
                            const MeshData* mesh = meshes.findMesh(part.meshId);
                            REQUIRE(mesh != nullptr);
                            if (part.meshId == viewmodelMeshId(kind, ViewmodelPartId::LeftArm) ||
                                part.meshId == viewmodelMeshId(kind, ViewmodelPartId::RightArm)) {
                                // The sleeve's far end is never in the picture.
                                const Vec3 end = placed(part, Vec3{0.0F, 0.0F, 1.20F});
                                const Ndc at = projected(end);
                                CHECK((end.z > -nearPlane || std::fabs(at.x) > 1.0F || std::fabs(at.y) > 1.0F));
                            }
                            for (std::size_t t = 0; t + 2 < mesh->indices.size(); t += 3) {
                                Vec3 corner[3];
                                for (std::size_t c = 0; c < 3; ++c) {
                                    const std::size_t v = mesh->indices[t + c];
                                    corner[c] = placed(part, Vec3{mesh->positions[v * 3], mesh->positions[v * 3 + 1],
                                                                  mesh->positions[v * 3 + 2]});
                                    CHECK(corner[c].z > -4.0F);
                                }
                                for (std::size_t c = 0; c < 3; ++c) {
                                    const Vec3& a = corner[c];
                                    const Vec3& b = corner[(c + 1) % 3];
                                    if ((a.z + nearPlane) * (b.z + nearPlane) >= 0.0F) {
                                        continue;
                                    }
                                    const float f = (-nearPlane - a.z) / (b.z - a.z);
                                    const float x = a.x + (b.x - a.x) * f;
                                    const float y = a.y + (b.y - a.y) * f;
                                    const bool inPicture = std::fabs(y) < nearPlane * tanHalf * 1.2F &&
                                                           std::fabs(x) < nearPlane * tanHalf * 16.0F / 9.0F * 1.2F;
                                    cut += inPicture ? 1 : 0;
                                }
                            }
                        }
                        CHECK(cut == 0);
                        // THE RETICLE STAYS UNCOVERED while guarding and
                        // winding up -- a raised shield's right rim, a
                        // weapon across the frame, a fist -- so the face
                        // across the way is seen.
                        if (state == ViewmodelState::Block || state == ViewmodelState::Charging ||
                            state == ViewmodelState::ChargedHard) {
                            for (const Ndc at : {Ndc{0.0F, 0.0F}, Ndc{0.05F, 0.0F}, Ndc{-0.05F, 0.0F},
                                                 Ndc{0.0F, 0.09F}, Ndc{0.0F, -0.09F}}) {
                                CHECK_FALSE(covers(h, meshes, at));
                            }
                        }
                        // A TWO-HANDER WOUND UP keeps its head in the
                        // frame: up at the top right, over the shoulder.
                        if (viewmodelTwoHanded(kind) && state == ViewmodelState::ChargedHard) {
                            const ViewmodelPart* weapon = partOf(h, ViewmodelPartId::Weapon);
                            REQUIRE(weapon != nullptr);
                            const Ndc head = projected(placed(*weapon, Vec3{0.0F, 0.0F, -0.79F}));
                            CHECK(head.x > 0.4F);
                            CHECK(head.x < 0.95F);
                            CHECK(head.y > 0.3F);
                            CHECK(head.y < 0.95F);
                        }
                        // AT REST THE HELD THING READS WHOLE: its far end
                        // (the blade's point, the head) inside the frame.
                        const ViewmodelPart* weapon = partOf(h, ViewmodelPartId::Weapon);
                        if (weapon != nullptr && state == ViewmodelState::Idle) {
                            const MeshData* mesh = meshes.findMesh(weapon->meshId);
                            REQUIRE(mesh != nullptr);
                            const Ndc tip = projected(placed(*weapon, Vec3{0.0F, 0.0F, farEndOf(*mesh)}));
                            CHECK(std::fabs(tip.x) < 0.95F);
                            CHECK(std::fabs(tip.y) < 0.95F);
                            // And clear of the reticle: the far end is never
                            // on it, and the hand is in the right of the frame.
                            CHECK((std::fabs(tip.x) > 0.12F || std::fabs(tip.y) > 0.35F));
                            const Ndc hilt = projected(weapon->position);
                            CHECK(hilt.x > 0.2F);
                            CHECK(hilt.y > -1.0F);
                        }
                    }
                }
            }
        }
    }
    // THE BLOW LANDS ON THE RETICLE: through every armed swing, light and
    // hard, the business end travels onto the eye's line -- on the chest or
    // the face of whoever stands there -- and is nearest it at the end of
    // the swing's first third, not low under the subtitles.
    for (std::size_t k = 1; k < kViewmodelKindCount; ++k) {
        const auto kind = static_cast<ViewmodelKind>(k);
        for (const ViewmodelState state : {ViewmodelState::SwingLight, ViewmodelState::SwingHard}) {
            INFO(viewmodelKindName(kind), " state ", static_cast<int>(state));
            float nearest = 10.0F;
            std::int32_t nearestStep = -1;
            for (std::int32_t step = 0; step <= ViewmodelMachine::kSwingSteps; ++step) {
                ViewmodelPose p;
                p.state = state;
                p.stateSteps = step;
                p.swingSeq = 1;
                ViewmodelInstance h;
                poseViewmodel(h, kind, p, Rgba8{});
                const ViewmodelPart* weapon = partOf(h, ViewmodelPartId::Weapon);
                REQUIRE(weapon != nullptr);
                const MeshData* mesh = meshes.findMesh(weapon->meshId);
                REQUIRE(mesh != nullptr);
                // The business end: nine tenths of the way to the far end
                // (a blade's point, a head's middle).
                const Ndc end = projected(placed(*weapon, Vec3{0.0F, 0.0F, 0.9F * farEndOf(*mesh)}));
                const float off = std::sqrt(end.x * end.x + end.y * end.y);
                if (off < nearest) {
                    nearest = off;
                    nearestStep = step;
                }
            }
            CHECK(nearest < 0.15F);
            CHECK(nearestStep >= ViewmodelMachine::kSwingSteps / 4);
            CHECK(nearestStep <= ViewmodelMachine::kSwingSteps / 2);
        }
    }

    // The two-hander's wind-up fills at its own, longer hold: a charge the
    // one-handed hold calls full is not yet full in two hands.
    ViewmodelPose charging;
    charging.state = ViewmodelState::Charging;
    charging.chargeSteps = kViewmodelHardHoldSteps;
    const ViewmodelRigClip one = viewmodelRigClip(ViewmodelKind::Maul, charging);
    const ViewmodelRigClip two =
        viewmodelRigClip(ViewmodelKind::Maul, charging, room.playerHardHoldSteps());
    CHECK(room.playerHardHoldSteps() > kViewmodelHardHoldSteps);
    CHECK(one.frame == doctest::Approx(kViewmodelCockFrame));
    CHECK(two.frame < one.frame);
}

TEST_CASE("first-person arms rig trims clavicle, shoulder, and elbow-attachment bones near the eye") {
    CHECK(viewmodelBoneClippedNearEye("Clavicle_L"));
    CHECK(viewmodelBoneClippedNearEye("Clavicle_R"));
    CHECK(viewmodelBoneClippedNearEye("Shoulder_L"));
    CHECK(viewmodelBoneClippedNearEye("Shoulder_R"));
    CHECK(viewmodelBoneClippedNearEye("Shoulder_Attachment_L"));
    CHECK(viewmodelBoneClippedNearEye("Shoulder_Attachment_R"));
    CHECK(viewmodelBoneClippedNearEye("Elbow_Attachment_R"));

    CHECK_FALSE(viewmodelBoneClippedNearEye("Elbow_L"));
    CHECK_FALSE(viewmodelBoneClippedNearEye("Elbow_R"));
    CHECK_FALSE(viewmodelBoneClippedNearEye("Hand_L"));
    CHECK_FALSE(viewmodelBoneClippedNearEye("Hand_R"));
    CHECK_FALSE(viewmodelBoneClippedNearEye("Finger_01"));
    CHECK_FALSE(viewmodelBoneClippedNearEye("Thumb_01"));
    CHECK_FALSE(viewmodelBoneClippedNearEye("IndexFinger_01"));
}

TEST_CASE("Gabri's ember rides the left hand: a lantern under the fist, raised on a block") {
    // PHASE 15 (F3). The ember is the off hand's seat, not a new hand: one
    // mesh in the shield range, the left fist closed on its bail, and a block
    // brings it up toward the face -- shown to him.
    const MeshData lantern = buildViewmodelShield(ViewmodelShield::Lantern);
    CHECK(lantern.id == kViewmodelShieldMeshIdBase + 3U);
    CHECK(isViewmodelShieldMeshId(lantern.id));
    CHECK_FALSE(lantern.positions.empty());

    ViewmodelPose carry;
    ViewmodelInstance held;
    poseViewmodel(held, ViewmodelKind::Fists, carry, Rgba8{40, 40, 40, 255}, ViewmodelShield::Lantern);
    const ViewmodelPart* lamp = shieldOf(held);
    REQUIRE(lamp != nullptr);
    CHECK(lamp->meshId == lantern.id);
    CHECK(lamp->position.x < 0.0F);
    // It lights itself: not the dark standing tint the arms wear.
    CHECK(lamp->tint.r > 200U);

    ViewmodelPose block;
    block.state = ViewmodelState::Block;
    block.stateSteps = 30;
    ViewmodelInstance raised;
    poseViewmodel(raised, ViewmodelKind::Fists, block, Rgba8{40, 40, 40, 255}, ViewmodelShield::Lantern);
    REQUIRE(shieldOf(raised) != nullptr);
    CHECK(shieldOf(raised)->position.y > lamp->position.y);
}
