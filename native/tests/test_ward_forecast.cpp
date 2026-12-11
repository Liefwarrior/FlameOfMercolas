// PHASE 15+ (LANE P) -- THE WARD'S FORECAST CHANGES NOTHING.
//
// ward_forecast.hpp works next second's route searches out on a worker
// thread, and the real tick takes an answer from it only when it holds the
// very same question. The claim is that this can't change a single result.
// Here it's checked the blunt way: two wards from the same seed, one with the
// forecast and one without, ticked side by side across an hour turn (the
// burst of searches the forecast is for) with the player walking through the
// crowd -- and their hashes compared after every tick.

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>

#include "granadad/content/content_dir.hpp"
#include "granadad/sim/engine.hpp"
#include "granadad/sim/rng.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/world_hash.hpp"
#include "support/ward_fixture.hpp"

using namespace granadad;
using granadad::testfix::kSeed;
using granadad::testfix::sharedTiles;
using granadad::testfix::sharedWorld;

namespace {

[[nodiscard]] std::uint64_t digest(const sim::SimulationSystem& system) {
    sim::HashSink sink(system.id().salt());
    system.hash_into(sink);
    return sink.finished();
}

void tickOnce(sim::SimulationSystem& system, std::int64_t tick) {
    sim::CounterRandomSource rng(kSeed, system.id().salt());
    rng.begin_tick(static_cast<std::uint64_t>(tick));
    const sim::TickContext context(tick, system.phase(), rng, sharedWorld());
    system.tick(context);
}

// 07:58 -- the 08:00 turn lands two minutes in.
constexpr std::int32_t kStart = 7 * 3600 + 58 * 60;

struct Pair {
    std::unique_ptr<sim::WardPopulation> plain;
    std::unique_ptr<sim::WardPopulation> forecast;
};

[[nodiscard]] Pair pair() {
    Pair p;
    p.plain = std::make_unique<sim::WardPopulation>(sharedTiles(), kStart, kSeed,
                                                    content::contentDir());
    p.forecast = std::make_unique<sim::WardPopulation>(sharedTiles(), kStart, kSeed,
                                                       content::contentDir());
    p.forecast->setForecast(true);
    p.forecast->forecastAhead(1);
    return p;
}

// The player walks a line through the ward, one tile a tick, so some of the
// forecast's questions go stale and get computed the ordinary way.
void walkPlayer(sim::WardPopulation& people, std::int64_t tick) {
    const sim::WardActor* anchor = nullptr;
    for (const sim::WardActor& actor : people.actors()) {
        if (actor.visible() && sim::isPerson(actor.type)) {
            anchor = &actor;
            break;
        }
    }
    if (anchor != nullptr) {
        people.setPlayer(anchor->x + static_cast<std::int32_t>(tick % 7) - 3, anchor->y, anchor->band);
    }
}

void runSideBySide(bool waitForTheForecast, std::int64_t ticks) {
    Pair p = pair();
    std::int64_t diverged = -1;
    for (std::int64_t t = 1; t <= ticks; ++t) {
        walkPlayer(*p.plain, t);
        walkPlayer(*p.forecast, t);
        if (waitForTheForecast) {
            p.forecast->forecastWait();
        }
        tickOnce(*p.plain, t);
        tickOnce(*p.forecast, t);
        if (diverged < 0 && digest(*p.plain) != digest(*p.forecast)) {
            diverged = t;
        }
    }
    CHECK(diverged == -1);
    // It has to have actually been used, or this proves nothing -- racing
    // too, since a tick waits for its own forecast.
    CHECK(p.forecast->forecastHits() > 0);
    MESSAGE("forecast hits " << p.forecast->forecastHits() << ", misses "
                             << p.forecast->forecastMisses());
}

}  // namespace

TEST_CASE("the forecast, waited for every tick, gives the same ward hash for hash") {
    runSideBySide(true, 300);
}

TEST_CASE("the forecast, left to race the ticks, gives the same ward hash for hash") {
    // A tick that finds its own forecast still running waits for it (round
    // 5), so racing, every tick still reads the memo.
    runSideBySide(false, 300);
}
