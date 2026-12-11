// PHASE 15 (F1) -- REACHABLE, ORDERED, PERSISTENT.
//
// The dungeon used to be finishable only by teleport: the level-2 stair went
// UP onto a ledge, the level-1 walls auto-climbed onto open sky, Merle's lift
// let you out before the Thin Fellow was ever met, and coming back up built a
// brand new district. These pin the fix by behaviour:
//   - the REAL body walks from the grate, down the stair, to the Parlour, to
//     Merle and out of his lift -- every step a step, never a placement
//   - level 1 has a roof, and the stair is the only way between the levels
//   - the lift stays shut until the Thin Fellow's got away
//   - the case closes in the Parlour, and you come up at Merle's floor
//   - the ward you come back to is the one you left, and the grate's shut
//   - SESS is still version 1, new data rides optional sections, and a real
//     Phase 14 save still loads

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/playthrough.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/persona.hpp"
#include "granadad/sim/save_bytes.hpp"
#include "granadad/sim/savefile.hpp"
#include "granadad/sim/stealth.hpp"

namespace {

using namespace granadad;
namespace outfall = sim::outfall;

[[nodiscard]] render::SessionConfig surfaceConfig() {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "docks_surface";
    return cfg;
}

[[nodiscard]] render::SessionConfig dungeonConfig() {
    render::SessionConfig cfg = surfaceConfig();
    cfg.world = "outfall_dungeon";
    return cfg;
}

[[nodiscard]] bool contains(const std::string& text, const char* what) {
    return text.find(what) != std::string::npos;
}

/// The trail's end, set straight on the book: the-outfall followed, the
/// Drowned Hold read, the outfall looked at again. Setup for the grate, not
/// part of any walk this file proves.
void openTheSeam(render::Session& session) {
    const sim::CasebookRaws* raws = session.casebook().raws();
    REQUIRE(raws != nullptr);
    const std::int32_t hold = raws->indexOf("drowned-hold");
    const std::int32_t out = raws->indexOf("the-outfall");
    REQUIRE(hold >= 0);
    REQUIRE(out >= 0);
    const sim::Lead& outLead = raws->leads()[static_cast<std::size_t>(out)];
    const sim::Lead& holdLead = raws->leads()[static_cast<std::size_t>(hold)];
    (void)session.casebook().hear(out, session.elapsedSeconds());
    (void)session.casebook().look(outLead.site.x, outLead.site.y, outLead.site.band,
                                  session.elapsedSeconds());
    (void)session.casebook().hear(hold, session.elapsedSeconds());
    (void)session.casebook().look(holdLead.site.x, holdLead.site.y, holdLead.site.band,
                                  session.elapsedSeconds());
    (void)session.casebook().look(outLead.site.x, outLead.site.y, outLead.site.band,
                                  session.elapsedSeconds());
    REQUIRE(session.canEnterOutfall());
}

/// Turns the head onto a foe, the way the mouse does -- the yaw, never the feet.
void faceFoe(render::Session& session, std::size_t foe) {
    const sim::DungeonFoe& f = session.dungeon().foes()[foe];
    session.body().setYaw(
        sim::bearingTo(session.body().tileX(), session.body().tileY(), f.x, f.y));
}

/// Walks the body to stand by a foe wherever he's got to, faces him, and
/// swings once -- or, `ember`, presses the use key, which opens Gabri's ember
/// in the Thin Fellow's face. The walk is the real walker, the blow the real
/// verb.
void closeAndHit(render::Session& session, std::size_t foe, bool ember,
                 std::vector<render::WalkTile>* trace) {
    const sim::DungeonFoe& f = session.dungeon().foes()[foe];
    std::string why;
    (void)render::walkBodyTo(session, f.x, f.y, f.band, 1, &why, trace);
    faceFoe(session, foe);
    if (ember) {
        session.interact();
        session.stepMany(sim::MoveInput{}, 10);
        return;
    }
    session.attackDown();
    session.stepMany(sim::MoveInput{}, 2);
    session.attackUp();
    session.stepMany(sim::MoveInput{}, 35);
}

/// Every step lands next to the last, and the band only ever changes on the
/// stair, by one.
void requireContinuous(const std::vector<render::WalkTile>& trace) {
    for (std::size_t i = 1; i < trace.size(); ++i) {
        const render::WalkTile& a = trace[i - 1];
        const render::WalkTile& b = trace[i];
        const std::int32_t dx = a.x > b.x ? a.x - b.x : b.x - a.x;
        const std::int32_t dy = a.y > b.y ? a.y - b.y : b.y - a.y;
        const std::int32_t db = a.band > b.band ? a.band - b.band : b.band - a.band;
        INFO("step " << i << ": (" << a.x << "," << a.y << ",z" << a.band << ") -> (" << b.x
                     << "," << b.y << ",z" << b.band << ")");
        REQUIRE(dx <= 1);
        REQUIRE(dy <= 1);
        REQUIRE(db <= 1);
        if (db != 0) {
            CHECK(b.x == outfall::kStairTileX);
            CHECK(b.y == outfall::kStairTileY);
        }
    }
}

}  // namespace

TEST_CASE("F1: the real body walks from the grate to the Parlour, to Merle and out the lift") {
    // UP TOP. A ward with a mark on it -- a cutlass left lying on the quay --
    // so the way back can prove it's the same ward.
    render::Session surface(surfaceConfig());
    openTheSeam(surface);
    REQUIRE(surface.tavern().grantItem("cutlass", 1));
    const std::int32_t cutlass = surface.tavern().items().indexOf("cutlass");
    REQUIRE(cutlass >= 0);
    const std::size_t groundBefore = surface.tavern().groundItems().size();
    (void)surface.tavern().dropItem(cutlass);
    const std::size_t groundWithMark = surface.tavern().groundItems().size();
    REQUIRE(groundWithMark == groundBefore + 1);

    // Through the sawn bars. (The grate's reached on foot by the playthrough;
    // this one starts with a hand on it.)
    surface.placeBodyAt(outfall::kSurfaceOutfallX, outfall::kSurfaceOutfallY,
                        sim::docks::kBandQuayside);
    surface.interact();
    REQUIRE(surface.hasWorldTransition());
    const std::int64_t clockAtGrate = surface.elapsedSeconds();
    std::unique_ptr<render::Session> down = surface.executeWorldTransition(surfaceConfig());
    REQUIRE(down != nullptr);
    render::Session& d = *down;
    REQUIRE(d.inOutfallDungeon());
    CHECK(d.hasSurfaceStash());
    CHECK(d.body().tileX() == outfall::kEntryTileX);
    CHECK(d.body().tileY() == outfall::kEntryTileY);
    CHECK(d.body().band() == outfall::kLevel1Band);
    CHECK(d.elapsedSeconds() >= clockAtGrate);
    // No courier underground.
    CHECK_FALSE(contains(d.lastMessage(), "COURIER"));

    // Gabri's ember is in hand from the bars: the Flame for the Thin Fellow.
    // The body's kept on its feet so the walk is about the walk (the fight's
    // F2's and is proved there).
    CHECK(d.dungeon().emberHeld());

    std::vector<render::WalkTile> trace;
    trace.push_back(render::WalkTile{d.body().tileX(), d.body().tileY(), d.body().band()});
    std::string why;

    // 1. Along the grate arm to the Holdout, and a word with him.
    d.tavern().setPlayerHealth(400, 400);
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kHoldoutX, outfall::kHoldoutY,
                                       outfall::kLevel1Band, 2, &why, &trace),
                    why);
    d.interact();
    CHECK(contains(d.lastMessage(), "HOLDOUT"));

    // 2. Onto the stair. The prompt says DOWN, and the use key takes it.
    d.tavern().setPlayerHealth(400, 400);
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kStairTileX, outfall::kStairTileY,
                                       outfall::kLevel1Band, 0, &why, &trace),
                    why);
    {
        const auto prompt = d.interactTarget();
        CHECK(prompt.verb == "GO DOWN");
        CHECK(prompt.subject == "THE STAIR");
    }
    d.interact();
    d.stepMany(sim::MoveInput{}, 2 * sim::kHaulSteps);
    trace.push_back(render::WalkTile{d.body().tileX(), d.body().tileY(), d.body().band()});
    CHECK(d.body().band() == outfall::kLevel2Band);
    CHECK(d.lastMessage() == "DOWN THE STAIR.");

    // 3. West along level 2 to the Parlour, and the Thin Fellow.
    d.tavern().setPlayerHealth(400, 400);
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kThinFellowX + 2, outfall::kThinFellowY,
                                       outfall::kLevel2Band, 1, &why, &trace),
                    why);
    CHECK(d.placeLabel() == "THE PARLOUR");
    // The lift's not open to anybody yet -- that's checked on its own below.
    d.interact();
    CHECK(d.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);

    // Steel first -- it won't finish him -- then the ember in his face.
    // G3: the ember takes him only worn down (or his guard broken), so the
    // steel runs till then. The real-HP duel is test_outfall_fight.cpp's.
    const std::size_t tf = outfall::kThinFellowFoe;
    const std::int32_t tfFull = d.dungeon().thinFellowHp();
    for (int i = 0; i < 60 && !d.dungeon().emberWouldCatch(); ++i) {
        d.tavern().setPlayerHealth(400, 400);
        closeAndHit(d, tf, false, &trace);
    }
    CHECK(d.dungeon().thinFellowHp() < tfFull);
    CHECK(d.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    for (int i = 0; i < 40 &&
                    d.dungeon().thinFellowState() != sim::DungeonBossState::Settled;
         ++i) {
        d.tavern().setPlayerHealth(400, 400);
        closeAndHit(d, tf, true, &trace);
    }
    REQUIRE(d.dungeon().thinFellowState() == sim::DungeonBossState::Settled);
    // THE CASE CLOSES HERE, under the ward, not at the Drowned Hold.
    CHECK(d.casebook().closed());
    d.examine();

    // 4. North to Merle's floor, and Merle.
    d.tavern().setPlayerHealth(400, 400);
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kMerleX, outfall::kMerleY + 2,
                                       outfall::kLevel2Band, 0, &why, &trace),
                    why);
    d.body().setYaw(sim::kFacingNorth);
    d.interact();
    CHECK(d.dungeon().merleState() == sim::DungeonBossState::Fighting);
    const std::size_t merle = outfall::kMerleFoe;
    for (int i = 0; i < 80 && d.dungeon().merleState() != sim::DungeonBossState::Settled; ++i) {
        d.tavern().setPlayerHealth(400, 400);
        closeAndHit(d, merle, false, &trace);
    }
    REQUIRE(d.dungeon().merleState() == sim::DungeonBossState::Settled);

    // 5. Onto the lift floor and up.
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kExitTileX, outfall::kExitTileY,
                                       outfall::kLevel2Band, 1, &why, &trace),
                    why);
    {
        const auto prompt = d.interactTarget();
        CHECK(prompt.verb == "CLIMB");
        CHECK(prompt.note == "UP INTO HIS BOATHOUSE");
    }
    d.interact();
    REQUIRE(d.hasWorldTransition());

    // Nothing ever jumped: every step next to the last, the band changed only
    // on the stair. A placement anywhere above fails this.
    requireContinuous(trace);
    bool tookStair = false;
    for (std::size_t i = 1; i < trace.size(); ++i) {
        tookStair = tookStair || (trace[i - 1].band == outfall::kLevel1Band &&
                                  trace[i].band == outfall::kLevel2Band);
    }
    CHECK(tookStair);

    // UP AT MERLE'S FLOOR, in the ward that was left.
    const std::int64_t clockBelow = d.elapsedSeconds();
    const std::int32_t hourBelow = d.timeOfDay();
    std::unique_ptr<render::Session> up = d.executeWorldTransition(surfaceConfig());
    REQUIRE(up != nullptr);
    CHECK_FALSE(up->inOutfallDungeon());
    CHECK(up->body().tileX() == outfall::kMerleFloorX);
    CHECK(up->body().tileY() == outfall::kMerleFloorY);
    CHECK(up->body().band() == outfall::kMerleFloorBand);
    CHECK(up->tiles().standable(outfall::kMerleFloorX, outfall::kMerleFloorY,
                                outfall::kMerleFloorBand));
    CHECK(up->epilogueOpen());
    CHECK(up->casebook().closed());
    CHECK(up->elapsedSeconds() >= clockBelow);
    CHECK(up->tavern().groundItems().size() == groundWithMark);
    // The bosses stay where they were left, and the grate's done.
    CHECK(up->dungeon().exitedThroughMerle());
    CHECK(up->dungeon().thinFellowState() == sim::DungeonBossState::Settled);
    CHECK_FALSE(up->canEnterOutfall());
    CHECK_FALSE(contains(up->lastMessage(), "WEIGHHOUSE"));

    // Through the epilogue and the credits, CONTINUE -- and it stays done
    // across a save.
    for (int i = 0; i < 16 && up->epilogueOpen(); ++i) {
        up->choosePause();
    }
    REQUIRE(up->creditsOpen());
    up->choosePause();
    REQUIRE_FALSE(up->pauseOpen());
    CHECK_FALSE(up->canEnterOutfall());
    // The ward's clock was wound on by the time below, and it doesn't snap
    // back to the moment you went down the grate.
    up->stepMany(sim::MoveInput{}, 180);
    const std::int32_t drift =
        ((up->timeOfDay() - hourBelow) % (24 * 3600) + 24 * 3600) % (24 * 3600);
    CHECK(drift < 600);
    std::string saveWhy;
    const std::vector<std::uint8_t> bytes = up->encodeSave(1767268800, &saveWhy);
    REQUIRE_MESSAGE(!bytes.empty(), saveWhy);
    auto again = render::Session::loadSave(surfaceConfig(), bytes, &saveWhy);
    REQUIRE(again != nullptr);
    CHECK(again->simHash() == up->simHash());
    CHECK_FALSE(again->canEnterOutfall());
}

TEST_CASE("F1: the sawn bars go both ways, and the dungeon keeps while you're up top") {
    render::Session surface(surfaceConfig());
    openTheSeam(surface);
    REQUIRE(surface.tavern().grantItem("cutlass", 1));
    const std::int32_t cutlass = surface.tavern().items().indexOf("cutlass");
    (void)surface.tavern().dropItem(cutlass);
    const std::size_t groundWithMark = surface.tavern().groundItems().size();
    surface.placeBodyAt(outfall::kSurfaceOutfallX, outfall::kSurfaceOutfallY,
                        sim::docks::kBandQuayside);
    surface.interact();
    auto down = surface.executeWorldTransition(surfaceConfig());
    REQUIRE(down != nullptr);

    // Start something down there (placed: this case is about the bars, not
    // the walk), then back to the bars.
    down->placeBodyAt(outfall::kThinFellowX + 2, outfall::kThinFellowY, outfall::kLevel2Band);
    down->interact();
    REQUIRE(down->dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    down->placeBodyAt(outfall::kEntryTileX, outfall::kEntryTileY, outfall::kLevel1Band);
    // P15+ STAGE (round 5's gabri-hand): a LEVEL look straight at him, with
    // his lines still to say, names him and not the bars in front of him.
    down->body().setYaw(sim::kFacingNorth);
    if (down->gabriAtBars()) {
        const auto prompt = down->interactTarget();
        CHECK(prompt.subject == "GABRI");
    }
    // The prompt sits on the bars: face them (R3-STAGE). Gabri's still at
    // them with his lines to say, and a look straight at him is his
    // (P15+ STAGE) -- so glance off him, up the bars to the east, to climb.
    // Somewhere in a quarter turn east of him, the bars are what you're at.
    int glance = 0;
    for (glance = 5; glance <= 90; glance += 5) {
        down->body().setYaw(static_cast<sim::Angle>(sim::kFacingNorth + sim::angle_from_degrees(glance)));
        if (down->interactTarget().verb == "CLIMB") {
            break;
        }
    }
    MESSAGE("the bars at a glance of ", glance, " degrees east");
    CHECK(glance <= 45);  // a glance, not a turn away
    {
        const auto prompt = down->interactTarget();
        CHECK(prompt.verb == "CLIMB");
        CHECK(prompt.subject == "THE SAWN BARS");
    }
    down->interact();
    REQUIRE(down->hasWorldTransition());
    auto up = down->executeWorldTransition(surfaceConfig());
    REQUIRE(up != nullptr);
    CHECK_FALSE(up->inOutfallDungeon());
    CHECK(up->body().tileX() == outfall::kSurfaceOutfallX);
    CHECK(up->body().tileY() == outfall::kSurfaceOutfallY);
    CHECK_FALSE(up->epilogueOpen());
    CHECK_FALSE(up->casebook().closed());
    CHECK(up->tavern().groundItems().size() == groundWithMark);
    CHECK(up->canEnterOutfall());

    // And back down: the Parlour's as you left it, nothing respawned.
    up->interact();
    REQUIRE(up->hasWorldTransition());
    auto again = up->executeWorldTransition(surfaceConfig());
    REQUIRE(again != nullptr);
    REQUIRE(again->inOutfallDungeon());
    CHECK(again->dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    CHECK(again->hasSurfaceStash());
}

TEST_CASE("G2: more than a day below, and the ward up top keeps step with the clock") {
    render::Session surface(surfaceConfig());
    openTheSeam(surface);
    surface.placeBodyAt(outfall::kSurfaceOutfallX, outfall::kSurfaceOutfallY,
                        sim::docks::kBandQuayside);
    const std::int64_t dayDown = surface.tavern().dayNumber();
    const std::int64_t hourDown = surface.tavern().timeOfDay();
    surface.interact();
    auto down = surface.executeWorldTransition(surfaceConfig());
    REQUIRE(down != nullptr);
    REQUIRE(down->inOutfallDungeon());

    // A day and a few hours down there: the DAY LENGTH knob at an hour a
    // second, so the test doesn't simulate them one by one.
    const std::int64_t wentDown = down->elapsedSeconds();
    down->setClockScale(3600);
    for (int s = 0; s < 27; ++s) {
        down->tavern().setPlayerHealth(400, 400);
        down->stepMany(sim::MoveInput{}, sim::kStepsPerSecond);
    }
    down->setClockScale(1);
    const std::int64_t below = down->elapsedSeconds() - wentDown;
    REQUIRE(below > sim::kSecondsPerDay);

    // Back up through the bars.
    down->placeBodyAt(outfall::kEntryTileX, outfall::kEntryTileY, outfall::kLevel1Band);
    // R3-PLAY x R3-STAGE: E does what the prompt names, and the prompt
    // sits on the bars -- look at them (north) to climb.
    down->body().setYaw(sim::kFacingNorth);
    down->interact();
    REQUIRE(down->hasWorldTransition());
    auto up = down->executeWorldTransition(surfaceConfig());
    REQUIRE(up != nullptr);
    REQUIRE_FALSE(up->inOutfallDungeon());
    CHECK(up->elapsedSeconds() == down->elapsedSeconds());
    // The ward was wound on by ALL of it, not capped at a day: its hour is the
    // run's hour and its calendar turned every midnight that went by below.
    CHECK(up->tavern().timeOfDay() == up->timeOfDay());
    CHECK(up->timeOfDay() == (hourDown + below) % sim::kSecondsPerDay);
    CHECK(static_cast<std::int64_t>(up->tavern().dayNumber()) ==
          dayDown + (hourDown + below) / sim::kSecondsPerDay);
}

TEST_CASE("F1: level 1 has a roof, and the stair is the only way between the levels") {
    render::Session d(dungeonConfig());
    const sim::TileQuery& tiles = d.tiles();
    // Nowhere on level 1 can a body stand a band up.
    std::int32_t floorCells = 0;
    for (std::int32_t y = 0; y < 128; ++y) {
        for (std::int32_t x = 0; x < 160; ++x) {
            if (!tiles.standable(x, y, outfall::kLevel1Band)) {
                continue;
            }
            ++floorCells;
            CHECK_FALSE(tiles.standable(x, y, outfall::kLevel1Band + 1));
        }
    }
    CHECK(floorCells > 100);

    // Walk into a level-1 wall and press the climb: nothing. (The entry's in
    // the grate arm; north of it is the sawn grate itself.)
    d.body().setYaw(sim::kFacingNorth);
    sim::MoveInput push;
    push.forward = 1;
    d.stepMany(push, 120);
    d.vertical();
    d.stepMany(sim::MoveInput{}, 2 * sim::kHaulSteps);
    CHECK(d.body().band() == outfall::kLevel1Band);

    // On the stair, the same key goes down it -- and back up.
    d.placeBodyAt(outfall::kStairTileX, outfall::kStairTileY, outfall::kLevel1Band);
    d.vertical();
    d.stepMany(sim::MoveInput{}, 2 * sim::kHaulSteps);
    CHECK(d.body().band() == outfall::kLevel2Band);
    CHECK(d.lastMessage() == "DOWN THE STAIR.");
    CHECK(d.interactTarget().verb == "GO UP");
    d.interact();
    d.stepMany(sim::MoveInput{}, 2 * sim::kHaulSteps);
    CHECK(d.body().band() == outfall::kLevel1Band);
    CHECK(d.lastMessage() == "UP THE STAIR.");

    // And level 2 is a cellar: a wall there doesn't climb up through the slab.
    d.placeBodyAt(outfall::kThinFellowX + 2, outfall::kThinFellowY + 2, outfall::kLevel2Band);
    d.body().setYaw(sim::kFacingSouth);
    d.stepMany(push, 120);
    d.vertical();
    d.stepMany(sim::MoveInput{}, 2 * sim::kHaulSteps);
    CHECK(d.body().band() == outfall::kLevel2Band);
}

TEST_CASE("F1: Merle's lift stays shut until the Thin Fellow's got away") {
    render::Session d(dungeonConfig());
    d.placeBodyAt(outfall::kExitTileX, outfall::kExitTileY, outfall::kLevel2Band);
    d.stepMany(sim::MoveInput{}, 2);
    const auto prompt = d.interactTarget();
    CHECK(prompt.verb == "CHECK");
    CHECK(prompt.subject == "MERLE'S LIFT FLOOR");
    CHECK(prompt.note == "NOT YET");
    d.interact();
    CHECK(contains(d.lastMessage(), "NOT YET."));
    CHECK_FALSE(d.hasWorldTransition());
    CHECK_FALSE(d.dungeon().exitedThroughMerle());
    // Not even Merle's fight starts off the lift while the Parlour's unsettled.
    CHECK(d.dungeon().merleState() == sim::DungeonBossState::Waiting);
}

TEST_CASE("F1: the Drowned Hold ends the trail, it doesn't close the case") {
    render::Session surface(surfaceConfig());
    openTheSeam(surface);
    CHECK_FALSE(surface.casebook().closed());
    const sim::CasebookRaws* raws = surface.casebook().raws();
    REQUIRE(raws != nullptr);
    const std::int32_t hold = raws->indexOf("drowned-hold");
    REQUIRE(hold >= 0);
    CHECK(raws->leads()[static_cast<std::size_t>(hold)].endsTrail);
    CHECK_FALSE(raws->leads()[static_cast<std::size_t>(hold)].close);
}

TEST_CASE("F1: SESS stays version 1 and the new data rides optional sections") {
    render::Session plain(surfaceConfig());
    std::string why;
    const std::vector<std::uint8_t> plainBytes = plain.encodeSave(1767268800, &why);
    REQUIRE(!plainBytes.empty());
    const sim::SaveDecodeResult plainFile = sim::decodeSaveFile(plainBytes);
    REQUIRE(plainFile.ok());
    const sim::SaveSection* sess = plainFile.find("SESS");
    REQUIRE(sess != nullptr);
    REQUIRE(sess->bytes.size() >= 3);
    CHECK(sess->bytes[0] == 'S');
    CHECK(sess->bytes[1] == 'N');
    CHECK(sess->bytes[2] == 1U);
    // Nothing up, nothing written.
    CHECK(plainFile.find("PRSN") == nullptr);
    CHECK(plainFile.find("WPRS") == nullptr);
    CHECK(plainFile.find("SURF") == nullptr);

    // The ring on and a face up: PRSN and WPRS, and they come back.
    render::Session ringed(surfaceConfig());
    REQUIRE(ringed.tavern().grantItem("ring_of_illusion", 1));
    const std::int32_t ring = ringed.tavern().items().indexOf("ring_of_illusion");
    REQUIRE(ring >= 0);
    (void)ringed.tavern().wearItem(ring);
    std::string guiseLine;
    REQUIRE(ringed.tavern().setGuise(sim::Guise::Watchman, &guiseLine));
    ringed.tavern().persona().addHeat(sim::Guise::Watchman, 9);
    ringed.stepMany(sim::MoveInput{}, 4);
    const std::vector<std::uint8_t> ringBytes = ringed.encodeSave(1767268800, &why);
    REQUIRE(!ringBytes.empty());
    const sim::SaveDecodeResult ringFile = sim::decodeSaveFile(ringBytes);
    REQUIRE(ringFile.ok());
    CHECK(ringFile.find("PRSN") != nullptr);
    auto back = render::Session::loadSave(surfaceConfig(), ringBytes, &why);
    REQUIRE_MESSAGE(back != nullptr, why);
    CHECK(back->simHash() == ringed.simHash());
    CHECK(back->tavern().presentedGuise() == sim::Guise::Watchman);
    CHECK(back->tavern().persona().heat(sim::Guise::Watchman) == 9);
}

TEST_CASE("F1: a real Phase 14 save still loads") {
    // Made by the Phase 14 build (383b1018) through the hidden launcher:
    // --trail=hold from a new game, saved to slot 1. Not synthesised.
    // GRANADAD_GOLDEN_DIR is baked at configure time, so a cross-built exe run
    // on Windows carries the container's path. The content dir is known at run
    // time on both toolchains, and the fixture sits beside it in the tree.
    const char* kFixture = "phase14_trail_383b1018.granasav";
    std::filesystem::path fixture =
        std::filesystem::path(GRANADAD_GOLDEN_DIR).parent_path() / "fixtures" / kFixture;
    if (!std::filesystem::exists(fixture)) {
        std::filesystem::path content = content::contentDir();
        if (!content.has_filename()) content = content.parent_path();  // a trailing slash
        fixture = content.parent_path() / "native" / "tests" / "fixtures" / kFixture;
    }
    INFO("fixture: " << fixture.string());
    std::ifstream in(fixture, std::ios::binary);
    REQUIRE(in.good());
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                                          std::istreambuf_iterator<char>());
    REQUIRE(bytes.size() > 1000);
    const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
    REQUIRE(file.ok());
    CHECK(file.find("PRSN") == nullptr);
    CHECK(file.find("DUNG") == nullptr);

    std::string why;
    auto loaded = render::Session::loadSave(surfaceConfig(), bytes, &why);
    REQUIRE_MESSAGE(loaded != nullptr, why);
    CHECK_FALSE(loaded->inOutfallDungeon());
    CHECK_FALSE(loaded->epilogueSeen());
    CHECK(loaded->casebook().readCount() >= 9);

    // THE CASE COMES BACK OPEN. At 383b1018 the Drowned Hold closed it, and
    // the file says so -- read straight off its CK image. It closes in the
    // Parlour now, so the load clears it: the trail's ended, the outfall's
    // turned around, and the dungeon's ahead.
    const sim::CasebookRaws* raws = loaded->casebook().raws();
    REQUIRE(raws != nullptr);
    {
        const sim::SaveSection* books = file.find("CASE");
        REQUIRE(books != nullptr);
        sim::savebytes::Reader r(books->bytes);
        REQUIRE(r.head('C', 'S', 1));
        const std::span<const std::uint8_t> ck = r.blob();
        sim::Casebook asSaved;
        asSaved.begin(*raws);
        REQUIRE(asSaved.decodeSave(ck));
        CHECK(asSaved.closed());
    }
    const std::int32_t hold = raws->indexOf("drowned-hold");
    const std::int32_t outfallLead = raws->indexOf("the-outfall");
    REQUIRE(hold >= 0);
    REQUIRE(outfallLead >= 0);
    CHECK_FALSE(loaded->casebook().closed());
    CHECK(loaded->casebook().state(hold) == sim::LeadState::Cold);
    CHECK(loaded->casebook().state(outfallLead) == sim::LeadState::Open);
    CHECK(loaded->casebook().reopened(outfallLead));
    CHECK_FALSE(loaded->canEnterOutfall());

    // It reads like any other save from here: round trip, same hash.
    const std::vector<std::uint8_t> again = loaded->encodeSave(1767268800, &why);
    REQUIRE(!again.empty());
    auto reloaded = render::Session::loadSave(surfaceConfig(), again, &why);
    REQUIRE_MESSAGE(reloaded != nullptr, why);
    CHECK(reloaded->simHash() == loaded->simHash());
    CHECK_FALSE(reloaded->casebook().closed());

    // And the grate's there to go down: one more look at the outfall, the way
    // the walk takes it, and the sawn bars open. The case is still open.
    const sim::Lead& outLead = raws->leads()[static_cast<std::size_t>(outfallLead)];
    (void)reloaded->casebook().look(outLead.site.x, outLead.site.y, outLead.site.band,
                                    reloaded->elapsedSeconds());
    CHECK(reloaded->canEnterOutfall());
    CHECK_FALSE(reloaded->casebook().closed());
}

