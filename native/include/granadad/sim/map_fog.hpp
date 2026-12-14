#pragma once

// THE FOG OF WAR on the local map -- the ground you have actually seen.
//
// One bit a tile, per LAYER. A layer is one plan of one world: the ward is a
// single layer (its streets climb three bands but a plan of them is one
// picture), and the outfall dungeon has one layer per level, because level 1
// and level 2 sit over the same columns and seeing one is not seeing the
// other. The caller says which layer it's on (mapFogLayerKey).
//
// HOW GROUND GETS SEEN: every time the body stands on a new tile, everything
// within kMapFogSightTiles that a straight line from the body reaches without
// crossing a WALL is revealed -- the wall that stops the line included, so a
// room you've stood in comes out with its walls drawn. The line is the one
// mapCellAt reads walls by (TileForm::Wall at the plan's band), so the fog and
// the plan can't disagree about where a wall is.
//
// NOT SIMULATION STATE. Nothing reads it but the map, it hashes nothing, and
// it is deterministic all the same (integer, a fixed scan order) so a save
// taken twice is the same bytes twice. It rides the save in its own optional
// section (Session's "FOGM"), because a map that forgets where you've been on
// every load is not a map.
//
// Integers only. No std::unordered_*.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace granadad::sim {

class TileQuery;

/// How far a body sees for the map's purposes, in tiles (a Euclidean disc).
inline constexpr std::int32_t kMapFogSightTiles = 16;

/// The layer key for a plan: 0 for a world with one plan, the band for a
/// world drawn level by level.
[[nodiscard]] constexpr std::int32_t mapFogLayerKey(bool perLevel, std::int32_t band) noexcept {
    return perLevel ? band : 0;
}

/// One plan's seen tiles: a rectangle of world tiles, one bit each, row-major.
struct MapFogLayer {
    std::string world;
    std::int32_t key = 0;
    std::int32_t x0 = 0;
    std::int32_t y0 = 0;
    std::int32_t w = 0;
    std::int32_t h = 0;
    std::vector<std::uint8_t> bits;
    /// How many tiles are set. Kept in step with `bits`, so a percentage
    /// costs nothing.
    std::int32_t seen = 0;

    [[nodiscard]] bool contains(std::int32_t x, std::int32_t y) const noexcept {
        return x >= x0 && y >= y0 && x < x0 + w && y < y0 + h;
    }
    [[nodiscard]] bool revealed(std::int32_t x, std::int32_t y) const noexcept;
    /// Returns true when the tile was dark and is now seen.
    bool reveal(std::int32_t x, std::int32_t y) noexcept;
};

class MapFog {
public:
    /// The layer for (world, key), or nullptr.
    [[nodiscard]] const MapFogLayer* layer(std::string_view world, std::int32_t key) const noexcept;
    /// The layer for (world, key), made over this rectangle when it's new.
    /// An existing layer keeps its own rectangle.
    MapFogLayer& ensure(std::string_view world, std::int32_t key, std::int32_t x0, std::int32_t y0,
                        std::int32_t w, std::int32_t h);

    [[nodiscard]] bool revealed(std::string_view world, std::int32_t key, std::int32_t x,
                                std::int32_t y) const noexcept;

    /// SIGHT FROM ONE TILE: reveals the disc around (cx, cy) on `layer`, every
    /// tile a wall-free line reaches (the wall that stops it included).
    /// Returns how many tiles turned from dark to seen. `band` is the plan's
    /// band, the one walls are read at.
    std::int32_t look(MapFogLayer& layer, const TileQuery& tiles, std::int32_t cx,
                      std::int32_t cy, std::int32_t band, std::int32_t radius = kMapFogSightTiles);

    /// Bumped whenever a tile anywhere is revealed or the store is replaced --
    /// the map's cached layers redraw on a change and only on a change.
    [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }
    [[nodiscard]] bool empty() const noexcept { return layers_.empty(); }
    [[nodiscard]] const std::vector<MapFogLayer>& layers() const noexcept { return layers_; }

    /// 'F','G',1, u32 layer count, then per layer: str world, i32 key, i32 x0,
    /// i32 y0, i32 w, i32 h, blob bits.
    void encodeSave(std::vector<std::uint8_t>& out) const;
    /// Atomic: on any problem nothing changes and false comes back.
    bool decodeSave(std::span<const std::uint8_t> in);

private:
    std::vector<MapFogLayer> layers_;
    std::uint32_t revision_ = 0;
};

}  // namespace granadad::sim
