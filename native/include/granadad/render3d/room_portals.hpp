#pragma once
// PHASE 15+ (LANE P). THE ROOM THE EYE STANDS IN (scene.hpp SceneRoom).
//
// Indoors, the street behind the walls is in reach and in the frustum, so the
// world scene describes all of it and the adapter drew all of it: four
// thousand pieces behind the taproom's plaster. RoomFinder closes the room
// round the eye's cell over the tiles and names its openings, so the adapter
// can leave out what no opening shows.
//
// THE RULE, and why it never hides a thing that could be seen. The room is
// every roofed cell that is not a wall, reached from the eye's cell through
// its four sides and, where the floor or the ceiling is a stair, a ramp or
// open air, up or down. Its boundary faces are either SOLID -- a wall cell
// dressed as wall, a floor under a floor cell, a ceiling under a floor or a
// wall -- or a PORTAL: any other face, which means an unroofed cell (the
// street through a doorway), the void, a stairwell, or a wall cell that can
// be seen through or over (a window, a pane, a door's post, a parapet, a rail,
// a lone post or a table, anything dressed as a prop). Every sight line out
// of the room crosses one of those faces, so a piece outside the room's box
// that no portal's cone from the eye reaches is behind a solid face. The
// portals are the cell faces themselves, a quarter tile bigger all round, so
// a window anywhere in its wall cell is inside its portal.
//
// It gives up -- an inactive room, everything drawn as before -- out of doors,
// with the eye in a wall, when the room runs past kRoomMaxCells (a covered
// market, an arcade down a street) or has more than kRoomMaxPortals openings.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "granadad/render3d/scene.hpp"
#include "granadad/render3d/static_pieces.hpp"

namespace granadad::render {
struct Camera;
}  // namespace granadad::render

namespace granadad::sim {
class TileQuery;
}  // namespace granadad::sim

namespace granadad::render3d {

inline constexpr std::size_t kRoomMaxCells = 1536;
inline constexpr std::size_t kRoomMaxPortals = 48;

class RoomFinder {
public:
    /// The room round the camera's cell, cached until the eye changes cell
    /// or forget() is called (a tile changed).
    [[nodiscard]] const SceneRoom& around(const sim::TileQuery& tiles,
                                          const std::vector<StaticPlacement>& placements,
                                          const render::Camera& camera);
    void forget() noexcept { cached_ = false; }

private:
    void markSeeThrough(const sim::TileQuery& tiles, const std::vector<StaticPlacement>& placements);
    void close(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y, std::int32_t z);

    bool cached_ = false;
    std::int32_t cx_ = 0, cy_ = 0, cz_ = 0;
    SceneRoom room_;
    bool marked_ = false;
    std::size_t markedFrom_ = 0;
    /// Sorted cell indices (TileQuery::index) of wall cells that can be seen
    /// through or over.
    std::vector<std::size_t> seeThrough_;
    std::vector<std::uint8_t> visited_;
    std::vector<std::size_t> touched_;
    std::vector<std::size_t> queue_;
};

}  // namespace granadad::render3d
