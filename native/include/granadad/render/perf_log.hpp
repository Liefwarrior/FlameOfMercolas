#pragma once

// PHASE 15+ (LANE P). THE FRAME CLOCK.
//
// The owner's rule is "60 fps minimum", and a rule nobody can measure is a
// wish. This is the measure: per-frame milliseconds, split into the systems
// that spend them (the sim's steps, the HUD, the scene description, each 3D
// pass, the overlay, the swap), kept in memory for the length of a hold and
// written once at the end. `--perf-log=FILE` turns it on; nothing else does.
//
// OFF COSTS ONE BRANCH. Every Scope asks active() once; with no log active
// (every shipped run, every test, every capture) it reads no clock and
// writes nothing. ON, it costs two steady_clock reads per section and one
// float add -- no allocation, no lock, no I/O until the hold is over. The
// buffer is reserved up front for the whole hold.
//
// RENDER SIDE ONLY. The sim never sees this; the twin hashes cannot.

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace granadad::render::perf {

/// What a frame's milliseconds are spent on. CPU time on the calling
/// thread: a GPU-bound frame shows up as Present (the swap waits on the
/// card), which is the honest place for it.
enum class Section : std::uint8_t {
    Sim,       ///< the session's 60 Hz steps this frame (zero, one or more)
    Hud,       ///< Session::drawFrame -- the software HUD overlay
    Rig,       ///< SceneRig::refresh -- the 3D scene description
    Uploads,   ///< mesh and texture uploads whose version moved
    Shadows,   ///< the sun/moon shadow map
    World,     ///< chunk instances
    Pieces,    ///< the placed building pieces (opaque)
    People,    ///< the crowd, skinned and far
    Late,      ///< deferred glass, veils, late glass and halos
    Hands,     ///< the viewmodel pass
    Overlay,   ///< scene resolve + HUD texture upload + blit
    Present,   ///< endFrame: the swap (and the GPU's wait, if any)
    Tick,      ///< the world's once-a-second engine tick -- INSIDE Sim, not beside it
    Count
};

inline constexpr std::size_t kSectionCount = static_cast<std::size_t>(Section::Count);

[[nodiscard]] std::string_view sectionName(Section section) noexcept;

/// One frame: its whole wall time and each section's share.
struct FrameSample {
    float ms = 0.0F;
    std::array<float, kSectionCount> sections{};
    /// PHASE 15+ (LANE P): the card's own milliseconds, from GPU timestamps
    /// that come back a few frames late (render3d/rl/capture.cpp): the frame
    /// from its first command to the last before the swap, and the shadow
    /// pass alone. Negative when the card hasn't said (no timer queries, or
    /// the last frames of a hold). `gpuIdleMs` is how long the card sat with
    /// nothing to do between the frame before and this one: a slow frame
    /// with the card idle the whole time was the CPU waiting, not the card.
    float gpuFrameMs = -1.0F;
    float gpuShadowsMs = -1.0F;
    float gpuIdleMs = -1.0F;
    /// PHASE 15+ (LANE P, round 5): the CPU time this thread actually got
    /// in the frame. Wall time well over it is a frame spent waiting -- on
    /// another program for a core (a busy machine), or blocked in a driver;
    /// gpuIdleMs and the machine's load tell those apart. Negative when the
    /// platform can't say.
    float cpuMs = -1.0F;
};

/// The calling thread's CPU time so far, in nanoseconds; negative when the
/// platform can't say (perf_log.cpp).
[[nodiscard]] double threadCpuNs() noexcept;

/// What a hold came to. "1% low" is the frame rate of the slowest 1% of
/// frames, averaged (the mean of their times, as a rate); "min" is the
/// single worst frame as a rate.
struct Summary {
    std::size_t frames = 0;
    double totalMs = 0.0;
    double avgMs = 0.0;
    double worstMs = 0.0;
    double onePercentLowMs = 0.0;
    double avgFps = 0.0;
    double minFps = 0.0;
    double onePercentLowFps = 0.0;
    std::array<double, kSectionCount> sectionAvgMs{};
    std::array<double, kSectionCount> sectionWorstMs{};
};

[[nodiscard]] Summary summarise(const std::vector<FrameSample>& frames);

/// The hold's frames, in memory until write().
class FrameLog {
public:
    /// Reserves room for `expectedFrames` up front, so the hold itself
    /// never allocates.
    explicit FrameLog(std::size_t expectedFrames);

    /// Starts a frame's clock and zeroes its sections.
    void beginFrame() noexcept;
    /// Stops it and keeps the sample (only while `recording`).
    void endFrame(bool recording) noexcept;
    /// A section's milliseconds, added to the current frame.
    void add(Section section, float ms) noexcept;

    [[nodiscard]] const std::vector<FrameSample>& frames() const noexcept { return frames_; }

    /// PHASE 15+ (LANE P): the index the frame now running will have, if
    /// it's kept, and the card's times for a kept frame, filled in late.
    [[nodiscard]] std::size_t nextIndex() const noexcept { return frames_.size(); }
    void setGpu(std::size_t frame, float frameMs, float shadowsMs, float idleMs) noexcept;

    /// The summary as one line, the way the hold prints it.
    [[nodiscard]] static std::string describe(const Summary& summary);

    /// Writes the header, the summary, the per-section table, the five
    /// slowest frames with the sections that ate them, and then one CSV row
    /// per frame. `label` is the command line or scene name.
    [[nodiscard]] bool write(const std::filesystem::path& file, std::string_view label) const;

private:
    using Clock = std::chrono::steady_clock;
    std::vector<FrameSample> frames_;
    FrameSample current_{};
    Clock::time_point frameStart_{};
    double cpuStart_ = -1.0;
};

/// The log the scoped timers report to. Null -- the default, and every
/// shipped run -- makes every Scope a single branch.
[[nodiscard]] FrameLog* active() noexcept;
void setActive(FrameLog* log) noexcept;

/// Times its own lifetime into active()'s current frame.
class Scope {
public:
    explicit Scope(Section section) noexcept : log_(active()), section_(section) {
        if (log_ != nullptr) {
            start_ = std::chrono::steady_clock::now();
        }
    }
    ~Scope() {
        if (log_ != nullptr) {
            const auto spent = std::chrono::steady_clock::now() - start_;
            log_->add(section_, std::chrono::duration<float, std::milli>(spent).count());
        }
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    FrameLog* log_;
    Section section_;
    std::chrono::steady_clock::time_point start_{};
};

}  // namespace granadad::render::perf
