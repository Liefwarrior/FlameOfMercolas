// PHASE 15 R3-PLAY: the player critic's round, on the real paths -- the
// swing's reach is the foe's (D1), the Thin Fellow comes round his table and
// is started by the confront (D5), a level-2 death wakes on level 2 (D9),
// the face slips through what you do (D4), the street map isn't read off the
// dungeon's tile numbers (D6), one row one mouth (D12) and a mend before
// the first fight (D17).

#include <doctest/doctest.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/map_view.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/persona.hpp"
#include "granadad/sim/stealth.hpp"
#include "granadad/sim/tile_query.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/watch.hpp"

namespace {

using namespace granadad;
namespace outfall = sim::outfall;

[[nodiscard]] render::SessionConfig dungeonConfig() {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "outfall_dungeon";
    return cfg;
}

[[nodiscard]] render::SessionConfig streetConfig(std::int32_t hour) {
    render::SessionConfig cfg;
    cfg.world = "docks_surface";
    cfg.width = 1280;
    cfg.height = 720;
    cfg.timeOfDay = hour * 3600;
    cfg.timeOfDayGiven = true;
    cfg.openingPage = false;
    cfg.contentDir = content::contentDir();
    return cfg;
}

[[nodiscard]] bool contains(std::string_view text, std::string_view what) {
    return text.find(what) != std::string_view::npos;
}

void armWithCutlass(render::Session& session) {
    REQUIRE(session.tavern().grantItem("cutlass", 1));
    const std::int32_t cutlass = session.tavern().items().indexOf("cutlass");
    REQUIRE(cutlass >= 0);
    REQUIRE(session.tavern().wearItem(cutlass).result == sim::ServiceResult::Served);
}

void putOnFace(render::Session& session, sim::Guise guise) {
    const std::int32_t ring = session.tavern().items().indexOf("ring_of_illusion");
    REQUIRE(ring >= 0);
    if (session.tavern().kit().count(ring) == 0) {
        REQUIRE(session.tavern().grantItem("ring_of_illusion", 1));
    }
    if (!session.tavern().wearingIllusionRing()) {
        (void)session.tavern().wearItem(ring);
    }
    std::string line;
    REQUIRE(session.tavern().setGuise(guise, &line));
    REQUIRE(session.tavern().presentedGuise() == guise);
}

/// A street tile with common folk in sight and no priest's eyes on it, the
/// body stood there facing away from everybody near. False when the hour
/// has nobody.
[[nodiscard]] bool standInACrowd(render::Session& session) {
    const sim::WardPopulation& people = session.people();
    for (const sim::WardActor& mark : people.actors()) {
        if (!mark.visible() || mark.dead || !sim::isPerson(mark.type) ||
            mark.type == sim::WardType::MilitiaWatch ||
            mark.type == sim::WardType::PriestOfTheFlame) {
            continue;
        }
        const std::int32_t offs[4][2] = {{3, 0}, {-3, 0}, {0, 3}, {0, -3}};
        for (const auto& o : offs) {
            const std::int32_t sx = mark.x + o[0];
            const std::int32_t sy = mark.y + o[1];
            if (!session.tiles().standable(sx, sy, mark.band) ||
                people.witnessesInSight(sx, sy, mark.band, sim::kWatchSightTiles, -1) < 2 ||
                people.seerInSight(sx, sy, mark.band, sim::kWatchSightTiles) !=
                    sim::Seer::Stranger) {
                continue;
            }
            session.body().placeAt(sx, sy, mark.band);
            // Back to him: the swing goes into the air, not into a man.
            session.body().setYaw(
                static_cast<sim::Angle>(sim::bearingTo(sx, sy, mark.x, mark.y) + 32768));
            session.stepMany(sim::MoveInput{}, 1);
            return true;
        }
    }
    return false;
}

}  // namespace

// ---------------------------------------------------------------------------
// D1: what can cut you, you can cut back
// ---------------------------------------------------------------------------

TEST_CASE("R3-PLAY D1: the swing reaches every tile a foe swings from, in front of you") {
    render::Session d(dungeonConfig());
    const sim::OutfallDungeon& dungeon = d.dungeon();
    const std::size_t keeper = 2;
    const sim::DungeonFoe foe = dungeon.foes()[keeper];
    for (std::int32_t oy = -1; oy <= 1; ++oy) {
        for (std::int32_t ox = -1; ox <= 1; ++ox) {
            if (ox == 0 && oy == 0) {
                continue;
            }
            CAPTURE(ox);
            CAPTURE(oy);
            const std::int32_t px = sim::q8_tile_centre(foe.x + ox);
            const std::int32_t py = sim::q8_tile_centre(foe.y + oy);
            // The foe's own rule: Chebyshev from his centre to you.
            REQUIRE(std::max(std::abs(sim::q8_tile_centre(foe.x) - px),
                             std::abs(sim::q8_tile_centre(foe.y) - py)) <= sim::kMeleeReach);
            const sim::Angle at = sim::bearingTo(foe.x + ox, foe.y + oy, foe.x, foe.y);
            CHECK(dungeon.foeInSwing(px, py, foe.band, at, sim::kMeleeReach) ==
                  static_cast<std::int32_t>(keeper));
            // Turned your back on him: nothing.
            CHECK(dungeon.foeInSwing(px, py, foe.band, static_cast<sim::Angle>(at + 32768),
                                     sim::kMeleeReach) != static_cast<std::int32_t>(keeper));
        }
    }
}

TEST_CASE("R3-PLAY D1: a knife on the diagonal is cut, and his blow lights the side it came from") {
    render::Session d(dungeonConfig());
    armWithCutlass(d);
    const std::size_t keeper = 2;
    const sim::DungeonFoe foe = d.dungeon().foes()[keeper];
    bool tried = false;
    const std::int32_t diag[4][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    for (const auto& o : diag) {
        const std::int32_t sx = foe.x + o[0];
        const std::int32_t sy = foe.y + o[1];
        if (!d.tiles().standable(sx, sy, foe.band)) {
            continue;
        }
        d.placeBodyAt(sx, sy, foe.band);
        if (d.body().tileX() != sx || d.body().tileY() != sy) {
            continue;
        }
        d.body().setYaw(sim::bearingTo(sx, sy, foe.x, foe.y));
        const std::int32_t before = d.dungeon().foes()[keeper].hp;
        for (int i = 0; i < 6 && d.dungeon().foes()[keeper].hp == before; ++i) {
            d.attackDown();
            d.stepMany(sim::MoveInput{}, 2);
            d.attackUp();
            d.stepMany(sim::MoveInput{}, 40);
            d.placeBodyAt(sx, sy, foe.band);
            d.body().setYaw(sim::bearingTo(sx, sy, d.dungeon().foes()[keeper].x,
                                           d.dungeon().foes()[keeper].y));
        }
        CHECK(d.dungeon().foes()[keeper].hp < before);
        tried = true;
        break;
    }
    REQUIRE_MESSAGE(tried, "no standable diagonal beside the door-keeper");
    // Now let him swing: stand there and the flash names a side.
    // Lane H's flash: a blow restarts the edge's fade, so its steps climb.
    bool flashed = false;
    for (int i = 0; i < 600 && !flashed; ++i) {
        const int before = d.hudFeel().hitSteps;
        d.stepMany(sim::MoveInput{}, 1);
        flashed = d.hudFeel().hitSteps > before;
    }
    CHECK(flashed);
    // He's in front of the eye (we faced him), so the edge is AHEAD.
    CHECK(d.hudFeel().hitSide == static_cast<int>(render::HitSide::Ahead));
}

// ---------------------------------------------------------------------------
// D5: the Thin Fellow's duel
// ---------------------------------------------------------------------------

TEST_CASE("R3-PLAY D5: CONFRONT says his line once and starts the fight") {
    render::Session d(dungeonConfig());
    d.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY, outfall::kLevel2Band);
    d.body().setYaw(sim::kFacingWest);
    d.stepMany(sim::MoveInput{}, 2);
    CHECK(d.interactTarget().verb == "CONFRONT");
    d.interact();
    REQUIRE(d.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    const std::string opening = d.lastMessage();
    CHECK_FALSE(opening.empty());
    // Up and drawing at once, whatever he could see from behind his table.
    CHECK(d.dungeon().foes()[outfall::kThinFellowFoe].awake);
    // The key again, mid-fight, with no ember to open: never the line again.
    d.stepMany(sim::MoveInput{}, 2);
    d.interact();
    CHECK(d.lastMessage().find(opening) == std::string::npos);
}

TEST_CASE("R3-PLAY D5: he comes round the table instead of jamming behind it") {
    render::Session d(dungeonConfig());
    d.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY, outfall::kLevel2Band);
    d.body().setYaw(sim::kFacingWest);
    d.stepMany(sim::MoveInput{}, 2);
    d.interact();
    REQUIRE(d.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    // Where the critic stood (c49): east of him, the table between.
    const std::int32_t sx = 63;
    const std::int32_t sy = 58;
    REQUIRE(d.tiles().standable(sx, sy, outfall::kLevel2Band));
    d.placeBodyAt(sx, sy, outfall::kLevel2Band);
    d.body().setYaw(sim::kFacingWest);
    // No refills: the walk round the table is his to make on the blood you
    // brought. A man still jammed behind it can't reach you to cut you, so
    // you're on your feet when he arrives, or he never came round at all.
    const std::int32_t hpAtStart = d.tavern().playerHp();
    bool reached = false;
    int steps = 0;
    for (; steps < 600 && !reached && !d.deathCeremonyUp(); ++steps) {
        d.stepMany(sim::MoveInput{}, 1);
        const sim::DungeonFoe& tf = d.dungeon().foes()[outfall::kThinFellowFoe];
        reached = std::max(std::abs(tf.x - sx), std::abs(tf.y - sy)) <= 1;
    }
    MESSAGE("round the table in " << steps << " steps; hp " << hpAtStart << " -> "
                                  << d.tavern().playerHp());
    CHECK(reached);
    CHECK_FALSE(d.deathCeremonyUp());
    CHECK(d.tavern().playerHp() > 0);
}

// ---------------------------------------------------------------------------
// D9: a level-2 death wakes on level 2
// ---------------------------------------------------------------------------

TEST_CASE("R3-PLAY D9: put down before the Parlour, you wake at the stair's foot on level 2") {
    render::Session d(dungeonConfig());
    const std::size_t keeper = 2;
    const sim::DungeonFoe foe = d.dungeon().foes()[keeper];
    d.tavern().setPlayerHealth(1, d.tavern().playerHpMax());
    d.placeBodyAt(foe.x + 1, foe.y, foe.band);
    for (int i = 0; i < 1500 && !d.deathCeremonyUp(); ++i) {
        d.stepMany(sim::MoveInput{}, 1);
    }
    REQUIRE(d.deathCeremonyUp());
    REQUIRE((d.dungeon().roomsSeenMask() & (1U << 7)) == 0U);
    CHECK(d.body().band() == outfall::kLevel2Band);
    CHECK(d.body().tileX() == outfall::kStairTileX);
    CHECK(d.body().tileY() == outfall::kStairTileY);
    CHECK(contains(d.lastMessage(), "FOOT OF THE STAIR"));
}

// ---------------------------------------------------------------------------
// D6: no street underground
// ---------------------------------------------------------------------------

TEST_CASE("R3-PLAY D6: under the ward the street is reckoned from the quay grate") {
    render::Session d(dungeonConfig());
    d.placeBodyAt(outfall::kEntryTileX, outfall::kEntryTileY, outfall::kLevel1Band);
    d.stepMany(sim::MoveInput{}, 2);
    const render::Session::Reckon at = d.reckonPoint();
    CHECK(at.underground);
    CHECK(at.x == outfall::kSurfaceOutfallX);
    CHECK(at.y == outfall::kSurfaceOutfallY);
    // No street place under any dungeon tile, whatever its numbers say.
    for (std::int32_t y = 40; y <= 68; ++y) {
        for (std::int32_t x = 40; x <= 108; ++x) {
            REQUIRE(d.bodyPlaceUnder(x, y) < 0);
        }
    }
    // The crosshair names the room's things or nothing -- never a building.
    for (std::int32_t turn = 0; turn < 8; ++turn) {
        d.body().setYaw(static_cast<sim::Angle>(turn * 8192));
        const render::Session::InteractTarget aim = d.interactTarget();
        for (const render::MapPlace& place : render::mapPlaces()) {
            CHECK(aim.subject != place.name);
        }
    }
    // And the street map won't walk you out from under it.
    CHECK(d.travelRefusal() == "NOT FROM UNDER THE WARD.");
    // M asks "where am I": down here the answer is the room, not the street
    // over the grate -- lane M's local map, the Outfall's own, names the room.
    d.toggleDistrictMap();
    REQUIRE(d.districtMapOpen());
    CHECK(d.mapView() == render::MapScreenView::Local);
    std::string where = d.localMapState().where;
    std::transform(where.begin(), where.end(), where.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    CHECK(contains(where, "GRATE ARM"));
}

TEST_CASE("R3-PLAY D6: one resolver -- nothing up top answers for a tile underground") {
    // The journal's "last met", the map's cursor and the body's own place all
    // come through Session::placeAtTile; underground it names nothing, and the
    // reckon point (what a talk's site is written as) is a surface tile that
    // does resolve.
    render::Session d(dungeonConfig());
    const render::Session::Reckon at = d.reckonPoint();
    REQUIRE(at.underground);
    const int grate = render::Session::placeAtTile(at.x, at.y, 4, false);
    CHECK(grate >= 0);
    for (std::int32_t y = 40; y <= 68; ++y) {
        for (std::int32_t x = 40; x <= 108; ++x) {
            REQUIRE(render::Session::placeAtTile(x, y, 4, true) < 0);
        }
    }
}

// ---------------------------------------------------------------------------
// THE KEY DOES WHAT THE RETICLE NAMES (r3-stage's finding)
// ---------------------------------------------------------------------------

TEST_CASE("R3-PLAY: under the ward, E acts on exactly what the prompt names") {
    render::Session d(dungeonConfig());
    // Every stand round the Parlour: the prompt says CONFRONT exactly where
    // the sim's own answer is the Thin Fellow -- one source, both readers.
    std::int32_t quietX = -1;
    std::int32_t quietY = -1;
    std::int32_t confrontX = -1;
    std::int32_t confrontY = -1;
    for (std::int32_t y = outfall::kThinFellowY - 8; y <= outfall::kThinFellowY + 8; ++y) {
        for (std::int32_t x = outfall::kThinFellowX - 8; x <= outfall::kThinFellowX + 8; ++x) {
            if (!d.tiles().standable(x, y, outfall::kLevel2Band) ||
                d.tiles().climbable(x, y, outfall::kLevel2Band)) {
                continue;
            }
            d.placeBodyAt(x, y, outfall::kLevel2Band);
            const render::Session::InteractTarget aim = d.interactTarget();
            using Act = render::Session::InteractTarget::Act;
            if (aim.act == Act::Rest || aim.act == Act::Stair || aim.act == Act::Ember) {
                continue;  // a stand that outranks him (the basin): named, and done
            }
            const bool his = d.dungeon().interactSpotAt(x, y, outfall::kLevel2Band).spot ==
                             sim::DungeonSpot::ThinFellow;
            INFO("stand " << x << "," << y << " prompt " << aim.verb << " " << aim.subject);
            REQUIRE((aim.verb == "CONFRONT" && aim.subject == "THE THIN FELLOW") == his);
            const std::int32_t dx = std::abs(x - outfall::kThinFellowX);
            const std::int32_t dy = std::abs(y - outfall::kThinFellowY);
            if (!his && aim.verb != "CONFRONT" && std::max(dx, dy) <= 6 && quietX < 0 &&
                d.dungeon().interactSpotAt(x, y, outfall::kLevel2Band).spot ==
                    sim::DungeonSpot::None) {
                quietX = x;
                quietY = y;
            }
            if (his && confrontX < 0) {
                confrontX = x;
                confrontY = y;
            }
        }
    }
    REQUIRE(quietX >= 0);
    REQUIRE(confrontX >= 0);
    // The critic's stand (c52): five off his post, round the table. It names
    // him now -- the reach the key always had -- so the press is no surprise.
    d.placeBodyAt(63, 60, outfall::kLevel2Band);
    d.body().setYaw(sim::kFacingWest);
    CHECK(d.interactTarget().verb == "CONFRONT");
    // A press where the prompt doesn't name him leaves him at his table.
    d.placeBodyAt(quietX, quietY, outfall::kLevel2Band);
    d.interact();
    CHECK(d.dungeon().thinFellowState() == sim::DungeonBossState::Waiting);
    // Where it does, the fight is on.
    d.placeBodyAt(confrontX, confrontY, outfall::kLevel2Band);
    REQUIRE(d.interactTarget().verb == "CONFRONT");
    d.interact();
    CHECK(d.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
}

TEST_CASE("R3-PLAY: an EXAMINE prompt over a clue reads that clue on the key") {
    render::Session d(dungeonConfig());
    // The first stand on level 1 the sim reads a clue from.
    std::int32_t cx = -1;
    std::int32_t cy = -1;
    std::int32_t clue = -1;
    for (std::int32_t y = 36; y <= 70 && clue < 0; ++y) {
        for (std::int32_t x = 36; x <= 110 && clue < 0; ++x) {
            if (!d.tiles().standable(x, y, outfall::kLevel1Band) ||
                d.tiles().climbable(x, y, outfall::kLevel1Band) ||
                std::abs(x - outfall::kEntryTileX) + std::abs(y - outfall::kEntryTileY) <= 2) {
                continue;  // (the sawn bars' own stand: CLIMB outranks the read there)
            }
            const sim::DungeonSpotAt at = d.dungeon().examineSpotAt(x, y, outfall::kLevel1Band);
            if (at.spot == sim::DungeonSpot::Clue &&
                d.dungeon().interactSpotAt(x, y, outfall::kLevel1Band).spot ==
                    sim::DungeonSpot::None) {
                cx = x;
                cy = y;
                clue = at.clue;
            }
        }
    }
    REQUIRE(clue >= 0);
    d.placeBodyAt(cx, cy, outfall::kLevel1Band);
    // R3-STAGE: the prompt sits on the clue's prop, so turn till it's in
    // the eye -- the read is the sim's clue either way.
    for (std::int32_t yaw = 0; yaw < 65536 && d.interactTarget().verb != "EXAMINE"; yaw += 512) {
        d.body().setYaw(yaw);
    }
    const render::Session::InteractTarget aim = d.interactTarget();
    REQUIRE(aim.verb == "EXAMINE");
    const std::uint32_t bit = 1U << static_cast<std::uint32_t>(clue);
    REQUIRE((d.dungeon().cluesReadMask() & bit) == 0U);
    d.interact();
    CHECK((d.dungeon().cluesReadMask() & bit) != 0U);
}

TEST_CASE("R3-PLAY: you land facing into the Grate Arm") {
    render::Session d(dungeonConfig());
    CHECK(d.body().yaw() == outfall::kEntryYaw);
    // Down the room: a clear run of floor ahead, not the wall at your back.
    std::int32_t run = 0;
    for (std::int32_t step = 1; step <= 12; ++step) {
        const std::int32_t x = outfall::kEntryTileX +
                               (sim::forward_x_q16(outfall::kEntryYaw) > 0 ? step : 0) -
                               (sim::forward_x_q16(outfall::kEntryYaw) < 0 ? step : 0);
        const std::int32_t y = outfall::kEntryTileY +
                               (sim::forward_y_q16(outfall::kEntryYaw) > 0 ? step : 0) -
                               (sim::forward_y_q16(outfall::kEntryYaw) < 0 ? step : 0);
        if (!d.tiles().standable(x, y, outfall::kLevel1Band)) {
            break;
        }
        ++run;
    }
    CHECK(run >= 8);
}

// ---------------------------------------------------------------------------
// D17: a mend point before the first fight
// ---------------------------------------------------------------------------

TEST_CASE("R3-PLAY D17: the Grate Arm's sacking mends you before the first fight") {
    render::Session d(dungeonConfig());
    // Before the Junction's rats: the first room, a stand by the sack.
    d.placeBodyAt(outfall::kSackingX + 1, outfall::kSackingY, outfall::kLevel1Band);
    REQUIRE(d.tiles().standable(outfall::kSackingX + 1, outfall::kSackingY, outfall::kLevel1Band));
    d.tavern().setPlayerHealth(40, d.tavern().playerHpMax());
    const render::Session::InteractTarget aim = d.interactTarget();
    CHECK(aim.verb == "LIE UP");
    CHECK(aim.subject == "THE SACKING");
    const int before = d.timeOfDay();
    d.interact();
    CHECK(d.tavern().playerHp() == d.tavern().playerHpMax());
    CHECK(d.timeOfDay() != before);
    CHECK(contains(d.lastMessage(), "SACKING"));
    // A wait still mends nothing -- the owner's SLEEP/WAIT line holds.
    d.tavern().setPlayerHealth(40, d.tavern().playerHpMax());
    d.openWait(false);
    REQUIRE(d.waitOpen());
    d.chooseWaitRow(0);
    CHECK(d.tavern().playerHp() == 40);
}

TEST_CASE("R3-PLAY D12: a bark row said by one speaker is never said by another") {
    render::Session s(streetConfig(16));
    const std::string first = s.ownedBarkLine("street.defer", "street.defer", "INKA", 0);
    REQUIRE_FALSE(first.empty());
    // Same salt, another mouth: a different row.
    const std::string second = s.ownedBarkLine("street.defer", "street.defer", "CREEL", 0);
    REQUIRE_FALSE(second.empty());
    CHECK(second != first);
    // The owner can say his own again.
    CHECK(s.ownedBarkLine("street.defer", "street.defer", "INKA", 0) == first);
    // Spend the table: every row has one owner, then silence for a stranger.
    std::vector<std::string> said{first, second};
    for (int i = 0; i < 40; ++i) {
        const std::string line =
            s.ownedBarkLine("street.defer", "street.defer", "SPEAKER" + std::to_string(i), 0);
        if (line.empty()) {
            break;
        }
        CHECK(std::find(said.begin(), said.end(), line) == said.end());
        said.push_back(line);
    }
    CHECK(s.ownedBarkLine("street.defer", "street.defer", "NOBODY", 0).empty());
}

// ---------------------------------------------------------------------------
// D4: the face slips through what you do
// ---------------------------------------------------------------------------

TEST_CASE("R3-PLAY D4: a priest who throws a punch in front of people loses the face") {
    bool tested = false;
    for (std::int32_t hour = 10; hour < 20 && !tested; ++hour) {
        render::Session s(streetConfig(hour));
        if (!standInACrowd(s)) {
            continue;
        }
        putOnFace(s, sim::Guise::Priest);
        s.stepMany(sim::MoveInput{}, 1);
        s.attackDown();
        s.stepMany(sim::MoveInput{}, 2);
        s.attackUp();
        s.stepMany(sim::MoveInput{}, 2);
        CHECK(s.tavern().presentedGuise() == sim::Guise::None);
        CHECK(s.tavern().lastGuiseBreak() == sim::GuiseBreak::OutOfCharacter);
        tested = true;
    }
    REQUIRE_MESSAGE(tested, "no street hour with a crowd to see it");
}

TEST_CASE("R3-PLAY D4: a dockhand's punch is in character, and the face keeps") {
    bool tested = false;
    for (std::int32_t hour = 10; hour < 20 && !tested; ++hour) {
        render::Session s(streetConfig(hour));
        if (!standInACrowd(s)) {
            continue;
        }
        putOnFace(s, sim::Guise::Dockhand);
        s.stepMany(sim::MoveInput{}, 1);
        s.attackDown();
        s.stepMany(sim::MoveInput{}, 2);
        s.attackUp();
        s.stepMany(sim::MoveInput{}, 2);
        CHECK(s.tavern().presentedGuise() == sim::Guise::Dockhand);
        tested = true;
    }
    REQUIRE_MESSAGE(tested, "no street hour with a crowd to see it");
}

TEST_CASE("R3-PLAY D4: a priest with a bare blade out past a breath loses the face") {
    bool tested = false;
    for (std::int32_t hour = 10; hour < 20 && !tested; ++hour) {
        render::Session s(streetConfig(hour));
        if (!standInACrowd(s)) {
            continue;
        }
        armWithCutlass(s);
        putOnFace(s, sim::Guise::Priest);
        s.stepMany(sim::MoveInput{}, 1);
        // The grip held, never thrown: the hands are up, the steel is out.
        s.attackDown();
        s.stepMany(sim::MoveInput{}, 30);
        REQUIRE(s.tavern().playerHandsUp());
        CHECK(s.tavern().presentedGuise() == sim::Guise::Priest);  // a breath is allowed
        s.stepMany(sim::MoveInput{}, 120);
        if (!s.tavern().playerHandsUp()) {
            continue;  // the grip let go on its own; another hour
        }
        CHECK(s.tavern().presentedGuise() == sim::Guise::None);
        CHECK(s.tavern().lastGuiseBreak() == sim::GuiseBreak::OutOfCharacter);
        tested = true;
    }
    REQUIRE_MESSAGE(tested, "no street hour with a crowd to see it");
}





