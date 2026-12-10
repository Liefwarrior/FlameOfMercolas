// PHASE 15 (F2) -- THE FIGHT UNDER THE WARD, AND THE RING ON THE STREET.
//
// The two bosses used to be hit-point counters: a strike anywhere within four
// tiles came off the total, facing a wall, and neither ever swung back. These
// pin the fix by behaviour, through real Session verbs:
//   - the blow goes where you're LOOKING (the look-ray, at the grip's reach)
//   - the Thin Fellow and Merle hit back, and it costs you
//   - steel and fists wear the Thin Fellow down and can't finish him; only a
//     harmful link bridged onto him (the Flame, see Session::castEquipped)
//     makes him shed the skin and go, and only then does that line play
//   - a watchman lifting a purse in front of the street breaks the ring
//   - a priest's eyes still cut through the ring

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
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

[[nodiscard]] bool contains(const std::string& text, const char* what) {
    return text.find(what) != std::string::npos;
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
    render::Session session(dungeonConfig());
    session.tavern().setPlayerHealth(400, 400);
    // The foot of the stair down from the Holdout.
    session.placeBodyAt(sim::outfall::kStairTileX - 1, sim::outfall::kStairTileY,
                        sim::outfall::kLevel2Band);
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

TEST_CASE("F2: steel can't finish the Thin Fellow; the Flame makes him shed the skin") {
    render::SessionConfig cfg = dungeonConfig();
    render::Session session(cfg);
    const sim::Spell* sting = session.tavern().spellbook().find("sting");
    REQUIRE(sting != nullptr);
    REQUIRE(session.tavern().dialogue().grimoire().learn(*sting));
    REQUIRE(session.tavern().equippedSpell() != nullptr);
    REQUIRE(session.tavern().equippedSpell()->id == "sting");

    standByThinFellow(session, sim::kFacingWest);
    session.interact();
    REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);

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
    CHECK_FALSE(session.dungeon().sleeveKnifeDropped());

    // The link, onto him. It can slip, and it cools between tries.
    bool flameLine = false;
    for (int i = 0; i < 60 &&
                    session.dungeon().thinFellowState() != sim::DungeonBossState::Settled;
         ++i) {
        session.tavern().setPlayerHealth(400, 400);
        standByThinFellow(session, sim::kFacingWest);
        for (int wait = 0; wait < 200 && session.tavern().castCooldownLeft() > 0; ++wait) {
            session.stepMany(sim::MoveInput{}, 10);
        }
        session.stepMany(sim::MoveInput{}, 120);  // wind back
        standByThinFellow(session, sim::kFacingWest);
        session.castEquipped();
        flameLine = flameLine || contains(session.lastMessage(), "THE FLAME CATCHES HIM");
    }
    REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Settled);
    CHECK(flameLine);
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

TEST_CASE("F2: a link on a Thin Fellow who isn't worn down only stings") {
    render::Session session(dungeonConfig());
    const sim::Spell* sting = session.tavern().spellbook().find("sting");
    REQUIRE(sting != nullptr);
    REQUIRE(session.tavern().dialogue().grimoire().learn(*sting));
    standByThinFellow(session, sim::kFacingWest);
    session.interact();
    bool opened = false;
    for (int i = 0; i < 30 && !opened; ++i) {
        session.tavern().setPlayerHealth(400, 400);
        for (int wait = 0; wait < 200 && session.tavern().castCooldownLeft() > 0; ++wait) {
            session.stepMany(sim::MoveInput{}, 10);
        }
        session.stepMany(sim::MoveInput{}, 120);
        standByThinFellow(session, sim::kFacingWest);
        session.castEquipped();
        opened = contains(session.lastMessage(), "NOT YET");
    }
    CHECK(opened);
    CHECK(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);
    CHECK_FALSE(session.dungeon().sleeveKnifeDropped());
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
