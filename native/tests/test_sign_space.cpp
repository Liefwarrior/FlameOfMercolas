// AUDIT ROUND 5: A PLACE IS NAMED ONLY IN ITS OWN SPACE.
//
// In the Parlour, mid-duel, "THE LONG QUAY" hung in a box over the bar: the
// street's sign table was projected off the body's dungeon tiles, which share
// their numbers with the street's, so a quay post a few tiles off in the
// wrong world drew through the rock. The street's signs name nothing under
// the ward, and nothing under the ward is named on the street. Read off the
// drawn frame (TextProbe), the way a player sees it, from every room, the
// grate, the stair and the boathouse floor, looking all four ways.

#include <doctest/doctest.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/docks_signs.hpp"
#include "granadad/sim/dungeon.hpp"

using namespace granadad;

namespace {

[[nodiscard]] std::string upper(std::string_view text) {
    std::string out(text);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return out;
}

/// Every word the frame draws, upper-cased.
[[nodiscard]] std::vector<std::string> wordsOnFrame(const render::Session& session) {
    render::Framebuffer frame(1280, 720);
    render::TextProbe probe;
    render::setTextProbe(&probe);
    session.drawFrame(frame);
    render::setTextProbe(nullptr);
    std::vector<std::string> out;
    out.reserve(probe.runs.size());
    for (const render::TextProbe::Run& run : probe.runs) {
        out.push_back(upper(run.text));
    }
    return out;
}

[[nodiscard]] std::vector<std::string> streetSignNames() {
    std::vector<std::string> out;
    for (const sim::docks::Sign& sign : sim::docks::kSigns) {
        out.push_back(upper(sim::docks::resolveSignLabel(sign).text));
    }
    return out;
}

struct Spot {
    std::int32_t x;
    std::int32_t y;
    std::int32_t band;
};

constexpr sim::Angle kFacings[] = {sim::kFacingNorth, sim::kFacingEast, sim::kFacingSouth,
                                   sim::kFacingWest};

}  // namespace

TEST_CASE("no street sign is named under the ward: every room, the grate's foot, the stair, "
          "the Parlour") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "outfall_dungeon";
    render::Session session(cfg);
    const sim::OutfallDungeonRaws raws = sim::OutfallDungeonRaws::load(cfg.contentDir);
    REQUIRE_FALSE(raws.rooms().empty());

    std::vector<Spot> spots;
    for (const sim::DungeonRoomDef& room : raws.rooms()) {
        spots.push_back(Spot{(room.x0 + room.x1) / 2, (room.y0 + room.y1) / 2, room.band});
    }
    namespace outfall = sim::outfall;
    spots.push_back(Spot{outfall::kEntryTileX, outfall::kEntryTileY, outfall::kLevel1Band});
    spots.push_back(Spot{outfall::kStairTileX, outfall::kStairTileY, outfall::kLevel1Band});
    spots.push_back(Spot{outfall::kExitTileX, outfall::kExitTileY, outfall::kLevel2Band});
    // The round-5 frame: the duel's own stand, a tile east of him, west.
    spots.push_back(Spot{outfall::kThinFellowX + 1, outfall::kThinFellowY, outfall::kLevel2Band});

    const std::vector<std::string> street = streetSignNames();
    for (const Spot& at : spots) {
        session.placeBodyAt(at.x, at.y, at.band);
        for (const sim::Angle yaw : kFacings) {
            session.body().setYaw(yaw);
            for (const std::string& word : wordsOnFrame(session)) {
                INFO("under the ward at ", at.x, ",", at.y, " band ", at.band, " yaw ", yaw);
                CHECK(std::find(street.begin(), street.end(), word) == street.end());
            }
        }
    }
}

TEST_CASE("no room under the ward is named on the street: the Tarwalk, the grate, the boathouse "
          "floor") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.timeOfDay = 16 * 3600;
    render::Session session(cfg);
    const sim::OutfallDungeonRaws raws = sim::OutfallDungeonRaws::load(cfg.contentDir);
    std::vector<std::string> rooms;
    for (const sim::DungeonRoomDef& room : raws.rooms()) {
        rooms.push_back(upper(room.name));
    }
    REQUIRE_FALSE(rooms.empty());
    const std::vector<std::string> street = streetSignNames();

    std::vector<Spot> spots;
    for (const sim::docks::Sign& sign : sim::docks::kSigns) {
        if (sign.kind == sim::docks::SignKind::Way && std::string_view{sign.place} == "Tarwalk") {
            spots.push_back(Spot{(sign.x0 + sign.x1) / 2, (sign.y0 + sign.y1) / 2, sign.band});
        }
    }
    REQUIRE_FALSE(spots.empty());
    namespace outfall = sim::outfall;
    spots.push_back(Spot{outfall::kSurfaceOutfallX, outfall::kSurfaceOutfallY,
                         sim::docks::kBandQuayside});
    spots.push_back(Spot{outfall::kMerleFloorX, outfall::kMerleFloorY, outfall::kMerleFloorBand});

    int streetNamesSeen = 0;  // the probe can see a sign at all
    for (const Spot& at : spots) {
        session.placeBodyAt(at.x, at.y, at.band);
        for (const sim::Angle yaw : kFacings) {
            session.body().setYaw(yaw);
            for (const std::string& word : wordsOnFrame(session)) {
                INFO("on the street at ", at.x, ",", at.y, " band ", at.band, " yaw ", yaw, ": ",
                     word);
                CHECK(std::find(rooms.begin(), rooms.end(), word) == rooms.end());
                if (std::find(street.begin(), street.end(), word) != street.end()) {
                    ++streetNamesSeen;
                }
            }
        }
    }
    CHECK(streetNamesSeen > 0);
}
