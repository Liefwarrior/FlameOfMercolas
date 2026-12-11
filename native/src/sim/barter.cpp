#include "granadad/sim/barter.hpp"

#include <algorithm>

namespace granadad::sim {

std::string_view goodsName(Goods goods) noexcept {
    switch (goods) {
        case Goods::Drink:
            return "A DRINK";
        case Goods::Room:
            return "A ROOM";
        case Goods::BuyItem:
            return "WARES";
        case Goods::SellItem:
            return "SALE";
    }
    return "GOODS";
}

std::string_view haggleOutcomeName(HaggleOutcome outcome) noexcept {
    switch (outcome) {
        case HaggleOutcome::Idle:
            return "idle";
        case HaggleOutcome::Open:
            return "open";
        case HaggleOutcome::Countered:
            return "countered";
        case HaggleOutcome::Struck:
            return "struck";
        case HaggleOutcome::Insulted:
            return "insulted";
        case HaggleOutcome::Refused:
            return "refused";
        case HaggleOutcome::WalkedOut:
            return "walked out";
    }
    return "?";
}

std::int32_t attitudePercent(Attitude attitude) noexcept {
    switch (attitude) {
        // A shopkeeper who wants you out of the shop prices you out of it. He
        // does not refuse to sell -- DOCKS-GAZETTEER section 5.3: information
        // is never refused, and neither is a mug of ale -- he just makes it
        // expensive enough to be a message.
        case Attitude::Hostile:
            return 45;
        case Attitude::Cold:
            return 18;
        case Attitude::Neutral:
            return 0;
        case Attitude::Warm:
            return -10;
        case Attitude::Friend:
            return -20;
        // The kitchen price. Kin do not pay the room rate.
        case Attitude::Kin:
            return -30;
    }
    return 0;
}

std::int32_t skillPercent(std::int32_t playerSkill, std::int32_t merchantSkill) noexcept {
    // The GAP, not the level: a novice buying from a novice pays the odds.
    // Divided by three so a fifteen-point edge is worth five percent, and
    // clamped so no skill gap ever turns a purchase into a gift.
    const std::int32_t gap = merchantSkill - playerSkill;
    return std::clamp(gap / 3, -25, 25);
}

std::int32_t askingPrice(const HaggleTerms& terms) noexcept {
    const std::int32_t base = std::max(1, terms.basePrice);
    const std::int32_t percent = 100 + attitudePercent(terms.attitude) +
                                 skillPercent(terms.playerSkill, terms.merchantSkill) +
                                 std::clamp(terms.guildPercent, -40, 40);
    // Rounded to NEAREST, not up. Rounding up sounds like the house's habit
    // until you do the arithmetic on a two-coin mug: every percentage above
    // par, however small, becomes a whole extra coin, so a merely-cool
    // bartender charges fifty per cent more than a friendly one. Nearest keeps
    // the small prices honest and still moves a twelve-coin bed from eight to
    // seventeen across the range, which is where the standing is legible.
    return std::max(1, (base * std::max(1, percent) + 50) / 100);
}

std::int32_t reservePrice(const HaggleTerms& terms) noexcept {
    const std::int32_t base = std::max(1, terms.basePrice);
    const std::int32_t asking = askingPrice(terms);
    // How far they can be pushed. Twenty points of ground, plus a fifth of the
    // player's streetwise -- a master haggler opens more room than a novice
    // does, which is what makes the skill worth having.
    const std::int32_t concession = std::clamp(20 + terms.playerSkill / 5, 20, 45);
    const std::int32_t pushed = (asking * (100 - concession)) / 100;
    const std::int32_t floor = std::max(1, (base * kReserveFloorPercent) / 100);
    const std::int32_t boundedFloor = std::min(floor, asking);
    return std::clamp(std::max(1, pushed), boundedFloor, asking);
}

// ---------------------------------------------------------------------------
// PHASE 15+ (LANE T): the haggle slider -- see barter.hpp's own section
// ---------------------------------------------------------------------------

std::int32_t attitudeReachPercent(Attitude attitude) noexcept {
    switch (attitude) {
        // A keeper who wants you gone does not come down for you; the price
        // already says so (attitudePercent opens them forty-five over).
        case Attitude::Hostile:
            return 0;
        case Attitude::Cold:
            return 30;
        case Attitude::Neutral:
            return 55;
        case Attitude::Warm:
            return 70;
        case Attitude::Friend:
            return 85;
        // Kin give you all the ground there is -- the reserve, no argument.
        case Attitude::Kin:
            return 100;
    }
    return 0;
}

std::int32_t skillReachPercent(std::int32_t playerSkill, std::int32_t merchantSkill) noexcept {
    // The GAP again, never the level, and halved: a fifteen-point edge on the
    // keeper is seven points of slider. A novice does not grind Master Venn.
    return std::clamp((playerSkill - merchantSkill) / 2, -30, 20);
}

std::int32_t haggleReach(const HaggleTerms& terms) noexcept {
    if (terms.attitude == Attitude::Hostile) {
        return 0;
    }
    return std::clamp(attitudeReachPercent(terms.attitude) +
                          skillReachPercent(terms.playerSkill, terms.merchantSkill),
                      0, kHaggleSlideMax);
}

SlideGround slideGround(const HaggleTerms& terms) noexcept {
    SlideGround ground;
    if (terms.goods == Goods::SellItem) {
        // Haggle::open()'s sell ground, number for number.
        std::int32_t opening = std::max(1, terms.basePrice);
        if (terms.maxSellReserve > 0 && opening > terms.maxSellReserve) {
            opening = terms.maxSellReserve;
        }
        const std::int32_t room = std::clamp(20 + terms.playerSkill / 5, 20, 40);
        std::int32_t cap = std::max(opening, (opening * (100 + room) + 50) / 100);
        if (terms.maxSellReserve > 0) {
            cap = std::min(cap, std::max(opening, terms.maxSellReserve));
        }
        ground.atZero = opening;
        ground.atFull = cap;
        return ground;
    }
    ground.atZero = askingPrice(terms);
    ground.atFull = std::min(ground.atZero, reservePrice(terms));
    return ground;
}

std::int32_t slidPrice(const HaggleTerms& terms, std::int32_t slider) noexcept {
    const std::int32_t at = std::clamp(slider, 0, kHaggleSlideMax);
    const SlideGround ground = slideGround(terms);
    // Rounded to NEAREST, askingPrice's own rule: on a two-coin ground a
    // truncating slider would never move a ten-coin lantern at all, and the
    // keeper's end is already guarded by the ground (never past the reserve,
    // never past the coin-loop cap).
    if (terms.goods == Goods::SellItem) {
        return ground.atZero + ((ground.atFull - ground.atZero) * at + 50) / kHaggleSlideMax;
    }
    return ground.atZero - ((ground.atZero - ground.atFull) * at + 50) / kHaggleSlideMax;
}

SlideVerdict slideVerdict(const HaggleTerms& terms, std::int32_t slider) noexcept {
    SlideVerdict out;
    out.slider = std::clamp(slider, 0, kHaggleSlideMax);
    out.reach = haggleReach(terms);
    if (out.slider > out.reach) {
        return out;
    }
    out.struck = true;
    out.price = slidPrice(terms, out.slider);
    if (out.slider == 0) {
        out.deed = Deed::PaidAsking;
        out.effort = 0;
    } else if (out.slider * 2 <= out.reach) {
        out.deed = Deed::HaggledFair;
        out.effort = 1;
    } else {
        out.deed = Deed::HaggledHard;
        out.effort = 2;
    }
    return out;
}

void Haggle::reset() noexcept {
    active_ = false;
    asking_ = 0;
    reserve_ = 0;
    patience_ = 0;
    rounds_ = 0;
    settled_ = 0;
    lastEffort_ = 0;
    outcome_ = HaggleOutcome::Idle;
    lastDeed_ = Deed::Spoke;
}

void Haggle::open(const HaggleTerms& terms) {
    reset();
    terms_ = terms;
    if (terms.goods == Goods::SellItem) {
        // Selling TO a merchant: `basePrice` is the counter's opening offer
        // (already adjusted by attitude/skill/guild/heat). The merchant opens
        // there and can be pushed UP by at most 20..40% depending on player
        // streetwise, never below asking and never above `maxSellReserve` when
        // provided (which caps sales below the counter's own buy reserve).
        asking_ = std::max(1, terms.basePrice);
        if (terms.maxSellReserve > 0 && asking_ > terms.maxSellReserve) {
            asking_ = terms.maxSellReserve;
        }
        const std::int32_t room = std::clamp(20 + terms.playerSkill / 5, 20, 40);
        std::int32_t cap = std::max(asking_, (asking_ * (100 + room) + 50) / 100);
        if (terms.maxSellReserve > 0) {
            cap = std::min(cap, std::max(asking_, terms.maxSellReserve));
        }
        reserve_ = cap;
    } else {
        asking_ = askingPrice(terms);
        reserve_ = reservePrice(terms);
    }
    patience_ = kHagglePatience;
    active_ = true;
    outcome_ = HaggleOutcome::Open;
}

HaggleOutcome Haggle::takeAsking() {
    if (!active_) {
        return HaggleOutcome::Idle;
    }
    settled_ = asking_;
    active_ = false;
    outcome_ = HaggleOutcome::Struck;
    // Paying the asking price without argument is a courtesy, and it is
    // remembered as one. It teaches you nothing about haggling.
    lastDeed_ = rounds_ == 0 ? Deed::PaidAsking : Deed::HaggledFair;
    lastEffort_ = 0;
    return outcome_;
}

HaggleOutcome Haggle::walkAway() {
    if (!active_) {
        return HaggleOutcome::Idle;
    }
    active_ = false;
    settled_ = 0;
    outcome_ = HaggleOutcome::WalkedOut;
    lastDeed_ = Deed::WalkedOut;
    lastEffort_ = 0;
    return outcome_;
}

HaggleOutcome Haggle::offer(std::int32_t coins) {
    if (!active_) {
        return HaggleOutcome::Idle;
    }
    ++rounds_;
    lastEffort_ = 0;
    const std::int32_t named = std::max(0, coins);

    if (terms_.goods == Goods::SellItem) {
        // Selling TO a merchant: asking_ is what they offer now, reserve_ is
        // the most they will pay. Lower or equal is taken on the spot.
        if (named <= asking_) {
            settled_ = asking_;
            active_ = false;
            outcome_ = HaggleOutcome::Struck;
            lastDeed_ = Deed::PaidAsking;
            return outcome_;
        }
        if (named <= reserve_) {
            settled_ = named;
            active_ = false;
            outcome_ = HaggleOutcome::Struck;
            const std::int32_t midpoint = asking_ + (reserve_ - asking_) / 2;
            if (named <= midpoint) {
                lastDeed_ = Deed::HaggledFair;
                lastEffort_ = 1;
            } else {
                lastDeed_ = Deed::HaggledHard;
                lastEffort_ = 2;
            }
            return outcome_;
        }
        const std::int32_t insultCeil = reserve_ + std::max(2, reserve_ / 2);
        if (named > insultCeil) {
            patience_ -= 2;
            lastDeed_ = Deed::Lowballed;
            if (patience_ <= 0) {
                active_ = false;
                outcome_ = HaggleOutcome::Refused;
                return outcome_;
            }
            outcome_ = HaggleOutcome::Insulted;
            return outcome_;
        }
        --patience_;
        const std::int32_t target = std::min(named, reserve_);
        asking_ = std::min(reserve_, asking_ + std::max(1, (target - asking_) / 2));
        lastDeed_ = Deed::HaggledHard;
        if (patience_ <= 0) {
            active_ = false;
            outcome_ = HaggleOutcome::Refused;
            return outcome_;
        }
        outcome_ = HaggleOutcome::Countered;
        return outcome_;
    }

    // Over the asking price is not a negotiation, it is a tip.
    if (named >= asking_) {
        settled_ = asking_;
        active_ = false;
        outcome_ = HaggleOutcome::Struck;
        lastDeed_ = Deed::PaidAsking;
        return outcome_;
    }

    // At or above the reserve they take it, and how hard you ground them
    // decides whether they smile about it.
    if (named >= reserve_) {
        settled_ = named;
        active_ = false;
        outcome_ = HaggleOutcome::Struck;
        const std::int32_t midpoint = reserve_ + (asking_ - reserve_) / 2;
        if (named >= midpoint) {
            lastDeed_ = Deed::HaggledFair;
            lastEffort_ = 1;
        } else {
            // Ground below the midpoint: a better piece of trading and a worse
            // piece of manners. Both are true and both are recorded.
            lastDeed_ = Deed::HaggledHard;
            lastEffort_ = 2;
        }
        return outcome_;
    }

    // Half the reserve is not an offer, it is a comment on their goods.
    const std::int32_t insultFloor = reserve_ / 2;
    if (named < insultFloor) {
        patience_ -= 2;
        lastDeed_ = Deed::Lowballed;
        if (patience_ <= 0) {
            active_ = false;
            outcome_ = HaggleOutcome::Refused;
            return outcome_;
        }
        outcome_ = HaggleOutcome::Insulted;
        return outcome_;
    }

    // They come halfway from where they are to where you are -- never past the
    // reserve, which they never name.
    --patience_;
    const std::int32_t target = std::max(named, reserve_);
    asking_ = std::max(reserve_, asking_ - std::max(1, (asking_ - target) / 2));
    lastDeed_ = Deed::HaggledHard;
    if (patience_ <= 0) {
        active_ = false;
        outcome_ = HaggleOutcome::Refused;
        return outcome_;
    }
    outcome_ = HaggleOutcome::Countered;
    return outcome_;
}

void Haggle::hashInto(HashSink& sink) const {
    sink.put_byte(active_ ? 1U : 0U);
    sink.put_int(static_cast<std::uint32_t>(terms_.basePrice));
    sink.put_byte(static_cast<std::uint32_t>(terms_.attitude));
    sink.put_int(static_cast<std::uint32_t>(terms_.playerSkill));
    sink.put_int(static_cast<std::uint32_t>(terms_.merchantSkill));
    sink.put_byte(static_cast<std::uint32_t>(terms_.goods));
    sink.put_int(static_cast<std::uint32_t>(asking_));
    sink.put_int(static_cast<std::uint32_t>(reserve_));
    sink.put_int(static_cast<std::uint32_t>(patience_));
    sink.put_int(static_cast<std::uint32_t>(rounds_));
    sink.put_int(static_cast<std::uint32_t>(settled_));
    sink.put_int(static_cast<std::uint32_t>(lastEffort_));
    sink.put_byte(static_cast<std::uint32_t>(outcome_));
    sink.put_byte(static_cast<std::uint32_t>(lastDeed_));
}

}  // namespace granadad::sim
