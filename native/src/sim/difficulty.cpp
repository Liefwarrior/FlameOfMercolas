#include "granadad/sim/difficulty.hpp"

#include <algorithm>

#include "granadad/sim/tavern.hpp"

namespace granadad::sim {

std::int32_t clampDifficulty(std::int32_t dial) noexcept {
    return std::clamp(dial, kDifficultyMin, kDifficultyMax);
}

std::int32_t difficultyQ8(std::int32_t dial, std::int32_t gentleQ8, std::int32_t brutalQ8) noexcept {
    const std::int32_t d = clampDifficulty(dial);
    if (d == 0) {
        return 256;
    }
    const std::int32_t end = d < 0 ? gentleQ8 : brutalQ8;
    const std::int32_t reach = d < 0 ? -d : d;
    // A straight line from 256 at the centre to `end` at the stop, rounded to
    // nearest (the span never exceeds 512 * 100, so int32 holds it).
    const std::int32_t span = (end - 256) * reach;
    const std::int32_t step = span >= 0 ? (span + 50) / 100 : -((-span + 50) / 100);
    return 256 + step;
}

namespace {

/// `amount` times a Q8 factor, rounded to nearest, never under one.
[[nodiscard]] std::int32_t applyQ8(std::int32_t amount, std::int32_t q8) noexcept {
    const std::int64_t scaled = (static_cast<std::int64_t>(amount) * q8 + 128) / 256;
    return std::max<std::int32_t>(1, static_cast<std::int32_t>(scaled));
}

}  // namespace

std::int32_t scaleDamageTaken(std::int32_t amount, std::int32_t dial) noexcept {
    if (dial == 0 || amount <= 0) {
        return amount;
    }
    return applyQ8(amount, difficultyQ8(dial, kTakenAtGentleQ8, kTakenAtBrutalQ8));
}

std::int32_t scaleDamageCaught(std::int32_t amount, std::int32_t dial, bool hardBand) noexcept {
    if (clampDifficulty(dial) <= 0) {
        return scaleDamageTaken(amount, dial);
    }
    if (amount <= 0) {
        return amount;
    }
    const std::int32_t end = hardBand ? kCaughtHardAtBrutalQ8 : kCaughtAtBrutalQ8;
    return applyQ8(amount, difficultyQ8(dial, kTakenAtGentleQ8, end));
}

std::int32_t scaleDamageDealt(std::int32_t amount, std::int32_t dial) noexcept {
    if (dial == 0 || amount <= 0) {
        return amount;
    }
    return applyQ8(amount, difficultyQ8(dial, kDealtAtGentleQ8, kDealtAtBrutalQ8));
}

std::int32_t scaleTellSteps(std::int32_t steps, std::int32_t dial) noexcept {
    if (dial == 0 || steps <= 0) {
        return steps;
    }
    return applyQ8(steps, difficultyQ8(dial, kTellAtGentleQ8, kTellAtBrutalQ8));
}

std::string_view difficultyWord(std::int32_t dial) noexcept {
    const std::int32_t d = clampDifficulty(dial);
    if (d <= -70) {
        return "GENTLE";
    }
    if (d <= -30) {
        return "FORGIVING";
    }
    if (d < 30) {
        return "FAIR";
    }
    if (d < 70) {
        return "HARD";
    }
    return "BRUTAL";
}

std::string difficultyLabel(std::int32_t dial) {
    const std::int32_t d = clampDifficulty(dial);
    std::string out(difficultyWord(d));
    if (d != 0) {
        out += d > 0 ? "  +" : "  -";
        out += std::to_string(d > 0 ? d : -d);
    }
    return out;
}

}  // namespace granadad::sim

namespace granadad::sim {

// The Tavern's own seam, here beside the arithmetic it feeds rather than in
// tavern.cpp's eight thousand lines.
void Tavern::setDifficulty(std::int32_t dial) noexcept { difficulty_ = clampDifficulty(dial); }

}  // namespace granadad::sim
