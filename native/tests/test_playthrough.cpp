// PHASE 15 (Lane C) -- SCRIPTED PLAYTHROUGH AND BAND-18 Z-AWARE WALKING TEST.
//
// 1. Proves the full `--playthrough` loop end to end (creation -> explore/talk
//    -> trade/equip -> fight/cast/rest -> mid-run save & reload into a fresh
//    Session with identical simHash -> Outfall Dungeon -> Thin Fellow ->
//    Merle + Ring of Illusion -> Epilogue -> Credits -> Continue) and that
//    two independent runs agree bit for bit.
// 2. Proves the two band-18 leads (`branns-grayledger` at 60,103,18 and
//    `tarry-jek` at 164,50,18) are reachable ON FOOT from the Tarwalk spawn
//    via a real z-aware 3D walk (band 19 -> band 18 through standable 1-band
//    steps, zero teleporting), and readable via `Session::examine()`.

#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <cstdint>
#include <map>
#include <queue>
#include <string>
#include <tuple>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/render/character_build.hpp"
#include "granadad/render/playthrough.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/tile_query.hpp"

namespace {

using namespace granadad;

using TilePos = std::tuple<std::int32_t, std::int32_t, std::int32_t>;

[[nodiscard]] std::vector<TilePos> findZPath(const sim::TileQuery& tiles, TilePos start,
                                             std::int32_t goalX, std::int32_t goalY,
                                             std::int32_t goalBand, std::int32_t lookRadius) {
    const auto nearGoal = [&](const TilePos& p) {
        const auto [x, y, b] = p;
        if (b != goalBand) {
            return false;
        }
        const std::int32_t dx = x - goalX;
        const std::int32_t dy = y - goalY;
        return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= lookRadius;
    };

    std::map<TilePos, TilePos> parent;
    std::queue<TilePos> q;
    parent[start] = start;
    q.push(start);

    const std::int32_t dx[4] = {1, -1, 0, 0};
    const std::int32_t dy[4] = {0, 0, 1, -1};

    TilePos found = start;
    bool hit = nearGoal(start);

    while (!q.empty() && !hit) {
        const TilePos cur = q.front();
        q.pop();
        const auto [x, y, b] = cur;

        for (int i = 0; i < 4; ++i) {
            const std::int32_t nx = x + dx[i];
            const std::int32_t ny = y + dy[i];
            // Same band, 1-band step-down (drop off ledge/ramp), or 1-band auto-climb.
            for (const std::int32_t nb : {b, b - 1, b + 1}) {
                if (nb < sim::docks::kLandingFloor || nb > sim::docks::kBandUpper + 1) {
                    continue;
                }
                if (!tiles.standable(nx, ny, nb)) {
                    continue;
                }
                // Stepping down requires open air at the current band above the drop tile.
                if (nb == b - 1 && tiles.solid(nx, ny, b)) {
                    continue;
                }
                // Climbing up requires open headroom at the target band.
                if (nb == b + 1 && tiles.solid(x, y, b + 1)) {
                    continue;
                }
                const TilePos next{nx, ny, nb};
                if (parent.find(next) == parent.end()) {
                    parent[next] = cur;
                    if (nearGoal(next)) {
                        found = next;
                        hit = true;
                        break;
                    }
                    q.push(next);
                }
            }
            if (hit) {
                break;
            }
        }
    }

    if (!hit) {
        return {};
    }
    std::vector<TilePos> path;
    for (TilePos cur = found; cur != start; cur = parent[cur]) {
        path.push_back(cur);
    }
    path.push_back(start);
    std::reverse(path.begin(), path.end());
    return path;
}

[[nodiscard]] bool walkPathOnFoot(render::Session& session, const std::vector<TilePos>& path) {
    for (std::size_t i = 1; i < path.size(); ++i) {
        const auto [gx, gy, gb] = path[i];
        const std::int32_t targetXQ8 = gx * sim::kSubOne + sim::kSubHalf;
        const std::int32_t targetYQ8 = gy * sim::kSubOne + sim::kSubHalf;

        bool reached = false;
        bool triedVertical = false;
        for (int step = 0; step < 120; ++step) {
            const std::int32_t bx = session.body().tileX();
            const std::int32_t by = session.body().tileY();
            const std::int32_t bb = session.body().band();
            if (bx == gx && by == gy && bb == gb) {
                reached = true;
                break;
            }
            const std::int32_t dxQ8 = targetXQ8 - session.body().x();
            const std::int32_t dyQ8 = targetYQ8 - session.body().y();
            const double rad = std::atan2(static_cast<double>(dxQ8), static_cast<double>(-dyQ8));
            const std::int32_t yaw =
                static_cast<std::int32_t>(std::lround(rad * 32768.0 / 3.14159265358979323846)) &
                0xFFFF;
            session.body().setYaw(yaw);
            if (!triedVertical && step >= 12) {
                if (gb == bb - 1) {
                    session.dropDown();
                    triedVertical = true;
                } else if (gb == bb + 1) {
                    session.climb();
                    triedVertical = true;
                }
            }
            sim::MoveInput move;
            move.forward = 1;
            move.autoTraverse = true;
            session.step(move);
        }
        if (!reached) {
            INFO("stuck at (" << session.body().tileX() << "," << session.body().tileY() << ","
                              << session.body().band() << ") heading to (" << gx << "," << gy
                              << "," << gb << ") step " << i << "/" << path.size());
            return false;
        }
    }
    return true;
}

}  // namespace

TEST_CASE("Full --playthrough runs creation to ending with identical-hash mid-run reload") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();

    std::vector<std::string> seen;
    const render::PlaythroughResult first =
        render::runPlaythroughLine(cfg, [&](const render::Session&, std::string_view beat) {
            seen.emplace_back(beat);
            return true;
        });

    INFO(first.summary);
    for (const render::PlaythroughBeat& b : first.beats) {
        CAPTURE(b.name);
        CAPTURE(b.detail);
        CHECK(b.ok);
    }
    CHECK(first.ok);
    CHECK(first.beats.size() == 10);
    CHECK(seen.size() == 10);
    CHECK(first.saveBytes > 0);
    CHECK(first.hashBeforeReload == first.hashAfterReload);

    // Determinism check: a second independent playthrough agrees bit for bit.
    const render::PlaythroughResult second = render::runPlaythroughLine(cfg);
    CHECK(second.ok);
    CHECK(second.saveBytes == first.saveBytes);
    CHECK(second.hashBeforeReload == first.hashBeforeReload);
    CHECK(second.hashAfterReload == first.hashAfterReload);
}

TEST_CASE("Band-18 leads branns-grayledger and tarry-jek are reachable on foot via z-aware walk") {
    const std::filesystem::path contentDir = content::contentDir();
    const sim::CasebookRaws raws = sim::CasebookRaws::load(contentDir);
    REQUIRE(raws.loaded());

    for (const char* leadId : {"branns-grayledger", "tarry-jek"}) {
        CAPTURE(leadId);
        const std::int32_t idx = raws.indexOf(leadId);
        REQUIRE(idx >= 0);
        const sim::Lead& lead = raws.leads()[static_cast<std::size_t>(idx)];
        REQUIRE(lead.site.band == 18);

        render::SessionConfig cfg;
        cfg.contentDir = contentDir;
        cfg.world = "docks_surface";
        cfg.timeOfDay = 10 * 3600;
        cfg.timeOfDayGiven = true;
        render::Session session(cfg);

        // Hear the lead so examining on arrival genuinely reads it through the casebook.
        (void)session.casebook().hear(idx, session.elapsedSeconds());
        REQUIRE(session.casebook().state(idx) == sim::LeadState::Open);

        const TilePos start{session.body().tileX(), session.body().tileY(), session.body().band()};
        REQUIRE(std::get<2>(start) == 19);

        const std::vector<TilePos> path =
            findZPath(session.tiles(), start, lead.site.x, lead.site.y, lead.site.band,
                      sim::kLookRangeTiles - 1);
        CAPTURE(path.size());
        REQUIRE(!path.empty());

        // Actually walk PlayerBody step-by-step from band 19 down to band 18.
        const bool walked = walkPathOnFoot(session, path);
        CHECK(walked);
        CHECK(session.body().band() == 18);

        // Examine on arrival -> casebook transitions Open -> Followed/Cold.
        session.examine();
        CHECK(session.casebook().state(idx) != sim::LeadState::Open);
    }
}

// R3 (auditor finding 3): THE FIRST HOUR'S BEATS ARE THE PATHS A PLAYER USES.
// The creation screen pressed through to BEGIN (both quick starts), the
// blade bought with the MC's own coin off the shelf that stocks it, and
// a blow that lands, a link that opens and a night in a let bed -- each
// pinned on what it moved, not on a flag the beat set.
TEST_CASE("R3: creation is pressed through CreationFlow, for both quick starts") {
    const std::filesystem::path contentDir = content::contentDir();
    for (const char* origin : {"devin", "hesk"}) {
        CAPTURE(origin);
        render::CreationResult chosen;
        std::string why;
        REQUIRE_MESSAGE(render::pressThroughCreation(contentDir, origin, chosen, &why), why);
        CHECK(chosen.confirmed);
        CHECK(chosen.originId == origin);
        CHECK_FALSE(chosen.name.empty());
        REQUIRE(chosen.companion.loaded());

        render::SessionConfig cfg;
        cfg.contentDir = contentDir;
        cfg.world = "docks_surface";
        render::Session session(cfg);
        const sim::AttributeBlock before = session.tavern().playerAttributes();
        render::onCharacterCreated(session, chosen);
        // The sheet BEGIN made is the sheet the room fights and talks with.
        bool moved = false;
        for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
            const auto a = static_cast<sim::AttributeId>(i);
            CHECK(session.tavern().playerAttributes().value(a) ==
                  chosen.companion.derivedAttribute(a));
            moved = moved || before.value(a) != chosen.companion.derivedAttribute(a);
        }
        CHECK(moved);
    }
}

// A fresh DEVIN carries 40C and Fenner asks more than that for the cutlass,
// so the buy haggles him down (and pawns something carried if he won't come
// down far enough) -- the way a player at a pawnshop makes up the
// difference. Nothing is granted. (The playthrough itself buys Brann's knife:
// cutlass and bed don't both fit in 40C.)
TEST_CASE("R3: the cutlass is bought off Fenner's shelf with Devin's own coin") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "docks_surface";
    cfg.timeOfDay = 8 * 3600;
    cfg.timeOfDayGiven = true;
    render::Session session(cfg);
    render::CreationResult chosen;
    REQUIRE(render::pressThroughCreation(cfg.contentDir, "devin", chosen));
    render::onCharacterCreated(session, chosen);
    const std::int32_t purse = session.tavern().playerCoin();
    std::string why;
    const render::ShopLineResult shop =
        render::buyAtCounter(session, "fenner", "fenners", "cutlass", &why);
    INFO(why);
    MESSAGE("purse " << purse << "C, paid " << shop.price << "C"
                     << (shop.haggled ? ", haggled (his last ask " +
                                            std::to_string(shop.haggleAsk) + "C)"
                                      : std::string())
                     << (shop.sold ? ", sold " + shop.soldLine : std::string()) << " -- "
                     << shop.boughtLine);
    REQUIRE(shop.bought);
    CHECK(shop.granted == 0);
    CHECK(shop.coinStart == purse);
    CHECK(shop.price > 0);
    // Whatever was pawned to make it up, at Fenner's own offer; nothing minted.
    CHECK(shop.coinEnd == purse + shop.offer - shop.price);
    const std::int32_t cutlass = session.tavern().items().indexOf("cutlass");
    CHECK(session.tavern().kit().count(cutlass) == 1);
}

TEST_CASE("R3: the surface hour -- a blow lands on a rat, the link opens, a let bed mends") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "docks_surface";
    cfg.timeOfDay = 8 * 3600;
    cfg.timeOfDayGiven = true;
    cfg.grantStarterSpells = true;
    render::Session session(cfg);
    render::CreationResult chosen;
    REQUIRE(render::pressThroughCreation(cfg.contentDir, "devin", chosen));
    render::onCharacterCreated(session, chosen);
    // The playthrough's own buy: Brann's knife, the room's price held back.
    std::string why;
    REQUIRE_MESSAGE(render::buyAtCounter(session, "brann", "branns", "knife", &why,
                                         session.tavern().roomPriceForPlayer())
                        .bought,
                    why);
    session.closeConversation();
    const std::int32_t knife = session.tavern().items().indexOf("knife");
    REQUIRE(session.tavern().wearItem(knife).result == sim::ServiceResult::Served);
    const std::int32_t coinBefore = session.tavern().playerCoin();
    const render::SurfaceHourResult hour = render::playFightCastRest(session);
    MESSAGE("swing: " << hour.swingLine << " | link: " << hour.castLine << " (" << hour.casts
                      << " tries) | rent: " << hour.rentLine << " | bed: " << hour.restLine);
    CHECK(hour.swingLanded);
    CHECK(hour.cast);
    CHECK(hour.rented);
    CHECK(session.tavern().playerCoin() < coinBefore);  // the room was paid for
    CHECK(hour.rested);
    CHECK(session.tavern().playerHp() == session.tavern().playerHpMax());
}
