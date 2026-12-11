// PHASE 14 -- the Gilded Gull, saved and loaded.
//
// Tavern::encodeSave mirrors Tavern::hash_into (tavern.cpp) field for field,
// in the same order, so a reviewer can hold the two side by side and see
// nothing is missing. Where it stores MORE than the hash folds, the line says
// why; where it stores LESS, tavern.hpp's own block above encodeSave says why.
//
// THE PROOF is test_save_tavern.cpp: run a room, save it, load it onto a
// freshly built one, and the two hash the same -- and keep hashing the same
// for every tick after.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "granadad/sim/items.hpp"
#include "granadad/sim/save_bytes.hpp"
#include "granadad/sim/tavern.hpp"

namespace granadad::sim {

using namespace savebytes;

namespace {

constexpr std::uint8_t kTavernSaveVersion = 1;

void putImage(std::vector<std::uint8_t>& out, const std::vector<std::uint8_t>& image) {
    putBlob(out, std::span<const std::uint8_t>(image.data(), image.size()));
}

}  // namespace

bool Tavern::canSave() const noexcept {
    return !dialogue_.isOpen();
}

void Tavern::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'T', 'V', kTavernSaveVersion);
    // Not hashed, but a save made against one seed and loaded into a room
    // built on another would replay different locks and different draws.
    putU64(out, worldSeed_);

    // --- in hash_into order ------------------------------------------------
    putU32(out, static_cast<std::uint32_t>(actors_.size()));
    std::vector<std::uint8_t> scratch;
    for (const Actor& actor : actors_) {
        scratch.clear();
        actor.encodeSave(scratch);
        putImage(out, scratch);
    }
    putI32(out, timeOfDay_);
    putI32(out, playerX_);
    putI32(out, playerY_);
    putI32(out, playerBand_);
    putBool(out, playerKnown_);
    putU8(out, static_cast<std::uint32_t>(playerWeapon_));
    putU8(out, static_cast<std::uint32_t>(playerIntent_));
    putI32(out, playerHp_);
    // Not hashed; the ceiling every heal and the HUD read.
    putI32(out, playerHpMax_);
    putBool(out, playerFloored_);
    putI32(out, playerCoin_);
    putI32(out, playerDrinks_);
    putI32(out, playerActionSeq_);
    putI32(out, shoveX_);
    putI32(out, shoveY_);
    putI32(out, drinkStock_);
    putI32(out, rentedRoom_);
    putU8(out, static_cast<std::uint32_t>(standing_));
    putI32(out, offences_);
    putI32(out, warningsGiven_);
    putI32(out, timesEjected_);
    putI64(out, warnedAtTick_);
    putI64(out, barredUntilTick_);
    putI32(out, respondingBouncerId_);
    putU8(out, static_cast<std::uint32_t>(escalation_));
    putBool(out, escalationSeen_);
    putU32(out, static_cast<std::uint32_t>(brawlers_.size()));
    for (const std::int32_t id : brawlers_) {
        putI32(out, id);
    }
    putI32(out, negotiatedDrink_);
    putI32(out, negotiatedRoom_);
    putI32(out, talkingToId_);
    putI32(out, crackedBoxes_);
    putI32(out, balesInSnug_);
    putI32(out, highestBand_);
    putU32(out, static_cast<std::uint32_t>(baleGoods_.size()));
    for (const Contraband good : baleGoods_) {
        putU8(out, static_cast<std::uint32_t>(good));
    }
    putI32(out, scalpedVermin_);
    scratch.clear();
    stealth_.encodeSave(scratch);
    putImage(out, scratch);
    scratch.clear();
    picking_.encodeSave(scratch);
    putImage(out, scratch);
    putI32(out, pickingRoom_);
    putI32(out, picks_);
    putI32(out, openedLocks_);
    putI32(out, jammedLocks_);
    putI32(out, forcedLocks_);
    putU8(out, static_cast<std::uint32_t>(watchStance_));
    putU8(out, static_cast<std::uint32_t>(watchCause_));
    putI32(out, watchmanId_);
    putI64(out, noticedAtTick_);
    putI32(out, startedAt_);
    putBool(out, arrestRelease_);
    putBool(out, wasInside_);
    putI64(out, elapsed_);
    putI32(out, lastBlowBy_);
    putBool(out, defeatRelease_);
    putBool(out, playerBlocking_);
    putI32(out, blowsBlocked_);
    putI32(out, static_cast<std::int32_t>(playerYaw_));
    putU8(out, static_cast<std::uint32_t>(combatState_));
    putI32(out, chargeSteps_);
    putI32(out, recoverySteps_);
    putBool(out, sightlineFlag_);
    putBool(out, playerPresentsAsWielder_);
    putBool(out, handsUp_);
    putI32(out, lowerTimer_);
    putI32(out, recoilSteps_);
    putI32(out, blockStaggerSteps_);
    // The cast: equipped crafting, cooldown, trickles, quick bar, holds,
    // bolts, morale holds (HLD1 and SP11 tails included) -- and the grimoire
    // they all point into. The SP v1 image phase 11 already wrote.
    putImage(out, encodeSpellState());
    scratch.clear();
    playerAttributes_.encodeSave(scratch);
    putImage(out, scratch);
    scratch.clear();
    fatigue_.encodeSave(scratch);
    putImage(out, scratch);
    putImage(out, kit_.encode(items_));
    putImage(out, shopStock_.encode());
    putImage(out, encodeGround(ground_, items_));
    putU32(out, static_cast<std::uint32_t>(corpseLoot_.size()));
    for (const CorpseLoot& loot : corpseLoot_) {
        scratch.clear();
        loot.encodeSave(scratch);
        putImage(out, scratch);
    }
    putI32(out, blowsTurned_);
    putI32(out, lastTurned_);
    putImage(out, nemesis_.encode());
    scratch.clear();
    dialogue_.encodeSave(scratch);
    putImage(out, scratch);

    // --- not hashed, still read by the next tick ---------------------------
    // tick_: the Watch's look cadence and the grace clock both read it
    // between engine ticks, and rng_ is rebound to it on load.
    putI64(out, tick_);
    // The session's talk clock (setTalkClock), -1 when unset.
    putI64(out, talkClock_);
    // What was last SAID -- unhashed lines the HUD keeps showing.
    putStr(out, lastWarning_);
    putStr(out, lastDemand_);
    putStr(out, lastJoin_);
    putStr(out, lastFlee_);
    // PHASE 15: the Persona isn't in here. It rides its own optional "PRSN"
    // section (session_save.cpp), so this one is byte-for-byte Phase 14's.

    // NOT STORED, one line each:
    //   equippedSpellId_, castCoolUntil_, quickSlotIds_, trickles_,
    //   heldEffects_, bolts_, nextBoltId_, moraleHolds_ -- all inside the SP
    //     image above, which is where phase 11 already put them.
    //   boltImpacts_ -- the render's mailbox, drained every step; cleared.
    //   lastArrest_, lastServed_, lastDefeat_, runEnd_ -- reports, read the
    //     step they are raised; derived from state that IS stored.
    //   rng_ -- counter-based, rebound to tick_ on load.
    //   id_, worldSeed_ (checked, not restored), tiles_, path_ (scratch),
    //     items_, shops_, picksItem_, baleItem_ -- the constructor's.
    //   roll_, wardPeople_ -- borrowed; the session re-attaches them.
}

bool Tavern::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    r.head('T', 'V', kTavernSaveVersion);
    if (r.u64() != worldSeed_) {
        return false;
    }
    // The roster: one image per body, onto a copy of this room's own.
    if (r.u32() != static_cast<std::uint32_t>(actors_.size())) {
        return false;
    }
    std::vector<Actor> actors = actors_;
    for (Actor& actor : actors) {
        if (!actor.decodeSave(r.blob())) {
            return false;
        }
    }
    const std::int32_t timeOfDay = r.i32();
    const std::int32_t playerX = r.i32();
    const std::int32_t playerY = r.i32();
    const std::int32_t playerBand = r.i32();
    const bool playerKnown = r.boolean();
    const std::uint8_t playerWeapon = r.u8();
    const std::uint8_t playerIntent = r.u8();
    const std::int32_t playerHp = r.i32();
    const std::int32_t playerHpMax = r.i32();
    const bool playerFloored = r.boolean();
    const std::int32_t playerCoin = r.i32();
    const std::int32_t playerDrinks = r.i32();
    const std::int32_t playerActionSeq = r.i32();
    const std::int32_t shoveX = r.i32();
    const std::int32_t shoveY = r.i32();
    const std::int32_t drinkStock = r.i32();
    const std::int32_t rentedRoom = r.i32();
    const std::uint8_t standing = r.u8();
    const std::int32_t offences = r.i32();
    const std::int32_t warningsGiven = r.i32();
    const std::int32_t timesEjected = r.i32();
    const std::int64_t warnedAtTick = r.i64();
    const std::int64_t barredUntilTick = r.i64();
    const std::int32_t respondingBouncerId = r.i32();
    const std::uint8_t escalation = r.u8();
    const bool escalationSeen = r.boolean();
    std::vector<std::int32_t> brawlers(r.count(4U));
    for (std::int32_t& id : brawlers) {
        id = r.i32();
    }
    const std::int32_t negotiatedDrink = r.i32();
    const std::int32_t negotiatedRoom = r.i32();
    const std::int32_t talkingToId = r.i32();
    const std::int32_t crackedBoxes = r.i32();
    const std::int32_t balesInSnug = r.i32();
    const std::int32_t highestBand = r.i32();
    if (r.u32() != static_cast<std::uint32_t>(baleGoods_.size())) {
        return false;
    }
    std::array<Contraband, static_cast<std::size_t>(kBalesPerNight)> baleGoods{};
    for (Contraband& good : baleGoods) {
        const std::uint8_t raw = r.u8();
        if (raw >= kContrabandCount) {
            return false;
        }
        good = static_cast<Contraband>(raw);
    }
    const std::int32_t scalpedVermin = r.i32();
    StealthState stealth;
    if (!stealth.decodeSave(r.blob())) {
        return false;
    }
    Lockpicking picking;
    if (!picking.decodeSave(r.blob())) {
        return false;
    }
    const std::int32_t pickingRoom = r.i32();
    const std::int32_t picks = r.i32();
    const std::int32_t openedLocks = r.i32();
    const std::int32_t jammedLocks = r.i32();
    const std::int32_t forcedLocks = r.i32();
    const std::uint8_t watchStance = r.u8();
    const std::uint8_t watchCause = r.u8();
    const std::int32_t watchmanId = r.i32();
    const std::int64_t noticedAtTick = r.i64();
    const std::int32_t startedAt = r.i32();
    const bool arrestRelease = r.boolean();
    const bool wasInside = r.boolean();
    const std::int64_t elapsed = r.i64();
    const std::int32_t lastBlowBy = r.i32();
    const bool defeatRelease = r.boolean();
    const bool playerBlocking = r.boolean();
    const std::int32_t blowsBlocked = r.i32();
    const std::int32_t playerYaw = r.i32();
    const std::uint8_t combatState = r.u8();
    const std::int32_t chargeSteps = r.i32();
    const std::int32_t recoverySteps = r.i32();
    const bool sightlineFlag = r.boolean();
    const bool presentsAsWielder = r.boolean();
    const bool handsUp = r.boolean();
    const std::int32_t lowerTimer = r.i32();
    const std::int32_t recoilSteps = r.i32();
    const std::int32_t blockStaggerSteps = r.i32();
    const std::span<const std::uint8_t> spellBytes = r.blob();
    AttributeBlock attributes;
    if (!attributes.decodeSave(r.blob())) {
        return false;
    }
    PlayerFatigue fatigue;
    if (!fatigue.decodeSave(r.blob())) {
        return false;
    }
    Kit kit;
    if (!Kit::decode(toVector(r.blob()), items_, kit)) {
        return false;
    }
    ShopLedger shopStock = shopStock_;
    const std::span<const std::uint8_t> shopBytes = r.blob();
    if (!shopStock.decode(shopBytes.data(), shopBytes.size())) {
        return false;
    }
    std::vector<GroundItem> ground;
    if (!decodeGround(toVector(r.blob()), items_, ground)) {
        return false;
    }
    std::vector<CorpseLoot> corpseLoot(r.count(4U));
    for (CorpseLoot& loot : corpseLoot) {
        if (!loot.decodeSave(r.blob())) {
            return false;
        }
    }
    const std::int32_t blowsTurned = r.i32();
    const std::int32_t lastTurned = r.i32();
    NemesisBook nemesis = nemesis_;
    if (!NemesisBook::decode(toVector(r.blob()), nemesis)) {
        return false;
    }
    // The director is staged on a copy: its own decode is atomic, but it
    // commits in place, and the SP decode below is the one that has to be
    // last.
    DialogueDirector dialogue = dialogue_;
    if (!dialogue.decodeSave(r.blob())) {
        return false;
    }
    const std::int64_t tick = r.i64();
    const std::int64_t talkClock = r.i64();
    std::string lastWarning = r.str();
    std::string lastDemand = r.str();
    std::string lastJoin = r.str();
    std::string lastFlee = r.str();

    if (!r.done() || playerWeapon > static_cast<std::uint8_t>(Weapon::Edged) ||
        playerIntent > static_cast<std::uint8_t>(Intent::Kill) ||
        standing > static_cast<std::uint8_t>(Standing::Barred) ||
        escalation > static_cast<std::uint8_t>(FightClass::Lethal) ||
        watchStance > static_cast<std::uint8_t>(WatchStance::Taken) ||
        watchCause > static_cast<std::uint8_t>(WatchCause::Violence) ||
        combatState > static_cast<std::uint8_t>(PlayerCombatState::Recovery) ||
        timeOfDay < 0 || timeOfDay >= kSecondsPerDay || playerHpMax < 1 || tick < 0) {
        return false;
    }
    // Ascending, strictly -- joinBrawl keeps it that way and binary-searches it.
    for (std::size_t i = 1; i < brawlers.size(); ++i) {
        if (brawlers[i - 1] >= brawlers[i]) {
            return false;
        }
    }

    // THE LAST FALLIBLE STEP, and the only one that commits as it goes: the
    // SP image lands the grimoire, the cast clocks, the holds and the bolts
    // straight onto this room (and re-derives the wind's ceiling, which the
    // saved fatigue below overwrites). Nothing else has been touched yet, so
    // a refusal here still leaves the room as it was.
    if (!decodeSpellState(spellBytes.data(), spellBytes.size())) {
        return false;
    }
    // The grimoire the SP image just restored lives on the director; carry it
    // onto the staged one before that replaces this one.
    dialogue.grimoire() = dialogue_.grimoire();

    // --- commit: nothing below can fail ------------------------------------
    actors_ = std::move(actors);
    timeOfDay_ = timeOfDay;
    playerX_ = playerX;
    playerY_ = playerY;
    playerBand_ = playerBand;
    playerKnown_ = playerKnown;
    playerWeapon_ = static_cast<Weapon>(playerWeapon);
    playerIntent_ = static_cast<Intent>(playerIntent);
    playerHp_ = playerHp;
    playerHpMax_ = playerHpMax;
    playerFloored_ = playerFloored;
    playerCoin_ = playerCoin;
    playerDrinks_ = playerDrinks;
    playerActionSeq_ = playerActionSeq;
    shoveX_ = shoveX;
    shoveY_ = shoveY;
    drinkStock_ = drinkStock;
    rentedRoom_ = rentedRoom;
    standing_ = static_cast<Standing>(standing);
    offences_ = offences;
    warningsGiven_ = warningsGiven;
    timesEjected_ = timesEjected;
    warnedAtTick_ = warnedAtTick;
    barredUntilTick_ = barredUntilTick;
    respondingBouncerId_ = respondingBouncerId;
    escalation_ = static_cast<FightClass>(escalation);
    escalationSeen_ = escalationSeen;
    brawlers_ = std::move(brawlers);
    negotiatedDrink_ = negotiatedDrink;
    negotiatedRoom_ = negotiatedRoom;
    talkingToId_ = talkingToId;
    crackedBoxes_ = crackedBoxes;
    balesInSnug_ = balesInSnug;
    highestBand_ = highestBand;
    baleGoods_ = baleGoods;
    scalpedVermin_ = scalpedVermin;
    stealth_ = stealth;
    picking_ = picking;
    pickingRoom_ = pickingRoom;
    picks_ = picks;
    openedLocks_ = openedLocks;
    jammedLocks_ = jammedLocks;
    forcedLocks_ = forcedLocks;
    watchStance_ = static_cast<WatchStance>(watchStance);
    watchCause_ = static_cast<WatchCause>(watchCause);
    watchmanId_ = watchmanId;
    noticedAtTick_ = noticedAtTick;
    startedAt_ = startedAt;
    arrestRelease_ = arrestRelease;
    wasInside_ = wasInside;
    elapsed_ = elapsed;
    lastBlowBy_ = lastBlowBy;
    defeatRelease_ = defeatRelease;
    playerBlocking_ = playerBlocking;
    blowsBlocked_ = blowsBlocked;
    playerYaw_ = static_cast<Angle>(playerYaw);
    combatState_ = static_cast<PlayerCombatState>(combatState);
    chargeSteps_ = chargeSteps;
    recoverySteps_ = recoverySteps;
    sightlineFlag_ = sightlineFlag;
    playerPresentsAsWielder_ = presentsAsWielder;
    // The face is the "PRSN" section's to put back, after this one.
    persona_ = Persona{};
    lastGuiseBreak_ = GuiseBreak::None;
    guiseBreakLine_.clear();
    handsUp_ = handsUp;
    lowerTimer_ = lowerTimer;
    recoilSteps_ = recoilSteps;
    blockStaggerSteps_ = blockStaggerSteps;
    playerAttributes_ = attributes;
    fatigue_ = fatigue;
    kit_ = std::move(kit);
    shopStock_ = std::move(shopStock);
    ground_ = std::move(ground);
    corpseLoot_ = std::move(corpseLoot);
    // PHASE 15+ (A3): the stash isn't in TVRN; the session's STSH puts it
    // back after this, when the save has one.
    corpseStash_.clear();
    blowsTurned_ = blowsTurned;
    lastTurned_ = lastTurned;
    nemesis_ = std::move(nemesis);
    dialogue_ = std::move(dialogue);
    tick_ = tick;
    talkClock_ = talkClock;
    lastWarning_ = std::move(lastWarning);
    lastDemand_ = std::move(lastDemand);
    lastJoin_ = std::move(lastJoin);
    lastFlee_ = std::move(lastFlee);

    // Rebound, not stored: the source is (seed, salt, tick) and nothing else.
    // A player action between this load and the next engine tick draws off
    // the same prefix it would have in the saved run.
    rng_.begin_tick(static_cast<std::uint64_t>(tick_));
    // The reports are the session's to read on the step they are raised; a
    // freshly loaded room has raised none. Every fact in them is derived from
    // state stored above (the crime ledger's executed_ is the run's end).
    lastArrest_ = ArrestReport{};
    lastServed_ = SentenceReport{};
    runEnd_ = RunEnd{};
    lastDefeat_ = Rise{};
    return true;
}

// ---------------------------------------------------------------------------
// PHASE 15+ (A3): what's been put on bodies -- "CS" v1, its own optional
// section (the session's STSH), so TVRN's layout and every old save stand.
// ---------------------------------------------------------------------------

void Tavern::encodeCorpseStash(std::vector<std::uint8_t>& out) const {
    putHead(out, 'C', 'S', 1);
    putU32(out, static_cast<std::uint32_t>(corpseStash_.size()));
    for (const CorpseStash& stack : corpseStash_) {
        putI32(out, stack.actorId);
        const ItemDef* item = items_.at(stack.item);
        putStr(out, item != nullptr ? std::string_view(item->id) : std::string_view());
        putI32(out, stack.count);
        putI32(out, stack.stolen);
    }
}

bool Tavern::decodeCorpseStash(std::span<const std::uint8_t> in) {
    Reader r(in);
    if (!r.head('C', 'S', 1)) {
        return false;
    }
    const std::uint32_t n = r.u32();
    if (!r.ok() || n > 4096U) {
        return false;
    }
    std::vector<CorpseStash> stash;
    stash.reserve(n);
    for (std::uint32_t i = 0; i < n; ++i) {
        CorpseStash stack;
        stack.actorId = r.i32();
        const std::string id = r.str();
        stack.count = r.i32();
        stack.stolen = r.i32();
        stack.item = items_.indexOf(id);
        if (!r.ok() || stack.item < 0 || stack.count < 0 || stack.stolen < 0 ||
            stack.stolen > stack.count || actorById(stack.actorId) == nullptr) {
            return false;
        }
        stash.push_back(stack);
    }
    if (!r.done()) {
        return false;
    }
    corpseStash_ = std::move(stash);
    return true;
}

}  // namespace granadad::sim
