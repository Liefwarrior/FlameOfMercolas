// PHASE 15+ LANE M -- the local map's fog of war (sim/map_fog.hpp) and the
// session that lifts it: what a look reveals and where it stops, the save
// section that remembers it, the levels of the outfall kept apart.
#include <doctest/doctest.h>

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/render/map_view.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/map_fog.hpp"
#include "granadad/sim/save_bytes.hpp"
#include "granadad/sim/savefile.hpp"
#include "granadad/sim/tile_query.hpp"

using namespace granadad::render;
namespace sim = granadad::sim;
namespace content = granadad::content;

namespace {

const content::World& bakedDocks() {
    static content::World world =
        content::loadWorldFile(content::bakedMap(sim::docks::kWorldName));
    return world;
}

[[nodiscard]] SessionConfig fogConfig(int hour) {
    SessionConfig config;
    config.contentDir = content::contentDir();
    config.width = 640;
    config.height = 360;
    config.timeOfDay = hour * 3600;
    config.timeOfDayGiven = true;
    return config;
}

/// The look, restated on its own: from the eye, a Bresenham line to every
/// tile within sight; each tile the line passes is seen, and the first WALL
/// on it is seen and ends it. Returns the seen set, row-major over the box.
[[nodiscard]] std::vector<bool> restatedLook(const sim::TileQuery& tiles,
                                             const sim::MapFogLayer& layer, std::int32_t cx,
                                             std::int32_t cy, std::int32_t band,
                                             std::int32_t radius) {
    std::vector<bool> seen(static_cast<std::size_t>(layer.w) * static_cast<std::size_t>(layer.h),
                           false);
    const auto mark = [&](std::int32_t x, std::int32_t y) {
        if (layer.contains(x, y)) {
            seen[static_cast<std::size_t>(y - layer.y0) * static_cast<std::size_t>(layer.w) +
                 static_cast<std::size_t>(x - layer.x0)] = true;
        }
    };
    mark(cx, cy);
    for (std::int32_t ty = cy - radius; ty <= cy + radius; ++ty) {
        for (std::int32_t tx = cx - radius; tx <= cx + radius; ++tx) {
            const std::int32_t ddx = tx - cx;
            const std::int32_t ddy = ty - cy;
            if (ddx * ddx + ddy * ddy > radius * radius || !layer.contains(tx, ty)) {
                continue;
            }
            const std::int32_t adx = std::abs(ddx);
            const std::int32_t ady = std::abs(ddy);
            std::int32_t err = adx - ady;
            std::int32_t x = cx;
            std::int32_t y = cy;
            while (x != tx || y != ty) {
                const std::int32_t e2 = 2 * err;
                if (e2 > -ady) {
                    err -= ady;
                    x += ddx < 0 ? -1 : 1;
                }
                if (e2 < adx) {
                    err += adx;
                    y += ddy < 0 ? -1 : 1;
                }
                mark(x, y);
                if (tiles.form(x, y, band) == content::TileForm::Wall) {
                    break;
                }
            }
        }
    }
    return seen;
}

}  // namespace

TEST_CASE("a look reveals the ground round the body, never through a wall, never past sight") {
    const sim::TileQuery tiles(bakedDocks());
    sim::MapFog fog;
    const MapBounds b = mapContentBounds(tiles);
    sim::MapFogLayer& layer =
        fog.ensure(sim::docks::kWorldName, 0, b.minX, b.minY, b.tilesX(), b.tilesY());
    const std::int32_t cx = sim::docks::kSpawnTileX;
    const std::int32_t cy = sim::docks::kSpawnTileY;
    const std::int32_t band = sim::docks::kBandQuayside;
    const std::uint32_t rev0 = fog.revision();
    const std::int32_t fresh = fog.look(layer, tiles, cx, cy, band);
    CHECK(fresh > 0);
    CHECK(layer.seen == fresh);
    CHECK(fog.revision() != rev0);
    CHECK(layer.revealed(cx, cy));
    // Exactly the restated look's tiles: within sight, and never past the
    // first wall on a line -- and the walls do hide something in range.
    const std::vector<bool> expected =
        restatedLook(tiles, layer, cx, cy, band, sim::kMapFogSightTiles);
    int checked = 0;
    int hidden = 0;
    bool same = true;
    for (std::int32_t y = layer.y0; y < layer.y0 + layer.h; ++y) {
        for (std::int32_t x = layer.x0; x < layer.x0 + layer.w; ++x) {
            const bool want = expected[static_cast<std::size_t>(y - layer.y0) *
                                           static_cast<std::size_t>(layer.w) +
                                       static_cast<std::size_t>(x - layer.x0)];
            const bool got = layer.revealed(x, y);
            same = same && want == got;
            const std::int32_t ddx = x - cx;
            const std::int32_t ddy = y - cy;
            const bool inSight =
                ddx * ddx + ddy * ddy <= sim::kMapFogSightTiles * sim::kMapFogSightTiles;
            if (got) {
                CAPTURE(x);
                CAPTURE(y);
                CHECK(inSight);
                ++checked;
            } else if (inSight) {
                ++hidden;
            }
        }
    }
    CHECK(same);
    CHECK(hidden > 0);
    CHECK(checked == layer.seen);
    // The same look again sees nothing new, and says so without a revision.
    const std::uint32_t rev1 = fog.revision();
    CHECK(fog.look(layer, tiles, cx, cy, band) == 0);
    CHECK(fog.revision() == rev1);
}

TEST_CASE("the fog's save bytes round-trip, the same twice, and a bad one is refused whole") {
    const sim::TileQuery tiles(bakedDocks());
    sim::MapFog fog;
    const MapBounds b = mapContentBounds(tiles);
    sim::MapFogLayer& layer =
        fog.ensure(sim::docks::kWorldName, 0, b.minX, b.minY, b.tilesX(), b.tilesY());
    (void)fog.look(layer, tiles, sim::docks::kSpawnTileX, sim::docks::kSpawnTileY,
                   sim::docks::kBandQuayside);
    (void)fog.ensure("outfall_dungeon", 9, 30, 30, 90, 50);
    std::vector<std::uint8_t> bytes;
    fog.encodeSave(bytes);
    std::vector<std::uint8_t> again;
    fog.encodeSave(again);
    CHECK(bytes == again);

    sim::MapFog back;
    REQUIRE(back.decodeSave(bytes));
    REQUIRE(back.layers().size() == 2);
    CHECK(back.layers()[0].bits == fog.layers()[0].bits);
    CHECK(back.layers()[0].seen == fog.layers()[0].seen);
    std::vector<std::uint8_t> third;
    back.encodeSave(third);
    CHECK(third == bytes);

    // Truncated, a wrong head, a newer version: refused, and the fog it was
    // decoded into is untouched.
    sim::MapFog keep;
    REQUIRE(keep.decodeSave(bytes));
    std::vector<std::uint8_t> cut(bytes.begin(), bytes.end() - 3);
    CHECK_FALSE(keep.decodeSave(cut));
    std::vector<std::uint8_t> head = bytes;
    head[0] = 'X';
    CHECK_FALSE(keep.decodeSave(head));
    std::vector<std::uint8_t> newer = bytes;
    newer[2] = static_cast<std::uint8_t>(newer[2] + 1U);
    CHECK_FALSE(keep.decodeSave(newer));
    CHECK(keep.layers().size() == 2);
    CHECK(keep.layers()[0].seen == fog.layers()[0].seen);
}

TEST_CASE("walking lifts the fog, and the save remembers it (FOGM)") {
    Session session(fogConfig(10));
    session.stepMany(sim::MoveInput{}, 2);
    const sim::MapFogLayer* here = session.mapFogHere();
    REQUIRE(here != nullptr);
    const std::int32_t seenStill = here->seen;
    CHECK(seenStill > 0);
    sim::MoveInput forward;
    forward.forward = 1;
    session.stepMany(forward, 240);
    here = session.mapFogHere();
    REQUIRE(here != nullptr);
    CHECK(here->seen > seenStill);
    const std::int32_t walked = here->seen;

    const std::vector<std::uint8_t> saved = session.encodeSave(0);
    const sim::SaveDecodeResult file = sim::decodeSaveFile(saved);
    REQUIRE(file.ok());
    CHECK(file.find("FOGM") != nullptr);
    std::string problem;
    std::unique_ptr<Session> loaded = Session::loadSave(fogConfig(10), saved, &problem);
    REQUIRE(loaded != nullptr);
    const sim::MapFogLayer* back = loaded->mapFogHere();
    REQUIRE(back != nullptr);
    CHECK(back->seen == walked);
    CHECK(back->bits == here->bits);
    // The map's memory isn't the sim: the loaded run hashes as the saved one.
    CHECK(loaded->simHash() == session.simHash());

    // A FOGM section that doesn't read is a malformed save, never half a map.
    std::vector<sim::SaveSection> sections = file.sections;
    for (sim::SaveSection& one : sections) {
        if (one.tag == sim::saveTag("FOGM")) {
            one.bytes.resize(one.bytes.size() / 2);
        }
    }
    const std::vector<std::uint8_t> bad = sim::encodeSaveFile(file.header, sections);
    problem.clear();
    CHECK(Session::loadSave(fogConfig(10), bad, &problem) == nullptr);
    CHECK(problem == "SAVE IS MALFORMED");
}

TEST_CASE("under the ward each level keeps its own fog") {
    SessionConfig config = fogConfig(22);
    config.world = "outfall_dungeon";
    Session session(config);
    REQUIRE(session.inOutfallDungeon());
    session.stepMany(sim::MoveInput{}, 2);
    const std::int32_t band = session.body().band();
    CHECK(session.mapFog().layer("outfall_dungeon", band) != nullptr);
    const std::int32_t other = band == sim::outfall::kLevel1Band ? sim::outfall::kLevel2Band
                                                                 : sim::outfall::kLevel1Band;
    CHECK(session.mapFog().layer("outfall_dungeon", other) == nullptr);
    // The local map shows this level, its rooms named where you've seen them.
    session.toggleDistrictMap();
    const LocalMapState local = session.localMapState();
    CHECK(local.band == band);
    CHECK(local.title == "THE OUTFALL");
    CHECK_FALSE(local.marks.empty());
    // SEEN is the share of this floor's ground you've revealed, counted here
    // by hand off the same layer: two steps in, some of it and not all.
    REQUIRE(local.fog != nullptr);
    const sim::MapFogLayer& layer = *local.fog;
    std::int64_t ground = 0;
    std::int64_t seen = 0;
    for (std::int32_t y = layer.y0; y < layer.y0 + layer.h; ++y) {
        for (std::int32_t x = layer.x0; x < layer.x0 + layer.w; ++x) {
            if (mapCellAt(session.tiles(), x, y, band) == MapCell::Void) {
                continue;
            }
            ++ground;
            seen += layer.revealed(x, y) ? 1 : 0;
        }
    }
    REQUIRE(ground > 0);
    MESSAGE("seen " << seen << " of " << ground << " cells: " << local.exploredPercent << "%");
    CHECK(seen > 0);
    CHECK(seen < ground);
    CHECK(local.exploredPercent == static_cast<std::int32_t>(seen * 100 / ground));
    CHECK(local.exploredPercent > 0);
    CHECK(local.exploredPercent < 100);
}
