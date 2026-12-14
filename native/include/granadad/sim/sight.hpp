#pragma once

// Who can see who, over a map that knows where the ground is and nothing else.
//
// TileQuery::lineOfSight is the room's rule: one band, and masonry is a WALL
// square. The Godot cells don't hand the sim masonry. They hand it the map
// godot/game/sim_map.gd bakes off their collision: a FLOOR where a body can
// stand, a RAMP where it can go up a level, a WALL over a floor nobody drops
// onto, and OPEN for everything else -- the inside of a wall, a crate, a cart,
// the harbour, and the air over the street all come out as the same OPEN. So
// "is anything in the way" has to be asked the other way round: is there
// GROUND under the line, near enough below it that the line is going over the
// street and not over something the map couldn't put a body on.
//
// The rule, for one square the line passes over:
//   * the square the line is in is solid (WALL, or off the world): in the way
//   * there's a floor, ramp, stair or wall at most kSightGroundReach levels
//     under the line, with nothing but air between: clear, it's going over that
//   * there isn't: in the way. A square nobody can stand in is a wall as far as
//     the map can say, and it can't tell a wall from a well
//
// What that gets wrong, out loud: anything a body can't stand on blocks sight
// right up to the sky. A barrel, a cart, a low fence, a counter, the rail of a
// quay -- the map has a square nobody stands on and no height for it, so you
// can't be seen over one and can't see over one. Across open water is the
// same: no floor, no sight. And the map holds floors, not roofs or ceilings,
// so a line from a high walk down into a lane goes over a house's ground floor
// as if the house had no upper storeys. Every one of those is the map's
// limit, not a guess this file makes to paper over it.
//
// The line runs from eye to eye, both kSightEyeQ8 over the floor each body
// stands on, so two people on different levels get a sloped line and the
// rule is asked at the line's own height over each square. One height for
// both ends on purpose: swap who's looking and the answer's the same, which a
// test pins, because two people can't disagree about seeing each other.
//
// Integer only, the whole way: the height along the line is never divided
// out, it's carried as a numerator over the line's own length squared.

#include <cstdint>

#include "granadad/sim/tile_query.hpp"

namespace granadad::sim {

/// Where the eyes are over the floor a body stands on, in 256ths of a level.
/// 416 of a 0.9 m level is 1.46 m: the street's own 1.5 m eye and 1.4 m chest,
/// split down the middle so the line is the same both ways.
inline constexpr std::int32_t kSightEyeQ8 = 416;

/// How far under the line, in levels, the ground can be and the line still
/// counts as going over it. Four levels is 3.6 m: a quay over a lane, a stair
/// down into a yard. Further than that and the map doesn't know what's there.
inline constexpr std::int32_t kSightGroundReach = 4;

/// Whether a line at height `lineQ8` (256ths of a level, in the tiles' own z)
/// passes over the column at (x, y). See the header for the rule.
[[nodiscard]] bool sightOverSquare(const TileQuery& tiles, std::int32_t x, std::int32_t y,
                                   std::int64_t lineQ8) noexcept;

/// Whether a body standing at (x0, y0, z0) can see one at (x1, y1, z1), eye to
/// eye, over the ground the tiles hold. Both endpoints are left out (a body's
/// own square never blocks its own eyes, nor the one it's looking at), and the
/// walk is a supercover, middle of a square to middle of a square, so a line
/// can't slip between two shut corners. Symmetric.
[[nodiscard]] bool sightOverGround(const TileQuery& tiles, std::int32_t x0, std::int32_t y0,
                                   std::int32_t z0, std::int32_t x1, std::int32_t y1,
                                   std::int32_t z1) noexcept;

/// How far apart two squares are, straight across the ground, in 256ths of a
/// square. Levels don't count: a man on the quay above you is as near as the
/// ground between you says.
[[nodiscard]] std::int32_t squaresApartQ8(std::int32_t dx, std::int32_t dy) noexcept;

/// Whether (dx, dy) squares is within `squares` of somebody, straight across.
[[nodiscard]] bool withinSquares(std::int32_t dx, std::int32_t dy, std::int32_t squares) noexcept;

}  // namespace granadad::sim
