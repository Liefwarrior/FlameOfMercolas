// PHASE 15 (F2) -- THE FIGHT UNDER THE WARD, AND THE RING ON THE STREET.
//
// The two bosses used to be hit-point counters: a strike anywhere within four
// tiles came off the total, facing a wall, and neither ever swung back. These
// pin the fix by behaviour, through real Session verbs:
//   - the blow goes where you're LOOKING (the look-ray, at the grip's reach)
//   - the Thin Fellow and Merle hit back, and it costs you
//   - Gabri's ember is in your hand before you're under, every way down
//   - steel, fists and links wear the Thin Fellow down and can't finish him;
//     only the ember opened in his face (the Flame, the owner's ruling) makes
//     him shed the skin and go, and only then does that line play
//   - the ember, held or spent, rides the save
//   - a watchman lifting a purse in front of the street breaks the ring
//   - a priest's eyes still cut through the ring

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/persona.hpp"

namespace {

using namespace granadad;

[[nodiscard]] render::SessionConfig dungeonConfig() {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "outfall_dungeon";
    return cfg;
}

/// A tap: down, a couple of steps, up, then the recovery.
void swing(render::Session& session) {
    session.attackDown();
    session.stepMany(sim::MoveInput{}, 2);
    session.attackUp();
}

/// Stands one tile east of the Thin Fellow's post, looking at `yaw`.
void standByThinFellow(render::Session& session, sim::Angle yaw) {
    session.placeBodyAt(sim::outfall::kThinFellowX + 1, sim::outfall::kThinFellowY,
                        sim::outfall::kLevel2Band);
    session.body().setYaw(yaw);
    session.stepMany(sim::MoveInput{}, 2);
}

[[nodiscard]] bool contains(const std::string& text, std::string_view what) {
    return text.find(what) != std::string::npos;
}

/// Into the Thin Fellow's fight: one tile east of him, looking at him, talked.
/// G1: Gabri's hand-over is waiting its turn behind the ruled line.
[[nodiscard]] bool gabriSays(const render::Session& session) {
    for (const std::string& line : session.queuedLines()) {
        if (contains(line, "GABRI")) {
            return true;
        }
    }
    return false;
}

/// G1: stands still up to twenty seconds and says whether the row ever read
/// a line with `what` in it -- every line whole, none clipped.
[[nodiscard]] bool hears(render::Session& session, std::string_view what) {
    for (int i = 0; i < 20 * 60; ++i) {
        if (contains(session.lastMessage(), what)) {
            CHECK(session.lastMessage().size() <= 68U);
            return true;
        }
        session.stepMany(sim::MoveInput{}, 1);
    }
    return false;
}

void startThinFellow(render::Session& session) {
    session.tavern().setPlayerHealth(400, 400);
    standByThinFellow(session, sim::kFacingWest);
    session.interact();
    REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
}

/// G3: steel on him until the ember would take him (worn to a third, or his
/// guard broken by a hard blow). These cases are about the ember, not the
/// duel -- test_outfall_fight.cpp plays the duel on the real hit points.
void wearDown(render::Session& session) {
    for (int i = 0; i < 80 && !session.dungeon().emberWouldCatch(); ++i) {
        session.tavern().setPlayerHealth(400, 400);
        standByThinFellow(session, sim::kFacingWest);
        swing(session);
        session.stepMany(sim::MoveInput{}, 35);
    }
    session.tavern().setPlayerHealth(400, 400);
    standByThinFellow(session, sim::kFacingWest);
    REQUIRE(session.dungeon().emberWouldCatch());
}

/// The outfall lead run to its end on the book, so the grate takes you.
void openTheGrate(render::Session& session) {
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

}  // namespace

TEST_CASE("F2: under the ward the blow goes where you're looking") {
    render::Session session(dungeonConfig());
    REQUIRE(session.inOutfallDungeon());
    const std::int32_t full = session.dungeon().thinFellowHp();

    // Back to him: five swings at the wall and not a mark on him.
    standByThinFellow(session, sim::kFacingEast);
    for (int i = 0; i < 5; ++i) {
        swing(session);
        CHECK(session.lastMessage() == "NOBODY IN REACH.");
        session.stepMany(sim::MoveInput{}, 35);
    }
    CHECK(session.dungeon().thinFellowHp() == full);

    // Turn round: he's on the line, and the blow lands (one in eight whiffs,
    // so a few tries).
    session.body().setYaw(sim::kFacingWest);
    session.stepMany(sim::MoveInput{}, 2);
    for (int i = 0; i < 8 && session.dungeon().thinFellowHp() == full; ++i) {
        swing(session);
        session.stepMany(sim::MoveInput{}, 35);
    }
    CHECK(session.dungeon().thinFellowHp() < full);
    // And hitting him starts his fight.
    CHECK(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);

    // Out of reach, looking straight at him, is still air.
    const std::int32_t hpNow = session.dungeon().thinFellowHp();
    session.placeBodyAt(sim::outfall::kThinFellowX + 3, sim::outfall::kThinFellowY,
                        sim::outfall::kLevel2Band);
    session.body().setYaw(sim::kFacingWest);
    swing(session);
    CHECK(session.dungeon().thinFellowHp() == hpNow);
}

TEST_CASE("F2: the Thin Fellow and Merle hit back") {
    SUBCASE("the Thin Fellow") {
        render::Session session(dungeonConfig());
        session.tavern().setPlayerHealth(400, 400);
        standByThinFellow(session, sim::kFacingWest);
        session.interact();
        REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
        session.stepMany(sim::MoveInput{}, 480);
        CHECK(session.tavern().playerHp() < 400);
    }
    SUBCASE("Merle") {
        render::Session session(dungeonConfig());
        session.tavern().setPlayerHealth(400, 400);
        session.placeBodyAt(sim::outfall::kMerleX, sim::outfall::kMerleY + 3,
                            sim::outfall::kLevel2Band);
        session.body().setYaw(sim::kFacingNorth);
        session.stepMany(sim::MoveInput{}, 2);
        session.interact();
        REQUIRE(session.dungeon().merleState() == sim::DungeonBossState::Fighting);
        session.stepMany(sim::MoveInput{}, 600);
        CHECK(session.tavern().playerHp() < 400);
        // He came to you: he's off his post, on your side of it.
        const sim::DungeonFoe& merle = session.dungeon().foes()[sim::outfall::kMerleFoe];
        CHECK(merle.y > sim::outfall::kMerleY);
    }
    SUBCASE("nobody swings before the talk") {
        render::Session session(dungeonConfig());
        session.tavern().setPlayerHealth(400, 400);
        standByThinFellow(session, sim::kFacingWest);
        session.stepMany(sim::MoveInput{}, 480);
        CHECK(session.tavern().playerHp() == 400);
    }
}

TEST_CASE("F2: the Old Stone's knives wake and close") {
    // G3: the foot of the stair is no longer a trap. You land, you look, you
    // choose: nobody's woken by the landing itself.
    render::Session session(dungeonConfig());
    const std::int32_t full = session.tavern().playerHp();
    session.placeBodyAt(sim::outfall::kStairTileX - 1, sim::outfall::kStairTileY,
                        sim::outfall::kLevel2Band);
    session.body().setYaw(sim::kFacingWest);
    session.stepMany(sim::MoveInput{}, 600);
    for (const sim::DungeonFoe& foe : session.dungeon().foes()) {
        CHECK_FALSE(foe.awake);
        CHECK(foe.rallyIn == 0);
    }
    CHECK(session.tavern().playerHp() == full);
    // Walk into the door-keeper's sight: he wakes and closes, and it costs.
    session.tavern().setPlayerHealth(400, 400);
    session.placeBodyAt(100, 60, sim::outfall::kLevel2Band);
    session.stepMany(sim::MoveInput{}, 600);
    bool woke = false;
    for (const sim::DungeonFoe& foe : session.dungeon().foes()) {
        if (foe.kind == sim::DungeonFoeKind::SleeveKnife &&
            (foe.awake || foe.x != foe.postX || foe.y != foe.postY)) {
            woke = true;
        }
    }
    CHECK(woke);
    CHECK(session.tavern().playerHp() < 400);
}

TEST_CASE("F2: Gabri's ember is in your hand before you're under") {
    SUBCASE("down the grate") {
        render::SessionConfig cfg;
        cfg.contentDir = content::contentDir();
        render::Session surface(cfg);
        CHECK_FALSE(surface.dungeon().emberHeld());
        openTheGrate(surface);
        surface.placeBodyAt(sim::outfall::kSurfaceOutfallX, sim::outfall::kSurfaceOutfallY,
                            sim::docks::kBandQuayside);
        surface.interact();
        REQUIRE(surface.hasWorldTransition());
        auto down = surface.executeWorldTransition(cfg);
        REQUIRE(down != nullptr);
        REQUIRE(down->inOutfallDungeon());
        CHECK(down->dungeon().emberHeld());
        CHECK_FALSE(down->dungeon().emberSpent());
        // G1: the ruled line is the first thing you read down there, ALONE;
        // Gabri's beat is said after it, on its own row.
        // At the row's full size, so a beat at a time: the bars, then the
        // owner's last two sentences on a row of their own.
        CHECK(down->lastMessage() == "THE BARS ARE SAWN THROUGH AND SET BACK IN RUST-PASTE.");
        REQUIRE_FALSE(down->queuedLines().empty());
        CHECK(down->queuedLines().front() == "NOT A GRATE. A DOOR.");
        CHECK_FALSE(contains(down->lastMessage(), "GABRI"));
        CHECK(gabriSays(*down));
        // And then he does, every word of it.
        CHECK(hears(*down, "GABRI'S AT THE BARS"));
        CHECK(hears(*down, sim::outfall::kGabriEmberLine));
        CHECK(down->queuedLines().empty());

        // G1 (auditor B): back up the bars and down again -- he's handed it
        // over already. Not at the bars twice.
        down->placeBodyAt(sim::outfall::kEntryTileX, sim::outfall::kEntryTileY,
                          sim::outfall::kLevel1Band);
        // R3-PLAY x R3-STAGE: E does what the prompt names, and the prompt
        // sits on the bars -- look at them (north) to climb.
        down->body().setYaw(sim::kFacingNorth);
        down->interact();
        REQUIRE(down->hasWorldTransition());
        auto up = down->executeWorldTransition(cfg);
        REQUIRE(up != nullptr);
        REQUIRE_FALSE(up->inOutfallDungeon());
        up->placeBodyAt(sim::outfall::kSurfaceOutfallX, sim::outfall::kSurfaceOutfallY,
                        sim::docks::kBandQuayside);
        up->interact();
        REQUIRE(up->hasWorldTransition());
        auto again = up->executeWorldTransition(cfg);
        REQUIRE(again != nullptr);
        REQUIRE(again->inOutfallDungeon());
        CHECK(again->dungeon().emberHeld());
        CHECK_FALSE(gabriSays(*again));
        // The bars still say what they are; Gabri's back up top.
        CHECK(hears(*again, "NOT A GRATE. A DOOR."));
        CHECK_FALSE(hears(*again, "GABRI"));
    }
    SUBCASE("any session that starts under the ward") {
        render::Session session(dungeonConfig());
        CHECK(session.dungeon().emberHeld());
        CHECK_FALSE(contains(session.lastMessage(), "GABRI"));
        CHECK(gabriSays(session));
        CHECK(hears(session, sim::outfall::kGabriEmberLine));
    }
    SUBCASE("and it isn't handed twice") {
        render::Session session(dungeonConfig());
        startThinFellow(session);
        wearDown(session);
        REQUIRE(session.interactTarget().verb == "OPEN THE EMBER");
        session.interact();
        REQUIRE(session.dungeon().emberSpent());
        sim::OutfallDungeon again = session.dungeon();
        const std::string line = again.enter();
        CHECK_FALSE(again.emberHeld());
        CHECK_FALSE(contains(line, sim::outfall::kGabriEmberLine));
    }
}

TEST_CASE("F2: steel and links can't finish the Thin Fellow; only the ember does") {
    render::Session session(dungeonConfig());
    const sim::Spell* sting = session.tavern().spellbook().find("sting");
    REQUIRE(sting != nullptr);
    REQUIRE(session.tavern().dialogue().grimoire().learn(*sting));
    REQUIRE(session.tavern().equippedSpell() != nullptr);
    REQUIRE(session.tavern().equippedSpell()->id == "sting");
    startThinFellow(session);

    // Steel and fists all day long: he grinds down to his last and no further,
    // and the Flame's line never plays.
    bool saidGrin = false;
    for (int i = 0; i < 40; ++i) {
        session.tavern().setPlayerHealth(400, 400);
        standByThinFellow(session, sim::kFacingWest);
        swing(session);
        CHECK_FALSE(contains(session.lastMessage(), "FLAME CATCHES"));
        saidGrin = saidGrin || contains(session.lastMessage(), "WON'T FINISH IT");
        session.stepMany(sim::MoveInput{}, 35);
    }
    CHECK(session.dungeon().thinFellowHp() == 1);
    CHECK(saidGrin);
    CHECK(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);

    // Maell's sting, onto him, worn down as he is: a link, and only a link.
    bool laughed = false;
    for (int i = 0; i < 20; ++i) {
        session.tavern().setPlayerHealth(400, 400);
        for (int wait = 0; wait < 200 && session.tavern().castCooldownLeft() > 0; ++wait) {
            session.tavern().setPlayerHealth(400, 400);
            session.stepMany(sim::MoveInput{}, 10);
        }
        session.stepMany(sim::MoveInput{}, 120);  // wind back
        standByThinFellow(session, sim::kFacingWest);
        session.castEquipped();
        CHECK_FALSE(contains(session.lastMessage(), "FLAME CATCHES"));
        laughed = laughed || contains(session.lastMessage(), "IT ISN'T THE FLAME");
    }
    CHECK(laughed);
    CHECK(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    CHECK_FALSE(session.dungeon().sleeveKnifeDropped());
    CHECK(session.dungeon().emberHeld());

    // The ember, in his face.
    session.tavern().setPlayerHealth(400, 400);
    standByThinFellow(session, sim::kFacingWest);
    const auto prompt = session.interactTarget();
    CHECK(prompt.verb == "OPEN THE EMBER");
    CHECK(prompt.subject == "THE THIN FELLOW");
    session.interact();
    REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Settled);
    CHECK(contains(session.lastMessage(), "THE FLAME CATCHES HIM"));
    CHECK(session.dungeon().emberSpent());
    CHECK_FALSE(session.dungeon().emberHeld());
    CHECK(session.dungeon().sleeveKnifeDropped());
    CHECK(session.casebook().closed());
    const std::int32_t knife = session.tavern().items().indexOf("sleeve_knife");
    REQUIRE(knife >= 0);
    CHECK(session.tavern().kit().count(knife) >= 1);
    // Gone through the gap: nobody left on the line.
    CHECK(session.dungeon().foeOnLine(session.body().x(), session.body().y(),
                                      session.body().band(), sim::kFacingWest,
                                      sim::kMeleeReach) < 0);
}

TEST_CASE("F2: the ember opens only on the Thin Fellow, in the fight, in front of you") {
    render::Session session(dungeonConfig());
    // Before the talk he isn't fighting: the key talks, the ember stays shut.
    standByThinFellow(session, sim::kFacingWest);
    CHECK(session.interactTarget().verb != "OPEN THE EMBER");
    session.interact();
    REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    CHECK(session.dungeon().emberHeld());
    // Back to him: no ember.
    standByThinFellow(session, sim::kFacingEast);
    CHECK(session.interactTarget().verb != "OPEN THE EMBER");
    session.interact();
    CHECK(session.dungeon().emberHeld());
    CHECK(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    // And it's his: not on Merle, not on a knife.
    sim::OutfallDungeon dungeon = session.dungeon();
    CHECK_FALSE(dungeon.openEmberOn(sim::outfall::kMerleFoe).handled);
    CHECK_FALSE(dungeon.openEmberOn(sim::outfall::kMerleFoe + 1).handled);
    CHECK(dungeon.emberHeld());
}

TEST_CASE("F2: the fight state rides the save") {
    render::Session session(dungeonConfig());
    session.tavern().setPlayerHealth(400, 400);
    standByThinFellow(session, sim::kFacingWest);
    session.interact();
    session.stepMany(sim::MoveInput{}, 200);
    std::string why;
    const std::vector<std::uint8_t> bytes = session.encodeSave(1767268800, &why);
    REQUIRE(!bytes.empty());
    auto reloaded = render::Session::loadSave(dungeonConfig(), bytes, &why);
    REQUIRE(reloaded != nullptr);
    CHECK(reloaded->simHash() == session.simHash());
    session.stepMany(sim::MoveInput{}, 200);
    reloaded->stepMany(sim::MoveInput{}, 200);
    CHECK(reloaded->simHash() == session.simHash());
    CHECK(reloaded->tavern().playerHp() == session.tavern().playerHp());
}

TEST_CASE("F2: Gabri's ember rides the save, held or spent") {
    render::Session session(dungeonConfig());
    std::string why;
    {
        const std::vector<std::uint8_t> bytes = session.encodeSave(1767268800, &why);
        auto reloaded = render::Session::loadSave(dungeonConfig(), bytes, &why);
        REQUIRE(reloaded != nullptr);
        CHECK(reloaded->dungeon().emberHeld());
        CHECK_FALSE(reloaded->dungeon().emberSpent());
        CHECK(reloaded->simHash() == session.simHash());
    }
    startThinFellow(session);
    wearDown(session);
    session.interact();
    REQUIRE(session.dungeon().emberSpent());
    {
        const std::vector<std::uint8_t> bytes = session.encodeSave(1767268800, &why);
        auto reloaded = render::Session::loadSave(dungeonConfig(), bytes, &why);
        REQUIRE(reloaded != nullptr);
        CHECK_FALSE(reloaded->dungeon().emberHeld());
        CHECK(reloaded->dungeon().emberSpent());
        CHECK(reloaded->dungeon().thinFellowState() == sim::DungeonBossState::Settled);
        CHECK(reloaded->simHash() == session.simHash());
    }
    // A section from before the ember (version 2) still loads: held while
    // he's down there, spent once he's gone.
    // P15+ FEEL: version 5 is version 4 plus the answer's open window, one
    // i32 a body at the end; nobody open is what a version 4 loads as.
    std::vector<std::uint8_t> v5;
    session.dungeon().encodeSave(v5);
    const std::size_t opens = session.dungeon().foes().size() * 4U;
    REQUIRE(v5.size() > 5U + opens);
    CHECK(v5[2] == 5U);
    std::vector<std::uint8_t> v4(v5.begin(), v5.end() - static_cast<std::ptrdiff_t>(opens));
    v4[2] = 4U;
    {
        sim::OutfallDungeon four;
        REQUIRE(four.decodeSave(v4));
        CHECK(four.emberSpent());
        for (const sim::DungeonFoe& foe : four.foes()) {
            CHECK(foe.openIn == 0);
        }
    }
    // G3: version 4 is version 3 plus two i32 clocks a body at the end.
    const std::size_t clocks = session.dungeon().foes().size() * 8U;
    REQUIRE(v4.size() > 5U + clocks);
    std::vector<std::uint8_t> v3(v4.begin(), v4.end() - static_cast<std::ptrdiff_t>(clocks));
    v3[2] = 3U;
    {
        sim::OutfallDungeon three;
        REQUIRE(three.decodeSave(v3));
        CHECK(three.emberSpent());
        for (const sim::DungeonFoe& foe : three.foes()) {
            CHECK(foe.staggerIn == 0);
            CHECK(foe.rallyIn == 0);
        }
    }
    std::vector<std::uint8_t> v2(v3.begin(), v3.end() - 2);
    v2[2] = 2U;
    sim::OutfallDungeon old;
    REQUIRE(old.decodeSave(v2));
    CHECK(old.emberSpent());
    CHECK_FALSE(old.emberHeld());
    // Held and spent at once is a broken section.
    std::vector<std::uint8_t> both = v3;
    both[both.size() - 2] = 1U;
    both[both.size() - 1] = 1U;
    sim::OutfallDungeon bad;
    CHECK_FALSE(bad.decodeSave(both));
}

TEST_CASE("F2: a watchman lifting a purse in front of the street breaks the ring") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 13 * 3600;
    render::Session session(config);

    const std::int32_t ring = session.tavern().items().indexOf("ring_of_illusion");
    REQUIRE(ring >= 0);
    REQUIRE(session.tavern().grantItem("ring_of_illusion", 1));
    (void)session.tavern().wearItem(ring);
    std::string line;
    REQUIRE(session.tavern().setGuise(sim::Guise::Watchman, &line));
    REQUIRE(session.tavern().presentedGuise() == sim::Guise::Watchman);

    // A mark with a purse and somebody else standing close enough to see.
    const sim::WardActor* target = nullptr;
    for (const sim::WardActor& actor : session.people().actors()) {
        if (!actor.dead && sim::isPerson(actor.type) && actor.coin > 0 &&
            actor.type != sim::WardType::MilitiaWatch &&
            session.tiles().standable(actor.x + 1, actor.y, actor.band) &&
            session.people().witnessesAround(actor.id, 3) > 0) {
            target = &actor;
            break;
        }
    }
    REQUIRE(target != nullptr);
    const std::int32_t wanted = target->id;
    session.body().placeAt(target->x + 1, target->y, target->band);
    session.stepMany(sim::MoveInput{}, 1);
    session.interact();
    REQUIRE(session.talking());
    REQUIRE(session.wardTalkingTo() == wanted);

    bool found = false;
    std::size_t lift = 0;
    const std::vector<sim::Topic>& topics = session.tavern().dialogue().topics();
    for (std::size_t i = 0; i < topics.size(); ++i) {
        if (topics[i].kind == sim::TopicKind::PickPocket) {
            lift = i;
            found = true;
        }
    }
    REQUIRE(found);
    session.chooseTopic(lift);

    // The face slipped, in front of whoever saw it, and the true man is charged.
    CHECK(session.tavern().presentedGuise() == sim::Guise::None);
    CHECK(session.tavern().lastGuiseBreak() != sim::GuiseBreak::None);
    CHECK(session.tavern().persona().breaks() >= 1);
    CHECK(session.tavern().dialogue().crimes().tally(sim::Crime::Lift) > 0);
}

TEST_CASE("F2: street crimes read the face, and a priest still sees through it") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    render::Session session(config);
    const std::int32_t ring = session.tavern().items().indexOf("ring_of_illusion");
    REQUIRE(ring >= 0);
    REQUIRE(session.tavern().grantItem("ring_of_illusion", 1));
    (void)session.tavern().wearItem(ring);
    std::string line;

    // Leaning on somebody is the Watch being the Watch: the face takes the heat.
    REQUIRE(session.tavern().setGuise(sim::Guise::Watchman, &line));
    const std::int32_t trueHeat = session.tavern().dialogue().crimes().heat();
    session.tavern().noteStreetCrime(sim::Crime::Extort, true, sim::Seer::Stranger);
    CHECK(session.tavern().presentedGuise() == sim::Guise::Watchman);
    CHECK(session.tavern().persona().heat(sim::Guise::Watchman) > 0);
    CHECK(session.tavern().dialogue().crimes().heat() == trueHeat);

    // The same act in front of a priest: pierced, face gone.
    session.tavern().noteStreetCrime(sim::Crime::Extort, true, sim::Seer::Priest);
    CHECK(session.tavern().presentedGuise() == sim::Guise::None);
    CHECK(session.tavern().lastGuiseBreak() == sim::GuiseBreak::Pierced);

    // A lift a watchman doesn't do, in front of a stranger: out of character.
    REQUIRE(session.tavern().setGuise(sim::Guise::Watchman, &line));
    session.tavern().noteStreetCrime(sim::Crime::Lift, true, sim::Seer::Stranger);
    CHECK(session.tavern().presentedGuise() == sim::Guise::None);
    CHECK(session.tavern().lastGuiseBreak() == sim::GuiseBreak::OutOfCharacter);

    // Nobody saw: the face is untouched and so is the ledger's witness.
    REQUIRE(session.tavern().setGuise(sim::Guise::Watchman, &line));
    session.tavern().noteStreetCrime(sim::Crime::Lift, false, sim::Seer::Stranger);
    CHECK(session.tavern().presentedGuise() == sim::Guise::Watchman);
}

// ROUND 5 (the director's V9): "GABRI'S AT THE BARS." was on the band in
// every room of the Outfall, the fight too -- every one of those frames a
// session booted in that room, and the boot said his beats wherever it woke.
// A boot anywhere but the bars hears nothing of Gabri.
TEST_CASE("V9: Gabri's beats are said at the bars and nowhere else") {
    SUBCASE("a boot in the Thin Fellow's room") {
        render::SessionConfig cfg = dungeonConfig();
        cfg.spawnX = 102;
        cfg.spawnY = 60;
        cfg.spawnBand = 8;
        render::Session session(cfg);
        CHECK_FALSE(contains(session.lastMessage(), "GABRI"));
        CHECK_FALSE(gabriSays(session));
        session.stepMany(sim::MoveInput{}, 60 * 12);
        CHECK_FALSE(contains(session.lastMessage(), "GABRI"));
    }
}
