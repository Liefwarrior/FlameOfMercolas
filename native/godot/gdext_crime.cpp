// The crimes (godot/game/crimes.gd): the sim's CrimeLedger, the one the
// tavern kept under DialogueDirector::noteCrime. Six acts, a tally each, the
// heat the Watch has heard under your own name, the paper past the warrant
// line, the loot that wants a fence, and a killing on the record. Everything
// the old build put on your own name goes on here, so the bench, the Watch and
// whatever else asks later all read the one ledger.
//
// What a face takes instead is the ring's (gdext_ring.cpp): the script asks
// whose name an act goes under first, and comes here with what's left.
//
// The ledger lives on the Sim, not in a Part, because more than this file
// reads it: the arrest, the hearing and the sentence (justice), a killing
// (the fight), the sack and the fence (goods).

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

bool actArg(const GDExtensionConstTypePtr* args, int i, sim::Crime& out) {
    const std::int64_t act = intArg(args, i);
    if (act < 0 || act >= static_cast<std::int64_t>(sim::kCrimeCount)) {
        return false;
    }
    out = static_cast<sim::Crime>(act);
    return true;
}

void heatRet(const Sim& s, GDExtensionTypePtr ret) {
    intsRet(ret, {s.crimes.heat(), s.crimes.warrant() ? 1 : 0});
}

// crime_note(act, witnessed) -> [tally, heat, warrant], or [] for an act that
// isn't one. `act` is crime.hpp's Crime. One act on the record: the tally goes
// up either way, and the heat only if somebody saw it -- the Watch keeps what
// it heard, not what happened (CrimeLedger::commit). The roofs' standing and
// the hands' skill that DialogueDirector::noteCrime also moved are the
// script's: it has the standings and the sheet.
void crimeNote(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::Crime act{};
    if (!actArg(args, 0, act)) {
        intsOut(ret, {});
        return;
    }
    s.crimes.commit(act, intArg(args, 1) != 0);
    intsRet(ret, {s.crimes.tally(act), s.crimes.heat(), s.crimes.warrant() ? 1 : 0});
}

// crime_heat(delta) -> [heat, warrant]
// Heat on your own name with no act on the list behind it: a blade not put
// away when you were told, a pick seen, a past the Watch remembers
// (Tavern::noteStreetAct's own-name half). 0 just reads it.
void crimeHeat(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t delta = smallArg(args, 0);
    if (delta != 0) {
        s.crimes.addHeat(delta);
    }
    heatRet(s, ret);
}

// crime_cool(second) -> [heat, warrant]
// The ward forgetting, on the run's clock in seconds: a point every
// kHeatCoolSeconds, the remainder still owed (CrimeLedger::cool).
void crimeCool(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.crimes.cool(intArg(args, 0));
    heatRet(s, ret);
}

// crime_murder(witnesses) -> [heat, warrant]
// A killing somebody saw (CrimeLedger::markMurderer): the warrant line's worth
// of heat in one go, and the next arrest is a rope hearing. The caller only
// calls it for a seen one -- an unseen killing is nothing the Watch heard.
void crimeMurder(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.crimes.markMurderer(std::max(1, smallArg(args, 0)));
    heatRet(s, ret);
}

// crime_quash() -> [heat, warrant]
// The paper torn up and the heat left where it is. The Watch's own `warrant`
// token is what buys it; the caller checks.
void crimeQuash(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    s.crimes.quashWarrant();
    heatRet(s, ret);
}

// crime_lie_low() -> [heat, warrant]
// Gone to ground: heat and paper both. The Skyrunners' `lair` token.
void crimeLieLow(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    s.crimes.lieLow();
    heatRet(s, ret);
}

// crime_tallies() -> the six tallies, in crime.hpp's order
void crimeTallies(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::int64_t> out;
    for (std::size_t i = 0; i < sim::kCrimeCount; ++i) {
        out.push_back(s.crimes.tally(static_cast<sim::Crime>(i)));
    }
    intsOut(ret, out);
}

// crimes() -> the ledger at a glance, in the order godot/game/crimes.gd's
// State enum names it. Add at the END.
void crimes(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const sim::CrimeLedger& c = s.crimes;
    intsRet(ret, {
                     c.heat(),                                        // 0
                     c.warrant() ? 1 : 0,                             // 1
                     c.crimesCommitted(),                             // 2
                     c.loot(),                                        // 3
                     c.murderer() ? 1 : 0,                            // 4
                     c.slewWitnesses(),                               // 5
                     c.arrests(),                                     // 6
                     static_cast<std::int64_t>(c.lastSentence()),     // 7, watch.hpp's Sentence
                     c.maimed() ? 1 : 0,                              // 8
                     c.condemned() ? 1 : 0,                           // 9
                     c.executed() ? 1 : 0,                            // 10
                     c.hearingPending() ? 1 : 0,                      // 11
                     c.hearings(),                                    // 12
                     c.daysServed(),                                  // 13
                     c.timesLaidLow(),                                // 14
                     c.balesRun(),                                    // 15
                     c.takePercent(),                                 // 16
                 });
}

// crime_loot(pieces) -> the loot after. Stolen things that aren't coin yet,
// put by for a fence. 0 just reads it.
void crimeLoot(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.crimes.takeLoot(std::max(0, smallArg(args, 0)));
    intRet(ret, s.crimes.loot());
}

// crime_sell_loot(pieces, rate) -> the coin. Up to `pieces` sold at `rate`
// percent of kLootValue a piece (fence_rate() says what a fence gives you).
void crimeSellLoot(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.crimes.sellLoot(std::max(0, smallArg(args, 0)), std::max(0, smallArg(args, 1))));
}

// fence_rate(rank, standing) -> what a fence pays you, as a percent of a
// piece's worth. Your rung on the roofs and what they think of you.
void fenceRate(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, sim::fenceRatePercent(smallArg(args, 0), smallArg(args, 1)));
}

// crime_rules() -> the ledger's numbers, in the order godot/game/crimes.gd's
// Rule enum names them. Add at the END.
void crimeRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::int64_t> out;
    for (std::size_t i = 0; i < sim::kCrimeCount; ++i) {
        out.push_back(sim::crimeHeat(static_cast<sim::Crime>(i)));      // 0-5, heat if seen
    }
    for (std::size_t i = 0; i < sim::kCrimeCount; ++i) {
        out.push_back(sim::crimeStanding(static_cast<sim::Crime>(i)));  // 6-11, the roofs' standing
    }
    out.push_back(sim::kHeatMax);           // 12
    out.push_back(sim::kWarrantAt);         // 13
    out.push_back(sim::kWarrantLapsesAt);   // 14
    out.push_back(sim::kHeatCoolSeconds);   // 15
    out.push_back(sim::kMurderHeat);        // 16
    out.push_back(sim::kLootValue);         // 17
    intsOut(ret, out);
}

// crimes_keep() -> the ledger's own save image (CrimeLedger::encode), a byte to
// a number.
void crimesKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.crimes.encode();
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// crimes_take(image) -> 1 if it took
// The image crimes_keep() gave, as bytes. Atomic, the sim's own decode: a bad
// one changes nothing. An empty one is a clean sheet.
void crimesTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    if (image.empty()) {
        s.crimes = sim::CrimeLedger{};
        intRet(ret, 1);
        return;
    }
    const std::vector<std::uint8_t> bytes(image.begin(), image.end());
    intRet(ret, sim::CrimeLedger::decode(bytes, s.crimes) ? 1 : 0);
}

[[maybe_unused]] const bool added = addMethods({
    {"crime_note", crimeNote, Type::Ints, {Type::Int, Type::Int}, {"act", "witnessed"}},
    {"crime_heat", crimeHeat, Type::Ints, {Type::Int}, {"delta"}},
    {"crime_cool", crimeCool, Type::Ints, {Type::Int}, {"second"}},
    {"crime_murder", crimeMurder, Type::Ints, {Type::Int}, {"witnesses"}},
    {"crime_quash", crimeQuash, Type::Ints, {}, {}},
    {"crime_lie_low", crimeLieLow, Type::Ints, {}, {}},
    {"crime_tallies", crimeTallies, Type::Ints, {}, {}},
    {"crimes", crimes, Type::Ints, {}, {}},
    {"crime_loot", crimeLoot, Type::Int, {Type::Int}, {"pieces"}},
    {"crime_sell_loot", crimeSellLoot, Type::Int, {Type::Int, Type::Int}, {"pieces", "rate"}},
    {"fence_rate", fenceRate, Type::Int, {Type::Int, Type::Int}, {"rank", "standing"}},
    {"crime_rules", crimeRules, Type::Ints, {}, {}},
    {"crimes_keep", crimesKeep, Type::Ints, {}, {}},
    {"crimes_take", crimesTake, Type::Int, {Type::Bytes}, {"image"}},
});

}  // namespace
}  // namespace granadad::gdext
