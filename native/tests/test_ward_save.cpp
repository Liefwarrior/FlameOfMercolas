// PHASE 14 -- THE ROLL, SAVED AND LOADED.
//
// The compound roll is the cheap half of the ward: a day is a loop over a few
// hundred households and nobody walks. So these cases can afford to run it for
// months, and they do -- across a quarter-day, with the player holding a roof,
// a house and a charge, because the households the player ADDS are exactly the
// ones a fresh bake doesn't have.
//
// What has to hold, OBLIVION-PLAN 8.7:
//   * round trip: encode, decode into a fresh roll, same hash, same bytes
//   * save, load, run N days == run N days straight, by hash and by report
//   * a newer version is refused, and so is a roll from another seed or other
//     raws
//   * a refused blob leaves the roll exactly as it was

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/sim/compound.hpp"
#include "granadad/sim/engine.hpp"
#include "granadad/sim/notables.hpp"
#include "granadad/sim/rng.hpp"
#include "granadad/sim/world_hash.hpp"
#include "support/ward_fixture.hpp"

using namespace granadad;
using granadad::testfix::kSeed;
using granadad::testfix::sharedWorld;

namespace {

const sim::NotableRegistry& notables() {
    static const sim::NotableRegistry loaded = sim::NotableRegistry::load(content::contentDir());
    return loaded;
}

[[nodiscard]] std::unique_ptr<sim::Ward> rollFor(std::uint64_t seed) {
    return std::make_unique<sim::Ward>(seed, content::contentDir(), notables());
}

[[nodiscard]] std::vector<std::uint8_t> saved(const sim::Ward& ward) {
    std::vector<std::uint8_t> out;
    ward.encodeSave(out);
    return out;
}

[[nodiscard]] std::uint64_t digest(const sim::Ward& ward) {
    sim::HashSink sink(ward.id().salt());
    ward.hash_into(sink);
    return sink.finished();
}

// A second of the roll, the way the engine hands it one.
void tickOnce(sim::Ward& ward, std::int64_t tick) {
    sim::CounterRandomSource rng(kSeed, ward.id().salt());
    rng.begin_tick(static_cast<std::uint64_t>(tick));
    const sim::TickContext context(tick, ward.phase(), rng, sharedWorld());
    ward.tick(context);
}

// Days, then a few seconds of engine ticks on top so seconds_ moves as well.
void live(sim::Ward& ward, std::int32_t days, std::int64_t& tick) {
    for (std::int32_t d = 0; d < days; ++d) {
        ward.endOfDay();
    }
    for (std::int32_t s = 0; s < 500; ++s) {
        tickOnce(ward, ++tick);
    }
}

// A roll with history on it: the player on a roof, then in a house, then
// holding the Gullet's charge, and a hundred days -- one quarter-day in --
// of the ward's own arithmetic.
[[nodiscard]] std::unique_ptr<sim::Ward> livedIn(std::int64_t& tick) {
    auto ward = rollFor(kSeed);
    REQUIRE(ward->loaded());
    const std::int32_t saltgate = ward->plotNamed("C3_SALTGATE");
    const std::int32_t gullet = ward->plotNamed("C4_GULLET");
    REQUIRE(saltgate >= 0);
    REQUIRE(gullet >= 0);
    ward->setPlayerCoin(5000);
    REQUIRE(ward->leaseRoof(saltgate) == sim::TenureResult::Done);
    REQUIRE(ward->buyHouse(saltgate) == sim::TenureResult::Done);
    REQUIRE(ward->petitionForCharge(gullet) == sim::TenureResult::Done);
    live(*ward, 100, tick);
    // And a hearing on the record, so lastHearing_ has a line in it.
    (void)ward->petitionAgainst(0, 40);
    return ward;
}

}  // namespace

TEST_CASE("the roll round-trips: same hash, same bytes, the player's houses included") {
    std::int64_t tick = 0;
    const auto source = livedIn(tick);
    const std::vector<std::uint8_t> blob = saved(*source);
    MESSAGE("compound roll blob: " << blob.size() << " bytes, " << source->households().size()
                                   << " households");

    const auto loaded = rollFor(kSeed);
    // A fresh bake hasn't got the player's roof or house on it.
    REQUIRE(loaded->households().size() < source->households().size());
    REQUIRE(loaded->decodeSave(blob));
    CHECK(digest(*loaded) == digest(*source));
    CHECK(saved(*loaded) == blob);
    CHECK(loaded->households().size() == source->households().size());
    CHECK(loaded->playerHousehold() == source->playerHousehold());
    CHECK(loaded->rentWaiting() == source->rentWaiting());
    // The report prints what the hash doesn't -- the tallies, the yards, the
    // last hearing -- so a moved report is a field the save forgot.
    CHECK(sim::wardReport(*loaded) == sim::wardReport(*source));
    CHECK(loaded->lastHearing().line == source->lastHearing().line);
}

TEST_CASE("save, load, run a season == run the season straight") {
    std::int64_t tick = 0;
    const auto straight = livedIn(tick);
    const std::vector<std::uint8_t> blob = saved(*straight);
    const auto loaded = rollFor(kSeed);
    REQUIRE(loaded->decodeSave(blob));

    std::int64_t straightTick = tick;
    std::int64_t loadedTick = tick;
    // A hundred and ten more days: another quarter-day, the beds turning
    // over, the player's rent coming in.
    live(*straight, 110, straightTick);
    live(*loaded, 110, loadedTick);
    CHECK(digest(*loaded) == digest(*straight));
    CHECK(sim::wardReport(*loaded) == sim::wardReport(*straight));
    CHECK(saved(*loaded) == saved(*straight));
    CHECK(loaded->collectRent() == straight->collectRent());
}

TEST_CASE("a roll from a newer version, another seed or other raws is refused, and nothing moves") {
    std::int64_t tick = 0;
    const auto source = livedIn(tick);
    const std::vector<std::uint8_t> blob = saved(*source);

    const auto target = rollFor(kSeed);
    const std::vector<std::uint8_t> before = saved(*target);
    const std::uint64_t hashBefore = digest(*target);
    const auto untouched = [&] {
        CHECK(saved(*target) == before);
        CHECK(digest(*target) == hashBefore);
    };

    SUBCASE("a newer version") {
        std::vector<std::uint8_t> newer = blob;
        newer[2] = static_cast<std::uint8_t>(newer[2] + 1U);
        CHECK_FALSE(target->decodeSave(newer));
        untouched();
    }
    SUBCASE("the wrong magic") {
        std::vector<std::uint8_t> wrong = blob;
        wrong[1] = 'P';
        CHECK_FALSE(target->decodeSave(wrong));
        untouched();
    }
    SUBCASE("cut short by one byte -- the very last thing read") {
        const std::span<const std::uint8_t> shortBlob(blob.data(), blob.size() - 1U);
        CHECK_FALSE(target->decodeSave(shortBlob));
        untouched();
    }
    SUBCASE("a byte on the end that this version never wrote") {
        std::vector<std::uint8_t> longer = blob;
        longer.push_back(0U);
        CHECK_FALSE(target->decodeSave(longer));
        untouched();
    }
    SUBCASE("another seed") {
        const auto other = rollFor(kSeed + 1U);
        const std::vector<std::uint8_t> otherBefore = saved(*other);
        CHECK_FALSE(other->decodeSave(blob));
        CHECK(saved(*other) == otherBefore);
    }
    SUBCASE("other raws: a plot id that isn't this content's") {
        // The first plot's id sits right after the header block: magic and
        // version (3), seed/day/seconds (24), five i32s (20), the plot count
        // (4), the first plot's raw index (4), then the id's length (4).
        std::vector<std::uint8_t> renamed = blob;
        const std::size_t firstIdChar = 3U + 24U + 20U + 4U + 4U + 4U;
        REQUIRE(renamed.size() > firstIdChar);
        renamed[firstIdChar] = static_cast<std::uint8_t>(renamed[firstIdChar] ^ 0x20U);
        CHECK_FALSE(target->decodeSave(renamed));
        untouched();
    }
}
