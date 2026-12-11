// PHASE 15+ (A4) -- THE DIAL, IN A REAL FIGHT UNDER THE WARD.
//
// The auditor's round-4 finding: the difficulty dial scaled the Gull's
// wind-ups and every landed blow, but the dungeon's foes kept their own tell
// (dungeon.hpp kFoeTellSteps / kFoeWindUpSteps), so the Thin Fellow gave the
// same read window at -100 and +100, and nothing showed the dial moving a
// fight at all. These pin both, through the Session and the scripted duel
// driver -- the hand that reads the pose a quarter second late:
//   - the tell a foe shows before every swing is scaleTellSteps of the tuned
//     30 steps: longer on the gentle side, shorter on the hard one, and at 0
//     exactly the 30 it always was
//   - the Thin Fellow's duel, played the same way from the same seed, comes
//     out with different numbers at -100 and +100, gentler on the gentle
//     side -- and at 0 it reproduces the numbers the game had before the
//     dial reached the dungeon, to the step and to the hash

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/playthrough.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/difficulty.hpp"
#include "granadad/sim/dungeon.hpp"

namespace {

using namespace granadad;
namespace outfall = sim::outfall;

[[nodiscard]] render::SessionConfig dungeonConfig() {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "outfall_dungeon";
    return cfg;
}

void armWithCutlass(render::Session& session) {
    REQUIRE(session.tavern().grantItem("cutlass", 1));
    const std::int32_t cutlass = session.tavern().items().indexOf("cutlass");
    REQUIRE(cutlass >= 0);
    REQUIRE(session.tavern().wearItem(cutlass).result == sim::ServiceResult::Served);
}

/// Into the Thin Fellow's fight from across his table, looking at him.
void confrontThinFellow(render::Session& session) {
    session.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY, outfall::kLevel2Band);
    session.body().setYaw(sim::kFacingWest);
    session.stepMany(sim::MoveInput{}, 2);
    session.interact();
    REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
}

/// How long the Thin Fellow showed his tell before each of his first `swings`
/// swings, with the MC standing still behind a raised guard (so the blows are
/// taken on it and nobody goes down). Also the steps from the fight starting
/// to his first swing -- his wind-up.
struct TellRead {
    std::vector<std::int32_t> toldFor;
    std::int32_t firstSwingAfter = -1;
};

[[nodiscard]] TellRead readTells(std::int32_t dial, int swings) {
    TellRead out;
    render::Session d(dungeonConfig());
    d.setDifficulty(dial);
    armWithCutlass(d);
    confrontThinFellow(d);
    d.setBlocking(true);
    const std::size_t tf = outfall::kThinFellowFoe;
    std::uint32_t seq = d.dungeon().foes()[tf].swingSeq;
    std::int32_t told = 0;
    for (std::int32_t n = 1; n <= 3000 && static_cast<int>(out.toldFor.size()) < swings; ++n) {
        d.stepMany(sim::MoveInput{}, 1);
        const sim::DungeonFoe& f = d.dungeon().foes()[tf];
        if (f.swingSeq != seq) {
            seq = f.swingSeq;
            if (out.firstSwingAfter < 0) {
                out.firstSwingAfter = n;
            }
            out.toldFor.push_back(told);
            told = 0;
            continue;
        }
        told = d.dungeon().tellOf(tf) == sim::FoeTell::WindUp ? told + 1 : 0;
    }
    d.setBlocking(false);
    return out;
}

[[nodiscard]] std::int64_t clockNow(const render::Session& session) {
    return static_cast<std::int64_t>(session.tavern().dayNumber()) * 86400 +
           session.tavern().timeOfDay();
}

// Today's duel at 0, pinned (see the second case).
// Measured on 79a7a26c -- before the dial reached the dungeon -- on both
// toolchains: 3 swings, 1 guard, 11 hp, 2 s, 0x42B0990183495EB7.
// PHASE 15+ FEEL re-pinned it on lane/p15p-feel: the duel itself changed
// (guard, then answer -- the scripted hand swings on the opening and the
// answer lands triple), so today's fair duel is shorter. The dial at 0 is
// still the identity: these are the same with and without the dial wired.
constexpr std::int32_t kFairSwings = 1;
constexpr std::int32_t kFairGuards = 1;
constexpr std::int32_t kFairHpLost = 6;
constexpr std::int64_t kFairSeconds = 1;
constexpr std::uint64_t kFairHash = 0x200DC2E7E47708A9ULL;
/// PLAY2: and the brutal end's, pinned once the Hard Guard table
/// (difficulty.hpp) went in -- a caught blow no longer costs the full 2x.
/// Before it: lost 54, hash 0x43349181F7A7FBA9. Provisional with the table.
constexpr std::int32_t kHardHpLost = 33;
constexpr std::uint64_t kHardHash = 0x7147643B7CE7022AULL;

/// THE THIN FELLOW'S DUEL, played by the scripted hand (duelFoe: reads the
/// tell 15 steps late, guards on it, taps when the hand's free, opens the
/// ember when the crosshair says he's open). The ember comes off the Holdout
/// the way a player gets it; the MC is fresh and never topped up.
struct DuelRun {
    render::DuelOutcome duel;
    std::int32_t hpAfter = 0;
    std::int32_t hpMax = 0;
    /// The ward's clock across the duel, in whole seconds.
    std::int64_t seconds = 0;
    std::uint64_t hash = 0;
    bool settled = false;
};

[[nodiscard]] DuelRun thinFellowDuel(std::int32_t dial) {
    DuelRun out;
    render::Session d(dungeonConfig());
    d.setDifficulty(dial);
    armWithCutlass(d);
    std::string why;
    REQUIRE_MESSAGE(render::walkBodyTo(d, outfall::kHoldoutX, outfall::kHoldoutY,
                                       outfall::kLevel1Band, 2, &why),
                    why);
    d.interact();
    REQUIRE(d.dungeon().emberHeld());
    confrontThinFellow(d);
    const std::int64_t before = clockNow(d);
    out.duel = render::duelFoe(d, outfall::kThinFellowFoe, d.tavern().playerHpMax() * 3 / 10);
    out.seconds = clockNow(d) - before;
    out.hpAfter = d.tavern().playerHp();
    out.hpMax = d.tavern().playerHpMax();
    out.hash = d.simHash();
    out.settled = d.dungeon().thinFellowState() == sim::DungeonBossState::Settled;
    return out;
}

}  // namespace

TEST_CASE("A4: the dungeon's tell is on the dial -- longer gentle, shorter hard, 30 at fair") {
    const TellRead fair = readTells(0, 3);
    const TellRead gentle = readTells(-100, 3);
    const TellRead hard = readTells(100, 3);
    REQUIRE(fair.toldFor.size() == 3);
    REQUIRE(gentle.toldFor.size() == 3);
    REQUIRE(hard.toldFor.size() == 3);

    // The tuned numbers through the dial's own arithmetic: identity at 0.
    CHECK(sim::scaleTellSteps(outfall::kFoeTellSteps, 0) == outfall::kFoeTellSteps);
    CHECK(sim::scaleTellSteps(outfall::kFoeWindUpSteps, 0) == outfall::kFoeWindUpSteps);
    const std::int32_t tellGentle = sim::scaleTellSteps(outfall::kFoeTellSteps, -100);
    // PHASE 15+ FEEL R2: the hard side runs its own, steeper curve
    // (foeTellSteps): 22 at +50, 18 at +100 (PLAY2's floor for a hand at a
    // real window -- R2 had 19 and 15); the gentle side is A4's.
    const std::int32_t tellHard = sim::foeTellSteps(100);
    CHECK(tellGentle == 45);
    CHECK(sim::foeTellSteps(-100) == tellGentle);
    CHECK(sim::foeTellSteps(0) == outfall::kFoeTellSteps);
    CHECK(sim::foeTellSteps(50) == 22);
    CHECK(tellHard == 18);
    // A foe still closing never shows it, whichever end the dial is at.
    CHECK(tellGentle < sim::scaleTellSteps(outfall::kFoeWindUpSteps, -100));
    CHECK(tellHard < sim::scaleTellSteps(outfall::kFoeWindUpSteps, 100));

    for (std::size_t i = 0; i < 3; ++i) {
        MESSAGE("swing " << i << ": told for " << gentle.toldFor[i] << " / " << fair.toldFor[i]
                         << " / " << hard.toldFor[i] << " steps (gentle / fair / hard)");
        // What the eye gets, swing by swing: the whole tell, every time.
        CHECK(fair.toldFor[i] == outfall::kFoeTellSteps);
        CHECK(gentle.toldFor[i] == tellGentle);
        CHECK(hard.toldFor[i] == tellHard);
    }
    // And the wind-up before his first swing moves with it.
    MESSAGE("first swing after " << gentle.firstSwingAfter << " / " << fair.firstSwingAfter
                                 << " / " << hard.firstSwingAfter << " steps");
    CHECK(fair.firstSwingAfter == outfall::kFoeWindUpSteps);
    CHECK(gentle.firstSwingAfter == sim::scaleTellSteps(outfall::kFoeWindUpSteps, -100));
    CHECK(hard.firstSwingAfter == sim::scaleTellSteps(outfall::kFoeWindUpSteps, 100));
}

TEST_CASE("A4: the Thin Fellow's duel plays differently off the dial, and exactly as before at 0") {
    const DuelRun fair = thinFellowDuel(0);
    const DuelRun gentle = thinFellowDuel(-100);
    const DuelRun hard = thinFellowDuel(100);
    const auto say = [](const std::string& name, const DuelRun& run) {
        MESSAGE(name << ": won " << run.duel.won << " settled " << run.settled << " swings "
                     << run.duel.swings << " guards " << run.duel.guards << " lost "
                     << run.duel.hpLost << " hp " << run.hpAfter << "/" << run.hpMax << " seconds "
                     << run.seconds << " hash " << run.hash);
    };
    say("gentle", gentle);
    say("fair", fair);
    say("hard", hard);

    // AT 0, TODAY'S DUEL. Pinned at the numbers the feel lane re-measured
    // after guard-then-answer changed the fight (see the constants' own note
    // up top -- 79a7a26c's 3 swings / 11 hp are history). The dial at 0 is
    // still the identity: the same numbers with and without the dial wired.
    CHECK(fair.duel.won);
    CHECK(fair.settled);
    CHECK(fair.duel.swings == kFairSwings);
    CHECK(fair.duel.guards == kFairGuards);
    CHECK(fair.duel.hpLost == kFairHpLost);
    CHECK(fair.seconds == kFairSeconds);
    CHECK(fair.hash == kFairHash);

    // OFF ZERO, A DIFFERENT FIGHT: not just a different hash.
    CHECK(gentle.hash != fair.hash);
    CHECK(hard.hash != fair.hash);
    CHECK((gentle.duel.hpLost != fair.duel.hpLost || gentle.seconds != fair.seconds));
    CHECK((hard.duel.hpLost != fair.duel.hpLost || hard.seconds != fair.seconds));
    // And the direction is the dial's: the gentle end costs less blood than
    // fair, the brutal end more.
    CHECK(gentle.duel.hpLost < fair.duel.hpLost);
    CHECK(hard.duel.hpLost > fair.duel.hpLost);
    // Gentle, the same hand still wins it. Brutal, it used to back off at
    // 30% -- a 15-step tell read 15 steps late. PLAY2 floored the tell (18
    // at +100), so the scripted hand gets its guard up and wins, at better
    // than half its blood: double the blood per blow still tells.
    CHECK(gentle.duel.won);
    CHECK(hard.duel.won);
    CHECK(hard.duel.hpLost * 2 >= fair.duel.hpLost * 5);
    CHECK(hard.duel.hpLost == kHardHpLost);
    CHECK(hard.hash == kHardHash);
}
