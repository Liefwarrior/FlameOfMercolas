#include "granadad/sim/street_economy.hpp"

#include <algorithm>
#include <array>

#include <nlohmann/json.hpp>

#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

namespace {

constexpr std::array<std::string_view, kStreetDoingCount> kDoingSymbols = {
    "idle", "working", "eating", "drinking", "abed", "rough", "begging", "hungry"};

[[nodiscard]] std::string stringOr(const nlohmann::json& node, const char* key) {
    const auto it = node.find(key);
    return it != node.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

/// A whole number in [lo, hi], or `fallback` when it's missing. `ok` drops to
/// false when it's there and isn't one.
[[nodiscard]] std::int32_t intIn(const nlohmann::json& node, const char* key, std::int32_t fallback,
                                 std::int32_t lo, std::int32_t hi, bool& ok) {
    const auto it = node.find(key);
    if (it == node.end()) {
        return fallback;
    }
    if (!it->is_number_integer()) {
        ok = false;
        return fallback;
    }
    const std::int64_t v = it->get<std::int64_t>();
    if (v < lo || v > hi) {
        ok = false;
        return fallback;
    }
    return static_cast<std::int32_t>(v);
}

[[nodiscard]] bool boolOr(const nlohmann::json& node, const char* key) {
    const auto it = node.find(key);
    return it != node.end() && it->is_boolean() && it->get<bool>();
}

// --- the save image: little-endian, length-prefixed strings ---------------

constexpr std::uint8_t kMagic0 = 'S';
constexpr std::uint8_t kMagic1 = 'E';
constexpr std::uint8_t kVersion = 1;
constexpr std::uint32_t kMaxRows = 1U << 16;

void putU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
    }
}
void putI32(std::vector<std::uint8_t>& out, std::int32_t v) { putU32(out, static_cast<std::uint32_t>(v)); }
void putI64(std::vector<std::uint8_t>& out, std::int64_t v) {
    putU32(out, static_cast<std::uint32_t>(static_cast<std::uint64_t>(v)));
    putU32(out, static_cast<std::uint32_t>(static_cast<std::uint64_t>(v) >> 32));
}
void putText(std::vector<std::uint8_t>& out, std::string_view s) {
    putU32(out, static_cast<std::uint32_t>(s.size()));
    out.insert(out.end(), s.begin(), s.end());
}

struct Reader {
    const std::uint8_t* at;
    const std::uint8_t* end;
    bool ok = true;

    std::uint32_t u32() {
        if (end - at < 4) {
            ok = false;
            return 0;
        }
        const std::uint32_t v = static_cast<std::uint32_t>(at[0]) | (static_cast<std::uint32_t>(at[1]) << 8) |
                                (static_cast<std::uint32_t>(at[2]) << 16) |
                                (static_cast<std::uint32_t>(at[3]) << 24);
        at += 4;
        return v;
    }
    std::int32_t i32() { return static_cast<std::int32_t>(u32()); }
    std::int64_t i64() {
        const std::uint64_t lo = u32();
        const std::uint64_t hi = u32();
        return static_cast<std::int64_t>(lo | (hi << 32));
    }
    std::uint8_t u8() {
        if (end - at < 1) {
            ok = false;
            return 0;
        }
        return *at++;
    }
    std::string text() {
        const std::uint32_t n = u32();
        if (!ok || static_cast<std::uint64_t>(end - at) < n || n > 4096) {
            ok = false;
            return {};
        }
        std::string s(reinterpret_cast<const char*>(at), n);
        at += n;
        return s;
    }
};

[[nodiscard]] std::int32_t clampNeed(std::int32_t v) noexcept { return std::clamp(v, 0, kStreetMax); }

}  // namespace

std::string_view streetDoingSymbol(StreetDoing doing) noexcept {
    const auto i = static_cast<std::size_t>(doing);
    return i < kDoingSymbols.size() ? kDoingSymbols[i] : std::string_view{};
}

bool streetBedFromSymbol(std::string_view symbol, StreetBed& out) noexcept {
    if (symbol == "home") {
        out = StreetBed::Home;
    } else if (symbol == "lodging") {
        out = StreetBed::Lodging;
    } else if (symbol == "rough") {
        out = StreetBed::Rough;
    } else if (symbol == "aboard") {
        out = StreetBed::Aboard;
    } else {
        return false;
    }
    return true;
}

bool streetHouseKindFromSymbol(std::string_view symbol, StreetHouseKind& out) noexcept {
    if (symbol == "meal") {
        out = StreetHouseKind::Meal;
    } else if (symbol == "ale") {
        out = StreetHouseKind::Ale;
    } else if (symbol == "beds") {
        out = StreetHouseKind::Beds;
    } else {
        return false;
    }
    return true;
}

bool StreetEconomy::load(std::string_view json) {
    const nlohmann::json doc = nlohmann::json::parse(json, nullptr, false);
    if (!doc.is_object()) {
        return false;
    }
    std::vector<StreetJob> jobs;
    std::vector<StreetHouse> houses;
    // A row that names a thing wrong is dropped, by itself. The rest stand.
    if (const auto it = doc.find("jobs"); it != doc.end() && it->is_array()) {
        for (const nlohmann::json& row : *it) {
            if (!row.is_object()) {
                continue;
            }
            bool ok = true;
            StreetJob job;
            job.id = stringOr(row, "id");
            job.wage = intIn(row, "wage", 0, 0, 100, ok);
            job.from = intIn(row, "from", 8, 0, 23, ok);
            job.to = intIn(row, "to", 18, 0, 23, ok);
            job.drinks = boolOr(row, "drinks");
            job.begs = boolOr(row, "begs");
            const std::string bed = stringOr(row, "bed");
            if (!bed.empty() && !streetBedFromSymbol(bed, job.bed)) {
                ok = false;
            }
            if (ok && !job.id.empty() && jobIndexIn(jobs, job.id) < 0) {
                jobs.push_back(std::move(job));
            }
        }
    }
    if (const auto it = doc.find("houses"); it != doc.end() && it->is_array()) {
        for (const nlohmann::json& row : *it) {
            if (!row.is_object()) {
                continue;
            }
            bool ok = true;
            StreetHouse house;
            house.id = stringOr(row, "id");
            house.name = stringOr(row, "name");
            house.keeper = stringOr(row, "keeper");
            if (!streetHouseKindFromSymbol(stringOr(row, "kind"), house.kind)) {
                ok = false;
            }
            house.price = intIn(row, "price", 0, 0, 1000, ok);
            house.daily = intIn(row, "daily", 0, 0, 1000, ok);
            house.cost = intIn(row, "cost", 0, 0, 1000, ok);
            house.left = house.daily;
            bool seen = false;
            for (const StreetHouse& h : houses) {
                seen = seen || h.id == house.id;
            }
            if (ok && !house.id.empty() && !seen) {
                houses.push_back(std::move(house));
            }
        }
    }
    if (jobs.empty()) {
        return false;
    }
    jobs_ = std::move(jobs);
    houses_ = std::move(houses);
    bodies_.clear();
    ledger_ = {};
    return true;
}

std::int32_t StreetEconomy::jobIndexIn(const std::vector<StreetJob>& jobs, std::string_view id) noexcept {
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        if (jobs[i].id == id) {
            return static_cast<std::int32_t>(i);
        }
    }
    return -1;
}

std::int32_t StreetEconomy::jobIndex(std::string_view id) const noexcept { return jobIndexIn(jobs_, id); }

std::int32_t StreetEconomy::houseIndex(std::string_view id) const noexcept {
    for (std::size_t i = 0; i < houses_.size(); ++i) {
        if (houses_[i].id == id) {
            return static_cast<std::int32_t>(i);
        }
    }
    return -1;
}

std::int32_t StreetEconomy::find(std::string_view key) const noexcept {
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        if (bodies_[i].key == key) {
            return static_cast<std::int32_t>(i);
        }
    }
    return -1;
}

std::int32_t StreetEconomy::join(std::string_view key, std::string_view job, std::int32_t coin,
                                 std::string_view who) {
    if (key.empty()) {
        return -1;
    }
    if (const std::int32_t had = find(key); had >= 0) {
        return had;
    }
    StreetBody body;
    body.key = std::string(key);
    body.job = jobIndex(job);
    body.coin = std::max(0, coin);
    body.who = std::string(who);
    // What they walked in with came from somewhere: the ledger counts it in.
    ledger_.minted += body.coin;
    bodies_.push_back(std::move(body));
    return static_cast<std::int32_t>(bodies_.size() - 1);
}

std::int32_t StreetEconomy::keeperOf(std::int32_t house) const noexcept {
    if (house < 0 || static_cast<std::size_t>(house) >= houses_.size()) {
        return -1;
    }
    const std::string& keeper = houses_[static_cast<std::size_t>(house)].keeper;
    if (keeper.empty()) {
        return -1;
    }
    // The first body in with the name: a second Venn is somebody's mistake.
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        if (bodies_[i].who == keeper) {
            return static_cast<std::int32_t>(i);
        }
    }
    return -1;
}

bool StreetEconomy::keepsAny(std::int32_t body) const noexcept {
    for (std::size_t h = 0; h < houses_.size(); ++h) {
        if (keeperOf(static_cast<std::int32_t>(h)) == body) {
            return true;
        }
    }
    return false;
}

std::int64_t StreetEconomy::held() const noexcept {
    std::int64_t total = 0;
    for (const StreetBody& b : bodies_) {
        total += b.coin;
    }
    for (const StreetHouse& h : houses_) {
        total += h.till;
    }
    return total;
}

std::int32_t StreetEconomy::take(std::int32_t body, std::int32_t coin) noexcept {
    if (body < 0 || static_cast<std::size_t>(body) >= bodies_.size() || coin <= 0) {
        return 0;
    }
    StreetBody& b = bodies_[static_cast<std::size_t>(body)];
    const std::int32_t had = std::min(coin, b.coin);
    b.coin -= had;
    ledger_.sunk += had;
    return had;
}

void StreetEconomy::pay(std::int32_t body, std::int32_t coin) noexcept {
    if (body < 0 || static_cast<std::size_t>(body) >= bodies_.size() || coin <= 0) {
        return;
    }
    bodies_[static_cast<std::size_t>(body)].coin += coin;
    ledger_.minted += coin;
}

bool StreetEconomy::buy(StreetBody& body, StreetHouseKind kind, bool freeOnly) {
    // The cheapest that's got one left and that they can pay for; the first
    // in the raws on a tie. A free one only when asked for one -- the Mission's
    // bowl is for whoever can't buy, not whoever's mean.
    std::int32_t best = -1;
    for (std::size_t i = 0; i < houses_.size(); ++i) {
        const StreetHouse& h = houses_[i];
        if (h.kind != kind || h.left <= 0) {
            continue;
        }
        if (freeOnly ? h.price != 0 : (h.price == 0 || h.price > body.coin)) {
            continue;
        }
        if (best < 0 || h.price < houses_[static_cast<std::size_t>(best)].price) {
            best = static_cast<std::int32_t>(i);
        }
    }
    if (best < 0) {
        return false;
    }
    StreetHouse& h = houses_[static_cast<std::size_t>(best)];
    --h.left;
    body.coin -= h.price;
    h.till += h.price;
    body.where = best;
    switch (kind) {
        case StreetHouseKind::Meal:
            ++ledger_.meals;
            break;
        case StreetHouseKind::Ale:
            ++ledger_.ales;
            break;
        case StreetHouseKind::Beds:
            ++ledger_.bedsLet;
            break;
    }
    return true;
}

void StreetEconomy::beg(std::int32_t self, bool lucky) {
    // Off whoever's got the most and can spare it. Not a keeper: they're
    // behind a counter, and the counter's the thing a beggar's moved off.
    std::int32_t mark = -1;
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        const StreetBody& b = bodies_[i];
        if (static_cast<std::int32_t>(i) == self || b.coin <= kStreetBegFloor || keepsAny(static_cast<std::int32_t>(i)) ||
            b.doing == StreetDoing::Abed || b.doing == StreetDoing::Rough) {
            continue;
        }
        if (mark < 0 || b.coin > bodies_[static_cast<std::size_t>(mark)].coin) {
            mark = static_cast<std::int32_t>(i);
        }
    }
    StreetBody& beggar = bodies_[static_cast<std::size_t>(self)];
    beggar.doing = StreetDoing::Begging;
    beggar.where = -1;
    if (lucky && mark >= 0) {
        --bodies_[static_cast<std::size_t>(mark)].coin;
        ++beggar.coin;
        ++ledger_.begged;
    }
}

void StreetEconomy::bed(StreetBody& body, const StreetJob* job) {
    body.where = -1;
    const StreetBed kind = job != nullptr ? job->bed : StreetBed::Home;
    if (kind == StreetBed::Home || kind == StreetBed::Aboard) {
        body.doing = StreetDoing::Abed;
        return;
    }
    // Ashore with nothing of their own: a bed they pay for, then a free cot,
    // then the quay. Somebody who sleeps rough by trade still takes a cot.
    if ((kind == StreetBed::Lodging && buy(body, StreetHouseKind::Beds, false)) ||
        buy(body, StreetHouseKind::Beds, true)) {
        body.doing = StreetDoing::Abed;
        return;
    }
    body.doing = StreetDoing::Rough;
    ++ledger_.rough;
}

void StreetEconomy::dawn() {
    for (std::size_t i = 0; i < houses_.size(); ++i) {
        StreetHouse& h = houses_[i];
        const std::int32_t k = keeperOf(static_cast<std::int32_t>(i));
        StreetBody* keeper = k >= 0 ? &bodies_[static_cast<std::size_t>(k)] : nullptr;
        // The till goes in the keeper's purse, and the keeper buys in what
        // was sold yesterday out of it: what they can't pay for doesn't get
        // cooked. A house whose keeper nobody's met yet is run by somebody
        // off the page -- it fills up and pays what its till runs to. Beds
        // cost nothing to make up.
        const std::int32_t want = std::max(0, h.daily - h.left);
        std::int32_t made = want;
        if (keeper != nullptr) {
            keeper->coin += h.till;
            h.till = 0;
            if (h.cost > 0) {
                made = std::min(want, keeper->coin / h.cost);
                keeper->coin -= made * h.cost;
                ledger_.sunk += static_cast<std::int64_t>(made) * h.cost;
            }
        } else {
            const std::int32_t paid = std::min(h.till, want * h.cost);
            h.till -= paid;
            ledger_.sunk += paid;
        }
        h.left += made;
    }
}

void StreetEconomy::hour(std::int32_t hourOfDay) {
    const std::int32_t h = ((hourOfDay % 24) + 24) % 24;
    if (h == kStreetDawn) {
        dawn();
    }
    const bool night = streetNight(h);
    for (std::size_t i = 0; i < bodies_.size(); ++i) {
        StreetBody& body = bodies_[i];
        const StreetJob* job = body.job >= 0 ? &jobs_[static_cast<std::size_t>(body.job)] : nullptr;
        const bool asleep = body.doing == StreetDoing::Abed || body.doing == StreetDoing::Rough;
        body.belly = clampNeed(body.belly - (night && asleep ? kStreetBellyAsleep : kStreetBellyPerHour));
        if (job != nullptr && job->drinks) {
            body.dry = clampNeed(body.dry + kStreetDryPerHour);
        }
        if (night) {
            if (!asleep) {
                bed(body, job);
            }
            const std::int32_t rest = body.doing == StreetDoing::Rough ? kStreetRestRough : kStreetRestPerHour;
            body.tired = clampNeed(body.tired - rest);
            continue;
        }
        body.tired = clampNeed(body.tired + kStreetTiredPerHour);
        body.where = -1;
        body.doing = StreetDoing::Idle;
        const bool shift = job != nullptr && streetAt(h, job->from, job->to);
        const bool hungry = body.belly < kStreetHungryAt;
        if (hungry || (streetMealHour(h) && body.belly < kStreetPeckishAt)) {
            if (buy(body, StreetHouseKind::Meal, false) || (hungry && buy(body, StreetHouseKind::Meal, true))) {
                body.belly = clampNeed(body.belly + kStreetMeal);
                body.doing = StreetDoing::Eating;
                continue;
            }
            if (hungry) {
                ++ledger_.hungry;
                body.doing = StreetDoing::Hungry;
            }
        }
        if (job != nullptr && job->begs) {
            // Begging's the day's work: a coin in three hours, and every hour
            // of it when there's nothing in the belly.
            beg(static_cast<std::int32_t>(i), hungry || (h + static_cast<std::int32_t>(i)) % 3 == 0);
            continue;
        }
        if (shift && body.belly >= kStreetStarvingAt) {
            std::int32_t wage = job->wage;
            if (body.tired >= kStreetWornAt) {
                wage /= 2;
            }
            body.coin += wage;
            ledger_.minted += wage;
            body.doing = StreetDoing::Working;
            continue;
        }
        if (job != nullptr && job->drinks && body.dry >= kStreetDryAt && h >= kStreetEveningFrom &&
            body.doing != StreetDoing::Hungry && buy(body, StreetHouseKind::Ale, false)) {
            body.dry = 0;
            body.doing = StreetDoing::Drinking;
        }
    }
}

void StreetEconomy::hours(std::int32_t from, std::int32_t hours) {
    // Sixty days is the most a single skip will ever ask for; past that the
    // street's settled into whatever it settles into.
    const std::int32_t n = std::clamp(hours, 0, 24 * 60);
    for (std::int32_t k = 0; k < n; ++k) {
        hour(from + k);
    }
}

std::vector<std::uint8_t> StreetEconomy::encode() const {
    std::vector<std::uint8_t> out = {kMagic0, kMagic1, kVersion};
    putU32(out, static_cast<std::uint32_t>(houses_.size()));
    for (const StreetHouse& h : houses_) {
        putText(out, h.id);
        putI32(out, h.left);
        putI32(out, h.till);
    }
    putU32(out, static_cast<std::uint32_t>(bodies_.size()));
    for (const StreetBody& b : bodies_) {
        putText(out, b.key);
        putText(out, b.job >= 0 ? std::string_view(jobs_[static_cast<std::size_t>(b.job)].id) : std::string_view{});
        putI32(out, b.coin);
        putI32(out, b.belly);
        putI32(out, b.dry);
        putI32(out, b.tired);
        out.push_back(static_cast<std::uint8_t>(b.doing));
        putText(out, b.where >= 0 ? std::string_view(houses_[static_cast<std::size_t>(b.where)].id)
                                  : std::string_view{});
        putText(out, b.who);
    }
    for (const std::int64_t v : {ledger_.minted, ledger_.sunk, ledger_.meals, ledger_.ales, ledger_.bedsLet,
                                 ledger_.rough, ledger_.hungry, ledger_.begged}) {
        putI64(out, v);
    }
    return out;
}

bool StreetEconomy::decode(const std::uint8_t* data, std::size_t size) {
    if (data == nullptr || size < 3 || data[0] != kMagic0 || data[1] != kMagic1 || data[2] != kVersion) {
        return false;
    }
    Reader r{data + 3, data + size};
    std::vector<StreetHouse> houses = houses_;
    for (StreetHouse& h : houses) {
        h.left = h.daily;
        h.till = 0;
    }
    const std::uint32_t houseRows = r.u32();
    if (!r.ok || houseRows > kMaxRows) {
        return false;
    }
    for (std::uint32_t k = 0; k < houseRows && r.ok; ++k) {
        const std::string id = r.text();
        const std::int32_t left = r.i32();
        const std::int32_t till = r.i32();
        // A house the raws have since dropped: its till's gone with it.
        for (StreetHouse& h : houses) {
            if (h.id == id) {
                h.left = std::max(0, left);
                h.till = std::max(0, till);
            }
        }
    }
    const std::uint32_t bodyRows = r.u32();
    if (!r.ok || bodyRows > kMaxRows) {
        return false;
    }
    const auto houseOf = [&](const std::string& id) {
        for (std::size_t i = 0; i < houses.size(); ++i) {
            if (!id.empty() && houses[i].id == id) {
                return static_cast<std::int32_t>(i);
            }
        }
        return -1;
    };
    std::vector<StreetBody> bodies;
    for (std::uint32_t k = 0; k < bodyRows && r.ok; ++k) {
        StreetBody b;
        b.key = r.text();
        b.job = jobIndex(r.text());
        b.coin = std::max(0, r.i32());
        b.belly = clampNeed(r.i32());
        b.dry = clampNeed(r.i32());
        b.tired = clampNeed(r.i32());
        const std::uint8_t doing = r.u8();
        if (doing >= kStreetDoingCount) {
            return false;
        }
        b.doing = static_cast<StreetDoing>(doing);
        b.where = houseOf(r.text());
        b.who = r.text();
        if (b.key.empty()) {
            return false;
        }
        bodies.push_back(std::move(b));
    }
    StreetLedger ledger;
    for (std::int64_t* v : {&ledger.minted, &ledger.sunk, &ledger.meals, &ledger.ales, &ledger.bedsLet,
                            &ledger.rough, &ledger.hungry, &ledger.begged}) {
        *v = r.i64();
    }
    if (!r.ok || r.at != r.end) {
        return false;
    }
    houses_ = std::move(houses);
    bodies_ = std::move(bodies);
    ledger_ = ledger;
    return true;
}

void StreetEconomy::hashInto(HashSink& sink) const {
    sink.put_int(static_cast<std::uint32_t>(houses_.size()));
    for (const StreetHouse& h : houses_) {
        sink.put_int(static_cast<std::uint32_t>(h.left));
        sink.put_int(static_cast<std::uint32_t>(h.till));
    }
    sink.put_int(static_cast<std::uint32_t>(bodies_.size()));
    for (const StreetBody& b : bodies_) {
        sink.put_int(static_cast<std::uint32_t>(b.job));
        sink.put_int(static_cast<std::uint32_t>(b.coin));
        sink.put_byte(static_cast<std::uint32_t>(b.belly));
        sink.put_byte(static_cast<std::uint32_t>(b.dry));
        sink.put_byte(static_cast<std::uint32_t>(b.tired));
        sink.put_byte(static_cast<std::uint32_t>(b.doing));
        sink.put_int(static_cast<std::uint32_t>(b.where));
        sink.put_int(static_cast<std::uint32_t>(b.who.size()));
        for (const char c : b.who) {
            sink.put_byte(static_cast<std::uint8_t>(c));
        }
    }
    sink.put_long(static_cast<std::uint64_t>(ledger_.minted));
    sink.put_long(static_cast<std::uint64_t>(ledger_.sunk));
}

}  // namespace granadad::sim
