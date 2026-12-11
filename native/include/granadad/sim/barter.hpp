#pragma once

// Haggling, as a conversation.
//
// The Ardenfall reference lands here: a price is not a number attached to an
// item, it is an ARGUMENT between two people who each know what the thing is
// worth and disagree about who should eat the difference. So a haggle has
// rounds, the merchant concedes ground grudgingly, and they run out of patience
// if you keep grinding.
//
// Two things move the numbers, and only two:
//
//   RELATIONSHIP  what they think of you, straight off the SocialLedger. A
//                 hostile shopkeeper opens forty-five percent over the odds; a
//                 friend opens under them. This is the whole reason the social
//                 layer exists in the same sprint.
//   SKILL         STREETWISE, on both sides. The gap between your streetwise
//                 and theirs moves the opening price and how far they can be
//                 pushed. A master haggler grinds a novice; a novice does not
//                 grind Master Venn.
//
// This is NOT the investigation. DOCKS-GAZETTEER section 5.3 is binding on
// that: "the investigation is never persuasion... no dialogue-skill checks
// exist." No topic in a conversation is ever gated by a roll. Trade is the one
// place a skill decides an outcome, because trade is the one place both parties
// are openly trying to get the better of each other.
//
// NO FLOATS and NO RANDOM DRAWS. Every number below is integer arithmetic on
// the inputs, so the same offer at the same standing with the same skill
// settles at the same price on every machine and in both runs of the twin-run
// gate.

#include <cstdint>
#include <vector>
#include <span>
#include <string_view>

#include "granadad/sim/barks.hpp"
#include "granadad/sim/social.hpp"
#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

/// What is on the counter. The Gull sells two things; Phase 10 extends the
/// same haggle state machine to shop buys and sales (append-only).
enum class Goods : std::uint8_t {
    Drink = 0,
    Room = 1,
    BuyItem = 2,
    SellItem = 3,
};

[[nodiscard]] std::string_view goodsName(Goods goods) noexcept;

/// Everything the price depends on. Assembled by the caller from the ledger and
/// the skill tracks, so the arithmetic below has no idea where they came from
/// and can be tested on its own.
struct HaggleTerms {
    /// What the thing is actually worth. kDrinkPrice, kRoomPrice.
    std::int32_t basePrice = 1;
    Attitude attitude = Attitude::Neutral;
    std::int32_t playerSkill = 0;
    std::int32_t merchantSkill = 0;
    Goods goods = Goods::Drink;
    /// S4: what the GUILD behind the counter is worth to this buyer, in whole
    /// percent. Negative is the member's rate; positive is a strong faction
    /// pricing a stranger up. Assembled by the caller out of the faction ledger
    /// -- see guildPricePercent -- so this file still has no idea what a guild
    /// is and can still be tested with nothing loaded.
    std::int32_t guildPercent = 0;
    /// Phase 10: optional hard ceiling on `reserve_` when `goods == SellItem`
    /// (set to `counterMaxSellPrice(...)`, strictly below the counter's own
    /// buy reserve so haggling both sides can never open a coin loop). 0 = none.
    std::int32_t maxSellReserve = 0;
};

/// How far the standing alone moves the price, in whole percent.
[[nodiscard]] std::int32_t attitudePercent(Attitude attitude) noexcept;
/// How far the streetwise gap moves it, in whole percent. Clamped, so no amount
/// of skill turns a purchase into a gift.
[[nodiscard]] std::int32_t skillPercent(std::int32_t playerSkill,
                                        std::int32_t merchantSkill) noexcept;
/// What they open at.
[[nodiscard]] std::int32_t askingPrice(const HaggleTerms& terms) noexcept;
/// The least they will take, ever, in this conversation. Never below a floor
/// share of what the goods are worth: a shopkeeper does not sell at a loss
/// because you were charming.
[[nodiscard]] std::int32_t reservePrice(const HaggleTerms& terms) noexcept;

/// How many rounds of being ground down a merchant will sit through.
inline constexpr std::int32_t kHagglePatience = 3;
/// The share of what the goods are worth that reserve can never go below.
inline constexpr std::int32_t kReserveFloorPercent = 35;

// ---------------------------------------------------------------------------
// PHASE 15+ (LANE T): THE BARTER SCREEN'S HAGGLE SLIDER
// ---------------------------------------------------------------------------
//
// The rounds-and-patience argument above stays the Gull's (a mug, a bed). The
// barter screen haggles with a SLIDER instead: 0..100 is how much of the
// keeper's haggle ground the player claims, and the keeper's REACH -- how
// much of it they'll give up without a word -- comes from two things and only
// two, the same two the argument reads: what they think of you (the attitude
// band off the SocialLedger) and the Streetwise gap.
//
// THE GROUND IS THE ARGUMENT'S OWN GROUND, so the two can never disagree about
// what a thing is worth: a buy slides from askingPrice() down to reservePrice()
// (never below it, so the shop's no-loss floor and the coin-loop guard hold);
// a sale slides from the opening offer up to the same cap Haggle::open()
// computes (never above `maxSellReserve`, which sits strictly below the
// counter's own buy reserve -- buy low, sell high still cannot mint coin).
//
// NO DICE. Inside the reach the deal is struck at exactly the slid price;
// past it there is no deal and nothing moves. The DEED is what pushing costs:
// taking the price is PaidAsking, up to half the reach is HaggledFair, past
// half is HaggledHard -- the ledger rows the argument already writes, so
// disposition moves through deeds and nothing else (owner ruling 7).

/// The slider's full travel, in whole percent of the keeper's haggle ground.
inline constexpr std::int32_t kHaggleSlideMax = 100;

/// How much of the haggle ground this attitude band gives up on its own, in
/// whole percent of the slider. A hostile keeper won't move at all.
[[nodiscard]] std::int32_t attitudeReachPercent(Attitude attitude) noexcept;
/// How far the Streetwise gap moves the reach, in whole percent: half the gap,
/// clamped to -30..+20 so no skill opens the whole slider on its own.
[[nodiscard]] std::int32_t skillReachPercent(std::int32_t playerSkill,
                                             std::int32_t merchantSkill) noexcept;
/// The keeper's reach, 0..kHaggleSlideMax: attitude plus Streetwise, clamped.
[[nodiscard]] std::int32_t haggleReach(const HaggleTerms& terms) noexcept;

/// Where the slider starts and ends, in coin. For a buy `atZero` is the asking
/// price and `atFull` the reserve (atFull <= atZero); for a sale `atZero` is
/// the opening offer and `atFull` the most they'd ever pay (atFull >= atZero).
struct SlideGround {
    std::int32_t atZero = 0;
    std::int32_t atFull = 0;
};
[[nodiscard]] SlideGround slideGround(const HaggleTerms& terms) noexcept;

/// The price at slider position `slider` (clamped 0..kHaggleSlideMax). Rounded
/// to nearest, askingPrice's own rule; it never leaves the ground.
[[nodiscard]] std::int32_t slidPrice(const HaggleTerms& terms, std::int32_t slider) noexcept;

/// What a slider deal comes to. `struck` false is "not that far" -- no price,
/// no deed, nothing moved.
struct SlideVerdict {
    bool struck = false;
    std::int32_t slider = 0;
    std::int32_t reach = 0;
    std::int32_t price = 0;
    Deed deed = Deed::Spoke;
    /// Streetwise practice the deal earns: 0 at the asking price, 1 fair, 2 hard.
    std::int32_t effort = 0;
};
[[nodiscard]] SlideVerdict slideVerdict(const HaggleTerms& terms, std::int32_t slider) noexcept;

/// What one move in the argument produced.
enum class HaggleOutcome : std::uint8_t {
    /// Nothing open to answer.
    Idle = 0,
    /// They have named a price and are waiting.
    Open = 1,
    /// They came down, and are waiting again.
    Countered = 2,
    /// Done. settledPrice() is what you pay.
    Struck = 3,
    /// That offer was an insult. Costs double patience.
    Insulted = 4,
    /// Out of patience. No sale, and they remember.
    Refused = 5,
    /// You ended it.
    WalkedOut = 6,
};

[[nodiscard]] std::string_view haggleOutcomeName(HaggleOutcome outcome) noexcept;

/// One haggle, from opening price to handshake or walk-out.
class Haggle {
public:
    /// Starts an argument. Any argument already running is abandoned.
    void open(const HaggleTerms& terms);
    void reset() noexcept;

    [[nodiscard]] bool active() const noexcept { return active_; }
    [[nodiscard]] const HaggleTerms& terms() const noexcept { return terms_; }
    /// What they are asking RIGHT NOW. Moves down as they concede.
    [[nodiscard]] std::int32_t asking() const noexcept { return asking_; }
    /// The least they would take. Never shown to the player.
    [[nodiscard]] std::int32_t reserve() const noexcept { return reserve_; }
    [[nodiscard]] std::int32_t patience() const noexcept { return patience_; }
    [[nodiscard]] std::int32_t rounds() const noexcept { return rounds_; }
    [[nodiscard]] HaggleOutcome outcome() const noexcept { return outcome_; }
    /// What was agreed, or 0.
    [[nodiscard]] std::int32_t settledPrice() const noexcept { return settled_; }
    /// What the merchant will remember of the last move, and how hard the
    /// player worked for it. Read once and applied by the caller.
    [[nodiscard]] Deed lastDeed() const noexcept { return lastDeed_; }
    /// Streetwise effort the last move earned the player, 0 when none.
    [[nodiscard]] std::int32_t lastSkillEffort() const noexcept { return lastEffort_; }

    /// The player names a number.
    HaggleOutcome offer(std::int32_t coins);
    /// The player takes the price on the table without argument.
    HaggleOutcome takeAsking();
    /// The player leaves.
    HaggleOutcome walkAway();

    void hashInto(HashSink& sink) const;

    // --- PHASE 14: the save codec ---
    /// "HG" v1: the terms and every number on the table. A haggle is never
    /// LIVE across a save -- the conversation it belongs to is closed first
    /// and close() resets it -- but the terms survive reset() and the hash
    /// folds them, so the codec carries them anyway.
    /// Atomic: on anything it does not recognise it answers false and
    /// leaves this untouched.
    void encodeSave(std::vector<std::uint8_t>& out) const;
    bool decodeSave(std::span<const std::uint8_t> in);


private:
    HaggleTerms terms_;
    bool active_ = false;
    std::int32_t asking_ = 0;
    std::int32_t reserve_ = 0;
    std::int32_t patience_ = 0;
    std::int32_t rounds_ = 0;
    std::int32_t settled_ = 0;
    std::int32_t lastEffort_ = 0;
    HaggleOutcome outcome_ = HaggleOutcome::Idle;
    Deed lastDeed_ = Deed::Spoke;
};

}  // namespace granadad::sim
