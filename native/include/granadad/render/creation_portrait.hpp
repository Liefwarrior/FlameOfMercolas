#pragma once

// CLIMAX (V11/P12): YOUR FACE AT CREATION. The doll in the detail pane's
// tail was the crowd's 16-texel sprite, the same for every homeland, omen
// and calling, and near enough the same for every LOOK. This is a head and
// shoulders, big: the LOOK picks the face and the hair, the homeland what
// you wear over it, the calling the working clothes and the tool on your
// shoulder, the omen the mark you were born with and the token on its cord.
// Every choice shows the moment you hover it. Pure, no allocation: the
// pixels are built into a fixed array at draw time.

#include <array>
#include <cstdint>
#include <string_view>

#include "granadad/render/framebuffer.hpp"

namespace granadad::render {

struct CreationPortrait {
    /// sim::WardType as a byte (the LOOK); the eleven appearanceOptions().
    std::uint8_t look = 0;
    /// Which of the four homelands (0 none yet, 1 Trojian, 2 Mercian,
    /// 3 Reman, 4 Frandian).
    std::uint8_t homeland = 0;
    /// Which calling (0 none yet, 1.. the order of callings.json).
    std::uint8_t calling = 0;
    /// sim::Omen as a byte (0 none yet).
    std::uint8_t omen = 0;
};

inline constexpr int kPortraitW = 40;
inline constexpr int kPortraitH = 48;
using PortraitPixels = std::array<std::uint32_t, kPortraitW * kPortraitH>;

/// The homeland's and the calling's byte from their raws ids; 0 for an
/// empty or unknown id.
[[nodiscard]] std::uint8_t portraitHomelandOf(std::string_view homelandId) noexcept;
[[nodiscard]] std::uint8_t portraitCallingOf(std::string_view callingId) noexcept;

/// The bust, 0xAARRGGBB, alpha 0 the pane behind it.
void buildCreationPortrait(const CreationPortrait& who, PortraitPixels& out) noexcept;

/// Drawn nearest-neighbour as big as whole pixels allow inside (x, y, w, h),
/// centred, standing on the box's floor, a run of a row one rect.
void drawCreationPortrait(Framebuffer& target, int x, int y, int w, int h, const CreationPortrait& who,
                          float alpha);

}  // namespace granadad::render
