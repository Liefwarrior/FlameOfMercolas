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

namespace {

/// PHASE 15+ (LANE T): one pixel of blend(), as a pure function of what was
/// under it -- so fillRect can remember the last answer. The arithmetic is
/// blend()'s own, moved and not changed: every pixel-exact test still holds.
[[nodiscard]] std::uint32_t blendedPixel(std::uint32_t under, const Rgb& colour,
                                         float alpha) noexcept {
    if ((under >> 24) == 0xFFU) {
        // THE PATH EVERY SOFTWARE FRAME TAKES, byte for byte as it was
        // before the 3D build: an opaque pixel stays opaque and its colour is
        // the same lerp. Eighteen pixel-exact test files rest on this line
        // not changing.
        return packRgb(lerp(unpackRgb(under), colour, alpha));
    }
    // A transparent or partial pixel: straight-alpha "over" with coverage.
    // Only reachable after clearTransparent(), i.e. on the HUD overlay.
    const float underAlpha = unpackAlpha(under);
    const float outAlpha = alpha + underAlpha * (1.0F - alpha);
    if (outAlpha <= 0.0F) {
        return under;
    }
    const float sourceWeight = alpha / outAlpha;
    const float underWeight = underAlpha * (1.0F - alpha) / outAlpha;
    const Rgb underColour = unpackRgb(under);
    const Rgb out{colour.r * sourceWeight + underColour.r * underWeight,
                  colour.g * sourceWeight + underColour.g * underWeight,
                  colour.b * sourceWeight + underColour.b * underWeight};
    return packRgba(out, outAlpha);
}

}  // namespace

void Framebuffer::blend(int x, int y, const Rgb& colour, float alpha) noexcept {
    if (!contains(x, y) || alpha <= 0.0F) {
        return;
    }
    const std::size_t i = index(x, y);
    if (alpha >= 1.0F) {
        pixels_[i] = packRgb(colour);
        return;
    }
    pixels_[i] = blendedPixel(pixels_[i], colour, alpha);
}

void Framebuffer::fillRect(int x, int y, int w, int h, const Rgb& colour, float alpha) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(width_, x + w);
    const int y1 = std::min(height_, y + h);
    if (x0 >= x1 || y0 >= y1 || alpha <= 0.0F) {
        return;
    }
    // PHASE 15+ (LANE T): THE SAME BYTES, A FRACTION OF THE WORK. A page's
    // ground and its glyphs land mostly on runs of one colour (the cleared
    // overlay is one value end to end), and blendedPixel is a pure function of
    // the pixel under it -- so the last answer is remembered and reused for
    // every pixel that shares it. Nothing about what is written changes.
    const std::size_t stride = static_cast<std::size_t>(width_);
    if (alpha >= 1.0F) {
        const std::uint32_t packed = packRgb(colour);
        for (int py = y0; py < y1; ++py) {
            std::uint32_t* row = pixels_.data() + static_cast<std::size_t>(py) * stride;
            std::fill(row + x0, row + x1, packed);
        }
        return;
    }
    std::uint32_t lastUnder = pixels_[static_cast<std::size_t>(y0) * stride +
                                      static_cast<std::size_t>(x0)];
    std::uint32_t lastOut = blendedPixel(lastUnder, colour, alpha);
    for (int py = y0; py < y1; ++py) {
        std::uint32_t* row = pixels_.data() + static_cast<std::size_t>(py) * stride;
        for (int px = x0; px < x1; ++px) {
            const std::uint32_t under = row[px];
            if (under != lastUnder) {
                lastUnder = under;
                lastOut = blendedPixel(under, colour, alpha);
            }
            row[px] = lastOut;
        }
    }
}

}  // namespace granadad::render
