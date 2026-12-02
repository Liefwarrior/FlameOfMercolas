#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/trade_view.hpp"
#include "granadad/sim/barter.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/notables.hpp"
#include "granadad/sim/shops.hpp"
#include "granadad/sim/world_hash.hpp"
#include "granadad/content/content_dir.hpp"

namespace {

using namespace granadad;

[[nodiscard]] std::uint64_t hashLedger(const sim::ShopLedger& ledger) {
    sim::HashSink sink(0x53484F50ULL);
    ledger.hashInto(sink);
    return sink.finished();
}

}  // namespace

TEST_CASE("PHASE 10: shops_extra.json appends four K-site counters without touching shops.json") {
    const sim::ShopRaws shops = sim::ShopRaws::load(content::contentDir());
    REQUIRE(shops.loaded());
    REQUIRE(shops.counters().size() == 7U);

    const sim::ItemRegistry items = sim::ItemRegistry::load(content::contentDir());
    const sim::NotableRegistry notables = sim::NotableRegistry::load(content::contentDir());
    for (const char* keeper : {"brann", "neddry", "fenner", "hemp", "crumb", "squall", "harl"}) {
        INFO(keeper);
        const sim::ShopCounter* c = shops.forKeeper(keeper);
        REQUIRE(c != nullptr);
        CHECK(notables.find(keeper) != nullptr);
        CHECK_FALSE(c->name.empty());
        CHECK_FALSE(c->sells.empty());
        CHECK(c->sells.size() == c->stockSpec.size());
        for (const std::string& id : c->sells) {
            INFO(id);
            const sim::ItemDef* def = items.find(id);
            REQUIRE(def != nullptr);
            CHECK(def->royals > 0);
        }
    }
    CHECK(shops.forKeeper("fenner")->acceptsStolen);
    CHECK_FALSE(shops.forKeeper("hemp")->acceptsStolen);
    CHECK_FALSE(shops.forKeeper("crumb")->acceptsStolen);
    CHECK_FALSE(shops.forKeeper("squall")->acceptsStolen);
    CHECK_FALSE(shops.forKeeper("harl")->acceptsStolen);
}

TEST_CASE("PHASE 10: ShopLedger tracks stock, sells back, restocks by day and production, and encodes round-trip") {
    const sim::ShopRaws shops = sim::ShopRaws::load(content::contentDir());
    sim::ShopLedger ledger;
    ledger.seed(shops);
    REQUIRE_FALSE(ledger.empty());

    const std::int32_t initLantern = ledger.stockOf("branns", "lantern");
    REQUIRE(initLantern == 3);
    const std::uint64_t h0 = hashLedger(ledger);

    // Take every lantern off Brann's shelf; the fourth attempt is refused.
    CHECK(ledger.take("branns", "lantern", 1));
    CHECK(ledger.take("branns", "lantern", 1));
    CHECK(ledger.take("branns", "lantern", 1));
    CHECK(ledger.stockOf("branns", "lantern") == 0);
    CHECK_FALSE(ledger.take("branns", "lantern", 1));
    CHECK(hashLedger(ledger) != h0);

    // Selling an item to Fenner that he doesn't originally stock puts it on his shelf.
    CHECK(ledger.stockOf("fenners", "lantern") == 0);
    ledger.put("fenners", "lantern", 1);
    CHECK(ledger.stockOf("fenners", "lantern") == 1);

    // Day-clock restock: same day does nothing; next day with ward production adds dailyRestock.
    CHECK(ledger.restockForDay(0, 50) == 0);
    CHECK(ledger.stockOf("branns", "lantern") == 0);
    const std::int32_t addedDay1 = ledger.restockForDay(1, 50);
    CHECK(addedDay1 > 0);
    CHECK(ledger.stockOf("branns", "lantern") == 1);
    CHECK(ledger.lastRestockDay() == 1);
    // Idempotent on the same day.
    CHECK(ledger.restockForDay(1, 50) == 0);

    // Shortage restock (0 ward production): bread at hardtack reached cap=10 on
    // day 1; empty all 10 so day 2 shortage (daily=3 -> 1) and day 3 normal (+3)
    // are measured cleanly.
    REQUIRE(ledger.take("hardtack", "bread", 10));
    CHECK(ledger.stockOf("hardtack", "bread") == 0);
    (void)ledger.restockForDay(2, 0);
    CHECK(ledger.stockOf("hardtack", "bread") == 1);
    // Normal production on day 3 restores full daily=3.
    (void)ledger.restockForDay(3, 100);
    CHECK(ledger.stockOf("hardtack", "bread") == 4);

    // SH v1 encode/decode round-trip produces identical hash and stock.
    const std::vector<std::uint8_t> bytes = ledger.encode();
    REQUIRE(bytes.size() > 8U);
    CHECK(bytes[0] == 'S');
    CHECK(bytes[1] == 'H');
    CHECK(bytes[2] == 1U);

    sim::ShopLedger restored;
    REQUIRE(restored.decode(bytes.data(), bytes.size()));
    CHECK(hashLedger(restored) == hashLedger(ledger));
    CHECK(restored.lastRestockDay() == ledger.lastRestockDay());
    CHECK(restored.stockOf("branns", "lantern") == ledger.stockOf("branns", "lantern"));
    CHECK(restored.stockOf("fenners", "lantern") == 1);

    // Malformed / truncated buffers fail cleanly.
    CHECK_FALSE(restored.decode(nullptr, 0));
    CHECK_FALSE(restored.decode(bytes.data(), 3));
    std::vector<std::uint8_t> bad = bytes;
    bad[0] = 'X';
    CHECK_FALSE(restored.decode(bad.data(), bad.size()));
}

TEST_CASE("PHASE 10: counter pricing follows attitude, Streetwise, guild influence, and heat rules") {
    // Buy price moves with attitude, Streetwise gap, and guild influence.
    const std::int32_t neutral = sim::counterBuyPrice(20, sim::Attitude::Neutral, 10, 10, 0);
    const std::int32_t warm = sim::counterBuyPrice(20, sim::Attitude::Warm, 10, 10, 0);
    const std::int32_t hostile = sim::counterBuyPrice(20, sim::Attitude::Hostile, 10, 10, 0);
    const std::int32_t skilled = sim::counterBuyPrice(20, sim::Attitude::Neutral, 55, 10, 0);
    const std::int32_t guildUp = sim::counterBuyPrice(20, sim::Attitude::Neutral, 10, 10, 20);
    CHECK(warm < neutral);
    CHECK(hostile > neutral);
    CHECK(skilled < neutral);
    CHECK(guildUp > neutral);

    // Honest counter refuses stolen goods outright.
    const sim::SellQuote honestStolen =
        sim::counterSellQuote(20, 45, false, true, 0, sim::Attitude::Neutral, 10, 10, 0);
    CHECK(honestStolen.refused());
    CHECK(honestStolen.check == sim::SaleCheck::RefusedStolen);

    // Fenner accepts stolen at low heat, taxes at heat >= 30, refuses at warrant heat >= 60.
    const sim::SellQuote pawnClean =
        sim::counterSellQuote(20, 50, true, true, 10, sim::Attitude::Neutral, 10, 10, 0);
    const sim::SellQuote pawnHot =
        sim::counterSellQuote(20, 50, true, true, 40, sim::Attitude::Neutral, 10, 10, 0);
    const sim::SellQuote pawnWarrant =
        sim::counterSellQuote(20, 50, true, true, 60, sim::Attitude::Neutral, 10, 10, 0);
    CHECK_FALSE(pawnClean.refused());
    CHECK(pawnClean.check == sim::SaleCheck::Allowed);
    CHECK_FALSE(pawnHot.refused());
    CHECK(pawnHot.check == sim::SaleCheck::HeatTaxed);
    CHECK(pawnHot.offer < pawnClean.offer);
    CHECK(pawnWarrant.refused());
    CHECK(pawnWarrant.check == sim::SaleCheck::RefusedHotWarrant);

    // Sell offer never equals or exceeds buy price (no arbitrage loop).
    const sim::SellQuote friendSell =
        sim::counterSellQuote(20, 80, false, false, 0, sim::Attitude::Kin, 80, 0, -30);
    const std::int32_t friendBuy = sim::counterBuyPrice(20, sim::Attitude::Kin, 80, 0, -30);
    CHECK(friendSell.offer < friendBuy);
}

TEST_CASE("PHASE 10: Haggle extends to shop buys and sales (Goods::BuyItem and Goods::SellItem)") {
    sim::HaggleTerms buyTerms;
    buyTerms.basePrice = 20;
    buyTerms.attitude = sim::Attitude::Neutral;
    buyTerms.playerSkill = 40;
    buyTerms.merchantSkill = 20;
    buyTerms.goods = sim::Goods::BuyItem;

    sim::Haggle haggle;
    haggle.open(buyTerms);
    REQUIRE(haggle.active());
    const std::int32_t openAsk = haggle.asking();
    CHECK(openAsk > 0);
    const sim::HaggleOutcome buyRes = haggle.offer(haggle.reserve());
    CHECK(buyRes == sim::HaggleOutcome::Struck);
    CHECK(haggle.settledPrice() < openAsk);

    // Selling haggle: merchant opens at basePrice and can be pushed UP to reserve.
    sim::HaggleTerms sellTerms;
    sellTerms.basePrice = 10;
    sellTerms.attitude = sim::Attitude::Neutral;
    sellTerms.playerSkill = 50;
    sellTerms.merchantSkill = 20;
    sellTerms.goods = sim::Goods::SellItem;

    haggle.open(sellTerms);
    REQUIRE(haggle.active());
    CHECK(haggle.asking() == 10);
    CHECK(haggle.reserve() > 10);
    const sim::HaggleOutcome sellRes = haggle.offer(haggle.reserve());
    CHECK(sellRes == sim::HaggleOutcome::Struck);
    CHECK(haggle.settledPrice() == haggle.reserve());
}

TEST_CASE("PHASE 10: drawTrade renders two-column buy/sell/haggle views cleanly") {
    render::TradeViewState state;
    state.open = true;
    state.counterName = "BRANN'S CHANDLERY";
    state.keeperName = "BRANN";
    state.attitude = "NEUTRAL";
    state.playerCoin = 45;
    state.keeperCoin = 120;
    state.counterBuys = true;
    state.shopRows.push_back({"lantern", "LANTERN", 3, 9, false, false, "", "A SHIP'S LANTERN."});
    state.packRows.push_back({"coat", "COAT", 1, 5, true, true, "WATCH PAPER IS OUT ON YOU.", ""});
    state.boughtCount = 1;
    state.spentCoin = 9;
    state.statusLine = "PAID 9C FOR THE LANTERN.";

    render::Framebuffer fb(640, 360);
    fb.clear(render::Rgb{0.0F, 0.0F, 0.0F});
    render::drawTrade(fb, state);

    // Verify pixels were drawn on both left and right halves of the frame.
    int leftLit = 0;
    int rightLit = 0;
    const std::vector<std::uint32_t>& px = fb.pixels();
    for (int y = 0; y < fb.height(); ++y) {
        for (int x = 0; x < fb.width(); ++x) {
            const std::uint32_t c = px[static_cast<std::size_t>(y * fb.width() + x)];
            const std::uint32_t r = c & 0xFFU;
            const std::uint32_t g = (c >> 8U) & 0xFFU;
            const std::uint32_t b = (c >> 16U) & 0xFFU;
            if (r > 40U || g > 40U || b > 40U) {
                if (x < fb.width() / 2) {
                    ++leftLit;
                } else {
                    ++rightLit;
                }
            }
        }
    }
    CHECK(leftLit > 500);
    CHECK(rightLit > 500);

    // Also render with active haggle sub-mode.
    state.haggling = true;
    state.haggleItem = "LANTERN";
    state.asking = 9;
    state.offer = 7;
    state.patience = 3;
    render::drawTrade(fb, state);
}
