// The law (godot/game/justice.gd and godot/game/court_panel.gd): the Watch's
// glance, the arrest, the hearing at the Mission, the plea, the priest's
// weighing and the sentence -- the justice desk (sim/justice_desk.hpp) on the
// Sim's own crime ledger, the one gdext_crime.cpp keeps.
//
// The desk is what the old build's taproom did with the law, lifted out of it
// so nothing here needs a Tavern: the charge read off the ledger, the one draw
// an arrest costs, the impound, the hearing opened, the plea weighed, the
// terms off the purse and the record closed after the clock. What's the
// cell's -- the purse, the clock, the guilds, the body, where you're stood --
// stays the script's, and it hands the numbers in.
//
// Draws come off the sim's counter RNG under this file's own salt, keyed by
// what the script hands in (the run's seed, its tick, the watchman's key), so
// the same four numbers are the same answer every time.

#include "gdext_common.hpp"

#include "granadad/sim/contraband.hpp"
#include "granadad/sim/justice.hpp"
#include "granadad/sim/justice_desk.hpp"

namespace granadad::gdext {
namespace {

constexpr std::uint64_t kSalt = sim::system_salt("godot.justice");

std::uint64_t drawOf(const GDExtensionConstTypePtr* args, int seed, std::uint64_t key) {
    return sim::derive_draw(static_cast<std::uint64_t>(intArg(args, seed)),
                            static_cast<std::uint64_t>(intArg(args, seed + 1)), kSalt,
                            static_cast<std::uint64_t>(intArg(args, seed + 2)) ^ key, 0);
}

// The court's fixed words for the priest's terms, by number, so the script
// can name each line of the weighing without text crossing. Add at the END.
constexpr std::string_view kTerms[] = {
    sim::kTermFlame,     sim::kTermTongue,     sim::kTermDoor,       sim::kTermWard,
    sim::kTermTakenBefore, sim::kTermHeat,     sim::kTermBlood,      sim::kTermSawIt,
    sim::kTermRoofs,     sim::kTermSecondRung, sim::kTermRopeOnce,   sim::kTermConfessed,
    sim::kTermPriestIsAMan,
};

std::int64_t termIndex(std::string_view name) {
    for (std::size_t i = 0; i < std::size(kTerms); ++i) {
        if (kTerms[i] == name) {
            return static_cast<std::int64_t>(i);
        }
    }
    return -1;
}

bool pleaArg(const GDExtensionConstTypePtr* args, int i, sim::Plea& out) {
    const std::int64_t p = intArg(args, i);
    if (p < 1 || p > 3) {
        return false;
    }
    out = static_cast<sim::Plea>(p);
    return true;
}

// The weighing, flat: [heard, plea, weight, plea_term, scored, band, judgment,
// doubled, trains, terms...] where each term is three numbers -- its word
// (kTerms), its value and its count.
void answerRet(const sim::Arraignment& a, GDExtensionTypePtr ret) {
    std::vector<std::int64_t> out = {
        a.heard ? 1 : 0,
        static_cast<std::int64_t>(a.plea),
        a.weight,
        a.pleaTerm,
        a.scored,
        static_cast<std::int64_t>(a.band),
        static_cast<std::int64_t>(a.judgment),
        a.doubled ? 1 : 0,
        sim::pleaTrainsTongue(a) ? 1 : 0,
    };
    for (const sim::ArraignmentTerm& t : a.terms) {
        out.push_back(termIndex(t.name));
        out.push_back(t.value);
        out.push_back(t.count);
    }
    intsOut(ret, out);
}

// justice_rules() -> the law's numbers, in the order godot/game/justice.gd's
// Rule enum names them. Add at the END.
void justiceRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::kWatchLookSeconds,            // 0
                     sim::kWatchSightTiles,             // 1
                     sim::kRecognisePermille,           // 2
                     sim::kCondemnedRecognisePermille,  // 3
                     sim::kWatchClosingSeconds,         // 4
                     sim::kHeatAfterSentence,           // 5
                     sim::kJudgmentHoldSteps,           // 6
                     sim::kSparedLine,                  // 7
                     sim::kFinedLine,                   // 8
                     sim::kHeldLine,                    // 9
                     sim::kMercyLine,                   // 10
                     sim::kBoundDays,                   // 11
                     sim::kCommutedDays,                // 12
                     sim::kHoursPerNight,               // 13
                     sim::kMaimedTakePercent,           // 14
                     sim::kGraceSeconds,                // 15
                     sim::kWarrantAt,                   // 16
                     sim::kShortfallRoyalsPerDay,       // 17
                     sim::kShortfallDaysMax,            // 18
                 });
}

// watch_glance(seed, tick, key, streetwise, kit, frisked, guised, face_wanted)
//   -> [cause, noticed, recognised, notice_permille, recognise_permille]
// One look from a watchman (Tavern::tickWatch's idle glance): whether he finds
// the load on you -- your sack's illicit drams against his kit-keeping and
// your streetwise, if the face you're wearing is one that gets frisked -- and
// whether he puts a name to the face: the paper on the face that's up, or on
// you, or the rope passed on you. Two draws, his key salted the two ways the
// room salted them. `cause` is watch.hpp's WatchCause.
void watchGlance(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::Stash& sack = s.crimes.stash();
    const bool frisked = intArg(args, 5) != 0;
    const std::int32_t notice =
        frisked ? sim::noticePermille(sack.illicitWeight(), smallArg(args, 3), smallArg(args, 4))
                : 0;
    const bool noticed = frisked && sim::passes(drawOf(args, 0, 0x5741U), notice);
    const std::int32_t known = sim::recognisePermilleFor(
        intArg(args, 6) != 0, intArg(args, 7) != 0, s.crimes.condemned(), s.crimes.warrant());
    const bool recognised = known > 0 && sim::passes(drawOf(args, 0, 0x57415252U), known);
    const sim::WatchCause cause =
        sim::watchCause(recognised, noticed, frisked ? sack.illicitUnits() : 0);
    intsRet(ret, {static_cast<std::int64_t>(cause), noticed ? 1 : 0, recognised ? 1 : 0, notice,
                  known});
}

// watch_arrest(seed, tick, skyrunner, streetwise, temple, reputation, purse,
//              officer) -> [tier, opened, seized, fine, held_hours,
//              purse_after, bark_index, carried, heat, warrant], or [] if
//              there's nobody to take (hanged, or a hearing already open).
// THE WATCH TAKES YOU (the desk's takeIntoCustody), and the bench pierces any
// face first: whatever heat the Watch had on the face goes onto you and the
// face drops (`carried`). One draw, keyed by his name (the bridge carries
// eight arguments at most, so the key's worked out here). `tier` is watch.hpp's Sentence;
// with paper the hearing is open and nothing more is written till the plea.
void watchArrest(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    if (s.crimes.executed() || s.crimes.hearingPending()) {
        intsOut(ret, {});
        return;
    }
    std::int32_t carried = 0;
    if (s.persona.presented() != sim::Guise::None) {
        carried = s.persona.clearHeat(s.persona.presented());
        if (carried > 0) {
            s.crimes.addHeat(carried);
        }
        s.persona.breakIllusion();
    }
    sim::Accused accused;
    accused.skyrunner = intArg(args, 2) != 0;
    accused.streetwise = smallArg(args, 3);
    accused.templeStanding = smallArg(args, 4);
    accused.reputation = smallArg(args, 5);
    const std::string_view officer = textArg(args, 7);
    std::uint64_t key = 0xCBF29CE484222325ULL;   // FNV-1a over his name
    for (const char c : officer) {
        key = (key ^ static_cast<unsigned char>(c)) * 0x100000001B3ULL;
    }
    const std::uint64_t draw =
        sim::derive_draw(static_cast<std::uint64_t>(intArg(args, 0)),
                         static_cast<std::uint64_t>(intArg(args, 1)), kSalt, key ^ 0x41525245U, 0);
    const sim::CustodyTaken taken = sim::takeIntoCustody(
        s.crimes, accused, std::max(0, smallArg(args, 6)), draw, officer);
    intsRet(ret, {static_cast<std::int64_t>(taken.tier), taken.hearingOpened ? 1 : 0,
                  taken.unitsSeized, taken.fine, taken.heldHours, taken.purseAfter,
                  taken.barkIndex, carried, s.crimes.heat(), s.crimes.warrant() ? 1 : 0});
}

// hearing() -> the hearing on the ledger, in the order godot/game/justice.gd's
// Hearing enum names it (justice.hpp's HearingState and its ChargeSheet). Add
// at the END.
void hearing(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const sim::HearingState& h = s.crimes.hearing();
    const sim::ChargeSheet& c = h.sheet;
    std::vector<std::int64_t> out = {
        static_cast<std::int64_t>(h.stage),   // 0
        static_cast<std::int64_t>(c.tier),    // 1
        c.blood ? 1 : 0,                      // 2
        c.hasWorst ? static_cast<std::int64_t>(c.worst) : -1,   // 3
        c.heatAtArrest,                       // 4
        c.unitsSeized,                        // 5
        c.witnesses,                          // 6
        c.priors,                             // 7
        c.skyrunner ? 1 : 0,                  // 8
        c.secondRung ? 1 : 0,                 // 9
        c.condemnedBefore ? 1 : 0,            // 10
        c.commutedBefore ? 1 : 0,             // 11
        c.streetwise,                         // 12
        c.templeStanding,                     // 13
        c.reputation,                         // 14
        static_cast<std::int64_t>(h.plea),    // 15
        static_cast<std::int64_t>(h.judgment),   // 16
        static_cast<std::int64_t>(h.band),    // 17
        h.weight,                             // 18
        h.scored,                             // 19
        h.doubled ? 1 : 0,                    // 20
    };
    for (std::size_t i = 0; i < sim::kSheetCrimes; ++i) {
        out.push_back(c.since[i]);            // 21-26, the six acts since the last sentence
    }
    intsOut(ret, out);
}

// hearing_officer() -> who laid the paper, a byte to a number
void hearingOfficer(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::string& name = s.crimes.hearing().officer;
    intsOut(ret, std::vector<std::int64_t>(name.begin(), name.end()));
}

// weigh(plea) -> the weighing (see answerRet) of the open hearing's sheet on
// this plea, changing nothing: what the page reprints after the judgment, the
// same pure function the plea was scored with. [] for a plea the bench
// doesn't take.
void weigh(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::Plea plea{};
    if (!pleaArg(args, 0, plea)) {
        intsOut(ret, {});
        return;
    }
    answerRet(sim::weighArraignment(s.crimes.hearing().sheet, plea), ret);
}

// plead(plea) -> the weighing, written on the hearing. `plea` is justice.hpp's
// Plea: 1 I DID IT, 2 I DID NOT, 3 I HAVE NOTHING TO SAY. Refused (heard 0)
// with no hearing waiting on one. `trains`: the script's streetwise goes up
// for it, win or lose.
void plead(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::Plea plea{};
    if (!pleaArg(args, 0, plea)) {
        answerRet(sim::Arraignment{}, ret);
        return;
    }
    answerRet(sim::pleadAtBench(s.crimes, plea), ret);
}

void termsRet(const sim::SentenceTerms& t, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     t.served ? 1 : 0,                         // 0
                     static_cast<std::int64_t>(t.judgment),    // 1
                     static_cast<std::int64_t>(t.band),        // 2
                     t.doubled ? 1 : 0,                        // 3
                     t.fineAsked,                              // 4
                     t.finePaid,                               // 5
                     t.shortfall,                              // 6
                     t.shortfallDays,                          // 7
                     t.cellHours,                              // 8
                     t.bondDays,                               // 9
                     t.hours,                                  // 10
                     t.days,                                   // 11
                     t.hand ? 1 : 0,                           // 12
                     t.rope ? 1 : 0,                           // 13
                     t.releaseHere ? 1 : 0,                    // 14
                     t.templeDelta,                            // 15
                     t.roofsDelta,                             // 16
                     t.mends ? 1 : 0,                          // 17
                 });
}

// sentence_terms(purse) -> what serving the judgment costs out of this purse,
// in the order godot/game/justice.gd's Terms enum names it (justice.hpp's
// SentenceTerms). Changes nothing. served 0: nothing judged to serve.
void sentenceTermsOf(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    termsRet(sim::termsToServe(s.crimes, std::max(0, smallArg(args, 0))), ret);
}

// sentence_close(purse_before) -> the terms that were served (as
// sentence_terms), the ledger's half written: the prior, the hand, the blood
// served or the face remembered, the heat it leaves, or the rope. Called
// AFTER the script has taken the coin and moved the clock, with the purse as
// it was before the fine, so the days are the ones the terms promised.
void sentenceClose(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::SentenceTerms terms = sim::termsToServe(s.crimes, std::max(0, smallArg(args, 0)));
    sim::closeSentence(s.crimes, terms);
    termsRet(terms, ret);
}

// recognise_permille(guised, face_wanted) -> how readily one look knows you,
// in a thousand
void recognisePermille(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, sim::recognisePermilleFor(intArg(args, 0) != 0, intArg(args, 1) != 0,
                                          s.crimes.condemned(), s.crimes.warrant()));
}

// bouncer_grace(watch_influence, roofs_influence, grace_token) -> seconds a
// house gives you before it puts you out, with the paper on the ledger
void bouncerGrace(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, sim::bouncerGraceSeconds(smallArg(args, 0), smallArg(args, 1),
                                         intArg(args, 2) != 0, s.crimes.warrant()));
}

constexpr sim::Contraband kGoods[] = {sim::Contraband::Dust, sim::Contraband::Moonshine,
                                      sim::Contraband::Flower, sim::Contraband::Artifact};

// justice_stash() -> [illicit units, illicit drams, dust, moonshine, flower,
// artifact]. The ledger's sack as it stands: what the Watch's glance weighs
// and the arrest impounds.
void stashRet(const sim::Stash& sack, GDExtensionTypePtr ret) {
    std::vector<std::int64_t> out = {sack.illicitUnits(), sack.illicitWeight()};
    for (const sim::Contraband good : kGoods) {
        out.push_back(sack.count(good));
    }
    intsOut(ret, out);
}

void justiceStash(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    stashRet(s.crimes.stash(), ret);
}

// justice_sack(dust, moonshine, flower, artifact) -> as justice_stash. Sets the
// illicit four in the ledger's sack to these counts, for whoever holds the
// goods somewhere else and hands the Watch what's on you. Scalps are the
// ward's own bounty and stay as they are. Counts past the sack's room stop at
// its room.
void justiceSack(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::Stash& sack = s.crimes.stash();
    for (int i = 0; i < 4; ++i) {
        const std::int32_t have = sack.count(kGoods[i]);
        if (have > 0) {
            (void)sack.take(kGoods[i], have);
        }
    }
    for (int i = 0; i < 4; ++i) {
        const std::int32_t n = smallArg(args, i);
        if (n > 0) {
            (void)sack.add(kGoods[i], n);
        }
    }
    stashRet(sack, ret);
}

[[maybe_unused]] const bool added = addMethods({
    {"justice_rules", justiceRules, Type::Ints, {}, {}},
    {"watch_glance", watchGlance, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"seed", "tick", "key", "streetwise", "kit", "frisked", "guised", "face_wanted"}},
    {"watch_arrest", watchArrest, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Bytes},
     {"seed", "tick", "skyrunner", "streetwise", "temple", "reputation", "purse", "officer"}},
    {"hearing", hearing, Type::Ints, {}, {}},
    {"hearing_officer", hearingOfficer, Type::Ints, {}, {}},
    {"weigh", weigh, Type::Ints, {Type::Int}, {"plea"}},
    {"plead", plead, Type::Ints, {Type::Int}, {"plea"}},
    {"sentence_terms", sentenceTermsOf, Type::Ints, {Type::Int}, {"purse"}},
    {"sentence_close", sentenceClose, Type::Ints, {Type::Int}, {"purse_before"}},
    {"recognise_permille", recognisePermille, Type::Int, {Type::Int, Type::Int},
     {"guised", "face_wanted"}},
    {"bouncer_grace", bouncerGrace, Type::Int, {Type::Int, Type::Int, Type::Int},
     {"watch_influence", "roofs_influence", "grace_token"}},
    {"justice_stash", justiceStash, Type::Ints, {}, {}},
    {"justice_sack", justiceSack, Type::Ints, {Type::Int, Type::Int, Type::Int, Type::Int},
     {"dust", "moonshine", "flower", "artifact"}},
});

}  // namespace
}  // namespace granadad::gdext
