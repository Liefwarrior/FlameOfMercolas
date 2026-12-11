// PHASE 14 -- the save codecs for every piece of hashed state that had none.
//
// One file rather than fifteen edits to fifteen .cpp files: every codec here
// is the same shape (two-char magic, a version byte, the fields in the order
// the hash folds them, decode into locals, validate, THEN commit), and
// reading them side by side is how you check they all keep that promise.
// The bytes are savebytes::'s -- little-endian by hand, the house style.
//
// THE RULE EVERY decodeSave HERE KEEPS: false and the target untouched on any
// failure. A bad blob never half-lands.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "granadad/sim/actor.hpp"
#include "granadad/sim/attributes.hpp"
#include "granadad/sim/barter.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/contract.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/fatigue.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/lockpick.hpp"
#include "granadad/sim/player.hpp"
#include "granadad/sim/questline.hpp"
#include "granadad/sim/radiant_quest.hpp"
#include "granadad/sim/save_bytes.hpp"
#include "granadad/sim/social.hpp"
#include "granadad/sim/spellforge.hpp"
#include "granadad/sim/stealth.hpp"

namespace granadad::sim {

using namespace savebytes;

namespace {

constexpr std::uint8_t kCodecV1 = 1;

/// The enum's top value, as the byte a decode checks against.
template <typename E>
constexpr std::uint8_t top(E value) noexcept {
    return static_cast<std::uint8_t>(value);
}

}  // namespace

// ---------------------------------------------------------------------------
// SkillTrack -- "SK"
// ---------------------------------------------------------------------------

void SkillTrack::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'S', 'K', kCodecV1);
    putI32(out, advanceMultiplierQ8_);
    putU32(out, static_cast<std::uint32_t>(entries_.size()));
    for (const Entry& entry : entries_) {
        putStr(out, entry.id);
        putI32(out, entry.level);
        putI32(out, entry.uses);
    }
}

bool SkillTrack::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('S', 'K', kCodecV1);
    const std::int32_t dagger = r.i32();
    const std::uint32_t count = r.count(12U);
    // Fresh numbers for every skill the raws have; the image fills in the
    // ones it names. See the header on why a skill it never names is 0.
    std::vector<Entry> staged = entries_;
    for (Entry& entry : staged) {
        entry.level = 0;
        entry.uses = 0;
    }
    std::vector<bool> named(staged.size(), false);
    for (std::uint32_t i = 0; i < count && r.ok(); ++i) {
        const std::string id = r.str();
        const std::int32_t level = r.i32();
        const std::int32_t uses = r.i32();
        const auto at = std::lower_bound(
            staged.begin(), staged.end(), id,
            [](const Entry& held, const std::string& probe) { return held.id < probe; });
        if (at == staged.end() || at->id != id || level < 0 || uses < 0) {
            return false;
        }
        const auto index = static_cast<std::size_t>(at - staged.begin());
        if (named[index]) {
            return false;
        }
        named[index] = true;
        at->level = level;
        at->uses = uses;
    }
    if (!r.done() || dagger < kDaggerMinQ8 || dagger > kDaggerMaxQ8) {
        return false;
    }
    entries_ = std::move(staged);
    advanceMultiplierQ8_ = dagger;
    return true;
}

// ---------------------------------------------------------------------------
// AttributeBlock -- "AT"
// ---------------------------------------------------------------------------

void AttributeBlock::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'A', 'T', kCodecV1);
    putU32(out, static_cast<std::uint32_t>(values_.size()));
    for (const std::int32_t value : values_) {
        putI32(out, value);
    }
}

bool AttributeBlock::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('A', 'T', kCodecV1);
    if (r.u32() != kAttributeCount) {
        return false;
    }
    std::array<std::int32_t, kAttributeCount> staged{};
    for (std::int32_t& value : staged) {
        value = r.i32();
        if (value < kAttributeFloor || value > kAttributeCeiling) {
            return false;
        }
    }
    if (!r.done()) {
        return false;
    }
    values_ = staged;
    return true;
}

// ---------------------------------------------------------------------------
// PlayerFatigue -- "FT"
// ---------------------------------------------------------------------------

void PlayerFatigue::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'F', 'T', kCodecV1);
    putI32(out, currentFine_);
    putI32(out, maxFine_);
    putBool(out, winded_);
}

bool PlayerFatigue::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('F', 'T', kCodecV1);
    const std::int32_t current = r.i32();
    const std::int32_t max = r.i32();
    const bool winded = r.boolean();
    if (!r.done() || max < 0 || current < 0 || current > max) {
        return false;
    }
    currentFine_ = current;
    maxFine_ = max;
    winded_ = winded;
    return true;
}

// ---------------------------------------------------------------------------
// StealthState -- "ST"
// ---------------------------------------------------------------------------

void StealthState::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'S', 'T', kCodecV1);
    putU8(out, static_cast<std::uint32_t>(stance_));
    putBool(out, moving_);
    putBool(out, running_);
    putI32(out, act_);
    putI32(out, actSteps_);
}

bool StealthState::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('S', 'T', kCodecV1);
    const std::uint8_t stance = r.u8();
    const bool moving = r.boolean();
    const bool running = r.boolean();
    const std::int32_t act = r.i32();
    const std::int32_t actSteps = r.i32();
    if (!r.done() || stance > top(Stance::Crouched) || act < 0 || actSteps < 0) {
        return false;
    }
    stance_ = static_cast<Stance>(stance);
    moving_ = moving;
    running_ = running;
    act_ = act;
    actSteps_ = actSteps;
    return true;
}

// ---------------------------------------------------------------------------
// Lockpicking -- "LP"
// ---------------------------------------------------------------------------

void Lockpicking::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'L', 'P', kCodecV1);
    putI32(out, lock_.id);
    putI32(out, lock_.pins);
    putI32(out, lock_.wards);
    // The pin depths are a pure function of (seed, lock) -- stored anyway,
    // because "pure function of" is a promise about today's lockpick.cpp and
    // a save has to outlive it.
    putU32(out, static_cast<std::uint32_t>(depths_.size()));
    for (const std::int32_t depth : depths_) {
        putI32(out, depth);
    }
    putBool(out, open_);
    putBool(out, opened_);
    putBool(out, jammed_);
    putI32(out, pin_);
    putI32(out, depth_);
    putI32(out, strain_);
    putI32(out, strainLimit_);
    putI32(out, tolerance_);
    putI32(out, probes_);
    putBool(out, feel_);
    putU8(out, static_cast<std::uint32_t>(last_));
}

bool Lockpicking::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('L', 'P', kCodecV1);
    Lock lock;
    lock.id = r.i32();
    lock.pins = r.i32();
    lock.wards = r.i32();
    if (r.u32() != static_cast<std::uint32_t>(kMaxPins)) {
        return false;
    }
    std::array<std::int32_t, kMaxPins> depths{};
    for (std::int32_t& depth : depths) {
        depth = r.i32();
    }
    const bool open = r.boolean();
    const bool opened = r.boolean();
    const bool jammed = r.boolean();
    const std::int32_t pin = r.i32();
    const std::int32_t depth = r.i32();
    const std::int32_t strain = r.i32();
    const std::int32_t strainLimit = r.i32();
    const std::int32_t tolerance = r.i32();
    const std::int32_t probes = r.i32();
    const bool feel = r.boolean();
    const std::uint8_t last = r.u8();
    if (!r.done() || last > top(Feel::Nothing) || lock.pins < 0 || lock.pins > kMaxPins ||
        pin < 0 || pin > kMaxPins) {
        return false;
    }
    lock_ = lock;
    depths_ = depths;
    open_ = open;
    opened_ = opened;
    jammed_ = jammed;
    pin_ = pin;
    depth_ = depth;
    strain_ = strain;
    strainLimit_ = strainLimit;
    tolerance_ = tolerance;
    probes_ = probes;
    feel_ = feel;
    last_ = static_cast<Feel>(last);
    return true;
}

// ---------------------------------------------------------------------------
// QuestJournal -- "QJ"
// ---------------------------------------------------------------------------

void QuestJournal::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'Q', 'J', kCodecV1);
    putU32(out, static_cast<std::uint32_t>(rows_.size()));
    for (const QuestProgress& row : rows_) {
        putStr(out, row.questId);
        putI32(out, row.stage);
        putI32(out, row.counter);
        putBool(out, row.started);
        putBool(out, row.done);
    }
    putU32(out, static_cast<std::uint32_t>(log_.size()));
    for (const std::string& line : log_) {
        putStr(out, line);
    }
}

bool QuestJournal::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('Q', 'J', kCodecV1);
    std::vector<QuestProgress> rows(r.count(14U));
    for (QuestProgress& row : rows) {
        row.questId = r.str();
        row.stage = r.i32();
        row.counter = r.i32();
        row.started = r.boolean();
        row.done = r.boolean();
    }
    std::vector<std::string> log(r.count(4U));
    for (std::string& line : log) {
        line = r.str();
    }
    if (!r.done()) {
        return false;
    }
    // Ascending by id, strictly -- rowFor binary-searches it.
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].stage < 0 || (i > 0 && !(rows[i - 1].questId < rows[i].questId))) {
            return false;
        }
    }
    rows_ = std::move(rows);
    log_ = std::move(log);
    return true;
}

// ---------------------------------------------------------------------------
// ContractBoard -- "CB"
// ---------------------------------------------------------------------------

void ContractBoard::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'C', 'B', kCodecV1);
    putI32(out, day_);
    putI32(out, paid_);
    putI32(out, failed_);
    putI32(out, earned_);
    putU32(out, static_cast<std::uint32_t>(rows_.size()));
    for (const Contract& row : rows_) {
        putI32(out, row.id);
        putStr(out, row.offerId);
        putStr(out, row.broker);
        putStr(out, row.patron);
        putStr(out, row.source);
        putStr(out, row.label);
        putStr(out, row.brief);
        putStr(out, row.thing);
        putI32(out, row.recovered);
        putU8(out, static_cast<std::uint32_t>(row.good));
        putI32(out, row.units);
        putI32(out, row.pay);
        putI32(out, row.postedOnDay);
        putI32(out, row.dueOnDay);
        putU8(out, static_cast<std::uint32_t>(row.state));
        putBool(out, row.sanctioned);
    }
}

bool ContractBoard::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('C', 'B', kCodecV1);
    const std::int32_t day = r.i32();
    const std::int32_t paid = r.i32();
    const std::int32_t failed = r.i32();
    const std::int32_t earned = r.i32();
    std::vector<Contract> rows(r.count(55U));
    for (Contract& row : rows) {
        row.id = r.i32();
        row.offerId = r.str();
        row.broker = r.str();
        row.patron = r.str();
        row.source = r.str();
        row.label = r.str();
        row.brief = r.str();
        row.thing = r.str();
        row.recovered = r.i32();
        const std::uint8_t good = r.u8();
        row.units = r.i32();
        row.pay = r.i32();
        row.postedOnDay = r.i32();
        row.dueOnDay = r.i32();
        const std::uint8_t state = r.u8();
        row.sanctioned = r.boolean();
        if (good >= kContrabandCount || state > top(ContractState::Seized)) {
            return false;
        }
        row.good = static_cast<Contraband>(good);
        row.state = static_cast<ContractState>(state);
    }
    if (!r.done()) {
        return false;
    }
    for (std::size_t i = 1; i < rows.size(); ++i) {
        if (rows[i - 1].id >= rows[i].id) {
            return false;
        }
    }
    rows_ = std::move(rows);
    day_ = day;
    paid_ = paid;
    failed_ = failed;
    earned_ = earned;
    return true;
}

// ---------------------------------------------------------------------------
// RadiantBoard -- "RB"
// ---------------------------------------------------------------------------

void RadiantBoard::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'R', 'B', kCodecV1);
    putI32(out, day_);
    putI32(out, paid_);
    putI32(out, earned_);
    putU32(out, static_cast<std::uint32_t>(rows_.size()));
    for (const RadiantObjective& row : rows_) {
        putI32(out, row.id);
        putStr(out, row.templateId);
        putU8(out, static_cast<std::uint32_t>(row.kind));
        putStr(out, row.verb);
        putI32(out, row.giverActorId);
        putStr(out, row.giverName);
        putStr(out, row.giverPlace);
        putI32(out, row.targetActorId);
        putStr(out, row.targetName);
        putStr(out, row.targetPlace);
        putU8(out, static_cast<std::uint32_t>(row.good));
        putI32(out, row.units);
        putStr(out, row.brief);
        putI32(out, row.pay);
        putI32(out, row.postedOnDay);
        putU8(out, static_cast<std::uint32_t>(row.state));
    }
}

bool RadiantBoard::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('R', 'B', kCodecV1);
    const std::int32_t day = r.i32();
    const std::int32_t paid = r.i32();
    const std::int32_t earned = r.i32();
    std::vector<RadiantObjective> rows(r.count(55U));
    for (RadiantObjective& row : rows) {
        row.id = r.i32();
        row.templateId = r.str();
        const std::uint8_t kind = r.u8();
        row.verb = r.str();
        row.giverActorId = r.i32();
        row.giverName = r.str();
        row.giverPlace = r.str();
        row.targetActorId = r.i32();
        row.targetName = r.str();
        row.targetPlace = r.str();
        const std::uint8_t good = r.u8();
        row.units = r.i32();
        row.brief = r.str();
        row.pay = r.i32();
        row.postedOnDay = r.i32();
        const std::uint8_t state = r.u8();
        if (kind > top(RadiantKind::Deliver) || good >= kContrabandCount ||
            state > top(RadiantState::Paid)) {
            return false;
        }
        row.kind = static_cast<RadiantKind>(kind);
        row.good = static_cast<Contraband>(good);
        row.state = static_cast<RadiantState>(state);
    }
    if (!r.done()) {
        return false;
    }
    for (std::size_t i = 1; i < rows.size(); ++i) {
        if (rows[i - 1].id >= rows[i].id) {
            return false;
        }
    }
    rows_ = std::move(rows);
    day_ = day;
    paid_ = paid;
    earned_ = earned;
    return true;
}

// ---------------------------------------------------------------------------
// ForgeBench -- "FB"
// ---------------------------------------------------------------------------

void ForgeBench::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'F', 'B', kCodecV1);
    putBool(out, active);
    putI32(out, field);
    putU8(out, static_cast<std::uint32_t>(axis));
    putU8(out, static_cast<std::uint32_t>(mode));
    putI32(out, magnitude);
    putI32(out, durationTicks);
    putU8(out, static_cast<std::uint32_t>(target));
}

bool ForgeBench::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('F', 'B', kCodecV1);
    const bool isActive = r.boolean();
    const std::int32_t atField = r.i32();
    const std::uint8_t axisRaw = r.u8();
    const std::uint8_t modeRaw = r.u8();
    const std::int32_t mag = r.i32();
    const std::int32_t duration = r.i32();
    const std::uint8_t targetRaw = r.u8();
    if (!r.done() || atField < 0 || atField >= kForgeFieldCount ||
        axisRaw > top(EffectKind::Unknown) || modeRaw > top(EffectMode::Unknown) ||
        targetRaw > top(TargetShape::Unknown)) {
        return false;
    }
    active = isActive;
    field = atField;
    axis = static_cast<EffectKind>(axisRaw);
    mode = static_cast<EffectMode>(modeRaw);
    magnitude = mag;
    durationTicks = duration;
    target = static_cast<TargetShape>(targetRaw);
    return true;
}

// ---------------------------------------------------------------------------
// Casebook -- "CK"
// ---------------------------------------------------------------------------

void Casebook::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'C', 'K', kCodecV1);
    putBool(out, raws_ != nullptr);
    putU32(out, static_cast<std::uint32_t>(state_.size()));
    for (const std::uint8_t one : state_) {
        putU8(out, one);
    }
    putU32(out, static_cast<std::uint32_t>(heardAt_.size()));
    for (const std::int64_t at : heardAt_) {
        putI64(out, at);
    }
    putI32(out, dread_);
    putBool(out, closed_);
}

bool Casebook::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('C', 'K', kCodecV1);
    const bool bound = r.boolean();
    std::vector<std::uint8_t> state(r.count(1U));
    for (std::uint8_t& one : state) {
        one = r.u8();
        if (one > top(LeadState::Followed)) {
            r.fail();
        }
    }
    std::vector<std::int64_t> heardAt(r.count(8U));
    for (std::int64_t& at : heardAt) {
        at = r.i64();
    }
    const std::int32_t dread = r.i32();
    const bool closed = r.boolean();
    if (!r.done() || bound != (raws_ != nullptr) || state.size() != heardAt.size()) {
        return false;
    }
    if (raws_ != nullptr && state.size() != raws_->leads().size()) {
        return false;
    }
    state_ = std::move(state);
    heardAt_ = std::move(heardAt);
    dread_ = dread;
    closed_ = closed;
    // PHASE 15: a save from before the Outfall turned around may hold it
    // Cold with the Drowned Hold read; it comes back Open, as a look would
    // have left it. A no-op on any image this build wrote.
    (void)settleReopens();
    return true;
}

// ---------------------------------------------------------------------------
// CorpseLoot -- "CL"
// ---------------------------------------------------------------------------

void CorpseLoot::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'C', 'L', kCodecV1);
    putI32(out, actorId);
    putU32(out, takenMask);
}

bool CorpseLoot::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('C', 'L', kCodecV1);
    const std::int32_t id = r.i32();
    const std::uint32_t mask = r.u32();
    if (!r.done()) {
        return false;
    }
    actorId = id;
    takenMask = mask;
    return true;
}

// ---------------------------------------------------------------------------
// PlayerBody -- "PB"
// ---------------------------------------------------------------------------

void PlayerBody::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'P', 'B', kCodecV1);
    putI32(out, x_);
    putI32(out, y_);
    putI32(out, band_);
    putI32(out, feetZ_);
    putI32(out, static_cast<std::int32_t>(yaw_));
    putI32(out, static_cast<std::int32_t>(pitch_));
    putI64(out, steps_);
    putBool(out, spawnedLegally_);
    putI32(out, leapStepsLeft_);
    putI32(out, leapStepsTotal_);
    putI32(out, leapFromX_);
    putI32(out, leapFromY_);
    putI32(out, leapToX_);
    putI32(out, leapToY_);
    putI32(out, leapFromBand_);
    putI32(out, leapToBand_);
    putI32(out, fallBands_);
    putI32(out, landingFloor_);
    putI32(out, jumpStepsLeft_);
    putI32(out, jumpStepsTotal_);
    putI32(out, velX_);
    putI32(out, velY_);
    putI32(out, haulStepsLeft_);
    putU8(out, static_cast<std::uint32_t>(autoMove_.move));
    putI32(out, autoMove_.bands);
    putI32(out, autoMove_.tiles);
    putI32(out, crouchOffsetQ8_);
    putI32(out, landingDipOffsetQ8_);
    putI32(out, jumpBufferStepsLeft_);
    putI32(out, speedScaleQ8_);
}

bool PlayerBody::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('P', 'B', kCodecV1);
    const std::int32_t x = r.i32();
    const std::int32_t y = r.i32();
    const std::int32_t band = r.i32();
    const std::int32_t feetZ = r.i32();
    const std::int32_t yaw = r.i32();
    const std::int32_t pitch = r.i32();
    const std::int64_t steps = r.i64();
    const bool spawnedLegally = r.boolean();
    const std::int32_t leapStepsLeft = r.i32();
    const std::int32_t leapStepsTotal = r.i32();
    const std::int32_t leapFromX = r.i32();
    const std::int32_t leapFromY = r.i32();
    const std::int32_t leapToX = r.i32();
    const std::int32_t leapToY = r.i32();
    const std::int32_t leapFromBand = r.i32();
    const std::int32_t leapToBand = r.i32();
    const std::int32_t fallBands = r.i32();
    const std::int32_t landingFloor = r.i32();
    const std::int32_t jumpStepsLeft = r.i32();
    const std::int32_t jumpStepsTotal = r.i32();
    const std::int32_t velX = r.i32();
    const std::int32_t velY = r.i32();
    const std::int32_t haulStepsLeft = r.i32();
    RoofResult autoMove;
    const std::uint8_t move = r.u8();
    autoMove.bands = r.i32();
    autoMove.tiles = r.i32();
    const std::int32_t crouchOffset = r.i32();
    const std::int32_t landingDipOffset = r.i32();
    const std::int32_t jumpBufferStepsLeft = r.i32();
    const std::int32_t speedScale = r.i32();
    if (!r.done() || move > top(RoofMove::Winded) || speedScale < 64 || speedScale > 512 ||
        steps < 0) {
        return false;
    }
    autoMove.move = static_cast<RoofMove>(move);
    x_ = x;
    y_ = y;
    band_ = band;
    feetZ_ = feetZ;
    yaw_ = static_cast<Angle>(yaw);
    pitch_ = static_cast<Angle>(pitch);
    steps_ = steps;
    spawnedLegally_ = spawnedLegally;
    leapStepsLeft_ = leapStepsLeft;
    leapStepsTotal_ = leapStepsTotal;
    leapFromX_ = leapFromX;
    leapFromY_ = leapFromY;
    leapToX_ = leapToX;
    leapToY_ = leapToY;
    leapFromBand_ = leapFromBand;
    leapToBand_ = leapToBand;
    fallBands_ = fallBands;
    landingFloor_ = landingFloor;
    jumpStepsLeft_ = jumpStepsLeft;
    jumpStepsTotal_ = jumpStepsTotal;
    velX_ = velX;
    velY_ = velY;
    haulStepsLeft_ = haulStepsLeft;
    autoMove_ = autoMove;
    crouchOffsetQ8_ = crouchOffset;
    landingDipOffsetQ8_ = landingDipOffset;
    jumpBufferStepsLeft_ = jumpBufferStepsLeft;
    speedScaleQ8_ = speedScale;
    return true;
}

// ---------------------------------------------------------------------------
// Haggle -- "HG"
// ---------------------------------------------------------------------------

void Haggle::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'H', 'G', kCodecV1);
    putI32(out, terms_.basePrice);
    putU8(out, static_cast<std::uint32_t>(terms_.attitude));
    putI32(out, terms_.playerSkill);
    putI32(out, terms_.merchantSkill);
    putU8(out, static_cast<std::uint32_t>(terms_.goods));
    putI32(out, terms_.guildPercent);
    putI32(out, terms_.maxSellReserve);
    putBool(out, active_);
    putI32(out, asking_);
    putI32(out, reserve_);
    putI32(out, patience_);
    putI32(out, rounds_);
    putI32(out, settled_);
    putI32(out, lastEffort_);
    putU8(out, static_cast<std::uint32_t>(outcome_));
    putU8(out, static_cast<std::uint32_t>(lastDeed_));
}

bool Haggle::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('H', 'G', kCodecV1);
    HaggleTerms terms;
    terms.basePrice = r.i32();
    const std::uint8_t attitude = r.u8();
    terms.playerSkill = r.i32();
    terms.merchantSkill = r.i32();
    const std::uint8_t goods = r.u8();
    terms.guildPercent = r.i32();
    terms.maxSellReserve = r.i32();
    const bool active = r.boolean();
    const std::int32_t asking = r.i32();
    const std::int32_t reserve = r.i32();
    const std::int32_t patience = r.i32();
    const std::int32_t rounds = r.i32();
    const std::int32_t settled = r.i32();
    const std::int32_t lastEffort = r.i32();
    const std::uint8_t outcome = r.u8();
    const std::uint8_t lastDeed = r.u8();
    if (!r.done() || attitude > top(Attitude::Kin) || goods > top(Goods::SellItem) ||
        outcome > top(HaggleOutcome::WalkedOut) || lastDeed >= kDeedCount) {
        return false;
    }
    terms.attitude = static_cast<Attitude>(attitude);
    terms.goods = static_cast<Goods>(goods);
    terms_ = terms;
    active_ = active;
    asking_ = asking;
    reserve_ = reserve;
    patience_ = patience;
    rounds_ = rounds;
    settled_ = settled;
    lastEffort_ = lastEffort;
    outcome_ = static_cast<HaggleOutcome>(outcome);
    lastDeed_ = static_cast<Deed>(lastDeed);
    return true;
}

// ---------------------------------------------------------------------------
// Actor -- "AC"
// ---------------------------------------------------------------------------

void Actor::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'A', 'C', kCodecV1);
    // Identity first, so a decode can check it is landing on the right body.
    putI32(out, id_);
    putU8(out, static_cast<std::uint32_t>(role_));
    putI32(out, x_);
    putI32(out, y_);
    putI32(out, band_);
    putI32(out, static_cast<std::int32_t>(facing_));
    putI32(out, destX_);
    putI32(out, destY_);
    putI32(out, destBand_);
    putI32(out, nextX_);
    putI32(out, nextY_);
    putI32(out, nextBand_);
    putU8(out, static_cast<std::uint32_t>(activity_));
    putI32(out, hp_);
    putI32(out, hpMax_);
    putU8(out, static_cast<std::uint32_t>(weapon_));
    putU8(out, static_cast<std::uint32_t>(intent_));
    putI32(out, coin_);
    putI32(out, npcSwingTimer_);
    putI32(out, npcSwingSeq_);
    putI32(out, npcWindup_);
    putI32(out, npcStagger_);
    putBool(out, npcGuard_);
    putBool(out, npcWindupHard_);
    putU64(out, npcPendingRoll_);
    putBool(out, routing_);
    // NOT STORED: name_, epithet_ and schedule_. All three are the roster's,
    // written once by Tavern::buildRoster and never touched again, so the
    // freshly built actor this decodes onto already holds them.
}

bool Actor::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('A', 'C', kCodecV1);
    const std::int32_t id = r.i32();
    const std::uint8_t role = r.u8();
    const std::int32_t x = r.i32();
    const std::int32_t y = r.i32();
    const std::int32_t band = r.i32();
    const std::int32_t facing = r.i32();
    const std::int32_t destX = r.i32();
    const std::int32_t destY = r.i32();
    const std::int32_t destBand = r.i32();
    const std::int32_t nextX = r.i32();
    const std::int32_t nextY = r.i32();
    const std::int32_t nextBand = r.i32();
    const std::uint8_t activity = r.u8();
    const std::int32_t hp = r.i32();
    const std::int32_t hpMax = r.i32();
    const std::uint8_t weapon = r.u8();
    const std::uint8_t intent = r.u8();
    const std::int32_t coin = r.i32();
    const std::int32_t swingTimer = r.i32();
    const std::int32_t swingSeq = r.i32();
    const std::int32_t windup = r.i32();
    const std::int32_t stagger = r.i32();
    const bool guard = r.boolean();
    const bool windupHard = r.boolean();
    const std::uint64_t pendingRoll = r.u64();
    const bool routing = r.boolean();
    if (!r.done() || id != id_ || role != static_cast<std::uint8_t>(role_) ||
        activity > top(Activity::Dead) || weapon > top(Weapon::Edged) ||
        intent > top(Intent::Kill)) {
        return false;
    }
    x_ = x;
    y_ = y;
    band_ = band;
    facing_ = static_cast<Angle>(facing);
    destX_ = destX;
    destY_ = destY;
    destBand_ = destBand;
    nextX_ = nextX;
    nextY_ = nextY;
    nextBand_ = nextBand;
    activity_ = static_cast<Activity>(activity);
    hp_ = hp;
    hpMax_ = hpMax;
    weapon_ = static_cast<Weapon>(weapon);
    intent_ = static_cast<Intent>(intent);
    coin_ = coin;
    npcSwingTimer_ = swingTimer;
    npcSwingSeq_ = swingSeq;
    npcWindup_ = windup;
    npcStagger_ = stagger;
    npcGuard_ = guard;
    npcWindupHard_ = windupHard;
    npcPendingRoll_ = pendingRoll;
    routing_ = routing;
    return true;
}

// ---------------------------------------------------------------------------
// DialogueDirector -- "DD"
// ---------------------------------------------------------------------------

void DialogueDirector::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'D', 'D', kCodecV1);
    // The sub-ledgers, each its own image, in the order hashInto folds them.
    putBlob(out, ledger_.encode());
    std::vector<std::uint8_t> scratch;
    skills_.encodeSave(scratch);
    putBlob(out, scratch);
    scratch.clear();
    haggle_.encodeSave(scratch);
    putBlob(out, scratch);
    putBlob(out, standings_.encode());
    scratch.clear();
    journal_.encodeSave(scratch);
    putBlob(out, scratch);
    // grimoire_: NOT HERE. It travels in Tavern::encodeSpellState's SP image,
    // beside the equipped crafting and the quick bar that point into it.
    putBlob(out, crimes_.encode());
    scratch.clear();
    board_.encodeSave(scratch);
    putBlob(out, scratch);
    scratch.clear();
    radiant_.encodeSave(scratch);
    putBlob(out, scratch);
    scratch.clear();
    bench_.encodeSave(scratch);
    putBlob(out, scratch);
    putBlob(out, learnedTopics_.encode());
    putBlob(out, journalLog_.encode());

    // The conversation scalars. open_, menu_ and topics_ are NOT stored: a
    // save is taken with the conversation closed (Tavern::canSave), which is
    // false / Root / empty, and that is what decode writes. What close()
    // leaves behind and the hash still folds -- who was last spoken to, his
    // purse, the counters, the attitude, the dialled tone -- is stored.
    putI32(out, speaker_.actorId);
    putI32(out, speaker_.purse);
    putI32(out, conversations_);
    putI32(out, talkIndex_);
    putU8(out, static_cast<std::uint32_t>(attitude_));
    putU8(out, static_cast<std::uint32_t>(tone_));
    putI32(out, secondOfDay_);
    putI32(out, playerCoin_);
    putI32(out, elapsedTurn_);
    putStr(out, forgeQuestId_);
    putI32(out, forgeStage_);
    // NOT STORED, all re-fed by whoever opens the next conversation and never
    // read with none open: the rest of speaker_ (open() rebuilds it whole),
    // greeting_/greetingKey_/lastLine_, counter_ and the item-haggle fields
    // and pendingHaggleDeed_ (close() clears them, or leaves them unread),
    // and the session-fed context -- groundPlot_/groundPlotName_,
    // vacantPlot_/vacantPlotName_, evictionStage_/evictionQuietWork_, the
    // speaker's site. And the raws, which the director was loaded with:
    // barks_, notables_, factions_, quests_, spellbook_, contractRaws_,
    // radiantRaws_, topicCatalog_.
}

bool DialogueDirector::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('D', 'D', kCodecV1);
    const std::span<const std::uint8_t> ledgerBytes = r.blob();
    const std::span<const std::uint8_t> skillBytes = r.blob();
    const std::span<const std::uint8_t> haggleBytes = r.blob();
    const std::span<const std::uint8_t> standingBytes = r.blob();
    const std::span<const std::uint8_t> journalBytes = r.blob();
    const std::span<const std::uint8_t> crimeBytes = r.blob();
    const std::span<const std::uint8_t> boardBytes = r.blob();
    const std::span<const std::uint8_t> radiantBytes = r.blob();
    const std::span<const std::uint8_t> benchBytes = r.blob();
    const std::span<const std::uint8_t> topicBytes = r.blob();
    const std::span<const std::uint8_t> logBytes = r.blob();
    const std::int32_t speakerId = r.i32();
    const std::int32_t speakerPurse = r.i32();
    const std::int32_t conversations = r.i32();
    const std::int32_t talkIndex = r.i32();
    const std::uint8_t attitude = r.u8();
    const std::uint8_t tone = r.u8();
    const std::int32_t secondOfDay = r.i32();
    const std::int32_t playerCoin = r.i32();
    const std::int32_t elapsedTurn = r.i32();
    std::string forgeQuestId = r.str();
    const std::int32_t forgeStage = r.i32();
    if (!r.done() || attitude > top(Attitude::Kin) || tone > top(Tone::Blunt)) {
        return false;
    }

    // Every sub-image into a staged copy; nothing lands until all of them do.
    SocialLedger ledger;
    if (!SocialLedger::decode(toVector(ledgerBytes), ledger)) {
        return false;
    }
    SkillTrack skills = skills_;
    Haggle haggle = haggle_;
    FactionLedger standings = standings_;
    QuestJournal journal;
    CrimeLedger crimes;
    ContractBoard board = board_;
    RadiantBoard radiant = radiant_;
    ForgeBench bench;
    LearnedTopics learned;
    JournalLog log;
    if (!skills.decodeSave(skillBytes) || !haggle.decodeSave(haggleBytes) ||
        !FactionLedger::decode(toVector(standingBytes), standings) ||
        !journal.decodeSave(journalBytes) || !CrimeLedger::decode(toVector(crimeBytes), crimes) ||
        !board.decodeSave(boardBytes) || !radiant.decodeSave(radiantBytes) ||
        !bench.decodeSave(benchBytes) ||
        !LearnedTopics::decode(topicBytes.data(), topicBytes.size(), learned,
                               topicCatalog_.get()) ||
        !JournalLog::decode(logBytes.data(), logBytes.size(), log, topicCatalog_.get())) {
        return false;
    }

    ledger_ = std::move(ledger);
    skills_ = std::move(skills);
    haggle_ = haggle;
    standings_ = std::move(standings);
    journal_ = std::move(journal);
    crimes_ = std::move(crimes);
    board_ = std::move(board);
    radiant_ = std::move(radiant);
    bench_ = bench;
    learnedTopics_ = std::move(learned);
    journalLog_ = std::move(log);
    open_ = false;
    topics_.clear();
    menu_ = DialogueMenu::Root;
    counter_ = CounterView{};
    haggleItemId_.clear();
    haggleItemName_.clear();
    pendingItemHaggle_ = false;
    pendingHaggleEffort_ = 0;
    speaker_.actorId = speakerId;
    speaker_.purse = speakerPurse;
    conversations_ = conversations;
    talkIndex_ = talkIndex;
    attitude_ = static_cast<Attitude>(attitude);
    tone_ = static_cast<Tone>(tone);
    secondOfDay_ = secondOfDay;
    playerCoin_ = playerCoin;
    elapsedTurn_ = elapsedTurn;
    forgeQuestId_ = std::move(forgeQuestId);
    forgeStage_ = forgeStage;
    return true;
}

}  // namespace granadad::sim
