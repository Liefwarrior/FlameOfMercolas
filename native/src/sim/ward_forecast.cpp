#include "granadad/sim/ward_forecast.hpp"

#include <algorithm>
#include <tuple>

#include "granadad/sim/engine.hpp"
#include "granadad/sim/ward_actors.hpp"

// PHASE 15+ (LANE P). THE WARD'S FORECAST -- see the header.

namespace granadad::sim {

RouteKey RouteKey::of(const PathStep& from, const PathStep& to, std::uint32_t salt,
                      Gait gait) noexcept {
    RouteKey key;
    key.fromX = from.x;
    key.fromY = from.y;
    key.fromZ = from.band;
    key.toX = to.x;
    key.toY = to.y;
    key.toZ = to.band;
    key.salt = salt;
    key.gait = static_cast<std::uint8_t>(gait);
    return key;
}

bool operator<(const RouteKey& a, const RouteKey& b) noexcept {
    return std::tie(a.fromX, a.fromY, a.fromZ, a.toX, a.toY, a.toZ, a.salt, a.gait) <
           std::tie(b.fromX, b.fromY, b.fromZ, b.toX, b.toY, b.toZ, b.salt, b.gait);
}

void RouteMemo::record(const RouteKey& key, bool ok, const std::vector<PathStep>& steps) {
    answers_.push_back(RouteAnswer{key, ok, steps});
}

void RouteMemo::seal() {
    std::stable_sort(answers_.begin(), answers_.end(),
                     [](const RouteAnswer& a, const RouteAnswer& b) { return a.key < b.key; });
    answers_.erase(std::unique(answers_.begin(), answers_.end(),
                               [](const RouteAnswer& a, const RouteAnswer& b) { return a.key == b.key; }),
                   answers_.end());
}

const RouteAnswer* RouteMemo::find(const RouteKey& key) const noexcept {
    const auto it = std::lower_bound(answers_.begin(), answers_.end(), key,
                                     [](const RouteAnswer& a, const RouteKey& k) { return a.key < k; });
    return it != answers_.end() && it->key == key ? &*it : nullptr;
}

WardForecast::WardForecast() : worker_([this] { work(); }) {}

WardForecast::~WardForecast() {
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        quit_ = true;
    }
    wake_.notify_one();
    worker_.join();
}

void WardForecast::work() {
    for (;;) {
        {
            std::unique_lock<std::mutex> lock(mutex_);
            wake_.wait(lock, [this] { return job_ || quit_; });
            if (quit_) {
                return;
            }
            job_ = false;
        }
        // The ward never reads or writes the context's world (its tiles come
        // through its own TileQuery, read-only); the context just needs one.
        const TickContext context(tick_, copy_->phase(), rng_,
                                  const_cast<content::World&>(copy_->tiles().world()));
        copy_->tick(context);
        memo_.seal();
        done_.store(true, std::memory_order_release);
        {
            const std::lock_guard<std::mutex> lock(mutex_);
            busy_.store(false, std::memory_order_release);
        }
        idle_.notify_all();
    }
}

void WardForecast::join() noexcept {
    std::unique_lock<std::mutex> lock(mutex_);
    idle_.wait(lock, [this] { return !busy_.load(std::memory_order_acquire); });
}

void WardForecast::begin(const WardPopulation& live, const CounterRandomSource& rng,
                         std::int64_t next) {
    if (busy_.load(std::memory_order_acquire)) {
        return;  // still on the last one; this tick computes for itself
    }
    // The copy is taken HERE, on the ward's thread, so it's one moment of the
    // ward and the worker never reads anything the live ward goes on to change.
    live.forecastCopyInto(copy_, &memo_);
    memo_.clear();
    rng_ = rng;
    rng_.begin_tick(static_cast<std::uint64_t>(next));
    tick_ = next;
    done_.store(false, std::memory_order_relaxed);
    busy_.store(true, std::memory_order_relaxed);
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        job_ = true;
    }
    wake_.notify_one();
}

const RouteMemo* WardForecast::take(std::int64_t tick) {
    if (busy_.load(std::memory_order_acquire) || !done_.load(std::memory_order_acquire)) {
        return nullptr;  // never begun, or still working: compute for yourself
    }
    return tick_ == tick ? &memo_ : nullptr;
}

}  // namespace granadad::sim
