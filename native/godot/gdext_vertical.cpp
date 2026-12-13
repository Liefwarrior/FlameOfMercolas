// The roofs (godot/game/climb.gd): the climb, the leap, the drop and what a
// landing costs, the way the old build's PlayerBody and Tavern::settleLanding
// had them. The body itself isn't in here. The cells are hand-built and walked
// by Godot's own physics, so where the ledge is, how far the gap is and how far
// you fell is the script's to measure. What it measured comes here as whole
// millimetres and the sim says what that's worth: how far a leap carries, how
// far you fall before it hurts, what a haul costs your wind, and the hit points
// a landing takes.
//
// Nothing in here keeps anything but the wind. A charge drains the player's
// pool (the same one the fight and the sprint spend); the rest are rules and
// sums, so the twin hashes don't move.

#include "gdext_common.hpp"

#include "granadad/sim/player.hpp"

namespace granadad::gdext {
namespace {

std::int32_t roofLevel(const Sim& s) {
    return s.skills.level(sim::kRoofSkill);
}

// vertical_rules() -> the old build's numbers, in the order godot/game/climb.gd's
// Rule enum names them. Add at the END.
void verticalRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::kMillimetresPerTile,                 // 0, 900
                     sim::kMillimetresPerBand,                 // 1, a storey, 2700
                     sim::kStepsPerSecond,                     // 2
                     sim::kMaxDropBands,                       // 3, deepest a drop finds a floor
                     sim::kSafeDropBands,                      // 4
                     sim::kMaxSafeDropBands,                   // 5
                     sim::kLeapReachTiles,                     // 6, untaught
                     sim::kLeapStepsPerTile,                   // 7, in the air a tile
                     sim::mmFromBandQ8(sim::kLeapArcQ8),       // 8, the arc's top, mm
                     sim::kHaulSteps,                          // 9, legs locked on a haul
                     sim::kStepUpMm,                           // 10, walked over
                     sim::kVaultReachMm,                       // 11
                     sim::kJumpRiseMm,                         // 12
                     sim::kFreeFallMm,                         // 13
                     sim::kTaughtLandingMm,                    // 14
                     sim::kSoftLandingMm,                      // 15
                     sim::kJumpFatiguePoints,                  // 16
                     sim::kMantleFatiguePoints,                // 17
                     sim::kLeapFatiguePoints,                  // 18
                     sim::kJumpBufferSteps,                    // 19
                 });
}

// vertical_reach(taught) -> [leap tiles, safe bands, skyrunning level]
// `taught` is the roofs' own rung (the Skyrunners' "roof" unlock). The two
// numbers player.cpp's leapReachTiles and safeDropBands give for that and
// your SKYRUNNING.
void verticalReach(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const bool taught = intArg(args, 0) != 0;
    const std::int32_t level = roofLevel(s);
    intsRet(ret, {sim::leapReachTiles(level, taught), sim::safeDropBands(level, taught), level});
}

// vertical_charge(kind) -> [went, points, max, winded]
// The wind a roof verb costs, Tavern::chargePlayerJump/Mantle/Leap: 0 a
// standing jump (legs, no skyrunning off it), 1 a haul, 2 a leap (both priced
// down by AGILITY and SKYRUNNING through verticalFatigueCostFine). A haul or a
// leap on an empty pool doesn't go and costs nothing (RoofMove::Winded: the
// room refuses it before the body's asked). A jump always goes.
void verticalCharge(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t kind = intArg(args, 0);
    const std::int32_t agility = s.attributes.value(sim::AttributeId::Agility);
    bool went = true;
    if (kind == 0) {
        s.wind.drain(sim::verticalFatigueCostFine(sim::kJumpFatiguePoints, agility, 0));
    } else if (kind == 1 || kind == 2) {
        if (s.wind.winded()) {
            went = false;
        } else {
            s.wind.drain(sim::verticalFatigueCostFine(
                kind == 1 ? sim::kMantleFatiguePoints : sim::kLeapFatiguePoints, agility,
                roofLevel(s)));
        }
    } else {
        went = false;
    }
    intsRet(ret, {went ? 1 : 0, s.wind.currentPoints(), s.wind.maxPoints(),
                  s.wind.winded() ? 1 : 0});
}

// vertical_land(fell_mm, soft, taught, dial) -> [hurt, cushion_mm, dip_mm, bands]
// What a landing costs, Tavern::settleLanding's sum: the speed you arrive at
// against the speed your legs take (kFreeFallMm, a kTaughtLandingMm for each
// band safeDropBands gives past the first, kSoftLandingMm more if it's water
// under you), squared into hit points by fallInjury, and the dial's share of
// it (scaleDamageTaken, what injurePlayer did). The eye's dip for it, and the
// storeys it was, nearest.
void verticalLand(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t fell = std::max(0, smallArg(args, 0));
    const bool soft = intArg(args, 1) != 0;
    const bool taught = intArg(args, 2) != 0;
    const std::int32_t dial = smallArg(args, 3);
    const std::int32_t safeBands = sim::safeDropBands(roofLevel(s), taught);
    std::int32_t cushion = sim::kFreeFallMm + (safeBands - sim::kSafeDropBands) * sim::kTaughtLandingMm;
    if (soft) {
        cushion += sim::kSoftLandingMm;
    }
    std::int32_t hurt = sim::fallInjury(fell, cushion);
    if (hurt > 0) {
        hurt = sim::scaleDamageTaken(hurt, dial);
    }
    const std::int32_t bands = (fell + sim::kMillimetresPerBand / 2) / sim::kMillimetresPerBand;
    intsRet(ret, {hurt, cushion, sim::landingDipMm(bands), bands});
}

[[maybe_unused]] const bool added = addMethods({
    {"vertical_rules", verticalRules, Type::Ints, {}, {}},
    {"vertical_reach", verticalReach, Type::Ints, {Type::Int}, {"taught"}},
    {"vertical_charge", verticalCharge, Type::Ints, {Type::Int}, {"kind"}},
    {"vertical_land", verticalLand, Type::Ints, {Type::Int, Type::Int, Type::Int, Type::Int},
     {"fell_mm", "soft", "taught", "dial"}},
});

}  // namespace
}  // namespace granadad::gdext
