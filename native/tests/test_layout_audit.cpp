// ROUND 5 (the director): THE BORDER AND GUTTER AUDIT, every size, both text
// sizes. The round-5 frames had a journal tab lit on the screen's top edge
// and run into the sub-tab under it, WANTED FOR BLOOD on the compass's frame,
// the quick bar's digits rail to rail, the talk band showing its last line
// alone. Each was a different page and each passed the rail check, because
// that only looked at words against their own plate.
//
// TextProbe::layoutHits looks at everything against everything: words on
// their rail, runs on runs, two plates or page frames inside each other's
// gutter, anything on the frame's edge, two highlights touching, words on a
// page's rule, a band that dropped its head. Every page and HUD state the
// capture line can drive is shot at 720/900/1080/1440, NORMAL and LARGE, and
// held to zero.

#include <doctest/doctest.h>

#include "scratch_dir.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/panel.hpp"
#include "granadad/render/session.hpp"

namespace content = granadad::content;
namespace render = granadad::render;

namespace {

[[nodiscard]] std::filesystem::path controlsFile(bool large) {
    const std::filesystem::path dir =
        granadad::testing::scratchPath("granadad-test-layout-audit");
    std::filesystem::create_directories(dir);
    const std::filesystem::path file = dir / (large ? "large.cfg" : "normal.cfg");
    std::ofstream(file) << (large ? "set text_size 1\n" : "set text_size 0\n");
    return file;
}

struct Drive {
    std::string name;
    render::SmokeRunConfig run;
};

[[nodiscard]] std::vector<Drive> drives() {
    std::vector<Drive> out;
    const auto front = [&out](const char* page) {
        render::SmokeRunConfig run;
        run.front = page;
        run.session.timeOfDay = 20 * 3600;
        run.saveDir = controlsFile(false).parent_path() / (std::string("saves-") + page);
        out.push_back({std::string("front ") + page, run});
    };
    front("title");
    front("save");
    front("load");
    front("options-controls");
    front("options-video");
    front("options-sound");
    front("options-game");
    const auto notes = [&out](const char* name, const char* refocus) -> render::SmokeRunConfig& {
        render::SmokeRunConfig run;
        run.refocus = refocus;
        out.push_back({name, run});
        return out.back().run;
    };
    {
        render::SmokeRunConfig& r = notes("notes sheet", "notes:sheet");
        r.flame = true;
        r.flameEnd = "away";
    }
    {
        render::SmokeRunConfig& r = notes("notes pack", "notes:pack:0:0");
        r.pack = true;
        r.packEnd = "load";
    }
    {
        render::SmokeRunConfig& r = notes("notes grimoire", "notes:grimoire:0:0");
        r.flame = true;
        r.flameEnd = "away";
    }
    (void)notes("notes map", "notes:map");
    notes("notes casebook", "notes:casebook:0:0:0:log").trail = true;
    // ROUND 5 (the director, again): every scrolling pane, scrolled and
    // picked -- the casebook's picked entry ate the line above it.
    notes("notes casebook closed", "notes:casebook:1:0:0:log").trail = true;
    notes("notes casebook letters", "notes:casebook:2:0:0:log").trail = true;
    {
        render::SmokeRunConfig& r = notes("notes pack stocked", "notes:pack:0:14:0:stock");
        r.pack = true;
        r.packEnd = "load";
    }
    {
        render::SmokeRunConfig& r = notes("notes grimoire picked", "notes:grimoire:0:3");
        r.flame = true;
        r.flameEnd = "away";
    }
    const auto add = [&out](const char* name) -> render::SmokeRunConfig& {
        out.push_back({name, {}});
        return out.back().run;
    };
    {
        render::SmokeRunConfig& r = add("talk");
        r.shop = true;
        r.shopEnd = "talk";
    }
    {
        render::SmokeRunConfig& r = add("barter");
        r.shop = true;
        r.shopEnd = "slide";
    }
    {
        render::SmokeRunConfig& r = add("oversell");
        r.shop = true;
        r.shopEnd = "oversell";
    }
    {
        render::SmokeRunConfig& r = add("container");
        r.kit = true;
        r.kitEnd = "search";
    }
    {
        render::SmokeRunConfig& r = add("ward map");
        r.walk = false;
        r.mapOverlay = true;
        r.mapWalk = "140,63,19;128,62,19;118,58,19";
        r.session.timeOfDay = 19 * 3600;
    }
    // ROUND 5 (the player): the PEOPLE roll cut names with room to spare,
    // and LARGE lost the LEGEND tab.
    for (const char* tab : {"people", "index", "legend"}) {
        render::SmokeRunConfig& r = add(tab[0] == 'p'   ? "ward map people"
                                        : tab[0] == 'i' ? "ward map index"
                                                        : "ward map legend");
        r.walk = false;
        r.mapOverlay = true;
        r.mapWalk = "140,63,19;128,62,19;118,58,19";
        r.mapTab = tab;
        r.session.timeOfDay = 8 * 3600;
    }
    {
        render::SmokeRunConfig& r = add("local map");
        r.walk = false;
        r.mapOverlay = true;
        r.mapWalk = "140,63,19;128,62,19;118,60,19";
        r.mapView = "local";
        r.session.timeOfDay = 19 * 3600;
    }
    {
        render::SmokeRunConfig& r = add("credits 0");
        r.savePage = "credits";
        r.creditsPage = 0;
    }
    {
        render::SmokeRunConfig& r = add("credits 3");
        r.savePage = "credits";
        r.creditsPage = 3;
    }
    // THE HUD STATES.
    {
        render::SmokeRunConfig& r = add("wanted");
        r.streetAssault = true;
        r.streetAssaultWhere = "kill";
    }
    {
        render::SmokeRunConfig& r = add("quick bar");
        r.flame = true;
        r.quickbar = true;
        r.settleSteps = 40;
    }
    {
        render::SmokeRunConfig& r = add("voice overheard");
        r.voice = true;
        r.voiceEnd = "overheard";
    }
    {
        render::SmokeRunConfig& r = add("voice pass");
        r.voice = true;
        r.voiceEnd = "pass";
    }
    {
        render::SmokeRunConfig& r = add("threshold gull");
        r.threshold = "gull";
        r.session.timeOfDay = 20 * 3600;
        r.settleSteps = 60;
    }
    add("block").block = true;
    {
        render::SmokeRunConfig& r = add("kit fight");
        r.kit = true;
        r.kitEnd = "dr";
    }
    {
        render::SmokeRunConfig& r = add("kit owned");
        r.kit = true;
        r.kitEnd = "theirs";
    }
    add("autosave toast").savePage = "autosave-toast";
    {
        render::SmokeRunConfig& r = add("case plate");
        r.trail = true;
        r.trailEnd = "weighhouse";
        r.followEnd = "street";
        r.session.timeOfDay = 9 * 3600;
    }
    return out;
}

[[nodiscard]] render::SmokeRunResult shoot(render::SmokeRunConfig run, int width, int height,
                                           bool large) {
    run.session.contentDir = content::contentDir();
    run.session.width = width;
    run.session.height = height;
    if (run.session.timeOfDay == 0) {
        run.session.timeOfDay = render::scriptedStartHour(run) * 3600;
    }
    run.stamp = false;
    run.settleOverlays = true;
    run.controlsFile = controlsFile(large);
    render::SmokeRunResult out = render::runSmoke(run);
    render::setPanelTextStep(0);
    return out;
}

void auditAt(int width, int height) {
    for (const bool large : {false, true}) {
        for (const Drive& drive : drives()) {
            const render::SmokeRunResult shot = shoot(drive.run, width, height, large);
            INFO(drive.name, " at ", width, "x", height, std::string(large ? " LARGE" : " NORMAL"), " -- ",
                 shot.textFirstLayoutHit);
            CHECK(shot.textRuns > 0);
            CHECK(shot.textLayoutHits == 0);
            for (const std::string& hit : shot.textLayoutLog) {
                MESSAGE(drive.name, " ", width, "x", height, std::string(large ? " LARGE " : " NORMAL "),
                        hit);
            }
        }
    }
}

}  // namespace

// ROUND 5 (the player): "a tab bar must never lose a tab". Creation's YOUR
// PAST pages dropped CALLING once TIES 3 joined the readout.
TEST_CASE("layout audit: a tab bar keeps every tab; the title and the readout give way") {
    const std::vector<render::PanelTab> tabs{{"", "NAME"},    {"", "HOMELAND"}, {"", "OMEN"},
                                             {"", "CALLING"}, {"", "REVIEW"}};
    for (const int step : {0, 1}) {
        render::setPanelTextStep(step);
        for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{1600, 900},
                                   std::pair{1920, 1080}, std::pair{2560, 1440}}) {
            // The creation page's frame (the whole window).
            for (const int frameW : {w}) {
                const render::PanelMetric metric = render::panelMetric(w, h);
                render::Framebuffer fb(frameW, metric.cellH() * 3);
                render::TextProbe probe;
                render::setTextProbe(&probe);
                const render::PanelRect row{metric.cellW(), metric.cellH(),
                                            frameW - 2 * metric.cellW(), metric.cellH()};
                render::drawTabRow(fb, row, metric, "CREATION", tabs, 4,
                                   "COIN +15  HEAT 0  SKILLS 1  TIES 3",
                                   render::Rgb{0.9F, 0.8F, 0.5F}, 1.0F);
                render::setTextProbe(nullptr);
                for (const render::PanelTab& tab : tabs) {
                    bool shown = false;
                    for (const render::TextProbe::Run& run : probe.runs) {
                        shown = shown || run.text == tab.name;
                    }
                    INFO(w, "x", h, " step ", step, " frame ", frameW, ": ", tab.name);
                    CHECK(shown);
                }
            }
        }
    }
    render::setPanelTextStep(0);
}

TEST_CASE("layout audit: every page and HUD state at 1280x720, NORMAL and LARGE") {
    auditAt(1280, 720);
}

TEST_CASE("layout audit: every page and HUD state at 1600x900, NORMAL and LARGE") {
    auditAt(1600, 900);
}

TEST_CASE("layout audit: every page and HUD state at 1920x1080, NORMAL and LARGE") {
    auditAt(1920, 1080);
}

TEST_CASE("layout audit: every page and HUD state at 2560x1440, NORMAL and LARGE") {
    auditAt(2560, 1440);
}

// ROUND 5 (the director, again): the casebook's picked log entry ate the
// bottom of "UNDERCELLAR." over it and sat its own DAY 1 flush on the fill's
// top -- and the audit said zero. A fill is the row's plate now: a row drawn
// before it and under it is half a line, and the words on it keep a unit of
// fill above, below and left.
TEST_CASE("layout audit: a selection fill pads its words and eats no row") {
    namespace r = granadad::render;
    const auto probeOf = [](auto draw) {
        r::TextProbe probe;
        probe.width = 1280;
        probe.height = 720;
        r::Framebuffer frame(1280, 720);
        r::setTextProbe(&probe);
        draw(frame);
        r::setTextProbe(nullptr);
        std::string first;
        const int hits = probe.fillHits(&first);
        return std::pair{hits, first};
    };
    // A row of text, then the next row's fill laid a unit up into it.
    const auto [eaten, eatenWhy] = probeOf([](r::Framebuffer& f) {
        (void)r::drawText(f, 100, 100, "UNDERCELLAR.", r::Rgb{1, 1, 1}, 1.0F, 3);
        f.fillRect(97, 115, 300, 27, r::Rgb{1, 0.8F, 0.3F}, 1.0F);
        r::probeHighlight(97, 115, 397, 142, "log entry");
        (void)r::drawText(f, 100, 118, "DAY 1", r::Rgb{0, 0, 0}, 1.0F, 3, 0.0F);
    });
    CHECK(eaten >= 1);
    CHECK(eatenWhy.find("half a line") != std::string::npos);
    // Words flush on the fill's top.
    const auto [flush, flushWhy] = probeOf([](r::Framebuffer& f) {
        f.fillRect(97, 118, 300, 24, r::Rgb{1, 0.8F, 0.3F}, 1.0F);
        r::probeHighlight(97, 118, 397, 142, "log entry");
        (void)r::drawText(f, 100, 118, "DAY 1", r::Rgb{0, 0, 0}, 1.0F, 3, 0.0F);
    });
    CHECK(flush == 1);
    CHECK(flushWhy.find("fill pad") != std::string::npos);
    // A unit of fill all round: clean.
    const auto [clean, cleanWhy] = probeOf([](r::Framebuffer& f) {
        f.fillRect(97, 115, 300, 24, r::Rgb{1, 0.8F, 0.3F}, 1.0F);
        r::probeHighlight(97, 115, 397, 139, "log entry");
        (void)r::drawText(f, 100, 118, "DAY 1", r::Rgb{0, 0, 0}, 1.0F, 3, 0.0F);
    });
    INFO(cleanWhy);
    CHECK(clean == 0);
}

// ROUND 5 (play2's new words): "TOO FAR" on the reticle, "<NAME> WON'T HEAR
// YOU FROM HERE." on the band, and a case row that names a room under the
// ward. Each stands on its plate and clears the audit at every size.
TEST_CASE("layout audit: the far hail, its line and a dungeon case row, at every size") {
    namespace r = granadad::render;
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{1600, 900}, std::pair{1920, 1080},
                               std::pair{2560, 1440}}) {
        r::HudState hud;
        hud.health = 80;
        hud.aimKey = "E";
        hud.aimVerb = "TALK";
        hud.aimSubject = "WILLA BRACKENRIDGE";
        hud.aimNote = "TOO FAR";
        hud.alert = "WILLA BRACKENRIDGE WON'T HEAR YOU FROM HERE.";
        hud.caseLabel = "CASE 4/6 > THE HANGING HALL, UNDER THE WARD";
        r::TextProbe probe;
        probe.width = w;
        probe.height = h;
        r::Framebuffer frame(w, h);
        frame.clear(r::Rgb{0.55F, 0.50F, 0.44F});  // lit plaster: the worst ground
        r::setTextProbe(&probe);
        r::drawHud(frame, hud);
        r::setTextProbe(nullptr);
        std::string first;
        const int hits = probe.layoutHits(&first);
        INFO(w, "x", h, " -- ", first);
        CHECK(hits == 0);
        // Each of the three is drawn, and drawn on a plate.
        for (const std::string_view said : {std::string_view{"TOO FAR"}, std::string_view{"HEAR YOU"},
                                            std::string_view{"HANGING HALL"}}) {
            bool drawn = false;
            bool plated = false;
            for (const r::TextProbe::Run& run : probe.runs) {
                if (run.text.find(said) == std::string::npos) {
                    continue;
                }
                drawn = true;
                for (const r::TextProbe::Plate& p : probe.plates) {
                    plated = plated || (run.x0 >= p.x0 && run.x1 <= p.x1 && run.y0 >= p.y0 &&
                                        run.y1 <= p.y1);
                }
            }
            INFO(said);
            CHECK(drawn);
            CHECK(plated);
        }
    }
}
