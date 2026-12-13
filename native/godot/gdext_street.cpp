// The street's purses (street_economy.hpp, godot/game/ward.gd): everybody the
// cells have put in front of you, fed or not, flush or not, and where they
// sleep.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

// street_load(json) -> the houses it read, or -1 if it isn't the raws. Forgets
// everybody: load first, then join, then street_restore a save over it.
void streetLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.street.load(textArg(args, 0)) ? static_cast<std::int64_t>(s.street.houses().size()) : -1);
}

// street_join(key, job, coin, who) -> the body's index. Once a key.
void streetJoin(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string key(textArg(args, 0));
    const std::string job(textArg(args, 1));
    intRet(ret, s.street.join(key, job, std::max(0, smallArg(args, 2)), textArg(args, 3)));
}

// street_hours(from, hours) -> street_ledger() after them
void streetLedger(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret);

void streetHours(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.street.hours(smallArg(args, 0), smallArg(args, 1));
    streetLedger(s, args, ret);
}

// street_body(key) -> [index, coin, belly, dry, tired, doing, where, job, keeps], or []
// for a key that's never joined. `keeps` is 1 if they keep a house.
void streetBody(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = s.street.find(textArg(args, 0));
    if (i < 0) {
        intsRet(ret, std::vector<std::int64_t>{});
        return;
    }
    const sim::StreetBody& b = s.street.bodies()[static_cast<std::size_t>(i)];
    intsRet(ret, {i, b.coin, b.belly, b.dry, b.tired, static_cast<std::int64_t>(b.doing), b.where, b.job,
                  s.street.keepsAny(i) ? 1 : 0});
}

// street_house(i) -> [kind, price, left, daily, till, keeper body or -1], or [] past the end
void streetHouse(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t i = intArg(args, 0);
    if (i < 0 || static_cast<std::size_t>(i) >= s.street.houses().size()) {
        intsRet(ret, std::vector<std::int64_t>{});
        return;
    }
    const sim::StreetHouse& h = s.street.houses()[static_cast<std::size_t>(i)];
    intsRet(ret, {static_cast<std::int64_t>(h.kind), h.price, h.left, h.daily, h.till,
                  s.street.keeperOf(static_cast<std::int32_t>(i))});
}

// street_take(key, coin) -> what they had of it (a hand in the coat)
void streetTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.street.take(s.street.find(textArg(args, 0)), smallArg(args, 1)));
}

// street_pay(key, coin) -> coin paid, or 0 for a key that's never joined (across a counter)
void streetPay(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = s.street.find(textArg(args, 0));
    const std::int32_t coin = std::max(0, smallArg(args, 1));
    if (i < 0) {
        intRet(ret, 0);
        return;
    }
    s.street.pay(i, coin);
    intRet(ret, coin);
}

// street_ledger() -> [minted, sunk, held, meals, ales, beds let, nights rough,
// hours hungry, coins begged, bodies]
void streetLedger(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const sim::StreetLedger& l = s.street.ledger();
    intsRet(ret, {l.minted, l.sunk, s.street.held(), l.meals, l.ales, l.bedsLet, l.rough, l.hungry, l.begged,
                  static_cast<std::int64_t>(s.street.bodies().size())});
}

// street_keep() -> the street's save image, as bytes
void streetKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.street.encode();
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// street_restore(image) -> 1 if it took. Refused whole, nothing changed, if not.
void streetRestore(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    intRet(ret, s.street.decode(reinterpret_cast<const std::uint8_t*>(image.data()), image.size()) ? 1 : 0);
}

[[maybe_unused]] const bool added = addMethods({
    {"street_load", streetLoad, Type::Int, {Type::Bytes}, {"json"}},
    {"street_join", streetJoin, Type::Int, {Type::Bytes, Type::Bytes, Type::Int, Type::Bytes},
     {"key", "job", "coin", "who"}},
    {"street_hours", streetHours, Type::Ints, {Type::Int, Type::Int}, {"from", "hours"}},
    {"street_body", streetBody, Type::Ints, {Type::Bytes}, {"key"}},
    {"street_house", streetHouse, Type::Ints, {Type::Int}, {"i"}},
    {"street_take", streetTake, Type::Int, {Type::Bytes, Type::Int}, {"key", "coin"}},
    {"street_pay", streetPay, Type::Int, {Type::Bytes, Type::Int}, {"key", "coin"}},
    {"street_ledger", streetLedger, Type::Ints, {}, {}},
    {"street_keep", streetKeep, Type::Ints, {}, {}},
    {"street_restore", streetRestore, Type::Int, {Type::Bytes}, {"image"}},
});

}  // namespace
}  // namespace granadad::gdext
