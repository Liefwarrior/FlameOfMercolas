#include "granadad/render/framebuffer.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace granadad::render {

namespace {

[[nodiscard]] std::uint32_t channel(float value) noexcept {
    const float clamped = value < 0.0F ? 0.0F : (value > 1.0F ? 1.0F : value);
    return static_cast<std::uint32_t>(clamped * 255.0F + 0.5F);
}

}  // namespace

std::uint32_t packRgb(const Rgb& colour) noexcept {
    return channel(colour.r) | (channel(colour.g) << 8) | (channel(colour.b) << 16) |
           0xFF000000U;
}

std::uint32_t packRgba(const Rgb& colour, float alpha) noexcept {
    return channel(colour.r) | (channel(colour.g) << 8) | (channel(colour.b) << 16) |
           (channel(alpha) << 24);
}

Rgb unpackRgb(std::uint32_t pixel) noexcept {
    return Rgb{static_cast<float>(pixel & 0xFFU) / 255.0F,
               static_cast<float>((pixel >> 8) & 0xFFU) / 255.0F,
               static_cast<float>((pixel >> 16) & 0xFFU) / 255.0F};
}

float unpackAlpha(std::uint32_t pixel) noexcept {
    return static_cast<float>((pixel >> 24) & 0xFFU) / 255.0F;
}

Framebuffer::Framebuffer(int width, int height)
    : width_(width < 1 ? 1 : width),
      height_(height < 1 ? 1 : height),
      pixels_(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_), 0xFF000000U),
      depth_(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_),
             std::numeric_limits<float>::infinity()) {}

void Framebuffer::clear(const Rgb& colour) {
    std::fill(pixels_.begin(), pixels_.end(), packRgb(colour));
    std::fill(depth_.begin(), depth_.end(), std::numeric_limits<float>::infinity());
}

void Framebuffer::clearTransparent() {
    std::fill(pixels_.begin(), pixels_.end(), 0x00000000U);
    std::fill(depth_.begin(), depth_.end(), std::numeric_limits<float>::infinity());
}

void Framebuffer::blend(int x, int y, const Rgb& colour, float alpha) noexcept {
    if (!contains(x, y) || alpha <= 0.0F) {
        return;
    }
    const std::size_t i = index(x, y);
    if (alpha >= 1.0F) {
        pixels_[i] = packRgb(colour);
        return;
    }
    const std::uint32_t under = pixels_[i];
    if ((under >> 24) == 0xFFU) {
        // THE PATH EVERY SOFTWARE FRAME TAKES, byte for byte as it was
        // before the 3D build: an opaque pixel stays opaque and its colour is
        // the same lerp. Eighteen pixel-exact test files rest on this line
        // not changing.
        pixels_[i] = packRgb(lerp(unpackRgb(under), colour, alpha));
        return;
    }
    // PHASE 15+ LANE H (60 fps): AN EMPTY PIXEL TAKES THE COLOUR AS IT IS.
    // The general "over" below gives exactly this when the pixel under has no
    // coverage (out alpha = alpha, source weight = alpha / alpha = 1, under
    // weight 0), so the bytes are identical -- minus two divides a pixel on
    // the HUD overlay, where nearly every plate lands on cleared ground.
    if ((under >> 24) == 0U) {
        pixels_[i] = packRgba(colour, alpha);
        return;
    }
    // A transparent or partial pixel: straight-alpha "over" with coverage.
    // Only reachable after clearTransparent(), i.e. on the HUD overlay.
    const float underAlpha = unpackAlpha(under);
    const float outAlpha = alpha + underAlpha * (1.0F - alpha);
    if (outAlpha <= 0.0F) {
        return;
    }
    const float sourceWeight = alpha / outAlpha;
    const float underWeight = underAlpha * (1.0F - alpha) / outAlpha;
    const Rgb underColour = unpackRgb(under);
    const Rgb out{colour.r * sourceWeight + underColour.r * underWeight,
                  colour.g * sourceWeight + underColour.g * underWeight,
                  colour.b * sourceWeight + underColour.b * underWeight};
    pixels_[i] = packRgba(out, outAlpha);
}

void Framebuffer::fillRect(int x, int y, int w, int h, const Rgb& colour, float alpha) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(width_, x + w);
    const int y1 = std::min(height_, y + h);
    if (alpha <= 0.0F || x1 <= x0 || y1 <= y0) {
        return;
    }
    // PHASE 15+ LANE H (60 fps): the two packed values every pixel of the
    // rect can take without arithmetic, worked out once per rect. Each pixel
    // still lands on exactly the bytes blend() would write.
    const std::uint32_t solid = packRgb(colour);
    const std::uint32_t onEmpty = packRgba(colour, alpha);
    for (int py = y0; py < y1; ++py) {
        std::uint32_t* row = pixels_.data() + index(x0, py);
        for (int px = x0; px < x1; ++px, ++row) {
            if (alpha >= 1.0F) {
                *row = solid;
            } else if ((*row >> 24) == 0U) {
                *row = onEmpty;
            } else {
                blend(px, py, colour, alpha);
            }
        }
    }
}

}  // namespace granadad::render
