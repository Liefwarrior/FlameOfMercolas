// P15+ STAGE: THE EYE NEVER SITS IN A WALL. Round 5 spent twenty seconds
// nose to the Gull's plaster (c11), woke facing a corner by the Parlour
// basin (c18), and round 4 had the lens inside the Grate Arm's bars. The
// lens the 3D frame is drawn from (clearEyeOfWalls) is kept off every
// blocked tile -- walls, bars, a shut door, a pit's lip -- from every spot
// a body can stand and every way it can face. Render-only: the body stands
// where the sim put it.

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render3d/actor_instances.hpp"
#include "granadad/sim/docks.hpp"

using namespace granadad;

namespace {

/// How far the point is from the unit tile (x, y), 0 inside it.
float toTile(float px, float py, std::int32_t x, std::int32_t y) {
    const float dx = std::max({static_cast<float>(x) - px, 0.0F, px - static_cast<float>(x + 1)});
    const float dy = std::max({static_cast<float>(y) - py, 0.0F, py - static_cast<float>(y + 1)});
    return std::sqrt(dx * dx + dy * dy);
}

struct Sweep {
    long samples = 0;
    long inside = 0;
    long tooNear = 0;
    std::string first;
};

/// Every walkable, open tile on `band`: its middle, its four edges and its
/// four corners (a hair inside), at eight facings.
void sweepBand(const sim::TileQuery& tiles, std::int32_t band, Sweep& out) {
    const auto blocked = [&](std::int32_t x, std::int32_t y) {
        return !tiles.inBounds(x, y, band) || tiles.solid(x, y, band) || !tiles.walkable(x, y, band);
    };
    constexpr float kSpots[3] = {0.02F, 0.5F, 0.98F};
    // A hair under the clearance: float noise, not a wall in the lens.
    constexpr float kNear = render3d::kEyeWallClearance - 0.002F;
    for (std::int32_t y = 0; y < tiles.sizeY(); ++y) {
        for (std::int32_t x = 0; x < tiles.sizeX(); ++x) {
            if (blocked(x, y)) {
                continue;
            }
            for (const float sy : kSpots) {
                for (const float sx : kSpots) {
                    for (int facing = 0; facing < 8; ++facing) {
                        render::Camera eye;
                        eye.x = static_cast<float>(x) + sx;
                        eye.y = static_cast<float>(y) + sy;
                        eye.z = static_cast<float>(band) * 3.0F + 1.6F;
                        eye.yaw = static_cast<float>(facing) * 0.78539816F;
                        const render::Camera lens = render3d::clearEyeOfWalls(eye, tiles, band);
                        ++out.samples;
                        const auto lx = static_cast<std::int32_t>(std::floor(lens.x));
                        const auto ly = static_cast<std::int32_t>(std::floor(lens.y));
                        bool bad = false;
                        if (blocked(lx, ly)) {
                            ++out.inside;
                            bad = true;
                        } else {
                            for (std::int32_t dy = -1; dy <= 1 && !bad; ++dy) {
                                for (std::int32_t dx = -1; dx <= 1 && !bad; ++dx) {
                                    if (blocked(lx + dx, ly + dy) && toTile(lens.x, lens.y, lx + dx, ly + dy) < kNear) {
                                        ++out.tooNear;
                                        bad = true;
                                    }
                                }
                            }
                        }
                        if (bad && out.first.empty()) {
                            out.first = std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(band) +
                                        " facing " + std::to_string(facing * 45);
                        }
                    }
                }
            }
        }
    }
}

void sweepWorld(const char* world, std::int32_t bandLo, std::int32_t bandHi) {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.world = world;
    config.timeOfDay = 12 * 3600;
    render::Session session(config);
    const sim::TileQuery& tiles = session.tiles();
    Sweep sweep;
    for (std::int32_t band = std::max(0, bandLo); band <= std::min(bandHi, tiles.sizeZ() - 1); ++band) {
        sweepBand(tiles, band, sweep);
    }
    INFO(world << ": " << sweep.samples << " lenses, " << sweep.inside << " in a blocked tile, " << sweep.tooNear
                << " too near one; first " << sweep.first);
    CHECK(sweep.samples > 10000);
    CHECK(sweep.inside == 0);
    CHECK(sweep.tooNear == 0);
}

}  // namespace

TEST_CASE("the lens is never inside or against a wall, a door or the bars on the street") {
    sweepWorld(sim::docks::kWorldName, 0, 64);
}

TEST_CASE("the lens is never inside or against a wall or the bars under the ward") {
    sweepWorld("outfall_dungeon", 0, 64);
}

TEST_CASE("nose to a wall, the lens eases back to hold the wall's foot and its neighbours") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.world = sim::docks::kWorldName;
    render::Session session(config);
    const sim::TileQuery& tiles = session.tiles();
    // Find an open street tile with a wall straight north of it and open
    // floor south of it, and stand at its north edge looking at the wall.
    const std::int32_t band = session.body().band();
    bool found = false;
    for (std::int32_t y = 2; y + 2 < tiles.sizeY() && !found; ++y) {
        for (std::int32_t x = 2; x + 2 < tiles.sizeX() && !found; ++x) {
            const auto open = [&](std::int32_t cx, std::int32_t cy) {
                return tiles.walkable(cx, cy, band) && !tiles.solid(cx, cy, band);
            };
            if (!open(x, y) || !open(x, y + 1) || !open(x - 1, y + 1) || !open(x + 1, y + 1) ||
                !tiles.solid(x, y - 1, band)) {
                continue;
            }
            found = true;
            render::Camera eye;
            eye.x = static_cast<float>(x) + 0.5F;
            eye.y = static_cast<float>(y) + 0.3F;
            eye.yaw = 0.0F;  // north, at the wall
            const render::Camera lens = render3d::clearEyeOfWalls(eye, tiles, band);
            // Back off it, along the look, by more than the bare clearance.
            CHECK(lens.y - static_cast<float>(y) > render3d::kEyeWallClearance + 0.1F);
            CHECK(std::fabs(lens.x - eye.x) < 1e-4F);
        }
    }
    CHECK(found);
}
