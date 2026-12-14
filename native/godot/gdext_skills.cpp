// The player's skills (godot/game/sheet.gd): the levels, the uses toward the
// next, and the dagger's pace -- social.hpp's SkillTrack, the same one the
// tavern levels.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

// skills_load(content_dir) -> how many skills the raws have. Every one at 0,
// nothing used. A body coming through a door takes its own back after this.
void skillsLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.skills = sim::SkillTrack::load(std::filesystem::path(std::string(textArg(args, 0))));
    intRet(ret, static_cast<std::int64_t>(s.skills.size()));
}

// skills_start(content_dir, companion, calling, homeland) -> skills set
// A new body's skills, the way the old build's door made them
// (render/character_build.cpp): a quick start's sheet whole off its companion
// file, or else the calling's Primary, Major and Minor at their starting
// levels, and the homeland's leanings on top of either. Empty means none.
void skillsStart(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::filesystem::path dir(std::string(textArg(args, 0)));
    const std::string companion(textArg(args, 1));
    const std::string calling(textArg(args, 2));
    const std::string homeland(textArg(args, 3));
    s.skills = sim::SkillTrack::load(dir);
    std::int64_t set = 0;
    if (!companion.empty()) {
        const sim::CompanionTemplate quick = sim::CompanionTemplate::load(dir, companion);
        if (quick.loaded()) {
            set += quick.applyStartingSkills(s.skills);
        }
    } else if (!calling.empty()) {
        const sim::CallingRegistry callings = sim::CallingRegistry::load(dir, s.skills);
        if (const sim::CallingTemplate* trade = callings.find(calling); trade != nullptr) {
            const auto tier = [&s, &set](const std::vector<std::string>& ids, sim::SkillDesignation d) {
                for (const std::string& id : ids) {
                    if (s.skills.setLevel(id, sim::startingLevelFor(d))) {
                        ++set;
                    }
                }
            };
            tier(trade->primary, sim::SkillDesignation::Primary);
            tier(trade->major, sim::SkillDesignation::Major);
            tier(trade->minor, sim::SkillDesignation::Minor);
        }
    }
    if (!homeland.empty()) {
        const sim::FactionRegistry factions = sim::FactionRegistry::load(dir);
        const sim::HomelandRegistry lands = sim::HomelandRegistry::load(dir, s.skills, factions);
        if (const sim::Homeland* land = lands.find(homeland); land != nullptr) {
            sim::ChargenEffects fx;
            sim::foldHomeland(fx, *land);
            set += sim::applySkillDeltas(s.skills, fx);
        }
    }
    intRet(ret, set);
}

// skill(id) -> [level, uses, need, governing, aptitude], or [] for no such
// skill. `need` is the uses the next level takes at this body's pace (0 at
// the top); `governing` is the attribute's index or -1; `aptitude` is
// attributes.hpp's AptitudeTier.
void skillRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::SkillTrack::Entry* e = s.skills.find(textArg(args, 0));
    if (e == nullptr) {
        intsOut(ret, {});
        return;
    }
    const std::int64_t need = e->level >= 100 ? 0 : s.skills.scaledUsesForLevel(e->id, e->level);
    intsRet(ret, {e->level, e->uses, need,
                  e->governingAttribute.has_value() ? static_cast<std::int64_t>(*e->governingAttribute) : -1,
                  static_cast<std::int64_t>(e->aptitudeTier)});
}

// skill_use(id, effort) -> [rose, level, uses, need]
// You get better at a thing by doing it (SkillTrack::use): `effort` uses
// toward the next level, and `rose` is 1 when that was the one that did it.
void skillUse(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string id(textArg(args, 0));
    const bool rose = s.skills.use(id, std::max(1, smallArg(args, 1)));
    const sim::SkillTrack::Entry* e = s.skills.find(id);
    if (e == nullptr) {
        intsOut(ret, {});
        return;
    }
    const std::int64_t need = e->level >= 100 ? 0 : s.skills.scaledUsesForLevel(e->id, e->level);
    intsRet(ret, {rose ? 1 : 0, e->level, e->uses, need});
}

// skills_add(id, delta) -> the level it's at now, or -1 for no such skill.
// What a past or a calling of your own puts on top of where the sheet started
// it, clamped the way every setLevel is (chargen_raws.cpp's applySkillDeltas,
// one skill at a time).
void skillsAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string id(textArg(args, 0));
    if (!s.skills.setLevel(id, s.skills.level(id) + smallArg(args, 1))) {
        intRet(ret, -1);
        return;
    }
    intRet(ret, s.skills.level(id));
}

// skills_keep() -> the skills as bytes (SkillTrack's own save frame).
void skillsKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::uint8_t> image;
    s.skills.encodeSave(image);
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// skills_take(image) -> 1 if it took. Atomic: refused whole, nothing changes.
void skillsTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    const std::vector<std::uint8_t> bytes(image.begin(), image.end());
    intRet(ret, s.skills.decodeSave(bytes) ? 1 : 0);
}

[[maybe_unused]] const bool added = addMethods({
    {"skills_load", skillsLoad, Type::Int,
     {Type::Bytes},
     {"content_dir"}},
    {"skills_start", skillsStart, Type::Int,
     {Type::Bytes, Type::Bytes, Type::Bytes, Type::Bytes},
     {"content_dir", "companion", "calling", "homeland"}},
    {"skill", skillRow, Type::Ints,
     {Type::Bytes},
     {"id"}},
    {"skill_use", skillUse, Type::Ints,
     {Type::Bytes, Type::Int},
     {"id", "effort"}},
    {"skills_add", skillsAdd, Type::Int,
     {Type::Bytes, Type::Int},
     {"id", "delta"}},
    {"skills_keep", skillsKeep, Type::Ints,
     {},
     {}},
    {"skills_take", skillsTake, Type::Int,
     {Type::Bytes},
     {"image"}},
});

}  // namespace
}  // namespace granadad::gdext
