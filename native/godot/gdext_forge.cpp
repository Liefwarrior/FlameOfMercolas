// The bench's (godot/game/forge.gd and forge_panel.gd): composing a crafting
// of your own at the priest's table. The bench is the sim's ForgeBench, kept
// on this file's own part of the Sim; what it costs, what the forge refuses
// and the id a composition gets are all spellforge.hpp's. A crafting that's
// struck goes onto the same shelf the raws' craftings sit on (s.crafts), so
// the cast (gdext_cast.cpp) opens it the way it opens any other.
//
// Every cell has a sim of its own, and the shelf on it is only the raws'. So
// what you composed goes back on with forge_add() each time a cell's bound,
// off what game/craft.gd keeps of it.

#include <nlohmann/json.hpp>

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

struct ForgePart : Part {
    sim::ForgeBench bench;
};

// No strings out of here: a name or a line comes back as codes, a byte each.
void codesInto(std::vector<std::int64_t>& out, std::string_view text) {
    for (const char c : text) {
        out.push_back(static_cast<unsigned char>(c));
    }
}

// An enum off the script, or its Unknown when it's out of range.
sim::EffectKind kindOf(std::int64_t v) {
    return v >= 0 && v < static_cast<std::int64_t>(sim::EffectKind::Unknown)
               ? static_cast<sim::EffectKind>(v)
               : sim::EffectKind::Unknown;
}
sim::EffectMode modeOf(std::int64_t v) {
    return v >= 0 && v < static_cast<std::int64_t>(sim::EffectMode::Unknown)
               ? static_cast<sim::EffectMode>(v)
               : sim::EffectMode::Unknown;
}
sim::TargetShape shapeOf(std::int64_t v) {
    return v >= 0 && v < static_cast<std::int64_t>(sim::TargetShape::Unknown)
               ? static_cast<sim::TargetShape>(v)
               : sim::TargetShape::Unknown;
}

// The bench as it stands, at this LINKCRAFT:
//   [active, field, axis, mode, magnitude, duration_ticks, target, range,
//    difficulty, error, ceiling]
// error is spellforge.hpp's ForgeError: the pairing table's first, and
// BeyondSkill (12) when it's legal but dearer than the ceiling.
void benchRet(const ForgePart& f, std::int32_t level, GDExtensionTypePtr ret) {
    const sim::ForgeBench& b = f.bench;
    const std::int32_t ceiling = sim::forgeCeilingFor(level);
    const std::int32_t difficulty = b.difficulty();
    sim::ForgeError error = b.error();
    if (error == sim::ForgeError::None && difficulty > ceiling) {
        error = sim::ForgeError::BeyondSkill;
    }
    intsRet(ret, {b.active ? 1 : 0, b.field, static_cast<std::int64_t>(b.axis),
                  static_cast<std::int64_t>(b.mode), b.magnitude, b.durationTicks,
                  static_cast<std::int64_t>(b.target), b.range(), difficulty,
                  static_cast<std::int64_t>(error), ceiling});
}

// The forged row as the raws would spell it, onto the cell's shelf. The
// shelf never takes a second row with an id it has, so this is safe to call
// on one it's already got. Returns where it sits, or -1.
std::int64_t shelve(Sim& s, const sim::Spell& spell) {
    if (s.crafts.find(spell.id) == nullptr) {
        nlohmann::json parts = nlohmann::json::array();
        for (const sim::SpellComponent& c : spell.components) {
            parts.push_back({{"effect", c.effect},
                             {"mode", c.mode},
                             {"magnitude", c.magnitude},
                             {"durationTicks", c.durationTicks}});
        }
        nlohmann::json row = {{"id", spell.id},
                              {"displayName", spell.displayName},
                              {"skill", spell.skill},
                              {"minLevel", spell.minLevel},
                              {"cooldownTicks", spell.cooldownTicks},
                              {"target", spell.target},
                              {"range", spell.range},
                              {"areaRadius", spell.areaRadius},
                              {"components", parts}};
        nlohmann::json doc = {{"spells", nlohmann::json::array({row})}};
        s.crafts.appendJson(doc.dump());
    }
    const std::vector<sim::Spell>& shelf = s.crafts.spells();
    for (std::size_t i = 0; i < shelf.size(); ++i) {
        if (shelf[i].id == spell.id) {
            return static_cast<std::int64_t>(i);
        }
    }
    return -1;
}

// forge_open(level) -> the bench, put down and picked up again: a wound, at
// a touch, one point, at once (ForgeBench::reset), with the cursor on MOVES.
void forgeOpen(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    ForgePart& f = s.part<ForgePart>();
    f.bench.reset();
    f.bench.active = true;
    benchRet(f, smallArg(args, 0), ret);
}

// forge_bench(level) -> the bench as it stands (see benchRet)
void forgeBench(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    benchRet(s.part<ForgePart>(), smallArg(args, 0), ret);
}

// forge_move(delta, level) -> the bench, its cursor moved that many fields
// (it wraps). Nothing moves on a bench that isn't up.
void forgeMove(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    ForgePart& f = s.part<ForgePart>();
    if (f.bench.active) {
        f.bench.moveField(smallArg(args, 0));
    }
    benchRet(f, smallArg(args, 1), ret);
}

// forge_adjust(delta, level) -> the bench, the field under the cursor nudged
// (ForgeBench::adjust: a new axis snaps the shape to one it can take, the
// shape field doesn't, and the rest clamp).
void forgeAdjust(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    ForgePart& f = s.part<ForgePart>();
    if (f.bench.active) {
        f.bench.adjust(smallArg(args, 0));
    }
    benchRet(f, smallArg(args, 1), ret);
}

// forge_set(axis, mode, magnitude, duration_ticks, target, level) -> the bench
// with those five laid straight on, nothing snapped and nothing clamped but
// the bench's own limits. A page's mouse and a check both set it this way.
void forgeSet(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    ForgePart& f = s.part<ForgePart>();
    sim::ForgeBench& b = f.bench;
    b.active = true;
    const sim::EffectKind axis = kindOf(intArg(args, 0));
    const sim::EffectMode mode = modeOf(intArg(args, 1));
    const sim::TargetShape target = shapeOf(intArg(args, 4));
    if (axis != sim::EffectKind::Unknown) {
        b.axis = axis;
    }
    if (mode != sim::EffectMode::Unknown) {
        b.mode = mode;
    }
    if (target != sim::TargetShape::Unknown) {
        b.target = target;
    }
    b.magnitude = std::clamp(smallArg(args, 2), -sim::kBenchMagnitudeLimit, sim::kBenchMagnitudeLimit);
    b.durationTicks = std::clamp(smallArg(args, 3), 0, sim::kBenchDurationLimit);
    benchRet(f, smallArg(args, 5), ret);
}

// forge_close() -> 1 if a bench was up. Tools down: the composition goes.
void forgeClose(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    ForgePart& f = s.part<ForgePart>();
    const bool was = f.bench.active;
    f.bench.reset();
    intRet(ret, was ? 1 : 0);
}

// forge_commit(level, name) -> [ok, error, difficulty, ceiling, index, then
//                               the id's codes]
// DialogueDirector::commitForge's forge: compose, price, refuse by name. A
// refusal leaves the bench up and as it was, to be fixed. A strike puts the
// crafting on the shelf (index is where) and puts the bench down. `name` is
// what the crafting's called; the forge's own if it's empty. The id is the
// composition's own (forgedSpellId), so the same one struck twice is the
// same crafting.
void forgeCommit(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    ForgePart& f = s.part<ForgePart>();
    const std::int32_t level = smallArg(args, 0);
    const std::int32_t ceiling = sim::forgeCeilingFor(level);
    if (!f.bench.active) {
        intsOut(ret, {0, static_cast<std::int64_t>(sim::ForgeError::NoComponents), 0, ceiling, -1});
        return;
    }
    sim::ForgeRequest request = f.bench.request();
    request.displayName = std::string(textArg(args, 1));
    const sim::ForgeResult result = sim::forgeSpell(request, level);
    if (!result.ok) {
        intsOut(ret, {0, static_cast<std::int64_t>(result.error), result.difficulty, ceiling, -1});
        return;
    }
    const std::int64_t index = shelve(s, result.spell);
    f.bench.reset();
    std::vector<std::int64_t> out = {1, 0, result.difficulty, ceiling, index};
    codesInto(out, result.spell.id);
    intsOut(ret, out);
}

// forge_add(axis, mode, magnitude, duration_ticks, target, min_level, name)
//   -> [index, then the id's codes], or [-1] if the forge wouldn't have it
// A crafting you composed, back on this cell's shelf: forged again off what
// was kept, the way it was struck. The ceiling was met when it was struck and
// isn't asked again (the hands that made it don't unlearn it); the pairing
// table is, so a kept row that's been tampered with doesn't get on.
void forgeAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::ForgeBench b;
    b.active = true;
    b.axis = kindOf(intArg(args, 0));
    b.mode = modeOf(intArg(args, 1));
    b.magnitude = std::clamp(smallArg(args, 2), -sim::kBenchMagnitudeLimit, sim::kBenchMagnitudeLimit);
    b.durationTicks = std::clamp(smallArg(args, 3), 0, sim::kBenchDurationLimit);
    b.target = shapeOf(intArg(args, 4));
    sim::ForgeRequest request = b.request();
    request.displayName = std::string(textArg(args, 6));
    // No hands are too green for what they've already made: the deepest the
    // bench can price, and the level it was struck at put back after.
    constexpr std::int32_t kAnyHands = 1000;
    sim::ForgeResult result = sim::forgeSpell(request, kAnyHands);
    if (!result.ok) {
        intsOut(ret, {-1});
        return;
    }
    result.spell.minLevel = std::clamp(smallArg(args, 5), 0, kAnyHands);
    std::vector<std::int64_t> out = {shelve(s, result.spell)};
    codesInto(out, result.spell.id);
    intsOut(ret, out);
}

// forge_words(what, value) -> codes
// The bench in the words a player's allowed to see (spellforge.hpp's own,
// never the raws' keys): 0 a field's label, 1 an axis, 2 a shape in time,
// 3 a link, 4 a duration in seconds, 5 a refusal's reason.
void forgeWords(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t value = intArg(args, 1);
    std::string text;
    switch (intArg(args, 0)) {
        case 0:
            text = sim::ForgeBench{}.fieldLabel(static_cast<std::int32_t>(value));
            break;
        case 1:
            text = std::string(sim::effectKindWord(kindOf(value)));
            break;
        case 2:
            text = std::string(sim::effectModeWord(modeOf(value)));
            break;
        case 3:
            text = std::string(sim::targetShapeWord(shapeOf(value)));
            break;
        case 4:
            text = sim::durationWords(static_cast<std::int32_t>(std::clamp<std::int64_t>(value, 0, 1000000)));
            break;
        case 5:
            if (value >= 0 && value <= static_cast<std::int64_t>(sim::ForgeError::MoraleOutOfRange)) {
                text = std::string(sim::forgeErrorReason(static_cast<sim::ForgeError>(value)));
            }
            break;
        default:
            break;
    }
    std::vector<std::int64_t> out;
    codesInto(out, text);
    intsOut(ret, out);
}

// forge_rules() -> the bench's limits, in the order godot/game/forge.gd's
// Rule enum names them. Add at the END.
void forgeRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::kForgeFieldCount,         // 0, fields on the bench
                     sim::kBenchMagnitudeLimit,     // 1, the most a part moves
                     sim::kBenchDurationLimit,      // 2, the longest it runs, in ticks
                     sim::kBenchDurationStep,       // 3, a nudge on LASTS, in ticks
                     sim::kAttributeModifierLimit,  // 4, the most a tuning moves a string
                     sim::kLightMagnitudeMax,       // 5, the brightest a held light
                     sim::kOverTimePeriodTicks,     // 6, a trickle's cadence
                     sim::kHeldCadenceTicks,        // 7, a hold's shortest
                 });
}

[[maybe_unused]] const bool added = addMethods({
    {"forge_open", forgeOpen, Type::Ints, {Type::Int}, {"level"}},
    {"forge_bench", forgeBench, Type::Ints, {Type::Int}, {"level"}},
    {"forge_move", forgeMove, Type::Ints, {Type::Int, Type::Int}, {"delta", "level"}},
    {"forge_adjust", forgeAdjust, Type::Ints, {Type::Int, Type::Int}, {"delta", "level"}},
    {"forge_set", forgeSet, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"axis", "mode", "magnitude", "duration", "target", "level"}},
    {"forge_close", forgeClose, Type::Int, {}, {}},
    {"forge_commit", forgeCommit, Type::Ints, {Type::Int, Type::Bytes}, {"level", "name"}},
    {"forge_add", forgeAdd, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Bytes},
     {"axis", "mode", "magnitude", "duration", "target", "min_level", "name"}},
    {"forge_words", forgeWords, Type::Ints, {Type::Int, Type::Int}, {"what", "value"}},
    {"forge_rules", forgeRules, Type::Ints, {}, {}},
});

}  // namespace
}  // namespace granadad::gdext
