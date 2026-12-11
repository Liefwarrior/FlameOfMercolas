// LAYOUT PASS (P15+): TEXT SIZE. The options page's accessibility row sets
// every composed page one whole pixel scale up. The bar: at the largest step,
// at 720p and 1080p, no line on any page is cut with "..", no row falls off a
// pane's foot, no run leaves the frame and no two runs share a pixel. Paging
// and scrolling are allowed; eliding is not. Every page is driven the way the
// capture line drives it (runSmoke), and its shutter frame is audited by the
// TextProbe as it is drawn.

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <string>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/creation.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/panel.hpp"
#include "granadad/render/session.hpp"

namespace content = granadad::content;
namespace render = granadad::render;

namespace {

/// A controls file that says LARGE, beside the test's other scratch.
[[nodiscard]] std::filesystem::path largeControls() {
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "granadad-test-text-size";
    std::filesystem::create_directories(dir);
    const std::filesystem::path file = dir / "controls.cfg";
    std::ofstream(file) << "set text_size 1\n";
    return file;
}

struct Drive {
    const char* name;
    render::SmokeRunConfig run;
};

[[nodiscard]] std::array<Drive, 17> drives() {
    std::array<Drive, 17> out{};
    const auto front = [](const char* page) {
        render::SmokeRunConfig run;
        run.front = page;
        run.session.timeOfDay = 20 * 3600;
        // Its own seeded saves, not the shared capture folder.
        run.saveDir = largeControls().parent_path() / (std::string("saves-") + page);
        return run;
    };
    const auto notes = [](const char* refocus) {
        render::SmokeRunConfig run;
        run.refocus = refocus;
        return run;
    };
    out[0] = {"options controls", front("options-controls")};
    out[1] = {"options video", front("options-video")};
    out[2] = {"options sound", front("options-sound")};
    out[3] = {"options game", front("options-game")};
    out[4] = {"notes sheet", notes("notes:sheet")};
    out[4].run.flame = true;
    out[4].run.flameEnd = "away";
    out[5] = {"notes pack", notes("notes:pack:0:0")};
    out[5].run.pack = true;
    out[5].run.packEnd = "load";
    out[6] = {"notes grimoire", notes("notes:grimoire:0:0")};
    out[6].run.flame = true;
    out[6].run.flameEnd = "away";
    out[7] = {"notes map", notes("notes:map")};
    out[8] = {"notes casebook", notes("notes:casebook:0:0:0:log")};
    out[8].run.trail = true;
    out[9] = {"talk", {}};
    out[9].run.shop = true;
    out[9].run.shopEnd = "talk";
    out[10] = {"barter", {}};
    out[10].run.shop = true;
    out[10].run.shopEnd = "slide";
    out[11] = {"container", {}};
    out[11].run.kit = true;
    out[11].run.kitEnd = "search";
    out[12] = {"ward map", {}};
    out[12].run.walk = false;
    out[12].run.mapOverlay = true;
    out[12].run.mapWalk = "140,63,19;128,62,19;118,58,19";
    out[12].run.session.timeOfDay = 19 * 3600;
    out[13] = {"title", front("title")};
    out[14] = {"load", front("load")};
    out[15] = {"local map", out[12].run};
    out[15].run.mapWalk = "140,63,19;128,62,19;118,60,19";
    out[15].run.mapView = "local";
    out[16] = {"oversell", {}};
    out[16].run.shop = true;
    out[16].run.shopEnd = "oversell";
    return out;
}

[[nodiscard]] render::SmokeRunResult shoot(render::SmokeRunConfig run, int width, int height) {
    run.session.contentDir = content::contentDir();
    run.session.width = width;
    run.session.height = height;
    if (run.session.timeOfDay == 0) {
        run.session.timeOfDay = render::scriptedStartHour(run) * 3600;
    }
    run.stamp = false;
    run.settleOverlays = true;
    run.controlsFile = largeControls();
    return render::runSmoke(run);
}

/// Steps the TEXT SIZE for a scope, and puts it back.
struct StepFor {
    explicit StepFor(int step) { render::setPanelTextStep(step); }
    ~StepFor() { render::setPanelTextStep(0); }
    StepFor(const StepFor&) = delete;
    StepFor& operator=(const StepFor&) = delete;
};

}  // namespace

TEST_CASE("TEXT SIZE is one whole step, and never past the page the game composes at 320x180") {
    // 720p reads at 1080p's letters; 1080p one up again. The smallest windows
    // are already at the smallest page and do not move.
    CHECK(render::panelScaleFor(1280, 720, 0) == 3);
    CHECK(render::panelScaleFor(1280, 720, 1) == 4);
    CHECK(render::panelScaleFor(1920, 1080, 0) == 4);
    CHECK(render::panelScaleFor(1920, 1080, 1) == 5);
    CHECK(render::panelScaleFor(960, 540, 1) == 3);
    CHECK(render::panelScaleFor(320, 180, 1) == 1);
    for (const auto& size : {std::array<int, 2>{1280, 720}, std::array<int, 2>{1600, 900},
                             std::array<int, 2>{1920, 1080}, std::array<int, 2>{2560, 1440}}) {
        const int scale = render::panelScaleFor(size[0], size[1], 1);
        INFO(size[0], "x", size[1], " at scale ", scale);
        CHECK(size[0] / scale >= 320);
        CHECK(size[1] / scale >= 180);
    }
    // The session sets it from the controls as it draws, and puts it back.
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.width = 320;
    config.height = 180;
    render::Session session(config);
    render::ControlSettings large = session.controls();
    large.textSize = 1;
    session.setControls(large);
    render::Framebuffer frame(320, 180);
    session.drawFrame(frame);
    CHECK(render::panelTextStep() == 1);
    large.textSize = 0;
    session.setControls(large);
    session.drawFrame(frame);
    CHECK(render::panelTextStep() == 0);
}

TEST_CASE("at TEXT SIZE LARGE every page reads whole at 720p and 1080p: no cut, no overlap") {
    for (const auto& size : {std::array<int, 2>{1280, 720}, std::array<int, 2>{1920, 1080}}) {
        for (const Drive& drive : drives()) {
            const render::SmokeRunResult shot = shoot(drive.run, size[0], size[1]);
            render::setPanelTextStep(0);
            INFO(std::string(drive.name), " at ", size[0], "x", size[1], " -- first cut \"",
                 shot.textFirstCut, "\", first overlap ", shot.textFirstOverlap, ", first off ",
                 shot.textFirstOffFrame);
            CHECK(shot.textRuns >= 12);  // a page, not a blank frame
            CHECK(shot.textCuts == 0);
            CHECK(shot.textDropped == 0);
            CHECK(shot.textOffFrame == 0);
            CHECK(shot.textOverlaps == 0);
        }
    }
}

TEST_CASE("at TEXT SIZE LARGE character creation reads whole at every stage") {
    const StepFor large(1);
    for (const auto& size : {std::array<int, 2>{1280, 720}, std::array<int, 2>{1920, 1080}}) {
        render::CreationFlow flow(content::contentDir());
        render::Framebuffer origin(size[0], size[1]);
        {
            render::TextProbe probe;
            render::setTextProbe(&probe);
            render::drawCreation(origin, flow);
            render::setTextProbe(nullptr);
            INFO("origin at ", size[0], "x", size[1]);
            CHECK(probe.cuts.empty());
            CHECK(probe.droppedRows == 0);
            CHECK(probe.offFrame == 0);
            CHECK(probe.overlaps() == 0);
        }
        flow.setOriginCursor(0);
        flow.chooseOrigin();
        for (int stage = 0; stage < render::kGuidedStageCount; ++stage) {
            flow.jumpToStage(static_cast<render::GuidedStage>(stage));
            render::Framebuffer frame(size[0], size[1]);
            render::TextProbe probe;
            render::setTextProbe(&probe);
            render::drawCreation(frame, flow);
            render::setTextProbe(nullptr);
            std::string first;
            const int overlaps = probe.overlaps(&first);
            INFO("stage ", stage, " at ", size[0], "x", size[1], " -- first cut \"",
                 probe.cuts.empty() ? std::string() : probe.cuts.front(), "\", first overlap ",
                 first);
            CHECK(probe.cuts.empty());
            CHECK(probe.droppedRows == 0);
            CHECK(probe.offFrame == 0);
            CHECK(overlaps == 0);
        }
    }
}
