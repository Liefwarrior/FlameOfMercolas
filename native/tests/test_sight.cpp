// Who can see who over a Godot cell's baked map (sight.hpp).
//
// Built the way godot/game/sim_map.gd writes a cell: OPEN everywhere, a FLOOR
// where a body can stand, nothing at all where a wall or a crate is. Every
// case here is one that goes red if its clause in sightOverSquare goes.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <span>

#include "granadad/content/lanes.hpp"
#include "granadad/content/world.hpp"
#include "granadad/sim/sight.hpp"
#include "granadad/sim/tile_query.hpp"

using namespace granadad::sim;
namespace content = granadad::content;

namespace {

// A street on level 4, 24 squares long, x 4..27 at y 10..14, and nothing else.
// One chunk across and two up: 32 x 32 squares, 16 levels.
struct Street {
    content::World world{content::Coords(1, 1, 2), content::LaneLayout::core()};
    TileQuery tiles{world};
    std::span<std::uint8_t> forms = world.byteLane(content::kFormLane);

    Street() {
        std::fill(forms.begin(), forms.end(), static_cast<std::uint8_t>(content::TileForm::Open));
        for (std::int32_t y = 10; y <= 14; ++y) {
            for (std::int32_t x = 4; x <= 27; ++x) {
                put(x, y, 4, content::TileForm::Floor);
            }
        }
    }

    void put(std::int32_t x, std::int32_t y, std::int32_t z, content::TileForm form) {
        forms[tiles.index(x, y, z)] = static_cast<std::uint8_t>(form);
    }
};

}  // namespace

TEST_CASE("sight: down an open street, both ways") {
    Street s;
    CHECK(sightOverGround(s.tiles, 5, 12, 4, 20, 12, 4));
    CHECK(sightOverGround(s.tiles, 20, 12, 4, 5, 12, 4));
    CHECK(sightOverGround(s.tiles, 5, 10, 4, 20, 14, 4));   // slantwise across it
    CHECK(sightOverGround(s.tiles, 9, 12, 4, 9, 12, 4));    // stood on the same square
    CHECK(sightOverGround(s.tiles, 9, 12, 4, 10, 12, 4));   // side by side
}

TEST_CASE("sight: a square nobody can stand in is in the way") {
    // The bake leaves the inside of a wall, a barrel or a cart OPEN with no
    // floor. That's the only wall the map has to give.
    Street s;
    s.put(12, 12, 4, content::TileForm::Open);
    CHECK_FALSE(sightOverGround(s.tiles, 5, 12, 4, 20, 12, 4));
    CHECK_FALSE(sightOverGround(s.tiles, 20, 12, 4, 5, 12, 4));
    // a row over, it's clear again
    CHECK(sightOverGround(s.tiles, 5, 13, 4, 20, 13, 4));
}

TEST_CASE("sight: a WALL square in the line is in the way, one under it isn't") {
    Street s;
    // a lid (sim_map.gd's WALL over a floor nobody drops onto) at eye level
    s.put(12, 12, 5, content::TileForm::Wall);
    CHECK_FALSE(sightOverGround(s.tiles, 5, 12, 4, 20, 12, 4));
    // and the same lid one level down is just something to look over
    Street t;
    t.put(12, 12, 4, content::TileForm::Wall);
    CHECK(sightOverGround(t.tiles, 5, 12, 4, 20, 12, 4));
}

TEST_CASE("sight: the line can't slip between two shut corners") {
    Street s;
    // a body at (10,10) and one at (12,12), the diagonal going exactly through
    // the corners of (11,10)/(10,11) and (12,11)/(11,12)
    CHECK(sightOverGround(s.tiles, 10, 10, 4, 12, 12, 4));
    s.put(11, 10, 4, content::TileForm::Open);
    CHECK(sightOverGround(s.tiles, 10, 10, 4, 12, 12, 4));   // one side shut, still a gap
    s.put(10, 11, 4, content::TileForm::Open);
    CHECK_FALSE(sightOverGround(s.tiles, 10, 10, 4, 12, 12, 4));
    CHECK_FALSE(sightOverGround(s.tiles, 12, 12, 4, 10, 10, 4));
}

TEST_CASE("sight: the ground can drop away under the line, but not too far") {
    Street s;
    // a sunken yard in the middle of the street, two levels down
    for (std::int32_t x = 11; x <= 14; ++x) {
        s.put(x, 12, 4, content::TileForm::Open);
        s.put(x, 12, 2, content::TileForm::Floor);
    }
    CHECK(sightOverGround(s.tiles, 5, 12, 4, 20, 12, 4));
    // down at level 0, five under the line, is past what the map can vouch for
    for (std::int32_t x = 11; x <= 14; ++x) {
        s.put(x, 12, 2, content::TileForm::Open);
    }
    s.put(12, 12, 0, content::TileForm::Floor);
    CHECK_FALSE(sightOverGround(s.tiles, 5, 12, 4, 20, 12, 4));
}

TEST_CASE("sight: a step up is looked over, a house-front isn't") {
    Street s;
    // one level up across the street at x 12: a kerb, eye height clears it
    s.put(12, 12, 4, content::TileForm::Open);
    s.put(12, 12, 5, content::TileForm::Floor);
    CHECK(sightOverGround(s.tiles, 5, 12, 4, 20, 12, 4));
    // two up, floor at 1.8 m, over the eyes
    s.put(12, 12, 5, content::TileForm::Open);
    s.put(12, 12, 6, content::TileForm::Floor);
    CHECK_FALSE(sightOverGround(s.tiles, 5, 12, 4, 20, 12, 4));
}

TEST_CASE("sight: from a quay down into the lane, the line slopes") {
    Street s;
    // a quay three levels up at x 4..8, the lane at level 4 from x 9 on
    for (std::int32_t x = 4; x <= 8; ++x) {
        s.put(x, 12, 4, content::TileForm::Open);
        s.put(x, 12, 7, content::TileForm::Floor);
    }
    CHECK(sightOverGround(s.tiles, 5, 12, 7, 20, 12, 4));
    CHECK(sightOverGround(s.tiles, 20, 12, 4, 5, 12, 7));
    // a man in the lane right under the quay's edge can't see the one stood
    // well back on it: the quay's own lip is over the line
    CHECK_FALSE(sightOverGround(s.tiles, 9, 12, 4, 5, 12, 7));
    CHECK_FALSE(sightOverGround(s.tiles, 5, 12, 7, 9, 12, 4));
}

TEST_CASE("sight: off the edge of the world nothing's seen") {
    Street s;
    CHECK_FALSE(sightOverSquare(s.tiles, 12, 12, -1));
    CHECK_FALSE(sightOverSquare(s.tiles, 12, 12, 256LL * s.tiles.sizeZ()));
    CHECK_FALSE(sightOverSquare(s.tiles, -1, 12, 4 * 256 + kSightEyeQ8));
    CHECK(sightOverSquare(s.tiles, 12, 12, 4 * 256 + kSightEyeQ8));
}

TEST_CASE("sight: either end can look, and gets the same answer") {
    Street s;
    s.put(12, 11, 4, content::TileForm::Open);
    s.put(16, 13, 4, content::TileForm::Open);
    s.put(20, 10, 4, content::TileForm::Open);
    s.put(9, 14, 4, content::TileForm::Open);
    for (std::int32_t z = 6; z <= 8; ++z) {
        s.put(7, 12, z, content::TileForm::Floor);   // a stair of floors stacked over the street
    }
    std::int32_t disagreed = 0;
    std::int32_t seen = 0;
    std::int32_t blocked = 0;
    for (std::int32_t ay = 10; ay <= 14; ++ay) {
        for (std::int32_t ax = 4; ax <= 27; ax += 3) {
            for (std::int32_t by = 10; by <= 14; ++by) {
                for (std::int32_t bx = 4; bx <= 27; bx += 2) {
                    const bool there = sightOverGround(s.tiles, ax, ay, 4, bx, by, 4);
                    const bool back = sightOverGround(s.tiles, bx, by, 4, ax, ay, 4);
                    disagreed += there != back ? 1 : 0;
                    (there ? seen : blocked) += 1;
                }
            }
        }
    }
    CHECK(disagreed == 0);
    // and the street isn't all one or the other, or the count above proves nothing
    CHECK(seen > 0);
    CHECK(blocked > 0);
}

TEST_CASE("sight: how far is in squares, straight across") {
    CHECK(squaresApartQ8(0, 0) == 0);
    CHECK(squaresApartQ8(1, 0) == 256);
    CHECK(squaresApartQ8(0, -8) == 8 * 256);
    CHECK(squaresApartQ8(3, 4) == 5 * 256);
    CHECK(squaresApartQ8(1, 1) == 362);   // the root of two, floored
    CHECK(withinSquares(8, 0, 8));
    CHECK_FALSE(withinSquares(8, 1, 8));
    CHECK(withinSquares(5, 6, 8));        // 61 under 64
    CHECK_FALSE(withinSquares(6, 6, 8));  // 72 over it
    CHECK_FALSE(withinSquares(0, 1, -3));
}
