#include "granadad/render/perf_log.hpp"

#include <algorithm>
#include <cstdio>
#include <functional>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// libstdc++ on mingw defines NOMINMAX itself (os_defines.h); a bare second define is a
// redefinition there, and -Werror makes that the build.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <intrin.h>
#include <windows.h>
#else
#include <time.h>
#endif

// PHASE 15+ (LANE P). THE FRAME CLOCK -- see the header.

namespace granadad::render::perf {

namespace {

FrameLog* g_active = nullptr;

constexpr std::array<std::string_view, kSectionCount> kNames{
    "sim", "hud", "rig", "uploads", "shadows", "world",
    "pieces", "people", "late", "hands", "overlay", "present", "tick"};

[[nodiscard]] double rate(double ms) noexcept { return ms > 0.0 ? 1000.0 / ms : 0.0; }

}  // namespace

double threadCpuNs() noexcept {
#if defined(_WIN32)
    // The thread's cycle count is kept in the processor's time-stamp ticks
    // (GetThreadTimes only moves every 15.6 ms -- no use for a frame), so
    // the ticks a nanosecond are measured once against the performance
    // counter, which no scheduling can stretch.
    static const double ticksPerNs = [] {
        LARGE_INTEGER frequency{};
        LARGE_INTEGER from{};
        LARGE_INTEGER to{};
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&from);
        const unsigned long long tscFrom = __rdtsc();
        do {
            QueryPerformanceCounter(&to);
        } while (static_cast<double>(to.QuadPart - from.QuadPart) <
                 static_cast<double>(frequency.QuadPart) * 0.01);
        const unsigned long long tscTo = __rdtsc();
        const double ns = static_cast<double>(to.QuadPart - from.QuadPart) * 1.0e9 /
                          static_cast<double>(frequency.QuadPart);
        return ns > 0.0 ? static_cast<double>(tscTo - tscFrom) / ns : 0.0;
    }();
    ULONG64 cycles = 0;
    if (ticksPerNs <= 0.0 || QueryThreadCycleTime(GetCurrentThread(), &cycles) == 0) {
        return -1.0;
    }
    return static_cast<double>(cycles) / ticksPerNs;
#else
    timespec now{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now) != 0) {
        return -1.0;
    }
    return static_cast<double>(now.tv_sec) * 1.0e9 + static_cast<double>(now.tv_nsec);
#endif
}

std::string_view sectionName(Section section) noexcept {
    const auto i = static_cast<std::size_t>(section);
    return i < kSectionCount ? kNames[i] : std::string_view("?");
}

Summary summarise(const std::vector<FrameSample>& frames) {
    Summary out;
    out.frames = frames.size();
    if (frames.empty()) {
        return out;
    }
    std::vector<double> times;
    times.reserve(frames.size());
    for (const FrameSample& f : frames) {
        times.push_back(static_cast<double>(f.ms));
        out.totalMs += static_cast<double>(f.ms);
        for (std::size_t s = 0; s < kSectionCount; ++s) {
            const double ms = static_cast<double>(f.sections[s]);
            out.sectionAvgMs[s] += ms;
            out.sectionWorstMs[s] = std::max(out.sectionWorstMs[s], ms);
        }
    }
    const auto n = static_cast<double>(frames.size());
    out.avgMs = out.totalMs / n;
    for (double& s : out.sectionAvgMs) {
        s /= n;
    }
    // The slowest 1%, at least one frame, averaged.
    std::sort(times.begin(), times.end(), std::greater<>());
    out.worstMs = times.front();
    const std::size_t slow = std::max<std::size_t>(1, (frames.size() + 99) / 100);
    double slowSum = 0.0;
    for (std::size_t i = 0; i < slow; ++i) {
        slowSum += times[i];
    }
    out.onePercentLowMs = slowSum / static_cast<double>(slow);
    out.avgFps = rate(out.avgMs);
    out.minFps = rate(out.worstMs);
    out.onePercentLowFps = rate(out.onePercentLowMs);
    return out;
}

FrameLog::FrameLog(std::size_t expectedFrames) { frames_.reserve(expectedFrames); }

void FrameLog::beginFrame() noexcept {
    current_ = FrameSample{};
    frameStart_ = Clock::now();
    cpuStart_ = threadCpuNs();
}

void FrameLog::endFrame(bool recording) noexcept {
    current_.ms = std::chrono::duration<float, std::milli>(Clock::now() - frameStart_).count();
    const double cpuNow = cpuStart_ >= 0.0 ? threadCpuNs() : -1.0;
    current_.cpuMs = cpuNow >= 0.0 ? static_cast<float>((cpuNow - cpuStart_) / 1.0e6) : -1.0F;
    // Past the reservation a sample is dropped rather than allocated for:
    // the hold sized the buffer for several thousand frames a second.
    if (recording && frames_.size() < frames_.capacity()) {
        frames_.push_back(current_);
    }
}

void FrameLog::setGpu(std::size_t frame, float frameMs, float shadowsMs, float idleMs) noexcept {
    if (frame < frames_.size()) {
        frames_[frame].gpuFrameMs = frameMs;
        frames_[frame].gpuShadowsMs = shadowsMs;
        frames_[frame].gpuIdleMs = idleMs;
    }
}

void FrameLog::add(Section section, float ms) noexcept {
    const auto i = static_cast<std::size_t>(section);
    if (i < kSectionCount) {
        current_.sections[i] += ms;
    }
}

std::string FrameLog::describe(const Summary& s) {
    char line[256];
    (void)std::snprintf(line, sizeof line,
                        "%zu frame(s) over %.1f s -- min %.1f fps (%.2f ms), 1%% low %.1f fps "
                        "(%.2f ms), avg %.1f fps (%.2f ms)",
                        s.frames, s.totalMs / 1000.0, s.minFps, s.worstMs, s.onePercentLowFps,
                        s.onePercentLowMs, s.avgFps, s.avgMs);
    return line;
}

bool FrameLog::write(const std::filesystem::path& file, std::string_view label) const {
    std::FILE* out = std::fopen(file.string().c_str(), "w");
    if (out == nullptr) {
        return false;
    }
    const Summary s = summarise(frames_);
    std::fprintf(out, "# granadad perf log\n# %.*s\n", static_cast<int>(label.size()), label.data());
    std::fprintf(out, "# frames %zu\n", s.frames);
    std::fprintf(out, "# min_fps %.2f\n# one_percent_low_fps %.2f\n# avg_fps %.2f\n", s.minFps,
                 s.onePercentLowFps, s.avgFps);
    std::fprintf(out, "# worst_ms %.3f\n# one_percent_low_ms %.3f\n# avg_ms %.3f\n", s.worstMs,
                 s.onePercentLowMs, s.avgMs);
    std::fprintf(out, "# section avg_ms worst_ms\n");
    for (std::size_t i = 0; i < kSectionCount; ++i) {
        std::fprintf(out, "#   %-8.*s %8.3f %8.3f\n", static_cast<int>(kNames[i].size()),
                     kNames[i].data(), s.sectionAvgMs[i], s.sectionWorstMs[i]);
    }
    // The five slowest frames, each with its three biggest sections: a stall
    // that repeats at the same frame across runs is ours, one that wanders
    // is the machine.
    std::vector<std::size_t> order(frames_.size());
    for (std::size_t f = 0; f < order.size(); ++f) {
        order[f] = f;
    }
    const std::size_t worst = std::min<std::size_t>(5, order.size());
    std::partial_sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(worst), order.end(),
                      [this](std::size_t a, std::size_t b) { return frames_[a].ms > frames_[b].ms; });
    std::fprintf(out, "# worst frames\n");
    for (std::size_t w = 0; w < worst; ++w) {
        const FrameSample& frame = frames_[order[w]];
        std::array<std::size_t, kSectionCount> by{};
        for (std::size_t i = 0; i < kSectionCount; ++i) {
            by[i] = i;
        }
        std::partial_sort(by.begin(), by.begin() + 3, by.end(), [&frame](std::size_t a, std::size_t b) {
            return frame.sections[a] > frame.sections[b];
        });
        std::fprintf(out, "#   frame %zu %.3f ms --", order[w], static_cast<double>(frame.ms));
        for (std::size_t k = 0; k < 3; ++k) {
            std::fprintf(out, " %.*s %.3f", static_cast<int>(kNames[by[k]].size()), kNames[by[k]].data(),
                         static_cast<double>(frame.sections[by[k]]));
        }
        if (frame.gpuFrameMs >= 0.0F) {
            std::fprintf(out, " | gpu %.3f shadows %.3f idle-before %.3f", static_cast<double>(frame.gpuFrameMs),
                         static_cast<double>(frame.gpuShadowsMs), static_cast<double>(frame.gpuIdleMs));
        }
        if (frame.cpuMs >= 0.0F) {
            std::fprintf(out, " | cpu %.3f", static_cast<double>(frame.cpuMs));
        }
        std::fprintf(out, "\n");
    }
    std::fprintf(out, "frame,ms");
    for (const std::string_view name : kNames) {
        std::fprintf(out, ",%.*s", static_cast<int>(name.size()), name.data());
    }
    std::fprintf(out, ",gpu,gpu_shadows,gpu_idle,cpu\n");
    for (std::size_t f = 0; f < frames_.size(); ++f) {
        std::fprintf(out, "%zu,%.3f", f, static_cast<double>(frames_[f].ms));
        for (const float ms : frames_[f].sections) {
            std::fprintf(out, ",%.3f", static_cast<double>(ms));
        }
        std::fprintf(out, ",%.3f,%.3f,%.3f,%.3f\n", static_cast<double>(frames_[f].gpuFrameMs),
                     static_cast<double>(frames_[f].gpuShadowsMs), static_cast<double>(frames_[f].gpuIdleMs),
                     static_cast<double>(frames_[f].cpuMs));
    }
    return std::fclose(out) == 0;
}

FrameLog* active() noexcept { return g_active; }

void setActive(FrameLog* log) noexcept { g_active = log; }

}  // namespace granadad::render::perf
