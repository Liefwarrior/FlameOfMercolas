#include "internal.hpp"

// THE ONE PLACE A FRAME IS READ BACK, AND THE PRESENT.

namespace granadad::render3d {

using namespace rl;

void Backend::endFrame(render::Framebuffer* capture) {
    // A frame with no overlay still has its scene to put on the window.
    impl_->resolveScene();
    // Everything queued in rlgl's batch is rasterized here, which is what
    // makes the readback below a picture of THIS frame.
    rlDrawRenderBatchActive();
    if (capture != nullptr) {
        const int width = GetRenderWidth();
        const int height = GetRenderHeight();
        if (width > 0 && height > 0) {
            *capture = render::Framebuffer(width, height);
            // glReadPixels off the back buffer, flipped to top row first by
            // raylib, BEFORE the swap below -- the only moment a
            // double-buffered frame is defined. The same call on a window
            // and on the headless llvmpipe context.
            Image image = LoadImageFromScreen();
            if (image.data != nullptr && image.width == width && image.height == height) {
                std::memcpy(capture->pixels().data(), image.data,
                            static_cast<std::size_t>(width) * static_cast<std::size_t>(height) *
                                4U);
            }
            UnloadImage(image);
            // A frame is opaque by definition: the back buffer keeps the
            // blended alpha of every pixel a translucent overlay touched, and
            // a PNG of that would be see-through wherever a HUD wash was.
            for (std::uint32_t& pixel : capture->pixels()) {
                pixel |= 0xFF000000U;
            }
        }
    }
    EndDrawing();
}

// PHASE 15+ (Lane F). THE SAVE'S PICTURE. The scene is put on the window
// (resolveScene -- drawOverlay's own first step, so calling it here first
// changes nothing about the frame), flushed, and read back BEFORE the HUD
// goes over it: a picture of the street, not of the pause menu. Then shrunk
// on the CPU by a plain box average into `width` x `height`. Called on the
// frames a page opens and nowhere near every frame -- one readback is a
// stall, and the client only asks for one when the game is standing still.
bool Backend::captureSceneThumbnail(int width, int height, std::vector<std::uint8_t>& rgb) {
    if (width <= 0 || height <= 0) {
        return false;
    }
    impl_->resolveScene();
    rlDrawRenderBatchActive();
    const int srcW = GetRenderWidth();
    const int srcH = GetRenderHeight();
    if (srcW < width || srcH < height) {
        return false;
    }
    Image image = LoadImageFromScreen();
    const bool ok = image.data != nullptr && image.width == srcW && image.height == srcH &&
                    image.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    if (ok) {
        const auto* src = static_cast<const std::uint8_t*>(image.data);
        rgb.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3U, 0);
        for (int y = 0; y < height; ++y) {
            const int y0 = y * srcH / height;
            const int y1 = std::max(y0 + 1, (y + 1) * srcH / height);
            for (int x = 0; x < width; ++x) {
                const int x0 = x * srcW / width;
                const int x1 = std::max(x0 + 1, (x + 1) * srcW / width);
                std::uint32_t sum[3] = {0, 0, 0};
                for (int sy = y0; sy < y1; ++sy) {
                    const std::size_t row = static_cast<std::size_t>(sy) * static_cast<std::size_t>(srcW);
                    for (int sx = x0; sx < x1; ++sx) {
                        const std::size_t at = (row + static_cast<std::size_t>(sx)) * 4U;
                        sum[0] += src[at];
                        sum[1] += src[at + 1U];
                        sum[2] += src[at + 2U];
                    }
                }
                const auto area = static_cast<std::uint32_t>((y1 - y0) * (x1 - x0));
                const std::size_t out =
                    (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                     static_cast<std::size_t>(x)) * 3U;
                for (std::size_t c = 0; c < 3U; ++c) {
                    rgb[out + c] = static_cast<std::uint8_t>(sum[c] / area);
                }
            }
        }
    }
    UnloadImage(image);
    return ok;
}

}  // namespace granadad::render3d
