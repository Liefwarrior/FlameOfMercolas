// Where you stand with the ward's five guilds (faction.hpp,
// godot/game/standing.gd): on the roll or not, which rung, what they think of
// you and what each is worth in the ward.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

// standings_load(content_dir) -> how many guilds the raws have. Every row at
// nothing: off the roll, standing 0, influence where the ladder starts it.
void standingsLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.factions = std::make_shared<const sim::FactionRegistry>(
        sim::FactionRegistry::load(std::filesystem::path(std::string(textArg(args, 0)))));
    s.standings.attach(s.factions);
    intRet(ret, static_cast<std::int64_t>(s.standings.size()));
}

// standings_seed(content_dir, homeland) -> rows seeded. What a homeland's
// people already think of you before you've done a thing, the old build's
// character_build.cpp: seeded straight onto the row, no rival mirror.
void standingsSeed(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::filesystem::path dir(std::string(textArg(args, 0)));
    const std::string homeland(textArg(args, 1));
    std::int64_t seeded = 0;
    if (s.factions != nullptr && !homeland.empty()) {
        const sim::SkillTrack raws = sim::SkillTrack::load(dir);
        const sim::HomelandRegistry lands = sim::HomelandRegistry::load(dir, raws, *s.factions);
        if (const sim::Homeland* land = lands.find(homeland); land != nullptr) {
            sim::ChargenEffects fx;
            sim::foldHomeland(fx, *land);
            for (const auto& [id, delta] : fx.factionStandings) {
                const std::int32_t index = s.factions->indexOf(id);
                if (index >= 0 && delta != 0) {
                    s.standings.seedStanding(index, delta);
                    ++seeded;
                }
            }
        }
    }
    intRet(ret, seeded);
}

// standing_seed(faction, standing) -> 1 if the guild's there. A new body's
// row written straight, the way character_build.cpp seeds the homeland and the
// past together: the sum goes on once, no rival mirror.
void standingSeedRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t index = s.factions == nullptr ? -1 : s.factions->indexOf(textArg(args, 0));
    if (index < 0) {
        intRet(ret, 0);
        return;
    }
    s.standings.seedStanding(index, smallArg(args, 1));
    intRet(ret, 1);
}

std::int32_t factionArg(const Sim& s, const GDExtensionConstTypePtr* args, int i) {
    return s.factions == nullptr ? -1 : s.factions->indexOf(textArg(args, i));
}

// standing(faction) -> [index, member, rank, standing, influence, next_standing,
//                       next_skill], or [] for no such guild. The next two are
// what the next rung costs, -1 for both at the top of the ladder.
void standingRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = factionArg(s, args, 0);
    if (i < 0) {
        intsOut(ret, {});
        return;
    }
    const sim::FactionRank* next = s.standings.nextRung(i);
    intsRet(ret, {i, s.standings.isMember(i) ? 1 : 0, s.standings.rank(i), s.standings.standing(i),
                  s.standings.influence(i), next == nullptr ? -1 : next->standing,
                  next == nullptr ? -1 : next->skillLevel});
}

// standing_unlocked(faction, token) -> 1 when a rung you hold opens it.
void standingUnlocked(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.standings.unlocked(factionArg(s, args, 0), textArg(args, 1)) ? 1 : 0);
}

// standing_deed(faction, deed) -> your standing with them after. `deed` is
// social.hpp's Deed: a thing done to one of theirs, which they hear about
// secondhand.
void standingDeed(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = factionArg(s, args, 0);
    const std::int64_t deed = intArg(args, 1);
    if (i >= 0 && deed >= 0 && deed < static_cast<std::int64_t>(sim::kDeedCount)) {
        s.standings.recordDeed(i, static_cast<sim::Deed>(deed));
    }
    intRet(ret, s.standings.standing(i));
}

// standing_add(faction, delta) -> your standing with them after. The rivals
// take half of it the other way (the mirror).
void standingAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = factionArg(s, args, 0);
    if (i >= 0) {
        s.standings.addStanding(i, std::clamp(smallArg(args, 1), -200, 200));
    }
    intRet(ret, s.standings.standing(i));
}

// standing_join(faction) / standing_advance(faction) -> faction.hpp's
// LadderResult, 0 granted. Every rung is earned, the first included: standing
// with them and a level in the ladder's own skill, off your sheet.
void standingJoin(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, static_cast<std::int64_t>(s.standings.join(factionArg(s, args, 0), s.skills)));
}

void standingAdvance(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, static_cast<std::int64_t>(s.standings.advance(factionArg(s, args, 0), s.skills)));
}

// standing_price(faction) -> the percent a counter run by one of theirs moves
// for you (guildPricePercent), 0 for no guild.
void standingPrice(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = factionArg(s, args, 0);
    intRet(ret, i < 0 ? 0 : sim::guildPricePercent(s.standings, i));
}

// faction_for_job(family) -> the guild that claims a job family ("trade",
// "clergy"), or -1. Out of the owner's factions.json, not a table here.
void factionForJob(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.factions == nullptr ? -1 : s.factions->factionForJobPrefix(textArg(args, 0)));
}

// standings_keep() -> the ledger as bytes (FactionLedger's own codec).
void standingsKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.standings.encode();
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// standings_take(image) -> 1 if it took. Decoded over a copy of the loaded
// ledger so the registry stays attached, and refused whole if the row count
// isn't the raws' (a save from before a guild was added).
void standingsTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    sim::FactionLedger next = s.standings;
    if (s.factions == nullptr ||
        !sim::FactionLedger::decode(std::vector<std::uint8_t>(image.begin(), image.end()), next) ||
        next.size() != s.factions->size()) {
        intRet(ret, 0);
        return;
    }
    s.standings = std::move(next);
    intRet(ret, 1);
}

[[maybe_unused]] const bool added = addMethods({
    {"standings_load", standingsLoad, Type::Int, {Type::Bytes}, {"content_dir"}},
    {"standings_seed", standingsSeed, Type::Int, {Type::Bytes, Type::Bytes}, {"content_dir", "homeland"}},
    {"standing_seed", standingSeedRow, Type::Int, {Type::Bytes, Type::Int}, {"faction", "standing"}},
    {"standing", standingRow, Type::Ints, {Type::Bytes}, {"faction"}},
    {"standing_unlocked", standingUnlocked, Type::Int, {Type::Bytes, Type::Bytes}, {"faction", "token"}},
    {"standing_deed", standingDeed, Type::Int, {Type::Bytes, Type::Int}, {"faction", "deed"}},
    {"standing_add", standingAdd, Type::Int, {Type::Bytes, Type::Int}, {"faction", "delta"}},
    {"standing_join", standingJoin, Type::Int, {Type::Bytes}, {"faction"}},
    {"standing_advance", standingAdvance, Type::Int, {Type::Bytes}, {"faction"}},
    {"standing_price", standingPrice, Type::Int, {Type::Bytes}, {"faction"}},
    {"faction_for_job", factionForJob, Type::Int, {Type::Bytes}, {"family"}},
    {"standings_keep", standingsKeep, Type::Ints, {}, {}},
    {"standings_take", standingsTake, Type::Int, {Type::Bytes}, {"image"}},
});

}  // namespace
}  // namespace granadad::gdext
