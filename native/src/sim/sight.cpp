#include "granadad/sim/sight.hpp"

#include <cstdint>

#include "granadad/content/lanes.hpp"
#include "granadad/sim/human_scale.hpp"

namespace granadad::sim {

namespace {

using content::TileForm;

// Floored division for a positive divisor. The line's height can sit under
// level 0 by a hair on the bottom of a map, and C++ rounds that toward zero.
std::int64_t floorDiv(std::int64_t n, std::int64_t d) noexcept {
    const std::int64_t q = n / d;
    return (n % d != 0 && n < 0) ? q - 1 : q;
}

}  // namespace

bool sightOverSquare(const TileQuery& tiles, std::int32_t x, std::int32_t y,
                     std::int64_t lineQ8) noexcept {
    const std::int64_t level = floorDiv(lineQ8, 256);
    if (level < 0 || level >= tiles.sizeZ()) {
        return false;
    }
    const auto s = static_cast<std::int32_t>(level);
    if (tiles.solid(x, y, s)) {
        return false;   // a wall in the line's own square
    }
    for (std::int32_t k = s; k >= s - kSightGroundReach && k >= 0; --k) {
        const TileForm f = tiles.form(x, y, k);
        if (f == TileForm::Void) {
            return false;   // the world's own edge
        }
        if (f == TileForm::Floor || f == TileForm::Ramp || f == TileForm::Stair ||
            f == TileForm::Wall) {
            return true;    // ground under it, and only air between
        }
    }
    return false;   // nothing to stand on near enough under it: the map can't say it's open
}

bool sightOverGround(const TileQuery& tiles, std::int32_t x0, std::int32_t y0, std::int32_t z0,
                     std::int32_t x1, std::int32_t y1, std::int32_t z1) noexcept {
    if (x0 == x1 && y0 == y1) {
        return true;
    }
    // The height of the line over any square is h0 + (h1 - h0) * t, with t the
    // square's place along the line, projected: t = num / den, num the dot of
    // (square - start) with the line and den the line's length squared. Kept
    // as h0 * den + (h1 - h0) * num over den, never divided till the floor of
    // it is taken -- and that number is the same from either end, which is
    // what makes the rule symmetric to the last bit.
    const std::int64_t sx = x1 - x0;
    const std::int64_t sy = y1 - y0;
    const std::int64_t den = sx * sx + sy * sy;
    const std::int64_t h0 = static_cast<std::int64_t>(z0) * 256 + kSightEyeQ8;
    const std::int64_t h1 = static_cast<std::int64_t>(z1) * 256 + kSightEyeQ8;
    const auto over = [&](std::int32_t x, std::int32_t y) noexcept {
        std::int64_t num = (x - x0) * sx + (y - y0) * sy;
        num = num < 0 ? 0 : (num > den ? den : num);
        const std::int64_t scaled = h0 * den + (h1 - h0) * num;
        return sightOverSquare(tiles, x, y, floorDiv(scaled, den));
    };

    // A supercover walk: every square the segment passes through, middle of
    // one square to the middle of the other. The k-th grid line across is
    // crossed at (k - 1/2) of the way over, so the crossings are compared as
    // (2k - 1) cross-multiplied -- TileQuery::lineOfSight compares k, which
    // is a line from corner to corner and isn't the same from both ends.
    const std::int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1;
    const std::int32_t dy = y1 > y0 ? y1 - y0 : y0 - y1;
    const std::int32_t stepX = x1 > x0 ? 1 : -1;
    const std::int32_t stepY = y1 > y0 ? 1 : -1;
    std::int32_t x = x0;
    std::int32_t y = y0;
    std::int32_t nextX = 1;
    std::int32_t nextY = 1;
    for (std::int32_t guard = dx + dy + 2; guard > 0; --guard) {
        const std::int64_t acrossX = static_cast<std::int64_t>(2 * nextX - 1) * dy;
        const std::int64_t acrossY = static_cast<std::int64_t>(2 * nextY - 1) * dx;
        if (acrossX < acrossY) {
            x += stepX;
            ++nextX;
        } else if (acrossX > acrossY) {
            y += stepY;
            ++nextY;
        } else {
            // Exactly through a corner: shut if both squares it grazes are.
            if (!over(x + stepX, y) && !over(x, y + stepY)) {
                return false;
            }
            x += stepX;
            y += stepY;
            ++nextX;
            ++nextY;
        }
        if (x == x1 && y == y1) {
            return true;
        }
        if (!over(x, y)) {
            return false;
        }
    }
    return true;
}

std::int32_t squaresApartQ8(std::int32_t dx, std::int32_t dy) noexcept {
    const std::int64_t ax = dx;
    const std::int64_t ay = dy;
    return static_cast<std::int32_t>(isqrt64((ax * ax + ay * ay) * 65536));
}

bool withinSquares(std::int32_t dx, std::int32_t dy, std::int32_t squares) noexcept {
    const std::int64_t ax = dx;
    const std::int64_t ay = dy;
    const std::int64_t r = squares < 0 ? 0 : squares;
    return ax * ax + ay * ay <= r * r;
}

}  // namespace granadad::sim
