// PHASE 14 -- THE WARD'S PEOPLE, SAVED AND LOADED.
//
// The plan's own proof (OBLIVION-PLAN 8.7): *save, load, run N ticks* must
// equal *run N ticks straight*, by world hash, at a day hour and at 01:00 --
// the night tick, the expensive one. That's THE case in this file and the
// rest are the guard rails round it.
//
// HOW THE DISTRICT IS DRIVEN. The gate's workload (src/gate/workload.cpp)
// registers the compound roll and then the people, both in the Actors phase,
// on one PhasedEngine. Putting an engine's clock back on tick T is the
// container's job, not this file's, so these cases drive the two systems by
// hand, exactly the way PhasedEngine::tick() does: a CounterRandomSource on
// (seed, the system's salt), begun on the tick, a TickContext, the roll first
// and the people second. Both twins go through the same driver, so the only
// difference between them is the save.
//
// WHAT IT COSTS. A night tick is ~31 ms in Debug, so N is in the low
// hundreds. The night case runs ~580 ticks all told, the day case ~840.

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/sim/actor.hpp"
#include "granadad/sim/brawl.hpp"
#include "granadad/sim/compound.hpp"
#include "granadad/sim/engine.hpp"
#include "granadad/sim/notables.hpp"
#include "granadad/sim/rng.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/world_hash.hpp"
#include "support/ward_fixture.hpp"

using namespace granadad;
using granadad::testfix::kSeed;
using granadad::testfix::sharedTiles;
using granadad::testfix::sharedWorld;
using granadad::testfix::wardAt;

namespace {

const sim::NotableRegistry& notables() {
    static const sim::NotableRegistry loaded = sim::NotableRegistry::load(content::contentDir());
    return loaded;
}

[[nodiscard]] std::vector<std::uint8_t> saved(const sim::WardPopulation& people) {
    std::vector<std::uint8_t> out;
    people.encodeSave(out);
    return out;
}

[[nodiscard]] std::vector<std::uint8_t> saved(const sim::Ward& ward) {
    std::vector<std::uint8_t> out;
    ward.encodeSave(out);
    return out;
}

// The section hash the engine would fold for this system.
[[nodiscard]] std::uint64_t digest(const sim::SimulationSystem& system) {
    sim::HashSink sink(system.id().salt());
    system.hash_into(sink);
    return sink.finished();
}

// One tick of one system, the way PhasedEngine::tick() hands it one.
void tickOnce(sim::SimulationSystem& system, std::int64_t tick) {
    sim::CounterRandomSource rng(kSeed, system.id().salt());
    rng.begin_tick(static_cast<std::uint64_t>(tick));
    const sim::TickContext context(tick, system.phase(), rng, sharedWorld());
    system.tick(context);
}

// The gate's district -- the roll and the people -- off the engine.
class District {
public:
    explicit District(std::int32_t startSecond, std::uint64_t seed = kSeed)
        : ward_(std::make_unique<sim::Ward>(seed, content::contentDir(), notables())),
          people_(std::make_unique<sim::WardPopulation>(sharedTiles(), startSecond, seed,
                                                        content::contentDir())) {}

    [[nodiscard]] sim::Ward& ward() noexcept { return *ward_; }
    [[nodiscard]] sim::WardPopulation& people() noexcept { return *people_; }
    [[nodiscard]] std::int64_t tick() const noexcept { return tick_; }

    // Registration order, which is execution order inside one phase.
    void run(std::int64_t ticks) {
        for (std::int64_t t = 0; t < ticks; ++t) {
            ++tick_;
            tickOnce(*ward_, tick_);
            tickOnce(*people_, tick_);
        }
    }

    // A loaded district carries on from the tick its save was taken at.
    void resumeAt(std::int64_t tick) noexcept { tick_ = tick; }

private:
    std::unique_ptr<sim::Ward> ward_;
    std::unique_ptr<sim::WardPopulation> people_;
    std::int64_t tick_ = 0;
};

// THE STREET GOES BAD RIGHT BEFORE THE SAVE. The gate's own assault, once: a
// body on the Tarwalk struck with a fist, the alarm, the player standing
// there with a light, and somebody calmed by a spell -- so the blob carries
// flee and close latches, a downed or bloodied body, both phase-11 tails and
// the player push, not just a ward going about its day.
void stirTheStreet(sim::WardPopulation& people) {
    // Somebody on the Tarwalk if there's anybody there, else the first body on
    // the ward's own ground; and the first OTHER such body gets the calm.
    std::int32_t victim = -1;
    std::int32_t anybody = -1;
    for (const sim::WardActor& actor : people.actors()) {
        if (!actor.visible() || !sim::isPerson(actor.type) ||
            actor.type == sim::WardType::MilitiaWatch ||
            !people.onWalkingGround(actor.x, actor.y, actor.band)) {
            continue;
        }
        if (anybody < 0) {
            anybody = actor.id;
        }
        if (actor.x >= sim::wardplaces::kTarwalkX0 && actor.x <= sim::wardplaces::kTarwalkX1 &&
            actor.y >= sim::wardplaces::kTarwalkY0 && actor.y <= sim::wardplaces::kTarwalkY1) {
            victim = actor.id;
            break;
        }
    }
    if (victim < 0) {
        victim = anybody;
    }
    std::int32_t calmed = -1;
    for (const sim::WardActor& actor : people.actors()) {
        if (actor.id != victim && actor.visible() && sim::isPerson(actor.type)) {
            calmed = actor.id;
            break;
        }
    }
    REQUIRE(victim >= 0);
    REQUIRE(calmed >= 0);
    REQUIRE(calmed != victim);
    const sim::WardActor& body = *people.byId(victim);
    const std::int32_t x = body.x;
    const std::int32_t y = body.y;
    const std::int32_t band = body.band;
    people.setPlayer(x, y, band);
    people.setPlayerLightLuminance(9);
    people.applyMoraleOffset(calmed, 1, 600);
    (void)people.alarm(x, y, band, sim::alarmRadius(sim::AlarmSeverity::Blow),
                       sim::AlarmSeverity::Blow);
    sim::Fighter sheet;
    sheet.actorId = victim;
    sheet.weapon = sim::Weapon::Fists;
    sheet.intent = sim::Intent::Subdue;
    sheet.hp = body.hp;
    sheet.hpMax = sim::kActorHealth;
    const sim::Blow blow = sim::strike(sim::Weapon::Fists, sheet, 0x9E3779B97F4A7C15ULL);
    (void)people.applyStreetBlow(victim, sheet.hp, blow, /*lethal=*/false);
}

struct Twin {
    std::uint64_t people = 0;
    std::uint64_t ward = 0;
    std::string report;
};

[[nodiscard]] Twin read(District& district) {
    return Twin{digest(district.people()), digest(district.ward()),
                district.people().reportLine()};
}

// THE PROOF. Bake at `startSecond`, run `beforeSave` ticks (stirring the street
// `stirAt` ticks before the end, if asked), save, load into a district baked
// fresh at `loadSecond`, then run both `after` more ticks and compare.
void proveSaveLoad(std::int32_t startSecond, std::int64_t beforeSave, std::int64_t stirAt,
                   std::int32_t loadSecond, std::int64_t after) {
    District straight(startSecond);
    if (stirAt > 0) {
        straight.run(beforeSave - stirAt);
        stirTheStreet(straight.people());
        straight.run(stirAt);
        CHECK(straight.people().playerKnown());
        CHECK_FALSE(straight.people().moraleHolds().empty());
        CHECK(straight.people().playerLightLuminance() > 0);
    } else {
        straight.run(beforeSave);
    }
    const std::vector<std::uint8_t> peopleBlob = saved(straight.people());
    const std::vector<std::uint8_t> wardBlob = saved(straight.ward());
    MESSAGE("population blob at second " << straight.people().secondOfDay() << ": "
                                         << peopleBlob.size() << " bytes; roll blob "
                                         << wardBlob.size() << " bytes");

    // A fresh bake, never ticked -- and baked at another hour, so the clock
    // has to come out of the blob or nothing below holds.
    District loaded(loadSecond);
    REQUIRE(loaded.people().decodeSave(peopleBlob));
    REQUIRE(loaded.ward().decodeSave(wardBlob));
    loaded.resumeAt(straight.tick());

    const Twin atSave = read(straight);
    const Twin onLoad = read(loaded);
    CHECK(onLoad.people == atSave.people);
    CHECK(onLoad.ward == atSave.ward);
    CHECK(onLoad.report == atSave.report);
    CHECK(loaded.people().secondOfDay() == straight.people().secondOfDay());
    CHECK(saved(loaded.people()) == peopleBlob);
    CHECK(saved(loaded.ward()) == wardBlob);

    straight.run(after);
    loaded.run(after);
    const Twin straightEnd = read(straight);
    const Twin loadedEnd = read(loaded);
    CHECK(loadedEnd.people == straightEnd.people);
    CHECK(loadedEnd.ward == straightEnd.ward);
    CHECK(loadedEnd.report == straightEnd.report);
    // Bytes too: the hash covers what a policy reads, the blob covers that and
    // the route cache, so this is the stricter of the two.
    CHECK(saved(loaded.people()) == saved(straight.people()));
    // And the ward actually moved in between, or none of this proved a thing.
    CHECK(straightEnd.people != atSave.people);
}

}  // namespace

TEST_CASE("save at 01:01, load, run on == run on straight (the night tick)") {
    // Baked at 00:58 so the run before the save crosses 01:00 itself; saved at
    // 01:01; loaded into a ward baked at eight in the morning.
    proveSaveLoad(58 * 60, 180, 0, sim::hourOfDay(8), 200);
}

TEST_CASE("save at 08:05 with the street gone bad, load, run on == run on straight") {
    // Eight in the morning, the Tarwalk walked; the street stirred forty ticks
    // before the save so every latch is live in the blob. Loaded into a ward
    // baked at two in the morning.
    proveSaveLoad(sim::hourOfDay(8), 300, 40, sim::hourOfDay(2), 240);
}

TEST_CASE("the population round-trips byte for byte, and says how big it is") {
    const sim::WardPopulation& source = wardAt(8, 60);
    const std::vector<std::uint8_t> blob = saved(source);
    MESSAGE("population blob, hour 8 + 60 ticks: " << blob.size() << " bytes for "
                                                   << source.actors().size() << " actors");
    CHECK(blob.size() > source.actors().size() * 150U);

    sim::WardPopulation target(sharedTiles(), sim::hourOfDay(8), kSeed, content::contentDir());
    REQUIRE(target.decodeSave(blob));
    CHECK(digest(target) == digest(source));
    CHECK(saved(target) == blob);
    CHECK(target.reportLine() == source.reportLine());
    CHECK(target.currentTick() == source.currentTick());
    // No slide on the first frame: the renderer's last-tile is the tile.
    for (const sim::WardActor& actor : target.actors()) {
        CHECK(actor.prevX == actor.x);
        CHECK(actor.prevY == actor.y);
        CHECK(actor.prevBand == actor.band);
    }
}

TEST_CASE("the phase-11 tails come back exactly, absent included") {
    // A ward with both tails: a calmed body and the player carrying a light.
    auto withTails = testfix::privateWard(8);
    withTails->run(30);
    sim::WardPopulation& stirred = withTails->people();
    std::int32_t calm = -1;
    for (const sim::WardActor& actor : stirred.actors()) {
        if (actor.visible() && sim::isPerson(actor.type)) {
            calm = actor.id;
            break;
        }
    }
    REQUIRE(calm >= 0);
    stirred.applyMoraleOffset(calm, 1, 600);
    stirred.setPlayerLightLuminance(12);
    REQUIRE(stirred.moraleHolds().size() == 1U);

    // A ward with neither.
    const sim::WardPopulation& plain = wardAt(8, 60);
    REQUIRE(plain.moraleHolds().empty());
    REQUIRE(plain.playerLightLuminance() == 0);

    SUBCASE("present comes back present") {
        sim::WardPopulation target(sharedTiles(), sim::hourOfDay(8), kSeed,
                                   content::contentDir());
        REQUIRE(target.decodeSave(saved(stirred)));
        REQUIRE(target.moraleHolds().size() == 1U);
        CHECK(target.moraleHolds()[0].actorId == stirred.moraleHolds()[0].actorId);
        CHECK(target.moraleHolds()[0].offset == stirred.moraleHolds()[0].offset);
        CHECK(target.moraleHolds()[0].expiresAt == stirred.moraleHolds()[0].expiresAt);
        CHECK(target.playerLightLuminance() == 12);
        CHECK(digest(target) == digest(stirred));
    }
    SUBCASE("absent comes back absent, even over a ward that had both") {
        // Decode a plain ward's blob over the stirred one: the holds and the
        // light have to GO, or the hash folds a tail the save never had.
        REQUIRE(stirred.decodeSave(saved(plain)));
        CHECK(stirred.moraleHolds().empty());
        CHECK(stirred.playerLightLuminance() == 0);
        CHECK(digest(stirred) == digest(plain));
        CHECK(saved(stirred) == saved(plain));
    }
}

TEST_CASE("a refused population blob leaves the population exactly as it was") {
    const std::vector<std::uint8_t> blob = saved(wardAt(8, 60));

    sim::WardPopulation target(sharedTiles(), sim::hourOfDay(14), kSeed, content::contentDir());
    const std::vector<std::uint8_t> before = saved(target);
    const std::uint64_t hashBefore = digest(target);
    const auto untouched = [&] {
        CHECK(saved(target) == before);
        CHECK(digest(target) == hashBefore);
    };

    SUBCASE("a newer version") {
        std::vector<std::uint8_t> newer = blob;
        newer[2] = static_cast<std::uint8_t>(newer[2] + 1U);
        CHECK_FALSE(target.decodeSave(newer));
        untouched();
    }
    SUBCASE("the wrong magic") {
        std::vector<std::uint8_t> wrong = blob;
        wrong[1] = 'C';
        CHECK_FALSE(target.decodeSave(wrong));
        untouched();
    }
    SUBCASE("cut short by one byte -- every actor already parsed, then refused") {
        const std::span<const std::uint8_t> shortBlob(blob.data(), blob.size() - 1U);
        CHECK_FALSE(target.decodeSave(shortBlob));
        untouched();
    }
    SUBCASE("a byte on the end that this version never wrote") {
        std::vector<std::uint8_t> longer = blob;
        longer.push_back(0U);
        CHECK_FALSE(target.decodeSave(longer));
        untouched();
    }
    SUBCASE("empty") {
        CHECK_FALSE(target.decodeSave(std::span<const std::uint8_t>{}));
        untouched();
    }
    SUBCASE("a bool that isn't 0 or 1") {
        // Actor 0's dead flag: after the header (3 + 8 + 4 + 4), the clock
        // (24), and the actor's type, job and policy (3).
        std::vector<std::uint8_t> bad = blob;
        const std::size_t deadFlag = 3U + 8U + 4U + 4U + 24U + 3U;
        REQUIRE(bad[deadFlag] <= 1U);
        bad[deadFlag] = 2U;
        CHECK_FALSE(target.decodeSave(bad));
        untouched();
    }
}

TEST_CASE("a population from another world is refused") {
    const std::vector<std::uint8_t> blob = saved(wardAt(8, 60));

    SUBCASE("another seed") {
        sim::WardPopulation other(sharedTiles(), sim::hourOfDay(8), kSeed + 1U,
                                  content::contentDir());
        const std::vector<std::uint8_t> before = saved(other);
        CHECK_FALSE(other.decodeSave(blob));
        CHECK(saved(other) == before);
    }
    SUBCASE("a body this bake didn't make") {
        // Actor 0's TYPE byte, straight after the header and the clock. A save
        // whose roll disagrees with this build's bake is somebody else's ward.
        sim::WardPopulation target(sharedTiles(), sim::hourOfDay(8), kSeed,
                                   content::contentDir());
        const std::vector<std::uint8_t> before = saved(target);
        std::vector<std::uint8_t> renamed = blob;
        const std::size_t firstType = 3U + 8U + 4U + 4U + 24U;
        renamed[firstType] = static_cast<std::uint8_t>((renamed[firstType] + 1U) % 16U);
        CHECK_FALSE(target.decodeSave(renamed));
        CHECK(saved(target) == before);
    }
    SUBCASE("a home that isn't where this bake put it") {
        // Actor 0's homeX: type/job/policy/dead (4), x/y/band (12), the six
        // cameFrom ints (24), facing (4), five needs at 2 + 4 (30).
        sim::WardPopulation target(sharedTiles(), sim::hourOfDay(8), kSeed,
                                   content::contentDir());
        const std::vector<std::uint8_t> before = saved(target);
        std::vector<std::uint8_t> moved = blob;
        const std::size_t homeX = 3U + 8U + 4U + 4U + 24U + 4U + 12U + 24U + 4U + 30U;
        moved[homeX] = static_cast<std::uint8_t>(moved[homeX] ^ 0x01U);
        CHECK_FALSE(target.decodeSave(moved));
        CHECK(saved(target) == before);
    }
}
