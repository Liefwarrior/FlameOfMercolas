#pragma once

// SHOPS (2026-10-09; extended in Phase 10, OBLIVION-PLAN section 8.4).
// The ward's counters that sell a docker's things, and the ones that buy them
// back.
//
// Phase 10 upgrades:
//   - Additive raws: `shops.json` (the three originals, untouched) plus
//     `shops_extra.json` (authored K-site counters: Ropewalk, Hardtack Oven,
//     Squall's Bathhouse, Harl's Yard).
//   - Simulation-backed stock (`ShopLedger`): each counter holds a hashed,
//     byte-encodable stock list (`SH v1`), decremented on player buy,
//     incremented on player sell, and restocked on the day clock from the
//     ward's own production (compound farms + K-site work).
//   - Barter & ward-influence pricing: buy prices run through `sim::askingPrice`
//     (attitude, Streetwise gap, guild influence); sell quotes mirror those
//     terms, stay strictly below buy price, and enforce stolen-goods +
//     CrimeLedger heat rules (ordinary counters refuse stolen goods; Fenner
//     taxes at heat >= 30 and refuses at warrant heat >= 60).
//
// NO FLOATS. NO UNORDERED CONTAINERS: counters in authored order, shelves in
// authored order.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "granadad/sim/barter.hpp"
#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

/// Authored stock parameters for one item on a counter's shelf.
struct ShopStockSpec {
    std::string item;
    std::int32_t initial = 3;
    std::int32_t cap = 4;
    std::int32_t daily = 1;
};

/// One counter, as authored.
struct ShopCounter {
    /// The raws key: "branns".
    std::string id;
    /// The notables.json id of the body behind it: "brann".
    std::string keeper;
    /// What the ward calls the place, as a sentence would: "Brann's Chandlery".
    std::string name;
    /// Optional K-site production anchor (e.g. "K07_ROPEWALK").
    std::string productionSite;
    /// items.json ids, in shelf order.
    std::vector<std::string> sells;
    /// Per-item stock/restock specs in the same order as `sells`.
    std::vector<ShopStockSpec> stockSpec;
    /// Zero for a counter that only sells. Otherwise the share of a thing's
    /// worth the keeper pays for it, in whole percent.
    std::int32_t buysPercent = 0;
    /// True for a pawnbroker who will take stolen goods (subject to heat).
    bool acceptsStolen = false;
    /// items.json ids this counter will not take whatever they are worth.
    std::vector<std::string> neverBuys;

    [[nodiscard]] bool buys() const noexcept { return buysPercent > 0; }
};

class ShopRaws {
public:
    /// content/raws/shops/shops.json + optional shops_extra.json. NEVER THROWS:
    /// a missing or malformed file is an empty table and no counter in the ward
    /// sells anything, which is the rule every raws loader in this build keeps.
    /// A counter with no id, no keeper or nothing to sell and nothing it buys is
    /// dropped; a counter id or keeper seen before is dropped, not overwritten.
    [[nodiscard]] static ShopRaws load(const std::filesystem::path& contentDir);
    [[nodiscard]] static ShopRaws fromJson(std::string_view json);
    /// Appends counters from an additional JSON document (e.g. shops_extra.json)
    /// without overwriting any counter id or keeper already present.
    void appendJson(std::string_view json);

    [[nodiscard]] bool loaded() const noexcept { return !counters_.empty(); }
    [[nodiscard]] const std::vector<ShopCounter>& counters() const noexcept { return counters_; }
    /// The counter this notable keeps, or nullptr.
    [[nodiscard]] const ShopCounter* forKeeper(std::string_view notableId) const noexcept;
    /// The counter with this raws id, or nullptr.
    [[nodiscard]] const ShopCounter* find(std::string_view counterId) const noexcept;

    /// Drops every shelf row the predicate refuses, and every counter left
    /// with nothing to sell and nothing it buys -- how the owner of the item
    /// registry and the notables (Tavern) refuses an id neither file has.
    template <typename KeepItem, typename KeepKeeper>
    void prune(KeepItem keepItem, KeepKeeper keepKeeper) {
        std::vector<ShopCounter> kept;
        for (ShopCounter& counter : counters_) {
            if (!keepKeeper(counter.keeper)) {
                continue;
            }
            std::vector<std::string> shelf;
            std::vector<ShopStockSpec> specs;
            for (std::size_t i = 0; i < counter.sells.size(); ++i) {
                if (keepItem(counter.sells[i])) {
                    shelf.push_back(counter.sells[i]);
                    if (i < counter.stockSpec.size()) {
                        specs.push_back(counter.stockSpec[i]);
                    } else {
                        specs.push_back(ShopStockSpec{counter.sells[i], 3, 4, 1});
                    }
                }
            }
            counter.sells = std::move(shelf);
            counter.stockSpec = std::move(specs);
            if (counter.sells.empty() && !counter.buys()) {
                continue;
            }
            kept.push_back(std::move(counter));
        }
        counters_ = std::move(kept);
    }

private:
    std::vector<ShopCounter> counters_;
};

[[nodiscard]] std::filesystem::path shopRawsPath(const std::filesystem::path& contentDir);
[[nodiscard]] std::filesystem::path shopExtraRawsPath(const std::filesystem::path& contentDir);

// ---------------------------------------------------------------------------
// Phase 10: Hashed, byte-encodable per-counter stock ledger
// ---------------------------------------------------------------------------

struct ShopStockRow {
    std::string itemId;
    std::int32_t count = 0;
    std::int32_t cap = 4;
    std::int32_t daily = 1;
};

struct CounterStock {
    std::string counterId;
    std::vector<ShopStockRow> rows;
};

/// Live stock held behind every counter in the ward. Deterministically ordered,
/// hashed into the world hash, and byte-encodable (`SH v1`).
class ShopLedger {
public:
    void clear() noexcept;
    void seed(const ShopRaws& raws);

    [[nodiscard]] bool empty() const noexcept { return counters_.empty(); }
    [[nodiscard]] const std::vector<CounterStock>& counters() const noexcept { return counters_; }
    [[nodiscard]] const CounterStock* counter(std::string_view counterId) const noexcept;
    [[nodiscard]] std::int32_t stockOf(std::string_view counterId,
                                       std::string_view itemId) const noexcept;
    [[nodiscard]] std::int64_t lastRestockDay() const noexcept { return lastRestockDay_; }

    /// Removes `qty` units from a counter's shelf. False if insufficient stock.
    bool take(std::string_view counterId, std::string_view itemId, std::int32_t qty = 1);
    /// Adds `qty` units to a counter's shelf (e.g. when the player sells an item).
    /// Appends a shelf row if the counter did not previously carry it.
    void put(std::string_view counterId, std::string_view itemId, std::int32_t qty = 1);

    /// Advances restocking when `day > lastRestockDay_`. `wardProductionUnits`
    /// is an integer signal from the ward's farms/K-sites (>0 = normal supply,
    /// 0 = shortage: `daily / 2` for `daily >= 2`, and even-days-only for
    /// `daily == 1`). Returns total units added across all counters.
    std::int32_t restockForDay(std::int64_t day, std::int32_t wardProductionUnits);
    /// Per-counter restock overload: each entry in `counterSupply` maps a
    /// `counterId` to that counter's production-site supply (>0 = normal,
    /// 0 = shortage). Counters absent from `counterSupply` use `fallbackSupply`.
    std::int32_t restockForDay(
        std::int64_t day, const std::vector<std::pair<std::string, std::int32_t>>& counterSupply,
        std::int32_t fallbackSupply);

    void hashInto(HashSink& sink) const;
    [[nodiscard]] std::vector<std::uint8_t> encode() const;
    [[nodiscard]] bool decode(const std::uint8_t* data, std::size_t size);

private:
    CounterStock* counterMut(std::string_view counterId) noexcept;

    std::vector<CounterStock> counters_;
    std::int64_t lastRestockDay_ = 0;
};

// ---------------------------------------------------------------------------
// Pricing & pawnbroker heat rules (integer-only)
// ---------------------------------------------------------------------------

/// Heat at which Fenner starts questioning stolen goods and trimming his offer.
inline constexpr std::int32_t kPawnHeatQuestionAt = 30;
/// Heat at which Fenner refuses stolen goods outright (active Watch warrant).
inline constexpr std::int32_t kPawnHeatRefuseAt = 60;

/// Legacy pure guild-only counter price (kept for direct unit tests).
[[nodiscard]] std::int32_t counterPrice(std::int32_t royals, std::int32_t guildPercent) noexcept;

/// Legacy pure base offer (kept for direct unit tests).
[[nodiscard]] std::int32_t counterOffer(std::int32_t royals, std::int32_t buysPercent) noexcept;

/// Phase 10: full counter asking price through `sim::askingPrice(HaggleTerms)`
/// (attitude, Streetwise gap, guild influence). Never less than one.
[[nodiscard]] std::int32_t counterBuyPrice(std::int32_t royals, Attitude attitude,
                                           std::int32_t playerSkill, std::int32_t merchantSkill,
                                           std::int32_t guildPercent) noexcept;

/// Phase 10: the lowest price this counter will EVER sell an item for (even at
/// the bottom of a buy haggle), via `sim::reservePrice(HaggleTerms)`.
[[nodiscard]] std::int32_t counterMinBuyPrice(std::int32_t royals, Attitude attitude,
                                              std::int32_t playerSkill, std::int32_t merchantSkill,
                                              std::int32_t guildPercent) noexcept;

/// Phase 10: the highest price this counter will EVER pay when buying an item
/// back (even at the top of a sell haggle): strictly `< counterMinBuyPrice(...)`
/// whenever `minBuy > 1` (and `1` when `minBuy == 1`), so no buy/sell haggle
/// round-trip can ever mint coin.
[[nodiscard]] std::int32_t counterMaxSellPrice(std::int32_t royals, Attitude attitude,
                                               std::int32_t playerSkill, std::int32_t merchantSkill,
                                               std::int32_t guildPercent) noexcept;

enum class SaleCheck : std::uint8_t {
    Allowed = 0,
    RefusedStolen = 1,
    RefusedHotWarrant = 2,
    HeatTaxed = 3,
    RefusedHostile = 4,
};

struct SellQuote {
    SaleCheck check = SaleCheck::Allowed;
    std::int32_t offer = 0;
    std::string reason;

    [[nodiscard]] bool refused() const noexcept {
        return check == SaleCheck::RefusedStolen || check == SaleCheck::RefusedHotWarrant ||
               check == SaleCheck::RefusedHostile || offer <= 0;
    }
};

/// Phase 10: full counter sell quote incorporating buysPercent, attitude,
/// Streetwise gap, guild influence, stolen-goods acceptance, and Watch heat.
/// Clamped strictly below `counterBuyPrice(...)` whenever buyPrice > 1 so no
/// buy/sell loop can mint coin.
[[nodiscard]] SellQuote counterSellQuote(std::int32_t royals, std::int32_t buysPercent,
                                         bool acceptsStolen, bool isStolen, std::int32_t heat,
                                         Attitude attitude, std::int32_t playerSkill,
                                         std::int32_t merchantSkill,
                                         std::int32_t guildPercent) noexcept;

}  // namespace granadad::sim
