#pragma once

// PHASE 15 (F3) -- HOW THE OUTFALL LOOKS. The few rules the chunk mesher and
// the static pieces both read so the dungeon stops being the tavern kit nine
// times over. Render only: nothing here touches the sim, and every rule is
// gated on the dungeon's own world, so the Docks draw exactly as they did.
//
// THE FURNITURE CELLS. The generator (tools/scripts/gen_outfall_dungeon.py)
// stands a table, a chair, the barrels of the Cut, the crate-beds, the
// barricade and the bedrolls up as single wall cells in oak, trudgeon or
// cloth -- the collision is right (you can't walk through a table) but drawn
// as a wall they were storey-high timber boxes. Down here those cells keep
// their collision and lose their box: the floor carries on under them and
// the static pieces stand the real thing there instead.
//
// THE GRATES. Steel cells in the dungeon's walls are the outfall grate and
// the barred city drain. They draw as a dark mouth; the bars are pieces.
//
// THE GLOWSTONE. The Old Stone's one cracked glowstone is ashlar with a red
// light in the crack (the novel's red glowstone), not a flat yellow box.

#include <cstdint>
#include <span>
#include <string_view>

#include "granadad/content/lanes.hpp"
#include "granadad/render/atlas.hpp"
#include "granadad/sim/tile_query.hpp"

namespace granadad::render3d {

/// The Outfall's world: 5 x 4 x 3 chunks, 160 x 128 x 24 tiles. The Docks
/// are 256 x 192 x 32 and no other baked world is this size.
[[nodiscard]] inline bool isOutfallDungeonWorld(const sim::TileQuery& tiles) noexcept {
    return tiles.sizeX() == 160 && tiles.sizeY() == 128 && tiles.sizeZ() == 24;
}

/// The two levels' walking bands (sim/dungeon.hpp outfall::kLevel1Band/2Band).
inline constexpr std::int32_t kOutfallLevel1Band = 9;
inline constexpr std::int32_t kOutfallLevel2Band = 8;

/// The material id named `name` in the atlas order, or -1.
[[nodiscard]] inline int outfallMaterialId(std::string_view name) noexcept {
    const std::span<const std::string_view> ids = render::materialIds();
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (ids[i] == name) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

[[nodiscard]] inline bool outfallMaterialIs(std::uint16_t material, std::string_view name) noexcept {
    const std::span<const std::string_view> ids = render::materialIds();
    return material < ids.size() && ids[material] == name;
}

/// A wall cell in the dungeon that is really a piece of furniture.
[[nodiscard]] inline bool outfallFurnitureCell(const sim::TileQuery& tiles, std::int32_t x,
                                               std::int32_t y, std::int32_t z) noexcept {
    if (!tiles.inBounds(x, y, z) || tiles.form(x, y, z) != content::TileForm::Wall) {
        return false;
    }
    const std::uint16_t m = tiles.material(x, y, z);
    return outfallMaterialIs(m, "oak") || outfallMaterialIs(m, "trudgeon_wood") ||
           outfallMaterialIs(m, "cloth");
}

/// A steel wall cell in the dungeon: a grate's mouth.
[[nodiscard]] inline bool outfallGrateCell(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y,
                                           std::int32_t z) noexcept {
    return tiles.inBounds(x, y, z) && tiles.form(x, y, z) == content::TileForm::Wall &&
           outfallMaterialIs(tiles.material(x, y, z), "steel");
}

/// A wall cell the Outfall dresses as pieces with no box of its own: the
/// furniture and the grates' bars (the room's floor runs on under them).
[[nodiscard]] inline bool outfallDressedCell(const sim::TileQuery& tiles, std::int32_t x, std::int32_t y,
                                             std::int32_t z) noexcept {
    return outfallFurnitureCell(tiles, x, y, z) || outfallGrateCell(tiles, x, y, z);
}

/// The glowstone cell.
[[nodiscard]] inline bool outfallGlowstoneCell(const sim::TileQuery& tiles, std::int32_t x,
                                               std::int32_t y, std::int32_t z) noexcept {
    return tiles.inBounds(x, y, z) && tiles.form(x, y, z) == content::TileForm::Wall &&
           outfallMaterialIs(tiles.material(x, y, z), "glowstone");
}

}  // namespace granadad::render3d
