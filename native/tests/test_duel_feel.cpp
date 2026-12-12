// PHASE 15+ FEEL (P4) -- THE DUEL FOR A HUMAN.
//
// The round-4 player quit at the Thin Fellow: framed off the right edge, a
// tell that wanted frame-perfect reading, and nothing on screen to say what
// the fight was. The fix is guard, then answer: catch his blow on a raised
// guard and he's open for a breath; a hand that lands in it lands double and
// rocks him. These pin it by behaviour, through real Session verbs:
//   - a caught blow opens him (the ring's gold), an answer lands double and
//     reels him, and mashing at a set guard is the blade's business
//   - the ring reads the tells: red on his wind-up, gold while he's open
//   - the lesson holds the fight still, once, when the client asks for it
//   - a rat at your feet is in the swing
//   - A HUMAN AT 250 MS: a bot that sees the fight a quarter second late,
//     with jitter, wins at Fair more often than not and a careful masher
//     lives through Forgiving -- the table the proof's screen driver repeats.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/street_voice.hpp"
#include "granadad/sim/barks.hpp"
#include "granadad/sim/shops.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/docks_signs_generated.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/stealth.hpp"
#include "granadad/sim/savefile.hpp"

namespace {

using namespace granadad;
namespace outfall = sim::outfall;

[[nodiscard]] render::SessionConfig duelConfig(bool feel) {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "outfall_dungeon";
    cfg.duelFeel = feel;
    return cfg;
}

void confront(render::Session& session) {
    session.placeBodyAt(outfall::kThinFellowX + 1, outfall::kThinFellowY, outfall::kLevel2Band);
    session.body().setYaw(sim::kFacingWest);
    session.stepMany(sim::MoveInput{}, 2);
    session.interact();
    REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
}

/// Faces the Thin Fellow outright -- the mouse a human would have on him.
void faceHim(render::Session& session) {
    const sim::DungeonFoe& tf = session.dungeon().foes()[outfall::kThinFellowFoe];
    session.body().setYaw(
        sim::bearingTo(session.body().tileX(), session.body().tileY(), tf.x, tf.y));
}

/// Steps until his tell is `want` (or `limit` steps pass).
bool stepUntilTell(render::Session& session, sim::FoeTell want, int limit) {
    for (int i = 0; i < limit; ++i) {
        if (session.dungeon().tellOf(outfall::kThinFellowFoe) == want) {
            return true;
        }
        faceHim(session);
        session.step(sim::MoveInput{});
    }
    return session.dungeon().tellOf(outfall::kThinFellowFoe) == want;
}

/// A tiny LCG: the same sequence on every compiler.
struct Dice {
    std::uint64_t s;
    std::uint32_t next() {
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        return static_cast<std::uint32_t>(s >> 33);
    }
    int range(int lo, int hi) { return lo + static_cast<int>(next() % static_cast<std::uint32_t>(hi - lo + 1)); }
    bool chance(int percent) { return static_cast<int>(next() % 100U) < percent; }
};

enum class Style { Careful, Masher };

/// How human the careful hand is: the chance per wind-up it doesn't see it
/// in time, and the chance per step it can't help a swing at a set guard.
struct Hand {
    int missPercent = 12;
    int itchPer1000 = 20;
    int react = 15;
    int jitterLo = -4;
    int jitterHi = 6;
};
Hand gHand;

/// ONE DUEL BY A HUMAN'S HAND. Sees the fight `react` steps late (15 = 250
/// ms) with a few steps of jitter either way per thing seen, misses a guard
/// now and then, and swings at what it sees: the careful hand guards the
/// red and answers the gold, the masher swings at anything and never guards.
/// Both open the ember when the reticle says he's open.
struct DuelEnd {
    int steps = 0;
    int why = 0;  // 0 won, 1 floored, 2 he stood down, 3 time
    int hisHp = 0;
    int myHp = 0;
    int answers = 0;
};

[[nodiscard]] bool humanDuel(std::int32_t dial, Style style, std::uint64_t seed, int* stepsOut,
                             DuelEnd* end = nullptr) {
    DuelEnd local;
    DuelEnd& e = end != nullptr ? *end : local;
    render::Session d(duelConfig(false));
    d.setDifficulty(dial);
    confront(d);
    Dice dice{seed * 2654435761ULL + 17};
    struct Seen {
        int at;
        sim::FoeTell tell;
        bool ember;
    };
    std::deque<Seen> pending;
    sim::FoeTell seenTell = sim::FoeTell::Ready;
    bool seenEmber = false;
    sim::FoeTell lastTrue = sim::FoeTell::Ready;
    bool lastEmber = false;
    bool guarding = false;
    bool skipThisWindUp = false;
    int pressHeld = 0;
    int hpLast = d.tavern().playerHp();
    for (int n = 0; n < 60 * 120; ++n) {
        if (d.dungeon().thinFellowState() == sim::DungeonBossState::Settled ||
            d.dungeon().foes()[outfall::kThinFellowFoe].down) {
            *stepsOut = n;
            e.why = 0;
            return true;
        }
        const int hp = d.tavern().playerHp();
        e.hisHp = d.dungeon().foes()[outfall::kThinFellowFoe].hp;
        e.myHp = hp;
        if (d.tavern().playerFloored() || hp > hpLast ||
            d.dungeon().thinFellowState() != sim::DungeonBossState::Fighting) {
            *stepsOut = n;
            e.why = (d.tavern().playerFloored() || hp > hpLast) ? 1 : 2;
            return false;
        }
        hpLast = hp;
        // WHAT'S TRUE NOW, queued for the eye.
        const sim::FoeTell truth = d.dungeon().tellOf(outfall::kThinFellowFoe);
        const render::Session::InteractTarget aim = d.interactTarget();
        const bool ember = aim.verb == "OPEN THE EMBER" && aim.note == "NOW -- HE'S OPEN";
        if (truth != lastTrue || ember != lastEmber) {
            pending.push_back(Seen{n + gHand.react + dice.range(gHand.jitterLo, gHand.jitterHi), truth, ember});
            lastTrue = truth;
            lastEmber = ember;
        }
        while (!pending.empty() && pending.front().at <= n) {
            if (pending.front().tell == sim::FoeTell::WindUp && seenTell != sim::FoeTell::WindUp) {
                skipThisWindUp = dice.chance(gHand.missPercent);  // a human misses one now and then
            }
            seenTell = pending.front().tell;
            seenEmber = pending.front().ember;
            pending.pop_front();
        }
        faceHim(d);
        if (pressHeld > 0) {
            if (++pressHeld > 2) {
                d.attackUp();
                pressHeld = 0;
                if (d.dungeon().lastBlowAnswered()) {
                    ++e.answers;
                }
            }
            d.step(sim::MoveInput{});
            continue;
        }
        if (seenEmber) {
            guarding = false;
            d.setBlocking(false);
            d.interact();
            d.step(sim::MoveInput{});
            continue;
        }
        const bool idle = d.tavern().playerCombatIdle();
        if (style == Style::Careful) {
            guarding = seenTell == sim::FoeTell::WindUp && !skipThisWindUp;
            d.setBlocking(guarding);
            const bool open = seenTell == sim::FoeTell::Open;  // the gold ring
            // Answers the gold; now and then can't help a swing at a set guard.
            if (!guarding && idle && (open || (seenTell == sim::FoeTell::Ready && static_cast<int>(dice.next() % 1000U) < gHand.itchPer1000))) {
                d.attackDown();
                pressHeld = 1;
            }
        } else {
            d.setBlocking(false);
            if (idle) {
                d.attackDown();
                pressHeld = 1;
            }
        }
        d.step(sim::MoveInput{});
    }
    *stepsOut = 60 * 120;
    e.why = 3;
    return false;
}

struct Rate {
    int won = 0;
    int of = 0;
};

[[nodiscard]] Rate rateOf(std::int32_t dial, Style style, int trials) {
    Rate r;
    for (int t = 0; t < trials; ++t) {
        int steps = 0;
        if (humanDuel(dial, style, static_cast<std::uint64_t>(t + 1) * 7919ULL +
                                       static_cast<std::uint64_t>(dial + 200),
                      &steps)) {
            ++r.won;
        }
        ++r.of;
    }
    return r;
}

}  // namespace

TEST_CASE("FEEL P4: a caught blow opens him, and the answer lands double and rocks him") {
    render::Session d(duelConfig(false));
    confront(d);
    const std::int32_t hpBefore = d.dungeon().foes()[outfall::kThinFellowFoe].hp;
    REQUIRE(stepUntilTell(d, sim::FoeTell::WindUp, 400));
    // He's drawn back: the guard goes up and stays up through the blow.
    d.setBlocking(true);
    REQUIRE(stepUntilTell(d, sim::FoeTell::Open, 120));
    d.setBlocking(false);
    CHECK(d.dungeon().foes()[outfall::kThinFellowFoe].openIn > 0);
    // The answer: a tap, in the window.
    d.stepMany(sim::MoveInput{}, 2);
    faceHim(d);
    d.attackDown();
    d.stepMany(sim::MoveInput{}, 2);
    d.attackUp();
    CHECK(d.dungeon().lastBlowAnswered());
    const sim::DungeonFoe& tf = d.dungeon().foes()[outfall::kThinFellowFoe];
    CHECK(tf.hp < hpBefore);
    CHECK(tf.openIn == 0);
    CHECK(d.dungeon().tellOf(outfall::kThinFellowFoe) == sim::FoeTell::Reeling);
    CHECK(d.lastMessage().find("IN UNDER HIS BLADE") != std::string::npos);
}

TEST_CASE("FEEL P4: mashing at his set guard is the blade's business") {
    render::Session d(duelConfig(false));
    confront(d);
    const std::int32_t hpBefore = d.dungeon().foes()[outfall::kThinFellowFoe].hp;
    REQUIRE(d.dungeon().tellOf(outfall::kThinFellowFoe) != sim::FoeTell::Open);
    faceHim(d);
    d.attackDown();
    d.stepMany(sim::MoveInput{}, 2);
    d.attackUp();
    const sim::DungeonFoe& tf = d.dungeon().foes()[outfall::kThinFellowFoe];
    CHECK_FALSE(d.dungeon().lastBlowAnswered());
    if (tf.hp < hpBefore) {
        CHECK(d.lastMessage().find("ON THE BLADE") != std::string::npos);
        CHECK(d.dungeon().tellOf(outfall::kThinFellowFoe) != sim::FoeTell::Reeling);
    }
}

TEST_CASE("FEEL P4: the ring reads his tells -- red on the wind-up, gold while he's open") {
    render::Session d(duelConfig(false));
    confront(d);
    REQUIRE(stepUntilTell(d, sim::FoeTell::WindUp, 400));
    CHECK(d.duelHud().duel.ring == 1);
    d.setBlocking(true);
    REQUIRE(stepUntilTell(d, sim::FoeTell::Open, 120));
    CHECK(d.duelHud().duel.ring == 2);
}

TEST_CASE("FEEL P4: the lesson holds the fight still, once, and asks for the guard then the answer") {
    render::Session d(duelConfig(true));
    confront(d);
    REQUIRE(stepUntilTell(d, sim::FoeTell::WindUp, 400));
    d.step(sim::MoveInput{});
    CHECK(d.duelTeachStage() == 1);
    CHECK(d.duelTeachHolding());
    // Held: a second later he's still drawn back and you've taken nothing.
    const std::int32_t hp = d.tavern().playerHp();
    d.stepMany(sim::MoveInput{}, 60);
    CHECK(d.dungeon().tellOf(outfall::kThinFellowFoe) == sim::FoeTell::WindUp);
    CHECK(d.tavern().playerHp() == hp);
    CHECK(d.duelHud().duel.teachHead == "GUARD");
    // The guard lets him swing; the catch asks for the answer.
    d.setBlocking(true);
    REQUIRE(stepUntilTell(d, sim::FoeTell::Open, 120));
    d.setBlocking(false);
    d.step(sim::MoveInput{});
    CHECK(d.duelTeachStage() == 2);
    CHECK(d.duelHud().duel.ring == 2);
    faceHim(d);
    d.attackDown();
    d.stepMany(sim::MoveInput{}, 2);
    d.attackUp();
    CHECK(d.dungeon().lastBlowAnswered());
    CHECK(d.duelTeachStage() == 3);
    CHECK_FALSE(d.duelTeachHolding());
}

TEST_CASE("FEEL c23: a rat at your feet is in the swing, one behind you isn't") {
    // The rule itself, on the foes' own square: a foe a hand's breadth off on
    // the flank is reached; one a tile behind is not. (foeInSwing is pure
    // over the roster, so the Session's fight is the place to see it.)
    render::Session d(duelConfig(false));
    const std::vector<sim::DungeonFoe>& foes = d.dungeon().foes();
    std::size_t rat = foes.size();
    for (std::size_t i = 0; i < foes.size(); ++i) {
        if (foes[i].kind == sim::DungeonFoeKind::Rat) {
            rat = i;
            break;
        }
    }
    REQUIRE(rat < foes.size());
    const sim::DungeonFoe& r = foes[rat];
    // Stand ON the rat's tile, a little to its north, facing east: its centre
    // is under you and off to the right, outside the 45-degree cone.
    const std::int32_t px = sim::q8_tile_centre(r.x) - 40;
    const std::int32_t py = sim::q8_tile_centre(r.y) - 90;
    CHECK(d.dungeon().foeInSwing(px, py, r.band, sim::kFacingEast, sim::kMeleeReach) ==
          static_cast<std::int32_t>(rat));
    // Past it, facing on east: it's behind you now, and not reached.
    CHECK(d.dungeon().foeInSwing(px + 120, py, r.band, sim::kFacingEast, sim::kMeleeReach) !=
          static_cast<std::int32_t>(rat));
}

TEST_CASE("FEEL P4: A HUMAN AT 250 MS -- the win rates by the dial" * doctest::skip(true)) {
    // Run with --no-skip: about a minute. The table the screen driver repeats.
    for (int t = 0; t < 8; ++t) {
        int steps = 0;
        DuelEnd end;
        const bool won = humanDuel(0, Style::Careful, static_cast<std::uint64_t>(t + 1) * 7919ULL + 200, &steps, &end);
        MESSAGE("fair careful #" << t << " won=" << won << " why=" << end.why << " steps=" << steps
                                 << " his=" << end.hisHp << " mine=" << end.myHp
                                 << " answers=" << end.answers);
    }
    for (const Hand hand : {Hand{0, 0}, Hand{8, 5}, Hand{12, 20}}) {
        gHand = hand;
        for (const std::int32_t dial : {-50, 0, 50}) {
            const Rate careful = rateOf(dial, Style::Careful, 40);
            const Rate masher = rateOf(dial, Style::Masher, 40);
            MESSAGE("miss " << hand.missPercent << " itch " << hand.itchPer1000 << " dial "
                            << dial << ": careful " << careful.won << "/" << careful.of
                            << ", masher " << masher.won << "/" << masher.of);
        }
    }
    gHand = Hand{};
}

TEST_CASE("FEEL P4: a careful hand at 250 ms wins at Fair more often than not") {
    const Rate fair = rateOf(0, Style::Careful, 12);
    MESSAGE("fair, careful: " << fair.won << "/" << fair.of);
    CHECK(fair.won * 2 >= fair.of);
    const Rate forgiving = rateOf(-50, Style::Careful, 12);
    MESSAGE("forgiving, careful: " << forgiving.won << "/" << forgiving.of);
    CHECK(forgiving.won * 4 >= forgiving.of * 3);
}

TEST_CASE("FEEL R2: Hard at 250 ms -- a hand at a real window wins it some, not all, and a slipping one rarely") {
    // AUDIT ROUND 5 (A20): the README's Hard row came off ten real window
    // tries with no SHA beside it. This gates it, seeded, so it's the same
    // duels on every run and toolchain, at a real Hard (+50).
    // PLAY2: R2 gated it on the bot's own 250 ms hand, which sees the sim's
    // tell the step it turns -- and tuned the tell (19) until that hand won
    // about half. A person at the window sees a frame of it a frame or two
    // later and lands the key a frame after that: the critic's screen hand
    // lost every Hard duel at 19. So the hand that counts is the WINDOW's:
    // 250 ms plus about 80 ms of frames (20 steps late, -3..+4 of jitter),
    // never misses a guard, never swings early. At the 22-step floor it
    // wins about half; the bot's quick hand wins nearly all, and the
    // slipping hand (a missed guard one wind-up in eight, the odd swing at
    // a set guard) still mostly loses.
    gHand = Hand{0, 0, 20, -3, 4};
    const Rate window = rateOf(50, Style::Careful, 40);
    const Rate windowFair = rateOf(0, Style::Careful, 12);
    gHand = Hand{0, 0};
    const Rate quick = rateOf(50, Style::Careful, 40);
    gHand = Hand{};
    const Rate slipping = rateOf(50, Style::Careful, 40);
    MESSAGE("hard, the window hand: " << window.won << "/" << window.of << "; the quick hand: "
                                      << quick.won << "/" << quick.of << "; the slipping hand: "
                                      << slipping.won << "/" << slipping.of << "; the window hand at Fair: "
                                      << windowFair.won << "/" << windowFair.of);
    // Seeded and integer, so these are the same duels everywhere: 22/40, 40/40 and 13/40 at the
    // time of writing. The bands were 35-65% and 40%, wide enough to hide a tell that drifted a
    // couple of steps. They're held close to what it does now -- move the tell and this says so.
    CHECK(window.won * 100 >= window.of * 45);
    CHECK(window.won * 100 <= window.of * 60);
    CHECK(quick.won * 100 >= quick.of * 90);
    CHECK(slipping.won * 100 >= slipping.of * 20);
    CHECK(slipping.won * 100 <= slipping.of * 35);
    // And Hard is harder than Fair for the same hand.
    CHECK(windowFair.won * window.of > window.won * windowFair.of);
}

TEST_CASE("FEEL R2: the counters say open or shut, and the opening points at one") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.timeOfDay = 8 * 3600;
    render::Session session(cfg);
    // Eight in the morning: every keeper is at his post, and his counter's
    // place says so. Harl's Yard is the nearest to the Tarwalk.
    int open = 0;
    for (const sim::ShopCounter& c : session.tavern().shops().counters()) {
        for (const sim::WardActor& a : session.people().actors()) {
            if (session.people().identity(a.id).notableId == c.keeper) {
                INFO(c.id);
                CHECK(session.tradeWordFor(a.id) == "OPEN TILL SIX BELL");
                open += session.wardAtCounterNow(a) ? 1 : 0;
            }
        }
    }
    CHECK(open == 7);
    // Three in the morning: shut, and it says till when.
    render::SessionConfig night = cfg;
    night.timeOfDay = 3 * 3600;
    render::Session late(night);
    for (const sim::WardActor& a : late.people().actors()) {
        if (late.people().identity(a.id).notableId == "harl") {
            CHECK(late.tradeWordFor(a.id) == "SHUT TILL SEVEN BELL");
        }
    }
    // Nobody who keeps no counter gets a word.
    CHECK(session.tradeWordAt(-1).empty());
    // And with a real window, the first quiet moment names the nearest one.
    render::SessionConfig live = cfg;
    live.duelFeel = true;
    render::Session first(live);
    bool said = false;
    for (int s = 0; s < 400 && !said; ++s) {
        first.stepMany(sim::MoveInput{}, 1);
        said = first.lastMessage().rfind("HARL'S YARD IS OPEN -- ", 0) == 0;
    }
    MESSAGE(first.lastMessage());
    CHECK(said);
}

TEST_CASE("FEEL R2: the three serfs on the Tarwalk have mouths of their own") {
    CHECK(render::personalVoiceKey("pass", "Petra Barnacre") == "pass.who.petra_barnacre");
    CHECK(render::personalVoiceKey("pass", "").empty());
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    render::Session session(cfg);
    const sim::BarkTables& barks = session.tavern().dialogue().barks();
    std::vector<std::string> seen;
    for (const char* who : {"petra_barnacre", "jorun_yardarm", "joss_ashenpier"}) {
        const std::vector<std::string>* own = barks.rows(std::string("pass.who.") + who);
        REQUIRE(own != nullptr);
        CHECK(own->size() >= 4U);
        for (const std::string& row : *own) {
            for (const std::string& had : seen) {
                CHECK(had != row);  // nobody's line is another's
            }
            seen.push_back(row);
        }
        CHECK(barks.rows(std::string("farewell.who.") + who) != nullptr);
    }
    // PLAY2: and EVERY named mouth, every table it owns (pass, farewell,
    // whatever comes next): a row in a .who. table is that one person's and
    // sits in no other table at all -- not another named speaker's, and not
    // a family table some other body draws from. Jessa, a serf, said Jorun's
    // own goodbye off farewell.serf.
    std::size_t named = 0;
    for (const sim::BarkTables::Table& mine : barks.tables()) {
        if (mine.key.find(".who.") == std::string::npos) {
            continue;
        }
        ++named;
        for (const std::string& row : mine.rows) {
            for (const sim::BarkTables::Table& other : barks.tables()) {
                if (&other == &mine) {
                    continue;
                }
                for (const std::string& theirs : other.rows) {
                    INFO(mine.key, " shares a row with ", other.key, ": ", row);
                    CHECK(theirs != row);
                }
            }
        }
    }
    CHECK(named >= 6U);
    // PLAY2: and no two of the ward's trades answer to the same name -- a
    // given name and a surname, both authored, go round every body that has
    // one. (The poor's one-name pool is shallower than the poor; who shares
    // a name there is test_ward_voice's earshot case.)
    std::vector<std::string> names;
    for (const sim::WardActor& actor : session.people().actors()) {
        if (!sim::isPerson(actor.type) ||
            session.people().identity(actor.id).name.find(' ') == std::string::npos) {
            continue;
        }
        std::string upper = session.people().identity(actor.id).name;
        for (char& c : upper) {
            c = (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
        }
        names.push_back(upper);
    }
    REQUIRE(names.size() > 100U);
    std::sort(names.begin(), names.end());
    const auto twin = std::adjacent_find(names.begin(), names.end());
    INFO("two bodies called ", twin == names.end() ? std::string("nobody") : *twin);
    CHECK(twin == names.end());
    // The Tarwalk's three keep their own names (their tables hang off them).
    CHECK(std::find(names.begin(), names.end(), "PETRA BARNACRE") != names.end());
    CHECK(std::find(names.begin(), names.end(), "JORUN YARDARM") != names.end());
    CHECK(std::find(names.begin(), names.end(), "JOSS ASHENPIER") != names.end());
    // The Kingsday row is Petra's now, not every serf's.
    const std::vector<std::string>* serf = barks.rows("pass.serf");
    REQUIRE(serf != nullptr);
    for (const std::string& row : *serf) {
        CHECK(row.find("Quarter-day's Kingsday") == std::string::npos);
    }
}

namespace {

/// Inside a building's footprint -- the street voice's own "indoors"
/// (Session::roomScopeNow's door signs).
[[nodiscard]] bool underADoorSign(std::int32_t x, std::int32_t y) {
    for (const sim::docks::Sign& sign : sim::docks::kSigns) {
        if (sign.kind == sim::docks::SignKind::Door && x >= sign.x0 && x <= sign.x1 &&
            y >= sign.y0 && y <= sign.y1) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST_CASE("FEEL R2: on the Tarwalk Petra, Jorun and Joss each SAY a line of their own") {
    // AUDIT ROUND 5 (A20): the case above proves the cells exist; this one
    // proves the street's voice reaches them. Stand by each of the three in
    // the four o'clock crowd and wait: the first pass line said in that name
    // is off that body's own cell, word for word.
    for (const char* who : {"Petra Barnacre", "Jorun Yardarm", "Joss Ashenpier"}) {
        render::SessionConfig cfg;
        cfg.contentDir = content::contentDir();
        cfg.timeOfDay = 16 * 3600;
        render::Session session(cfg);
        const std::string key = render::personalVoiceKey("pass", who);
        const std::vector<std::string>* own = session.tavern().dialogue().barks().rows(key);
        REQUIRE(own != nullptr);
        const sim::WardActor* body = nullptr;
        for (const sim::WardActor& actor : session.people().actors()) {
            if (session.people().identity(actor.id).name == who) {
                body = &actor;
                break;
            }
        }
        INFO(std::string(who));
        REQUIRE(body != nullptr);
        const std::int32_t id = body->id;
        std::string said;
        std::string saidKey;
        for (int i = 0; i < 90 * 60 && said.empty(); ++i) {
            const sim::WardActor& her = session.people().actors()[static_cast<std::size_t>(id)];
            REQUIRE(session.people().identity(her.id).name == who);
            if (i % 120 == 0 && !underADoorSign(her.x, her.y)) {
                // Beside her on the street (a door's footprint is indoors,
                // where the street's mouths don't reach), facing her.
                for (const auto& [dx, dy] : {std::pair{0, 1}, std::pair{0, -1}, std::pair{1, 0},
                                             std::pair{-1, 0}, std::pair{1, 1}, std::pair{-1, -1},
                                             std::pair{1, -1}, std::pair{-1, 1}}) {
                    if (!underADoorSign(her.x + dx, her.y + dy)) {
                        session.placeBodyAt(her.x + dx, her.y + dy, her.band);
                        if (session.body().tileX() == her.x + dx &&
                            session.body().tileY() == her.y + dy) {
                            break;
                        }
                    }
                }
                session.body().setYaw(
                    sim::bearingTo(session.body().tileX(), session.body().tileY(), her.x, her.y));
            }
            session.step(sim::MoveInput{});
            const render::VoiceLine& line = session.voice().current();
            if (!line.empty() && line.name == who) {
                said = line.text;
                saidKey = line.key;
            }
        }
        REQUIRE_FALSE(said.empty());
        CHECK(saidKey == key);
        bool theirs = false;
        for (const std::string& row : *own) {
            theirs = theirs || row == said;
        }
        INFO("said: ", said);
        CHECK(theirs);
    }
}

namespace {

/// How far the head is off him, in BAM, signed and shortest.
[[nodiscard]] std::int32_t offHim(const render::Session& session) {
    const sim::DungeonFoe& tf = session.dungeon().foes()[outfall::kThinFellowFoe];
    const std::int32_t want = render::pullTickBam(session.body().x(), session.body().y(),
                                                  sim::q8_tile_centre(tf.x),
                                                  sim::q8_tile_centre(tf.y));
    std::int32_t d = (want - static_cast<std::int32_t>(session.body().yaw())) & (sim::kTurnFull - 1);
    if (d >= sim::kTurnHalf) {
        d -= sim::kTurnFull;
    }
    return d < 0 ? -d : d;
}

}  // namespace

TEST_CASE("FEEL P4: the duel turns your head onto him as it starts -- eased, and only with the feel on") {
    // AUDIT ROUND 5 (A20): `03-duel-centred-on-start.png` was the only proof.
    // Sixty degrees off him (past the assist's forty-degree cone, so only the
    // start-of-fight turn can fix it), hands off the mouse.
    const sim::Angle away = sim::kFacingWest + sim::angle_from_degrees(60);
    {
        render::Session d(duelConfig(true));
        confront(d);
        d.body().setYaw(away);
        const std::int32_t before = offHim(d);
        REQUIRE(before > sim::angle_from_degrees(45));
        d.step(sim::MoveInput{});
        const std::int32_t first = offHim(d);
        // Eased, not snapped: one step in, still most of the way off.
        CHECK(first < before);
        CHECK(first > before / 2);
        d.stepMany(sim::MoveInput{}, render::kDuelTurnSteps);
        // All the way round by the turn's last step: inside a couple of degrees.
        CHECK(offHim(d) <= sim::angle_from_degrees(3));
    }
    {
        // A hand on the mouse owns the head: the turn doesn't fight it.
        render::Session d(duelConfig(true));
        confront(d);
        d.body().setYaw(away);
        sim::MoveInput mouse;
        mouse.yawDelta = 1;
        d.step(mouse);
        CHECK(offHim(d) >= sim::angle_from_degrees(55));
    }
    {
        // Without the feel (the twins, the old fight) nothing turns you.
        render::Session d(duelConfig(false));
        confront(d);
        d.body().setYaw(away);
        d.stepMany(sim::MoveInput{}, render::kDuelTurnSteps + 1);
        CHECK(offHim(d) >= sim::angle_from_degrees(55));
    }
}

namespace {

/// Runs the lesson through to taught: guard, catch, answer.
void teachTheLesson(render::Session& d) {
    confront(d);
    REQUIRE(stepUntilTell(d, sim::FoeTell::WindUp, 400));
    d.step(sim::MoveInput{});
    REQUIRE(d.duelTeachStage() == 1);
    d.setBlocking(true);
    REQUIRE(stepUntilTell(d, sim::FoeTell::Open, 120));
    d.setBlocking(false);
    d.step(sim::MoveInput{});
    REQUIRE(d.duelTeachStage() == 2);
    faceHim(d);
    d.attackDown();
    d.stepMany(sim::MoveInput{}, 2);
    d.attackUp();
    REQUIRE(d.duelTeachStage() == 3);
}

}  // namespace

namespace {

/// Whether GUARD UP is among the words the frame draws (TextProbe).
/// ROUND 5 (the director, the player): WHAT'S WRITTEN IN THE MIDDLE THIRD.
/// The runs of a drawn duel frame whose middle falls in the screen's middle
/// third, across, under the compass's band -- that aren't the reticle's own
/// rows, the lesson plate's words or the line being said (the subtitle).
/// GUARD UP was a centred band row there, dark grey on the Thin Fellow's
/// white robe, sat on the subtitle.
[[nodiscard]] std::vector<std::string> strayMiddleText(const render::Session& d) {
    constexpr int kW = 1280;
    constexpr int kH = 720;
    render::Framebuffer frame(kW, kH);
    render::TextProbe probe;
    render::setTextProbe(&probe);
    d.drawFrame(frame);
    render::setTextProbe(nullptr);
    const render::Session::InteractTarget aim = d.interactTarget();
    const render::HudState hud = d.duelHud();
    const std::string lesson =
        std::string(hud.duel.teachHead) + " " + std::string(hud.duel.teachBody);
    const std::string said = d.lastMessage();
    const auto part = [](const std::string& whole, const std::string& text) {
        return !text.empty() && whole.find(text) != std::string::npos;
    };
    std::vector<std::string> out;
    for (const render::TextProbe::Run& run : probe.runs) {
        const int mid = (run.x0 + run.x1) / 2;
        if (run.world || mid < kW / 3 || mid > 2 * kW / 3 || run.y0 < kH / 8) {
            continue;
        }
        std::string text = run.text;
        while (!text.empty() && text.back() == ' ') {
            text.pop_back();
        }
        if (text.empty() || part(said, text) || part(lesson, text) || part(aim.subject, text) ||
            part(aim.verb, text) || part(aim.note, text) || text.find(" - ") != std::string::npos ||
            text.size() <= 2) {
            continue;
        }
        out.push_back(text);
    }
    return out;
}

}  // namespace

TEST_CASE("FEEL P4: no HUD text in the duel's middle third but the reticle's, the lesson's and the line said") {
    render::Session d(duelConfig(true));
    confront(d);
    // The guard held: the plate in the corner says so, nothing mid-screen.
    d.setBlocking(true);
    int frames = 0;
    for (int i = 0; i < 500; ++i) {
        faceHim(d);
        d.step(sim::MoveInput{});
        if (i % 10 != 0) {
            continue;
        }
        ++frames;
        const std::vector<std::string> stray = strayMiddleText(d);
        INFO("step ", i, " lesson stage ", d.duelTeachStage(), " first stray: ",
             stray.empty() ? std::string() : stray.front());
        CHECK(stray.empty());
    }
    CHECK(frames > 0);
    // And the guard's own state did land: on the weapon plate, bottom right.
    if (d.tavern().playerBlocking()) {
        render::Framebuffer frame(1280, 720);
        render::TextProbe probe;
        render::setTextProbe(&probe);
        d.drawFrame(frame);
        render::setTextProbe(nullptr);
        bool onPlate = false;
        for (const render::TextProbe::Run& run : probe.runs) {
            onPlate = onPlate || (run.text.find("GUARD UP") != std::string::npos &&
                                  run.x0 > 2 * 1280 / 3 && run.y0 > 2 * 720 / 3);
        }
        CHECK(onPlate);
    }
}

TEST_CASE("FEEL P4: the lesson, taught, stays taught across a save and a load") {
    // AUDIT ROUND 5 (A22). LESN is optional: a save that never saw the
    // lesson carries no LESN (so its bytes are what they always were), and
    // one that did loads with the lesson done.
    {
        render::Session fresh(duelConfig(true));
        std::string why;
        const std::vector<std::uint8_t> bytes = fresh.encodeSave(1, &why);
        REQUIRE_MESSAGE(!bytes.empty(), why);
        const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
        REQUIRE(file.ok());
        CHECK(file.find("LESN") == nullptr);
    }
    render::Session d(duelConfig(true));
    teachTheLesson(d);
    // Out of the fight before saving, the way a player can: he's settled or
    // you've stepped off; save whenever the game lets you.
    std::string why;
    std::vector<std::uint8_t> bytes = d.encodeSave(1, &why);
    for (int i = 0; i < 60 * 60 && bytes.empty(); ++i) {
        d.setBlocking(true);
        d.step(sim::MoveInput{});
        bytes = d.encodeSave(1, &why);
    }
    REQUIRE_MESSAGE(!bytes.empty(), why);
    const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
    REQUIRE(file.ok());
    CHECK(file.find("LESN") != nullptr);
    std::string problem;
    const std::unique_ptr<render::Session> back =
        render::Session::loadSave(duelConfig(true), bytes, &problem);
    REQUIRE_MESSAGE(back != nullptr, problem);
    CHECK(back->duelTeachStage() == 3);
}

