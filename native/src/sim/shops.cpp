#include "granadad/sim/shops.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace granadad::sim {

namespace {

[[nodiscard]] std::string stringField(const nlohmann::json& node, const char* key) {
    const auto found = node.find(key);
    if (found == node.end() || !found->is_string()) {
        return {};
    }
    return found->get<std::string>();
}

[[nodiscard]] std::vector<std::string> stringArray(const nlohmann::json& node, const char* key) {
    std::vector<std::string> out;
    const auto found = node.find(key);
    if (found == node.end() || !found->is_array()) {
        return out;
    }
    for (const nlohmann::json& row : *found) {
        if (row.is_string() && !row.get<std::string>().empty()) {
            out.push_back(row.get<std::string>());
        }
    }
    return out;
}

[[nodiscard]] std::int32_t intField(const nlohmann::json& node, const char* key,
                                    std::int32_t fallback, std::int32_t lo, std::int32_t hi) {
    const auto found = node.find(key);
    if (found == node.end() || !found->is_number_integer()) {
        return fallback;
    }
    return std::clamp(found->get<std::int32_t>(), lo, hi);
}

void putU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

void putU64(std::vector<std::uint8_t>& out, std::uint64_t v) {
    putU32(out, static_cast<std::uint32_t>(v & 0xFFFFFFFFULL));
    putU32(out, static_cast<std::uint32_t>((v >> 32U) & 0xFFFFFFFFULL));
}

void putStr(std::vector<std::uint8_t>& out, const std::string& s) {
    putU32(out, static_cast<std::uint32_t>(s.size()));
    for (const char ch : s) {
        out.push_back(static_cast<std::uint8_t>(ch));
    }
}

bool readU32(const std::uint8_t* data, std::size_t size, std::size_t& pos, std::uint32_t& out) {
    if (pos + 4U > size) {
        return false;
    }
    out = static_cast<std::uint32_t>(data[pos]) |
          (static_cast<std::uint32_t>(data[pos + 1U]) << 8U) |
          (static_cast<std::uint32_t>(data[pos + 2U]) << 16U) |
          (static_cast<std::uint32_t>(data[pos + 3U]) << 24U);
    pos += 4U;
    return true;
}

bool readU64(const std::uint8_t* data, std::size_t size, std::size_t& pos, std::uint64_t& out) {
    std::uint32_t lo = 0;
    std::uint32_t hi = 0;
    if (!readU32(data, size, pos, lo) || !readU32(data, size, pos, hi)) {
        return false;
    }
    out = static_cast<std::uint64_t>(lo) | (static_cast<std::uint64_t>(hi) << 32U);
    return true;
}

bool readStr(const std::uint8_t* data, std::size_t size, std::size_t& pos, std::string& out) {
    std::uint32_t len = 0;
    if (!readU32(data, size, pos, len) || len > 256U || pos + len > size) {
        return false;
    }
    out.assign(reinterpret_cast<const char*>(data + pos), len);
    pos += len;
    return true;
}

}  // namespace

std::filesystem::path shopRawsPath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "shops" / "shops.json";
}

std::filesystem::path shopExtraRawsPath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "shops" / "shops_extra.json";
}

ShopRaws ShopRaws::load(const std::filesystem::path& contentDir) {
    ShopRaws out;
    auto readFileInto = [&out](const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            return;
        }
        std::ostringstream text;
        text << file.rdbuf();
        out.appendJson(text.str());
    };
    readFileInto(shopRawsPath(contentDir));
    readFileInto(shopExtraRawsPath(contentDir));
    return out;
}

ShopRaws ShopRaws::fromJson(std::string_view json) {
    ShopRaws out;
    out.appendJson(json);
    return out;
}

void ShopRaws::appendJson(std::string_view json) {
    const nlohmann::json document = nlohmann::json::parse(json, nullptr, false);
    if (document.is_discarded() || !document.is_object()) {
        return;
    }
    const auto counters = document.find("counters");
    if (counters == document.end() || !counters->is_array()) {
        return;
    }
    for (const nlohmann::json& node : *counters) {
        if (!node.is_object()) {
            continue;
        }
        ShopCounter counter;
        counter.id = stringField(node, "id");
        counter.keeper = stringField(node, "keeper");
        counter.name = stringField(node, "name");
        counter.productionSite = stringField(node, "productionSite");
        counter.neverBuys = stringArray(node, "neverBuys");
        const auto percent = node.find("buysPercent");
        if (percent != node.end() && percent->is_number_integer()) {
            counter.buysPercent = std::clamp(percent->get<std::int32_t>(), 0, 100);
        }
        const auto stolenIt = node.find("acceptsStolen");
        if (stolenIt != node.end() && stolenIt->is_boolean()) {
            counter.acceptsStolen = stolenIt->get<bool>();
        } else {
            counter.acceptsStolen = false;
        }

        // Support either Phase 10 `stock: [{item, initial, cap, daily}]` or
        // original `sells: ["item", ...]`.
        const auto stockIt = node.find("stock");
        if (stockIt != node.end() && stockIt->is_array()) {
            for (const nlohmann::json& row : *stockIt) {
                if (!row.is_object()) {
                    continue;
                }
                const std::string item = stringField(row, "item");
                if (item.empty()) {
                    continue;
                }
                ShopStockSpec spec;
                spec.item = item;
                spec.initial = intField(row, "initial", 3, 0, 99);
                spec.cap = intField(row, "cap", std::max(spec.initial, 4), spec.initial, 99);
                spec.daily = intField(row, "daily", 1, 0, 99);
                counter.sells.push_back(item);
                counter.stockSpec.push_back(std::move(spec));
            }
        } else {
            counter.sells = stringArray(node, "sells");
            for (const std::string& item : counter.sells) {
                counter.stockSpec.push_back(ShopStockSpec{item, 3, 4, 1});
            }
        }

        if (counter.id.empty() || counter.keeper.empty() || counter.name.empty()) {
            continue;
        }
        if (counter.sells.empty() && !counter.buys()) {
            continue;
        }
        const bool seen = std::any_of(counters_.begin(), counters_.end(),
                                      [&counter](const ShopCounter& other) {
                                          return other.id == counter.id ||
                                                 other.keeper == counter.keeper;
                                      });
        if (seen) {
            continue;
        }
        counters_.push_back(std::move(counter));
    }
    // Optional `"overrides": { "<counterId>": { "acceptsStolen": ..., "productionSite": ... } }`
    // lets additive files (shops_extra.json) annotate read-only counters from shops.json
    // without hard-coding counter ids in C++.
    const auto overridesIt = document.find("overrides");
    if (overridesIt != document.end() && overridesIt->is_object()) {
        for (auto it = overridesIt->begin(); it != overridesIt->end(); ++it) {
            if (!it.value().is_object()) {
                continue;
            }
            for (ShopCounter& existing : counters_) {
                if (existing.id != it.key()) {
                    continue;
                }
                const auto stolen = it.value().find("acceptsStolen");
                if (stolen != it.value().end() && stolen->is_boolean()) {
                    existing.acceptsStolen = stolen->get<bool>();
                }
                const std::string site = stringField(it.value(), "productionSite");
                if (!site.empty()) {
                    existing.productionSite = site;
                }
                break;
            }
        }
    }
}

const ShopCounter* ShopRaws::forKeeper(std::string_view notableId) const noexcept {
    if (notableId.empty()) {
        return nullptr;
    }
    for (const ShopCounter& counter : counters_) {
        if (counter.keeper == notableId) {
            return &counter;
        }
    }
    return nullptr;
}

const ShopCounter* ShopRaws::find(std::string_view counterId) const noexcept {
    if (counterId.empty()) {
        return nullptr;
    }
    for (const ShopCounter& counter : counters_) {
        if (counter.id == counterId) {
            return &counter;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// ShopLedger
// ---------------------------------------------------------------------------

void ShopLedger::clear() noexcept {
    counters_.clear();
    lastRestockDay_ = 0;
}

void ShopLedger::seed(const ShopRaws& raws) {
    clear();
    for (const ShopCounter& c : raws.counters()) {
        CounterStock cs;
        cs.counterId = c.id;
        for (std::size_t i = 0; i < c.sells.size(); ++i) {
            ShopStockRow row;
            row.itemId = c.sells[i];
            if (i < c.stockSpec.size()) {
                row.count = c.stockSpec[i].initial;
                row.cap = c.stockSpec[i].cap;
                row.daily = c.stockSpec[i].daily;
            }
            cs.rows.push_back(std::move(row));
        }
        counters_.push_back(std::move(cs));
    }
}

const CounterStock* ShopLedger::counter(std::string_view counterId) const noexcept {
    for (const CounterStock& c : counters_) {
        if (c.counterId == counterId) {
            return &c;
        }
    }
    return nullptr;
}

CounterStock* ShopLedger::counterMut(std::string_view counterId) noexcept {
    for (CounterStock& c : counters_) {
        if (c.counterId == counterId) {
            return &c;
        }
    }
    return nullptr;
}

std::int32_t ShopLedger::stockOf(std::string_view counterId,
                                 std::string_view itemId) const noexcept {
    const CounterStock* c = counter(counterId);
    if (c == nullptr) {
        return 0;
    }
    for (const ShopStockRow& r : c->rows) {
        if (r.itemId == itemId) {
            return r.count;
        }
    }
    return 0;
}

bool ShopLedger::take(std::string_view counterId, std::string_view itemId, std::int32_t qty) {
    if (qty <= 0) {
        return false;
    }
    CounterStock* c = counterMut(counterId);
    if (c == nullptr) {
        return false;
    }
    for (ShopStockRow& r : c->rows) {
        if (r.itemId == itemId) {
            if (r.count < qty) {
                return false;
            }
            r.count -= qty;
            return true;
        }
    }
    return false;
}

void ShopLedger::put(std::string_view counterId, std::string_view itemId, std::int32_t qty) {
    if (qty <= 0 || itemId.empty()) {
        return;
    }
    CounterStock* c = counterMut(counterId);
    if (c == nullptr) {
        return;
    }
    for (ShopStockRow& r : c->rows) {
        if (r.itemId == itemId) {
            r.count = std::min<std::int32_t>(99, r.count + qty);
            return;
        }
    }
    // Bought an item not originally stocked on this shelf: place it on the
    // counter with cap 0 / daily 0 so it can be bought back without auto-spawning.
    c->rows.push_back(ShopStockRow{std::string(itemId), std::min<std::int32_t>(99, qty), 0, 0});
}

std::int32_t ShopLedger::restockForDay(std::int64_t day, std::int32_t wardProductionUnits) {
    static const std::vector<std::pair<std::string, std::int32_t>> kEmpty;
    return restockForDay(day, kEmpty, wardProductionUnits);
}

std::int32_t ShopLedger::restockForDay(
    std::int64_t day, const std::vector<std::pair<std::string, std::int32_t>>& counterSupply,
    std::int32_t fallbackSupply) {
    if (day <= lastRestockDay_) {
        return 0;
    }
    const std::int64_t startDay = lastRestockDay_ + 1;
    const std::int64_t clampedDays = std::min<std::int64_t>(day - lastRestockDay_, 30);
    const std::int64_t endDay = startDay + clampedDays - 1;
    lastRestockDay_ = day;
    std::int32_t addedTotal = 0;
    for (CounterStock& c : counters_) {
        std::int32_t supply = fallbackSupply;
        for (const auto& entry : counterSupply) {
            if (entry.first == c.counterId) {
                supply = entry.second;
                break;
            }
        }
        const bool shortage = supply <= 0;
        for (ShopStockRow& r : c.rows) {
            if (r.daily <= 0 || r.count >= r.cap) {
                continue;
            }
            std::int32_t totalGain = 0;
            if (!shortage) {
                totalGain = static_cast<std::int32_t>(std::min<std::int64_t>(
                    r.cap - r.count, static_cast<std::int64_t>(r.daily) * clampedDays));
            } else if (r.daily >= 2) {
                const std::int32_t perDay = r.daily / 2;
                totalGain = static_cast<std::int32_t>(std::min<std::int64_t>(
                    r.cap - r.count, static_cast<std::int64_t>(perDay) * clampedDays));
            } else {
                // `daily == 1` during a shortage restocks only on even days (half rate).
                std::int64_t evenDays = 0;
                for (std::int64_t d = startDay; d <= endDay; ++d) {
                    if ((d % 2) == 0) {
                        ++evenDays;
                    }
                }
                totalGain = static_cast<std::int32_t>(
                    std::min<std::int64_t>(r.cap - r.count, evenDays));
            }
            if (totalGain > 0) {
                r.count += totalGain;
                addedTotal += totalGain;
            }
        }
    }
    return addedTotal;
}

void ShopLedger::hashInto(HashSink& sink) const {
    sink.put_long(static_cast<std::uint64_t>(lastRestockDay_));
    sink.put_int(static_cast<std::uint32_t>(counters_.size()));
    for (const CounterStock& c : counters_) {
        sink.put_int(static_cast<std::uint32_t>(c.counterId.size()));
        for (const char ch : c.counterId) {
            sink.put_byte(static_cast<std::uint8_t>(ch));
        }
        sink.put_int(static_cast<std::uint32_t>(c.rows.size()));
        for (const ShopStockRow& r : c.rows) {
            sink.put_int(static_cast<std::uint32_t>(r.itemId.size()));
            for (const char ch : r.itemId) {
                sink.put_byte(static_cast<std::uint8_t>(ch));
            }
            sink.put_int(static_cast<std::uint32_t>(r.count));
            sink.put_int(static_cast<std::uint32_t>(r.cap));
            sink.put_int(static_cast<std::uint32_t>(r.daily));
        }
    }
}

std::vector<std::uint8_t> ShopLedger::encode() const {
    std::vector<std::uint8_t> out;
    out.push_back('S');
    out.push_back('H');
    out.push_back(1U);  // version 1
    out.push_back(0U);  // reserved
    putU64(out, static_cast<std::uint64_t>(lastRestockDay_));
    putU32(out, static_cast<std::uint32_t>(counters_.size()));
    for (const CounterStock& c : counters_) {
        putStr(out, c.counterId);
        putU32(out, static_cast<std::uint32_t>(c.rows.size()));
        for (const ShopStockRow& r : c.rows) {
            putStr(out, r.itemId);
            putU32(out, static_cast<std::uint32_t>(r.count));
            putU32(out, static_cast<std::uint32_t>(r.cap));
            putU32(out, static_cast<std::uint32_t>(r.daily));
        }
    }
    return out;
}

bool ShopLedger::decode(const std::uint8_t* data, std::size_t size) {
    if (data == nullptr || size < 4U || data[0] != 'S' || data[1] != 'H' || data[2] != 1U) {
        return false;
    }
    std::size_t pos = 4U;
    std::uint64_t restockDay = 0;
    std::uint32_t count = 0;
    if (!readU64(data, size, pos, restockDay) || !readU32(data, size, pos, count) || count > 128U) {
        return false;
    }
    std::vector<CounterStock> parsed;
    parsed.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        CounterStock cs;
        std::uint32_t rowCount = 0;
        if (!readStr(data, size, pos, cs.counterId) || !readU32(data, size, pos, rowCount) ||
            rowCount > 256U) {
            return false;
        }
        cs.rows.reserve(rowCount);
        for (std::uint32_t j = 0; j < rowCount; ++j) {
            ShopStockRow row;
            std::uint32_t c = 0;
            std::uint32_t cap = 0;
            std::uint32_t daily = 0;
            if (!readStr(data, size, pos, row.itemId) || !readU32(data, size, pos, c) ||
                !readU32(data, size, pos, cap) || !readU32(data, size, pos, daily)) {
                return false;
            }
            row.count = static_cast<std::int32_t>(c);
            row.cap = static_cast<std::int32_t>(cap);
            row.daily = static_cast<std::int32_t>(daily);
            cs.rows.push_back(std::move(row));
        }
        parsed.push_back(std::move(cs));
    }
    if (pos != size) {
        return false;
    }
    counters_ = std::move(parsed);
    lastRestockDay_ = static_cast<std::int64_t>(restockDay);
    return true;
}

// ---------------------------------------------------------------------------
// Pricing & heat checks
// ---------------------------------------------------------------------------

std::int32_t counterPrice(std::int32_t royals, std::int32_t guildPercent) noexcept {
    // Integer, truncating toward zero, floored at one: a counter never gives a
    // thing away, however much the house thinks of you.
    const std::int64_t scaled =
        static_cast<std::int64_t>(royals) * (100 + static_cast<std::int64_t>(guildPercent)) / 100;
    return static_cast<std::int32_t>(std::max<std::int64_t>(1, scaled));
}

std::int32_t counterOffer(std::int32_t royals, std::int32_t buysPercent) noexcept {
    if (royals <= 0 || buysPercent <= 0) {
        return 0;
    }
    const std::int64_t scaled =
        static_cast<std::int64_t>(royals) * static_cast<std::int64_t>(buysPercent) / 100;
    return static_cast<std::int32_t>(std::max<std::int64_t>(1, scaled));
}

std::int32_t counterBuyPrice(std::int32_t royals, Attitude attitude, std::int32_t playerSkill,
                             std::int32_t merchantSkill, std::int32_t guildPercent) noexcept {
    HaggleTerms terms;
    terms.basePrice = std::max(1, royals);
    terms.attitude = attitude;
    terms.playerSkill = playerSkill;
    terms.merchantSkill = merchantSkill;
    terms.goods = Goods::BuyItem;
    terms.guildPercent = guildPercent;
    return askingPrice(terms);
}

std::int32_t counterMinBuyPrice(std::int32_t royals, Attitude attitude, std::int32_t playerSkill,
                                std::int32_t merchantSkill, std::int32_t guildPercent) noexcept {
    HaggleTerms terms;
    terms.basePrice = std::max(1, royals);
    terms.attitude = attitude;
    terms.playerSkill = playerSkill;
    terms.merchantSkill = merchantSkill;
    terms.goods = Goods::BuyItem;
    terms.guildPercent = guildPercent;
    return reservePrice(terms);
}

std::int32_t counterMaxSellPrice(std::int32_t royals, Attitude attitude, std::int32_t playerSkill,
                                 std::int32_t merchantSkill, std::int32_t guildPercent) noexcept {
    const std::int32_t minBuy =
        counterMinBuyPrice(royals, attitude, playerSkill, merchantSkill, guildPercent);
    return minBuy > 1 ? (minBuy - 1) : 1;
}

SellQuote counterSellQuote(std::int32_t royals, std::int32_t buysPercent, bool acceptsStolen,
                           bool isStolen, std::int32_t heat, Attitude attitude,
                           std::int32_t playerSkill, std::int32_t merchantSkill,
                           std::int32_t guildPercent) noexcept {
    SellQuote out;
    if (royals <= 0 || buysPercent <= 0) {
        out.offer = 0;
        return out;
    }
    if (attitude == Attitude::Hostile) {
        out.check = SaleCheck::RefusedHostile;
        out.offer = 0;
        out.reason = "NOT BUYING OFF YOU. GET OUT.";
        return out;
    }
    if (isStolen && !acceptsStolen) {
        out.check = SaleCheck::RefusedStolen;
        out.offer = 0;
        out.reason = "NOT TOUCHING STOLEN GOODS. TAKE IT TO FENNER.";
        return out;
    }
    if (isStolen && acceptsStolen && heat >= kPawnHeatRefuseAt) {
        out.check = SaleCheck::RefusedHotWarrant;
        out.offer = 0;
        out.reason = "WATCH PAPER IS OUT ON YOU. COME BACK WHEN IT COOLS.";
        return out;
    }

    const std::int32_t baseOffer = counterOffer(royals, buysPercent);
    // Attitude, Streetwise gap, and guild influence invert for selling: a warm
    // keeper or higher player Streetwise pays more; a hostile/strong-guild
    // keeper pays less.
    const std::int32_t deltaPct = -attitudePercent(attitude) -
                                  skillPercent(playerSkill, merchantSkill) -
                                  std::clamp(guildPercent, -40, 40);
    const std::int32_t pct = std::clamp(100 + deltaPct / 2, 50, 140);
    std::int32_t offer =
        static_cast<std::int32_t>(std::max<std::int64_t>(1, (static_cast<std::int64_t>(baseOffer) * pct + 50) / 100));

    if (isStolen && acceptsStolen && heat >= kPawnHeatQuestionAt) {
        out.check = SaleCheck::HeatTaxed;
        offer = std::max<std::int32_t>(1, (offer * 80) / 100);
        out.reason = "THE WATCH IS ASKING AROUND. YOU TAKE LESS.";
    }

    // Never pay as much as the lowest price the counter would ever sell the same
    // item for (its buy reserve), so neither flat trades nor haggling both sides
    // can ever mint coin.
    const std::int32_t maxSell =
        counterMaxSellPrice(royals, attitude, playerSkill, merchantSkill, guildPercent);
    if (offer > maxSell) {
        offer = maxSell;
    }
    out.offer = std::max<std::int32_t>(1, offer);
    return out;
}

}  // namespace granadad::sim
