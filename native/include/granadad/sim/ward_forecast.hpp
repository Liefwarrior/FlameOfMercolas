#pragma once

// PHASE 15+ (LANE P). THE WARD'S FORECAST -- next second's route searches,
// worked out on a worker thread while this second plays.
//
// The ward ticks once a simulated second, and after an hour turns a few
// hundred bodies ask for a new route on the same tick: tens of milliseconds
// of A* on one frame. The searches themselves are pure -- PathFinder::find is
// a function of the tiles (which nothing writes once the world is loaded),
// the two ends, the salt and the gait, and nothing else -- so the answers can
// be worked out ahead of time by anybody holding the same question.
//
// So right after the ward's tick, the ward is COPIED (on the tick's own
// thread, so the copy is one consistent moment) and a worker thread runs the
// copy's next tick with every find() it asks written down. When the real
// tick comes, each find() looks its question up first: the same question
// gets the same answer it would have computed, and a question the forecast
// never asked (the player walked somewhere, a body got shoved) is computed
// the ordinary way. The real tick still runs every line it ran before, in the
// same order, on the same thread; the forecast only ever saves it the work of
// a search whose answer is already known. Nothing it does can change a
// result, which is why the twins can't move -- and test_ward_forecast.cpp
// checks it anyway, hash for hash, forecast on and off.

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "granadad/sim/path_finder.hpp"
#include "granadad/sim/rng.hpp"

namespace granadad::sim {

class WardPopulation;

/// One find() question, whole: both ends, the salt and the gait.
struct RouteKey {
    std::int32_t fromX = 0, fromY = 0, fromZ = 0;
    std::int32_t toX = 0, toY = 0, toZ = 0;
    std::uint32_t salt = 0;
    std::uint8_t gait = 0;

    [[nodiscard]] static RouteKey of(const PathStep& from, const PathStep& to, std::uint32_t salt,
                                     Gait gait) noexcept;
    friend bool operator==(const RouteKey&, const RouteKey&) noexcept = default;
    friend bool operator<(const RouteKey& a, const RouteKey& b) noexcept;
};

/// What one find() answered: its return value and what it left in `out`.
struct RouteAnswer {
    RouteKey key;
    bool ok = false;
    std::vector<PathStep> steps;
};

/// The forecast's notebook: written by the worker, sealed (sorted), then read
/// by the real tick. Never both at once -- see WardForecast.
class RouteMemo {
public:
    void clear() noexcept { answers_.clear(); }
    void record(const RouteKey& key, bool ok, const std::vector<PathStep>& steps);
    /// Sorts by question and keeps the first answer to a repeated one (a
    /// repeat answers the same anyway; find() is pure).
    void seal();
    /// The answer to `key`, or null. Only on a sealed memo.
    [[nodiscard]] const RouteAnswer* find(const RouteKey& key) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return answers_.size(); }

private:
    std::vector<RouteAnswer> answers_;
};

/// The worker is ONE thread, started with the forecast (as the world loads)
/// and kept for its life: a thread started mid-play stalled the next GL flush
/// ~60 ms on the NVIDIA laptop (LANE-NOTES.md), and one kept thread doesn't.
class WardForecast {
public:
    WardForecast();
    ~WardForecast();
    WardForecast(const WardForecast&) = delete;
    WardForecast& operator=(const WardForecast&) = delete;

    /// On the ward's own thread, between ticks: copy `live` and start working
    /// out its tick `next` on the worker, with `rng` (the system's own source;
    /// rebound to `next` here). Does nothing while the last forecast is still
    /// running -- the real tick just computes for itself until it's free.
    void begin(const WardPopulation& live, const CounterRandomSource& rng, std::int64_t next);

    /// At the start of tick `tick`: the sealed memo, if the forecast was for
    /// exactly this tick (waiting for the worker to finish it if it's still
    /// at it -- never longer than working it all out again); otherwise null.
    [[nodiscard]] const RouteMemo* take(std::int64_t tick);

    /// The tick the last begin() was for (running or finished), or -1.
    [[nodiscard]] std::int64_t tick() const noexcept { return tick_; }

    /// Waits until the worker is idle (tests and take()).
    void join() noexcept;

    /// Searches answered out of the memo, and searches that weren't in it.
    /// Counters for the perf notes only -- never hashed, never saved.
    std::int64_t hits = 0;
    std::int64_t misses = 0;

private:
    void work();

    // The job. Written by the ward's thread only while the worker is idle,
    // read by the worker only while it's busy; busy_ is the hand-off.
    std::unique_ptr<WardPopulation> copy_;
    CounterRandomSource rng_{0, 0};
    std::int64_t tick_ = -1;
    RouteMemo memo_;

    std::mutex mutex_;
    std::condition_variable wake_;  ///< a job, or quit
    std::condition_variable idle_;  ///< the job's done
    bool job_ = false;              ///< under mutex_
    bool quit_ = false;             ///< under mutex_
    std::atomic<bool> busy_{false};  ///< a job handed over and not finished
    std::atomic<bool> done_{false};  ///< the last job finished (memo_ sealed)
    std::thread worker_;             ///< last, so it starts after the rest exists
};

}  // namespace granadad::sim
