#pragma once

// The justice desk: what the Gull's taproom did with the law, lifted out of it.
//
// WHY THIS FILE. The arrest, the plea and the sentence were rules in three
// headers (watch.hpp, justice.hpp, crime.hpp) and GLUE in one class: Tavern's
// arrestPlayer, plead and serveSentence, tickWatch's choice of how hard a face
// is looked at, and graceSecondsForPlayer. The glue is what turns the rules
// into a thing that happens -- the charge read, the one draw spent, the sack
// emptied, the hearing opened, the plea weighed and the tongue trained, the
// terms worked out off the purse, the record closed after the clock, the end
// written at the drop. Living inside Tavern, none of it could be reached
// without a whole taproom around it, and the Godot front end has no taproom:
// it has cells, a crime ledger on the Sim and a purse.
//
// So the glue is here, Tavern-free. Every function takes the ledger and the
// numbers it reads, and nothing else; the room's own business -- its coin
// field, its clock, its actors, its bark tables, its contracts -- stays the
// caller's. Tavern calls these in the same order it always did its own lines,
// so the twin baselines see the same bytes; the Godot glue
// (native/godot/gdext_justice.cpp) calls the same functions on the Sim's
// ledger.
//
// NO FLOATS. NO UNORDERED CONTAINERS. NO DRAWS: the caller spends the one draw
// an arrest costs and hands it in, the way Tavern always spent it.

#include <cstdint>
#include <string_view>

#include "granadad/sim/crime.hpp"
#include "granadad/sim/justice.hpp"
#include "granadad/sim/watch.hpp"

namespace granadad::sim {

// ---------------------------------------------------------------------------
// the house's grace
// ---------------------------------------------------------------------------

/// Seconds between being warned and being handled. Long enough to finish a
/// drink and leave; short enough that "he warned me" is not a licence.
inline constexpr std::int32_t kGraceSeconds = 20;
/// What the ward's own balance of power can move that to. A house never gives
/// no rope at all and never gives all night -- see bouncerGraceSeconds().
inline constexpr std::int32_t kGraceSecondsFloor = 6;
inline constexpr std::int32_t kGraceSecondsCeiling = 40;
/// The Watch's `grace` rung: a house gives one of theirs longer.
inline constexpr std::int32_t kGraceTokenSeconds = 8;
/// And paper out takes this off it: a bouncer hears everything.
inline constexpr std::int32_t kGraceWarrantSeconds = 10;

/// How long a house lets this player finish their drink before putting them
/// out. The Watch's influence over the roofs', a fifth of a point a second,
/// the `grace` token, and paper out, clamped to the floor and the ceiling.
/// The caller that doesn't know both guilds hands back kGraceSeconds itself.
[[nodiscard]] std::int32_t bouncerGraceSeconds(std::int32_t watchInfluence,
                                               std::int32_t roofsInfluence, bool graceToken,
                                               bool warrant) noexcept;

// ---------------------------------------------------------------------------
// the Watch's glance
// ---------------------------------------------------------------------------

/// The chance in a thousand that one look puts a name to the face in front of
/// the watchman. Under another face (the ring) it is that face's paper that
/// counts and nothing else; under your own, a condemned man is known whether
/// or not there is paper (kCondemnedRecognisePermille) and a wanted one at
/// kRecognisePermille. Nothing on you, nothing to know.
[[nodiscard]] std::int32_t recognisePermilleFor(bool guised, bool faceWanted, bool condemned,
                                                bool warrant) noexcept;

// ---------------------------------------------------------------------------
// the arrest
// ---------------------------------------------------------------------------

/// The accused as the bench reads them at the arrest, draw-free: on the roofs'
/// roll or not, the tongue (streetwise), what was given at the Mission's door
/// (temple standing) and what the ward thinks of them (reputation).
struct Accused {
    bool skyrunner = false;
    std::int32_t streetwise = 0;
    std::int32_t templeStanding = 0;
    std::int32_t reputation = 0;
};

/// What taking somebody in came to.
struct CustodyTaken {
    /// What the paper asked for. Fined is the door's search and nothing else.
    Sentence tier = Sentence::None;
    /// Taken with paper: the hearing is open on the ledger and the bench waits.
    bool hearingOpened = false;
    /// Units of the sack into the impound.
    std::int32_t unitsSeized = 0;
    /// The search's fine, taken now, never more than the purse. 0 with paper:
    /// the fine is the court's.
    std::int32_t fine = 0;
    /// The ladder's hours, the search's fast path only (it is 0 there today).
    std::int32_t heldHours = 0;
    /// The purse after.
    std::int32_t purseAfter = 0;
    /// The officer's table for what he says as he takes you: watch.fined for
    /// the door, watch.held / watch.maimed / watch.condemned for the walk to
    /// the bench.
    std::string_view barkTable;
    /// And which row of it: the arrests on record plus the units seized, after.
    std::int32_t barkIndex = 0;
};

/// The charge sheet off the ledger for this accused. Draw-free and const.
[[nodiscard]] ChargeSheet chargeOf(const CrimeLedger& crimes, const Accused& accused);

/// THE WATCH TAKES YOU. The charge read off the ledger; with no paper, the
/// shipped search at the door (the sack to the impound, the fine out of the
/// purse, out); with paper, the impound and then the Mission -- the hearing
/// opened on the sheet, the seizure, the arrest's ONE draw and the officer
/// who laid it, and nothing else written yet. `draw` is the one the caller
/// spent for it, at the stream position it always spent it.
CustodyTaken takeIntoCustody(CrimeLedger& crimes, const Accused& accused, std::int32_t purse,
                             std::uint64_t draw, std::string_view officer);

/// The officer's table for a tier. watch.fined for anything without paper.
[[nodiscard]] std::string_view arrestBarkTable(Sentence tier) noexcept;

// ---------------------------------------------------------------------------
// the plea
// ---------------------------------------------------------------------------

/// THE PLEA at the open hearing. Refused -- `heard` false, nothing written --
/// when no hearing is waiting on one.
Arraignment pleadAtBench(CrimeLedger& crimes, Plea plea);

/// A plea is a haggle with your neck on the table: a heard plea other than I
/// HAVE NOTHING TO SAY trains streetwise, win or lose. The caller has the
/// skills.
[[nodiscard]] bool pleaTrainsTongue(const Arraignment& answer) noexcept;

// ---------------------------------------------------------------------------
// the sentence
// ---------------------------------------------------------------------------

/// What serving the judged hearing would cost out of this purse. `served`
/// false -- nothing to serve -- with no judgment on the hearing or a man
/// already hanged.
[[nodiscard]] SentenceTerms termsToServe(const CrimeLedger& crimes, std::int32_t purse) noexcept;

/// The ledger's half of serving it, AFTER the caller's coin and clock: the
/// record (CrimeLedger::sentence) with the days the terms cost, or the rope.
void closeSentence(CrimeLedger& crimes, const SentenceTerms& terms);

/// The end of the run at the drop: the post, the ward as the killer, the
/// reason -- the man the blood was for, or the roofs' second rung when there
/// is no name -- and the day and the clock face.
[[nodiscard]] RunEnd ropeEnd(const HearingState& hearing, std::string_view slain,
                             std::int32_t day, std::int32_t secondOfDay);

}  // namespace granadad::sim
