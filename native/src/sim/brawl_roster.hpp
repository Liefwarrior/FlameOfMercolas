// The Gull's brawl rules with the room taken out of them.
//
// Everything in here used to live inside Tavern, tangled up with the Tavern's
// own actors and tiles: the door's ladder (warned, ejected, barred), how much
// rope a house gives you before the bouncer walks over, who breaks and runs
// once steel is out, which way somebody steps when they stand back, and what
// the winner takes off you. The Tavern still asks every one of these here, so
// the twin baselines read the same numbers they always did -- and the Godot
// front end asks the same functions through gdext_nemesis.cpp, so a fight in a
// cell runs on the Gull's rules and not on a copy of them.
//
// BrawlRoster is the one bit of state: the brawlers, the door and the lethal
// latch for a room that isn't the Tavern (a Godot cell). The Tavern keeps its
// own members -- they're hashed, and moving them would move the hash.

#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

#include "granadad/sim/brawl.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/ward_actors.hpp"

namespace granadad::sim {

/// THE DOOR POLICY, one offence at a time. Welcome goes to being warned; a
/// second offence of any kind (or refusing to leave once warned) goes to being
/// thrown out; out and barred stay where they are. Tavern::reportOffence.
[[nodiscard]] Standing nextDoorStanding(Standing standing, Offence offence) noexcept;

/// How long the house lets you finish your drink once warned, in seconds:
/// the Watch's weight in the ward against the Skyrunners', a fifth of it, plus
/// eight if the Watch has given you its `grace`, less ten with a warrant out,
/// clamped to [kGraceSecondsFloor, kGraceSecondsCeiling]. With no Watch or no
/// Skyrunners on the books (`known` false) it's the plain kGraceSeconds.
[[nodiscard]] std::int32_t graceSeconds(bool known, std::int32_t watchInfluence,
                                        std::int32_t roofsInfluence, bool graceToken,
                                        bool warrant) noexcept;

/// Once steel is out, who breaks and runs: anybody bloodied who isn't vermin,
/// isn't a professional (bouncer or watch), doesn't mean to kill, and isn't in
/// a frenzy. Tavern::shouldRout.
[[nodiscard]] bool routsUnderLethal(bool vermin, bool professional, bool frenzied, Intent intent,
                                    std::int32_t hp, std::int32_t hpMax) noexcept;

/// The way somebody standing back from a lethal fight steps: directly away,
/// one sign per axis, east along the bar if they're stood right on top of it.
struct StepAway {
    std::int32_t x = 0;
    std::int32_t y = 0;
};
[[nodiscard]] StepAway standBackStep(std::int32_t dx, std::int32_t dy) noexcept;

/// What the winner actually gets out of your purse: what the book says he
/// takes, never more than you've got.
[[nodiscard]] std::int32_t defeatPurseTaken(std::int32_t playerCoin,
                                            std::int32_t bookTakes) noexcept;

/// What a struck body does on the street, by its type (ward_actors.cpp's
/// applyStreetBlow): a sailor, a thief or the Watch swings back; a shopkeeper
/// or the Flame's people cower; everybody else runs.
enum class StruckAnswer : std::uint8_t {
    Flee = 0,
    FightBack = 1,
    Cower = 2,
};
[[nodiscard]] StruckAnswer struckAnswer(WardType type) noexcept;

/// Which ward type a body with this job family reads as, for struckAnswer:
/// "maritime" a Sailor, "villain" a Thief, "watch" the Watch, "trade" a
/// Shopkeeper, "clergy" a Priest of the Flame, "wastrel" a Wastrel, anything
/// else a Serf. The prefix before the first dot is what's read, so
/// "villain.skyrunner" is a thief.
[[nodiscard]] WardType wardTypeForJob(std::string_view job) noexcept;

/// The intent a body brings to a fight it was pulled into: the Watch means to
/// kill (STREET SENSES leg (c)), a bouncer means to subdue, everybody else
/// means harm once they've been hit.
[[nodiscard]] Intent struckIntent(WardType type, bool bouncer) noexcept;

/// The brawl as a room that isn't the Tavern keeps it.
class BrawlRoster {
public:
    /// Pulled into the fight. Answers true the first time.
    bool join(std::int32_t id);
    void leave(std::int32_t id);
    [[nodiscard]] bool has(std::int32_t id) const noexcept;
    [[nodiscard]] const std::vector<std::int32_t>& brawlers() const noexcept { return brawlers_; }
    /// The fight's over: nobody's in it and the latch drops.
    void clear() noexcept;

    /// The fight's class this blow. Answers true on the edge -- the first blow
    /// it's Lethal -- which is when the crowd stands back.
    bool classify(FightClass now) noexcept;
    [[nodiscard]] bool lethal() const noexcept { return lethal_; }

    // --- the door -------------------------------------------------------------
    [[nodiscard]] Standing standing() const noexcept { return standing_; }
    [[nodiscard]] std::int32_t offences() const noexcept { return offences_; }
    [[nodiscard]] std::int32_t warnings() const noexcept { return warnings_; }
    [[nodiscard]] std::int32_t ejections() const noexcept { return ejections_; }
    void offence(Offence offence) noexcept;
    /// The bouncer's got close enough to say it. Being warned goes to warned
    /// with the clock started at `now` (seconds); answers the warning's number,
    /// which is the row of house.warning he says, or 0 if it wasn't the time.
    std::int32_t warn(std::int64_t now) noexcept;
    /// Once a second or so: warned and gone is welcome again; warned past
    /// `grace` seconds is thrown out; barred past kBarredSeconds is welcome.
    void tick(std::int64_t now, bool inside, std::int32_t grace) noexcept;
    /// Being thrown out and now outside: barred from `now`, the fight's over.
    void thrownOut(std::int64_t now) noexcept;
    /// Put down in here: whatever you were, you're being shown out.
    void floored() noexcept;
    [[nodiscard]] std::int64_t barredUntil() const noexcept { return barredUntil_; }

    /// Kept as a handful of ints: standing, offences, warnings, ejections,
    /// warned-at, barred-until. The brawlers aren't kept -- a fight doesn't
    /// survive a save.
    [[nodiscard]] std::vector<std::int64_t> keep() const;
    bool take(const std::vector<std::int64_t>& kept) noexcept;

private:
    std::vector<std::int32_t> brawlers_;
    bool lethal_ = false;
    Standing standing_ = Standing::Welcome;
    std::int32_t offences_ = 0;
    std::int32_t warnings_ = 0;
    std::int32_t ejections_ = 0;
    std::int64_t warnedAt_ = -1;
    std::int64_t barredUntil_ = -1;
};

}  // namespace granadad::sim
