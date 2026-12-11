// PHASE 15 (G3) -- THE FIGHT UNDER THE WARD, PLAYED FAIR.
//
// The player critic's run: three knives and a rat woke on the stair's last
// tread and emptied a full bar in two and a half seconds; the Thin Fellow went
// down to two presses of the use key; a death underground was a silent cut;
// the notes page let the knives keep swinging; and every test that crossed the
// dungeon did it on 400 hit points with a top-up before each leg. These pin
// the fix by behaviour, through real Session verbs:
//   - a FRESH MC on their own hit points, never topped up, walks down the
//     stair, crosses the Old Stone, wears the Thin Fellow down to the ember and
//     floors Merle, mending only where the dungeon lets anybody mend
//   - the stair's foot wakes nobody; the door-keeper comes alone
//   - the ember on a fresh Thin Fellow is a wasted moment, not a win, and
//     isn't spent; a hard blow that breaks his guard opens the window
//   - put down under the ward: the epitaph, the bedroll, the line, the dead
//     stay dead and the bosses get their breath back
//   - a page holds the fight still; the wait list won't run with a knife close
//   - the save taken the moment after the ember loads to the same hash

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/playthrough.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/stealth.hpp"

namespace {

using namespace granadad;
namespace outfall = sim::outfall;

constexpr std::size_t kDoorKeeper = 2;
constexpr std::size_t kGlowstoneTwoScar = 3;

[[nodiscard]] render::SessionConfig dungeonConfig() {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "outfall_dungeon";
    return cfg;
}

[[nodiscard]] bool contains(std::string_view text, std::string_view what) {
    return text.find(what) != std::string_view::npos;
}

/// The playthrough's own loadout: the cutlass off Fenner's shelf, worn. The
/// sheet is whatever a new MC has; nothing here touches it.
void armWithCutlass(render::Session& session) {
    REQUIRE(session.tavern().grantItem("cutlass", 1));
    const std::int32_t cutlass = session.tavern().items().indexOf("cutlass");
    REQUIRE(cutlass >= 0);
    REQUIRE(session.tavern().wearItem(cutlass).result == sim::ServiceResult::Served);
}

void tap(render::Session& session) {
    session.attackDown();
    session.stepMany(sim::MoveInput{}, 2);
    session.attackUp();
}

/// Into the Thin Fellow's fight from across his table, looking at him.
void confrontThinFellow(render::Session& session) {
    session.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY, outfall::kLevel2Band);
    session.body().setYaw(sim::kFacingWest);
    session.stepMany(sim::MoveInput{}, 2);
    session.interact();
    REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
}

/// The ward's clock, whole: the day and the second of it. A rest moves it;
/// a death moves it three hours.
[[nodiscard]] std::int64_t clockNow(const render::Session& session) {
    return static_cast<std::int64_t>(session.tavern().dayNumber()) * 86400 +
           session.tavern().timeOfDay();
}

[[nodiscard]] std::int32_t awakeKnives(const render::Session& session) {
    std::int32_t n = 0;
    for (const sim::DungeonFoe& foe : session.dungeon().foes()) {
        if (foe.kind == sim::DungeonFoeKind::SleeveKnife && !foe.down && foe.awake) {
            ++n;
        }
    }
    return n;
}

}  // namespace

TEST_CASE("G3: a fresh MC crosses the Old Stone, the Parlour and Merle on their own blood") {
    render::Session d(dungeonConfig());
    REQUIRE(d.inOutfallDungeon());
    armWithCutlass(d);
    const std::int32_t full = d.tavern().playerHpMax();
    REQUIRE(d.tavern().playerHp() == full);
    const std::int64_t startedAt = clockNow(d);
    std::vector<render::WalkTile> trace;
    std::string why;

    // Along the Grate Arm, the Holdout, and down the stair on foot.
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kHoldoutX, outfall::kHoldoutY,
                                       outfall::kLevel1Band, 2, &why, &trace),
                    why);
    d.interact();
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kStairTileX, outfall::kStairTileY,
                                       outfall::kLevel2Band, 0, &why, &trace),
                    why);
    REQUIRE(d.body().band() == outfall::kLevel2Band);

    // THE FOOT OF THE STAIR: you land and you look. Five seconds and nobody
    // stirs, and it costs nothing.
    d.body().setYaw(sim::kFacingWest);
    d.stepMany(sim::MoveInput{}, 300);
    CHECK(awakeKnives(d) == 0);
    CHECK(d.tavern().playerHp() == full);

    // THE OLD STONE, crossed the way it's laid out to be crossed.
    REQUIRE_MESSAGE(render::clearOldStone(d, &why, &trace), why);
    const std::int32_t afterOldStone = d.tavern().playerHp();
    MESSAGE("after the Old Stone: " << afterOldStone << "/" << full);
    CHECK(afterOldStone > 0);

    // THE PARLOUR: the duel, to the ember.
    REQUIRE_MESSAGE(render::fightBoss(d, true, &why, &trace), why);
    CHECK(d.dungeon().emberSpent());
    CHECK(d.dungeon().sleeveKnifeDropped());
    CHECK(d.casebook().closed());
    MESSAGE("after the Thin Fellow: " << d.tavern().playerHp() << "/" << full);

    // MERLE.
    REQUIRE_MESSAGE(render::fightBoss(d, false, &why, &trace), why);
    CHECK(d.dungeon().ringDropped());
    MESSAGE("after Merle: " << d.tavern().playerHp() << "/" << full);

    // And out through his floor.
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kExitTileX, outfall::kExitTileY,
                                       outfall::kLevel2Band, 1, &why, &trace),
                    why);
    d.interact();
    CHECK(d.hasWorldTransition());
    // Never topped up: the sheet's ceiling is the one the MC came down with.
    CHECK(d.tavern().playerHpMax() == full);
    // And never put down: a death costs three hours of the clock, and the
    // whole run -- the walks, the two mends -- is well inside that.
    MESSAGE("minutes below: " << (clockNow(d) - startedAt) / 60);
    CHECK(clockNow(d) - startedAt < 3 * 3600);
}

TEST_CASE("G3: the door-keeper comes alone, and the two at the glowstone don't turn") {
    render::Session d(dungeonConfig());
    // Into the door-keeper's sight at the stair end.
    d.placeBodyAt(outfall::kStairTileX - 2, outfall::kStairTileY, outfall::kLevel2Band);
    d.body().setYaw(sim::kFacingWest);
    d.stepMany(sim::MoveInput{}, 4);
    const sim::DungeonFoe& keeper = d.dungeon().foes()[kDoorKeeper];
    CHECK(keeper.awake);
    CHECK(awakeKnives(d) == 1);
    // He takes a beat to turn and draw before he moves: nobody's in reach
    // and swinging inside a second.
    const std::int32_t full = d.tavern().playerHp();
    d.stepMany(sim::MoveInput{}, 60);
    CHECK(d.tavern().playerHp() == full);
    // He comes the length of the room; the other two stay at their fire.
    d.stepMany(sim::MoveInput{}, 240);
    CHECK(awakeKnives(d) == 1);
    for (std::size_t i = kGlowstoneTwoScar; i <= kGlowstoneTwoScar + 1; ++i) {
        CHECK_FALSE(d.dungeon().foes()[i].awake);
        CHECK(d.dungeon().foes()[i].rallyIn == 0);
    }
}

TEST_CASE("G3: creep up behind one at the glowstone and he never sees it") {
    render::Session d(dungeonConfig());
    armWithCutlass(d);
    // The door-keeper first, at the stair end: he watches this half of the
    // room, and a careful player deals with him before creeping anywhere.
    d.placeBodyAt(outfall::kStairTileX - 2, outfall::kStairTileY, outfall::kLevel2Band);
    d.stepMany(sim::MoveInput{}, 2);
    REQUIRE(render::duelFoe(d, kDoorKeeper, 0).won);
    REQUIRE(awakeKnives(d) == 0);
    REQUIRE(d.dungeon().foes()[kGlowstoneTwoScar].rallyIn == 0);
    const sim::DungeonFoe target = d.dungeon().foes()[kGlowstoneTwoScar];
    d.toggleCrouch();
    REQUIRE(d.stance() == sim::Stance::Crouched);
    d.placeBodyAt(target.x, target.y + 1, outfall::kLevel2Band);
    d.body().setYaw(sim::kFacingNorth);
    d.stepMany(sim::MoveInput{}, 30);
    // Right behind them, crouched: neither has turned.
    CHECK(awakeKnives(d) == 0);
    // One blow, twice over -- a cutlass from behind finishes a two-scar knife
    // unless it whiffs, and then he's only just turning.
    for (int i = 0; i < 4 && !d.dungeon().foes()[kGlowstoneTwoScar].down &&
                    !d.dungeon().foes()[kGlowstoneTwoScar].awake;
         ++i) {
        tap(d);
        d.stepMany(sim::MoveInput{}, 40);
    }
    CHECK(d.dungeon().foes()[kGlowstoneTwoScar].down);
    // And the one beside him heard nothing.
    CHECK_FALSE(d.dungeon().foes()[kGlowstoneTwoScar + 1].awake);
    // Upright, a step from them, they'd have heard you.
    render::Session loud(dungeonConfig());
    loud.placeBodyAt(target.x, target.y + 1, outfall::kLevel2Band);
    loud.stepMany(sim::MoveInput{}, 4);
    CHECK(loud.dungeon().foes()[kGlowstoneTwoScar].awake);
}

TEST_CASE("G3: the ember on a fresh Thin Fellow is a wasted moment, not a win") {
    render::Session d(dungeonConfig());
    confrontThinFellow(d);
    const std::int32_t tfFull = d.dungeon().thinFellowHp();
    REQUIRE(tfFull == outfall::kThinFellowMaxHp);
    {
        // ROUND 5: no key offered while it would be wasted -- the row says
        // what to do instead, and the press still does what it did.
        const auto prompt = d.interactTarget();
        CHECK(prompt.verb == "WEAR HIM DOWN FIRST");
        CHECK(prompt.keyless);
        CHECK(prompt.subject == "THE THIN FELLOW");
    }
    const std::uint32_t seq = d.dungeon().foes()[outfall::kThinFellowFoe].swingSeq;
    d.interact();
    CHECK(contains(d.lastMessage(), "TOO SOON"));
    CHECK(d.dungeon().emberHeld());
    CHECK_FALSE(d.dungeon().emberSpent());
    CHECK(d.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    CHECK(d.dungeon().thinFellowHp() == tfFull);
    CHECK_FALSE(d.casebook().closed());
    // The moment's his: the swing comes at once.
    d.stepMany(sim::MoveInput{}, 3);
    CHECK(d.dungeon().foes()[outfall::kThinFellowFoe].swingSeq > seq);

    // He's a duel: stand there and he takes you apart.
    const std::int32_t before = d.tavern().playerHp();
    d.stepMany(sim::MoveInput{}, 150);
    CHECK(d.tavern().playerHp() < before);
}

TEST_CASE("PLAY2: safe-to-open is exactly when E takes him, and the first too-soon says why, once") {
    render::Session d(dungeonConfig());
    confrontThinFellow(d);
    // Fresh: in reach, the ember in hand, and NOT safe -- E would slap shut.
    // The row says what to do instead and offers no key, but the ember is
    // still what E reaches for: a too-soon is a choice, not a locked door.
    REQUIRE(d.interactTarget().act == render::Session::InteractTarget::Act::Ember);
    CHECK(d.interactTarget().verb == "WEAR HIM DOWN FIRST");
    CHECK(d.interactTarget().keyless);
    CHECK_FALSE(d.emberSafeToOpen());
    CHECK(d.emberSafeToOpen() == d.dungeon().emberWouldCatch());
    const auto heard = [&d](int steps) {
        bool said = false;
        for (int s = 0; s < steps; ++s) {
            d.stepMany(sim::MoveInput{}, 1);
            said = said || contains(d.lastMessage(), "BLED TO A THIRD");
        }
        return said;
    };
    d.interact();
    CHECK(contains(d.lastMessage(), "TOO SOON"));
    CHECK(contains(d.lastMessage(), "BLED TO A THIRD"));
    // The second slap is just the slap.
    d.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY, outfall::kLevel2Band);
    d.body().setYaw(sim::kFacingWest);
    d.stepMany(sim::MoveInput{}, 1);
    if (d.interactTarget().act == render::Session::InteractTarget::Act::Ember && !d.emberSafeToOpen()) {
        d.interact();
        CHECK_FALSE(heard(6 * sim::kStepsPerSecond));
    }
}

TEST_CASE("G3: worn to a third, or his guard broken, the ember takes him") {
    SUBCASE("worn down") {
        render::Session d(dungeonConfig());
        armWithCutlass(d);
        confrontThinFellow(d);
        bool cued = false;
        for (int i = 0; i < 40 && !d.dungeon().emberWouldCatch(); ++i) {
            d.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY,
                          outfall::kLevel2Band);
            d.body().setYaw(sim::kFacingWest);
            tap(d);
            cued = cued || contains(d.lastMessage(), "NOW THE EMBER");
            d.stepMany(sim::MoveInput{}, 36);
        }
        REQUIRE(d.dungeon().emberWouldCatch());
        CHECK(d.dungeon().thinFellowHp() * outfall::kWornDenominator <=
              outfall::kThinFellowMaxHp * outfall::kWornNumerator);
        CHECK(d.dungeon().thinFellowHp() > 1);
        CHECK(cued);
        d.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY, outfall::kLevel2Band);
        d.body().setYaw(sim::kFacingWest);
        CHECK(d.interactTarget().note == "NOW -- HE'S OPEN");
        d.interact();
        CHECK(d.dungeon().thinFellowState() == sim::DungeonBossState::Settled);
        CHECK(d.dungeon().emberSpent());
    }
    SUBCASE("a held blow breaks his guard -- once he's bled") {
        // R3-PLAY (D5): at full blood a held blow is taken on the blade --
        // it cuts, he doesn't reel, and the ember stays shut. Bled to half,
        // the same blow breaks the guard and that's the window. Several
        // exchanges, never one swing and the use key.
        render::Session d(dungeonConfig());
        armWithCutlass(d);
        confrontThinFellow(d);
        const auto heldBlow = [&d] {
            d.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY,
                          outfall::kLevel2Band);
            d.body().setYaw(sim::kFacingWest);
            d.tavern().setPlayerHealth(d.tavern().playerHpMax(), d.tavern().playerHpMax());
            const std::int32_t was = d.dungeon().thinFellowHp();
            d.attackDown();
            d.stepMany(sim::MoveInput{}, 30);
            d.attackUp();
            const bool landed = d.dungeon().thinFellowHp() < was;
            if (d.dungeon().foes()[outfall::kThinFellowFoe].staggerIn == 0) {
                d.stepMany(sim::MoveInput{}, 120);  // wind back
            }
            return landed;
        };
        // The first held blow that lands, at full blood: it cuts, his guard
        // holds, and the ember's still a waste.
        int blows = 0;
        while (blows < 8 && d.dungeon().thinFellowHp() == outfall::kThinFellowMaxHp) {
            (void)heldBlow();
            ++blows;
        }
        REQUIRE(d.dungeon().thinFellowHp() < outfall::kThinFellowMaxHp);
        CHECK(d.dungeon().foes()[outfall::kThinFellowFoe].staggerIn == 0);
        CHECK(contains(d.lastMessage(), "GUARD HOLDS"));
        CHECK_FALSE(d.dungeon().emberWouldCatch());
        // Taps to bleed him under half...
        for (int i = 0; i < 60 && !sim::thinFellowGuardBreaks(d.dungeon().thinFellowHp(),
                                                               outfall::kThinFellowMaxHp);
             ++i) {
            d.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY,
                          outfall::kLevel2Band);
            d.body().setYaw(sim::kFacingWest);
            d.tavern().setPlayerHealth(d.tavern().playerHpMax(), d.tavern().playerHpMax());
            tap(d);
            ++blows;
            d.stepMany(sim::MoveInput{}, 36);
        }
        REQUIRE(sim::thinFellowGuardBreaks(d.dungeon().thinFellowHp(),
                                           outfall::kThinFellowMaxHp));
        // ...and the held blow that breaks it -- or he's worn by now; either
        // way the ember's earned, several exchanges in.
        for (int i = 0; i < 8 && !d.dungeon().emberWouldCatch(); ++i) {
            (void)heldBlow();
            ++blows;
        }
        CHECK(blows >= 3);
        REQUIRE(d.dungeon().emberWouldCatch());
        d.interact();
        CHECK(d.dungeon().thinFellowState() == sim::DungeonBossState::Settled);
    }
}

TEST_CASE("G3: put down under the ward is an occasion, and you wake somewhere fair") {
    SUBCASE("below the stair: level 2's own basin (R3-PLAY D9)") {
        render::Session d(dungeonConfig());
        armWithCutlass(d);
        // A knife already finished stays finished; the Thin Fellow's fight
        // gets going and goes badly.
        d.placeBodyAt(outfall::kStairTileX - 2, outfall::kStairTileY, outfall::kLevel2Band);
        d.stepMany(sim::MoveInput{}, 2);
        std::string why;
        const render::DuelOutcome keeper = render::duelFoe(d, kDoorKeeper, 0);
        REQUIRE(keeper.won);
        confrontThinFellow(d);
        d.tavern().setPlayerHealth(1, d.tavern().playerHpMax());
        for (int i = 0; i < 1200 && !d.deathCeremonyUp(); ++i) {
            d.stepMany(sim::MoveInput{}, 1);
        }
        REQUIRE(d.deathCeremonyUp());
        CHECK(d.deathEpitaphTop() == "PUT DOWN IN THE PARLOUR.");
        CHECK(d.deathEpitaphBottom() == "BY THE THIN FELLOW. BY STEEL.");
        // R3-PLAY (D9): a level-2 death wakes on level 2 -- he got as far as
        // the Parlour, so the Parlour's basin, not a level's walk back.
        CHECK(d.body().band() == outfall::kLevel2Band);
        CHECK(sim::OutfallDungeon::atBasin(d.body().tileX(), d.body().tileY(),
                                           d.body().band()));
        CHECK(contains(d.lastMessage(), "PARLOUR BASIN"));
        CHECK(d.tavern().playerHp() == d.tavern().playerHpMax());
        // The dead stay dead; the boss is back to talking, whole.
        CHECK(d.dungeon().foes()[kDoorKeeper].down);
        CHECK(d.dungeon().thinFellowState() == sim::DungeonBossState::Waiting);
        CHECK(d.dungeon().thinFellowHp() == outfall::kThinFellowMaxHp);
        CHECK(d.dungeon().emberHeld());
        // The line outlives the veil.
        d.stepMany(sim::MoveInput{}, 300);
        CHECK_FALSE(d.deathCeremonyUp());
        CHECK(contains(d.lastMessage(), "PARLOUR BASIN"));
    }
    SUBCASE("above it: the sawn bars") {
        render::Session d(dungeonConfig());
        // The Junction's rats.
        const sim::DungeonFoe rat = d.dungeon().foes()[5];
        d.tavern().setPlayerHealth(1, d.tavern().playerHpMax());
        d.placeBodyAt(rat.x, rat.y - 1, rat.band);
        for (int i = 0; i < 1200 && !d.deathCeremonyUp(); ++i) {
            d.stepMany(sim::MoveInput{}, 1);
        }
        REQUIRE(d.deathCeremonyUp());
        CHECK(contains(d.deathEpitaphBottom(), "BY TEETH."));
        CHECK(d.body().tileX() == outfall::kEntryTileX);
        CHECK(d.body().tileY() == outfall::kEntryTileY);
        CHECK(contains(d.lastMessage(), "SAWN BARS"));
    }
}

TEST_CASE("G3: a page holds the fight under the ward still") {
    render::Session d(dungeonConfig());
    confrontThinFellow(d);
    d.stepMany(sim::MoveInput{}, 10);
    const sim::DungeonFoe before = d.dungeon().foes()[outfall::kThinFellowFoe];
    const std::int32_t hp = d.tavern().playerHp();
    // The notes.
    d.toggleMenu();
    REQUIRE(d.menuOpen());
    d.stepMany(sim::MoveInput{}, 600);
    CHECK(d.tavern().playerHp() == hp);
    CHECK(d.dungeon().foes()[outfall::kThinFellowFoe].swingIn == before.swingIn);
    CHECK(d.dungeon().foes()[outfall::kThinFellowFoe].swingSeq == before.swingSeq);
    d.toggleMenu();
    REQUIRE_FALSE(d.menuOpen());
    // The front page too.
    d.togglePause();
    REQUIRE(d.pauseOpen());
    d.stepMany(sim::MoveInput{}, 600);
    CHECK(d.tavern().playerHp() == hp);
    d.togglePause();
    REQUIRE_FALSE(d.pauseOpen());
    // Closed, it goes on.
    d.stepMany(sim::MoveInput{}, 600);
    CHECK(d.dungeon().foes()[outfall::kThinFellowFoe].swingSeq > before.swingSeq);
}

TEST_CASE("G3: the bedroll and the basin mend you, but not with a knife close") {
    render::Session d(dungeonConfig());
    d.tavern().setPlayerHealth(20, d.tavern().playerHpMax());
    // The basin, the Thin Fellow still at his table, waiting.
    d.placeBodyAt(outfall::kBasinX, outfall::kBasinY, outfall::kLevel2Band);
    d.stepMany(sim::MoveInput{}, 2);
    CHECK(d.interactTarget().subject == "THE BASIN");
    const std::int32_t clock = d.timeOfDay();
    d.interact();
    CHECK(d.tavern().playerHp() == d.tavern().playerHpMax());
    CHECK(d.timeOfDay() != clock);
    // Not in the middle of his fight.
    confrontThinFellow(d);
    d.tavern().setPlayerHealth(20, d.tavern().playerHpMax());
    d.placeBodyAt(outfall::kBasinX, outfall::kBasinY, outfall::kLevel2Band);
    d.interact();
    CHECK(d.tavern().playerHp() < d.tavern().playerHpMax());
    // The bedroll, with the door-keeper hunting you: no; nobody near: yes.
    render::Session b(dungeonConfig());
    b.tavern().setPlayerHealth(20, b.tavern().playerHpMax());
    b.placeBodyAt(outfall::kBedrollX, outfall::kBedrollY, outfall::kLevel1Band);
    b.stepMany(sim::MoveInput{}, 2);
    CHECK(b.interactTarget().verb == "LIE UP");
    b.interact();
    CHECK(b.tavern().playerHp() == b.tavern().playerHpMax());
    CHECK(contains(b.lastMessage(), "WHOLE"));
}

TEST_CASE("G3: the wait list won't run with a knife coming") {
    render::Session d(dungeonConfig());
    d.placeBodyAt(outfall::kStairTileX - 2, outfall::kStairTileY, outfall::kLevel2Band);
    d.stepMany(sim::MoveInput{}, 100);
    REQUIRE(d.dungeon().foes()[kDoorKeeper].awake);
    CHECK(d.waitRefusal() == "NOT WITH A KNIFE THIS CLOSE.");
}

TEST_CASE("G3: the save taken the moment after the ember loads to the same hash") {
    // The --dungeon=escape capture's own staging, to the step: the fight
    // started, the Thin Fellow worn, the ember opened, then the eye turned on
    // the gap -- and the save taken there, with nothing stepped since.
    render::Session session(dungeonConfig());
    session.placeBodyAt(62, 58, outfall::kLevel2Band);
    session.body().setYaw(sim::kFacingWest);
    session.stepMany(sim::MoveInput{}, 4);
    session.interact();
    for (int i = 0; i < 40 && !session.dungeon().emberWouldCatch(); ++i) {
        const sim::DungeonFoe thin = session.dungeon().foes()[outfall::kThinFellowFoe];
        session.placeBodyAt(thin.x + 1, thin.y, thin.band);
        session.body().setYaw(sim::kFacingWest);
        tap(session);
        session.stepMany(sim::MoveInput{}, 36);
    }
    REQUIRE(session.dungeon().emberWouldCatch());
    const sim::DungeonFoe thin = session.dungeon().foes()[outfall::kThinFellowFoe];
    session.placeBodyAt(thin.x + 1, thin.y, thin.band);
    session.body().setYaw(sim::bearingTo(thin.x + 1, thin.y, thin.x, thin.y));
    session.interact();
    REQUIRE(session.dungeon().emberSpent());
    session.placeBodyAt(62, 61, outfall::kLevel2Band);
    session.body().setYaw(sim::kFacingSouth);
    session.body().setPitch(-700);
    std::string why;
    const std::vector<std::uint8_t> bytes = session.encodeSave(1767268800, &why);
    REQUIRE_MESSAGE(!bytes.empty(), why);
    auto reloaded = render::Session::loadSave(dungeonConfig(), bytes, &why);
    REQUIRE_MESSAGE(reloaded != nullptr, why);
    CHECK(reloaded->simHash() == session.simHash());
    CHECK(reloaded->dungeon().emberSpent());
    session.stepMany(sim::MoveInput{}, 120);
    reloaded->stepMany(sim::MoveInput{}, 120);
    CHECK(reloaded->simHash() == session.simHash());

    // And the entry capture's: placed by the bars, nothing stepped.
    render::Session entry(dungeonConfig());
    entry.placeBodyAt(46, 45, outfall::kLevel1Band);
    const std::vector<std::uint8_t> entryBytes = entry.encodeSave(1767268800, &why);
    REQUIRE(!entryBytes.empty());
    auto entryBack = render::Session::loadSave(dungeonConfig(), entryBytes, &why);
    REQUIRE(entryBack != nullptr);
    CHECK(entryBack->simHash() == entry.simHash());
}


TEST_CASE("G3: bare-handed it's harder, and still a fight you can win") {
    // No cutlass: fists, the new MC's own sheet, nothing topped up. The same
    // careful play costs far more blood -- and still comes out standing.
    render::Session d(dungeonConfig());
    const std::int32_t full = d.tavern().playerHpMax();
    const std::int64_t startedAt = clockNow(d);
    std::string why;
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kStairTileX, outfall::kStairTileY,
                                       outfall::kLevel2Band, 0, &why),
                    why);
    REQUIRE_MESSAGE(render::clearOldStone(d, &why), why);
    MESSAGE("fists, after the Old Stone: " << d.tavern().playerHp() << "/" << full);
    REQUIRE_MESSAGE(render::fightBoss(d, true, &why), why);
    MESSAGE("fists, after the Thin Fellow: " << d.tavern().playerHp() << "/" << full);
    REQUIRE_MESSAGE(render::fightBoss(d, false, &why), why);
    MESSAGE("fists, after Merle: " << d.tavern().playerHp() << "/" << full);
    CHECK(clockNow(d) - startedAt < 3 * 3600);
}
// R3 (auditor finding 3): THE TELL IS REAL, AND IT'S ENOUGH. Every swing a
// foe throws is preceded by the pose the renderer draws for it
// (OutfallDungeon::tellOf == WindUp) for the whole of kFoeTellSteps -- so a
// player who reads the pose, a quarter second late, gets the guard up in
// time. The one exception is ruled: the ember opened too soon hands him a
// free swing (openEmberOn), and that one comes without a tell.
TEST_CASE("R3: every swing is told first, and a foe still closing never shows it") {
    render::Session d(dungeonConfig());
    confrontThinFellow(d);
    const std::size_t tf = outfall::kThinFellowFoe;
    std::uint32_t seq = d.dungeon().foes()[tf].swingSeq;
    std::int32_t toldFor = 0;
    std::int32_t swings = 0;
    for (int n = 0; n < 900; ++n) {
        d.tavern().setPlayerHealth(d.tavern().playerHpMax(), d.tavern().playerHpMax());
        d.stepMany(sim::MoveInput{}, 1);
        const sim::DungeonFoe& f = d.dungeon().foes()[tf];
        if (f.swingSeq != seq) {
            seq = f.swingSeq;
            ++swings;
            CHECK(toldFor >= outfall::kFoeTellSteps - 1);
            toldFor = 0;
            continue;
        }
        toldFor = d.dungeon().tellOf(tf) == sim::FoeTell::WindUp ? toldFor + 1 : 0;
    }
    CHECK(swings >= 8);

    // The door-keeper coming the length of the Old Stone: up and ready the
    // whole way, never drawn back till he's in reach.
    render::Session k(dungeonConfig());
    k.placeBodyAt(outfall::kStairTileX - 2, outfall::kStairTileY, outfall::kLevel2Band);
    k.body().setYaw(sim::kFacingWest);
    bool woke = false;
    for (int n = 0; n < 600; ++n) {
        k.stepMany(sim::MoveInput{}, 1);
        const sim::DungeonFoe& f = k.dungeon().foes()[kDoorKeeper];
        woke = woke || f.awake;
        const std::int32_t gap = std::max(std::abs(f.x - k.body().tileX()),
                                          std::abs(f.y - k.body().tileY()));
        if (gap > 1) {
            CHECK(k.dungeon().tellOf(kDoorKeeper) != sim::FoeTell::WindUp);
        }
    }
    CHECK(woke);
}

TEST_CASE("R3: the duel reads the tell, late, and turns like a hand on a mouse") {
    // Played by duelFoe: the knife at the stair end, fought on a fresh MC's
    // blood. It must win, must have raised the guard on the tell, and the
    // body's yaw must never have jumped more than a full turn a second.
    render::Session d(dungeonConfig());
    armWithCutlass(d);
    d.placeBodyAt(outfall::kStairTileX - 2, outfall::kStairTileY, outfall::kLevel2Band);
    d.stepMany(sim::MoveInput{}, 2);
    const std::int32_t full = d.tavern().playerHp();
    const render::DuelOutcome duel = render::duelFoe(d, kDoorKeeper, 0);
    MESSAGE("door-keeper: swings " << duel.swings << ", guards " << duel.guards << ", lost "
                                   << duel.hpLost << "/" << full);
    CHECK(duel.won);
    CHECK_FALSE(duel.putDown);
    CHECK(duel.guards > 0);
    CHECK(duel.hpLost < full);
}

TEST_CASE("PLAY2: under the ward the case row names a room down here, before and after the ember") {
    // The critic's Parlour: the ember shut the case with a street lead
    // still open, and the corner read "CASE 10/12 > BRANN'S CHANDLERY" with
    // the ribbon on THE CUT. Down here the row names the way on, or nothing
    // -- never a shop up top.
    render::Session d(dungeonConfig());
    d.stepMany(sim::MoveInput{}, 2);
    REQUIRE(d.casebook().active());
    const auto noStreet = [&d](const std::string& row) {
        INFO(row);
        for (const sim::Lead& lead : d.casebook().raws()->leads()) {
            CHECK(row.find(" > " + lead.place) == std::string::npos);
        }
    };
    noStreet(d.caseLine());
    armWithCutlass(d);
    confrontThinFellow(d);
    for (int i = 0; i < 60 && !d.dungeon().emberWouldCatch(); ++i) {
        d.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY, outfall::kLevel2Band);
        d.body().setYaw(sim::kFacingWest);
        d.tavern().setPlayerHealth(d.tavern().playerHpMax(), d.tavern().playerHpMax());
        tap(d);
        d.stepMany(sim::MoveInput{}, 36);
    }
    REQUIRE(d.dungeon().emberWouldCatch());
    d.interact();
    d.stepMany(sim::MoveInput{}, 30);
    REQUIRE(d.dungeon().thinFellowState() == sim::DungeonBossState::Settled);
    noStreet(d.caseLine());
    // And it agrees with the ribbon's room when there is one.
    const std::string row = d.caseLine();
    const std::size_t at = row.find(" > ");
    REQUIRE(at != std::string::npos);
    CHECK(d.pullLineNow().find(row.substr(at + 3)) != std::string::npos);
}
