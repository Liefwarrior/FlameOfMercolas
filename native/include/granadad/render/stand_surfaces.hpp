#pragma once

// PHASE 9 ROUND 5 -- THE ARMOURER'S PITCH'S TRESTLES.
//
// The gear stands (content/raws/items/items_gear.json `stands`) are SIM tiles,
// hashed and fixed; what stands on them is the room's ground list. The pitch
// shows them on trestles at a counter's height, and that is a RENDER fact:
// nothing in the sim lifts a thing off the boards. Two readers must agree on
// it, so it is said once, here:
//
//   render3d/ground_items.cpp  builds a trestle over each surface's rows and
//                              draws a thing lying on one of its tiles at its
//                              top instead of on the boards;
//   Session's crosshair        (groundItemUnderReticle) measures a thing's
//                              drawn span (the raws' drawnCm) from the same
//                              top, so the reticle is ON what is drawn.
//
// A surface is a block of whole tiles, one trestle per row of it (y), its top
// `topTiles` over the band's floor. Pure data; floats are legal here
// (render-side), and no rule of the sim reads them.

#include <cstdint>

namespace granadad::render {

struct StandSurface {
    std::int32_t x0 = 0;
    std::int32_t y0 = 0;
    std::int32_t x1 = 0;
    std::int32_t y1 = 0;
    std::int32_t band = 0;
    /// The trestle top's height over the floor, in tiles (metres).
    float topTiles = 0.0F;
};

/// The pitch on the quay apron: the three rows of the gear stands
/// (x 157-161, y 58-60, the Quayside band), each on a trestle of its own at
/// a market counter's height.
inline constexpr StandSurface kStandSurfaces[] = {
    {157, 58, 161, 60, 19, 0.78F},
};

/// The top a thing lying on (x, y, band) is drawn on, in tiles over the
/// floor: a trestle's, or zero on the boards.
[[nodiscard]] constexpr float standSurfaceTop(std::int32_t x, std::int32_t y,
                                              std::int32_t band) noexcept {
    for (const StandSurface& surface : kStandSurfaces) {
        if (band == surface.band && x >= surface.x0 && x <= surface.x1 && y >= surface.y0 &&
            y <= surface.y1) {
            return surface.topTiles;
        }
    }
    return 0.0F;
}

}  // namespace granadad::render
