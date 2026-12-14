// Work and standing (godot/game/work.gd): the contract board, the two
// questlines' journal, the errands, the legend and the tenure roll.
//
// The board, the journal, the legend's sums and the roll are the old build's
// own (sim/contract, sim/questline, sim/legend, sim/compound), read off the
// same raws. Two things are done here instead of by the sim, because Godot
// hasn't got what the sim's versions stand on:
//
//   - the errands. RadiantBoard::refresh wants the whole ward's 650 bodies
//     (WardPopulation) and a Godot cell has its own few dozen. So the script
//     hands over the cell's people as a cast (work_cast_add) and the rows are
//     drawn here with the board's own draws -- same salt, same slot keys, same
//     template/giver/target/good/units order -- over that cast. Rows are
//     RadiantObjective and take/settle follow RadiantBoard's rules.
//
//   - the casebook's share of the legend. Godot's casebook is the script's
//     (game/casebook.gd), so legendOf gets an empty one and the Flame's
//     casebook term -- (read - cold) * 6 + cold * 4 + 30 for a closed case --
//     is added here from the counts the script passes, and the rung re-read.
//
// The sack is s.crimes.stash(), the one gdext_goods' sack_* reads; standing
// and skills are s.standings and s.skills. The purse isn't touched here: a
// method that pays says how much and the script puts it in through Trade.
//
// No strings out of here: a name or a line comes back as codes, a byte each.

#include <algorithm>
#include <cctype>
#include <filesystem>

#include "gdext_common.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/compound.hpp"
#include "granadad/sim/contract.hpp"
#include "granadad/sim/legend.hpp"
#include "granadad/sim/notables.hpp"
#include "granadad/sim/questline.hpp"
#include "granadad/sim/radiant_quest.hpp"

namespace granadad::gdext {
namespace {

struct CastMember {
    std::int32_t id = 0;
    sim::WardType type = sim::WardType::Serf;
    std::string name;
    std::string place;
};

struct WorkPart : Part {
    bool loaded = false;
    std::unique_ptr<sim::NotableRegistry> notables;
    std::shared_ptr<const sim::FactionRegistry> factions;
    std::shared_ptr<const sim::ContractRaws> raws;
    sim::ContractBoard board;
    sim::QuestBook book;
    sim::QuestJournal journal;
    sim::RadiantRaws errandRaws;
    std::vector<sim::RadiantObjective> errands;
    std::int32_t errandDay = -1;
    std::int64_t errandSeed = 0;
    std::int32_t errandNext = 1;
    std::int32_t errandPaid = 0;
    std::int32_t errandEarned = 0;
    std::vector<CastMember> cast;
    std::unique_ptr<sim::Ward> roll;
};

void codesRet(GDExtensionTypePtr ret, std::string_view text) {
    std::vector<std::int64_t> codes;
    codes.reserve(text.size());
    for (const char c : text) {
        codes.push_back(static_cast<unsigned char>(c));
    }
    intsOut(ret, codes);
}

std::string lowered(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

std::int32_t factionIndex(const Sim& s, std::string_view id) {
    return s.factions != nullptr ? s.factions->indexOf(id) : -1;
}

// ---------------------------------------------------------------- bytes for a save
void put32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) {
        out.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFFu));
    }
}

void putText(std::vector<std::uint8_t>& out, std::string_view text) {
    put32(out, static_cast<std::uint32_t>(text.size()));
    out.insert(out.end(), text.begin(), text.end());
}

struct Reader {
    std::span<const std::uint8_t> in;
    std::size_t at = 0;
    bool ok = true;

    std::uint32_t u32() {
        if (at + 4 > in.size()) {
            ok = false;
            return 0;
        }
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            v |= static_cast<std::uint32_t>(in[at + static_cast<std::size_t>(i)]) << (8 * i);
        }
        at += 4;
        return v;
    }
    std::int32_t i32() { return static_cast<std::int32_t>(u32()); }
    std::string text() {
        const std::uint32_t n = u32();
        if (!ok || at + n > in.size()) {
            ok = false;
            return {};
        }
        std::string out(reinterpret_cast<const char*>(in.data() + at), n);
        at += n;
        return out;
    }
    std::span<const std::uint8_t> blob() {
        const std::uint32_t n = u32();
        if (!ok || at + n > in.size()) {
            ok = false;
            return {};
        }
        const std::span<const std::uint8_t> out = in.subspan(at, n);
        at += n;
        return out;
    }
};

// ---------------------------------------------------------------- loading
// work_load(content_dir, seed) -> [offers, brokers, quest lines, errand
// templates, plots on the roll]. The guilds are the ones standings_load read
// if it's run (so a broker's guild index is the sheet's), else the raws'.
void workLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    const std::filesystem::path dir(std::string(textArg(args, 0)));
    w.notables = std::make_unique<sim::NotableRegistry>(sim::NotableRegistry::load(dir));
    w.factions = s.factions != nullptr
                     ? s.factions
                     : std::make_shared<const sim::FactionRegistry>(sim::FactionRegistry::load(dir));
    w.raws = std::make_shared<const sim::ContractRaws>(
        sim::ContractRaws::load(dir, *w.notables, *w.factions));
    w.board = sim::ContractBoard{};
    w.board.attach(w.raws);
    w.book = sim::QuestBook::load(dir);
    w.journal = sim::QuestJournal{};
    w.errandRaws = sim::RadiantRaws::load(dir);
    w.errands.clear();
    w.errandDay = -1;
    w.errandSeed = 0;
    w.errandNext = 1;
    w.errandPaid = 0;
    w.errandEarned = 0;
    w.cast.clear();
    w.roll = std::make_unique<sim::Ward>(static_cast<std::uint64_t>(intArg(args, 1)), dir,
                                         *w.notables);
    w.loaded = true;
    intsRet(ret, {static_cast<std::int64_t>(w.raws->offers().size()),
                  static_cast<std::int64_t>(w.raws->brokers().size()),
                  static_cast<std::int64_t>(w.book.size()),
                  static_cast<std::int64_t>(w.errandRaws.templates().size()),
                  static_cast<std::int64_t>(w.roll->plots().size())});
}

// ---------------------------------------------------------------- contracts
// work_day(day, seed) -> how many rows are on the board after. A new day
// sweeps what's not live and draws tonight's offers (ContractBoard::refresh);
// the same day again changes nothing.
void workDay(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    if (!w.loaded) {
        intRet(ret, 0);
        return;
    }
    w.board.refresh(smallArg(args, 0), static_cast<std::uint64_t>(intArg(args, 1)), s.standings);
    intRet(ret, static_cast<std::int64_t>(w.board.contracts().size()));
}

std::int32_t brokerIndex(const WorkPart& w, std::string_view id) {
    const auto& all = w.raws->brokers();
    for (std::size_t i = 0; i < all.size(); ++i) {
        if (all[i].id == id) {
            return static_cast<std::int32_t>(i);
        }
    }
    return -1;
}

// work_contracts() -> 12 a row: [id, broker, state, good, units, pay, posted,
// due, sanctioned, needs the Flame's mark, recovered, in the sack now].
void workContracts(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const WorkPart& w = s.part<WorkPart>();
    std::vector<std::int64_t> out;
    if (w.loaded) {
        for (const sim::Contract& c : w.board.contracts()) {
            out.insert(out.end(),
                       {c.id, brokerIndex(w, c.broker), static_cast<std::int64_t>(c.state),
                        static_cast<std::int64_t>(c.good), c.units, c.pay, c.postedOnDay,
                        c.dueOnDay, c.sanctioned ? 1 : 0, c.needsSanction() ? 1 : 0, c.recovered,
                        s.crimes.stash().count(c.good)});
        }
    }
    intsOut(ret, out);
}

// work_board() -> [day, taken, paid, failed, coin earned, errands paid, errand
// coin, the most you can carry of each].
void workBoard(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const WorkPart& w = s.part<WorkPart>();
    intsRet(ret, {w.board.day(), w.board.takenCount(), w.board.paidCount(),
                  w.board.failedCount(), w.board.coinEarned(), w.errandPaid, w.errandEarned,
                  sim::kMaxTakenContracts, sim::kMaxTakenRadiant});
}

// work_take(id) -> TakeResult (0 taken, 3 your hands are full).
void workTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    intRet(ret, w.loaded ? static_cast<std::int64_t>(w.board.take(smallArg(args, 0))) : 1);
}

// work_turn_in(id) -> [TurnInResult, pay, units]. Paid: the goods come out of
// the sack, every unit trains the hands that carried it, and the broker's
// guild warms 2 + units/2 -- dialogue.cpp's TurnIn, all but the coin, which
// the script puts in the purse.
void workTurnIn(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    const std::int32_t id = smallArg(args, 0);
    const sim::Contract* row = w.loaded ? w.board.find(id) : nullptr;
    if (row == nullptr) {
        intsRet(ret, {static_cast<std::int64_t>(sim::TurnInResult::NoSuchContract), 0, 0});
        return;
    }
    const sim::Contraband good = row->good;
    const std::string broker = row->broker;
    const sim::Settlement settled = w.board.turnIn(id, s.crimes.stash(), w.board.day());
    if (settled.result == sim::TurnInResult::Paid) {
        s.skills.use(sim::contrabandSkill(good), settled.unitsTaken);
        if (const sim::ContractBroker* b = w.raws->broker(broker); b != nullptr) {
            const std::int32_t guild = factionIndex(s, b->faction);
            if (guild >= 0) {
                s.standings.addStanding(guild, 2 + settled.unitsTaken / 2);
            }
        }
    }
    intsRet(ret, {static_cast<std::int64_t>(settled.result), settled.pay, settled.unitsTaken});
}

// work_sanction() -> how many live jobs the Flame's mark went on.
void workSanction(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    intRet(ret, w.loaded ? w.board.sanction() : 0);
}

// work_recover() -> the contract a cracked box just gave its named piece to,
// or -1. Only when a live recovery job is still short and the sack has room:
// then the piece goes in the sack and the job counts it (Tavern's
// crackStrongbox, with the piece made only when somebody asked for it).
void workRecover(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    bool wanted = false;
    if (w.loaded) {
        for (const sim::Contract& c : w.board.contracts()) {
            if (c.live() && c.good == sim::Contraband::Artifact && c.recovered < c.units) {
                wanted = true;
                break;
            }
        }
    }
    if (!wanted || s.crimes.stash().add(sim::Contraband::Artifact, 1) != 1) {
        intRet(ret, -1);
        return;
    }
    const sim::Contract* row = w.board.recoverPiece();
    intRet(ret, row != nullptr ? row->id : -1);
}

// work_seize(scalp, dust, moonshine, flower, artifact) -> jobs lost. The sack
// as it was before the Watch emptied it: a job whose goods were in it fails.
void workSeize(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    sim::Stash before;
    for (int i = 0; i < static_cast<int>(sim::kContrabandCount); ++i) {
        before.add(static_cast<sim::Contraband>(i), std::max(0, smallArg(args, i)));
    }
    intRet(ret, w.loaded ? w.board.seizeFor(before) : 0);
}

// ---------------------------------------------------------------- the questlines
const sim::Questline* lineAt(const WorkPart& w, std::int64_t index) {
    if (!w.loaded || index < 0 || static_cast<std::size_t>(index) >= w.book.lines().size()) {
        return nullptr;
    }
    return &w.book.lines()[static_cast<std::size_t>(index)];
}

// work_quest(line) -> [started, stage, counter, done, stages, kind, count,
// grants a rung, standing, terminal] -- the last five the current stage's.
void workQuest(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const WorkPart& w = s.part<WorkPart>();
    const sim::Questline* line = lineAt(w, intArg(args, 0));
    if (line == nullptr) {
        intsRet(ret, {});
        return;
    }
    const std::int32_t at = w.journal.stage(line->id);
    std::vector<std::int64_t> out = {w.journal.started(line->id) ? 1 : 0, at,
                                     w.journal.counter(line->id),
                                     w.journal.done(line->id) ? 1 : 0,
                                     static_cast<std::int64_t>(line->stages.size())};
    if (at >= 0 && static_cast<std::size_t>(at) < line->stages.size()) {
        const sim::QuestStage& st = line->stages[static_cast<std::size_t>(at)];
        out.insert(out.end(), {static_cast<std::int64_t>(st.kind), st.count, st.grantsRank,
                               st.standing, st.terminal ? 1 : 0});
    } else {
        out.insert(out.end(), {static_cast<std::int64_t>(sim::StageKind::Unknown), 0, 0, 0, 0});
    }
    intsOut(ret, out);
}

// work_quest_complete(line, stage, effects) -> [done, ranked, verdict].
// dialogue.cpp's completeStage: the stage's standing first, then the rung it
// hands you (refused, and nothing moves on, if the ladder says no), then the
// journal on a stage. A counted stage that's short isn't done. effects 0
// skips the standing and the rung: the oath, which standing.gd has already
// paid out when it signed you on.
void workQuestComplete(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    const sim::Questline* line = lineAt(w, intArg(args, 0));
    const std::int32_t stage = smallArg(args, 1);
    if (line == nullptr || w.journal.done(line->id) || stage != w.journal.stage(line->id) ||
        stage < 0 || static_cast<std::size_t>(stage) >= line->stages.size()) {
        intsRet(ret, {0, 0, -1});
        return;
    }
    const sim::QuestStage& st = line->stages[static_cast<std::size_t>(stage)];
    const bool counted = st.kind == sim::StageKind::Alms || st.kind == sim::StageKind::Tally;
    if (counted && w.journal.counter(line->id) < st.count) {
        intsRet(ret, {0, 0, -1});
        return;
    }
    bool ranked = false;
    std::int64_t verdict = -1;
    if (intArg(args, 2) != 0) {
        const std::int32_t index = factionIndex(s, line->faction);
        if (index >= 0 && st.standing != 0) {
            s.standings.addStanding(index, st.standing);
        }
        if (index >= 0 && st.grantsRank > 0) {
            const sim::LadderResult got = s.standings.isMember(index)
                                              ? s.standings.advance(index, s.skills)
                                              : s.standings.join(index, s.skills);
            verdict = static_cast<std::int64_t>(got);
            if (got != sim::LadderResult::Granted && got != sim::LadderResult::AlreadyThere) {
                intsRet(ret, {0, 0, verdict});
                return;
            }
            ranked = got == sim::LadderResult::Granted;
        }
    }
    w.journal.start(line->id);
    w.journal.advance(*line);
    intsRet(ret, {1, ranked ? 1 : 0, verdict});
}

// work_tally(counter) -> how many lines it counted toward. Only a line on a
// counted stage that counts that ("lifts", "drinks", "climbs") moves.
void workTally(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    const std::string_view counter = textArg(args, 0);
    std::int64_t bumped = 0;
    if (w.loaded && !counter.empty()) {
        for (const sim::Questline& line : w.book.lines()) {
            if (!w.journal.started(line.id) || w.journal.done(line.id)) {
                continue;
            }
            const std::int32_t at = w.journal.stage(line.id);
            if (at < 0 || static_cast<std::size_t>(at) >= line.stages.size()) {
                continue;
            }
            const sim::QuestStage& st = line.stages[static_cast<std::size_t>(at)];
            if ((st.kind != sim::StageKind::Alms && st.kind != sim::StageKind::Tally) ||
                st.counter != counter) {
                continue;
            }
            w.journal.bumpCounter(line.id, 1);
            ++bumped;
        }
    }
    intRet(ret, bumped);
}

// work_journal() -> how many lines the journal's log has.
void workJournal(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, static_cast<std::int64_t>(s.part<WorkPart>().journal.log().size()));
}

// ---------------------------------------------------------------- errands
// work_cast_clear() / work_cast_add(id, type, name, place) -> cast size. Who's
// about to give or be the end of an errand: the cell's people, each with an id
// that's the same every time you're in, their WardType, the name the brief
// uses, and where they stand (a place label, the HUD's shouting kind).
void workCastClear(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    s.part<WorkPart>().cast.clear();
    intRet(ret, 0);
}

void workCastAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    const std::int64_t type = intArg(args, 1);
    if (type >= 0 && type < static_cast<std::int64_t>(sim::kWardTypeCount)) {
        CastMember m;
        m.id = smallArg(args, 0);
        m.type = static_cast<sim::WardType>(type);
        m.name = std::string(textArg(args, 2));
        m.place = std::string(textArg(args, 3));
        w.cast.push_back(std::move(m));
    }
    intRet(ret, static_cast<std::int64_t>(w.cast.size()));
}

std::vector<std::size_t> castOf(const WorkPart& w, const std::vector<sim::WardType>& allowed,
                                 std::int32_t exclude) {
    std::vector<std::size_t> pool;
    for (std::size_t i = 0; i < w.cast.size(); ++i) {
        const CastMember& m = w.cast[i];
        if (m.id != exclude && std::find(allowed.begin(), allowed.end(), m.type) != allowed.end()) {
            pool.push_back(i);
        }
    }
    // ascending by id, as eligiblePersons hands them over
    std::sort(pool.begin(), pool.end(),
              [&w](std::size_t a, std::size_t b) { return w.cast[a].id < w.cast[b].id; });
    return pool;
}

// work_errands_day(day, seed) -> rows on the list after. RadiantBoard::refresh
// over the cast: a taken errand stays (its giver's still waiting), one paid
// today stays so it isn't offered twice, the rest go, and four slots are
// drawn. The same day and seed again changes nothing; a new cell's seed
// draws its own people's offers.
void workErrandsDay(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    const std::int32_t day = smallArg(args, 0);
    const std::int64_t seed = intArg(args, 1);
    if (!w.loaded || (day == w.errandDay && seed == w.errandSeed)) {
        intRet(ret, static_cast<std::int64_t>(w.errands.size()));
        return;
    }
    w.errandDay = day;
    w.errandSeed = seed;
    std::vector<sim::RadiantObjective> kept;
    for (sim::RadiantObjective& row : w.errands) {
        if (row.state == sim::RadiantState::Taken ||
            (row.state == sim::RadiantState::Paid && row.postedOnDay == day)) {
            kept.push_back(std::move(row));
        }
    }
    w.errands = std::move(kept);
    const std::vector<sim::RadiantTemplate>& templates = w.errandRaws.templates();
    if (templates.empty()) {
        intRet(ret, static_cast<std::int64_t>(w.errands.size()));
        return;
    }
    const sim::CounterRandomSource source(static_cast<std::uint64_t>(seed),
                                          sim::stream_salt("radiant.quest.board"));
    sim::CounterRandomSource today = source;
    today.begin_tick(static_cast<std::uint64_t>(day < 0 ? 0 : day));
    for (std::int32_t slot = 0; slot < sim::kRadiantObjectivesPerDay; ++slot) {
        const auto key = static_cast<std::uint64_t>(slot);
        const sim::RadiantTemplate& tmpl =
            templates[static_cast<std::size_t>(today.draw(key, 0) % templates.size())];
        const std::vector<std::size_t> givers = castOf(w, tmpl.giverTypes, -1);
        if (givers.empty()) {
            continue;   // nobody of that kind here: one fewer, not a made-up name
        }
        const CastMember& giver =
            w.cast[givers[static_cast<std::size_t>(today.draw(key, 1) % givers.size())]];
        const std::vector<std::size_t> targets = castOf(w, tmpl.targetTypes, giver.id);
        if (targets.empty()) {
            continue;
        }
        const CastMember& target =
            w.cast[targets[static_cast<std::size_t>(today.draw(key, 2) % targets.size())]];
        const bool twice = std::any_of(w.errands.begin(), w.errands.end(),
                                       [&](const sim::RadiantObjective& r) {
                                           return r.postedOnDay == day &&
                                                  r.templateId == tmpl.id &&
                                                  r.giverActorId == giver.id;
                                       });
        if (twice) {
            continue;
        }
        sim::Contraband good = sim::Contraband::Scalp;
        std::int32_t units = 0;
        if (tmpl.kind == sim::RadiantKind::Fetch && !tmpl.goods.empty()) {
            good = tmpl.goods[static_cast<std::size_t>(today.draw(key, 3) % tmpl.goods.size())];
            const std::int32_t span = std::max(1, tmpl.unitsMax - tmpl.unitsMin + 1);
            units = tmpl.unitsMin +
                    static_cast<std::int32_t>(today.draw(key, 4) % static_cast<std::uint64_t>(span));
        }
        sim::RadiantObjective row;
        row.id = w.errandNext++;
        row.templateId = tmpl.id;
        row.kind = tmpl.kind;
        row.verb = tmpl.verb;
        row.giverActorId = giver.id;
        row.giverName = giver.name;
        row.giverPlace = giver.place;
        row.targetActorId = target.id;
        row.targetName = target.name;
        row.targetPlace = target.place;
        row.good = good;
        row.units = units;
        row.postedOnDay = day;
        row.pay = tmpl.kind == sim::RadiantKind::Fetch ? std::max(1, units * tmpl.payPerUnit)
                                                       : std::max(1, tmpl.payFlat);
        row.brief = sim::composeRadiantBrief(
            tmpl.brief, row.giverName, row.giverPlace, row.targetName, row.targetPlace, units,
            tmpl.kind == sim::RadiantKind::Fetch ? lowered(sim::contrabandLabelFor(good, units))
                                                 : std::string{});
        w.errands.push_back(std::move(row));
    }
    intRet(ret, static_cast<std::int64_t>(w.errands.size()));
}

// work_errands() -> 10 a row: [id, kind (0 fetch, 1 carry word), giver,
// target, good, units, pay, state, posted, in the sack now].
void workErrands(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const WorkPart& w = s.part<WorkPart>();
    std::vector<std::int64_t> out;
    for (const sim::RadiantObjective& r : w.errands) {
        out.insert(out.end(), {r.id, static_cast<std::int64_t>(r.kind), r.giverActorId,
                               r.targetActorId, static_cast<std::int64_t>(r.good), r.units, r.pay,
                               static_cast<std::int64_t>(r.state), r.postedOnDay,
                               s.crimes.stash().count(r.good)});
    }
    intsOut(ret, out);
}

sim::RadiantObjective* errandFor(WorkPart& w, std::int32_t id) {
    for (sim::RadiantObjective& r : w.errands) {
        if (r.id == id) {
            return &r;
        }
    }
    return nullptr;
}

// work_errand_take(id) -> RadiantTakeResult.
void workErrandTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    sim::RadiantObjective* row = errandFor(w, smallArg(args, 0));
    if (row == nullptr) {
        intRet(ret, static_cast<std::int64_t>(sim::RadiantTakeResult::NoSuchObjective));
        return;
    }
    if (row->state != sim::RadiantState::Offered) {
        intRet(ret, static_cast<std::int64_t>(sim::RadiantTakeResult::NotOffered));
        return;
    }
    const auto taken = std::count_if(w.errands.begin(), w.errands.end(),
                                     [](const sim::RadiantObjective& r) { return r.live(); });
    if (taken >= sim::kMaxTakenRadiant) {
        intRet(ret, static_cast<std::int64_t>(sim::RadiantTakeResult::HandsFull));
        return;
    }
    row->state = sim::RadiantState::Taken;
    intRet(ret, static_cast<std::int64_t>(sim::RadiantTakeResult::Taken));
}

// work_errand_settle(id) -> [RadiantTurnInResult, pay, units]. A fetch out of
// the sack, every unit training the hands that carried it; word carried moves
// nothing. No standing either way: the giver's a person, not a guild.
void workErrandSettle(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    sim::RadiantObjective* row = errandFor(w, smallArg(args, 0));
    if (row == nullptr) {
        intsRet(ret, {static_cast<std::int64_t>(sim::RadiantTurnInResult::NoSuchObjective), 0, 0});
        return;
    }
    if (row->state != sim::RadiantState::Taken) {
        intsRet(ret, {static_cast<std::int64_t>(sim::RadiantTurnInResult::NotTaken), 0, 0});
        return;
    }
    std::int32_t units = 0;
    if (row->isFetch()) {
        if (s.crimes.stash().count(row->good) < row->units) {
            intsRet(ret, {static_cast<std::int64_t>(sim::RadiantTurnInResult::Short), 0, 0});
            return;
        }
        units = s.crimes.stash().take(row->good, row->units);
        s.skills.use(sim::contrabandSkill(row->good), units);
    }
    row->state = sim::RadiantState::Paid;
    ++w.errandPaid;
    w.errandEarned += row->pay;
    intsRet(ret, {static_cast<std::int64_t>(sim::RadiantTurnInResult::Paid), row->pay, units});
}

// ---------------------------------------------------------------- the legend
// work_legend(read, cold, closed) -> [rung, score, next at] for the Wire, the
// Roofs, the Flame, the Trade and the Law, then [best, total rungs, picks a
// set bonus, look range bonus, price percent]. read/cold/closed are the
// casebook's (game/casebook.gd): leads followed, dead ends, the case shut.
void workLegend(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    const sim::Casebook none;
    const sim::Legend base = sim::legendOf(s.crimes, s.skills, s.standings, w.board, none);
    const std::int32_t read = std::max(0, smallArg(args, 0));
    const std::int32_t cold = std::clamp(smallArg(args, 1), 0, read);
    const std::int32_t notes = (read - cold) * 6 + cold * 4 + (intArg(args, 2) != 0 ? 30 : 0);
    std::int32_t rung[sim::kLegendTracks] = {};
    std::int32_t score[sim::kLegendTracks] = {};
    for (std::size_t t = 0; t < sim::kLegendTracks; ++t) {
        score[t] = base.rows()[t].score;
        if (static_cast<sim::LegendTrack>(t) == sim::LegendTrack::Flame) {
            score[t] += notes;
        }
        for (std::int32_t i = 0; i < sim::kLegendRungs; ++i) {
            if (score[t] >= sim::kLegendThresholds[i]) {
                rung[t] = i + 1;
            }
        }
    }
    std::vector<std::int64_t> out;
    std::size_t best = 0;
    std::int32_t total = 0;
    for (std::size_t t = 0; t < sim::kLegendTracks; ++t) {
        out.insert(out.end(), {rung[t], score[t],
                               rung[t] >= sim::kLegendRungs ? 0 : sim::kLegendThresholds[rung[t]]});
        total += rung[t];
        if (rung[t] > rung[best] || (rung[t] == rung[best] && score[t] > score[best])) {
            best = t;
        }
    }
    out.insert(out.end(), {static_cast<std::int64_t>(best), total, rung[0], rung[2] / 2,
                           -5 * rung[3]});
    intsOut(ret, out);
}

// ---------------------------------------------------------------- the roll
// work_roll(day, purse) -> 4 a plot: [tenure (0 glebe, 1 charged, 2 pledged,
// 3 vacant), yours, the first quarter's charge-rent, the ground penny]. The
// roll's brought up to the day first, and told what you carry.
void workRoll(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    std::vector<std::int64_t> out;
    if (w.roll != nullptr && w.roll->loaded()) {
        w.roll->advanceToDay(std::max<std::int64_t>(0, intArg(args, 0)));
        w.roll->setPlayerCoin(std::max(0, smallArg(args, 1)));
        for (const sim::Plot& p : w.roll->plots()) {
            const sim::PlotRaw& raw = w.roll->raws().plots()[static_cast<std::size_t>(p.raw)];
            out.insert(out.end(), {static_cast<std::int64_t>(p.tenure), p.playerIsDuke ? 1 : 0,
                                   raw.chargeRent, raw.groundPenny});
        }
    }
    intsOut(ret, out);
}

// work_petition(plot, purse) -> [TenureResult, what it cost]. The Flame
// re-lets a vacant charge for the first quarter's charge-rent; the script
// takes the cost out of the purse.
void workPetition(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    if (w.roll == nullptr || !w.roll->loaded()) {
        intsRet(ret, {static_cast<std::int64_t>(sim::TenureResult::NoSuchThing), 0});
        return;
    }
    const std::int32_t purse = std::max(0, smallArg(args, 1));
    w.roll->setPlayerCoin(purse);
    const sim::TenureResult got = w.roll->petitionForCharge(smallArg(args, 0));
    intsRet(ret, {static_cast<std::int64_t>(got), purse - w.roll->playerCoin()});
}

// work_plot(id) -> the plot's index on the roll, -1 for none ("C4_GULLET").
void workPlot(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    intRet(ret, w.roll != nullptr ? w.roll->plotNamed(textArg(args, 0)) : -1);
}

// ---------------------------------------------------------------- words
// work_text(kind, id, what) -> codes.
//   0 a contract by id: 0 label, 1 brief, 2 broker, 3 patron, 4 source,
//     5 the piece it names, 6 its offer
//   1 an errand by id: 0 verb, 1 brief, 2 giver, 3 giver's place, 4 target,
//     5 target's place, 6 its template
//   2 a questline by index: 0 id, 1 title, 2 guild, 3 giver
//   3 a stage, id line * 64 + stage: 0 key, 1 kind, 2 party, 3 label,
//     4 objective, 5 log, 6 bark key, 7 counter
//   4 the journal's log, by line
//   5 a legend title, id track * 8 + rung; what 1 is the track's name
//   6 a plot by index: 0 id, 1 name, 2 who holds the charge, 3 the den duke
//   7 a broker by index: 0 id, 1 guild, 2 label, 3 what he needs of you
//   8 a good's word for so many of it: id the good, what the count
void workText(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const WorkPart& w = s.part<WorkPart>();
    const std::int64_t id = intArg(args, 1);
    const std::int64_t what = intArg(args, 2);
    if (!w.loaded) {
        codesRet(ret, {});
        return;
    }
    switch (intArg(args, 0)) {
        case 0: {
            const sim::Contract* c = w.board.find(static_cast<std::int32_t>(id));
            if (c == nullptr) {
                break;
            }
            const std::string_view words[] = {c->label, c->brief, c->broker, c->patron,
                                              c->source, c->thing, c->offerId};
            codesRet(ret, what >= 0 && what < 7 ? words[what] : std::string_view{});
            return;
        }
        case 1: {
            for (const sim::RadiantObjective& r : w.errands) {
                if (r.id == id) {
                    const std::string_view words[] = {r.verb, r.brief, r.giverName,
                                                      r.giverPlace, r.targetName,
                                                      r.targetPlace, r.templateId};
                    codesRet(ret, what >= 0 && what < 7 ? words[what] : std::string_view{});
                    return;
                }
            }
            break;
        }
        case 2: {
            const sim::Questline* line = lineAt(w, id);
            if (line == nullptr) {
                break;
            }
            const std::string_view words[] = {line->id, line->title, line->faction, line->giver};
            codesRet(ret, what >= 0 && what < 4 ? words[what] : std::string_view{});
            return;
        }
        case 3: {
            const sim::Questline* line = lineAt(w, id / 64);
            const std::int64_t at = id % 64;
            if (line == nullptr || at < 0 || static_cast<std::size_t>(at) >= line->stages.size()) {
                break;
            }
            const sim::QuestStage& st = line->stages[static_cast<std::size_t>(at)];
            const std::string_view words[] = {st.key,       sim::stageKindName(st.kind),
                                              st.party,     st.label,
                                              st.objective, st.log,
                                              st.barkKey,   st.counter};
            codesRet(ret, what >= 0 && what < 8 ? words[what] : std::string_view{});
            return;
        }
        case 4: {
            const auto& log = w.journal.log();
            if (id >= 0 && static_cast<std::size_t>(id) < log.size()) {
                codesRet(ret, log[static_cast<std::size_t>(id)]);
                return;
            }
            break;
        }
        case 5: {
            const auto track = static_cast<sim::LegendTrack>(
                std::clamp<std::int64_t>(id / 8, 0, sim::kLegendTracks - 1));
            codesRet(ret, what == 1 ? sim::legendTrackName(track)
                                    : sim::legendTitle(track, static_cast<std::int32_t>(id % 8)));
            return;
        }
        case 6: {
            if (w.roll == nullptr || id < 0 ||
                static_cast<std::size_t>(id) >= w.roll->plots().size()) {
                break;
            }
            const sim::Plot& p = w.roll->plots()[static_cast<std::size_t>(id)];
            const sim::PlotRaw& raw = w.roll->raws().plots()[static_cast<std::size_t>(p.raw)];
            std::string holder = p.heldBy;
            if (holder.empty() && !raw.denDuke.empty()) {
                const sim::Notable* duke = w.notables->find(raw.denDuke);
                holder = duke != nullptr ? duke->name : raw.denDuke;
            }
            const std::string_view words[] = {raw.id, raw.name, holder, raw.denDuke};
            codesRet(ret, what >= 0 && what < 4 ? words[what] : std::string_view{});
            return;
        }
        case 7: {
            const auto& all = w.raws->brokers();
            if (id < 0 || static_cast<std::size_t>(id) >= all.size()) {
                break;
            }
            const sim::ContractBroker& b = all[static_cast<std::size_t>(id)];
            const std::string_view words[] = {b.id, b.faction, b.label, b.needs};
            codesRet(ret, what >= 0 && what < 4 ? words[what] : std::string_view{});
            return;
        }
        case 8: {
            if (id < 0 || id >= static_cast<std::int64_t>(sim::kContrabandCount)) {
                break;
            }
            codesRet(ret, sim::contrabandLabelFor(static_cast<sim::Contraband>(id),
                                                  static_cast<std::int32_t>(what)));
            return;
        }
        default:
            break;
    }
    codesRet(ret, {});
}

// ---------------------------------------------------------------- a save
// work_keep() -> the bytes: the board, the journal, the errands, the roll.
void workKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const WorkPart& w = s.part<WorkPart>();
    std::vector<std::uint8_t> out;
    if (w.loaded) {
        std::vector<std::uint8_t> board, journal, roll;
        w.board.encodeSave(board);
        w.journal.encodeSave(journal);
        if (w.roll != nullptr) {
            w.roll->encodeSave(roll);
        }
        put32(out, 1);   // the shape of what follows
        put32(out, static_cast<std::uint32_t>(board.size()));
        out.insert(out.end(), board.begin(), board.end());
        put32(out, static_cast<std::uint32_t>(journal.size()));
        out.insert(out.end(), journal.begin(), journal.end());
        put32(out, static_cast<std::uint32_t>(roll.size()));
        out.insert(out.end(), roll.begin(), roll.end());
        put32(out, static_cast<std::uint32_t>(w.errandDay));
        put32(out, static_cast<std::uint32_t>(w.errandNext));
        put32(out, static_cast<std::uint32_t>(w.errandPaid));
        put32(out, static_cast<std::uint32_t>(w.errandEarned));
        put32(out, static_cast<std::uint32_t>(w.errands.size()));
        for (const sim::RadiantObjective& r : w.errands) {
            put32(out, static_cast<std::uint32_t>(r.id));
            putText(out, r.templateId);
            put32(out, static_cast<std::uint32_t>(r.kind));
            putText(out, r.verb);
            put32(out, static_cast<std::uint32_t>(r.giverActorId));
            putText(out, r.giverName);
            putText(out, r.giverPlace);
            put32(out, static_cast<std::uint32_t>(r.targetActorId));
            putText(out, r.targetName);
            putText(out, r.targetPlace);
            put32(out, static_cast<std::uint32_t>(r.good));
            put32(out, static_cast<std::uint32_t>(r.units));
            putText(out, r.brief);
            put32(out, static_cast<std::uint32_t>(r.pay));
            put32(out, static_cast<std::uint32_t>(r.postedOnDay));
            put32(out, static_cast<std::uint32_t>(r.state));
        }
    }
    std::vector<std::int64_t> codes(out.begin(), out.end());
    intsOut(ret, codes);
}

// work_take_back(bytes) -> 1 if it all came back. Anything that doesn't read
// leaves a clean board rather than half of one.
void workTakeBack(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    WorkPart& w = s.part<WorkPart>();
    const std::string_view bytes = textArg(args, 0);
    Reader r{std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(bytes.data()),
                                           bytes.size())};
    if (!w.loaded || bytes.empty() || r.u32() != 1) {
        intRet(ret, 0);
        return;
    }
    sim::ContractBoard board;
    board.attach(w.raws);
    sim::QuestJournal journal;
    const auto boardBytes = r.blob();
    const auto journalBytes = r.blob();
    const auto rollBytes = r.blob();
    bool ok = r.ok && board.decodeSave(boardBytes) && journal.decodeSave(journalBytes);
    std::vector<sim::RadiantObjective> errands;
    const std::int32_t day = r.i32();
    const std::int32_t next = r.i32();
    const std::int32_t paid = r.i32();
    const std::int32_t earned = r.i32();
    const std::uint32_t count = r.u32();
    for (std::uint32_t i = 0; ok && r.ok && i < count; ++i) {
        sim::RadiantObjective o;
        o.id = r.i32();
        o.templateId = r.text();
        o.kind = static_cast<sim::RadiantKind>(r.u32() & 1u);
        o.verb = r.text();
        o.giverActorId = r.i32();
        o.giverName = r.text();
        o.giverPlace = r.text();
        o.targetActorId = r.i32();
        o.targetName = r.text();
        o.targetPlace = r.text();
        o.good = static_cast<sim::Contraband>(
            std::min<std::uint32_t>(r.u32(), sim::kContrabandCount - 1));
        o.units = r.i32();
        o.brief = r.text();
        o.pay = r.i32();
        o.postedOnDay = r.i32();
        o.state = static_cast<sim::RadiantState>(std::min<std::uint32_t>(r.u32(), 2));
        errands.push_back(std::move(o));
    }
    ok = ok && r.ok;
    if (ok && w.roll != nullptr && !rollBytes.empty()) {
        ok = w.roll->decodeSave(rollBytes);
    }
    if (!ok) {
        intRet(ret, 0);
        return;
    }
    w.board = std::move(board);
    w.journal = std::move(journal);
    w.errands = std::move(errands);
    w.errandDay = day;
    w.errandSeed = 0;   // so the cell you're in draws its offers again
    w.errandNext = std::max(1, next);
    w.errandPaid = paid;
    w.errandEarned = earned;
    intRet(ret, 1);
}

}  // namespace

[[maybe_unused]] const bool added = addMethods({
    {"work_load", workLoad, Type::Ints, {Type::Bytes, Type::Int}, {"content_dir", "seed"}},
    {"work_day", workDay, Type::Int, {Type::Int, Type::Int}, {"day", "seed"}},
    {"work_contracts", workContracts, Type::Ints, {}, {}},
    {"work_board", workBoard, Type::Ints, {}, {}},
    {"work_take", workTake, Type::Int, {Type::Int}, {"id"}},
    {"work_turn_in", workTurnIn, Type::Ints, {Type::Int}, {"id"}},
    {"work_sanction", workSanction, Type::Int, {}, {}},
    {"work_recover", workRecover, Type::Int, {}, {}},
    {"work_seize", workSeize, Type::Int, {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"scalp", "dust", "moonshine", "flower", "artifact"}},
    {"work_quest", workQuest, Type::Ints, {Type::Int}, {"line"}},
    {"work_quest_complete", workQuestComplete, Type::Ints, {Type::Int, Type::Int, Type::Int},
     {"line", "stage", "effects"}},
    {"work_tally", workTally, Type::Int, {Type::Bytes}, {"counter"}},
    {"work_journal", workJournal, Type::Int, {}, {}},
    {"work_cast_clear", workCastClear, Type::Int, {}, {}},
    {"work_cast_add", workCastAdd, Type::Int, {Type::Int, Type::Int, Type::Bytes, Type::Bytes},
     {"id", "type", "name", "place"}},
    {"work_errands_day", workErrandsDay, Type::Int, {Type::Int, Type::Int}, {"day", "seed"}},
    {"work_errands", workErrands, Type::Ints, {}, {}},
    {"work_errand_take", workErrandTake, Type::Int, {Type::Int}, {"id"}},
    {"work_errand_settle", workErrandSettle, Type::Ints, {Type::Int}, {"id"}},
    {"work_legend", workLegend, Type::Ints, {Type::Int, Type::Int, Type::Int},
     {"read", "cold", "closed"}},
    {"work_roll", workRoll, Type::Ints, {Type::Int, Type::Int}, {"day", "purse"}},
    {"work_petition", workPetition, Type::Ints, {Type::Int, Type::Int}, {"plot", "purse"}},
    {"work_plot", workPlot, Type::Int, {Type::Bytes}, {"id"}},
    {"work_text", workText, Type::Ints, {Type::Int, Type::Int, Type::Int}, {"kind", "id", "what"}},
    {"work_keep", workKeep, Type::Ints, {}, {}},
    {"work_take_back", workTakeBack, Type::Int, {Type::Bytes}, {"bytes"}},
});

}  // namespace granadad::gdext
