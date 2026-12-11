#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/trade_view.hpp"
#include "granadad/sim/barter.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/notables.hpp"
#include "granadad/sim/shops.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/world_hash.hpp"

namespace {

/// The facing straight at a tile offset (north is 0, east a quarter turn).
granadad::sim::Angle facingToward(std::int32_t dx, std::int32_t dy) {
    const double bearing = std::atan2(static_cast<double>(dx), static_cast<double>(-dy));
    const long bam = std::lround(bearing / (2.0 * 3.14159265358979323846) * 65536.0);
    return static_cast<granadad::sim::Angle>(((bam % 65536) + 65536) % 65536);
}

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

    // Squall's Apothecary stocks remedies and clean linens from items_apothecary.json.
    const sim::ShopCounter* apoth = shops.find("apothecary");
    REQUIRE(apoth != nullptr);
    CHECK(apoth->keeper == "squall");
    for (const char* remedy : {"bandage", "clean_linen", "dock_salve", "bitter_tonic", "smelling_salts"}) {
        INFO(remedy);
        const sim::ItemDef* def = items.find(remedy);
        REQUIRE(def != nullptr);
        CHECK_FALSE(def->effects.empty());
    }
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

TEST_CASE("PHASE 10: all four new K-site counters live in the Docks, open trade, haggle live, and restock across midnight") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.timeOfDay = 9 * 3600;
    render::Session session(cfg);
    REQUIRE(session.tavern().shops().counters().size() == 7U);

    // 1. All four Phase 10 keepers exist as live WardActors in docks_surface
    //    and have seeded, non-empty shelves in ShopLedger.
    for (const char* keeperId : {"hemp", "crumb", "squall", "harl"}) {
        INFO(keeperId);
        const sim::ShopCounter* ctr = session.tavern().shops().forKeeper(keeperId);
        REQUIRE(ctr != nullptr);
        bool foundActor = false;
        for (const sim::WardActor& actor : session.people().actors()) {
            if (session.people().identity(actor.id).notableId == keeperId) {
                foundActor = true;
                break;
            }
        }
        CHECK(foundActor);
        const sim::CounterStock* stock = session.tavern().shopStock().counter(ctr->id);
        REQUIRE(stock != nullptr);
        CHECK_FALSE(stock->rows.empty());
        CHECK(stock->rows[0].count > 0);
    }

    // 2. End-to-end live item haggle through Session on Brann's counter:
    //    walk to Brann at his post, open trade, press H (tradeOpenHaggle),
    //    bid down to reserve, strike deal, and verify stock + coin moved.
    const sim::WardActor* brann = nullptr;
    for (int step = 0; step < 24 && brann == nullptr; ++step) {
        if (step > 0) {
            session.skipToHour((session.timeOfDay() / 3600 + 1) % 24);
            session.stepMany(sim::MoveInput{}, 1);
        }
        for (const sim::WardActor& actor : session.people().actors()) {
            if (actor.visible() && session.people().identity(actor.id).notableId == "brann" &&
                session.wardAtCounterNow(actor)) {
                brann = &actor;
                break;
            }
        }
    }
    REQUIRE(brann != nullptr);

    bool opened = false;
    for (std::int32_t oy = -2; oy <= 2 && !opened; ++oy) {
        for (std::int32_t ox = -2; ox <= 2 && !opened; ++ox) {
            const std::int32_t sx = brann->x + ox;
            const std::int32_t sy = brann->y + oy;
            if ((ox == 0 && oy == 0) || !session.tiles().standable(sx, sy, brann->band)) {
                continue;
            }
            session.placeBodyAt(sx, sy, brann->band);
            // Square on to him (north is 0, east 90): the talk key answers
            // a fifteen-degree cone, so a diagonal stand looks along the
            // diagonal.
            session.body().setYaw(facingToward(brann->x - sx, brann->y - sy));
            session.stepMany(sim::MoveInput{}, 1);
            session.interact();
            if (session.talking() && session.wardTalkingTo() == brann->id) {
                opened = true;
            } else if (session.talking()) {
                session.closeConversation();
            }
        }
    }
    REQUIRE(opened);

    // Open Wares -> two-column trade screen opens.
    const auto& topics = session.tavern().dialogue().topics();
    std::size_t waresIdx = topics.size();
    for (std::size_t i = 0; i < topics.size(); ++i) {
        if (topics[i].kind == sim::TopicKind::Wares) {
            waresIdx = i;
            break;
        }
    }
    REQUIRE(waresIdx < topics.size());
    session.chooseTopic(waresIdx);
    REQUIRE(session.tradeOpen());

    // Give enough coin, open haggle on lantern (row 0), bid reserve, strike!
    session.tavern().setPlayerCoin(50);
    const std::int32_t lanternIdx = session.tavern().items().indexOf("lantern");
    REQUIRE(lanternIdx >= 0);
    const std::int32_t stockBefore = session.tavern().shopStock().stockOf("branns", "lantern");
    const std::int32_t kitBefore = session.tavern().kit().count(lanternIdx);
    REQUIRE(session.tradeOpenHaggle());
    REQUIRE(session.haggling());
    const std::int32_t asking = session.tavern().dialogue().haggle().asking();
    const std::int32_t reserve = session.tavern().dialogue().haggle().reserve();
    REQUIRE(reserve < asking);
    session.adjustOffer(-(asking - reserve));
    session.makeOffer();
    CHECK_FALSE(session.haggling());
    CHECK(session.tavern().kit().count(lanternIdx) == kitBefore + 1);
    CHECK(session.tavern().shopStock().stockOf("branns", "lantern") == stockBefore - 1);
    CHECK(session.tavern().playerCoin() == 50 - reserve);
    session.closeConversation();

    // 3. Day-clock restock through Session::skipToHour across midnight:
    //    deplete lantern to 0, skip past midnight, verify automatic restock.
    while (session.tavern().shopStock().stockOf("branns", "lantern") > 0) {
        REQUIRE(session.tavern().shopStock().take("branns", "lantern", 1));
    }
    CHECK(session.tavern().shopStock().stockOf("branns", "lantern") == 0);
    const std::int64_t dayBefore = session.tavern().dayNumber();
    session.skipToHour(23);
    session.skipToHour(8);
    CHECK(session.tavern().dayNumber() > dayBefore);
    CHECK(session.tavern().shopStock().stockOf("branns", "lantern") >= 1);
}

TEST_CASE("PHASE 10: no haggle coin loop across attitude x Streetwise x guild x every stocked item") {
    const sim::ShopRaws shops = sim::ShopRaws::load(content::contentDir());
    const sim::ItemRegistry items = sim::ItemRegistry::load(content::contentDir());
    REQUIRE(shops.loaded());

    const sim::Attitude attitudes[] = {
        sim::Attitude::Hostile, sim::Attitude::Cold,   sim::Attitude::Neutral,
        sim::Attitude::Warm,    sim::Attitude::Friend, sim::Attitude::Kin,
    };
    const std::int32_t merchantSkills[] = {15, 22, 25, 40};
    const std::int32_t guilds[] = {-20, -1, 0, 15};

    for (const sim::ShopCounter& ctr : shops.counters()) {
        if (!ctr.buys()) {
            continue;
        }
        for (const std::string& itemId : ctr.sells) {
            const sim::ItemDef* def = items.find(itemId);
            REQUIRE(def != nullptr);
            for (const sim::Attitude att : attitudes) {
                for (const std::int32_t mSkill : merchantSkills) {
                    for (const std::int32_t guild : guilds) {
                        for (std::int32_t pSkill = 0; pSkill <= 100; pSkill += 5) {
                            const std::int32_t minBuy =
                                sim::counterMinBuyPrice(def->royals, att, pSkill, mSkill, guild);
                            const std::int32_t maxSell =
                                sim::counterMaxSellPrice(def->royals, att, pSkill, mSkill, guild);
                            const sim::SellQuote quote = sim::counterSellQuote(
                                def->royals, ctr.buysPercent, ctr.acceptsStolen, false, 0, att,
                                pSkill, mSkill, guild);
                            if (quote.refused()) {
                                continue;
                            }
                            if (minBuy > 1) {
                                REQUIRE(quote.offer < minBuy);
                                REQUIRE(maxSell < minBuy);
                            } else {
                                REQUIRE(quote.offer <= 1);
                                REQUIRE(maxSell <= 1);
                            }

                            sim::HaggleTerms sellTerms;
                            sellTerms.basePrice = quote.offer;
                            sellTerms.attitude = att;
                            sellTerms.playerSkill = pSkill;
                            sellTerms.merchantSkill = mSkill;
                            sellTerms.goods = sim::Goods::SellItem;
                            sellTerms.guildPercent = guild;
                            sellTerms.maxSellReserve = maxSell;

                            sim::Haggle sellHaggle;
                            sellHaggle.open(sellTerms);
                            if (minBuy > 1) {
                                REQUIRE(sellHaggle.reserve() < minBuy);
                            } else {
                                REQUIRE(sellHaggle.reserve() <= 1);
                            }
                        }
                    }
                }
            }
        }
    }
}

TEST_CASE("PHASE 10: failed item haggle grants no Streetwise XP and zero-coin haggle is refused") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.timeOfDay = 9 * 3600;
    render::Session session(cfg);

    // Find Brann at his counter.
    const sim::WardActor* brann = nullptr;
    for (int step = 0; step < 24 && brann == nullptr; ++step) {
        if (step > 0) {
            session.skipToHour((session.timeOfDay() / 3600 + 1) % 24);
            session.stepMany(sim::MoveInput{}, 1);
        }
        for (const sim::WardActor& actor : session.people().actors()) {
            if (actor.visible() && session.people().identity(actor.id).notableId == "brann" &&
                session.wardAtCounterNow(actor)) {
                brann = &actor;
                break;
            }
        }
    }
    REQUIRE(brann != nullptr);

    bool opened = false;
    for (std::int32_t oy = -2; oy <= 2 && !opened; ++oy) {
        for (std::int32_t ox = -2; ox <= 2 && !opened; ++ox) {
            const std::int32_t sx = brann->x + ox;
            const std::int32_t sy = brann->y + oy;
            if ((ox == 0 && oy == 0) || !session.tiles().standable(sx, sy, brann->band)) {
                continue;
            }
            session.placeBodyAt(sx, sy, brann->band);
            // Square on to him (north is 0, east 90): the talk key answers
            // a fifteen-degree cone, so a diagonal stand looks along the
            // diagonal.
            session.body().setYaw(facingToward(brann->x - sx, brann->y - sy));
            session.stepMany(sim::MoveInput{}, 1);
            session.interact();
            if (session.talking() && session.wardTalkingTo() == brann->id) {
                opened = true;
            } else if (session.talking()) {
                session.closeConversation();
            }
        }
    }
    REQUIRE(opened);

    session.openTrade(0);
    REQUIRE(session.tradeOpen());

    // With 0c, tradeOpenHaggle must refuse up front so the player cannot farm XP.
    session.tavern().setPlayerCoin(0);
    const std::int32_t usesBefore =
        session.tavern().dialogue().skills().find(sim::kHaggleSkill)->uses;
    CHECK_FALSE(session.tradeOpenHaggle());
    CHECK_FALSE(session.haggling());
    CHECK(session.tavern().dialogue().skills().find(sim::kHaggleSkill)->uses == usesBefore);

    // Even if openItemHaggle is invoked directly and struck, confirmItemHaggle(false)
    // discards the pending Streetwise XP and social deed.
    sim::DialogueDirector& talk = session.tavern().dialogue();
    const sim::Reply openRep = talk.openItemHaggle(true, "lantern", "LANTERN", 10);
    REQUIRE(openRep.haggling);
    const std::int32_t reserve = talk.haggle().reserve();
    const sim::Reply struck = talk.offerPrice(reserve);
    REQUIRE(struck.ok);
    CHECK(talk.skills().find(sim::kHaggleSkill)->uses == usesBefore);
    talk.confirmItemHaggle(false);
    CHECK(talk.skills().find(sim::kHaggleSkill)->uses == usesBefore);
}

TEST_CASE("PHASE 10: per-site restock slows daily=1 rows in a shortage while supplied sites restock daily") {
    const sim::ShopRaws shops = sim::ShopRaws::load(content::contentDir());
    sim::ShopLedger ledger;
    ledger.seed(shops);

    // Deplete a daily=1 row on ropewalk (boat_hook) and harls (maul).
    while (ledger.stockOf("ropewalk", "boat_hook") > 0) {
        REQUIRE(ledger.take("ropewalk", "boat_hook", 1));
    }
    while (ledger.stockOf("harls", "maul") > 0) {
        REQUIRE(ledger.take("harls", "maul", 1));
    }
    const std::vector<std::pair<std::string, std::int32_t>> supply = {
        {"ropewalk", 6},
        {"harls", 0},
    };
    // Day 1 (odd): ropewalk gets +1, harls (shortage, daily=1) gets 0.
    (void)ledger.restockForDay(1, supply, 1);
    CHECK(ledger.stockOf("ropewalk", "boat_hook") == 1);
    CHECK(ledger.stockOf("harls", "maul") == 0);
    // Day 2 (even): ropewalk gets +1 (now 2), harls gets +1 (half-rate even day).
    (void)ledger.restockForDay(2, supply, 1);
    CHECK(ledger.stockOf("ropewalk", "boat_hook") == 2);
    CHECK(ledger.stockOf("harls", "maul") == 1);
}

TEST_CASE("PHASE 10: seven-day stock and price determinism across twin Sessions") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.timeOfDay = 8 * 3600;
    render::Session a(cfg);
    render::Session b(cfg);
    a.tavern().setPlayerCoin(200);
    b.tavern().setPlayerCoin(200);

    const auto driveDay = [](render::Session& s, int dayIdx) {
        std::string line;
        // Buy one lantern at Brann's and one rope at Ropewalk each day.
        const std::int32_t lanternPrice =
            sim::counterBuyPrice(10, sim::Attitude::Neutral, 0, 25, 0);
        const std::int32_t ropePrice = sim::counterBuyPrice(6, sim::Attitude::Neutral, 0, 25, 0);
        (void)s.tavern().buyFromCounter("branns", "lantern", lanternPrice, line);
        (void)s.tavern().buyFromCounter("ropewalk", "rope", ropePrice, line);
        // Every other day, sell a lantern to Fenner's.
        if ((dayIdx % 2) == 0) {
            const sim::SellQuote q =
                sim::counterSellQuote(10, 45, true, false, 0, sim::Attitude::Neutral, 0, 40, 0);
            if (!q.refused()) {
                (void)s.tavern().sellToCounter("fenners", "lantern", q.offer, line);
            }
        }
        // Advance across midnight to trigger per-site restock.
        s.skipToHour(23);
        s.skipToHour(8);
    };

    for (int day = 1; day <= 7; ++day) {
        driveDay(a, day);
        driveDay(b, day);
        INFO("day " << day);
        CHECK(a.tavern().dayNumber() == b.tavern().dayNumber());
        CHECK(a.tavern().playerCoin() == b.tavern().playerCoin());
        CHECK(a.tavern().shopStock().encode() == b.tavern().shopStock().encode());
        CHECK(hashLedger(a.tavern().shopStock()) == hashLedger(b.tavern().shopStock()));
    }
}
