// The brawl and the nemesis (godot/game/steel.gd, godot/game/nemesis.gd).
//
// Two things the Gull kept and a Godot cell didn't have: the brawl's own rules
// (who's in it, whether it's turned lethal, who runs, the door), lifted out of
// the Tavern into sim/brawl_roster so both ask the same functions; and the
// NemesisBook, the old build's memory of everybody who ever put you down --
// the rung he climbs for it, the house he founds, the grudge, the purse.
//
// The book lives in a Part: nothing else here reads it. It reaches the guild
// ladders through s.standings when standings_load has run, so a winner's rise
// moves the ward's weight the way Tavern::applyDefeat did, and the purse
// through s.coin, the same one Trade reads.
//
// No strings out of here: a name or a line comes back as codes, a byte each.

#include <filesystem>

#include "gdext_common.hpp"
#include "../src/sim/brawl_roster.hpp"
#include "granadad/sim/nemesis.hpp"
#include "granadad/sim/watch.hpp"

namespace granadad::gdext {
namespace {

struct NemesisPart : Part {
    std::shared_ptr<const sim::FactionRegistry> factions;
    sim::NemesisBook book;
    sim::Rise last;
    sim::BrawlRoster roster;
    bool loaded = false;
};

void codesRet(GDExtensionTypePtr ret, std::string_view text) {
    std::vector<std::int64_t> codes;
    codes.reserve(text.size());
    for (const char c : text) {
        codes.push_back(static_cast<unsigned char>(c));
    }
    intsOut(ret, codes);
}

// nemesis_load(content_dir) -> the chapters the raws have. The guild ladders
// are the ones standings_load read if it's run; otherwise the book reads its
// own off the same raws, so a title still comes out right.
void nemesisLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    const std::filesystem::path dir(std::string(textArg(args, 0)));
    n.factions = s.factions != nullptr
                     ? s.factions
                     : std::make_shared<const sim::FactionRegistry>(sim::FactionRegistry::load(dir));
    n.book = sim::NemesisBook::load(dir, n.factions);
    n.last = sim::Rise{};
    n.loaded = true;
    intRet(ret, static_cast<std::int64_t>(n.book.chapters().chapters().size()));
}

// nemesis_defeat(who, job, trade, actor_id, day)
//   -> [happened, wins, rank, promoted, founded, members, took_charge,
//       coin_taken, faction, grudge]
// THE PLAYER WENT DOWN, and `who` (job family "trade.factor" or just "trade",
// skill id `trade`) stood over him. Tavern::applyDefeat's half of it that
// isn't the room: the book's rise, the ward's weight through the standings,
// and the purse -- what the book says he takes, never more than you have,
// off s.coin. Giving it to him is the script's (it has the street's purses).
void nemesisDefeat(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    sim::Defeat defeat;
    defeat.who = std::string(textArg(args, 0));
    const std::string_view job = textArg(args, 1);
    defeat.jobPrefix = std::string(job.substr(0, job.find('.')));
    defeat.trade = std::string(textArg(args, 2));
    defeat.actorId = smallArg(args, 3);
    defeat.day = smallArg(args, 4);
    defeat.playerCoin = s.coin;
    if (!n.loaded || defeat.who.empty()) {
        intsRet(ret, {});
        return;
    }
    sim::RiseWorld world;
    // Both registries are read off the same raws, so a faction's index is the
    // same in either: the ward's weight moves on the standings the sheet shows.
    if (s.factions != nullptr && s.factions->size() == n.factions->size()) {
        world.guilds = &s.standings;
    }
    n.last = n.book.recordDefeat(defeat, world);
    const std::int32_t taken = sim::defeatPurseTaken(s.coin, n.last.coinTaken);
    s.coin -= taken;
    n.last.coinTaken = taken;
    const sim::Nemesis* row = n.book.of(n.last.actorId);
    intsRet(ret, {n.last.happened ? 1 : 0, n.last.wins, n.last.rank, n.last.promoted ? 1 : 0,
                  n.last.founded ? 1 : 0, n.last.members, n.last.tookCharge ? 1 : 0, taken,
                  row != nullptr ? row->faction : -1, row != nullptr ? row->grudge : 0});
}

// nemesis_said(what) -> the last rise's words as codes. what: 0 who, 1 title,
// 2 the chapter he founded, 3 the plot he took, 4 the bark key the book picked,
// 5 the HUD line ("WHO IS NOW TITLE OF CHAPTER").
void nemesisSaid(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::Rise& r = s.part<NemesisPart>().last;
    switch (intArg(args, 0)) {
        case 0: codesRet(ret, r.who); break;
        case 1: codesRet(ret, r.title); break;
        case 2: codesRet(ret, r.chapterName); break;
        case 3: codesRet(ret, r.plotName); break;
        case 4: codesRet(ret, r.barkKey); break;
        case 5: codesRet(ret, r.line); break;
        default: codesRet(ret, {}); break;
    }
}

// nemesis_rival(actor_id) -> [wins, losses, grudge, rank, faction, chapter,
// weapon, intent, hunts], or [] if he's never put you down. The weapon and
// the intent are what he brings to the rematch (nemesisWeapon/nemesisIntent).
void nemesisRival(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::Nemesis* row = s.part<NemesisPart>().book.of(smallArg(args, 0));
    if (row == nullptr) {
        intsRet(ret, {});
        return;
    }
    intsRet(ret, {row->wins, row->losses, row->grudge, row->rank, row->faction, row->chapter,
                  static_cast<std::int64_t>(sim::nemesisWeapon(row->wins)),
                  static_cast<std::int64_t>(sim::nemesisIntent(row->wins)),
                  row->hunts() ? 1 : 0});
}

// nemesis_rival_text(actor_id, what) -> 0 his name, 1 his title, 2 his
// chapter's name, 3 his epithet. Empty for nobody.
void nemesisRivalText(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const NemesisPart& n = s.part<NemesisPart>();
    const sim::Nemesis* row = n.book.of(smallArg(args, 0));
    if (row == nullptr) {
        codesRet(ret, {});
        return;
    }
    switch (intArg(args, 1)) {
        case 0: codesRet(ret, row->who); break;
        case 1: codesRet(ret, row->title); break;
        case 2: {
            const auto& all = n.book.chapters().chapters();
            codesRet(ret, row->chapter >= 0 && static_cast<std::size_t>(row->chapter) < all.size()
                              ? std::string_view(all[static_cast<std::size_t>(row->chapter)].displayName)
                              : std::string_view{});
            break;
        }
        case 3: codesRet(ret, row->epithet); break;
        default: codesRet(ret, {}); break;
    }
}

// nemesis_named(who) -> his actor id, or -1. The book keys a rival by name
// first, so this is how the script finds him again in a cell that numbered
// its people differently.
void nemesisNamed(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::Nemesis* row = s.part<NemesisPart>().book.byName(textArg(args, 0));
    intRet(ret, row != nullptr ? row->actorId : -1);
}

// nemesis_rivals() -> every rival's actor id, in the book's order. Then the
// worst of them and how many times you've been put down, all told.
void nemesisRivals(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const sim::NemesisBook& book = s.part<NemesisPart>().book;
    std::vector<std::int64_t> ids;
    for (const sim::Nemesis& row : book.rivals()) {
        ids.push_back(row.actorId);
    }
    const sim::Nemesis* worst = book.worst();
    ids.push_back(worst != nullptr ? worst->actorId : -1);
    ids.push_back(book.defeats());
    intsOut(ret, ids);
}

// nemesis_victory(actor_id) -> his grudge after. You put him down: the grudge
// comes off and everything he built stays standing.
void nemesisVictory(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    const std::int32_t id = smallArg(args, 0);
    n.book.recordVictory(id);
    const sim::Nemesis* row = n.book.of(id);
    intRet(ret, row != nullptr ? row->grudge : -1);
}

// nemesis_keep() -> the book's own byte string, a number a byte.
void nemesisKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.part<NemesisPart>().book.encode();
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// nemesis_take(image) -> 1 if it took. Over the loaded book, so the raws stay.
void nemesisTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    const std::string_view image = textArg(args, 0);
    sim::NemesisBook next = n.book;
    if (!sim::NemesisBook::decode(std::vector<std::uint8_t>(image.begin(), image.end()), next)) {
        intRet(ret, 0);
        return;
    }
    n.book = std::move(next);
    intRet(ret, 1);
}

// --- the brawl ----------------------------------------------------------------

// brawl_rules() -> the numbers the script fights on, all the Tavern's:
// [floor_s, stand_hp_of_4, fight_s, watch_sight_tiles, stand_back_radius,
//  stand_back_tiles, warn_radius_q8, grace_s, barred_s, shove_q8,
//  blackout_hours, sub_one]
void brawlRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {sim::kStreetFloorSeconds, 1, sim::kStreetFightSeconds, sim::kWatchSightTiles,
                  sim::kStandBackRadiusTiles, sim::kStandBackTiles, sim::kWarnRadius,
                  sim::kGraceSeconds, sim::kBarredSeconds, sim::kEjectionShove,
                  sim::kBlackoutHours, sim::kSubOne});
}

// brawl_class(fighters) -> 0 Brawl, 1 Lethal. A byte a fighter: the weapon
// (brawl.hpp's Weapon) in the low three bits, the intent in the next two, and
// bit 5 set if he's bloodied. classifyFight, which is all of B1..B3.
void brawlClass(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view packed = textArg(args, 0);
    std::vector<sim::Fighter> fighters;
    std::int32_t id = 0;
    for (const char c : packed) {
        const auto b = static_cast<unsigned char>(c);
        sim::Fighter f;
        f.actorId = id++;
        f.weapon = static_cast<sim::Weapon>(std::min<unsigned>(b & 7u, 4u));
        f.intent = static_cast<sim::Intent>(std::min<unsigned>((b >> 3) & 3u, 2u));
        f.hpMax = 4;
        f.hp = (b & 32u) != 0 ? 1 : 4;
        fighters.push_back(f);
    }
    intRet(ret, static_cast<std::int64_t>(sim::classifyFight(fighters)));
}

// brawl_struck(job, bouncer) -> [answer, intent, ward_type]. What a body with
// this job does when it's hit: 0 runs, 1 swings back, 2 cowers; and how far
// it means to take it if it swings.
void brawlStruck(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::WardType type = sim::wardTypeForJob(textArg(args, 0));
    const bool bouncer = intArg(args, 1) != 0;
    const sim::StruckAnswer answer =
        bouncer ? sim::StruckAnswer::FightBack : sim::struckAnswer(type);
    intsRet(ret, {static_cast<std::int64_t>(answer),
                  static_cast<std::int64_t>(sim::struckIntent(type, bouncer)),
                  static_cast<std::int64_t>(type)});
}

// brawl_routs(professional, intent, hp, hp_max) -> 1 if he breaks and runs
// once steel's out.
void brawlRouts(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t intent = std::clamp<std::int64_t>(intArg(args, 1), 0, 2);
    intRet(ret, sim::routsUnderLethal(false, intArg(args, 0) != 0, false,
                                      static_cast<sim::Intent>(intent), smallArg(args, 2),
                                      smallArg(args, 3))
                    ? 1
                    : 0);
}

// brawl_away(dx, dy) -> [sx, sy]: the way somebody stands back.
void brawlAway(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::StepAway away = sim::standBackStep(smallArg(args, 0), smallArg(args, 1));
    intsRet(ret, {away.x, away.y});
}

// brawl_join(id) -> 1 if he's new to it.  brawl_leave(id).  brawl_in(id).
// brawl_clear(): the fight's over.
void brawlJoin(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.part<NemesisPart>().roster.join(smallArg(args, 0)) ? 1 : 0);
}
void brawlLeave(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    n.roster.leave(smallArg(args, 0));
    intRet(ret, static_cast<std::int64_t>(n.roster.brawlers().size()));
}
void brawlIn(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.part<NemesisPart>().roster.has(smallArg(args, 0)) ? 1 : 0);
}
void brawlClear(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    s.part<NemesisPart>().roster.clear();
    intRet(ret, 0);
}

// brawl_lethal(fight_class) -> 1 on the edge: the first blow it's Lethal.
void brawlLethal(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const bool edge = s.part<NemesisPart>().roster.classify(
        intArg(args, 0) != 0 ? sim::FightClass::Lethal : sim::FightClass::Brawl);
    intRet(ret, edge ? 1 : 0);
}

void doorRet(const NemesisPart& n, GDExtensionTypePtr ret, std::int64_t extra) {
    const sim::BrawlRoster& r = n.roster;
    intsRet(ret, {static_cast<std::int64_t>(r.standing()), r.offences(), r.warnings(),
                  r.ejections(), r.barredUntil(), extra});
}

// The door, all answering [standing, offences, warnings, ejections,
// barred_until, extra]. standing is tavern.hpp's Standing.
//   door()                        what it is now; extra 0
//   door_offence(offence)          Offence: 0 brawled, 1 stole, 2 refused to leave
//   door_warn(now)                 the bouncer's said it; extra is the warning's number
//   door_tick(now, inside, grace)  warned and gone, warned too long, barred long enough
//   door_out(now)                  thrown out and outside now: barred
//   door_floored()                 put down in the room
//   door_grace()                   -> seconds of rope; Tavern's sum, off the sheet
void door(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    doorRet(s.part<NemesisPart>(), ret, 0);
}
void doorOffence(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    const std::int64_t o = std::clamp<std::int64_t>(intArg(args, 0), 0, 2);
    n.roster.offence(static_cast<sim::Offence>(o));
    doorRet(n, ret, 0);
}
void doorWarn(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    const std::int32_t said = n.roster.warn(intArg(args, 0));
    doorRet(n, ret, said);
}
void doorTick(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    n.roster.tick(intArg(args, 0), intArg(args, 1) != 0, smallArg(args, 2));
    doorRet(n, ret, 0);
}
void doorOut(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    n.roster.thrownOut(intArg(args, 0));
    doorRet(n, ret, 0);
}
void doorFloored(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    NemesisPart& n = s.part<NemesisPart>();
    n.roster.floored();
    doorRet(n, ret, 0);
}
void doorGrace(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    // Tavern::graceSecondsForPlayer over the sheet's own standings and the
    // ledger's warrant: the Watch's weight against the roofs', its `grace`.
    const std::int32_t watch = s.factions != nullptr ? s.factions->indexOf("watch") : -1;
    const std::int32_t roofs = s.factions != nullptr ? s.factions->indexOf("skyrunners") : -1;
    if (watch < 0 || roofs < 0) {
        intRet(ret, sim::graceSeconds(false, 0, 0, false, false));
        return;
    }
    intRet(ret, sim::graceSeconds(true, s.standings.influence(watch), s.standings.influence(roofs),
                                  s.standings.unlocked(watch, "grace"), s.crimes.warrant()));
}
// door_keep() -> six ints.  door_take(standing, offences, warnings, ejections,
// warned_at, barred_until) -> 1 if it took.
void doorKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, s.part<NemesisPart>().roster.keep());
}
void doorTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    std::vector<std::int64_t> kept;
    for (int i = 0; i < 6; ++i) {
        kept.push_back(intArg(args, i));
    }
    intRet(ret, s.part<NemesisPart>().roster.take(kept) ? 1 : 0);
}

[[maybe_unused]] const bool added = addMethods({
    {"nemesis_load", nemesisLoad, Type::Int, {Type::Bytes}, {"content_dir"}},
    {"nemesis_defeat", nemesisDefeat, Type::Ints,
     {Type::Bytes, Type::Bytes, Type::Bytes, Type::Int, Type::Int},
     {"who", "job", "trade", "actor_id", "day"}},
    {"nemesis_said", nemesisSaid, Type::Ints, {Type::Int}, {"what"}},
    {"nemesis_rival", nemesisRival, Type::Ints, {Type::Int}, {"actor_id"}},
    {"nemesis_rival_text", nemesisRivalText, Type::Ints, {Type::Int, Type::Int}, {"actor_id", "what"}},
    {"nemesis_named", nemesisNamed, Type::Int, {Type::Bytes}, {"who"}},
    {"nemesis_rivals", nemesisRivals, Type::Ints, {}, {}},
    {"nemesis_victory", nemesisVictory, Type::Int, {Type::Int}, {"actor_id"}},
    {"nemesis_keep", nemesisKeep, Type::Ints, {}, {}},
    {"nemesis_take", nemesisTake, Type::Int, {Type::Bytes}, {"image"}},
    {"brawl_rules", brawlRules, Type::Ints, {}, {}},
    {"brawl_class", brawlClass, Type::Int, {Type::Bytes}, {"fighters"}},
    {"brawl_struck", brawlStruck, Type::Ints, {Type::Bytes, Type::Int}, {"job", "bouncer"}},
    {"brawl_routs", brawlRouts, Type::Int, {Type::Int, Type::Int, Type::Int, Type::Int},
     {"professional", "intent", "hp", "hp_max"}},
    {"brawl_away", brawlAway, Type::Ints, {Type::Int, Type::Int}, {"dx", "dy"}},
    {"brawl_join", brawlJoin, Type::Int, {Type::Int}, {"id"}},
    {"brawl_leave", brawlLeave, Type::Int, {Type::Int}, {"id"}},
    {"brawl_in", brawlIn, Type::Int, {Type::Int}, {"id"}},
    {"brawl_clear", brawlClear, Type::Int, {}, {}},
    {"brawl_lethal", brawlLethal, Type::Int, {Type::Int}, {"fight_class"}},
    {"door", door, Type::Ints, {}, {}},
    {"door_offence", doorOffence, Type::Ints, {Type::Int}, {"offence"}},
    {"door_warn", doorWarn, Type::Ints, {Type::Int}, {"now"}},
    {"door_tick", doorTick, Type::Ints, {Type::Int, Type::Int, Type::Int}, {"now", "inside", "grace"}},
    {"door_out", doorOut, Type::Ints, {Type::Int}, {"now"}},
    {"door_floored", doorFloored, Type::Ints, {}, {}},
    {"door_grace", doorGrace, Type::Int, {}, {}},
    {"door_keep", doorKeep, Type::Ints, {}, {}},
    {"door_take", doorTake, Type::Int,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"standing", "offences", "warnings", "ejections", "warned_at", "barred_until"}},
});

}  // namespace
}  // namespace granadad::gdext
