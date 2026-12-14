// PHASE 15+ LANE C -- MAKE YOUR OWN, the guided steps, proved through the
// flow's public calls: the step bar, each step's picks, the custom builder's
// live validation, REVIEW's back-links and BEGIN, the spec confirm() builds, and
// the page cache's byte-identity with page().

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/creation.hpp"
#include "granadad/render/character_build.hpp"
#include "granadad/render/controls.hpp"
#include "granadad/render/creation_page.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/chargen_origin.hpp"
#include "granadad/sim/omen.hpp"

namespace content = granadad::content;
namespace render = granadad::render;
namespace sim = granadad::sim;

namespace {

[[nodiscard]] render::CreationFlow guidedFlow() {
    render::CreationFlow flow(content::contentDir());
    flow.setOriginCursor(0);
    flow.chooseOrigin();
    return flow;
}

void typeName(render::CreationFlow& flow, std::string_view name) {
    flow.jumpToStage(render::GuidedStage::Name);
    flow.setGuidedCursor(0);
    flow.chooseGuided();
    for (const char c : name) {
        flow.typeNameChar(c);
    }
    flow.commitNameEntry();
}

/// Everything a page prints, in one list, for the word checks.
[[nodiscard]] std::vector<std::string> printed(const render::CreationPage& page) {
    std::vector<std::string> out{page.instruction, page.readout, page.detailBadge,
                                 page.detailStatus, page.commitVerb, page.commitCost};
    for (const render::PanelTab& tab : page.tabs) {
        out.push_back(tab.name);
    }
    for (const render::CreationPageRow& row : page.rows) {
        out.push_back(row.label);
        out.push_back(row.value);
    }
    for (const render::PanelFact& fact : page.facts) {
        out.push_back(fact.label);
        out.push_back(fact.value);
    }
    for (const render::PanelLine& line : page.lines) {
        out.push_back(line.name);
        out.push_back(line.body);
    }
    for (const render::PanelBar& bar : page.bars) {
        out.push_back(bar.label);
        out.push_back(bar.value);
    }
    return out;
}

void mustReadClean(const render::CreationPage& page) {
    for (const std::string& text : printed(page)) {
        INFO(text);
        for (const char c : text) {
            render::Motif motif;
            if (render::motifForSentinel(c, motif)) {
                continue;
            }
            CHECK(render::isDrawableGlyph(c));
        }
        CHECK(text.find('_') == std::string::npos);
        // The lane's banned words: never Oblivion's on our screens.
        for (const char* banned : {"MAGICKA", "BIRTHSIGN", "PERSUADE", "RACE", "SEX", "GENDER",
                                   "HE/HIM", "SHE/HER", "PRONOUN", "LEVEL"}) {
            std::string upper = text;
            for (char& ch : upper) {
                if (ch >= 'a' && ch <= 'z') {
                    ch = static_cast<char>(ch - 'a' + 'A');
                }
            }
            CHECK(upper.find(banned) == std::string::npos);
        }
    }
}

}  // namespace

// ===========================================================================
// the door and the bar
// ===========================================================================

TEST_CASE("the door is MAKE YOUR OWN and the two quick starts, HESK and DEVIN") {
    const std::vector<render::OriginTemplate>& doors = render::originTemplates();
    REQUIRE(doors.size() == 3);
    CHECK(doors[0].id == "guided");
    CHECK(doors[1].id == "hesk");
    CHECK(doors[2].id == "devin");

    render::CreationFlow flow = guidedFlow();
    CHECK(flow.guided());
    CHECK(flow.step() == render::CreationStep::Name);
    CHECK(flow.guidedStage() == render::GuidedStage::Name);
    CHECK(flow.name().empty());  // MAKE YOUR OWN names nobody yet
}

TEST_CASE("the step bar walks both ways, clamps at the ends, and ESC on NAME is the door") {
    render::CreationFlow flow = guidedFlow();
    flow.stepBar(-1);
    CHECK(flow.step() == render::CreationStep::Name);  // clamps, no wrap
    flow.stepBar(1);
    CHECK(flow.step() == render::CreationStep::Homeland);
    flow.stepBar(1);
    CHECK(flow.step() == render::CreationStep::Omen);
    flow.stepBar(1);
    CHECK(flow.step() == render::CreationStep::Calling);
    flow.stepBar(1);
    CHECK(flow.step() == render::CreationStep::Review);
    flow.stepBar(1);
    CHECK(flow.step() == render::CreationStep::Review);
    flow.stepBar(-1);
    CHECK(flow.step() == render::CreationStep::Calling);
    flow.jumpToStage(render::GuidedStage::Name);
    flow.back();
    CHECK(flow.step() == render::CreationStep::Origin);
    // The quick starts have no bar.
    render::CreationFlow hesk(content::contentDir());
    hesk.setOriginCursor(1);
    hesk.chooseOrigin();
    CHECK_FALSE(hesk.guidedStage().has_value());
    hesk.stepBar(1);
    CHECK(hesk.step() == render::CreationStep::Customize);
}

TEST_CASE("every guided page wears the five-stage bar with the current stage lit") {
    render::CreationFlow flow = guidedFlow();
    for (int stage = 0; stage < render::kGuidedStageCount; ++stage) {
        flow.jumpToStage(static_cast<render::GuidedStage>(stage));
        const render::CreationPage page = flow.page();
        REQUIRE(page.tabs.size() == 5U);
        CHECK(page.tabs[0].name == "NAME");
        CHECK(page.tabs[4].name == "REVIEW");
        CHECK(page.currentTab == stage);
        CHECK(page.tabsClickable);
        mustReadClean(page);
    }
}

TEST_CASE("a click on a step-bar tab lands on that stage") {
    render::CreationFlow flow = guidedFlow();
    const render::CreationPage page = flow.page();
    constexpr int kW = 1280;
    constexpr int kH = 720;
    const render::CreationLayout layout = render::creationLayout(page, kW, kH);
    REQUIRE(layout.usable);
    bool found = false;
    for (int x = layout.interior.x; x < layout.interior.right() && !found; ++x) {
        const int y = layout.interior.y + layout.metric.cellH() / 2;
        const render::CreationHit hit = render::creationPageHitTest(page, kW, kH, x, y);
        if (hit.zone == render::CreationHit::Zone::Tab &&
            hit.index == static_cast<int>(render::GuidedStage::Omen)) {
            found = true;
        }
    }
    CHECK(found);
}

// ===========================================================================
// name, homeland, omen
// ===========================================================================

TEST_CASE("NAME: typed through the same field the quick starts use, LOOK cycles, NEXT moves on") {
    render::CreationFlow flow = guidedFlow();
    flow.chooseGuided();
    CHECK(flow.editingName());
    flow.typeNameChar('m');
    flow.typeNameChar('a');
    CHECK(flow.name() == "MA");
    // The bar does not move while a name is being typed: Q and E are letters.
    flow.moveGuidedCursor(1);
    CHECK(flow.guidedCursor() == 0);
    flow.commitNameEntry();
    CHECK_FALSE(flow.editingName());
    flow.setGuidedCursor(1);
    const int look = flow.appearanceIndex();
    flow.adjustGuided(1);
    CHECK(flow.appearanceIndex() != look);
    flow.setGuidedCursor(2);
    flow.chooseGuided();
    CHECK(flow.step() == render::CreationStep::Homeland);
}

TEST_CASE("HOMELAND and OMEN take the hovered row and move on, and remember it") {
    render::CreationFlow flow = guidedFlow();
    flow.jumpToStage(render::GuidedStage::Homeland);
    REQUIRE(flow.guidedRowCount() == 4);
    flow.setGuidedCursor(2);
    flow.chooseGuided();
    CHECK(flow.homelandId() == "reman");
    CHECK(flow.step() == render::CreationStep::Omen);
    flow.setGuidedCursor(2);
    flow.chooseGuided();
    CHECK(flow.omen() == sim::Omen::Almighty);
    CHECK(flow.step() == render::CreationStep::Calling);
    // Back to HOMELAND: the cursor stands on the one taken, which reads TAKEN.
    flow.jumpToStage(render::GuidedStage::Homeland);
    CHECK(flow.guidedCursor() == 2);
    CHECK(flow.page().rows[2].value == "TAKEN");
    CHECK(flow.page().detailStatus == "TAKEN");
}

TEST_CASE("the homeland and omen panes carry the trait and the gift in the game's own words") {
    render::CreationFlow flow = guidedFlow();
    flow.jumpToStage(render::GuidedStage::Homeland);
    flow.setGuidedCursor(1);
    render::CreationPage page = flow.page();
    CHECK(page.detailBadge == "MERCIA");
    bool trait = false;
    for (const render::PanelLine& line : page.lines) {
        trait = trait || line.name == "THE ARCHERS OF MERCIA";
    }
    CHECK(trait);
    flow.jumpToStage(render::GuidedStage::Omen);
    page = flow.page();
    CHECK(page.detailBadge == "THE ECLIPSE");
    bool gift = false;
    for (const render::PanelLine& line : page.lines) {
        gift = gift || line.name == "NOBODY TELLS";
    }
    CHECK(gift);
}

// ===========================================================================
// calling: the roster's two more rows, the builder
// ===========================================================================

TEST_CASE("CALLING is the roster plus ANSWER FOR YOURSELF and MAKE YOUR OWN") {
    render::CreationFlow flow = guidedFlow();
    flow.jumpToStage(render::GuidedStage::Calling);
    const int trades = static_cast<int>(flow.callings().callings().size());
    const render::CreationPage page = flow.page();
    REQUIRE(static_cast<int>(page.rows.size()) == trades + 2);
    CHECK(page.rows[static_cast<std::size_t>(trades)].label == "ANSWER FOR YOURSELF");
    CHECK(page.rows[static_cast<std::size_t>(trades + 1)].label == "MAKE YOUR OWN");
    // A preset goes straight to REVIEW.
    flow.setChoiceCursor(3);
    flow.chooseChoice();
    CHECK(flow.step() == render::CreationStep::Review);
    CHECK_FALSE(flow.chosenCallingId().empty());
    // The quiz, and a declined verdict lands back on the roster.
    flow.jumpToStage(render::GuidedStage::Calling);
    flow.setChoiceCursor(trades);
    flow.chooseChoice();
    CHECK(flow.step() == render::CreationStep::Quiz);
    CHECK(flow.guidedStage() == render::GuidedStage::Calling);
    // ESC at the front of the quiz is the roster, not the door.
    flow.back();
    CHECK(flow.step() == render::CreationStep::Calling);
}

TEST_CASE("the quiz's accepted verdict takes the calling and goes to REVIEW") {
    render::CreationFlow flow = guidedFlow();
    flow.jumpToStage(render::GuidedStage::Calling);
    flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()));
    flow.chooseChoice();
    while (!flow.quizVerdict().has_value()) {
        flow.chooseChoice();
    }
    flow.setChoiceCursor(0);
    flow.chooseChoice();
    CHECK(flow.step() == render::CreationStep::Review);
    CHECK_FALSE(flow.chosenCallingId().empty());
}

TEST_CASE("the custom builder validates live and TAKE IT goes where the fix is") {
    render::CreationFlow flow = guidedFlow();
    flow.jumpToStage(render::GuidedStage::Calling);
    flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()) + 1);
    flow.chooseChoice();
    REQUIRE(flow.step() == render::CreationStep::Custom);
    const int take = flow.guidedRowCount() - 1;

    // Nothing set: the instruction asks for a register and TAKE IT goes there.
    CHECK(flow.page().instruction == "PICK A REGISTER.");
    flow.setGuidedCursor(take);
    flow.chooseGuided();
    CHECK(flow.guidedCursor() == 0);
    CHECK(flow.step() == render::CreationStep::Custom);

    flow.setGuidedCursor(1);  // THE MUDLARK
    flow.chooseGuided();
    CHECK(flow.customCalling().specialisation() == sim::ChargenAxis::B);
    CHECK(flow.page().instruction == "FAVOUR TWO ATTRIBUTES.");
    flow.setGuidedCursor(3 + 1);  // AGILITY
    flow.chooseGuided();
    CHECK(flow.page().instruction == "FAVOUR ONE MORE ATTRIBUTE.");
    CHECK(flow.page().readout == "FAVOURED 1/2  MAJORS 0/7");
    flow.setGuidedCursor(take);
    flow.chooseGuided();
    CHECK(flow.guidedCursor() == 3);  // MIGHT, the first unfavoured
    flow.chooseGuided();
    // A third favoured is refused, and the verb says so first.
    flow.setGuidedCursor(3 + 2);
    CHECK(flow.page().commitVerb == "TWO ALREADY - DROP ONE");
    flow.chooseGuided();
    CHECK(flow.customCalling().favoured().size() == 2U);

    // Seven majors, the eighth refused.
    for (int row = 7; row < 7 + 8; ++row) {
        flow.setGuidedCursor(row);
        flow.chooseGuided();
    }
    CHECK(flow.customCalling().majors().size() == 7U);
    CHECK(flow.page().instruction == "READY. TAKE IT.");
    flow.setGuidedCursor(take);
    flow.chooseGuided();
    CHECK(flow.step() == render::CreationStep::Review);
    CHECK(flow.chosenCallingId().empty());
    CHECK_FALSE(flow.firstMissingStage() == render::GuidedStage::Calling);
}

TEST_CASE("the builder's pages read clean at every row") {
    render::CreationFlow flow = guidedFlow();
    flow.jumpToStage(render::GuidedStage::Calling);
    flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()) + 1);
    flow.chooseChoice();
    for (int row = 0; row < flow.guidedRowCount(); ++row) {
        flow.setGuidedCursor(row);
        mustReadClean(flow.page());
    }
}

// ===========================================================================
// review and the spec
// ===========================================================================

TEST_CASE("REVIEW names what is missing; BEGIN with a hole goes to the hole") {
    render::CreationFlow flow = guidedFlow();
    flow.jumpToStage(render::GuidedStage::Review);
    CHECK(flow.firstMissingStage() == render::GuidedStage::Name);
    CHECK(flow.page().readout == "4 TO GO");
    flow.setGuidedCursor(5);  // BEGIN
    CHECK(flow.page().commitVerb.find("NAME YOURSELF FIRST") != std::string::npos);
    flow.chooseGuided();
    CHECK(flow.step() == render::CreationStep::Name);
    CHECK(flow.editingName());
    CHECK_FALSE(flow.done());
    for (const char c : std::string_view("MARLE")) {
        flow.typeNameChar(c);
    }
    flow.commitNameEntry();
    flow.jumpToStage(render::GuidedStage::Review);
    CHECK(flow.guidedCursor() == 1);  // lands on the next hole, HOMELAND
    flow.chooseGuided();
    CHECK(flow.step() == render::CreationStep::Homeland);
}

TEST_CASE("REVIEW's rows are back-links to their stages") {
    render::CreationFlow flow = guidedFlow();
    const std::array<render::CreationStep, 4> where = {
        render::CreationStep::Name, render::CreationStep::Homeland, render::CreationStep::Omen,
        render::CreationStep::Calling};
    for (int row = 0; row < 4; ++row) {
        flow.jumpToStage(render::GuidedStage::Review);
        flow.setGuidedCursor(row);
        flow.chooseGuided();
        CHECK(flow.step() == where[static_cast<std::size_t>(row)]);
    }
}

TEST_CASE("a whole guided build confirms into a spec carrying homeland, omen and the calling") {
    render::CreationFlow flow = guidedFlow();
    typeName(flow, "MARLE");
    flow.jumpToStage(render::GuidedStage::Homeland);
    flow.setGuidedCursor(1);
    flow.chooseGuided();
    flow.setGuidedCursor(0);
    flow.chooseGuided();
    flow.setChoiceCursor(3);
    flow.chooseChoice();
    REQUIRE(flow.step() == render::CreationStep::Review);
    CHECK_FALSE(flow.firstMissingStage().has_value());
    CHECK(flow.guidedCursor() == 5);  // whole: the cursor waits on BEGIN
    CHECK(flow.page().readout == "READY");
    flow.chooseGuided();
    REQUIRE(flow.done());
    const render::CharacterBuildSpec& spec = flow.result();
    CHECK(spec.originId == "guided");
    CHECK(spec.name == "MARLE");
    REQUIRE(spec.homeland.has_value());
    CHECK(spec.homeland->id == "mercian");
    CHECK(spec.omen == sim::Omen::Eclipse);
    CHECK_FALSE(spec.custom.has_value());
    CHECK_FALSE(spec.chargen.picks().empty());
}

TEST_CASE("a custom build confirms with its seven starts and the favoured block") {
    render::CreationFlow flow = guidedFlow();
    typeName(flow, "ODO");
    flow.jumpToStage(render::GuidedStage::Homeland);
    flow.chooseGuided();
    flow.chooseGuided();
    flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()) + 1);
    flow.chooseChoice();
    for (const int row : {0, 3, 5, 7, 8, 9, 10, 11, 12, 13}) {
        flow.setGuidedCursor(row);
        flow.chooseGuided();
    }
    flow.setGuidedCursor(flow.guidedRowCount() - 1);
    flow.chooseGuided();
    REQUIRE(flow.step() == render::CreationStep::Review);
    flow.setGuidedCursor(5);
    flow.chooseGuided();
    REQUIRE(flow.done());
    const render::CharacterBuildSpec& spec = flow.result();
    REQUIRE(spec.custom.has_value());
    CHECK(spec.custom->starts.size() == 7U);
    for (const auto& [id, start] : spec.custom->starts) {
        CHECK(start == 25);  // seven HAND skills, the HAND register
    }
    CHECK(spec.custom->attributes.value(sim::AttributeId::Might) == sim::kAttributeBase + 12);
    CHECK(spec.custom->attributes.value(sim::AttributeId::Vigor) == sim::kAttributeBase + 12);
    CHECK(spec.chargen.picks().empty());
}

TEST_CASE("the quick starts confirm with no homeland, no omen, no custom sheet") {
    render::CreationFlow flow(content::contentDir());
    flow.setOriginCursor(1);  // HESK
    flow.chooseOrigin();
    REQUIRE(flow.confirm());
    CHECK(flow.result().originId == "hesk");
    CHECK_FALSE(flow.result().homeland.has_value());
    CHECK(flow.result().omen == sim::Omen::None);
    CHECK_FALSE(flow.result().custom.has_value());
}

TEST_CASE("YOUR PAST is optional, off REVIEW, and comes back to REVIEW") {
    render::CreationFlow flow = guidedFlow();
    flow.jumpToStage(render::GuidedStage::Review);
    flow.setGuidedCursor(4);
    flow.chooseGuided();
    REQUIRE(flow.step() == render::CreationStep::Background);
    CHECK(flow.guidedStage() == render::GuidedStage::Review);
    flow.back();  // off the first question: back to REVIEW
    CHECK(flow.step() == render::CreationStep::Review);
    flow.setGuidedCursor(4);
    flow.chooseGuided();
    while (flow.step() == render::CreationStep::Background) {
        flow.setChoiceCursor(0);
        flow.chooseChoice();
    }
    CHECK(flow.step() == render::CreationStep::Review);
    CHECK(flow.biographyDone());
}

// ===========================================================================
// the cache
// ===========================================================================

TEST_CASE("the cached page draws byte-for-byte what page() draws, at every step") {
    render::CreationFlow flow = guidedFlow();
    typeName(flow, "MARLE");
    const auto same = [&flow] {
        render::Framebuffer a(640, 360);
        render::Framebuffer b(640, 360);
        render::drawCreationPage(a, flow.page());
        render::drawCreationPage(b, flow.cachedPage());
        CHECK(a.pixels() == b.pixels());
    };
    for (int stage = 0; stage < render::kGuidedStageCount; ++stage) {
        flow.jumpToStage(static_cast<render::GuidedStage>(stage));
        same();
        flow.moveGuidedCursor(1);
        flow.moveChoiceCursor(1);
        same();
        flow.advance();
        same();
    }
}

TEST_CASE("60 FPS: a frame that holds still is drawn once, and any change draws again") {
    render::CreationFlow flow = guidedFlow();
    render::Framebuffer frame(640, 360);
    CHECK(render::drawCreationIfChanged(frame, flow));
    for (int i = 0; i < 30; ++i) {
        flow.advance();
        (void)render::drawCreationIfChanged(frame, flow);
    }
    // Settled: nothing moves, nothing is drawn, the pixels are the settled page.
    CHECK_FALSE(render::drawCreationIfChanged(frame, flow));
    render::Framebuffer fresh(640, 360);
    render::drawCreation(fresh, flow);
    CHECK(frame.pixels() == fresh.pixels());
    // A cursor move is a change.
    flow.moveGuidedCursor(1);
    CHECK(render::drawCreationIfChanged(frame, flow));
    CHECK_FALSE(render::drawCreationIfChanged(frame, flow));
    // So is a different target, and an invalidation.
    render::Framebuffer other(640, 360);
    CHECK(render::drawCreationIfChanged(other, flow));
    flow.invalidateDrawn();
    CHECK(render::drawCreationIfChanged(other, flow));
}

// ===========================================================================
// LAYOUT PASS (P15+, the round-4 player)
// ===========================================================================

TEST_CASE("the frame stands still across the five stages, and REVIEW's labels are whole") {
    // The player watched the frame shift between NAME, HOMELAND and REVIEW,
    // and read "HOMEL.." and "YOUR.." with half the page empty beside them.
    for (const auto& size : {std::array<int, 2>{1280, 720}, std::array<int, 2>{1920, 1080}}) {
        INFO("at ", size[0], "x", size[1]);
        render::CreationFlow flow = guidedFlow();
        flow.jumpToStage(render::GuidedStage::Name);
        const render::CreationLayout first = render::creationLayout(flow.page(), size[0], size[1]);
        REQUIRE(first.usable);
        for (int stage = 0; stage < render::kGuidedStageCount; ++stage) {
            flow.jumpToStage(static_cast<render::GuidedStage>(stage));
            const render::CreationPage page = flow.page();
            const render::CreationLayout layout = render::creationLayout(page, size[0], size[1]);
            INFO("stage ", stage);
            CHECK(layout.bounds.x == first.bounds.x);
            CHECK(layout.bounds.y == first.bounds.y);
            CHECK(layout.bounds.w == first.bounds.w);
            CHECK(layout.bounds.h == first.bounds.h);
            CHECK(layout.navBand.y == first.navBand.y);
        }
        flow.jumpToStage(render::GuidedStage::Review);
        const render::CreationPage review = flow.page();
        const render::CreationLayout layout = render::creationLayout(review, size[0], size[1]);
        const int cells = layout.metric.cellsIn(layout.listRect.w);
        for (const render::CreationPageRow& row : review.rows) {
            INFO(row.label, " / ", row.value);
            CHECK(static_cast<int>(row.key.size() + 1 + row.label.size() + 2 + row.value.size()) <=
                  cells);
        }
    }
}

TEST_CASE("PLAY2: every door boots the same opening -- the casebook stays up until the first step") {
    // One boot closed the opening casebook by itself, a few seconds after
    // BEGIN, with nothing pressed. Each door here gets the client's own new
    // game (opening page, the courier, the feel lessons, dawn) and its own
    // sheet through the client's own seam, then twenty quiet seconds: the
    // book is up the whole time, for all three. The first step puts it down
    // -- and only that.
    std::vector<render::CharacterBuildSpec> specs;
    {
        render::CreationFlow flow = guidedFlow();
        typeName(flow, "WREN");
        flow.jumpToStage(render::GuidedStage::Homeland);
        flow.setGuidedCursor(1);
        flow.chooseGuided();
        flow.setGuidedCursor(0);
        flow.chooseGuided();
        flow.setChoiceCursor(3);
        flow.chooseChoice();
        flow.chooseGuided();
        REQUIRE(flow.done());
        specs.push_back(flow.result());
    }
    for (const int door : {1, 2}) {  // HESK, DEVIN
        render::CreationFlow flow(content::contentDir());
        flow.setOriginCursor(door);
        flow.chooseOrigin();
        REQUIRE(flow.confirm());
        specs.push_back(flow.result());
    }
    for (const render::CharacterBuildSpec& spec : specs) {
        INFO("door ", spec.originId);
        render::SessionConfig cfg;
        cfg.contentDir = content::contentDir();
        cfg.width = 320;
        cfg.height = 180;
        cfg.openingPage = true;
        cfg.duelFeel = true;
        cfg.courier = true;
        cfg.grantStarterSpells = true;
        cfg.timeOfDay = 8 * 3600;
        render::Session session(cfg);
        render::onCharacterCreated(session, spec);
        session.setControls(render::ControlSettings{});
        session.setCharacterIdentity(spec.name, "OWN PATH");
        REQUIRE(session.casebookPageOpen());
        int downAt = -1;
        for (int s = 0; s < 20 * sim::kStepsPerSecond && downAt < 0; ++s) {
            session.step(sim::MoveInput{});
            if (!session.casebookPageOpen()) {
                downAt = s;
            }
        }
        CHECK(downAt == -1);
        CHECK(session.firstRun());
        sim::MoveInput walk;
        walk.forward = 1;
        session.step(walk);
        CHECK_FALSE(session.casebookPageOpen());
        CHECK_FALSE(session.firstRun());
    }
    CHECK(specs.size() == 3U);
}
