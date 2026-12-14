// PHASE 15+ (LANE P) -- THE FRAME CLOCK'S ARITHMETIC.
//
// scripts/perf-check.ps1 fails a build on two numbers out of this summary,
// so the numbers are pinned here: the worst frame is the min, the slowest
// 1% (never less than one frame) is the 1% low, and a Scope with no log
// active touches nothing.

#include <doctest/doctest.h>

#include "scratch_dir.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "granadad/render/perf_log.hpp"

namespace {

using namespace granadad::render;

[[nodiscard]] perf::FrameSample sample(float ms) {
    perf::FrameSample s;
    s.ms = ms;
    return s;
}

}  // namespace

TEST_CASE("perf log: an empty hold summarises to nothing, not a divide by zero") {
    const perf::Summary s = perf::summarise({});
    CHECK(s.frames == 0);
    CHECK(s.avgFps == doctest::Approx(0.0));
    CHECK(s.minFps == doctest::Approx(0.0));
}

TEST_CASE("perf log: min is the worst frame, 1% low the slowest hundredth, avg the mean") {
    // 198 frames at 10 ms, two hitches: 40 ms and 20 ms.
    std::vector<perf::FrameSample> frames(198, sample(10.0F));
    frames.push_back(sample(40.0F));
    frames.push_back(sample(20.0F));
    const perf::Summary s = perf::summarise(frames);
    CHECK(s.frames == 200);
    CHECK(s.worstMs == doctest::Approx(40.0));
    CHECK(s.minFps == doctest::Approx(25.0));
    // 1% of 200 is the two slowest: (40 + 20) / 2 = 30 ms.
    CHECK(s.onePercentLowMs == doctest::Approx(30.0));
    CHECK(s.onePercentLowFps == doctest::Approx(1000.0 / 30.0));
    CHECK(s.avgMs == doctest::Approx((198.0 * 10.0 + 60.0) / 200.0));
}

TEST_CASE("perf log: a short hold's 1% low is still at least one frame") {
    std::vector<perf::FrameSample> frames(10, sample(5.0F));
    frames[3] = sample(50.0F);
    const perf::Summary s = perf::summarise(frames);
    CHECK(s.onePercentLowMs == doctest::Approx(50.0));
}

TEST_CASE("perf log: sections add up per frame and a Scope with no log is inert") {
    perf::setActive(nullptr);
    {
        const perf::Scope idle(perf::Section::Hud);
    }
    perf::FrameLog log(4);
    perf::setActive(&log);
    log.beginFrame();
    log.add(perf::Section::Sim, 1.5F);
    log.add(perf::Section::Sim, 0.5F);
    { const perf::Scope timed(perf::Section::Hud); }
    log.endFrame(true);
    // Not recording: timed, but not kept.
    log.beginFrame();
    log.endFrame(false);
    perf::setActive(nullptr);
    REQUIRE(log.frames().size() == 1);
    CHECK(log.frames()[0].sections[static_cast<std::size_t>(perf::Section::Sim)] ==
          doctest::Approx(2.0F));
    CHECK(log.frames()[0].sections[static_cast<std::size_t>(perf::Section::Hud)] >= 0.0F);
    CHECK(perf::sectionName(perf::Section::Present) == "present");
}

TEST_CASE("perf log: past its reservation the log drops a frame rather than allocate") {
    perf::FrameLog log(2);
    for (int i = 0; i < 5; ++i) {
        log.beginFrame();
        log.endFrame(true);
    }
    CHECK(log.frames().size() == 2);
}

TEST_CASE("perf log: the written log names its five worst frames and times the tick apart") {
    CHECK(perf::sectionName(perf::Section::Tick) == "tick");
    perf::FrameLog log(8);
    for (int i = 0; i < 8; ++i) {
        log.beginFrame();
        log.add(perf::Section::Tick, static_cast<float>(i));
        log.endFrame(true);
    }
    // The card's times arrive late, for a frame already kept; past the end
    // they go nowhere.
    log.setGpu(7, 12.5F, 3.0F, 0.5F);
    log.setGpu(99, 1.0F, 1.0F, 1.0F);
    CHECK(log.frames()[7].gpuFrameMs == doctest::Approx(12.5));
    CHECK(log.frames()[6].gpuFrameMs < 0.0F);
    const std::filesystem::path file =
        granadad::testing::scratchPath("granadad-test-perf-log.csv");
    REQUIRE(log.write(file, "test"));
    std::ifstream in(file);
    std::string line;
    std::size_t worst = 0;
    bool table = false;
    bool tickColumn = false;
    bool gpuColumns = false;
    bool gpuRow = false;
    while (std::getline(in, line)) {
        if (line == "# worst frames") {
            table = true;
        } else if (table && line.rfind("#   frame ", 0) == 0) {
            ++worst;
        } else if (line.rfind("7,", 0) == 0) {
            gpuRow = line.find(",12.500,3.000,0.500,") != std::string::npos;
        } else if (line.rfind("frame,ms,", 0) == 0) {
            table = false;
            tickColumn = line.find(",tick,") != std::string::npos;
            gpuColumns = line.size() >= 29 && line.compare(line.size() - 29, 29, ",gpu,gpu_shadows,gpu_idle,cpu") == 0;
        }
    }
    in.close();
    std::filesystem::remove(file);
    CHECK(worst == 5);
    CHECK(tickColumn);
    CHECK(gpuColumns);
    CHECK(gpuRow);
}

TEST_CASE("perf log: the thread's own CPU clock moves with work and a frame keeps it") {
    const double from = perf::threadCpuNs();
    if (from < 0.0) {
        MESSAGE("no thread CPU clock on this platform");
        return;
    }
    volatile std::uint64_t sink = 0;
    for (std::uint64_t i = 0; i < 20'000'000ULL; ++i) {
        sink = sink + i * 2654435761ULL;
    }
    const double to = perf::threadCpuNs();
    CHECK(to > from);
    perf::FrameLog log(1);
    log.beginFrame();
    log.endFrame(true);
    REQUIRE(log.frames().size() == 1);
    CHECK(log.frames()[0].cpuMs >= 0.0F);
}
