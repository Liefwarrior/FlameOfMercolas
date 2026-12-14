// PHASE 15 (Lane R) -- the Ring of Illusion and core act-as Persona.
// Proves the raws table, judgeAct truth table, Persona hash/save isolation,
// Watch frisk/warrant/watchKin, Flame pierce & out-of-character breaks,
// bench pierce, street deference (Part & Revere), and Session guise menu/save.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/crime.hpp"
#include "granadad/sim/persona.hpp"
#include "granadad/sim/stealth.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/world_hash.hpp"

using namespace granadad::render;
using namespace granadad::sim;

namespace {

[[nodiscard]] SessionConfig makeConfig() {
    SessionConfig config;
    config.world = "docks_surface";
    config.width = 1280;
    config.height = 720;
    config.timeOfDay = 16 * 3600;
    config.timeOfDayGiven = true;
    config.openingPage = false;
    config.contentDir = granadad::content::contentDir();
    return config;
}

}  // namespace

TEST_CASE("guises.json loads cleanly with the four ruled faces, the skyrunner, and ring_of_illusion") {
    const GuiseTable table = GuiseTable::load(granadad::content::contentDir());
    REQUIRE(table.loaded());
    CHECK(table.warnings().empty());
    CHECK(table.ringId() == "ring_of_illusion");
    // four in guises.json, plus the skyrunner from guises_extra.json
    CHECK(table.rows().size() == 5U);
    CHECK_FALSE(table.menuLine().empty());
    CHECK_FALSE(table.breakLine().empty());
    CHECK_FALSE(table.pierceLine().empty());
    CHECK_FALSE(table.benchLine().empty());

    const GuiseRow* dock = table.row(Guise::Dockhand);
    const GuiseRow* watch = table.row(Guise::Watchman);
    const GuiseRow* priest = table.row(Guise::Priest);
    const GuiseRow* shop = table.row(Guise::Shopkeeper);
    REQUIRE(dock != nullptr);
    REQUIRE(watch != nullptr);
    REQUIRE(priest != nullptr);
    REQUIRE(shop != nullptr);

    CHECK(dock->frisked);
    CHECK_FALSE(dock->watchKin);
    CHECK(dock->posture == StreetPosture::None);

    CHECK_FALSE(watch->frisked);
    CHECK(watch->watchKin);
    CHECK(watch->posture == StreetPosture::Part);

    CHECK_FALSE(priest->frisked);
    CHECK_FALSE(priest->watchKin);
    CHECK(priest->posture == StreetPosture::Revere);

    CHECK(shop->frisked);
    CHECK_FALSE(shop->watchKin);
    CHECK(shop->posture == StreetPosture::None);

    // the one face a wire fits
    const GuiseRow* sky = table.row(Guise::Skyrunner);
    REQUIRE(sky != nullptr);
    CHECK(sky->frisked);
    CHECK_FALSE(sky->watchKin);
    CHECK(sky->posture == StreetPosture::None);
    CHECK(table.fits(Guise::Skyrunner, GuiseAct::Pick));
    CHECK(table.fits(Guise::Skyrunner, GuiseAct::RoofRun));
    CHECK(guiseSymbol(Guise::Skyrunner) == "skyrunner");
}

TEST_CASE("a persona saved before the skyrunner still loads, with the sixth face clean") {
    Persona p;
    p.put(Guise::Watchman);
    p.addHeat(Guise::Watchman, 7);
    std::vector<std::uint8_t> v2;
    p.encodeSave(v2);
    // v2 is head(3) presented(1) breaks(4) cooled(8) heat(6*4) warrant(6); v1 had five of each
    REQUIRE(v2.size() == 46U);
    std::vector<std::uint8_t> v1(v2.begin(), v2.begin() + 36);
    v1.insert(v1.end(), v2.begin() + 40, v2.end() - 1);
    v1[2] = 1;
    Persona old;
    REQUIRE(old.decodeSave(v1));
    CHECK(old.presented() == Guise::Watchman);
    CHECK(old.heat(Guise::Watchman) == p.heat(Guise::Watchman));
    CHECK(old.heat(Guise::Skyrunner) == 0);
    CHECK_FALSE(old.wanted(Guise::Skyrunner));
}

TEST_CASE("judgeAct enforces fitting acts, out-of-character breaks, and Flame pierce") {
    const GuiseTable table = GuiseTable::load(granadad::content::contentDir());
    REQUIRE(table.loaded());

    // Unseen acts never report and never break any guise.
    for (const Guise g : {Guise::None, Guise::Dockhand, Guise::Watchman, Guise::Priest,
                          Guise::Shopkeeper}) {
        const ActVerdict unseen = judgeAct(g, table, GuiseAct::Killing, false, Seer::Priest);
        CHECK(unseen.report == ActReport::Nobody);
        CHECK(unseen.breaks == GuiseBreak::None);
    }

    // Fitting act seen by a Stranger goes onto the guise, not the true man.
    {
        const ActVerdict v =
            judgeAct(Guise::Dockhand, table, GuiseAct::Smuggle, true, Seer::Stranger);
        CHECK(v.report == ActReport::Guise);
        CHECK(v.breaks == GuiseBreak::None);
    }
    {
        const ActVerdict v =
            judgeAct(Guise::Watchman, table, GuiseAct::Steel, true, Seer::Stranger);
        CHECK(v.report == ActReport::Guise);
        CHECK(v.breaks == GuiseBreak::None);
    }
    {
        const ActVerdict v =
            judgeAct(Guise::Shopkeeper, table, GuiseAct::Fence, true, Seer::Stranger);
        CHECK(v.report == ActReport::Guise);
        CHECK(v.breaks == GuiseBreak::None);
    }

    // Out-of-character act seen by a Stranger breaks the face and reports to true man.
    {
        const ActVerdict v =
            judgeAct(Guise::Dockhand, table, GuiseAct::Burgle, true, Seer::Stranger);
        CHECK(v.report == ActReport::True);
        CHECK(v.breaks == GuiseBreak::OutOfCharacter);
    }
    {
        const ActVerdict v =
            judgeAct(Guise::Watchman, table, GuiseAct::Lift, true, Seer::Stranger);
        CHECK(v.report == ActReport::True);
        CHECK(v.breaks == GuiseBreak::OutOfCharacter);
    }
    {
        const ActVerdict v =
            judgeAct(Guise::Priest, table, GuiseAct::Brawl, true, Seer::Stranger);
        CHECK(v.report == ActReport::True);
        CHECK(v.breaks == GuiseBreak::OutOfCharacter);
    }

    // A killing fits NO face, ever.
    for (const Guise g : {Guise::Dockhand, Guise::Watchman, Guise::Priest, Guise::Shopkeeper}) {
        const ActVerdict v = judgeAct(g, table, GuiseAct::Killing, true, Seer::Stranger);
        CHECK(v.report == ActReport::True);
        CHECK(v.breaks == GuiseBreak::OutOfCharacter);
    }

    // Flame's pierce: Priest or Wielder sees through ANY guise even on a fitting act.
    for (const Seer seer : {Seer::Priest, Seer::Wielder}) {
        const ActVerdict v = judgeAct(Guise::Dockhand, table, GuiseAct::Smuggle, true, seer);
        CHECK(v.report == ActReport::True);
        CHECK(v.breaks == GuiseBreak::Pierced);
    }
}

TEST_CASE("Persona hashes zero bytes while inactive, and round-trips heat, warrants, and breaks") {
    Persona empty;
    CHECK_FALSE(empty.active());
    HashSink baseline(12345ULL);
    HashSink withEmpty(12345ULL);
    empty.hashInto(withEmpty);
    CHECK(baseline.finished() == withEmpty.finished());

    Persona p;
    p.put(Guise::Watchman);
    p.addHeat(Guise::Watchman, kWarrantAt);
    CHECK(p.wanted(Guise::Watchman));
    CHECK_FALSE(p.wanted(Guise::Dockhand));
    p.cool(kHeatCoolSeconds * 10);
    CHECK(p.heat(Guise::Watchman) < kWarrantAt);
    p.breakIllusion();
    CHECK(p.presented() == Guise::None);
    CHECK(p.breaks() == 1);
    CHECK(p.active());

    std::vector<std::uint8_t> bytes;
    p.encodeSave(bytes);
    Persona decoded;
    REQUIRE(decoded.decodeSave(bytes));
    CHECK(decoded == p);

    // Reject truncated or out-of-range image atomically.
    std::vector<std::uint8_t> shortBytes = bytes;
    shortBytes.pop_back();
    Persona untouched;
    untouched.put(Guise::Priest);
    CHECK_FALSE(untouched.decodeSave(shortBytes));
    CHECK(untouched.presented() == Guise::Priest);
}

TEST_CASE("Ring of Illusion drives Session guise picker, Watch/crime rules, and save/load") {
    const SessionConfig cfg = makeConfig();
    Session session(cfg);
    Tavern& room = session.tavern();

    const std::int32_t ringIdx = room.items().indexOf("ring_of_illusion");
    REQUIRE(ringIdx >= 0);

    // Without wearing the ring, putting a face up is refused.
    CHECK_FALSE(room.wearingIllusionRing());
    CHECK_FALSE(room.setGuise(Guise::Watchman));
    CHECK(room.presentedGuise() == Guise::None);

    // Add and wear the ring.
    REQUIRE(room.grantItem("ring_of_illusion", 1));
    REQUIRE(room.wearItem(ringIdx).result == ServiceResult::Served);
    REQUIRE(room.wearingIllusionRing());

    // Open the guise picker front page and pick WATCHMAN (row 1).
    session.openGuiseMenu();
    REQUIRE(session.guiseMenuOpen());
    session.movePauseCursor(1);
    session.choosePause();
    CHECK_FALSE(session.guiseMenuOpen());
    CHECK(room.presentedGuise() == Guise::Watchman);
    CHECK_FALSE(room.presentedFrisked());
    CHECK(room.presentedWatchKin());
    CHECK(room.presentedPosture() == StreetPosture::Part);
    CHECK(session.standingLine() == "AS WATCHMAN");

    // Fitting act (Steel) adds heat to the Watchman guise, NOT the MC's own ledger.
    const std::int32_t mcHeatBefore = room.dialogue().crimes().heat();
    const ActVerdict fit = room.noteStreetAct(GuiseAct::Steel, 15, true, Seer::Stranger);
    CHECK(fit.report == ActReport::Guise);
    CHECK(room.persona().heat(Guise::Watchman) == 15);
    CHECK(room.dialogue().crimes().heat() == mcHeatBefore);

    // Step so WardPopulation receives the Watchman guise, then save & reload cleanly.
    session.stepMany(MoveInput{}, 5);
    std::string why;
    const std::vector<std::uint8_t> saved = session.encodeSave(1767268800ULL, &why);
    CAPTURE(why);
    REQUIRE_FALSE(saved.empty());
    std::unique_ptr<Session> loaded = Session::loadSave(cfg, saved, &why);
    CAPTURE(why);
    REQUIRE(loaded != nullptr);
    CHECK(loaded->tavern().presentedGuise() == Guise::Watchman);
    CHECK(loaded->tavern().persona().heat(Guise::Watchman) == 15);
    CHECK(loaded->simHash() == session.simHash());

    // Flame's pierce: a Priest witnessing a fitting act breaks the guise and charges the MC.
    const ActVerdict pierced =
        loaded->tavern().noteStreetAct(GuiseAct::Steel, 12, true, Seer::Priest);
    CHECK(pierced.report == ActReport::True);
    CHECK(pierced.breaks == GuiseBreak::Pierced);
    CHECK(loaded->tavern().presentedGuise() == Guise::None);
    CHECK(loaded->tavern().persona().breaks() == 1);
    CHECK(loaded->tavern().dialogue().crimes().heat() == mcHeatBefore + 12);
    CHECK_FALSE(loaded->tavern().takeGuiseBreakLine().empty());

    // Out-of-character break: Priest throwing a brawl punch drops the guise.
    REQUIRE(loaded->tavern().setGuise(Guise::Priest));
    CHECK(loaded->tavern().presentedPosture() == StreetPosture::Revere);
    const ActVerdict ooc = loaded->tavern().noteStreetAct(GuiseAct::Brawl, 10, true, Seer::Stranger);
    CHECK(ooc.report == ActReport::True);
    CHECK(ooc.breaks == GuiseBreak::OutOfCharacter);
    CHECK(loaded->tavern().presentedGuise() == Guise::None);
    CHECK(loaded->tavern().persona().breaks() == 2);

    // Bench pierce: arrest while disguised transfers guise heat to MC and drops the face.
    REQUIRE(loaded->tavern().setGuise(Guise::Dockhand));
    loaded->tavern().persona().addHeat(Guise::Dockhand, 25);
    const std::int32_t heatBeforeArrest = loaded->tavern().dialogue().crimes().heat();
    loaded->tavern().arrestByStreetWatch("Watchman Test");
    CHECK(loaded->tavern().presentedGuise() == Guise::None);
    CHECK(loaded->tavern().persona().heat(Guise::Dockhand) == 0);
    CHECK(loaded->tavern().dialogue().crimes().heat() >= heatBeforeArrest + 25);
    CHECK(loaded->tavern().lastGuiseBreak() == GuiseBreak::Bench);
}

// ---------------------------------------------------------------------------
// R3 (auditor findings 4 and 5): the breaks through the paths a player uses
// ---------------------------------------------------------------------------

namespace {

/// Session::kWardWitnessTiles (private): how far the street's eyes reach for
/// a crime done across a talk.
constexpr std::int32_t kStreetEyesTiles = 8;

/// The ring on, and `guise` up, through the room's own verbs.
void putOnFace(Session& session, Guise guise) {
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

struct PickStand {
    bool found = false;
    std::int32_t hour = 0;
    std::int32_t room = 0;
};

/// Kneels at that box under `guise` and works the wire: the use key (which
/// puts the wire in, Session::steal's lock seam) and a few probes.
void pickUnder(Session& session, const PickStand& at, Guise guise) {
    const gull::GuestRoom& r = gull::kRooms[at.room];
    putOnFace(session, guise);
    session.tavern().setPicks(5);
    session.placeBodyAt(r.standX, r.standY, gull::kUpperBand);
    session.stepMany(MoveInput{}, 2);
    session.steal();
    REQUIRE(session.picking());
    for (int i = 0; i < 3 && session.picking(); ++i) {
        session.probeLock();
        session.stepMany(MoveInput{}, 1);
    }
}

/// A Gull guest room's box (not one you rent) worked at an hour when the
/// house's own eyes catch it (`watched`), or don't. Searched over the day,
/// a fresh session each try, under the dockhand's face: the answer is the
/// house's schedule and its notice rule, not a body placed to make it true.
[[nodiscard]] PickStand findPickStand(bool watched) {
    for (std::int32_t hour = 0; hour < 24; ++hour) {
        for (std::int32_t room = 1; room < gull::kRoomCount; ++room) {
            SessionConfig config = makeConfig();
            config.timeOfDay = hour * 3600;
            Session session(config);
            const PickStand at{true, hour, room};
            pickUnder(session, at, Guise::Dockhand);
            const bool seen = session.tavern().persona().breaks() > 0;
            if (seen == watched) {
                return at;
            }
        }
    }
    return {};
}

}  // namespace

TEST_CASE("R3: no face carries a pick -- a dockhand who picks locks breaks the illusion") {
    // The ruled example (REMAN-ARTIFACTS section 9), in the table: no face
    // fits GuiseAct::Pick, so a seen pick drops any of them.
    const GuiseTable table = GuiseTable::load(granadad::content::contentDir());
    REQUIRE(table.loaded());
    CHECK(guiseActSymbol(GuiseAct::Pick) == "pick");
    GuiseAct parsed = GuiseAct::Lift;
    REQUIRE(guiseActFromSymbol("pick", parsed));
    CHECK(parsed == GuiseAct::Pick);
    for (const Guise g : {Guise::Dockhand, Guise::Watchman, Guise::Priest, Guise::Shopkeeper}) {
        CAPTURE(guiseSymbol(g));
        CHECK_FALSE(table.fits(g, GuiseAct::Pick));
        const ActVerdict seen = judgeAct(g, table, GuiseAct::Pick, true, Seer::Stranger);
        CHECK(seen.breaks == GuiseBreak::OutOfCharacter);
        CHECK(seen.report == ActReport::True);
        const ActVerdict unseen = judgeAct(g, table, GuiseAct::Pick, false, Seer::Stranger);
        CHECK(unseen.breaks == GuiseBreak::None);
        CHECK(unseen.report == ActReport::Nobody);
    }
    // And through the room: the wire into a strange box in front of somebody,
    // under each of the four faces, drops it. Today nobody in the Gull ever
    // climbs to the guest floor (no hour finds a witness there -- see
    // LANE-NOTES), so this half runs only once the house has eyes upstairs;
    // until then it says so instead of passing quietly.
    const PickStand watched = findPickStand(true);
    WARN_MESSAGE(watched.found, "nobody is ever on the Gull's guest floor to see a pick");
    if (watched.found) {
        MESSAGE("watched: hour " << watched.hour << ", room " << watched.room);
        for (const Guise g :
             {Guise::Dockhand, Guise::Watchman, Guise::Priest, Guise::Shopkeeper}) {
            CAPTURE(guiseSymbol(g));
            SessionConfig config = makeConfig();
            config.timeOfDay = watched.hour * 3600;
            Session session(config);
            pickUnder(session, watched, g);
            CHECK(session.tavern().presentedGuise() == Guise::None);
            CHECK(session.tavern().lastGuiseBreak() == GuiseBreak::OutOfCharacter);
            CHECK(session.tavern().persona().breaks() >= 1);
        }
    }
}

TEST_CASE("R3: a pick nobody sees keeps the face") {
    const PickStand alone = findPickStand(false);
    REQUIRE_MESSAGE(alone.found, "no hour when a guest's box is unwatched");
    MESSAGE("alone: hour " << alone.hour << ", room " << alone.room);
    SessionConfig config = makeConfig();
    config.timeOfDay = alone.hour * 3600;
    Session session(config);
    pickUnder(session, alone, Guise::Dockhand);
    CHECK(session.tavern().presentedGuise() == Guise::Dockhand);
    CHECK(session.tavern().lastGuiseBreak() == GuiseBreak::None);
    CHECK(session.tavern().persona().breaks() == 0);
}

TEST_CASE("R3: a real priest of the Flame in sight pierces the face (seerInSight, no injected Seer)") {
    // Leaning on somebody is the Watch being the Watch: under the WATCHMAN
    // face it fits, so a stranger watching only puts heat on the face. The
    // one thing that drops it is a priest of the Flame on the street who can
    // see you do it -- found on the live roster, not handed in.
    bool pierced = false;
    for (std::int32_t hour = 6; hour < 23 && !pierced; ++hour) {
        SessionConfig config = makeConfig();
        config.timeOfDay = hour * 3600;
        Session session(config);
        const WardPopulation& people = session.people();
        for (const WardActor& priest : people.actors()) {
            if (pierced) {
                break;
            }
            if (!priest.visible() || priest.type != WardType::PriestOfTheFlame) {
                continue;
            }
            for (const WardActor& mark : people.actors()) {
                if (!mark.visible() || mark.dead || !isPerson(mark.type) || mark.coin <= 0 ||
                    mark.band != priest.band || mark.type == WardType::MilitiaWatch ||
                    mark.type == WardType::PriestOfTheFlame ||
                    std::max(std::abs(mark.x - priest.x), std::abs(mark.y - priest.y)) > 4) {
                    continue;
                }
                // A tile beside the mark the priest can see.
                bool placed = false;
                const std::int32_t offs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (const auto& o : offs) {
                    const std::int32_t sx = mark.x + o[0];
                    const std::int32_t sy = mark.y + o[1];
                    if (!session.tiles().standable(sx, sy, mark.band) ||
                        people.seerInSight(sx, sy, mark.band, kStreetEyesTiles,
                                           mark.id) != Seer::Priest) {
                        continue;
                    }
                    session.body().placeAt(sx, sy, mark.band);
                    session.body().setYaw(bearingTo(sx, sy, mark.x, mark.y));
                    placed = true;
                    break;
                }
                if (!placed) {
                    continue;
                }
                const std::int32_t markId = mark.id;
                putOnFace(session, Guise::Watchman);
                session.stepMany(MoveInput{}, 1);
                session.interact();
                if (!session.talking() || session.wardTalkingTo() != markId) {
                    session.closeConversation();
                    continue;
                }
                // Still in his sight as the hand goes out.
                REQUIRE(session.people().seerInSight(session.body().tileX(),
                                                     session.body().tileY(),
                                                     session.body().band(),
                                                     kStreetEyesTiles,
                                                     markId) == Seer::Priest);
                bool lean = false;
                const std::vector<Topic>& topics = session.tavern().dialogue().topics();
                for (std::size_t i = 0; i < topics.size(); ++i) {
                    if (topics[i].kind == TopicKind::Lean) {
                        session.chooseTopic(i);
                        lean = true;
                        break;
                    }
                }
                if (!lean) {
                    session.closeConversation();
                    continue;
                }
                MESSAGE("hour " << hour << ": leaned on ward #" << markId << " with priest #"
                                << priest.id << " watching: " << session.lastMessage()
                                << " | face heat " << session.tavern().persona().heat(Guise::Watchman)
                                << " | talking " << session.talking());
                CHECK(session.tavern().presentedGuise() == Guise::None);
                CHECK(session.tavern().lastGuiseBreak() == GuiseBreak::Pierced);
                CHECK(session.tavern().dialogue().crimes().tally(Crime::Extort) > 0);
                pierced = true;
                break;
            }
        }
    }
    REQUIRE_MESSAGE(pierced, "no priest of the Flame on the street with a mark in his sight");
}

TEST_CASE("R3: Father Maell in the Gull pierces the face (witnessSeer, no injected Seer)") {
    // He takes an evening hour at the Gull (19:00 to 21:30). A purse lifted
    // in front of him, under any face, is the pierce -- not the break a
    // stranger would cause -- because witnessSeer finds a priest among the
    // room's eyes.
    SessionConfig config = makeConfig();
    config.timeOfDay = 20 * 3600;
    Session session(config);
    const Actor* maell = nullptr;
    for (const Actor& actor : session.tavern().actors()) {
        if (actor.present() && actor.role() == ActorRole::PriestOfTheFlame) {
            maell = &actor;
        }
    }
    REQUIRE(maell != nullptr);
    const std::int32_t maellId = maell->id();
    // A drinker with a purse within a lift's reach of a tile Maell can see.
    bool lifted = false;
    for (const Actor& mark : session.tavern().actors()) {
        if (lifted) {
            break;
        }
        if (!mark.present() || mark.id() == maellId || mark.coin() <= 0 ||
            mark.role() == ActorRole::Vermin || isFloored(mark.activity()) ||
            mark.band() != maell->band()) {
            continue;
        }
        const std::int32_t offs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (const auto& o : offs) {
            const std::int32_t sx = mark.tileX() + o[0];
            const std::int32_t sy = mark.tileY() + o[1];
            if (!session.tiles().standable(sx, sy, mark.band())) {
                continue;
            }
            session.placeBodyAt(sx, sy, mark.band());
            session.body().setYaw(bearingTo(sx, sy, mark.tileX(), mark.tileY()));
            session.stepMany(MoveInput{}, 1);
            if (session.tavern().witnessSeer(mark.id()) != Seer::Priest) {
                continue;
            }
            putOnFace(session, Guise::Shopkeeper);
            const std::int32_t markId = mark.id();
            session.lift();
            MESSAGE("lifted at " << sx << "," << sy << " off actor #" << markId << ": "
                                 << session.lastMessage());
            CHECK(session.tavern().presentedGuise() == Guise::None);
            CHECK(session.tavern().lastGuiseBreak() == GuiseBreak::Pierced);
            lifted = true;
            break;
        }
    }
    REQUIRE_MESSAGE(lifted, "nobody to lift from in Father Maell's sight");
}
