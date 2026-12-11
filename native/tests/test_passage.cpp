// PHASE 15+ LANE M -- PAID PASSAGE, the only fast travel (owner ruling).
//
// The rules first (sim/passage.hpp: fares, hours, every refusal in its
// order), then the real stages against the real Docks, then the trip itself
// through a live Session: the fare taken, the hours passed, the body put
// ashore -- and the map and a quote moving nothing at all.
#include <doctest/doctest.h>

#include <string>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/map_view.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/human_scale.hpp"
#include "granadad/sim/passage.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/tile_query.hpp"

using namespace granadad::render;
namespace sim = granadad::sim;
namespace content = granadad::content;

namespace {

[[nodiscard]] sim::PassageRaws twoRounds() {
    sim::PassageRaws raws;
    raws.setRule(sim::PassageMode::Boat, sim::PassageRule{3, 40, 1, 90});
    raws.setRule(sim::PassageMode::Cart, sim::PassageRule{2, 40, 1, 60});
    raws.addStage(sim::PassageStage{"a", "Stair A", sim::PassageMode::Boat, 10, 10, 19, "A HAND"});
    raws.addStage(sim::PassageStage{"b", "Stair B", sim::PassageMode::Boat, 110, 30, 19, "A HAND"});
    raws.addStage(sim::PassageStage{"c", "Stop C", sim::PassageMode::Cart, 20, 90, 19, "A CARTER"});
    return raws;
}

[[nodiscard]] sim::PassageAsk fairAsk() {
    sim::PassageAsk ask;
    ask.from = 0;
    ask.to = 1;
    ask.coin = 40;
    ask.destinationKnown = true;
    return ask;
}

[[nodiscard]] SessionConfig stageConfig(int hour) {
    SessionConfig config;
    config.contentDir = content::contentDir();
    config.width = 640;
    config.height = 360;
    config.timeOfDay = hour * 3600;
    config.timeOfDayGiven = true;
    return config;
}

/// Stands the body at a stage and lets a few steps pass, so the hand there
/// calls his round (and the fog looks round).
void standAt(Session& session, const sim::PassageStage& stage) {
    session.placeBodyAt(stage.x, stage.y, stage.band);
    session.stepMany(sim::MoveInput{}, 4);
}

}  // namespace

TEST_CASE("a quote is integer fare and hours off the Chebyshev distance") {
    const sim::PassageRaws raws = twoRounds();
    const sim::PassageQuote q = sim::passageQuote(raws, 0, 1);
    REQUIRE(q.exists);
    CHECK(q.mode == sim::PassageMode::Boat);
    CHECK(q.tiles == 100);         // max(|110-10|, |30-10|)
    CHECK(q.fare == 3 + 100 / 40);  // 5
    CHECK(q.hours == 1 + 100 / 90); // 2
    // Symmetric, and the same answer every time.
    const sim::PassageQuote back = sim::passageQuote(raws, 1, 0);
    CHECK(back.fare == q.fare);
    CHECK(back.hours == q.hours);
    // A boat doesn't go to a carter's stop; a stage doesn't go to itself.
    CHECK_FALSE(sim::passageQuote(raws, 0, 2).exists);
    CHECK_FALSE(sim::passageQuote(raws, 1, 1).exists);
    CHECK_FALSE(sim::passageQuote(raws, -1, 1).exists);
    CHECK(sim::passageFareText(5) == "5 C");
    CHECK(sim::passageHoursText(1) == "1 HOUR");
    CHECK(sim::passageHoursText(2) == "2 HOURS");
}

TEST_CASE("every refusal, each on its own predicate, in the order a hand would say it") {
    const sim::PassageRaws raws = twoRounds();
    CHECK(sim::passageRefusal(raws, fairAsk()) == sim::PassageRefusal::None);

    SUBCASE("broke") {
        sim::PassageAsk ask = fairAsk();
        ask.coin = 4;  // the fare is 5
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::Broke);
        ask.coin = 5;
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::None);
    }
    SUBCASE("in a fight") {
        sim::PassageAsk ask = fairAsk();
        ask.inCombat = true;
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::InCombat);
    }
    SUBCASE("underground, which outranks everything") {
        sim::PassageAsk ask = fairAsk();
        ask.underground = true;
        ask.inCombat = true;
        ask.coin = 0;
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::Underground);
    }
    SUBCASE("a Watch face") {
        sim::PassageAsk ask = fairAsk();
        ask.watchKin = true;
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::Guise);
    }
    SUBCASE("not a stage, not at a stage, already here, the wrong kind") {
        sim::PassageAsk ask = fairAsk();
        ask.to = -1;
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::NotAStage);
        ask = fairAsk();
        ask.from = -1;
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::NoStageHere);
        ask = fairAsk();
        ask.to = 0;
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::AlreadyHere);
        ask = fairAsk();
        ask.to = 2;
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::WrongMode);
    }
    SUBCASE("a place you don't know") {
        sim::PassageAsk ask = fairAsk();
        ask.destinationKnown = false;
        CHECK(sim::passageRefusal(raws, ask) == sim::PassageRefusal::Unknown);
    }
    // Every refusal has words, in the ward's register, and None has none.
    for (int r = 0; r <= static_cast<int>(sim::PassageRefusal::Broke); ++r) {
        const auto refusal = static_cast<sim::PassageRefusal>(r);
        for (const sim::PassageMode mode : {sim::PassageMode::Boat, sim::PassageMode::Cart}) {
            const std::string line = sim::passageRefusalLine(refusal, mode, "The Long Quay");
            CHECK(line.empty() == (refusal == sim::PassageRefusal::None));
            for (const char c : line) {
                CHECK_FALSE((c >= 'a' && c <= 'z'));
            }
        }
    }
    CHECK(sim::passageRefusalLine(sim::PassageRefusal::NoStageHere, sim::PassageMode::Boat,
                                  "The Long Quay") == "BOATS LEAVE FROM THE LONG QUAY.");
}

TEST_CASE("the raws refuse a bad stage file rather than half-load it") {
    const sim::PassageRaws empty = sim::PassageRaws::fromJson("{}");
    CHECK_FALSE(empty.loaded());
    const sim::PassageRaws bad = sim::PassageRaws::fromJson(
        R"({"stages":[{"id":"x","place":"P","mode":"barge","x":1,"y":1,"band":19}]})");
    CHECK_FALSE(bad.loaded());
    CHECK_FALSE(bad.warnings().empty());
    const sim::PassageRaws twice = sim::PassageRaws::fromJson(
        R"({"stages":[{"id":"x","place":"P","mode":"boat","x":1,"y":1,"band":19},
                      {"id":"x","place":"Q","mode":"boat","x":2,"y":2,"band":19}]})");
    CHECK_FALSE(twice.warnings().empty());
}

TEST_CASE("the real stages: canon places on the ward map, stands a body can stand on") {
    const sim::PassageRaws raws = sim::PassageRaws::load(content::contentDir());
    REQUIRE(raws.loaded());
    CHECK(raws.warnings().empty());
    CHECK(raws.stages().size() >= 4);
    Session session(stageConfig(10));
    const sim::TileQuery& tiles = session.tiles();
    int boats = 0;
    int carts = 0;
    for (const sim::PassageStage& stage : raws.stages()) {
        CAPTURE(stage.id);
        // Every stage is a named place on the ward map -- passage goes to
        // places you can know, never to a coordinate.
        CHECK(mapPlaceIndex(stage.place) >= 0);
        CHECK(tiles.standable(stage.x, stage.y, stage.band));
        CHECK_FALSE(stage.hand.empty());
        (stage.mode == sim::PassageMode::Boat ? boats : carts) += 1;
    }
    // Both rounds run, and each has somewhere to go.
    CHECK(boats >= 2);
    CHECK(carts >= 2);
}

TEST_CASE("a passage taken: the fare paid, the hours gone, the body put ashore, named") {
    Session session(stageConfig(10));
    const sim::PassageRaws& raws = session.passageRaws();
    REQUIRE(raws.loaded());
    const int from = raws.stageAtPlace("Merle's Boats");
    const int to = raws.stageAtPlace("The Long Quay");
    REQUIRE(from >= 0);
    REQUIRE(to >= 0);
    standAt(session, raws.stages()[static_cast<std::size_t>(from)]);
    // The waterman called his stairs: the Long Quay is heard of now.
    REQUIRE(static_cast<std::size_t>(to) < session.passageStagesHeard().size());
    CHECK(session.passageStagesHeard()[static_cast<std::size_t>(to)] == 1);

    const sim::PassageQuote quote = sim::passageQuote(raws, from, to);
    REQUIRE(quote.exists);
    const std::int32_t coin = session.tavern().playerCoin();
    REQUIRE(coin >= quote.fare);
    const int clock = session.timeOfDay();

    REQUIRE(session.askPassageTo("The Long Quay"));
    CHECK(session.passageConfirmOpen());
    // The confirm says the price before anything is spent.
    CHECK(session.tavern().playerCoin() == coin);
    CHECK(session.timeOfDay() == clock);
    const MapScreenState screen = session.mapScreenState();
    CHECK(screen.confirm.open);
    CHECK(screen.confirm.fare == sim::passageFareText(quote.fare));
    CHECK(screen.confirm.hours == sim::passageHoursText(quote.hours));

    session.confirmPassage();
    CHECK_FALSE(session.passageConfirmOpen());
    CHECK_FALSE(session.districtMapOpen());
    CHECK(session.tavern().playerCoin() == coin - quote.fare);
    CHECK(session.timeOfDay() == (clock + quote.hours * 3600) % sim::kSecondsPerDay);
    const sim::PassageStage& stand = raws.stages()[static_cast<std::size_t>(to)];
    const std::int32_t dx = session.body().tileX() - stand.x;
    const std::int32_t dy = session.body().tileY() - stand.y;
    CHECK(dx * dx + dy * dy <= 2 * 8 * 8);
    CHECK(session.body().band() == stand.band);
    CHECK(session.placePlateWanted());
    CHECK(session.lastMessage().find("THE WATERMAN PUTS YOU ASHORE") != std::string::npos);
}

TEST_CASE("broke, a Watch face, or under the ward: the hand says no and nothing moves") {
    SUBCASE("broke") {
        Session session(stageConfig(10));
        const sim::PassageRaws& raws = session.passageRaws();
        const int from = raws.stageAtPlace("Merle's Boats");
        REQUIRE(from >= 0);
        standAt(session, raws.stages()[static_cast<std::size_t>(from)]);
        session.tavern().setPlayerCoin(0);
        const int clock = session.timeOfDay();
        CHECK_FALSE(session.askPassageTo("The Long Quay"));
        CHECK(session.passagePlan().refusal == sim::PassageRefusal::Broke);
        CHECK(session.lastMessage() == "THE WATERMAN WANTS COIN YOU HAVEN'T GOT.");
        CHECK(session.timeOfDay() == clock);
        CHECK(session.districtMapOpen());  // the page stays up
        // And the page's own row says so, where the verb would be.
        CHECK(session.districtMapState().travelRefusal ==
              "THE WATERMAN WANTS COIN YOU HAVEN'T GOT.");
    }
    SUBCASE("a Watch face: no waterman rows the Watch") {
        Session session(stageConfig(10));
        const sim::PassageRaws& raws = session.passageRaws();
        const int from = raws.stageAtPlace("Merle's Boats");
        REQUIRE(from >= 0);
        standAt(session, raws.stages()[static_cast<std::size_t>(from)]);
        sim::Tavern& tavern = session.tavern();
        REQUIRE(tavern.grantItem("ring_of_illusion"));
        const std::int32_t ring = tavern.items().indexOf("ring_of_illusion");
        REQUIRE(ring >= 0);
        (void)tavern.wearItem(ring);
        REQUIRE(tavern.setGuise(sim::Guise::Watchman));
        REQUIRE(tavern.presentedWatchKin());
        tavern.setPlayerCoin(500);
        const std::int32_t coin = tavern.playerCoin();
        const int clock = session.timeOfDay();
        const std::int32_t x = session.body().tileX();
        const std::int32_t y = session.body().tileY();
        // Money in hand and standing at the boats: it's the face that's refused.
        CHECK_FALSE(session.askPassageTo("The Long Quay"));
        CHECK(session.passagePlan().refusal == sim::PassageRefusal::Guise);
        CHECK(session.lastMessage() == "NO WATERMAN ROWS THE WATCH.");
        CHECK(session.districtMapState().travelRefusal == "NO WATERMAN ROWS THE WATCH.");
        session.askPassage();
        CHECK_FALSE(session.passageConfirmOpen());
        CHECK(tavern.playerCoin() == coin);
        CHECK(session.timeOfDay() == clock);
        CHECK(session.body().tileX() == x);
        CHECK(session.body().tileY() == y);
        // Drop the face and the same hand will row you.
        REQUIRE(tavern.setGuise(sim::Guise::None));
        CHECK(session.askPassageTo("The Long Quay"));
        CHECK(session.passagePlan().refusal == sim::PassageRefusal::None);
    }
    SUBCASE("not at a stage: told where the boats leave from") {
        Session session(stageConfig(10));
        session.stepMany(sim::MoveInput{}, 2);
        CHECK_FALSE(session.askPassageTo("Merle's Boats"));
        CHECK(session.lastMessage().rfind("BOATS LEAVE FROM ", 0) == 0);
    }
    SUBCASE("a place with no stage offers nothing") {
        Session session(stageConfig(10));
        session.stepMany(sim::MoveInput{}, 2);
        session.toggleDistrictMap();
        REQUIRE(session.selectDistrictMapPlace("The Weighhouse"));
        CHECK_FALSE(session.passagePlan().offered);
        const DistrictMapState page = session.districtMapState();
        CHECK(page.travelCost.empty());
        CHECK(page.travelRefusal.empty());
        CHECK(page.travelVerb == "PASSAGE");
    }
    SUBCASE("under the ward") {
        SessionConfig config = stageConfig(22);
        config.world = "outfall_dungeon";
        Session session(config);
        REQUIRE(session.inOutfallDungeon());
        session.stepMany(sim::MoveInput{}, 2);
        session.toggleDistrictMap();
        REQUIRE(session.districtMapOpen());
        // The map is the local one down here; there's no ward map to ask.
        CHECK(session.mapView() == MapScreenView::Local);
        session.toggleMapView();
        CHECK(session.mapView() == MapScreenView::Local);
        CHECK(session.lastMessage() == "NO WARD MAP UNDER THE WARD.");
        CHECK(session.passagePlan().refusal == sim::PassageRefusal::Underground);
        session.askPassage();
        CHECK_FALSE(session.passageConfirmOpen());
    }
}

TEST_CASE("the map and a quote move nothing: the sim hash holds") {
    Session session(stageConfig(16));
    const sim::PassageRaws& raws = session.passageRaws();
    const int from = raws.stageAtPlace("Merle's Boats");
    REQUIRE(from >= 0);
    standAt(session, raws.stages()[static_cast<std::size_t>(from)]);
    const std::uint64_t before = session.simHash();
    REQUIRE(session.askPassageTo("The Long Quay"));
    (void)session.passagePlan();
    (void)session.mapScreenState();
    session.cancelPassage();
    session.setMapView(MapScreenView::Local);
    session.panLocalMap(1, 1);
    session.adjustLocalMapZoom(-1);
    Framebuffer frame(640, 360);
    session.drawFrame(frame);
    session.setMapView(MapScreenView::Ward);
    session.drawFrame(frame);
    CHECK(session.simHash() == before);
}
