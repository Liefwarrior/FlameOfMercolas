// The fight's rules (godot/game/steel.gd): what a blow does, what a guard
// keeps of it, what an NPC's swing roll says about that swing, the wind pool,
// the step counts the rhythm runs on, and the difficulty dial. Same strike(),
// blockedDamage() and PlayerFatigue the tavern fights on -- nothing in here
// has an opinion about a fight either. WHEN things happen is the script's (it
// has the bodies and the clock); WHAT happens is asked here.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

// strike(weapon, hp, hp_max, roll, bonus, term_q8, charge_q8, guard)
//   -> [landed, damage, hp, bloodied, downed, crowned, blocked]
// One blow on a body with `hp` of `hp_max`. `weapon` is brawl.hpp's Weapon,
// `roll` one draw(), `bonus` melee_bonus(), `term_q8` what wind_spend() gave
// back (rule 5 for somebody with no pool), `charge_q8` rule 3 or 4.
// `guard`: -1 nothing in the way; 0 and up, a guard caught it and that's its
// SHIELDWALL level -- the guard argues what a landed blow is worth, never
// whether it landed (Tavern::landPlayerBlow's own clause, to the line).
void strike(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t weaponArg = std::clamp<std::int64_t>(
        intArg(args, 0), 0, static_cast<std::int64_t>(sim::Weapon::Edged));
    const sim::Weapon weapon = static_cast<sim::Weapon>(weaponArg);
    sim::Fighter target;
    target.hpMax = std::max(1, smallArg(args, 2));
    target.hp = std::clamp(smallArg(args, 1), 0, target.hpMax);
    const sim::Fighter before = target;
    const std::uint64_t roll = static_cast<std::uint64_t>(intArg(args, 3));
    const std::int32_t guard = smallArg(args, 7);
    sim::Blow blow = sim::strike(weapon, target, roll, smallArg(args, 4), smallArg(args, 5),
                                 smallArg(args, 6));
    if (blow.landed && guard >= 0) {
        const std::int32_t kept = sim::blockedDamage(blow.damage, guard);
        target.hp = blow.crowned ? 0 : std::max(0, before.hp - kept);
        blow.damage = kept;
        blow.blocked = true;
        blow.bloodied = !sim::isBloodied(before) && sim::isBloodied(target);
        blow.downed = sim::isDowned(target.hp);
    }
    intsRet(ret, {blow.landed ? 1 : 0, blow.damage, target.hp, blow.bloodied ? 1 : 0,
                  blow.downed ? 1 : 0, blow.crowned ? 1 : 0, blow.blocked ? 1 : 0});
}

// draw(seed, tick, key, index) -> one draw off the sim's counter RNG, under
// this file's own salt. Same four numbers, same draw, every time.
void draw(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    constexpr std::uint64_t salt = sim::system_salt("godot.steel");
    intRet(ret, static_cast<std::int64_t>(sim::derive_draw(
                    static_cast<std::uint64_t>(intArg(args, 0)),
                    static_cast<std::uint64_t>(intArg(args, 1)), salt,
                    static_cast<std::uint64_t>(intArg(args, 2)), smallArg(args, 3))));
}

// npc_swing(roll, professional) -> [hard, guard, windup_steps]
// What an NPC's own swing roll says about the swing it was drawn for: thrown
// hard, hands left up till his next one, and how long the tell runs. The bands
// the tavern roster reads, off the same bits.
void npcSwing(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::uint64_t roll = static_cast<std::uint64_t>(intArg(args, 0));
    const bool hard = ((roll >> sim::kNpcHardRollShift) & 0xFFU) < sim::kNpcHardBand256;
    const std::uint64_t band = intArg(args, 1) != 0 ? sim::kNpcProfessionalGuardBand256
                                                    : sim::kNpcGuardBand256;
    const bool guard = ((roll >> sim::kNpcGuardRollShift) & 0xFFU) < band;
    intsRet(ret, {hard ? 1 : 0, guard ? 1 : 0,
                  hard ? sim::kNpcHardWindupSteps : sim::kNpcWindupSteps});
}

// wind_reset(might, agility, vigor) -> [points, max, winded, term_q8]
// The player's sheet, and a full pool for it.
void windReset(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.rolled.setValue(sim::AttributeId::Might, smallArg(args, 0));
    s.rolled.setValue(sim::AttributeId::Agility, smallArg(args, 1));
    s.rolled.setValue(sim::AttributeId::Vigor, smallArg(args, 2));
    s.attributes = s.rolled;
    s.wind.resetFor(s.attributes);
    windRet(s, ret);
}

// wind_step(moving, sprinting) -> [points, max, winded, term_q8]
// One step of the pool, the tavern's own: a sprinting step pays its drain and
// earns nothing back, any other step earns (half as much on the move).
void windStep(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const bool moving = intArg(args, 0) != 0;
    if (moving && intArg(args, 1) != 0) {
        s.wind.drain(sim::kSprintDrainFinePerStep);
    } else {
        s.wind.regen(sim::fatigueRegenFinePerStep(
            s.attributes.value(sim::AttributeId::Vigor), 0, moving));
    }
    windRet(s, ret);
}

// wind_spend(points) -> the term the act was powered by: read BEFORE the cost
// is paid, which is strike()'s contract.
void windSpend(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t term = s.wind.termQ8();
    s.wind.drain(std::max(0, smallArg(args, 0)) * sim::kFatiguePointFine);
    intRet(ret, term);
}

// melee_bonus() -> what MIGHT adds to a blow that connected
void meleeBonus(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, sim::meleeDamageBonus(s.attributes.value(sim::AttributeId::Might)));
}

// rules() -> the step counts and sizes the fight runs on, in the order
// godot/game/steel.gd's Rule enum names them. Add at the END.
void rules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::kStepsPerSecond,           // 0
                     sim::kHardSwingHoldSteps,       // 1
                     sim::kSwingRecoverySteps,       // 2
                     sim::kSwingChargeQ8,            // 3
                     sim::kHardSwingChargeQ8,        // 4
                     sim::kFatigueTermFullQ8,        // 5
                     sim::kHardSwingRecoverySteps,   // 6
                     sim::kPunchFatiguePoints,       // 7
                     sim::kHardSwingFatiguePoints,   // 8
                     sim::kBlockCatchFatiguePoints,  // 9
                     sim::kMeleeReach,               // 10, Q8 of a tile
                     sim::kBodyHalfWidth,            // 11, Q8 of a tile
                     sim::kNpcSwingIntervalSteps,    // 12
                     sim::kNpcSwingStaggerSteps,     // 13
                     sim::kNpcSwingRetrySteps,       // 14
                     sim::kStaggerSteps,             // 15
                     sim::kRecoilSteps,              // 16
                     sim::kBlockStaggerSteps,        // 17
                     sim::kDeathHoldSteps,           // 18
                     sim::kActorHealth,              // 19
                     sim::kBouncerHealth,            // 20
                     sim::kBloodiedNumerator,        // 21
                     sim::kBloodiedDenominator,      // 22
                     sim::kMillimetresPerTile,       // 23
                 });
}

// under_rules() -> the clock the Outfall's people fight on (dungeon.hpp), in
// the order godot/game/steel.gd's Under enum names them. Add at the END.
// Tiles are the sim's; steps are steps.
void underRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::outfall::kWakeTiles,                          // 0, sees you, in front of him
                     sim::outfall::kHearTiles,                          // 1, hears you, any side
                     sim::outfall::kRallyTiles,                         // 2, a fight this near brings him
                     sim::outfall::kRallyDelaySteps,                    // 3, this much later
                     sim::outfall::kLeashTiles,                         // 4, from his post
                     sim::outfall::kFoeStepEvery,                       // 5, steps a tile, closing
                     sim::outfall::kFoeNoticeSteps,                     // 6, to turn and draw
                     sim::outfall::kFoeWindUpSteps,                     // 7, in reach to first swing
                     sim::outfall::kFoeTellSteps,                       // 8, drawn back, before it
                     sim::outfall::kStaggerSteps,                       // 9, off a hard blow
                     sim::foeSwingEvery(sim::DungeonFoeKind::SleeveKnife),  // 10
                     sim::foeSwingEvery(sim::DungeonFoeKind::Rat),          // 11
                     sim::foeSwingEvery(sim::DungeonFoeKind::Merle),        // 12
                     sim::foeSwingEvery(sim::DungeonFoeKind::ThinFellow),   // 13
                     sim::outfall::kGuardBrokenSteps,                   // 14, his guard broken
                     sim::outfall::kWornNumerator,                      // 15, worn at this
                     sim::outfall::kWornDenominator,                    // 16, over this, of his blood
                     sim::outfall::kGuardBreaksNumerator,               // 17, a guard breaks at this
                     sim::outfall::kGuardBreaksDenominator,             // 18, over this
                     sim::outfall::kThinFellowMaxHp,                    // 19
                     sim::outfall::kMerleMaxHp,                         // 20
                     sim::outfall::kAnswerOpenSteps,                    // 21, open, off your guard
                     sim::outfall::kAnswerReelSteps,                    // 22, rocked by the answer
                     sim::outfall::kAnswerDamageQ8,                     // 23, how many times over, Q8
                     sim::outfall::kReachTiles,                         // 24, near enough to be spoken to
                 });
}

// dial_rules() -> [lowest, highest, step]
// The difficulty dial's reach and the step a setting moves it by (difficulty.hpp).
void dialRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {sim::kDifficultyMin, sim::kDifficultyMax, sim::kDifficultyStep});
}

// dial_label(dial) -> the sim's own word for where it sits, a letter a number
// ("FAIR", "HARD +40"). There's no string out of here, so it comes as codes.
void dialLabel(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string label = sim::difficultyLabel(smallArg(args, 0));
    std::vector<std::int64_t> codes;
    codes.reserve(label.size());
    for (const char c : label) {
        codes.push_back(static_cast<unsigned char>(c));
    }
    intsRet(ret, codes);
}

// dial_scale(kind, amount, dial, hard) -> what the dial makes of it. The
// identity at 0, every kind. kind:
//   0  a blow that landed on you            1  one your guard caught (hard: a hard swing)
//   2  a blow you landed                    3  a tavern fighter's wind-up, in steps
//   4  the Outfall's tell (amount unread)   5  the Outfall's wind-up (amount unread)
void dialScale(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t amount = smallArg(args, 1);
    const std::int32_t dial = sim::clampDifficulty(smallArg(args, 2));
    const bool hard = intArg(args, 3) != 0;
    std::int64_t out = amount;
    switch (intArg(args, 0)) {
        case 0: out = sim::scaleDamageTaken(amount, dial); break;
        case 1: out = sim::scaleDamageCaught(amount, dial, hard); break;
        case 2: out = sim::scaleDamageDealt(amount, dial); break;
        case 3: out = sim::scaleTellSteps(amount, dial); break;
        case 4: out = sim::foeTellSteps(dial); break;
        case 5: out = sim::foeWindUpSteps(dial); break;
        default: break;
    }
    intRet(ret, out);
}

[[maybe_unused]] const bool added = addMethods({
    {"strike", strike, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"weapon", "hp", "hp_max", "roll", "bonus", "term_q8", "charge_q8", "guard"}},
    {"draw", draw, Type::Int,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"seed", "tick", "key", "index"}},
    {"npc_swing", npcSwing, Type::Ints, {Type::Int, Type::Int}, {"roll", "professional"}},
    {"wind_reset", windReset, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"might", "agility", "vigor"}},
    {"wind_step", windStep, Type::Ints, {Type::Int, Type::Int}, {"moving", "sprinting"}},
    {"wind_spend", windSpend, Type::Int, {Type::Int}, {"points"}},
    {"melee_bonus", meleeBonus, Type::Int, {}, {}},
    {"rules", rules, Type::Ints, {}, {}},
    {"under_rules", underRules, Type::Ints, {}, {}},
    {"dial_rules", dialRules, Type::Ints, {}, {}},
    {"dial_label", dialLabel, Type::Ints, {Type::Int}, {"dial"}},
    {"dial_scale", dialScale, Type::Int,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"kind", "amount", "dial", "hard"}},
});

}  // namespace
}  // namespace granadad::gdext
