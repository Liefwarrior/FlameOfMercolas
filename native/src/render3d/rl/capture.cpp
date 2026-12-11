#include "internal.hpp"

#include "granadad/render/perf_log.hpp"

// THE ONE PLACE A FRAME IS READ BACK, AND THE PRESENT.
//
// PHASE 15+ (LANE P): and the one place the perf log's GPU timestamps come
// back. A timestamp is a number the card writes when it gets to that point in
// the command stream; it's read here a ring's length later, and only once the
// card says it's there, so the CPU never waits on it. Only with --perf-log:
// no other run makes a query. Nothing here feeds anything but the log.

namespace granadad::render3d {

using namespace rl;

namespace {

#if defined(_WIN32)
#define GRANADAD_GLAPI __stdcall
#else
#define GRANADAD_GLAPI
#endif

constexpr unsigned int kGlTimestamp = 0x8E28U;
constexpr unsigned int kGlQueryResult = 0x8866U;
constexpr unsigned int kGlQueryResultAvailable = 0x8867U;

using GenQueriesFn = void(GRANADAD_GLAPI*)(int, unsigned int*);
using QueryCounterFn = void(GRANADAD_GLAPI*)(unsigned int, unsigned int);
using GetQueryObjectivFn = void(GRANADAD_GLAPI*)(unsigned int, unsigned int, int*);
using GetQueryObjectui64vFn = void(GRANADAD_GLAPI*)(unsigned int, unsigned int, std::uint64_t*);

struct GpuTimerFns {
    GenQueriesFn gen = nullptr;
    QueryCounterFn counter = nullptr;
    GetQueryObjectivFn available = nullptr;
    GetQueryObjectui64vFn value = nullptr;
};

GpuTimerFns g_timer;

template <typename Fn>
Fn procOf(const char* name) {
    return reinterpret_cast<Fn>(rlGetProcAddress(name));
}

}  // namespace

void Backend::Impl::gpuMark(int mark) {
    render::perf::FrameLog* log = render::perf::active();
    if (log == nullptr || mark < 0 || mark >= kGpuMarks) {
        return;
    }
    if (!gpuTimersReady) {
        gpuTimersReady = true;
        g_timer.gen = procOf<GenQueriesFn>("glGenQueries");
        g_timer.counter = procOf<QueryCounterFn>("glQueryCounter");
        g_timer.available = procOf<GetQueryObjectivFn>("glGetQueryObjectiv");
        g_timer.value = procOf<GetQueryObjectui64vFn>("glGetQueryObjectui64v");
        gpuTimersOk = g_timer.gen != nullptr && g_timer.counter != nullptr && g_timer.available != nullptr &&
                      g_timer.value != nullptr;
        if (gpuTimersOk) {
            for (auto& slot : gpuQueries) {
                g_timer.gen(kGpuMarks, slot.data());
            }
        }
    }
    if (!gpuTimersOk) {
        return;
    }
    if (mark == kGpuFrameStart) {
        // The slot this frame takes: whatever it held is a ring old -- in
        // the log if the card's done, dropped if not (never waited for).
        gpuSlot = (gpuSlot + 1) % kGpuRing;
        const auto slot = static_cast<std::size_t>(gpuSlot);
        if (gpuMarked[slot] == (1 << kGpuMarks) - 1) {
            int ready = 0;
            g_timer.available(gpuQueries[slot][kGpuFrameEnd], kGlQueryResultAvailable, &ready);
            if (ready != 0) {
                std::array<std::uint64_t, kGpuMarks> at{};
                for (std::size_t m = 0; m < at.size(); ++m) {
                    g_timer.value(gpuQueries[slot][m], kGlQueryResult, &at[m]);
                }
                const auto ms = [](std::uint64_t from, std::uint64_t to) {
                    return to >= from ? static_cast<float>(static_cast<double>(to - from) / 1.0e6) : 0.0F;
                };
                // Idle before: only against the frame just before it.
                const bool follows = gpuLastEnd != 0 && gpuFrameOf[slot] == gpuLastFrame + 1;
                log->setGpu(gpuFrameOf[slot], ms(at[kGpuFrameStart], at[kGpuFrameEnd]),
                            ms(at[kGpuShadowsStart], at[kGpuShadowsEnd]),
                            follows ? ms(gpuLastEnd, at[kGpuFrameStart]) : -1.0F);
                gpuLastEnd = at[kGpuFrameEnd];
                gpuLastFrame = gpuFrameOf[slot];
            }
        }
        gpuMarked[slot] = 0;
        gpuFrameOf[slot] = log->nextIndex();
    }
    if (gpuSlot < 0) {
        return;
    }
    const auto slot = static_cast<std::size_t>(gpuSlot);
    // What rlgl still holds goes to the card first, so the stamp lands
    // after it.
    rlDrawRenderBatchActive();
    g_timer.counter(gpuQueries[slot][static_cast<std::size_t>(mark)], kGlTimestamp);
    gpuMarked[slot] |= 1 << mark;
}

void Backend::endFrame(render::Framebuffer* capture) {
    // A frame with no overlay still has its scene to put on the window.
    impl_->resolveScene();
    // Everything queued in rlgl's batch is rasterized here, which is what
    // makes the readback below a picture of THIS frame.
    rlDrawRenderBatchActive();
    impl_->gpuMark(Impl::kGpuFrameEnd);  // PHASE 15+ (LANE P): perf log only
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
