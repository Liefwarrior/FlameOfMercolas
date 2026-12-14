#include "brawl_roster.hpp"

#include <algorithm>

namespace granadad::sim {

Standing nextDoorStanding(Standing standing, Offence offence) noexcept {
    Standing next = standing;
    switch (standing) {
        case Standing::Welcome:
            next = Standing::BeingWarned;
            break;
        case Standing::BeingWarned:
        case Standing::Warned:
            // Told once. There is no third position between "warned" and
            // "out", and refusing to leave is the same answer as swinging
            // again -- which is the whole of the door policy.
            next = Standing::BeingEjected;
            break;
        case Standing::BeingEjected:
        case Standing::Barred:
            break;
    }
    if (offence == Offence::RefusedToLeave && next == Standing::Warned) {
        next = Standing::BeingEjected;
    }
    return next;
}

std::int32_t graceSeconds(bool known, std::int32_t watchInfluence, std::int32_t roofsInfluence,
                          bool graceToken, bool warrant) noexcept {
    if (!known) {
        return kGraceSeconds;
    }
    // Divided by five so the whole 0..100 influence scale is worth twenty
    // seconds of rope either way, and clamped so a house never gives none and
    // never gives all night.
    std::int32_t swing = (watchInfluence - roofsInfluence) / 5;
    // `grace` is the Watch's second rung: a house gives a watchman longer to
    // finish his drink, because the house would rather not explain itself later.
    if (graceToken) {
        swing += 8;
    }
    // And it gives a wanted man none of it: a bouncer hears everything.
    if (warrant) {
        swing -= 10;
    }
    return std::clamp(kGraceSeconds + swing, kGraceSecondsFloor, kGraceSecondsCeiling);
}

bool routsUnderLethal(bool vermin, bool professional, bool frenzied, Intent intent,
                      std::int32_t hp, std::int32_t hpMax) noexcept {
    if (frenzied) {
        // Frenzy suppresses rout.
        return false;
    }
    return !vermin && !professional && intent != Intent::Kill && isBloodied(hp, hpMax);
}

StepAway standBackStep(std::int32_t dx, std::int32_t dy) noexcept {
    // Directly away, by the sign of each axis -- integer, no bearing. Somebody
    // standing ON the player goes east, along the bar.
    StepAway step;
    step.x = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
    step.y = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
    if (step.x == 0 && step.y == 0) {
        step.x = 1;
    }
    return step;
}

std::int32_t defeatPurseTaken(std::int32_t playerCoin, std::int32_t bookTakes) noexcept {
    return std::min(playerCoin, bookTakes);
}

StruckAnswer struckAnswer(WardType type) noexcept {
    if (wardTypeFightsBack(type)) {
        return StruckAnswer::FightBack;
    }
    if (wardTypeCowers(type)) {
        return StruckAnswer::Cower;
    }
    return StruckAnswer::Flee;
}

WardType wardTypeForJob(std::string_view job) noexcept {
    const std::string_view family = job.substr(0, job.find('.'));
    if (family == "maritime") {
        return WardType::Sailor;
    }
    if (family == "villain") {
        return WardType::Thief;
    }
    if (family == "watch") {
        return WardType::MilitiaWatch;
    }
    if (family == "trade") {
        return WardType::Shopkeeper;
    }
    if (family == "clergy") {
        return WardType::PriestOfTheFlame;
    }
    if (family == "wastrel") {
        return WardType::Wastrel;
    }
    return WardType::Serf;
}

Intent struckIntent(WardType type, bool bouncer) noexcept {
    if (bouncer) {
        return Intent::Subdue;
    }
    if (type == WardType::MilitiaWatch) {
        return Intent::Kill;
    }
    return Intent::Harm;
}

bool BrawlRoster::join(std::int32_t id) {
    if (has(id)) {
        return false;
    }
    brawlers_.push_back(id);
    return true;
}

void BrawlRoster::leave(std::int32_t id) {
    brawlers_.erase(std::remove(brawlers_.begin(), brawlers_.end(), id), brawlers_.end());
}

bool BrawlRoster::has(std::int32_t id) const noexcept {
    return std::find(brawlers_.begin(), brawlers_.end(), id) != brawlers_.end();
}

void BrawlRoster::clear() noexcept {
    brawlers_.clear();
    lethal_ = false;
}

bool BrawlRoster::classify(FightClass now) noexcept {
    const bool edge = now == FightClass::Lethal && !lethal_;
    lethal_ = now == FightClass::Lethal;
    return edge;
}

void BrawlRoster::offence(Offence offence) noexcept {
    ++offences_;
    standing_ = nextDoorStanding(standing_, offence);
}

std::int32_t BrawlRoster::warn(std::int64_t now) noexcept {
    if (standing_ != Standing::BeingWarned) {
        return 0;
    }
    standing_ = Standing::Warned;
    warnedAt_ = now;
    return ++warnings_;
}

void BrawlRoster::tick(std::int64_t now, bool inside, std::int32_t grace) noexcept {
    switch (standing_) {
        case Standing::Barred:
            if (barredUntil_ >= 0 && now >= barredUntil_) {
                standing_ = Standing::Welcome;
                offences_ = 0;
                barredUntil_ = -1;
            }
            break;
        case Standing::Warned:
            if (!inside) {
                standing_ = Standing::Welcome;
            } else if (now - warnedAt_ >= grace) {
                standing_ = Standing::BeingEjected;
            }
            break;
        default:
            break;
    }
}

void BrawlRoster::thrownOut(std::int64_t now) noexcept {
    standing_ = Standing::Barred;
    ++ejections_;
    barredUntil_ = now + kBarredSeconds;
    clear();
}

void BrawlRoster::floored() noexcept {
    if (standing_ != Standing::Barred) {
        standing_ = Standing::BeingEjected;
    }
    clear();
}

std::vector<std::int64_t> BrawlRoster::keep() const {
    return {static_cast<std::int64_t>(standing_), offences_, warnings_, ejections_, warnedAt_,
            barredUntil_};
}

bool BrawlRoster::take(const std::vector<std::int64_t>& kept) noexcept {
    if (kept.size() != 6 || kept[0] < 0 ||
        kept[0] > static_cast<std::int64_t>(Standing::Barred)) {
        return false;
    }
    standing_ = static_cast<Standing>(kept[0]);
    offences_ = static_cast<std::int32_t>(kept[1]);
    warnings_ = static_cast<std::int32_t>(kept[2]);
    ejections_ = static_cast<std::int32_t>(kept[3]);
    warnedAt_ = kept[4];
    barredUntil_ = kept[5];
    clear();
    return true;
}

}  // namespace granadad::sim
