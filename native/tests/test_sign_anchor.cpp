// P15+ STAGE: A NAME IS ON SOMETHING.
//
// Round 5's director still found a boxed TARWALK hanging at head height in
// the middle of the street (08, 16, 19 and 22) and THE LONG PIERS floating
// over the harbour. A way marker is a point on a street with nothing built
// there, so a street's name is the compass readout's and never a plate in
// the air; a door's name goes flat on the wall beside its anchor. These pin
// both halves over the whole sign table, off the shipped tiles: every name
// the world can draw has a wall under it, and it's never drawn from behind
// that wall or through another one.

#include <doctest/doctest.h>

#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <string_view>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/signage_renderer.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/docks_signs.hpp"

using namespace granadad;
namespace docks = granadad::sim::docks;

namespace {

render::SessionConfig docksAt16() {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = docks::kWorldName;
    cfg.timeOfDay = 16 * 3600;
    cfg.width = 320;
    cfg.height = 180;
    return cfg;
}

constexpr float kEyeHeight = 1.6F;

}  // namespace

TEST_CASE("every street name the world can draw is nailed to a wall; a way sign never hangs") {
    render::Session session(docksAt16());
    const sim::TileQuery& tiles = session.tiles();
    const auto solidAt = [&tiles](int x, int y, int band) { return tiles.solid(x, y, band); };

    int mounted = 0;
    for (const docks::Sign& sign : docks::kSigns) {
        INFO("sign ", sign.id);
        const render::SignMount mount = render::signMount(sign, solidAt);
        if (sign.kind == docks::SignKind::Way) {
            CHECK_FALSE(mount.mounted);
            continue;
        }
        if (!mount.mounted) {
            continue;  // nothing beside the anchor to carry it: not drawn
        }
        ++mounted;
        // What carries it is a wall -- the cell behind the face, or the
        // jamb of the door it's over, in the same wall line a step or two
        // along -- the cell in front of the face is open, and the name sits
        // a hair proud of the face.
        CHECK(tiles.solid(mount.wallX, mount.wallY, sign.band));
        const int behindX = mount.wallX - mount.cellX;
        const int behindY = mount.wallY - mount.cellY;
        CHECK(behindX * static_cast<int>(mount.normalX) + behindY * static_cast<int>(mount.normalY) == 0);
        CHECK(std::abs(behindX) + std::abs(behindY) <= 2);
        const float openX = static_cast<float>(mount.cellX) + 0.5F + mount.normalX;
        const float openY = static_cast<float>(mount.cellY) + 0.5F + mount.normalY;
        CHECK_FALSE(tiles.solid(static_cast<int>(std::floor(openX)),
                                static_cast<int>(std::floor(openY)), sign.band));
        const float faceX = static_cast<float>(mount.cellX) + 0.5F + mount.normalX * 0.5F;
        const float faceY = static_cast<float>(mount.cellY) + 0.5F + mount.normalY * 0.5F;
        const float offFace = (mount.x - faceX) * mount.normalX + (mount.y - faceY) * mount.normalY;
        CHECK(offFace > 0.0F);
        CHECK(offFace < 0.15F);
        // Along the face: over its own cell, or the opening it's centred on.
        const float along = std::fabs((mount.x - faceX) * mount.normalY - (mount.y - faceY) * mount.normalX);
        CHECK(along <= 1.5F);
        // At lintel height on its own storey, not in the sky.
        CHECK(mount.z > render::bandSurface(sign.band) + 1.8F);
        CHECK(mount.z < render::bandSurface(sign.band) + 2.9F);
    }
    // The doors are still named: this isn't "draw nothing and pass".
    CHECK(mounted >= 30);
}

TEST_CASE("a name is never drawn from behind its wall or through another one") {
    render::Session session(docksAt16());
    const sim::TileQuery& tiles = session.tiles();
    const auto solidAt = [&tiles](int x, int y, int band) { return tiles.solid(x, y, band); };

    int drawnSeen = 0;
    int hiddenSeen = 0;
    for (const docks::Sign& sign : docks::kSigns) {
        const render::SignMount mount = render::signMount(sign, solidAt);
        if (!mount.mounted) {
            continue;
        }
        const std::string label{docks::resolveSignLabel(sign).text};
        // A ring of eyes round the name, near and far, all eight ways, each
        // looking straight at it.
        for (const float radius : {2.5F, 5.0F, 9.0F}) {
            for (int k = 0; k < 8; ++k) {
                const float a = static_cast<float>(k) * 0.78539816F;
                const float ex = mount.x + std::cos(a) * radius;
                const float ey = mount.y + std::sin(a) * radius;
                const int eyeTileX = static_cast<int>(std::floor(ex));
                const int eyeTileY = static_cast<int>(std::floor(ey));
                if (!tiles.inBounds(eyeTileX, eyeTileY, sign.band) ||
                    tiles.solid(eyeTileX, eyeTileY, sign.band)) {
                    continue;  // no eye stands in a wall
                }
                render::Camera camera;
                camera.x = ex;
                camera.y = ey;
                camera.z = render::bandSurface(sign.band) + kEyeHeight;
                camera.yaw = std::atan2(mount.x - ex, -(mount.y - ey));
                camera.hfovTan = 1.0F;

                const auto toQ8 = [](float v) { return static_cast<std::int32_t>(std::lround(v * 256.0F)); };
                render::SignageSettings settings;
                settings.eyeBand = sign.band;
                settings.solidAt = solidAt;
                settings.sightClear = [&tiles, &camera, &toQ8](float x, float y, int band) {
                    return render::cameraSightClear(tiles, toQ8(camera.x), toQ8(camera.y), toQ8(x),
                                                    toQ8(y), band, false);
                };
                render::Framebuffer frame(640, 360);
                frame.clearTransparent();
                render::TextProbe probe;
                render::setTextProbe(&probe);
                render::drawSignage(frame, camera, settings);
                render::setTextProbe(nullptr);
                bool drawn = false;
                for (const render::TextProbe::Run& run : probe.runs) {
                    drawn = drawn || run.text == label;
                }
                const bool inFront =
                    (ex - mount.x) * mount.normalX + (ey - mount.y) * mount.normalY > 0.0F;
                const bool clear = render::cameraSightClear(tiles, toQ8(ex), toQ8(ey), toQ8(mount.x),
                                                            toQ8(mount.y), sign.band, false);
                INFO(sign.id, " eye ", ex, ",", ey, " band ", sign.band);
                if (drawn) {
                    ++drawnSeen;
                    CHECK(inFront);
                    CHECK(clear);
                } else if (!inFront || !clear) {
                    ++hiddenSeen;
                }
            }
        }
    }
    CHECK(drawnSeen > 0);
    CHECK(hiddenSeen > 0);
}

TEST_CASE("the director's ghost: no street name hangs over the Tarwalk at 08, 16, 19 or 22") {
    // The frames that caught it: the Tarwalk's own posts, looking all four
    // ways, at each hour. No way sign's name is drawn by the world.
    for (const int hour : {8, 16, 19, 22}) {
        render::SessionConfig cfg = docksAt16();
        cfg.timeOfDay = hour * 3600;
        cfg.hud = false;
        render::Session session(cfg);
        for (const docks::Sign& sign : docks::kSigns) {
            if (sign.kind != docks::SignKind::Way) {
                continue;
            }
            const std::string_view wayName = docks::resolveSignLabel(sign).text;
            session.placeBodyAt((sign.x0 + sign.x1) / 2, (sign.y0 + sign.y1) / 2, sign.band);
            for (const sim::Angle yaw : {sim::kFacingNorth, sim::kFacingEast, sim::kFacingSouth,
                                         sim::kFacingWest}) {
                session.body().setYaw(yaw);
                render::Framebuffer frame(640, 360);
                render::TextProbe probe;
                render::setTextProbe(&probe);
                session.drawFrame(frame);
                render::setTextProbe(nullptr);
                for (const render::TextProbe::Run& run : probe.runs) {
                    INFO(hour, ":00 at ", sign.id, " yaw ", yaw);
                    CHECK(run.text != wayName);
                }
            }
        }
    }
}

