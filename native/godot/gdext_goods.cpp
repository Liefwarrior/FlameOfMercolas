// The goods nobody puts on a counter (godot/game/contraband.gd): the sack and
// the bale on your shoulder, both the crime ledger's own (crime.hpp's Stash
// and takeBale/deliverBale), so they go into a save with the ledger and the
// Watch finds the same sack the bench reads. The five kinds and every number
// on them are contraband.hpp's; nothing's counted on the script's side.
//
// A good is contraband.hpp's Contraband by its number: 0 scalp, 1 dust,
// 2 moonshine, 3 flower, 4 artifact.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

bool goodArg(const GDExtensionConstTypePtr* args, int i, sim::Contraband& out) {
    const std::int64_t g = intArg(args, i);
    if (g < 0 || g >= static_cast<std::int64_t>(sim::kContrabandCount)) {
        return false;
    }
    out = static_cast<sim::Contraband>(g);
    return true;
}

// goods_rules() -> the numbers, in the order game/contraband.gd's Rule enum
// names them. Five to a good first, in the goods' own order: [value, heat,
// drams, legal, wants the Flame's mark]. Then the sack's size and the bale's,
// and the box's and the lock's that a burglary reads. Add at the END.
void goodsRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::int64_t> out;
    for (std::size_t i = 0; i < sim::kContrabandCount; ++i) {
        const auto g = static_cast<sim::Contraband>(i);
        out.push_back(sim::contrabandValue(g));
        out.push_back(sim::contrabandHeat(g));
        out.push_back(sim::contrabandWeight(g));
        out.push_back(sim::contrabandLegal(g) ? 1 : 0);
        out.push_back(sim::contrabandNeedsSanction(g) ? 1 : 0);
    }
    out.push_back(sim::kStashDrams);            // 25
    out.push_back(sim::kStashUnits);            // 26
    out.push_back(sim::kBalePay);               // 27
    out.push_back(sim::kBaleUnits);             // 28
    out.push_back(sim::kBalesPerNight);         // 29
    out.push_back(sim::kStrongboxCoin);         // 30
    out.push_back(sim::kLiftPieces);            // 31
    out.push_back(sim::kProbeNoise);            // 32
    out.push_back(sim::kBreakNoise);            // 33
    out.push_back(sim::kForceNoise);            // 34
    out.push_back(sim::kForcedYieldPercent);    // 35
    intsOut(ret, out);
}

// sack() -> [scalp, dust, moonshine, flower, artifact, units, drams,
//            illicit_units, illicit_drams, heat_if_searched, drams_free]
// What's in it, and what a watchman would make of it if he looked.
void sack(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const sim::Stash& st = s.crimes.stash();
    std::vector<std::int64_t> out;
    for (std::size_t i = 0; i < sim::kContrabandCount; ++i) {
        out.push_back(st.count(static_cast<sim::Contraband>(i)));
    }
    out.push_back(st.units());
    out.push_back(st.weight());
    out.push_back(st.illicitUnits());
    out.push_back(st.illicitWeight());
    out.push_back(st.heatIfSearched());
    out.push_back(st.roomLeft());
    intsOut(ret, out);
}

// sack_add(good, units) -> how many went in. A sack has a size, and what
// didn't fit is still wherever it was.
void sackAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::Contraband g{};
    if (!goodArg(args, 0, g)) {
        intRet(ret, 0);
        return;
    }
    intRet(ret, s.crimes.stash().add(g, std::max(0, smallArg(args, 1))));
}

// sack_take(good, units) -> how many came out (no more than was there).
void sackTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::Contraband g{};
    if (!goodArg(args, 0, g)) {
        intRet(ret, 0);
        return;
    }
    intRet(ret, s.crimes.stash().take(g, std::max(0, smallArg(args, 1))));
}

void baleRet(const Sim& s, GDExtensionTypePtr ret) {
    const sim::CrimeLedger& c = s.crimes;
    intsRet(ret, {c.carryingBale() ? 1 : 0, static_cast<std::int64_t>(c.baleGood()), c.baleUnits(),
                  c.balesRun()});
}

// bale() -> [carrying, good, units, bales_run]
void bale(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    baleRet(s, ret);
}

// bale_take(good, units) -> bale(). On your shoulder, if it wasn't already
// (the snug's count is the caller's: which bale is which is the boat's).
void baleTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::Contraband g{};
    if (!s.crimes.carryingBale() && goodArg(args, 0, g)) {
        s.crimes.takeBale(g, std::max(0, smallArg(args, 1)));
    }
    baleRet(s, ret);
}

// bale_drop() -> bale(). Put back down where it came from.
void baleDrop(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    s.crimes.dropBale();
    baleRet(s, ret);
}

// bale_deliver(own_buyer) -> the pay. Out of the house with it: the boat's
// own buyer takes it at the door for the runner's fee, or (somebody else's
// job) it comes off your shoulder into your sack and the job's what pays.
void baleDeliver(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.crimes.deliverBale(intArg(args, 0) != 0));
}

[[maybe_unused]] const bool added = addMethods({
    {"goods_rules", goodsRules, Type::Ints, {}, {}},
    {"sack", sack, Type::Ints, {}, {}},
    {"sack_add", sackAdd, Type::Int, {Type::Int, Type::Int}, {"good", "units"}},
    {"sack_take", sackTake, Type::Int, {Type::Int, Type::Int}, {"good", "units"}},
    {"bale", bale, Type::Ints, {}, {}},
    {"bale_take", baleTake, Type::Ints, {Type::Int, Type::Int}, {"good", "units"}},
    {"bale_drop", baleDrop, Type::Ints, {}, {}},
    {"bale_deliver", baleDeliver, Type::Int, {Type::Int}, {"own_buyer"}},
});

}  // namespace
}  // namespace granadad::gdext
