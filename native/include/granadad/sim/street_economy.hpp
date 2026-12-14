#pragma once

// THE STREET'S PURSES -- the money loop the Godot cells run on.
//
// My ask (R0): "a simple economic loop in the city with people needing
// food/money and the sailors needing shelter and ale". The old build had that
// inside WardActors, on the baked ward tile map, and none of it reaches a
// Godot cell. So this is the loop on its own: every body the game has met,
// what's in their purse, how fed they are, how dry, how tired, and what
// they're at this hour -- stepped an hour at a time by whatever moves the
// clock (the street running, a wait, a night's sleep, a boat, a week dead).
//
// The loop, the whole of it:
//   - work pays by the hour, into the purse (minted: the ward's money comes
//     from outside it, the same as a WardActors unit of work);
//   - a hungry body buys a meal at the cheapest house that's got one left and
//     that they can pay for; a free bowl at the Mission if not; goes hungry
//     if not, and a starving body doesn't work;
//   - a beggar begs, off whoever's got most and isn't behind a counter;
//   - a body that drinks (the quay's) goes for ale of an evening when dry;
//   - at night everybody goes to bed: home, aboard, a paid bed ashore (the
//     sailors -- the Gull's guest floor, then a Mission cot), or the quay;
//   - at dawn the houses' keepers sweep their tills into their own purse and
//     buy in what sold yesterday (sunk: the supplier's outside the street).
//     What they can't pay for doesn't get cooked, so a broke Mission feeds
//     fewer. A house whose keeper hasn't been met fills up and pays what its
//     till runs to. A bed's made up for nothing.
//
// The ledger's identity, checked by the tests: every purse and till added up
// is what was minted less what was sunk. Joining the street mints what the
// body walked in with.
//
// WHAT IT DOESN'T DO: move anybody between cells. A Godot cell places its own
// people; this says where they'd be and what they're at, and the map and the
// coats read it. Integers only. No floats, no std::unordered_*. Append-only
// enums. It isn't in the world hash: it lives in the Godot front end's Sim.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace granadad::sim {

class HashSink;

/// What a body's at this hour. Append-only.
enum class StreetDoing : std::uint8_t {
    Idle = 0,
    Working = 1,
    Eating = 2,
    Drinking = 3,
    /// At home, aboard, or in a bed they paid for: `where` says which house.
    Abed = 4,
    /// Asleep on the quay because there was no bed they could pay for.
    Rough = 5,
    Begging = 6,
    /// Wanted a meal and couldn't get one.
    Hungry = 7,
};
inline constexpr std::size_t kStreetDoingCount = 8;
[[nodiscard]] std::string_view streetDoingSymbol(StreetDoing doing) noexcept;

/// Where a body sleeps. Append-only.
enum class StreetBed : std::uint8_t {
    Home = 0,
    /// Ashore with no roof of their own: the sailors. They pay for one.
    Lodging = 1,
    /// The quay, the doorways, the boats turned over on the strand.
    Rough = 2,
    Aboard = 3,
};
[[nodiscard]] bool streetBedFromSymbol(std::string_view symbol, StreetBed& out) noexcept;

/// What a house sells the street. Append-only.
enum class StreetHouseKind : std::uint8_t { Meal = 0, Ale = 1, Beds = 2 };
[[nodiscard]] bool streetHouseKindFromSymbol(std::string_view symbol, StreetHouseKind& out) noexcept;

/// One trade's day. Hours are 0..23, `to` exclusive; a wage is coin an hour.
struct StreetJob {
    std::string id;
    std::int32_t wage = 0;
    std::int32_t from = 8;
    std::int32_t to = 18;
    bool drinks = false;
    bool begs = false;
    StreetBed bed = StreetBed::Home;
};

/// A counter the street buys at: a pot, a tap, a floor of beds.
struct StreetHouse {
    std::string id;
    std::string name;
    /// The notable who keeps it. Their body gets the till at dawn.
    std::string keeper;
    StreetHouseKind kind = StreetHouseKind::Meal;
    std::int32_t price = 0;
    /// Portions, pints or beds it holds, filled up at dawn, and what the
    /// keeper pays a supplier for each one bought in (0: it costs nobody
    /// anything, or it's a bed).
    std::int32_t daily = 0;
    std::int32_t cost = 0;
    /// Today's: what's left, and what's in the till since dawn.
    std::int32_t left = 0;
    std::int32_t till = 0;
};

struct StreetBody {
    std::string key;
    std::int32_t job = -1;
    std::int32_t coin = 0;
    /// 0..100. Belly falls, dry and tired climb.
    std::int32_t belly = 70;
    std::int32_t dry = 0;
    std::int32_t tired = 0;
    StreetDoing doing = StreetDoing::Idle;
    /// The house they're at (eating, drinking, abed in a paid bed), or -1.
    std::int32_t where = -1;
    /// The notable they are, if they're one: a house whose keeper this is
    /// sweeps its till into this purse at dawn.
    std::string who;
};

struct StreetLedger {
    std::int64_t minted = 0;
    std::int64_t sunk = 0;
    std::int64_t meals = 0;
    std::int64_t ales = 0;
    std::int64_t bedsLet = 0;
    std::int64_t rough = 0;
    std::int64_t hungry = 0;
    std::int64_t begged = 0;
};

// The rule's numbers. A belly at 100 lasts a day and a bit awake.
inline constexpr std::int32_t kStreetMax = 100;
inline constexpr std::int32_t kStreetBellyPerHour = 4;
inline constexpr std::int32_t kStreetBellyAsleep = 2;
inline constexpr std::int32_t kStreetDryPerHour = 6;
inline constexpr std::int32_t kStreetTiredPerHour = 5;
inline constexpr std::int32_t kStreetRestPerHour = 13;
/// A bad night's sleep is half a night's.
inline constexpr std::int32_t kStreetRestRough = 6;
inline constexpr std::int32_t kStreetHungryAt = 35;
/// At a meal hour a body under this eats anyway.
inline constexpr std::int32_t kStreetPeckishAt = 70;
inline constexpr std::int32_t kStreetMeal = 55;
/// Below this a body's too weak to do a day's work.
inline constexpr std::int32_t kStreetStarvingAt = 10;
inline constexpr std::int32_t kStreetDryAt = 30;
inline constexpr std::int32_t kStreetEveningFrom = 17;
inline constexpr std::int32_t kStreetBedFrom = 22;
inline constexpr std::int32_t kStreetDawn = 6;
/// Somebody begged off keeps this much at least.
inline constexpr std::int32_t kStreetBegFloor = 4;
/// A tired body earns half.
inline constexpr std::int32_t kStreetWornAt = 80;

[[nodiscard]] constexpr bool streetMealHour(std::int32_t hour) noexcept {
    return hour == 7 || hour == 12 || hour == 19;
}
[[nodiscard]] constexpr bool streetNight(std::int32_t hour) noexcept {
    return hour >= kStreetBedFrom || hour < kStreetDawn;
}
[[nodiscard]] constexpr bool streetAt(std::int32_t hour, std::int32_t from, std::int32_t to) noexcept {
    return from <= to ? hour >= from && hour < to : hour >= from || hour < to;
}

class StreetEconomy {
public:
    /// The raws: content/raws/economy/street_economy.json. False (and nothing
    /// loaded) if it doesn't parse or names nothing.
    bool load(std::string_view json);
    [[nodiscard]] bool loaded() const noexcept { return !jobs_.empty(); }

    /// A body joins the street, once: the same key again is the same body and
    /// changes nothing. `who` is a notables id or empty; the first body in
    /// with a house's keeper's id keeps it. A job the raws don't know is a day
    /// with no work in it. Returns the body's index.
    std::int32_t join(std::string_view key, std::string_view job, std::int32_t coin,
                      std::string_view who);
    /// The body that keeps this house, or -1.
    [[nodiscard]] std::int32_t keeperOf(std::int32_t house) const noexcept;
    [[nodiscard]] bool keepsAny(std::int32_t body) const noexcept;
    [[nodiscard]] std::int32_t find(std::string_view key) const noexcept;

    /// The hour `hour` (0..23) begins, and the street does what it does in it.
    void hour(std::int32_t hour);
    /// `hours` of them, the first being `from`.
    void hours(std::int32_t from, std::int32_t hours);

    /// A hand in a coat: coin leaves the street (sunk). Returns what was had.
    std::int32_t take(std::int32_t body, std::int32_t coin) noexcept;
    /// Coin into a body's purse from outside the street, the player's across a
    /// counter (minted).
    void pay(std::int32_t body, std::int32_t coin) noexcept;

    [[nodiscard]] const std::vector<StreetBody>& bodies() const noexcept { return bodies_; }
    [[nodiscard]] const std::vector<StreetHouse>& houses() const noexcept { return houses_; }
    [[nodiscard]] const std::vector<StreetJob>& jobs() const noexcept { return jobs_; }
    [[nodiscard]] const StreetLedger& ledger() const noexcept { return ledger_; }
    /// Every purse and till.
    [[nodiscard]] std::int64_t held() const noexcept;
    [[nodiscard]] std::int32_t jobIndex(std::string_view id) const noexcept;
    [[nodiscard]] std::int32_t houseIndex(std::string_view id) const noexcept;

    /// The bodies, the houses' today and the ledger, keyed by id so a raws row
    /// added later doesn't move it. The rules aren't in it.
    [[nodiscard]] std::vector<std::uint8_t> encode() const;
    /// Refused whole (and nothing changed) if it's not one.
    bool decode(const std::uint8_t* data, std::size_t size);
    void hashInto(HashSink& sink) const;

private:
    [[nodiscard]] static std::int32_t jobIndexIn(const std::vector<StreetJob>& jobs,
                                                 std::string_view id) noexcept;
    void dawn();
    void bed(StreetBody& body, const StreetJob* job);
    bool buy(StreetBody& body, StreetHouseKind kind, bool freeOnly);
    void beg(std::int32_t self, bool lucky);

    std::vector<StreetJob> jobs_;
    std::vector<StreetHouse> houses_;
    std::vector<StreetBody> bodies_;
    StreetLedger ledger_;
};

}  // namespace granadad::sim
