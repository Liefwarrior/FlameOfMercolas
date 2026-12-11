// P15+ STAGE: THE TALK VIEW. Round 5's director talked to Petra's back with
// heads cut by the top band. When a talk opens the eye eases onto the one
// speaking and eases back when it closes -- a render-side offset, so the
// body's own yaw and pitch (hashed) never move.

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/render3d/actor_instances.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/tavern.hpp"

using namespace granadad;
namespace gull = granadad::sim::gull;

namespace {

float wrapped(float a) { return std::remainder(a, 6.2831853F); }

}  // namespace

TEST_CASE("a talk eases the eye onto the speaker and back, and the body never turns") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 20 * 3600;
    render::Session session(config);
    session.placeBodyAt(gull::kBartenderX, gull::kBartenderY + 1, gull::kGroundBand);
    // Looking a little off him, so the ease has somewhere to go.
    session.body().setYaw(sim::kFacingNorth + sim::angle_from_degrees(20));
    session.stepMany(sim::MoveInput{}, sim::kStepsPerSecond);
    const sim::Angle bodyYaw = session.body().yaw();
    const auto bodyPitch = session.body().pitch();
    const float restYaw = session.camera().yaw;

    session.interact();
    REQUIRE(session.talking());
    const sim::Actor* who = session.tavern().actorById(session.tavern().talkingTo());
    REQUIRE(who != nullptr);
    session.stepMany(sim::MoveInput{}, sim::kStepsPerSecond);

    const render::Camera eye = session.camera();
    const float sx = static_cast<float>(who->x()) / 256.0F;
    const float sy = static_cast<float>(who->y()) / 256.0F;
    const float toSpeaker = std::atan2(sx - eye.x, -(sy - eye.y));
    CHECK(std::fabs(wrapped(eye.yaw - toSpeaker)) < 0.02F);
    // Their head is above the middle of the frame: the eye looks a touch
    // under it, so it sits in the upper middle, not on the top band.
    const float dist = std::hypot(sx - eye.x, sy - eye.y);
    const float headAngle =
        std::atan2(render::bandSurface(who->band()) + 1.62F - eye.z, dist);
    CHECK(eye.pitch < headAngle);
    CHECK(eye.pitch > headAngle - 0.35F);
    // And the body itself never moved.
    CHECK(session.body().yaw() == bodyYaw);
    CHECK(session.body().pitch() == bodyPitch);

    session.closeConversation();
    REQUIRE_FALSE(session.talking());
    session.stepMany(sim::MoveInput{}, sim::kStepsPerSecond);
    CHECK(std::fabs(wrapped(session.camera().yaw - restYaw)) < 1e-4F);
    CHECK(session.body().yaw() == bodyYaw);
}

TEST_CASE("a street talk frames the speaker too, and they face you (round 5's Cadge, talked to from behind)") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    render::Session session(config);
    session.stepMany(sim::MoveInput{}, 4);
    // Come at each of the first street bodies that'll talk FROM BEHIND them:
    // the sim leaves them facing their own way, the render turns them.
    int tried = 0;
    for (const sim::WardActor& who : session.people().actors()) {
        if (tried >= 3) {
            break;
        }
        const std::int32_t bx = who.x;
        const std::int32_t by = who.y + 1;
        if (!session.tiles().walkable(bx, by, who.band) || session.tiles().solid(bx, by, who.band)) {
            continue;
        }
        session.closeConversation();
        session.placeBodyAt(bx, by, who.band);
        session.body().setYaw(sim::kFacingNorth);
        session.interact();
        if (!session.talking() || session.wardTalkingTo() != who.id) {
            continue;
        }
        ++tried;
        session.stepMany(sim::MoveInput{}, sim::kStepsPerSecond);
        const render::Camera eye = session.camera();
        const float sx = static_cast<float>(who.x) + 0.5F;
        const float sy = static_cast<float>(who.y) + 0.5F;
        CHECK(std::fabs(wrapped(eye.yaw - std::atan2(sx - eye.x, -(sy - eye.y)))) < 0.05F);
        // Their drawn body is square to the eye, whatever the sim's facing.
        const std::vector<render3d::ActorInstance> drawn = render3d::actorInstances(session, eye);
        const render3d::ActorInstance* them = nullptr;
        float best = 0.75F;
        for (const render3d::ActorInstance& body : drawn) {
            const float d = std::hypot(body.instance.position.x - sx, body.instance.position.z - sy);
            if (d < best) {
                best = d;
                them = &body;
            }
        }
        REQUIRE(them != nullptr);
        const float tx = them->instance.position.x;
        const float ty = them->instance.position.z;
        CHECK(std::fabs(wrapped(them->instance.yaw - std::atan2(eye.x - tx, -(eye.y - ty)))) < 0.05F);
    }
    CHECK(tried > 0);
}
