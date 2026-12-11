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
    if (!depthClear_) {
        std::fill(depth_.begin(), depth_.end(), std::numeric_limits<float>::infinity());
        depthClear_ = true;
    }
}

void Framebuffer::clearTransparent() {
    std::fill(pixels_.begin(), pixels_.end(), 0x00000000U);
    if (!depthClear_) {
        std::fill(depth_.begin(), depth_.end(), std::numeric_limits<float>::infinity());
        depthClear_ = true;
    }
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
    // PHASE 15+ LANE H (60 fps): AN EMPTY PIXEL TAKES THE COLOUR AS IT IS.
    // The general "over" below gives exactly this when the pixel under has no
    // coverage (out alpha = alpha, source weight = alpha / alpha = 1, under
    // weight 0), so the bytes are identical -- minus two divides a pixel on
    // the HUD overlay, where nearly every plate lands on cleared ground.
    if ((under >> 24) == 0U) {
        return packRgba(colour, alpha);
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
    // PHASE 15+ (LANES T, H, C -- one path): THE SAME BYTES, A FRACTION OF
    // THE WORK. Solid paint is a fill. Otherwise a page's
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

namespace {

/// One pixel of compositeOver, the general case: straight-alpha "over".
void compositePixel(std::uint32_t& out, std::uint32_t src) noexcept {
    const std::uint32_t srcA = src >> 24;
    if (srcA == 0U) {
        return;
    }
    const std::uint32_t under = out;
    if (srcA == 0xFFU || (under >> 24) == 0U) {
        out = src;
        return;
    }
    const float a = static_cast<float>(srcA) / 255.0F;
    const float ua = unpackAlpha(under);
    const float oa = a + ua * (1.0F - a);
    const float sw = a / oa;
    const float uw = ua * (1.0F - a) / oa;
    const Rgb s = unpackRgb(src);
    const Rgb u = unpackRgb(under);
    out = packRgba(Rgb{s.r * sw + u.r * uw, s.g * sw + u.g * uw, s.b * sw + u.b * uw}, oa);
}

}  // namespace

void copyLayer(Framebuffer& target, const Framebuffer& layer) noexcept {
    // compositeOver's answer over a clear pixel: the layer's pixel, except an
    // empty one (alpha 0, whatever its colour bytes) leaves the clear zero.
    // A select with no read of the target, so it runs at the speed of a copy.
    std::uint32_t* __restrict out = target.pixels().data();
    const std::uint32_t* __restrict in = layer.pixels().data();
    const std::size_t count = std::min(target.pixels().size(), layer.pixels().size());
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint32_t src = in[i];
        out[i] = (src >> 24) == 0U ? 0U : src;
    }
}

void compositeOver(Framebuffer& target, const Framebuffer& layer) noexcept {
    // THE OPTIONS PAGE'S WHOLE COST, HELD (LAYOUT PASS, P15+). A kept page is
    // laid over a cleared overlay every frame, and nearly every pixel is an
    // easy case: nothing in the layer, or nothing under it, or a solid layer
    // pixel. One branchy loop over two million pixels was 2.3 ms at 1080p.
    // So the pixels go in blocks, and a block is first READ for what it is
    // (two flags, a reduction the compiler vectorises): every pixel of it the
    // layer's own, it is a straight copy; every pixel empty in the layer, it
    // is skipped; anything else takes the per-pixel path. Same bytes.
    std::uint32_t* __restrict out = target.pixels().data();
    const std::uint32_t* __restrict in = layer.pixels().data();
    const std::size_t count = std::min(target.pixels().size(), layer.pixels().size());
    constexpr std::size_t kBlock = 64;
    std::size_t i = 0;
    for (; i + kBlock <= count; i += kBlock) {
        std::uint32_t taken = 1U;  // every pixel: the layer's, as it is
        std::uint32_t empty = 1U;  // every pixel: nothing in the layer
        for (std::size_t k = 0; k < kBlock; ++k) {
            const std::uint32_t srcA = in[i + k] >> 24;
            const std::uint32_t underA = out[i + k] >> 24;
            const std::uint32_t none = static_cast<std::uint32_t>(srcA == 0U);
            empty &= none;
            taken &= (none ^ 1U) & (static_cast<std::uint32_t>(srcA == 0xFFU) |
                                    static_cast<std::uint32_t>(underA == 0U));
        }
        if (empty != 0U) {
            continue;
        }
        if (taken != 0U) {
            std::copy(in + i, in + i + kBlock, out + i);
            continue;
        }
        for (std::size_t k = 0; k < kBlock; ++k) {
            compositePixel(out[i + k], in[i + k]);
        }
    }
    for (; i < count; ++i) {
        compositePixel(out[i], in[i]);
    }
}

}  // namespace granadad::render
