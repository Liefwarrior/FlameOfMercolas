// The cast's (godot/game/craft.gd): the shelf out of content/raws/spells, the
// order the priest hands it over in, what a crafting costs and whether it
// opens, the tunings and the link meter. Tavern::playerCastEquipped's
// clauses, off the sim's own Spellbook.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

const sim::Spell* craftAt(const Sim& s, std::int64_t index) {
    const std::vector<sim::Spell>& shelf = s.crafts.spells();
    return index >= 0 && static_cast<std::size_t>(index) < shelf.size()
               ? &shelf[static_cast<std::size_t>(index)]
               : nullptr;
}

// Why a crafting can't be opened at all, said before anything is spent: the
// cast's own ladder, in its own order. 0 is "it can". The numbers are
// godot/game/craft.gd's NO table. Add at the END.
std::int64_t craftRefusal(const sim::Spell& spell) {
    const sim::TargetShape shape = sim::targetShapeOf(spell.target);
    for (const sim::SpellComponent& part : spell.components) {
        const sim::EffectMode mode = sim::effectModeOf(part.mode);
        switch (sim::effectKindOf(part.effect)) {
            case sim::EffectKind::Vitality:
                if (mode != sim::EffectMode::Instant && mode != sim::EffectMode::OverTime) {
                    return 1;
                }
                break;
            case sim::EffectKind::Temperature:
                return 2;
            case sim::EffectKind::Attribute:
                if (shape != sim::TargetShape::Self) {
                    return 3;
                }
                if (!sim::attributeFromRaw(part.param).has_value()) {
                    return 4;
                }
                break;
            case sim::EffectKind::Light:
                if (shape != sim::TargetShape::Self || mode != sim::EffectMode::WhileActive ||
                    part.magnitude < 1 || part.magnitude > sim::kLightMagnitudeMax) {
                    return 5;
                }
                break;
            case sim::EffectKind::Morale:
                if ((shape != sim::TargetShape::Touch && shape != sim::TargetShape::Bolt) ||
                    mode != sim::EffectMode::WhileActive || part.magnitude == 0) {
                    return 6;
                }
                break;
            case sim::EffectKind::Unknown:
                return 7;
        }
    }
    if (shape == sim::TargetShape::Ranged || shape == sim::TargetShape::Unknown) {
        return 8;
    }
    return 0;
}

// craft_load(json) -> how many craftings are on the shelf now
// `json` is one of content/raws/spells' files, whole. A second call adds to
// the first and never replaces a row that's already there.
void craftLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.crafts.appendJson(textArg(args, 0));
    intRet(ret, static_cast<std::int64_t>(s.crafts.size()));
}

// craft_find(id) -> where it sits on the shelf, or -1
void craftFind(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view id = textArg(args, 0);
    const std::vector<sim::Spell>& shelf = s.crafts.spells();
    for (std::size_t i = 0; i < shelf.size(); ++i) {
        if (shelf[i].id == id) {
            intRet(ret, static_cast<std::int64_t>(i));
            return;
        }
    }
    intRet(ret, -1);
}

// craft(index) -> [min_level, cooldown_ticks, shape, range, difficulty, wind,
//                  refusal, parts, then kind, mode, magnitude, duration_ticks,
//                  param for each part]
// One crafting as the sim prices it. shape, kind and mode are spellforge.hpp's
// enums. `param` is the string an ATTRIBUTE part tunes (AttributeId, -1 for
// none named) and how bright a LIGHT part burns (SimLight's 0..31).
void craft(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::Spell* spell = craftAt(s, intArg(args, 0));
    if (spell == nullptr) {
        intsOut(ret, {});
        return;
    }
    std::vector<std::int64_t> out = {
        spell->minLevel,
        spell->cooldownTicks,
        static_cast<std::int64_t>(sim::targetShapeOf(spell->target)),
        spell->range,
        sim::spellDifficulty(*spell),
        sim::spellWindCost(*spell),
        craftRefusal(*spell),
        static_cast<std::int64_t>(spell->components.size()),
    };
    for (const sim::SpellComponent& part : spell->components) {
        const sim::EffectKind kind = sim::effectKindOf(part.effect);
        std::int64_t param = 0;
        if (kind == sim::EffectKind::Attribute) {
            const auto tuned = sim::attributeFromRaw(part.param);
            param = tuned.has_value() ? static_cast<std::int64_t>(*tuned) : -1;
        } else if (kind == sim::EffectKind::Light) {
            param = sim::lightLuminanceOf(part.magnitude);
        }
        out.push_back(static_cast<std::int64_t>(kind));
        out.push_back(static_cast<std::int64_t>(sim::effectModeOf(part.mode)));
        out.push_back(part.magnitude);
        out.push_back(part.durationTicks);
        out.push_back(param);
    }
    intsOut(ret, out);
}

// craft_offer(level) -> the shelf places a student at this LINKCRAFT is taught
// from, in the order the priest hands them over (Spellbook::teachableAt).
void craftOffer(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::vector<sim::Spell>& shelf = s.crafts.spells();
    std::vector<std::int64_t> out;
    for (const sim::Spell* spell : s.crafts.teachableAt(sim::kCraftingSkill, smallArg(args, 0))) {
        out.push_back(static_cast<std::int64_t>(spell - shelf.data()));
    }
    intsOut(ret, out);
}

// cast(index, level, roll) -> [outcome, chance, cooldown_ticks, points, max,
//                              winded, term_q8]
// One try at opening a crafting, at this LINKCRAFT, on one draw(). outcome:
//   0  it opened: the wind is paid and the crafting's own cooldown is owed
//   1  the link slipped: the wind is paid all the same, the short cooldown owed
//   2  no wind to hold it: nothing paid, nothing owed
//   3  it can't be opened at all (craft()'s refusal says why): nothing paid
// The wind is paid before the roll and the roll is weighed by the wind it was
// thrown on, which is the tavern's order. WHO it lands on, and whether
// anybody's in reach, is the script's to settle before it asks.
void cast(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const auto answer = [&](std::int64_t outcome, std::int64_t chance, std::int64_t cooldown) {
        intsRet(ret, {outcome, chance, cooldown, s.wind.currentPoints(), s.wind.maxPoints(),
                      s.wind.winded() ? 1 : 0, s.wind.termQ8()});
    };
    const sim::Spell* spell = craftAt(s, intArg(args, 0));
    if (spell == nullptr || craftRefusal(*spell) != 0) {
        answer(3, 0, 0);
        return;
    }
    const std::int32_t windFine = sim::spellWindCost(*spell) * sim::kFatiguePointFine;
    if (s.wind.winded() || s.wind.currentFine() < windFine) {
        answer(2, 0, 0);
        return;
    }
    const std::int32_t wit = s.attributes.value(sim::AttributeId::Wit);
    const std::int32_t term = s.wind.termQ8();
    s.wind.drain(windFine);
    const std::int32_t raw = sim::kCastBasePercent + sim::kCastPercentPerLevel * smallArg(args, 1) -
                             sim::kCastPercentPerDifficulty * sim::spellDifficulty(*spell) +
                             sim::castWitBonusPercent(wit);
    const std::int32_t chance = std::clamp(
        static_cast<std::int32_t>((static_cast<std::int64_t>(raw) * term) / sim::kFatigueTermFullQ8),
        sim::kCastFloorPercent, sim::kCastCeilPercent);
    const std::uint64_t roll = static_cast<std::uint64_t>(intArg(args, 2));
    const bool opened = static_cast<std::int32_t>(roll % 100U) < chance;
    answer(opened ? 0 : 1, chance,
           sim::witScaledCooldown(opened ? spell->cooldownTicks : sim::kFizzleCooldownTicks, wit));
}

// link_rules(level) -> [most_fine, back_fine_per_second]
// The link meter's top at this LINKCRAFT and the sheet's WIT as it stands (a
// held tuning counts), and what comes back to it a second. See spellforge.hpp.
void linkRules(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t wit = s.attributes.value(sim::AttributeId::Wit);
    intsRet(ret, {static_cast<std::int64_t>(sim::linkMaxPoints(wit, smallArg(args, 0))) *
                      sim::kFatiguePointFine,
                  sim::linkBackFinePerSecond(wit)});
}

// cast_link(index, level, roll, meter_fine) -> [outcome, chance, meter_fine, cost_fine]
// One try at opening a crafting off the link meter. Same outcomes as cast():
//   0  it opened, and it's paid      1  the link slipped, paid all the same
//   2  not enough on the meter       3  it can't be opened at all
// Nothing cools after: the meter is the only thing between one and the next.
// The wind isn't touched and doesn't weigh the roll.
void castLink(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t meter = std::max<std::int64_t>(0, intArg(args, 3));
    const sim::Spell* spell = craftAt(s, intArg(args, 0));
    if (spell == nullptr || craftRefusal(*spell) != 0) {
        intsRet(ret, {3, 0, meter, 0});
        return;
    }
    const std::int64_t cost = static_cast<std::int64_t>(sim::linkCost(*spell)) * sim::kFatiguePointFine;
    if (meter < cost) {
        intsRet(ret, {2, 0, meter, cost});
        return;
    }
    const std::int32_t wit = s.attributes.value(sim::AttributeId::Wit);
    const std::int32_t chance = std::clamp(
        sim::kCastBasePercent + sim::kCastPercentPerLevel * smallArg(args, 1) -
            sim::kCastPercentPerDifficulty * sim::spellDifficulty(*spell) + sim::castWitBonusPercent(wit),
        sim::kCastFloorPercent, sim::kCastCeilPercent);
    const std::uint64_t roll = static_cast<std::uint64_t>(intArg(args, 2));
    const bool opened = static_cast<std::int32_t>(roll % 100U) < chance;
    intsRet(ret, {opened ? 0 : 1, chance, meter - cost, cost});
}

// tune(might, agility, vigor, wit) -> [points, max, winded, term_q8]
// What the held tunings add up to on each string, all of them at once. Clamped
// the way the tavern clamps it, laid over the sheet as rolled, and the pool
// re-cut to fit without a drop of free wind (Tavern::effectiveAttributes and
// applyHeldEffects). All noughts takes everything off again.
void tune(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.attributes = s.rolled;
    for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
        const sim::AttributeId id = static_cast<sim::AttributeId>(i);
        const std::int32_t held = std::clamp(smallArg(args, static_cast<int>(i)),
                                             -sim::kAttributeModifierLimit,
                                             sim::kAttributeModifierLimit);
        if (held != 0) {
            s.attributes.setValue(id, s.rolled.value(id) + held);
        }
    }
    s.wind.resizeFor(s.attributes);
    windRet(s, ret);
}

// cast_rules() -> the clock a crafting runs on, in the order
// godot/game/craft.gd's Rule enum names them. Add at the END.
void castRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::kOverTimePeriodTicks,  // 0, ticks between a trickle's doses
                     sim::kVitalityFloor,        // 1, a dose never takes a body under this
                     sim::kFizzleCooldownTicks,  // 2, what a slipped link costs, before WIT
                     sim::kStepsPerSecond,       // 3, steps to one tick: a tick is a second
                 });
}

[[maybe_unused]] const bool added = addMethods({
    {"craft_load", craftLoad, Type::Int, {Type::Bytes}, {"json"}},
    {"craft_find", craftFind, Type::Int, {Type::Bytes}, {"id"}},
    {"craft", craft, Type::Ints, {Type::Int}, {"index"}},
    {"craft_offer", craftOffer, Type::Ints, {Type::Int}, {"level"}},
    {"cast", cast, Type::Ints, {Type::Int, Type::Int, Type::Int}, {"index", "level", "roll"}},
    {"tune", tune, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"might", "agility", "vigor", "wit"}},
    {"cast_rules", castRules, Type::Ints, {}, {}},
    {"link_rules", linkRules, Type::Ints, {Type::Int}, {"level"}},
    {"cast_link", castLink, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"index", "level", "roll", "meter_fine"}},
});

}  // namespace
}  // namespace granadad::gdext
