#pragma once

// WHAT YOU WERE BORN UNDER, AND WHERE YOU CAME FROM -- the run's own record of
// the two creation picks that outlive the creation screen.
//
// PHASE 15+ LANE C (the owner's ruling, 2026-12-10): race becomes a HOMELAND
// from the novel's peoples, and the birthsign becomes a CANON OMEN that grants
// one small VERB, never a stat bonus. The homeland's leanings are baked into
// the sheet at creation and are done; what has to LIVE is the omen's gift --
// a once-a-day act the sim performs at the one moment it applies -- and the
// homeland's id, so a save can say who you are.
//
// THE THREE GIFTS (content/raws/chargen/omens.json carries the words and the
// canon citations; this file carries the rules):
//
//   ECLIPSE        "NOBODY TELLS" -- once a day, the first witness to a crime
//                  keeps it to themselves: the act lands as unseen.
//   OFFERING NIGHT "SPARED" -- once a day, a blow that would kill you leaves
//                  you standing on one.
//   ALMIGHTY       "SECOND WIND" -- once a day, when your wind runs out, the
//                  world gives it back whole.
//
// A DAY IS THE ROOM'S OWN dayNumber() (Tavern), monotonic across midnight and
// across a night in a cell, so a gift spent at 23:59 is ready again at 00:00 --
// the calendar's day, not twenty-four hours from the spend.
//
// SIM STATE, AND THE IDENTITY RULE THAT KEEPS THE BASELINES STILL. A
// PlayerOrigin nobody set (every twin workload, every capture, both quick
// starts) is EMPTY: hashInto() is never called for it and no save section is
// written. Only a character made through the guided steps carries one, so the
// two twin hashes cannot move. The same shape as Persona's "hashInto writes
// nothing until active()".
//
// INTEGERS ONLY. No floats, no draw: a gift is a day number and a counter.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

/// Append-only. The ordinal is saved and hashed.
enum class Omen : std::uint8_t {
    None = 0,
    Eclipse = 1,
    OfferingNight = 2,
    Almighty = 3,
};

inline constexpr std::size_t kOmenCount = 4;

/// "eclipse" / "offering_night" / "almighty" -- the raws' own ids. Empty for
/// None.
[[nodiscard]] std::string_view omenId(Omen omen) noexcept;
/// std::nullopt for an id this build has no rule for.
[[nodiscard]] std::optional<Omen> omenFromId(std::string_view id) noexcept;

/// One omen's once-a-day gift. SIM STATE (see the file header).
class OmenGift {
public:
    OmenGift() = default;
    explicit OmenGift(Omen omen) noexcept : omen_(omen) {}

    [[nodiscard]] Omen omen() const noexcept { return omen_; }
    /// Ready on `day` when it has not been spent that day. None is never ready.
    [[nodiscard]] bool readyOn(std::int32_t day) const noexcept {
        return omen_ != Omen::None && lastDay_ != day;
    }
    /// Spends today's gift if `omen` is the one held and it is ready. True
    /// when it was spent -- the caller then performs the act.
    bool spend(Omen omen, std::int32_t day) noexcept;
    /// The day it was last spent, -1 for never.
    [[nodiscard]] std::int32_t lastDay() const noexcept { return lastDay_; }
    /// How many times it has ever been spent. The save row the casebook or a
    /// sheet can read; nothing mechanical reads it.
    [[nodiscard]] std::int32_t uses() const noexcept { return uses_; }

    [[nodiscard]] bool operator==(const OmenGift& other) const = default;

private:
    Omen omen_ = Omen::None;
    std::int32_t lastDay_ = -1;
    std::int32_t uses_ = 0;

    friend class PlayerOrigin;
};

/// The homeland id and the omen's gift, together -- the run's record of where
/// it came from. Held by the Tavern beside the sheet it was applied to.
class PlayerOrigin {
public:
    /// The creation seam's one call. An empty id and Omen::None leave this
    /// inactive, which is what a quick start hands it.
    void bestow(std::string homelandId, Omen omen);

    [[nodiscard]] bool active() const noexcept {
        return !homelandId_.empty() || gift_.omen() != Omen::None;
    }
    [[nodiscard]] const std::string& homelandId() const noexcept { return homelandId_; }
    [[nodiscard]] Omen omen() const noexcept { return gift_.omen(); }
    [[nodiscard]] const OmenGift& gift() const noexcept { return gift_; }
    [[nodiscard]] OmenGift& gift() noexcept { return gift_; }

    /// Folds the homeland id and the gift. Callers fold it ONLY when active()
    /// -- the identity rule in the file header.
    void hashInto(HashSink& sink) const;

    /// "BN" v1: homeland id, omen ordinal, last day, uses. Atomic: anything it
    /// does not recognise (a bad head, an omen ordinal past the enum, trailing
    /// bytes) answers false and leaves this untouched.
    void encodeSave(std::vector<std::uint8_t>& out) const;
    [[nodiscard]] bool decodeSave(std::span<const std::uint8_t> in);

    [[nodiscard]] bool operator==(const PlayerOrigin& other) const = default;

private:
    std::string homelandId_;
    OmenGift gift_;
};

}  // namespace granadad::sim
