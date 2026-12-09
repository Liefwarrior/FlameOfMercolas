// PHASE 14 -- THE PROOF. Save, load, run N ticks has to equal run N ticks.
//
// A Gilded Gull on the real Docks, driven the way the twin-run gate drives it
// (a hand in a purse every ninety seconds, a roof-run every four minutes, a
// contract taken every five, a fight lost every seven) and the way the client
// drives it (sixty movement steps to the second, the body told where it is on
// every one, the shove the room asks for applied to the body).
//
// Run room A for T seconds. Save it -- the room and the body. Build room B
// from nothing, exactly as a fresh boot would, put its engine clock back on
// A's tick and load the save onto it. The two must hash the same RIGHT THEN,
// re-encode to the same bytes, and then hash the same after every one of the
// next N seconds. At three different T: a quiet evening, mid-brawl with a
// bouncer crossing the room, and a save just before midnight that has to
// carry a day turning over (a new board, a new day number) after the load.

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/sim/actor.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/engine.hpp"
#include "granadad/sim/player.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/world_hash.hpp"

using namespace granadad::sim;
namespace content = granadad::content;

namespace {

using Bytes = std::vector<std::uint8_t>;

constexpr std::uint64_t kSeed = 0x4752414E41444144ull;

content::World& docksWorld() {
    // Shared by every room in the file: nothing in a Tavern or a body ever
    // writes to the world, and loading the Docks twice per case is the
    // expensive half of this suite.
    static content::World world = content::loadWorldFile(content::bakedMap(docks::kWorldName));
    return world;
}

const TileQuery& docksTiles() {
    static const TileQuery tiles(docksWorld());
    return tiles;
}

/// A tavern, an engine and a body, and the loop that drives all three --
/// test_tavern.cpp's Room, plus the gate workload's scripted verbs keyed off
/// the engine's own tick so that two rooms on the same tick do the same thing.
class Gull {
public:
    explicit Gull(std::int32_t timeOfDay, std::uint64_t seed = kSeed)
        : engine_(std::make_unique<PhasedEngine>(seed, docksWorld())),
          body_(std::make_unique<PlayerBody>(docksTiles(), gull::kBartenderX, gull::kBarY - 1,
                                             gull::kGroundBand, kFacingSouth)) {
        auto tavern =
            std::make_unique<Tavern>(docksTiles(), timeOfDay, seed, content::contentDir());
        tavern_ = tavern.get();
        engine_->register_system(std::move(tavern));
        engine_->boot();
        tavern_->setPlayer(body_->x(), body_->y(), body_->band());
    }

    [[nodiscard]] Tavern& tavern() noexcept { return *tavern_; }
    [[nodiscard]] const Tavern& tavern() const noexcept { return *tavern_; }
    [[nodiscard]] PlayerBody& body() noexcept { return *body_; }
    [[nodiscard]] PhasedEngine& engine() noexcept { return *engine_; }

    void run(int seconds) {
        for (int second = 0; second < seconds; ++second) {
            for (int step = 0; step < kStepsPerSecond; ++step) {
                tavern_->setPlayer(body_->x(), body_->y(), body_->band());
                tavern_->stepMovement();
                const std::int32_t shoveX = tavern_->takePlayerShoveX();
                const std::int32_t shoveY = tavern_->takePlayerShoveY();
                if (shoveX != 0 || shoveY != 0) {
                    body_->push(shoveX, shoveY);
                }
                body_->step(MoveInput{});
            }
            tavern_->setPlayer(body_->x(), body_->y(), body_->band());
            engine_->tick();
            script(engine_->current_tick());
        }
    }

    [[nodiscard]] std::uint64_t hash() const {
        HashSink sink(tavern_->id().salt());
        tavern_->hash_into(sink);
        return sink.finished();
    }

    [[nodiscard]] Bytes roomImage() const {
        Bytes out;
        tavern_->encodeSave(out);
        return out;
    }

    [[nodiscard]] Bytes bodyImage() const {
        Bytes out;
        body_->encodeSave(out);
        return out;
    }

    /// What a CONTINUE does: the clock back on the saved tick, then the
    /// room, then the body.
    [[nodiscard]] bool load(std::int64_t tick, const Bytes& room, const Bytes& body) {
        engine_->restore_tick(tick);
        return tavern_->decodeSave(room) && body_->decodeSave(body);
    }

private:
    /// The gate workload's TavernDriverSystem verbs, at its cadences. A
    /// conversation is opened AND closed inside one call, so a save taken
    /// between seconds never lands mid-conversation.
    void script(std::int64_t tick) {
        if (tick % 90 == 0 && tavern_->talkTo()) {
            const std::vector<Topic>& topics = tavern_->dialogue().topics();
            for (std::size_t i = 0; i < topics.size(); ++i) {
                if (topics[i].kind == TopicKind::PickPocket) {
                    (void)tavern_->chooseTopic(i);
                    break;
                }
            }
            tavern_->endConversation();
        }
        if (tick % 240 == 0) {
            tavern_->dialogue().noteCrime(Crime::RoofRun, false);
        }
        if (tick % 300 == 0) {
            ContractBoard& board = tavern_->dialogue().contracts();
            for (const Contract& row : board.contracts()) {
                if (row.state == ContractState::Offered) {
                    (void)board.take(row.id);
                    break;
                }
            }
        }
        if (tick % 420 == 0) {
            for (const Actor& actor : tavern_->actors()) {
                if (actor.present() && actor.role() == ActorRole::Patron) {
                    tavern_->concedeTo(actor.id());
                    tavern_->reviveAfterDefeat();
                    break;
                }
            }
        }
    }

    std::unique_ptr<PhasedEngine> engine_;
    std::unique_ptr<PlayerBody> body_;
    Tavern* tavern_ = nullptr;
};

/// Saves `a`, loads it onto a freshly built room at the same hour and seed,
/// checks the two agree now, then runs both `after` seconds and checks they
/// agree after every one. Returns the second they first disagreed on, or -1.
int resumeAndCompare(Gull& a, std::int32_t bootTime, int after) {
    REQUIRE(a.tavern().canSave());
    const Bytes room = a.roomImage();
    const Bytes body = a.bodyImage();
    const std::int64_t tick = a.engine().current_tick();

    Gull b(bootTime);
    // A fresh room is NOT the saved one -- otherwise this proves nothing.
    CHECK(b.hash() != a.hash());
    REQUIRE(b.load(tick, room, body));
    CHECK(b.engine().current_tick() == tick);
    CHECK(b.hash() == a.hash());
    CHECK(b.body().digest() == a.body().digest());
    // A loaded room saves to the very bytes it was loaded from.
    CHECK(b.roomImage() == room);
    CHECK(b.bodyImage() == body);
    CHECK(b.tavern().canSave());

    for (int second = 1; second <= after; ++second) {
        a.run(1);
        b.run(1);
        if (a.hash() != b.hash() || a.body().digest() != b.body().digest()) {
            return second;
        }
    }
    return -1;
}

}  // namespace

TEST_CASE("a quiet evening saved at ten minutes resumes tick for tick") {
    Gull a(hourOfDay(19));
    a.run(600);
    // The scripted verbs actually moved things, or this would be comparing
    // an untouched room to an untouched room.
    CHECK(a.tavern().dialogue().contracts().takenCount() > 0);
    CHECK(a.tavern().dialogue().crimes().tally(Crime::RoofRun) > 0);
    CHECK(a.tavern().presentCount() > 0);
    const int diverged = resumeAndCompare(a, hourOfDay(19), 300);
    CHECK(diverged == -1);
}

TEST_CASE("a save taken mid-brawl resumes through the warning and the door") {
    Gull a(hourOfDay(19));
    a.run(2);
    const Tavern::PunchResult punch = a.tavern().playerPunchNearest();
    REQUIRE(punch.swung);
    a.run(3);
    // Mid-incident: the house has noticed and a bouncer is on his way over,
    // the punched man's swing clocks and the player's recovery are live.
    REQUIRE(a.tavern().playerStanding() != Standing::Welcome);
    const int diverged = resumeAndCompare(a, hourOfDay(19), 150);
    CHECK(diverged == -1);
    // ...and the incident played out after the load, in both rooms alike.
    CHECK(a.tavern().warningsGiven() >= 1);
}

TEST_CASE("a save just before midnight carries the day turning over") {
    const std::int32_t boot = hourOfDay(23, 58);
    Gull a(boot);
    a.run(30);
    const std::int32_t dayBefore = a.tavern().dialogue().contracts().day();
    const int diverged = resumeAndCompare(a, boot, 300);
    CHECK(diverged == -1);
    CHECK(a.tavern().dialogue().contracts().day() == dayBefore + 1);
}

TEST_CASE("a bad room image is refused and the room is left as it was") {
    Gull a(hourOfDay(19));
    a.run(95);
    const Bytes good = a.roomImage();

    Gull b(hourOfDay(19));
    const std::uint64_t before = b.hash();
    const Bytes beforeImage = b.roomImage();

    Bytes bumped = good;
    bumped[2] = static_cast<std::uint8_t>(bumped[2] + 1U);
    CHECK_FALSE(b.tavern().decodeSave(bumped));
    CHECK(b.hash() == before);

    // Short by one: the last line said is half there. Every sub-image before
    // it -- the roster, the kit, the director, the spell state -- has been
    // parsed by then, so a decode that committed as it went would show here.
    Bytes cut = good;
    cut.pop_back();
    CHECK_FALSE(b.tavern().decodeSave(cut));
    CHECK(b.hash() == before);
    CHECK(b.roomImage() == beforeImage);

    Bytes longer = good;
    longer.push_back(0);
    CHECK_FALSE(b.tavern().decodeSave(longer));
    CHECK(b.hash() == before);

    // A save from another world seed is another world.
    Gull other(hourOfDay(19), kSeed ^ 0xFFull);
    const std::uint64_t otherBefore = other.hash();
    CHECK_FALSE(other.tavern().decodeSave(good));
    CHECK(other.hash() == otherBefore);
}

TEST_CASE("PlayerBody: a body saved in the air lands the same way") {
    PlayerBody body(docksTiles(), gull::kBartenderX, gull::kBarY - 1, gull::kGroundBand,
                    kFacingSouth);
    MoveInput walk;
    walk.forward = 1;
    for (int i = 0; i < 20; ++i) {
        body.step(walk);
    }
    REQUIRE(body.jump());
    for (int i = 0; i < 5; ++i) {
        body.step(walk);
    }
    REQUIRE(body.jumping());
    Bytes image;
    body.encodeSave(image);

    PlayerBody fresh(docksTiles(), gull::kBartenderX, gull::kBarY - 1, gull::kGroundBand, 0);
    CHECK(fresh.digest() != body.digest());
    REQUIRE(fresh.decodeSave(image));
    CHECK(fresh.digest() == body.digest());
    Bytes again;
    fresh.encodeSave(again);
    CHECK(again == image);
    for (int i = 0; i < 60; ++i) {
        body.step(walk);
        fresh.step(walk);
        CHECK(fresh.digest() == body.digest());
    }

    // Refused, and untouched.
    PlayerBody target(docksTiles(), gull::kBartenderX, gull::kBarY - 1, gull::kGroundBand, 0);
    const std::uint64_t before = target.digest();
    Bytes bumped = image;
    bumped[2] = static_cast<std::uint8_t>(bumped[2] + 1U);
    CHECK_FALSE(target.decodeSave(bumped));
    Bytes cut = image;
    cut.pop_back();
    CHECK_FALSE(target.decodeSave(cut));
    Bytes longer = image;
    longer.push_back(0);
    CHECK_FALSE(target.decodeSave(longer));
    CHECK(target.digest() == before);
}

TEST_CASE("PhasedEngine::restore_tick puts the clock back and keeps ticking from it") {
    Gull a(hourOfDay(12));
    a.engine().restore_tick(4321);
    CHECK(a.engine().current_tick() == 4321);
    a.run(1);
    CHECK(a.engine().current_tick() == 4322);
    CHECK_THROWS(a.engine().restore_tick(-1));
}
