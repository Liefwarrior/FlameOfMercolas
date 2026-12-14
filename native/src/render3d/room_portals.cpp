#include "granadad/render3d/room_portals.hpp"

// PHASE 15+ (LANE P). The room round the eye and its openings; the rule and
// why it is safe are in room_portals.hpp.

#include <algorithm>
#include <cmath>

#include "granadad/content/lanes.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/sim/tile_query.hpp"

namespace granadad::render3d {

namespace {

using content::TileForm;

constexpr std::int32_t kDx[6] = {1, -1, 0, 0, 0, 0};
constexpr std::int32_t kDy[6] = {0, 0, 1, -1, 0, 0};
constexpr std::int32_t kDz[6] = {0, 0, 0, 0, 1, -1};
/// How far a portal reaches past its cell face, in tiles, every way.
constexpr float kPortalMargin = 0.25F;

/// A piece that can be seen through or over where it stands in a wall cell.
/// NOT a window: a pane is drawn opaque, its own colour, never a hole
/// (pieces.cpp, the glass) -- the street is not seen through it; nor a
/// pillar or a door's post, which fill their cell; nor a floor's lip.
[[nodiscard]] bool seeThroughRole(PieceRole role) noexcept {
    switch (role) {
        case PieceRole::DoorLeaf:

        case PieceRole::GatePost:
        case PieceRole::Post:
        case PieceRole::PostRail:
        case PieceRole::Parapet:
        case PieceRole::Table:
        case PieceRole::Bench:
        case PieceRole::Stool:
        case PieceRole::QuayWall:
        case PieceRole::Gunwale:
        case PieceRole::Hull:
        case PieceRole::Rowboat:
        case PieceRole::Crane:
        case PieceRole::Rope:
        case PieceRole::Item:
        case PieceRole::PropBarrel:
        case PieceRole::PropCrate:
        case PieceRole::PropSack:
        case PieceRole::BarrelRack:
            return true;
        default:
            return false;
    }
}

/// ...and a low one that runs along a wall line, so every wall cell its
/// sphere touches is marked, not only the one its origin stands in.
[[nodiscard]] bool runRole(PieceRole role) noexcept {
    switch (role) {
        case PieceRole::PostRail:
        case PieceRole::Parapet:
        case PieceRole::QuayWall:
        case PieceRole::Gunwale:
        case PieceRole::Hull:
            return true;
        default:
            return false;
    }
}

[[nodiscard]] std::int32_t floorTo(float v) noexcept {
    return static_cast<std::int32_t>(std::floor(v));
}

}  // namespace

void RoomFinder::markSeeThrough(const sim::TileQuery& tiles, const std::vector<StaticPlacement>& placements) {
    seeThrough_.clear();
    const auto mark = [&](std::int32_t x, std::int32_t y, std::int32_t z) {
        if (tiles.inBounds(x, y, z) && tiles.form(x, y, z) == TileForm::Wall) {
            seeThrough_.push_back(tiles.index(x, y, z));
        }
    };
    for (const StaticPlacement& p : placements) {
        if (!seeThroughRole(p.role)) {
            continue;
        }
        const Vec3& at = p.instance.position;  // scene space: x east, y up, z south

        const float reach = runRole(p.role) ? std::min(p.radius, 4.0F) : 0.0F;
        // Along its own band: a parapet on the roof line is the storey above's.
        const std::int32_t z0 = floorTo(at.y / render::kBandHeight);
        for (std::int32_t z = z0; z <= z0; ++z) {

            for (std::int32_t y = floorTo(at.z - reach); y <= floorTo(at.z + reach); ++y) {
                for (std::int32_t x = floorTo(at.x - reach); x <= floorTo(at.x + reach); ++x) {
                    mark(x, y, z);
                }
            }
        }
    }
    std::sort(seeThrough_.begin(), seeThrough_.end());
    seeThrough_.erase(std::unique(seeThrough_.begin(), seeThrough_.end()), seeThrough_.end());
    marked_ = true;
    markedFrom_ = placements.size();
}

const SceneRoom& RoomFinder::around(const sim::TileQuery& tiles, const std::vector<StaticPlacement>& placements,
                                    const render::Camera& camera) {
    if (!marked_ || markedFrom_ != placements.size()) {
        markSeeThrough(tiles, placements);
        cached_ = false;
    }
    const std::int32_t x = floorTo(camera.x);
    const std::int32_t y = floorTo(camera.y);
    const std::int32_t z = floorTo(camera.z / render::kBandHeight);
    if (!cached_ || x != cx_ || y != cy_ || z != cz_) {
        close(tiles, x, y, z);
        cx_ = x;
        cy_ = y;
        cz_ = z;
        cached_ = true;
    }
    return room_;
}

void RoomFinder::close(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y, std::int32_t z) {
    room_.active = false;
    room_.portals.clear();
    for (const std::size_t i : touched_) {
        visited_[i] = 0U;
    }
    touched_.clear();
    queue_.clear();
    const auto cells = static_cast<std::size_t>(tiles.sizeX()) * static_cast<std::size_t>(tiles.sizeY()) *
                       static_cast<std::size_t>(tiles.sizeZ());
    if (visited_.size() != cells) {
        visited_.assign(cells, 0U);
    }
    const auto passable = [&](TileForm f) { return f != TileForm::Wall; };
    if (!tiles.inBounds(x, y, z)) {
        return;
    }
    {
        const TileForm f = tiles.form(x, y, z);
        if (!passable(f) || f == TileForm::Void || !cellRoofed(tiles, x, y, z)) {
            return;  // out of doors, or the eye in a wall
        }
    }
    const auto seeThrough = [&](std::int32_t wx, std::int32_t wy, std::int32_t wz) {
        if (std::binary_search(seeThrough_.begin(), seeThrough_.end(), tiles.index(wx, wy, wz))) {
            return true;
        }
        // A lone wall cell -- a post, a pile, a taproom's table -- is seen round.
        for (int s = 0; s < 4; ++s) {
            const std::int32_t nx = wx + kDx[s];
            const std::int32_t ny = wy + kDy[s];
            if (tiles.inBounds(nx, ny, wz) && tiles.form(nx, ny, wz) == TileForm::Wall) {
                return false;
            }
        }
        return true;
    };
    std::int32_t lox = x, loy = y, loz = z, hix = x, hiy = y, hiz = z;
    const auto sx = static_cast<std::size_t>(tiles.sizeX());
    const auto sxy = sx * static_cast<std::size_t>(tiles.sizeY());
    const auto visit = [&](std::int32_t vx, std::int32_t vy, std::int32_t vz) {
        const std::size_t i = static_cast<std::size_t>(vx) + static_cast<std::size_t>(vy) * sx +
                              static_cast<std::size_t>(vz) * sxy;
        if (visited_[i] != 0U) {
            return;
        }
        visited_[i] = 1U;
        touched_.push_back(i);
        queue_.push_back(i);
        lox = std::min(lox, vx);
        loy = std::min(loy, vy);
        loz = std::min(loz, vz);
        hix = std::max(hix, vx);
        hiy = std::max(hiy, vy);
        hiz = std::max(hiz, vz);
    };
    const auto portal = [&](std::int32_t px, std::int32_t py, std::int32_t pz, int d) {
        const float e = kPortalMargin;
        const float h0 = render::bandSurface(pz);
        const float h1 = render::bandSurface(pz + 1);
        const auto fx = static_cast<float>(px);
        const auto fy = static_cast<float>(py);
        ScenePortal out;
        if (d < 2) {
            const float east = d == 0 ? fx + 1.0F : fx;
            out.corner[0] = toScene(east, fy - e, h0 - e);
            out.corner[1] = toScene(east, fy + 1.0F + e, h0 - e);
            out.corner[2] = toScene(east, fy + 1.0F + e, h1 + e);
            out.corner[3] = toScene(east, fy - e, h1 + e);
        } else if (d < 4) {
            const float south = d == 2 ? fy + 1.0F : fy;
            out.corner[0] = toScene(fx - e, south, h0 - e);
            out.corner[1] = toScene(fx + 1.0F + e, south, h0 - e);
            out.corner[2] = toScene(fx + 1.0F + e, south, h1 + e);
            out.corner[3] = toScene(fx - e, south, h1 + e);
        } else {
            const float up = d == 4 ? h1 : h0;
            out.corner[0] = toScene(fx - e, fy - e, up);
            out.corner[1] = toScene(fx + 1.0F + e, fy - e, up);
            out.corner[2] = toScene(fx + 1.0F + e, fy + 1.0F + e, up);
            out.corner[3] = toScene(fx - e, fy + 1.0F + e, up);
        }
        room_.portals.push_back(out);
    };
    visit(x, y, z);

    for (std::size_t head = 0; head < queue_.size(); ++head) {
        if (queue_.size() > kRoomMaxCells || room_.portals.size() > kRoomMaxPortals) {
            room_.portals.clear();
            return;  // too big to close: draw everything
        }
        const std::size_t i = queue_[head];
        // visited_ is laid out x + y * sizeX + z * sizeX * sizeY.
        const auto cz = static_cast<std::int32_t>(i / sxy);
        const auto cy = static_cast<std::int32_t>((i % sxy) / sx);
        const auto cx = static_cast<std::int32_t>(i % sx);
        const TileForm here = tiles.form(cx, cy, cz);
        const bool hereWall = here == TileForm::Wall;
        for (int d = 0; d < 6; ++d) {
            const std::int32_t nx = cx + kDx[d];
            const std::int32_t ny = cy + kDy[d];
            const std::int32_t nz = cz + kDz[d];
            if (!tiles.inBounds(nx, ny, nz)) {
                portal(cx, cy, cz, d);
                continue;
            }
            const TileForm f = tiles.form(nx, ny, nz);
            if (d == 4 && (f == TileForm::Floor || f == TileForm::Wall)) {
                continue;  // the ceiling: the floor of the storey above, or a wall
            }
            if (d == 5 && (here == TileForm::Floor || hereWall || f == TileForm::Wall)) {
                continue;  // the floor
            }
            if (f == TileForm::Wall && !seeThrough(nx, ny, nz)) {
                continue;  // a wall
            }
            // A wall cell seen through or over (a window, a table) is the
            // room's own while it is roofed: the opening is its far face.
            if (f != TileForm::Void && cellRoofed(tiles, nx, ny, nz)) {
                visit(nx, ny, nz);
            } else {
                portal(cx, cy, cz, d);
            }
        }
    }
    if (room_.portals.size() > kRoomMaxPortals) {
        room_.portals.clear();
        return;
    }
    room_.lo = toScene(static_cast<float>(lox) - 1.0F, static_cast<float>(loy) - 1.0F,
                       render::bandSurface(loz) - 1.5F);
    room_.hi = toScene(static_cast<float>(hix) + 2.0F, static_cast<float>(hiy) + 2.0F,
                       render::bandSurface(hiz + 1) + 1.5F);
    room_.active = true;
}

}  // namespace granadad::render3d
