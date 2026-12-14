// The counter: what you carry, your purse, and the ward's counters -- the
// sim's ItemRegistry, Kit and ShopLedger, and its own prices (shops.hpp,
// barter.hpp). Who the keeper is to you and how good either of you is at a
// haggle are the script's to pass in.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

const sim::ItemDef* itemAt(const Sim& s, std::int64_t index) {
    if (index < 0 || index > 1000000) {
        return nullptr;
    }
    return s.items.at(static_cast<std::int32_t>(index));
}

const sim::ShopCounter* counterAt(const Sim& s, std::int64_t index) {
    const std::vector<sim::ShopCounter>& counters = s.shops.counters();
    if (index < 0 || static_cast<std::size_t>(index) >= counters.size()) {
        return nullptr;
    }
    return &counters[static_cast<std::size_t>(index)];
}

sim::Attitude attitudeArg(const GDExtensionConstTypePtr* args, int i) {
    return static_cast<sim::Attitude>(
        std::clamp(smallArg(args, i), 0, static_cast<std::int32_t>(sim::Attitude::Kin)));
}

std::int32_t loadBudget(const Sim& s) {
    return sim::loadCapDrams(s.attributes.value(sim::AttributeId::Might));
}

std::int64_t indexOfCounter(const Sim& s, const sim::ShopCounter* counter) {
    return counter == nullptr ? -1 : static_cast<std::int64_t>(counter - s.shops.counters().data());
}

// Every unit of a counter's shelf is the ledger's. A counter the ledger has
// never heard of keeps an endless shelf, which is the tavern's rule too.
std::int32_t shelfStock(const Sim& s, const sim::ShopCounter& counter, std::string_view id) {
    if (s.ledger.counter(counter.id) == nullptr) {
        return 1;
    }
    return s.ledger.stockOf(counter.id, id);
}

// items_load(json) -> rows. content/raws/items/items.json, whole. A second
// call starts again, and empties the pack.
void itemsLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.items = sim::ItemRegistry::fromJson(textArg(args, 0));
    s.kit = sim::Kit(s.items.size());
    intRet(ret, static_cast<std::int64_t>(s.items.size()));
}

// items_add(json) -> rows. One of the other items_*.json files, laid after.
// What's in the pack stays where it is.
void itemsAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.items.appendJson(textArg(args, 0));
    s.kit.resize(s.items.size());
    intRet(ret, static_cast<std::int64_t>(s.items.size()));
}

// item_find(id) -> its row, or -1. Rows are the order the raws came in, less
// any the sim threw out, so ask by id.
void itemFind(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.items.indexOf(textArg(args, 0)));
}

// item(index) -> [drams, royals, slot, weapon, damage_lo, damage_hi, grip, dr,
//                 heat, fixed, contraband, uses, category], or [] past the end.
// slot, weapon, grip and category are items.hpp's and brawl.hpp's enums.
void itemRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ItemDef* def = itemAt(s, intArg(args, 0));
    if (def == nullptr) {
        intsOut(ret, {});
        return;
    }
    intsRet(ret, {def->drams, def->royals, static_cast<std::int64_t>(def->slot),
                  static_cast<std::int64_t>(def->weaponClass), def->damageLo, def->damageHi,
                  static_cast<std::int64_t>(def->grip), def->dr, def->heat, def->fixed ? 1 : 0,
                  def->contraband.empty() ? 0 : 1, static_cast<std::int64_t>(def->effects.size()),
                  static_cast<std::int64_t>(sim::itemCategory(*def))});
}

// pack() -> [index, count, stolen, worn] for every row you've got any of, in
// row order.
void pack(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::int64_t> out;
    for (std::size_t i = 0; i < s.kit.rows(); ++i) {
        const auto index = static_cast<std::int32_t>(i);
        const std::int32_t count = s.kit.count(index);
        if (count > 0) {
            out.insert(out.end(), {index, count, s.kit.stolen(index), s.kit.isWorn(index) ? 1 : 0});
        }
    }
    intsOut(ret, out);
}

// pack_give(index, units, stolen) -> [result, count]
//   0  it's in the pack
//   1  too much on you already: nothing went in (the load rule TAKE uses)
//   2  not a thing you can carry: no such row, a strongbox, a sack good
// `stolen` 1 marks what went in as somebody else's.
void packGive(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ItemDef* def = itemAt(s, intArg(args, 0));
    const std::int32_t units = std::max(0, smallArg(args, 1));
    if (def == nullptr || def->fixed || !def->contraband.empty() || units == 0) {
        intsRet(ret, {2, def == nullptr ? 0 : s.kit.count(static_cast<std::int32_t>(intArg(args, 0)))});
        return;
    }
    const auto index = static_cast<std::int32_t>(intArg(args, 0));
    const std::int32_t drams = def->drams * units;
    if (drams > 0 && s.kit.weight(s.items) + drams > loadBudget(s)) {
        intsRet(ret, {1, s.kit.count(index)});
        return;
    }
    s.kit.add(index, units);
    if (intArg(args, 2) != 0) {
        s.kit.markStolen(index, units);
    }
    intsRet(ret, {0, s.kit.count(index)});
}

// pack_drop(index, units) -> how many came out. Taken to nothing, it's off you too.
void packDrop(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    if (itemAt(s, intArg(args, 0)) == nullptr) {
        intRet(ret, 0);
        return;
    }
    intRet(ret, s.kit.take(static_cast<std::int32_t>(intArg(args, 0)),
                           std::max(0, smallArg(args, 1))));
}

// pack_wear(index) -> 1 if it's on. Whatever was in its slot comes off, and so does
// whatever the two-hand rule takes off.
void packWear(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    if (itemAt(s, intArg(args, 0)) == nullptr) {
        intRet(ret, 0);
        return;
    }
    intRet(ret, s.kit.wear(s.items, static_cast<std::int32_t>(intArg(args, 0))) ? 1 : 0);
}

// pack_bare(slot) -> the row that was in it, or -1
void packBare(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t slot = smallArg(args, 0);
    if (slot <= 0 || slot > static_cast<std::int32_t>(sim::kWornSlotCount)) {
        intRet(ret, -1);
        return;
    }
    const auto which = static_cast<sim::ItemSlot>(slot);
    const std::int32_t was = s.kit.worn(which);
    s.kit.bare(which);
    intRet(ret, was);
}

// pack_use(index, hp, hp_max) -> [result, hp_after, attribute, size, seconds, ...]
//   0  used: one unit's gone, hp_after is what it mended you to, and every held
//      tuning it lays follows as a triple (attributes.hpp's order, signed, room seconds)
//   1  you haven't got one
//   2  it has no use
//   3  you're well already and all it does is mend, so nothing's spent
// Tavern::useItem, line for line: a mend tops out at hp_max, a harm stops at the
// vitality floor. The tunings are the caller's to lay (game/craft.gd keeps them).
void packUse(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ItemDef* def = itemAt(s, intArg(args, 0));
    const std::int32_t hpMax = std::max(1, smallArg(args, 2));
    std::int32_t hp = std::clamp(smallArg(args, 1), 0, hpMax);
    if (def == nullptr || s.kit.count(static_cast<std::int32_t>(intArg(args, 0))) <= 0) {
        intsRet(ret, {1, hp});
        return;
    }
    if (def->effects.empty()) {
        intsRet(ret, {2, hp});
        return;
    }
    bool lands = false;
    for (const sim::ItemEffect& effect : def->effects) {
        lands = lands || effect.kind == sim::ItemEffectKind::Attribute || effect.magnitude < 0 || hp < hpMax;
    }
    if (!lands) {
        intsRet(ret, {3, hp});
        return;
    }
    s.kit.take(static_cast<std::int32_t>(intArg(args, 0)), 1);
    std::vector<std::int64_t> out{0, 0};
    for (const sim::ItemEffect& effect : def->effects) {
        if (effect.kind == sim::ItemEffectKind::Vitality) {
            hp = effect.magnitude > 0 ? std::min(hpMax, hp + effect.magnitude)
                                      : std::max(sim::kVitalityFloor, hp + effect.magnitude);
            continue;
        }
        out.insert(out.end(), {static_cast<std::int64_t>(effect.attribute), effect.magnitude, effect.seconds});
    }
    out[1] = hp;
    intsOut(ret, out);
}

// pack_load() -> [drams, budget, legs_q8, dr]. What's on you, what you can carry on
// the sheet as it stands, what that leaves your legs, and what your coat turns.
void packLoad(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::int32_t drams = s.kit.weight(s.items);
    const std::int32_t budget = loadBudget(s);
    intsRet(ret, {drams, budget, sim::loadSpeedScaleQ8(drams, budget), s.kit.wornDr(s.items)});
}

// purse(delta) -> what's in it after, or -1 and nothing moved if it won't
// cover the delta. purse(0) just looks.
void purse(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t delta = std::clamp<std::int64_t>(intArg(args, 0), -1000000000, 1000000000);
    const std::int64_t after = static_cast<std::int64_t>(s.coin) + delta;
    if (after < 0 || after > 1000000000) {
        intRet(ret, -1);
        return;
    }
    s.coin = static_cast<std::int32_t>(after);
    intRet(ret, s.coin);
}

// Every shelf row checked against what's loaded, the tavern's own test: a
// fixed thing, a sack good, a worthless one or an id the raws haven't got is
// dropped. Keepers aren't checked: the notables are the script's.
void pruneShelves(Sim& s) {
    s.shops.prune(
        [&s](const std::string& id) {
            const sim::ItemDef* def = s.items.find(id);
            return def != nullptr && !def->fixed && def->contraband.empty() && def->royals > 0;
        },
        [](const std::string&) { return true; });
    s.ledger.seed(s.shops);
}

// shops_load(json) -> counters. content/raws/shops/shops.json, whole. Load the
// items first: a shelf row the items don't have is dropped. Every shelf goes
// back to what the raws stock it with.
void shopsLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.shops = sim::ShopRaws::fromJson(textArg(args, 0));
    pruneShelves(s);
    intRet(ret, static_cast<std::int64_t>(s.shops.counters().size()));
}

// shops_add(json) -> counters. shops_extra.json, laid after: a counter or a
// keeper already in isn't touched. The shelves are stocked again.
void shopsAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.shops.appendJson(textArg(args, 0));
    pruneShelves(s);
    intRet(ret, static_cast<std::int64_t>(s.shops.counters().size()));
}

// shop_find(id) -> the counter, or -1
void shopFind(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, indexOfCounter(s, s.shops.find(textArg(args, 0))));
}

// shop_keeper(notable) -> the counter this notable keeps, or -1
void shopKeeper(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, indexOfCounter(s, s.shops.forKeeper(textArg(args, 0))));
}

// shelf(counter, attitude, haggle, keeper_haggle, guild_percent)
//   -> [item, stock, price, least] for each thing it sells
// price is what it's marked at to you, least as low as it'll go on a haggle.
// attitude is barks.hpp's (0 hostile .. 5 kin), the haggles are skill levels.
void shelf(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ShopCounter* counter = counterAt(s, intArg(args, 0));
    std::vector<std::int64_t> out;
    if (counter != nullptr) {
        const sim::Attitude attitude = attitudeArg(args, 1);
        for (const std::string& id : counter->sells) {
            const std::int32_t index = s.items.indexOf(id);
            const sim::ItemDef* def = s.items.at(index);
            if (def == nullptr) {
                continue;
            }
            out.insert(out.end(),
                       {index, shelfStock(s, *counter, id),
                        sim::counterBuyPrice(def->royals, attitude, smallArg(args, 2),
                                             smallArg(args, 3), smallArg(args, 4)),
                        sim::counterMinBuyPrice(def->royals, attitude, smallArg(args, 2),
                                                smallArg(args, 3), smallArg(args, 4))});
        }
    }
    intsOut(ret, out);
}

// pawn(counter, attitude, haggle, keeper_haggle, guild_percent, heat)
//   -> [item, count, stolen, check, offer, most] for each thing you could sell
// What a counter that buys would take off you: carried, not worn, worth
// something, not a sack good and not on its never list. check is shops.hpp's
// SaleCheck (1 won't touch stolen, 2 you're too hot, 3 taxed for the heat,
// 4 won't deal with you), offer what it says first, most as far as a haggle
// gets it. A counter that doesn't buy gives [].
void pawn(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ShopCounter* counter = counterAt(s, intArg(args, 0));
    std::vector<std::int64_t> out;
    if (counter != nullptr && counter->buys()) {
        const sim::Attitude attitude = attitudeArg(args, 1);
        for (std::size_t i = 0; i < s.kit.rows(); ++i) {
            const auto index = static_cast<std::int32_t>(i);
            const std::int32_t count = s.kit.count(index);
            const sim::ItemDef* def = s.items.at(index);
            if (count <= 0 || s.kit.isWorn(index) || def == nullptr || def->fixed ||
                !def->contraband.empty() || def->royals <= 0 ||
                std::find(counter->neverBuys.begin(), counter->neverBuys.end(), def->id) !=
                    counter->neverBuys.end()) {
                continue;
            }
            const bool stolen = s.kit.stolen(index) > 0;
            const sim::SellQuote quote = sim::counterSellQuote(
                def->royals, counter->buysPercent, counter->acceptsStolen, stolen,
                smallArg(args, 5), attitude, smallArg(args, 2), smallArg(args, 3),
                smallArg(args, 4));
            const std::int32_t most =
                quote.refused() ? 0
                                : std::max(quote.offer, sim::counterMaxSellPrice(
                                                            def->royals, attitude, smallArg(args, 2),
                                                            smallArg(args, 3), smallArg(args, 4)));
            out.insert(out.end(), {index, count, stolen ? 1 : 0,
                                   static_cast<std::int64_t>(quote.check),
                                   quote.refused() ? 0 : quote.offer, most});
        }
    }
    intsOut(ret, out);
}

// buy(counter, item, price) -> [result, purse]
//   0  it's yours: the coin's gone and the shelf's one down
//   1  out of stock
//   2  your purse won't cover it
//   3  too much on you already
//   4  not for sale here
// The price is the script's (shelf()'s, or a haggle's), the tavern's rule.
void buy(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ShopCounter* counter = counterAt(s, intArg(args, 0));
    const sim::ItemDef* def = itemAt(s, intArg(args, 1));
    const std::int32_t price = smallArg(args, 2);
    const auto answer = [&](std::int64_t result) { intsRet(ret, {result, s.coin}); };
    if (counter == nullptr || def == nullptr || price <= 0 ||
        std::find(counter->sells.begin(), counter->sells.end(), def->id) == counter->sells.end()) {
        answer(4);
        return;
    }
    if (shelfStock(s, *counter, def->id) <= 0) {
        answer(1);
        return;
    }
    if (s.coin < price) {
        answer(2);
        return;
    }
    if (def->drams > 0 && s.kit.weight(s.items) + def->drams > loadBudget(s)) {
        answer(3);
        return;
    }
    s.kit.add(static_cast<std::int32_t>(intArg(args, 1)), 1);
    s.coin -= price;
    if (s.ledger.counter(counter->id) != nullptr) {
        (void)s.ledger.take(counter->id, def->id, 1);
    }
    answer(0);
}

// sell(counter, item, price) -> [result, purse]
//   0  sold: the coin's yours and it's on their shelf
//   1  you're not carrying it
//   2  take it off first
//   3  they don't buy
void sell(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ShopCounter* counter = counterAt(s, intArg(args, 0));
    const sim::ItemDef* def = itemAt(s, intArg(args, 1));
    const std::int32_t price = smallArg(args, 2);
    const auto answer = [&](std::int64_t result) { intsRet(ret, {result, s.coin}); };
    if (counter == nullptr || !counter->buys() || price <= 0) {
        answer(3);
        return;
    }
    const auto index = static_cast<std::int32_t>(intArg(args, 1));
    if (def == nullptr || s.kit.count(index) <= 0) {
        answer(1);
        return;
    }
    if (s.kit.isWorn(index)) {
        answer(2);
        return;
    }
    if (s.kit.take(index, 1) != 1) {
        answer(1);
        return;
    }
    s.coin = static_cast<std::int32_t>(std::min<std::int64_t>(1000000000, s.coin + price));
    if (s.ledger.counter(counter->id) != nullptr) {
        s.ledger.put(counter->id, def->id, 1);
    }
    answer(0);
}

// haggle(buying, worth, most, attitude, haggle, keeper_haggle, guild_percent,
//        slider) -> [struck, price, reach, effort, at_nought, at_full]
// One deal on the slider (0..100): buying, `worth` is the thing's royals;
// selling, it's what they offered first and `most` is pawn()'s most. Not
// struck is "not that far": no price, nothing moves. effort is the haggle
// practice it earns (0 at their price, 1 fair, 2 hard). at_nought and at_full
// are the two ends of the slider in coin, so the screen can draw it.
void haggle(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::HaggleTerms terms;
    const bool buying = intArg(args, 0) != 0;
    terms.basePrice = std::max(1, smallArg(args, 1));
    terms.attitude = attitudeArg(args, 3);
    terms.playerSkill = smallArg(args, 4);
    terms.merchantSkill = smallArg(args, 5);
    terms.goods = buying ? sim::Goods::BuyItem : sim::Goods::SellItem;
    terms.guildPercent = smallArg(args, 6);
    if (!buying && smallArg(args, 2) > 0) {
        terms.maxSellReserve = smallArg(args, 2);
    }
    const sim::SlideVerdict verdict = sim::slideVerdict(terms, smallArg(args, 7));
    const sim::SlideGround ground = sim::slideGround(terms);
    intsRet(ret, {verdict.struck ? 1 : 0, verdict.struck ? verdict.price : 0, verdict.reach,
                  verdict.effort, ground.atZero, ground.atFull});
}

// restock(day, supply) -> units put back on shelves. Once a day; a day that's
// been done does nothing. `supply` is what the ward made that day.
void restock(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.ledger.restockForDay(intArg(args, 0), std::max(0, smallArg(args, 1))));
}

// pack_keep() -> the pack's save image, as bytes. Keyed by id, so a raws row
// added later doesn't move it.
void packKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.kit.encode(s.items);
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// pack_take(image) -> 1 if it took. The sim's own decode: one that names a
// thing the raws have lost is refused whole, and changes nothing.
void packTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    const std::vector<std::uint8_t> bytes(image.begin(), image.end());
    sim::Kit kit;
    if (!sim::Kit::decode(bytes, s.items, kit)) {
        intRet(ret, 0);
        return;
    }
    kit.resize(s.items.size());
    s.kit = std::move(kit);
    intRet(ret, 1);
}

// shelves_keep() -> every counter's shelf and the last day stocked, as bytes
void shelvesKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.ledger.encode();
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// shelves_take(image) -> 1 if it took
void shelvesTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    sim::ShopLedger ledger;
    if (!ledger.decode(reinterpret_cast<const std::uint8_t*>(image.data()), image.size())) {
        intRet(ret, 0);
        return;
    }
    s.ledger = std::move(ledger);
    intRet(ret, 1);
}

[[maybe_unused]] const bool added = addMethods({
    {"items_load", itemsLoad, Type::Int,
     {Type::Bytes},
     {"json"}},
    {"items_add", itemsAdd, Type::Int,
     {Type::Bytes},
     {"json"}},
    {"item_find", itemFind, Type::Int,
     {Type::Bytes},
     {"id"}},
    {"item", itemRow, Type::Ints,
     {Type::Int},
     {"index"}},
    {"pack", pack, Type::Ints,
     {},
     {}},
    {"pack_give", packGive, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"index", "units", "stolen"}},
    {"pack_drop", packDrop, Type::Int,
     {Type::Int, Type::Int},
     {"index", "units"}},
    {"pack_wear", packWear, Type::Int,
     {Type::Int},
     {"index"}},
    {"pack_bare", packBare, Type::Int,
     {Type::Int},
     {"slot"}},
    {"pack_use", packUse, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"index", "hp", "hp_max"}},
    {"pack_load", packLoad, Type::Ints,
     {},
     {}},
    {"purse", purse, Type::Int,
     {Type::Int},
     {"delta"}},
    {"shops_load", shopsLoad, Type::Int,
     {Type::Bytes},
     {"json"}},
    {"shops_add", shopsAdd, Type::Int,
     {Type::Bytes},
     {"json"}},
    {"shop_find", shopFind, Type::Int,
     {Type::Bytes},
     {"id"}},
    {"shop_keeper", shopKeeper, Type::Int,
     {Type::Bytes},
     {"notable"}},
    {"shelf", shelf, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"counter", "attitude", "haggle", "keeper_haggle", "guild_percent"}},
    {"pawn", pawn, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"counter", "attitude", "haggle", "keeper_haggle", "guild_percent", "heat"}},
    {"buy", buy, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"counter", "item", "price"}},
    {"sell", sell, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"counter", "item", "price"}},
    {"haggle", haggle, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"buying", "worth", "most", "attitude", "haggle", "keeper_haggle", "guild_percent", "slider"}},
    {"restock", restock, Type::Int,
     {Type::Int, Type::Int},
     {"day", "supply"}},
    {"pack_keep", packKeep, Type::Ints,
     {},
     {}},
    {"pack_take", packTake, Type::Int,
     {Type::Bytes},
     {"image"}},
    {"shelves_keep", shelvesKeep, Type::Ints,
     {},
     {}},
    {"shelves_take", shelvesTake, Type::Int,
     {Type::Bytes},
     {"image"}},
});

}  // namespace
}  // namespace granadad::gdext
