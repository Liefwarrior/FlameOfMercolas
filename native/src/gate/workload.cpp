#include "granadad/gate/workload.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "granadad/content/ascii.hpp"
#include "granadad/content/content_dir.hpp"
#include "granadad/content/coords.hpp"
#include "granadad/content/lanes.hpp"
#include "granadad/content/world.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/sim/compound.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/engine.hpp"
#include "granadad/sim/engine_error.hpp"
#include "granadad/sim/notables.hpp"
#include "granadad/sim/fixed.hpp"
#include "granadad/sim/player.hpp"
#include "granadad/sim/rng.hpp"
#include "granadad/sim/save_bytes.hpp"
#include "granadad/sim/savefile.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/world_hash.hpp"

namespace granadad::gate {
namespace {

using content::dec;
using content::hex64;
using content::padLeft;
using content::padRight;

namespace sb = sim::savebytes;

/// A signed integer, formatted without libc for the same reason everything else
/// in this report is: the bytes are compared across two toolchains.
[[nodiscard]] std::string signed_dec(std::int32_t value) {
    if (value < 0) {
        return "-" + dec(static_cast<std::uint64_t>(-static_cast<std::int64_t>(value)));
    }
    return dec(static_cast<std::uint64_t>(value));
}

/// The global tile index of a packed world position.
[[nodiscard]] std::size_t tile_of(const content::Coords& coords, std::int32_t pos) noexcept {
    return content::World::tileIndex(static_cast<std::size_t>(coords.chunkIndex(pos)),
                                     static_cast<std::size_t>(content::Coords::localIdx(pos)));
}

/// Whether a tile can be stood on: a real floor or open air in a chunk that is
/// not part of the immutable VOID border ring.
[[nodiscard]] bool walkable(const content::World& world, std::int32_t pos) {
    const std::int32_t chunk = world.coords().chunkIndex(pos);
    if (world.coords().isVoidBorder(chunk)) {
        return false;
    }
    const content::TileForm form = world.form(tile_of(world.coords(), pos));
    return form == content::TileForm::Floor || form == content::TileForm::Open;
}

// The eight compass steps, in a fixed order that is part of the hash.
constexpr std::array<std::int32_t, 8> kStepX = {1, 1, 0, -1, -1, -1, 0, 1};
constexpr std::array<std::int32_t, 8> kStepY = {0, 1, 1, 1, 0, -1, -1, -1};

// ---------------------------------------------------------------------------
// heartbeat -- phase tick-begin
// ---------------------------------------------------------------------------

class HeartbeatSystem final : public sim::SimulationSystem {
public:
    [[nodiscard]] const sim::SystemId& id() const noexcept override { return id_; }
    [[nodiscard]] sim::TickPhase phase() const noexcept override {
        return sim::TickPhase::TickBegin;
    }

    void tick(const sim::TickContext& context) override {
        ++ticks_;
        last_tick_ = context.tick();
        // Deliberately draws nothing. A system that consumes no randomness must
        // still be able to hold state and still be hashed, and the Java's only
        // other production system is exactly this shape.
    }

    void hash_into(sim::HashSink& sink) const override {
        sink.put_long(static_cast<std::uint64_t>(ticks_));
        sink.put_long(static_cast<std::uint64_t>(last_tick_));
    }

    [[nodiscard]] std::int64_t ticks() const noexcept { return ticks_; }

    // PHASE 14. The synthetic systems carry codecs of their own, the same
    // read-everything-then-commit shape the real ones have, so the save-load
    // gate saves EVERY registered system and skips none.
    void encode(std::vector<std::uint8_t>& out) const {
        sb::putHead(out, 'H', 'B', 1);
        sb::putI64(out, ticks_);
        sb::putI64(out, last_tick_);
    }
    [[nodiscard]] bool decode(std::span<const std::uint8_t> in) {
        sb::Reader r(in);
        if (!r.head('H', 'B', 1)) {
            return false;
        }
        const std::int64_t ticks = r.i64();
        const std::int64_t last = r.i64();
        if (!r.done()) {
            return false;
        }
        ticks_ = ticks;
        last_tick_ = last;
        return true;
    }

private:
    sim::SystemId id_ = sim::SystemId::of("heartbeat");
    std::int64_t ticks_ = 0;
    std::int64_t last_tick_ = 0;
};

// ---------------------------------------------------------------------------
// drift -- phase actors
// ---------------------------------------------------------------------------

class DriftSystem final : public sim::SimulationSystem {
public:
    struct Walker {
        std::int32_t cell = 0;
        std::int32_t moves = 0;
        std::int32_t blocked = 0;
        std::int32_t chatter = 0;
    };

    DriftSystem(const content::World& world, std::int32_t count) {
        seed_walkers(world, count);
        draw_counters_.assign(walkers_.size(), 0);
    }

    [[nodiscard]] const sim::SystemId& id() const noexcept override { return id_; }
    [[nodiscard]] sim::TickPhase phase() const noexcept override { return sim::TickPhase::Actors; }

    void tick(const sim::TickContext& context) override {
        // THE DRAW SCHEDULE, and the one rule that governs it: draws are
        // APPENDED, never inserted.
        //
        // drawIndex is a per-walker, per-tick counter shared across every
        // stream and reset to zero at the top of every tick. Every value
        // depends on its index, so adding a new draw BEFORE an existing one --
        // or adding an early return that skips one that used to always
        // happen -- shifts every later index by one for that walker and
        // re-phases the whole simulation from that tick forward. A new draw
        // goes after every existing draw on every path that can reach it.
        //
        // The established idiom for "I must not draw here but must keep phase"
        // is a discarded draw: consume the index, ignore the value.
        for (std::size_t i = 0; i < draw_counters_.size(); ++i) {
            draw_counters_[i] = 0;
        }

        content::World& world = context.world();
        for (std::size_t i = 0; i < walkers_.size(); ++i) {
            Walker& walker = walkers_[i];
            const auto key = static_cast<std::uint64_t>(i);

            // Draw 0: which way.
            const std::uint64_t heading = context.draw(key, next_draw_index(i));
            const std::size_t dir = static_cast<std::size_t>(heading % 8u);
            const std::int32_t target =
                content::packed_pos::step(walker.cell, kStepX[dir], kStepY[dir], 0);
            if (walkable(world, target)) {
                walker.cell = target;
                ++walker.moves;
            } else {
                ++walker.blocked;
            }

            // Draw 1: whether this walker says something. Unconditional, so it
            // cannot re-phase depending on whether draw 0 let it move.
            const std::uint64_t chatter = context.draw(key, next_draw_index(i));
            if (sim::passes(chatter, 250)) {
                ++walker.chatter;
            }
        }
        ++ticks_;
    }

    void hash_into(sim::HashSink& sink) const override {
        // Dense index order, which is also ascending walker id. No container
        // here has an iteration order that could be an implementation detail.
        sink.put_int(static_cast<std::uint32_t>(walkers_.size()));
        for (const Walker& walker : walkers_) {
            sink.put_int(static_cast<std::uint32_t>(walker.cell));
            sink.put_int(static_cast<std::uint32_t>(walker.moves));
            sink.put_int(static_cast<std::uint32_t>(walker.blocked));
            sink.put_int(static_cast<std::uint32_t>(walker.chatter));
        }
        sink.put_long(static_cast<std::uint64_t>(ticks_));
    }

    [[nodiscard]] std::size_t count() const noexcept { return walkers_.size(); }

    // Report-only aggregates. They are recomputed rather than maintained, so a
    // bug in the accumulator cannot make the report agree with itself while
    // disagreeing with the state that gets hashed.
    [[nodiscard]] std::int64_t moves() const {
        std::int64_t sum = 0;
        for (const Walker& walker : walkers_) {
            sum += walker.moves;
        }
        return sum;
    }

    [[nodiscard]] std::int64_t blocked() const {
        std::int64_t sum = 0;
        for (const Walker& walker : walkers_) {
            sum += walker.blocked;
        }
        return sum;
    }

    [[nodiscard]] std::int64_t chatter() const {
        std::int64_t sum = 0;
        for (const Walker& walker : walkers_) {
            sum += walker.chatter;
        }
        return sum;
    }

    // PHASE 14. Every walker, by index. The per-tick draw counters are not
    // saved: tick() zeroes them before it reads one, so between ticks they
    // carry nothing.
    void encode(std::vector<std::uint8_t>& out) const {
        sb::putHead(out, 'D', 'R', 1);
        sb::putU32(out, static_cast<std::uint32_t>(walkers_.size()));
        for (const Walker& walker : walkers_) {
            sb::putI32(out, walker.cell);
            sb::putI32(out, walker.moves);
            sb::putI32(out, walker.blocked);
            sb::putI32(out, walker.chatter);
        }
        sb::putI64(out, ticks_);
    }
    [[nodiscard]] bool decode(std::span<const std::uint8_t> in) {
        sb::Reader r(in);
        if (!r.head('D', 'R', 1)) {
            return false;
        }
        // The walker count is the config's; a save with another count is
        // another run's.
        if (r.u32() != walkers_.size()) {
            return false;
        }
        std::vector<Walker> walkers(walkers_.size());
        for (Walker& walker : walkers) {
            walker.cell = r.i32();
            walker.moves = r.i32();
            walker.blocked = r.i32();
            walker.chatter = r.i32();
        }
        const std::int64_t ticks = r.i64();
        if (!r.done()) {
            return false;
        }
        walkers_ = std::move(walkers);
        ticks_ = ticks;
        return true;
    }

private:

    /// Post-increment, exactly like the Java: returns the index this draw uses
    /// and leaves the counter pointing at the next one.
    [[nodiscard]] std::int32_t next_draw_index(std::size_t walker) noexcept {
        return draw_counters_[walker]++;
    }

    /// Places walkers on the world's own walkable tiles, spread evenly through
    /// them in ascending tile order. Content-derived and content-ordered: a
    /// world that decoded differently puts them somewhere else, which is half
    /// the reason this workload is worth running on two toolchains.
    void seed_walkers(const content::World& world, std::int32_t count) {
        if (count <= 0) {
            throw sim::EngineError("the workload needs at least one walker");
        }
        const content::Coords& coords = world.coords();
        std::vector<std::int32_t> candidates;
        const std::size_t chunk_count = world.chunkCount();
        for (std::size_t chunk = 0; chunk < chunk_count; ++chunk) {
            if (coords.isVoidBorder(static_cast<std::int32_t>(chunk))) {
                continue;
            }
            for (std::int32_t local = 0; local < content::kTilesPerChunk; ++local) {
                const std::size_t tile = content::World::tileIndex(
                    chunk, static_cast<std::size_t>(local));
                const content::TileForm form = world.form(tile);
                if (form == content::TileForm::Floor || form == content::TileForm::Open) {
                    candidates.push_back(
                        coords.packedPos(static_cast<std::int32_t>(chunk), local));
                }
            }
        }
        if (candidates.empty()) {
            throw sim::EngineError("no walkable tile in this world; the workload has "
                                   "nothing to stand on");
        }
        const std::size_t wanted = static_cast<std::size_t>(count);
        const std::size_t stride = candidates.size() >= wanted ? candidates.size() / wanted : 1;
        walkers_.reserve(wanted);
        for (std::size_t k = 0; k < wanted; ++k) {
            walkers_.push_back(Walker{candidates[(k * stride) % candidates.size()], 0, 0, 0});
        }
    }

    sim::SystemId id_ = sim::SystemId::of("drift", "DRFT");
    std::vector<Walker> walkers_;
    std::vector<std::int32_t> draw_counters_;
    std::int64_t ticks_ = 0;
};

// ---------------------------------------------------------------------------
// tavern driver -- phase tick-begin
// ---------------------------------------------------------------------------
//
// The room runs on TWO clocks: it decides once a second and moves sixty times
// a second (see granadad/sim/actor.hpp). The client's loop drives both. The
// gate has only a tick, so the movement clock arrives as a system of its own,
// registered in the phase that runs BEFORE actors -- exactly the order
// Session::step uses, and for the same reason: everybody is where they are
// going to be before anybody decides anything about it.
//
// It hashes only its own tick count. The tavern's state is the tavern's to
// hash, and two systems folding the same numbers would make a divergence look
// like two divergences.

class TavernDriverSystem final : public sim::SimulationSystem {
public:
    explicit TavernDriverSystem(const sim::Tavern* tavern) noexcept
        : tavern_(const_cast<sim::Tavern*>(tavern)) {}

    [[nodiscard]] const sim::SystemId& id() const noexcept override { return id_; }
    [[nodiscard]] sim::TickPhase phase() const noexcept override {
        return sim::TickPhase::TickBegin;
    }

    void tick(const sim::TickContext& context) override {
        (void)context;
        for (std::int32_t step = 0; step < sim::kStepsPerSecond; ++step) {
            tavern_->stepMovement();
        }
        ++ticks_;

        // S5: THE WORKLOAD COMMITS CRIMES, and it does so because the S4 review
        // found that it did not. Faction state has been in the world hash since
        // S4 and the Tavern has been a registered system since S2 -- but
        // nothing in this workload ever moved a faction number, so the gate
        // compared zeros to zeros for every one of those rows and would have
        // gone green over a mirror ledger that had stopped working entirely.
        //
        // A hand in a purse every ninety seconds moves ALL of it through the
        // real path: the tally, the Watch's heat, the roofs' standing, the
        // garrison's by the mirror, the thief's own cracksmanship, the victim's
        // memory and the coin in two purses.
        if (ticks_ % 90 == 0) {
            if (tavern_->talkTo()) {
                const std::vector<sim::Topic>& topics = tavern_->dialogue().topics();
                for (std::size_t i = 0; i < topics.size(); ++i) {
                    if (topics[i].kind == sim::TopicKind::PickPocket) {
                        (void)tavern_->chooseTopic(i);
                        break;
                    }
                }
                tavern_->endConversation();
            }
        }
        // And a roof-run every four minutes. The gate has no body -- it is a
        // headless engine, not a session -- so this is REPORTED rather than
        // walked, which is the one thing in this file that reaches past the
        // player-facing verbs, and it is said out loud here rather than hidden.
        if (ticks_ % 240 == 0) {
            tavern_->dialogue().noteCrime(sim::Crime::RoofRun, false);
        }
        // S6: AND IT TAKES WORK. The contract board is hashed, and a board
        // nobody ever takes anything off is four Offered rows that never
        // change -- which is the same shape of hole S5 found in the faction
        // rows: perfectly deterministic, and proving nothing. Taking one moves
        // the state that a save would have to carry and that two runs have to
        // agree about.
        //
        // REPORTED rather than walked, like the roof-run above and for the same
        // reason: the gate is a headless engine with a player who never moves,
        // so it cannot cross a taproom to a broker. Said out loud here.
        if (ticks_ % 300 == 0) {
            sim::ContractBoard& board = tavern_->dialogue().contracts();
            for (const sim::Contract& row : board.contracts()) {
                if (row.state == sim::ContractState::Offered) {
                    (void)board.take(row.id);
                    break;
                }
            }
        }
        // RADIANT BUILD: AND IT TAKES AN ERRAND, for exactly the sentence the
        // contract block above wrote in S6 -- the radiant board is now in the
        // hash, and a board nobody ever takes anything off is four Offered
        // rows that never change: perfectly deterministic, proving nothing.
        // Populated only in a run with the district's people registered
        // (attachPeople in run_workload below); otherwise this loop walks an
        // empty vector and the tavern-only gate report stays what it was.
        //
        // REPORTED rather than walked, like everything above and for the same
        // reason. A different cadence than the contract take on purpose, so
        // the two boards' state moves out of step and a hash that conflated
        // them could not stay green by accident.
        if (ticks_ % 360 == 0) {
            sim::RadiantBoard& errands = tavern_->dialogue().radiant();
            for (const sim::RadiantObjective& row : errands.objectives()) {
                if (row.state == sim::RadiantState::Offered) {
                    (void)errands.take(row.id);
                    break;
                }
            }
        }
        // S8: AND IT LOSES A FIGHT, for exactly the reason S5 made it commit
        // crimes and S6 made it take work. The nemesis book is in the tavern's
        // hash; a workload nobody ever beats compares an empty book to an empty
        // book on every row of it, which is perfectly deterministic and proves
        // nothing at all.
        //
        // Losing one moves a rung on a real ladder, a faction's weight and its
        // rival's, an actor's weapon and intent, a memory in the social ledger
        // and -- for a gate run with the ward registered -- a charge on the
        // roll. All of it hashed, all of it compared.
        //
        // REPORTED rather than fought, like the roof-run above and for the same
        // reason: the gate is a headless engine with a player who never moves,
        // so it cannot pick a fight across a taproom. Tavern::concedeTo is the
        // same call the combat screen will make, and it is said out loud here.
        if (ticks_ % 420 == 0) {
            for (const sim::Actor& actor : tavern_->actors()) {
                if (actor.present() && actor.role() == sim::ActorRole::Patron) {
                    tavern_->concedeTo(actor.id());
                    tavern_->reviveAfterDefeat();
                    break;
                }
            }
        }
    }

    void hash_into(sim::HashSink& sink) const override {
        sink.put_long(static_cast<std::uint64_t>(ticks_));
    }

    // PHASE 14. Its tick count -- every cadence above keys off it.
    void encode(std::vector<std::uint8_t>& out) const {
        sb::putHead(out, 'T', 'D', 1);
        sb::putI64(out, ticks_);
    }
    [[nodiscard]] bool decode(std::span<const std::uint8_t> in) {
        sb::Reader r(in);
        if (!r.head('T', 'D', 1)) {
            return false;
        }
        const std::int64_t ticks = r.i64();
        if (!r.done() || ticks < 0) {
            return false;
        }
        ticks_ = ticks;
        return true;
    }

private:
    sim::SystemId id_ = sim::SystemId::of("tavern.movement", "TVMV");
    sim::Tavern* tavern_;
    std::int64_t ticks_ = 0;
};

// ---------------------------------------------------------------------------
// street assault -- phase tick-begin (STREET SENSES, the violence leg)
// ---------------------------------------------------------------------------
//
// THE NUMBER HAS TO PROVE THE BEHAVIOUR. The population workload had no player
// and called nothing that frightened anybody, so 9a's street panic -- built,
// hashed and re-blessed -- moved NOTHING in the one run the population baseline
// is taken from: the gate compared a district nobody ever startled to itself.
// The lane brief's own words: "a scripted street assault so the new number
// proves the new behaviour (a blow on the Tarwalk at 16:00 scatters the crowd
// within 8 tiles and LOS)."
//
// So this driver throws one. It runs in the SAME phase and the SAME shape as
// the tavern driver above -- TickBegin, before the Actors phase decides, so the
// crowd reacts to the fright the same tick -- and it does through the REAL
// verbs (setPlayer + alarm), never a back door: a fixed point on the Tarwalk,
// found once by the roster's own order, held for a window so the scatter is
// sustained and legible in the twin run. Draw-free and deterministic: the point
// is the first standing body on the quay by ascending id, and the window is
// absolute ticks, so run A and run B assault the same tile on the same ticks.
//
// It fires only for a run long enough to have settled first (the ward walks to
// its posts over the first minutes), which the population baseline's 7200 ticks
// always is; a short population run never reaches the window and is untouched.

class StreetAssaultDriver final : public sim::SimulationSystem {
public:
    explicit StreetAssaultDriver(const sim::WardPopulation* people) noexcept
        : people_(const_cast<sim::WardPopulation*>(people)) {}

    [[nodiscard]] const sim::SystemId& id() const noexcept override { return id_; }
    [[nodiscard]] sim::TickPhase phase() const noexcept override {
        return sim::TickPhase::TickBegin;
    }

    void tick(const sim::TickContext& context) override {
        ++ticks_;
        // STREET SENSES leg (b): the mailbox of blows thrown at the phantom
        // player is drained every tick -- the gate has no sheet to land them
        // on, and a mailbox nobody reads is the one thing this file must not
        // leave growing. Drained BEFORE the window check so a fight that
        // outlives the window is drained too. Leg (c): the Watch's mailbox the
        // same, and its ARRESTS COUNTED -- the gate has nobody to take, so the
        // arrest at reach is reported rather than served (the tavern driver's
        // own rule for the roof-run and the concession), said out loud here.
        (void)people_->takeStreetBlows();
        for (const sim::WatchEvent& event : people_->takeWatchEvents()) {
            if (event.kind == sim::WatchEventKind::Arrest) {
                arrests_ = sim::wrap_add(arrests_, 1);
                // TAKEN. Once the docker has been put down, the first arrest at
                // reach ends the assault: a man in custody throws no more
                // blows and frightens nobody, so the alarms stop and the street
                // is left to recover on the compared report.
                if (downedOnce_) {
                    arrested_ = true;
                }
            }
        }
        if (ticks_ < kFromTick || ticks_ > kToTick || arrested_) {
            return;
        }
        // The point, found ONCE and held: a person standing on the Tarwalk on
        // walking ground -- a docker where the day trades are -- and, leg (c),
        // one a WATCHMAN CAN SEE (kWatchSightTiles, same band, line of sight)
        // so the blow has a beat to answer it; failing that, the first docker
        // at all. Ascending id, deterministic and draw-free. Latched, so the
        // fright's origin stays where the blow landed while the crowd breaks
        // away from it (actFlee reads exactly that vector).
        if (!located_) {
            std::int32_t fallback = -1;
            for (const sim::WardActor& actor : people_->actors()) {
                if (!actor.visible() || !sim::isPerson(actor.type) ||
                    actor.type == sim::WardType::MilitiaWatch) {
                    continue;
                }
                if (actor.x < sim::wardplaces::kTarwalkX0 ||
                    actor.x > sim::wardplaces::kTarwalkX1 ||
                    actor.y < sim::wardplaces::kTarwalkY0 ||
                    actor.y > sim::wardplaces::kTarwalkY1) {
                    continue;
                }
                if (!people_->onWalkingGround(actor.x, actor.y, actor.band)) {
                    continue;
                }
                if (fallback < 0) {
                    fallback = actor.id;
                }
                if (people_->witnessesInSight(actor.x, actor.y, actor.band, sim::kWatchSightTiles,
                                              actor.id) > 0 &&
                    watchmanInSight(actor)) {
                    fallback = actor.id;
                    break;
                }
            }
            if (fallback >= 0) {
                const sim::WardActor& victim = *people_->byId(fallback);
                x_ = victim.x;
                y_ = victim.y;
                band_ = victim.band;
                victimId_ = victim.id;
                located_ = true;
            }
        }
        if (!located_) {
            return;
        }
        // THE BLOW ON THE TARWALK, re-asserted every tick of the window the way
        // the client re-asserts a raised blade once a second: the player stands
        // where the blow landed, and everyone who can SEE it (same band, in
        // range, line of sight -- the ward's own rule) is driven under the FLEE
        // gate. A BLOW is the widest of the three tiers a bar-fight punch would
        // never reach past the door; here it is a punch on the open quay.
        people_->setPlayer(x_, y_, band_);
        people_->alarm(x_, y_, band_, sim::alarmRadius(sim::AlarmSeverity::Blow),
                       sim::AlarmSeverity::Blow);

        // STREET SENSES leg (b): AND THE BLOW LANDS ON HIM. The docker the point
        // was found on takes a fist a tick -- the Gull's own strike() on his
        // sheet, the brawl class (Fists, Subdue: nobody dies), one draw per
        // blow on this driver's own salt (the gate's stand-in for the swing's
        // drawForPlayerAction, said out loud) -- until he goes down. Then he is
        // left alone, lies his kStreetFloorSeconds and STANDS UP at a quarter,
        // and the report shows downed= rise and fall. That is the number
        // proving "a docker struck goes down and gets up", not asserting it.
        if (!downedOnce_) {
            const sim::WardActor* victim = people_->byId(victimId_);
            if (victim != nullptr && victim->downedUntil >= 0) {
                downedOnce_ = true;
            } else if (victim != nullptr && victim->visible()) {
                sim::Fighter sheet;
                sheet.actorId = victimId_;
                sheet.weapon = sim::Weapon::Fists;
                sheet.intent = sim::Intent::Subdue;
                sheet.hp = victim->hp;
                sheet.hpMax = sim::kActorHealth;
                const std::uint64_t roll =
                    context.draw(static_cast<std::uint64_t>(victimId_), blows_);
                blows_ = sim::wrap_add(blows_, 1);
                const sim::Blow blow = sim::strike(sim::Weapon::Fists, sheet, roll);
                (void)people_->applyStreetBlow(victimId_, sheet.hp, blow, /*lethal=*/false);
            }
        }
    }

    void hash_into(sim::HashSink& sink) const override {
        // Its own tick, blow and arrest counts only: the fright, the floor and
        // the closing are the population's state to hash, and two systems
        // folding the same numbers would make one divergence look like two.
        // The tavern driver's own rule.
        sink.put_long(static_cast<std::uint64_t>(ticks_));
        sink.put_int(static_cast<std::uint32_t>(blows_));
        sink.put_int(static_cast<std::uint32_t>(arrests_));
    }

    // PHASE 14. All of it: the window, the point it latched, the victim,
    // the blows (they are the draw index) and the arrests.
    void encode(std::vector<std::uint8_t>& out) const {
        sb::putHead(out, 'S', 'A', 1);
        sb::putI64(out, ticks_);
        sb::putI32(out, x_);
        sb::putI32(out, y_);
        sb::putI32(out, band_);
        sb::putBool(out, located_);
        sb::putI32(out, victimId_);
        sb::putI32(out, blows_);
        sb::putBool(out, downedOnce_);
        sb::putI32(out, arrests_);
        sb::putBool(out, arrested_);
    }
    [[nodiscard]] bool decode(std::span<const std::uint8_t> in) {
        sb::Reader r(in);
        if (!r.head('S', 'A', 1)) {
            return false;
        }
        const std::int64_t ticks = r.i64();
        const std::int32_t x = r.i32();
        const std::int32_t y = r.i32();
        const std::int32_t band = r.i32();
        const bool located = r.boolean();
        const std::int32_t victim = r.i32();
        const std::int32_t blows = r.i32();
        const bool downed = r.boolean();
        const std::int32_t arrests = r.i32();
        const bool arrested = r.boolean();
        if (!r.done() || ticks < 0) {
            return false;
        }
        ticks_ = ticks;
        x_ = x;
        y_ = y;
        band_ = band;
        located_ = located;
        victimId_ = victim;
        blows_ = blows;
        downedOnce_ = downed;
        arrests_ = arrests;
        arrested_ = arrested;
        return true;
    }

private:
    /// Whether a watchman can see this body: the street Watch's own three
    /// clauses (same band, kWatchSightTiles, a line), asked of the roll.
    [[nodiscard]] bool watchmanInSight(const sim::WardActor& body) const {
        for (const sim::WardActor& actor : people_->actors()) {
            if (actor.type != sim::WardType::MilitiaWatch || !actor.visible() ||
                actor.band != body.band) {
                continue;
            }
            if (std::max(std::abs(actor.x - body.x), std::abs(actor.y - body.y)) >
                sim::kWatchSightTiles) {
                continue;
            }
            return true;
        }
        return false;
    }

    /// 16:30 on a 16:00-start run: past the minutes the ward spends walking to
    /// its posts, so the crowd is on the Tarwalk to be scattered.
    static constexpr std::int64_t kFromTick = 1800;
    /// Six minutes of it -- longer than a BLOW's ~80 s panic, so the scatter is
    /// sustained across the window and the recovery is visible after it.
    static constexpr std::int64_t kToTick = 2160;

    sim::SystemId id_ = sim::SystemId::of("street.assault", "STAS");
    sim::WardPopulation* people_;
    std::int64_t ticks_ = 0;
    std::int32_t x_ = 0;
    std::int32_t y_ = 0;
    std::int32_t band_ = 0;
    bool located_ = false;
    /// STREET SENSES leg (b): the docker the point was found on, the fists
    /// thrown at him (the draw index), and whether he has been put down once.
    std::int32_t victimId_ = -1;
    std::int32_t blows_ = 0;
    bool downedOnce_ = false;
    /// STREET SENSES leg (c): the Watch's arrests at reach, counted since the
    /// gate has no sheet to land one on (hash_into's own note), and the
    /// assault's give-up once the docker taken has already gone down once
    /// (the tick() comment above this field's use).
    std::int32_t arrests_ = 0;
    bool arrested_ = false;
};

// ---------------------------------------------------------------------------
// ledger -- phase tick-end
// ---------------------------------------------------------------------------

class LedgerSystem final : public sim::SimulationSystem {
public:
    LedgerSystem() {
        for (const char* name : kAccounts) {
            balances_[name] = 0;
        }
    }

    [[nodiscard]] const sim::SystemId& id() const noexcept override { return id_; }
    [[nodiscard]] sim::TickPhase phase() const noexcept override { return sim::TickPhase::TickEnd; }

    void tick(const sim::TickContext& context) override {
        std::int32_t index = 0;
        for (auto& entry : balances_) {
            // Keyed by the account's POSITION in sorted order, so the draw a
            // given account gets is a function of the sorted set and not of
            // anybody's hash function.
            const std::uint64_t draw = context.draw(static_cast<std::uint64_t>(index), 0);
            const std::int64_t delta = static_cast<std::int64_t>(draw % 97u) - 48;
            entry.second = sim::wrap_add(entry.second, delta);
            ++index;
        }
    }

    void hash_into(sim::HashSink& sink) const override {
        // std::map, so iteration is sorted by key and the hash cannot depend on
        // insertion order or on a hash function.
        //
        // Worth being precise about what the twin-run gate can and cannot see
        // here: swapping this for std::unordered_map would NOT make the gate go
        // red. Two runs in one process insert the same keys in the same order
        // and get the same bucket layout, so the iteration order agrees with
        // itself. The ban on unordered containers is enforced by the docker
        // build's grep, not by this gate. See docker/build.Dockerfile.
        sink.put_int(static_cast<std::uint32_t>(balances_.size()));
        for (const auto& entry : balances_) {
            sink.put_int(static_cast<std::uint32_t>(entry.first.size()));
            for (const char c : entry.first) {
                sink.put_byte(static_cast<std::uint32_t>(static_cast<unsigned char>(c)));
            }
            sink.put_long(static_cast<std::uint64_t>(entry.second));
        }
    }

    [[nodiscard]] std::string render() const {
        std::string out;
        for (const auto& entry : balances_) {
            if (!out.empty()) {
                out += ",";
            }
            out += entry.first + "=" + dec(entry.second);
        }
        return out;
    }

    // PHASE 14. The balances in key order -- the map's own, so the bytes
    // are a function of the books and nothing else. The account set is
    // fixed; a save naming another one is refused.
    void encode(std::vector<std::uint8_t>& out) const {
        sb::putHead(out, 'L', 'G', 1);
        sb::putU32(out, static_cast<std::uint32_t>(balances_.size()));
        for (const auto& entry : balances_) {
            sb::putStr(out, entry.first);
            sb::putI64(out, entry.second);
        }
    }
    [[nodiscard]] bool decode(std::span<const std::uint8_t> in) {
        sb::Reader r(in);
        if (!r.head('L', 'G', 1)) {
            return false;
        }
        if (r.u32() != balances_.size()) {
            return false;
        }
        std::map<std::string, std::int64_t> balances;
        for (std::size_t i = 0; i < balances_.size(); ++i) {
            std::string name = r.str();
            const std::int64_t value = r.i64();
            if (!r.ok() || balances_.find(name) == balances_.end()) {
                return false;
            }
            balances[std::move(name)] = value;
        }
        if (!r.done() || balances.size() != balances_.size()) {
            return false;
        }
        balances_ = std::move(balances);
        return true;
    }

private:
    static constexpr const char* kAccounts[] = {"docks", "granary", "quay", "watch", "wharf"};

    sim::SystemId id_ = sim::SystemId::of("ledger", "LEDG");
    std::map<std::string, std::int64_t> balances_;
};

// ---------------------------------------------------------------------------
// the workload, as an object that can stop and be picked up again
// ---------------------------------------------------------------------------
//
// PHASE 14. run_workload used to be one function, start to finish. The
// save-load gate needs to stop one at tick T, write every system down, build a
// SECOND one from nothing, read the first one's bytes into it and carry on --
// so the pieces are methods now, and run_workload is build + run + finish,
// byte for byte the report it always wrote.

class Workload {
public:
    explicit Workload(const WorkloadConfig& config)
        : config_(config),
          world_name_((config.with_tavern || config.with_ward || config.with_population)
                          ? std::string(sim::docks::kWorldName)
                          : config.world),
          world_(content::loadWorldFile(content::bakedMap(world_name_))) {
        if (config.sample_every < 1) {
            throw sim::EngineError("sample_every must be at least 1");
        }
        if (config.with_tavern || config.with_population) {
            tiles_ = std::make_unique<sim::TileQuery>(world_);
        }

        auto heartbeat = std::make_unique<HeartbeatSystem>();
        auto drift = std::make_unique<DriftSystem>(world_, config.walkers);
        auto ledger = std::make_unique<LedgerSystem>();
        heartbeat_ = heartbeat.get();
        drift_ = drift.get();
        ledger_ = ledger.get();

        engine_ = std::make_unique<sim::PhasedEngine>(config.seed, world_);
        // Registered out of phase order on purpose: the engine sorts by phase and
        // must preserve registration order inside a phase, so registering in the
        // order they run would make a sorting bug invisible.
        engine_->register_system(std::move(ledger));
        engine_->register_system(std::move(drift));
        engine_->register_system(std::move(heartbeat));

        // PHASE 14: the systems below read content/raws and, missing them,
        // build from nothing without a word -- a different run that still
        // reports, still saves, and agrees with nothing. Refused up front.
        if (config.with_ward || config.with_population || config.with_tavern) {
            const std::string missing = content::firstMissingRaw(content::contentDir());
            if (!missing.empty()) {
                throw std::runtime_error("the raws are incomplete: " +
                                         (content::contentDir() / missing).string() +
                                         " is missing");
            }
        }

        if (config.with_ward) {
            // THE COMPOUNDS. Registered before the tavern so registration order
            // inside the Actors phase stays a stated fact rather than an accident
            // of which flag was typed first.
            auto ward = std::make_unique<sim::Ward>(
                config.seed, content::contentDir(),
                sim::NotableRegistry::load(content::contentDir()));
            ward_ = ward.get();
            engine_->register_system(std::move(ward));
        }

        // #78. THE PEOPLE, registered after the roll and before the taproom, so
        // registration order inside the Actors phase stays a stated fact rather
        // than an accident of which flag was typed first.
        if (config.with_population) {
            auto people = std::make_unique<sim::WardPopulation>(
                *tiles_, config.population_start_second, config.seed, content::contentDir());
            people_ = people.get();
            // PHASE 15+ (LANE P): --forecast.
            people_->setForecast(config.population_forecast);
            forecastPatient_ = config.population_forecast;
            engine_->register_system(std::move(people));
            // STREET SENSES, the violence leg: the scripted assault, registered
            // right after the people it frightens. TickBegin, so it lands the
            // fright before the Actors phase decides that tick -- and it moves
            // the number the population baseline is taken from, which 9a's panic
            // never did in a player-less run. See StreetAssaultDriver.
            auto assault = std::make_unique<StreetAssaultDriver>(people_);
            assault_ = assault.get();
            engine_->register_system(std::move(assault));
        }

        if (config.with_tavern) {
            auto tavern = std::make_unique<sim::Tavern>(*tiles_, sim::hourOfDay(19), config.seed,
                                                        content::contentDir());
            // A player standing at the bar, and never moving. Everything that
            // happens from here -- fourteen actors keeping their hours, walking
            // routes out of a breadth-first search, ordering drinks, a bouncer
            // deciding who to look at -- is state the twin-run gate now compares.
            tavern->setPlayer(sim::q8_tile_centre(sim::gull::kBartenderX),
                              sim::q8_tile_centre(sim::gull::kBarY - 1), sim::gull::kGroundBand);
            // RADIANT BUILD. A gate run carrying BOTH the taproom and the
            // district's people wires the two together exactly as the client
            // does, so the radiant board it hashes is a POPULATED one whose rows
            // the driver above moves. attachPeople(nullptr) is a stated no-op,
            // so the tavern-only gate keeps its empty board and its frozen shape.
            tavern->attachPeople(people_);
            tavern_ = tavern.get();
            engine_->register_system(std::move(tavern));
            auto driver = std::make_unique<TavernDriverSystem>(tavern_);
            driver_ = driver.get();
            engine_->register_system(std::move(driver));
        }
        engine_->boot();
        write_header();
    }

    Workload(const Workload&) = delete;
    Workload& operator=(const Workload&) = delete;

    /// Ticks until the engine's clock reads `until`, sampling on the way.
    void run_until(std::int64_t until) {
        for (std::int64_t t = engine_->current_tick(); t < until; ++t) {
            // PHASE 15+ (A5): with --forecast the gate WAITS for the worker
            // before each tick. The game never waits (a tick takes the memo
            // only if it's ready), and run flat out the gate's ticks always
            // beat the worker, so without this the memo answers nothing and
            // --forecast proves nothing. Waiting, every tick reads a finished
            // memo, and the hash says the memo's answers are the finder's.
            if (forecastPatient_ && people_ != nullptr) {
                people_->forecastWait();
            }
            engine_->tick();
            const std::int64_t tick = engine_->current_tick();
            if (tick % config_.sample_every == 0 || t + 1 == config_.ticks) {
                sample(tick);
            }
        }
    }

    [[nodiscard]] RunResult finish() {
        sim::WorldHasher hasher;
        engine_->hash_into(hasher);

        RunResult result;
        result.world_hash = hasher.section_hash(sim::WORLD_SECTION_SALT);
        result.combined_hash = hasher.combined_hash();

        std::string out = report_;
        out += "sections\n";
        out += "  WRLD  " + hex64(result.world_hash) + "\n";
        for (std::size_t i = 0; i < engine_->system_count(); ++i) {
            const sim::SimulationSystem& system = engine_->system_at(i);
            out += "  " + system.id().section_id() + "  " +
                   hex64(hasher.section_hash(system.id())) + "\n";
        }
        out += "  heartbeat ticks " + dec(heartbeat_->ticks()) + "\n";
        out += std::string(kCombinedHashTag) + content::hexDigits(result.combined_hash, 16) + "\n";
        result.report = std::move(out);
        if (people_ != nullptr) {
            result.forecast_hits = people_->forecastHits();
            result.forecast_misses = people_->forecastMisses();
        }
        return result;
    }

    /// The whole engine as a .granasav: the tick in a clock section, then
    /// every registered system under its own section id, in execution order.
    [[nodiscard]] std::vector<std::uint8_t> encode() const {
        std::vector<sim::SaveSection> sections;
        {
            sim::SaveSection clock;
            clock.tag = sim::saveTag("CLOK");
            clock.version = kGateSectionVersion;
            sb::putI64(clock.bytes, engine_->current_tick());
            sections.push_back(std::move(clock));
        }
        for (std::size_t i = 0; i < engine_->system_count(); ++i) {
            const sim::SimulationSystem& system = engine_->system_at(i);
            sim::SaveSection one;
            one.tag = sim::saveTag(system.id().section_id());
            one.version = kGateSectionVersion;
            encode_system(system, one.bytes);
            sections.push_back(std::move(one));
        }
        sim::SaveHeader header;
        header.revision = "gate";
        header.place = world_name_;
        return sim::encodeSaveFile(header, sections);
    }

    /// Into THIS workload, which must be freshly built from the same config:
    /// the clock first, then every system. Empty on success, otherwise what
    /// refused.
    [[nodiscard]] std::string decode(std::span<const std::uint8_t> bytes) {
        const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
        if (!file.ok()) {
            return "container: " + file.message;
        }
        if (file.sections.size() != engine_->system_count() + 1) {
            return "the save holds " + dec(static_cast<std::uint64_t>(file.sections.size())) +
                   " sections for " + dec(static_cast<std::uint64_t>(engine_->system_count())) +
                   " systems and a clock";
        }
        const sim::SaveSection* clock = file.find("CLOK");
        if (clock == nullptr) {
            return "no clock section";
        }
        // EVERY SECTION'S VERSION BYTE IS READ, the clock's included: a
        // layout this build didn't write is refused by name, never decoded
        // in this build's terms.
        for (const sim::SaveSection& one : file.sections) {
            if (one.version != kGateSectionVersion) {
                return "section " + std::string(one.tag.data(), one.tag.size()) + " is version " +
                       dec(static_cast<std::uint64_t>(one.version)) + ", this build reads " +
                       dec(static_cast<std::uint64_t>(kGateSectionVersion));
            }
        }
        sb::Reader r(clock->bytes);
        const std::int64_t tick = r.i64();
        if (!r.done() || tick < 0) {
            return "a malformed clock section";
        }
        engine_->restore_tick(tick);
        // In LOAD order, which is not execution order: the roll and the people
        // before the taproom that borrows them. The synthetic systems have no
        // neighbours and go in any order.
        for (const char* first : {"pass:ward", "pass:people", "pass:rest"}) {
            const std::string_view pass(first);
            for (std::size_t i = 0; i < engine_->system_count(); ++i) {
                const sim::SimulationSystem& system = engine_->system_at(i);
                const bool isWard =
                    ward_ != nullptr && &system == static_cast<const sim::SimulationSystem*>(ward_);
                const bool isPeople = people_ != nullptr &&
                                      &system == static_cast<const sim::SimulationSystem*>(people_);
                if ((pass == "pass:ward") != isWard || (pass == "pass:people") != isPeople) {
                    continue;
                }
                const sim::SaveSection* section = file.find(system.id().section_id());
                if (section == nullptr) {
                    return "no section for " + system.id().name();
                }
                if (!decode_system(system, section->bytes)) {
                    return system.id().name() + " refused its section";
                }
            }
        }
        return {};
    }

    void adopt_report(const std::string& report) { report_ = report; }
    [[nodiscard]] const std::string& report() const noexcept { return report_; }

private:
    void write_header() {
        std::string& out = report_;
        out += "granadad twin-run workload v1\n";
        out += "  world        " + world_name_ + "\n";
        out += "  seed         " + hex64(config_.seed) + "\n";
        out += "  ticks        " + dec(config_.ticks) + "\n";
        out += "  walkers      " + dec(static_cast<std::uint64_t>(drift_->count())) + "\n";
        out += "  chunks       " + dec(static_cast<std::uint64_t>(world_.chunkCount())) + "\n";
        out += "  tiles        " + dec(static_cast<std::uint64_t>(world_.tileCount())) + "\n";
        out += "  lanes        " + dec(static_cast<std::uint64_t>(world_.lanes().count())) + "\n";
        out += "  systems      " + dec(static_cast<std::uint64_t>(engine_->system_count())) + "\n";
        for (std::size_t i = 0; i < engine_->system_count(); ++i) {
            const sim::SimulationSystem& system = engine_->system_at(i);
            out += "  system " + dec(static_cast<std::uint64_t>(i)) + "  "
                   + padRight(std::string(sim::tick_phase_name(system.phase())), 11) + " "
                   + padRight(system.id().name(), 10) + " " + system.id().section_id() + " "
                   + hex64(system.id().salt()) + "\n";
        }
        out += "samples\n";
    }

    void sample(std::int64_t tick) {
        std::string& out = report_;
        out += "  t=" + padLeft(dec(tick), 7) + "  moved=" + padLeft(dec(drift_->moves()), 8)
               + "  blocked=" + padLeft(dec(drift_->blocked()), 8) + "  chatter="
               + padLeft(dec(drift_->chatter()), 8) + "  ledger[" + ledger_->render()
               + "]";
        if (people_ != nullptr) {
            // PRINTED AS WELL AS HASHED. A report that SHOWS the ward
            // moving -- somebody going off shift, somebody going home,
            // somebody eating -- is worth more than an assertion that it is
            // compared, because a population that silently froze on its
            // first tick would hash identically twice and pass.
            out += "  " + people_->reportLine();
        }
        if (tavern_ != nullptr) {
            const sim::DialogueDirector& talk = tavern_->dialogue();
            const std::int32_t roofs = talk.factions().indexOf("skyrunners");
            const std::int32_t watch = talk.factions().indexOf("watch");
            out += "  gull[in=" +
                   dec(static_cast<std::uint64_t>(tavern_->presentCount())) + " noise=" +
                   dec(static_cast<std::uint64_t>(tavern_->noise())) + " stock=" +
                   dec(static_cast<std::uint64_t>(tavern_->drinkStock())) + " clock=" +
                   dec(static_cast<std::uint64_t>(tavern_->timeOfDay())) + "]";
            // S5: printed as well as hashed, so the report SHOWS the
            // faction and crime rows moving instead of asserting that they
            // are compared.
            out += "  work[day=" +
                   dec(static_cast<std::uint64_t>(talk.contracts().day())) + " open=" +
                   dec(static_cast<std::uint64_t>(talk.contracts().contracts().size())) +
                   " taken=" +
                   dec(static_cast<std::uint64_t>(talk.contracts().takenCount())) + "]";
            // RADIANT BUILD: printed as well as hashed, the standing rule
            // -- a report that SHOWS errands being posted and taken is
            // worth more than an assertion that they are compared. Only
            // in a run that actually wired the district in, so the
            // tavern-only report keeps its exact historical shape.
            if (people_ != nullptr) {
                out += "  errands[day=" +
                       dec(static_cast<std::uint64_t>(talk.radiant().day())) + " open=" +
                       dec(static_cast<std::uint64_t>(talk.radiant().objectives().size())) +
                       " taken=" +
                       dec(static_cast<std::uint64_t>(talk.radiant().takenCount())) + "]";
            }
            out += "  roofs[lifts=" +
                   dec(static_cast<std::uint64_t>(talk.crimes().tally(sim::Crime::Lift))) +
                   " heat=" + dec(static_cast<std::uint64_t>(talk.crimes().heat())) +
                   " sky=" + signed_dec(talk.standings().standing(roofs)) +
                   " watch=" + signed_dec(talk.standings().standing(watch)) + "]";
            // S8: and who has been beating the player, printed for the same
            // reason -- a report that SHOWS the book moving is worth more
            // than an assertion that it is compared.
            const sim::Nemesis* worst = tavern_->nemesis().worst();
            out += "  rival[";
            if (worst == nullptr) {
                out += "none";
            } else {
                out += worst->who + " x" +
                       dec(static_cast<std::uint64_t>(worst->wins)) + " rank" +
                       dec(static_cast<std::uint64_t>(worst->rank)) + " house" +
                       signed_dec(worst->chapter) + " plot" + signed_dec(worst->plot);
            }
            out += "]";
        }
        out += "\n";
    }

    /// Which codec a registered system answers to. Every system the workload
    /// can register is named here; one that isn't throws rather than being
    /// skipped, so a new system can't ride the save-load gate unsaved.
    void encode_system(const sim::SimulationSystem& system, std::vector<std::uint8_t>& out) const {
        const void* at = &system;
        if (at == heartbeat_) {
            heartbeat_->encode(out);
        } else if (at == drift_) {
            drift_->encode(out);
        } else if (at == ledger_) {
            ledger_->encode(out);
        } else if (ward_ != nullptr && at == ward_) {
            ward_->encodeSave(out);
        } else if (people_ != nullptr && at == people_) {
            people_->encodeSave(out);
        } else if (assault_ != nullptr && at == assault_) {
            assault_->encode(out);
        } else if (tavern_ != nullptr && at == tavern_) {
            tavern_->encodeSave(out);
        } else if (driver_ != nullptr && at == driver_) {
            driver_->encode(out);
        } else {
            throw sim::EngineError("the save-load gate has no codec for " + system.id().name());
        }
    }

    [[nodiscard]] bool decode_system(const sim::SimulationSystem& system,
                                     std::span<const std::uint8_t> in) {
        const void* at = &system;
        if (at == heartbeat_) {
            return heartbeat_->decode(in);
        }
        if (at == drift_) {
            return drift_->decode(in);
        }
        if (at == ledger_) {
            return ledger_->decode(in);
        }
        if (ward_ != nullptr && at == ward_) {
            return ward_->decodeSave(in);
        }
        if (people_ != nullptr && at == people_) {
            return people_->decodeSave(in);
        }
        if (assault_ != nullptr && at == assault_) {
            return assault_->decode(in);
        }
        if (tavern_ != nullptr && at == tavern_) {
            return tavern_->decodeSave(in);
        }
        if (driver_ != nullptr && at == driver_) {
            return driver_->decode(in);
        }
        return false;
    }

    WorkloadConfig config_;
    std::string world_name_;
    content::World world_;
    // Declared before the engine so it outlives it: the Tavern borrows this
    // and the engine owns the Tavern. Destruction runs in reverse declaration
    // order, so the engine goes first and the query is still alive while it
    // does.
    std::unique_ptr<sim::TileQuery> tiles_;
    std::unique_ptr<sim::PhasedEngine> engine_;
    HeartbeatSystem* heartbeat_ = nullptr;
    DriftSystem* drift_ = nullptr;
    LedgerSystem* ledger_ = nullptr;
    sim::Ward* ward_ = nullptr;
    sim::WardPopulation* people_ = nullptr;
    /// PHASE 15+ (A5): wait for the forecast before each tick (--forecast).
    bool forecastPatient_ = false;
    StreetAssaultDriver* assault_ = nullptr;
    sim::Tavern* tavern_ = nullptr;
    TavernDriverSystem* driver_ = nullptr;
    std::string report_;
};

}  // namespace

RunResult run_workload(const WorkloadConfig& config) {
    Workload workload(config);
    workload.run_until(config.ticks);
    return workload.finish();
}

std::uint64_t save_bytes_hash(std::span<const std::uint8_t> bytes) noexcept {
    sim::HashSink sink(kSaveDigestSalt);
    sink.put_bytes(bytes);
    return sink.finished();
}

SaveLoadRun run_workload_through_save(const WorkloadConfig& config, std::int64_t save_at) {
    if (save_at < 0 || save_at > config.ticks) {
        throw sim::EngineError("save_at must be between 0 and ticks");
    }
    SaveLoadRun out;
    std::string report;
    {
        // THE FIRST LIFE: run to T and write it all down. It goes out of
        // scope before the second is built, so nothing the second does can
        // lean on memory the first left behind.
        Workload first(config);
        first.run_until(save_at);
        out.save = first.encode();
        out.save_hash = save_bytes_hash(std::span<const std::uint8_t>(out.save));
        report = first.report();
    }
    // THE SECOND: a fresh engine from the same config, the bytes read in,
    // and the run carried on. Its report is the first's up to T -- the
    // header and samples a straight run would have printed -- and its own
    // from there.
    Workload second(config);
    out.problem = second.decode(out.save);
    if (!out.problem.empty()) {
        return out;
    }
    second.adopt_report(report);
    second.run_until(config.ticks);
    out.result = second.finish();
    out.loaded = true;
    return out;
}

std::string load_workload_save(const WorkloadConfig& config, std::span<const std::uint8_t> bytes) {
    Workload fresh(config);
    return fresh.decode(bytes);
}

}  // namespace granadad::gate
