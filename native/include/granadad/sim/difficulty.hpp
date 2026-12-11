#pragma once

// THE DIFFICULTY DIAL -- PHASE 15+ (owner ruling 5, 2026-12-10).
//
// One integer from -100 to +100, and it is a REAL sim dial: it argues what a
// landed blow is worth, both ways, and how long a fighter in the Gull winds up
// before he swings. It never decides WHETHER a blow lands -- the whiff bands,
// the variance and the crown are the same bits of the same roll they always
// were -- so the dice a fight throws are untouched and only the arithmetic on
// what came up moves.
//
//   -100  GENTLE   you take half, you deal half again, the tell is longer
//      0  FAIR     the game as tuned, to the bit
//   +100  BRUTAL   you take double, you deal three quarters, the tell is short
//
// AT ZERO IT IS THE IDENTITY, NOT AN APPROXIMATION OF ONE. Every function
// below returns its argument unchanged at 0 before it does any arithmetic, so
// the default game's hash, every save and both twin baselines are untouched;
// the Tavern folds the dial into its hash only when it is non-zero (behind its
// own marker, the dungeon's OD15 shape).
//
// INTEGER Q8 ONLY. A scale is a Q8 factor (256 = 1x) found by a straight-line
// walk from the centre to the end the dial points at, and a scaled amount is
// rounded to nearest and floored at one: a blow that landed always costs at
// least a point, whatever the dial says, the same floor strike() keeps.

#include <cstdint>
#include <string>
#include <string_view>

namespace granadad::sim {

inline constexpr std::int32_t kDifficultyMin = -100;
inline constexpr std::int32_t kDifficultyMax = 100;
/// The step the sliders move it by: twenty-one stops from end to end.
inline constexpr std::int32_t kDifficultyStep = 10;

/// Q8 factors at the two ends of the dial (the centre is always 256).
inline constexpr std::int32_t kTakenAtGentleQ8 = 128;   // half
inline constexpr std::int32_t kTakenAtBrutalQ8 = 512;   // double
inline constexpr std::int32_t kDealtAtGentleQ8 = 384;   // half again
inline constexpr std::int32_t kDealtAtBrutalQ8 = 192;   // three quarters
inline constexpr std::int32_t kTellAtGentleQ8 = 384;    // the wind-up half again as long
inline constexpr std::int32_t kTellAtBrutalQ8 = 192;    // three quarters as long

/// PLAY2: THE HARD GUARD TABLE -- provisional, the owner may re-tune it.
/// What a blow CAUGHT on the guard costs on the hard side of the dial. A
/// clean blow still walks to kTakenAtBrutalQ8 (1.5x at +50), but a caught one
/// did too, so on Hard the guard bought next to nothing: a 250 ms hand in the
/// real window caught EVERY blow the Thin Fellow threw and still bled out from
/// half blood on chip alone. A caught blow walks to its own, smaller
/// end instead. Both stay over 256 -- a catch on Hard still costs more than
/// the same catch on Fair -- and a caught hard-band swing still breaks the
/// guard for kBlockStaggerSteps, as on Fair.
///
///                         Fair (0)   Hard (+50)   Brutal (+100)
///   clean blow             1x         1.5x         2x      (kTakenAtBrutalQ8)
///   caught blow            1x         1.125x       1.25x   (kCaughtAtBrutalQ8)
///   caught hard-band       1x         1.0625x      1.125x  (kCaughtHardAtBrutalQ8)
///
/// The gentle side and 0 don't read it (scaleDamageCaught).
inline constexpr std::int32_t kCaughtAtBrutalQ8 = 320;       // a caught blow: 1.25x at +100
inline constexpr std::int32_t kCaughtHardAtBrutalQ8 = 288;   // a caught hard-band swing: 1.125x

/// Into [-100, +100].
[[nodiscard]] std::int32_t clampDifficulty(std::int32_t dial) noexcept;

/// The Q8 factor between `gentleQ8` (at -100), 256 (at 0) and `brutalQ8` (at
/// +100), on a straight line either side. Exactly 256 at 0.
[[nodiscard]] std::int32_t difficultyQ8(std::int32_t dial, std::int32_t gentleQ8,
                                        std::int32_t brutalQ8) noexcept;

/// Damage the PLAYER takes from a landed blow (after the guard and the kit have
/// argued), scaled. `amount` unchanged at 0 or when it is not positive.
[[nodiscard]] std::int32_t scaleDamageTaken(std::int32_t amount, std::int32_t dial) noexcept;
/// PLAY2: damage from a blow the PLAYER'S GUARD CAUGHT, scaled. The gentle
/// side and 0 are scaleDamageTaken's to the bit; the hard side walks to the
/// Hard Guard table's ends (kCaughtAtBrutalQ8, kCaughtHardAtBrutalQ8 for a
/// hard-band swing) instead of kTakenAtBrutalQ8.
[[nodiscard]] std::int32_t scaleDamageCaught(std::int32_t amount, std::int32_t dial,
                                             bool hardBand) noexcept;
/// Damage the PLAYER deals with a landed blow, scaled. Same rules.
[[nodiscard]] std::int32_t scaleDamageDealt(std::int32_t amount, std::int32_t dial) noexcept;
/// An NPC's wind-up before a swing, in steps: the window the player has to
/// read it and get a guard up. Never under one step.
[[nodiscard]] std::int32_t scaleTellSteps(std::int32_t steps, std::int32_t dial) noexcept;

/// The plain word for where the dial sits: "GENTLE", "FORGIVING", "FAIR",
/// "HARD", "BRUTAL". FAIR is the whole band around zero, not just zero.
[[nodiscard]] std::string_view difficultyWord(std::int32_t dial) noexcept;
/// "FAIR", "HARD +40", "GENTLE -100" -- the word, and the number when there
/// is one.
[[nodiscard]] std::string difficultyLabel(std::int32_t dial);

/// The marker the Tavern folds ahead of a non-zero dial ("DF15").
inline constexpr std::uint32_t kDifficultyHashMarker = 0x44463135U;

}  // namespace granadad::sim
