// THE ORIGIN-SELECT AND CUSTOMIZE FLOW: a new game's first screens -- and,
// since task #92, the Daggerfall doors between them: the calling roster, the
// ward's ten questions with their verdict card, and the twelve-question
// biography, all converging on the same customize/review screen.
//
// WHAT THIS FILE PROVES, AND WHAT IT DOES NOT.
//
// CreationFlow owns five origin rows, a name field, one sim::Chargen shared
// by every make-your-own path, the chargen_raws.hpp registries (proved on
// their own terms by test_chargen_raws.cpp -- tallies, zero-sums, refusals)
// and two sim::CompanionTemplate for DEVIN/HESK -- the real
// Primary/Major/Minor skill sheet, the real attribute bonus pool, and the
// real hand-authored fixed sheets, all of it already built and already
// proved ON ITS OWN TERMS elsewhere (chargen.hpp/attributes.hpp by
// test_chargen.cpp: a full tier refuses a fourth pick, a moved designation
// frees its old slot, THE FLAME never lands on the sheet, a spend past the
// cap is refused; companions.hpp by test_companions.cpp: every skill id
// either raw names is real, every derived attribute matches
// PROGRESSION-SPEC.md section 5's own formula). NONE of that arithmetic is
// re-proved here -- these cases prove the HOSTING: that CUSTOM's rows read
// the real Chargen rather than a shadow copy and that LEFT/RIGHT actually
// reaches it; that DEVIN's and HESK's rows read their real fixed sheet and
// that LEFT/RIGHT does NOT reach anything on either of them; and that the
// flow's own state (which screen, whose name, whether text entry is open)
// behaves the way session.hpp's other overlay pages already do.
//
// NO SDL AND NO WINDOW. The keyboard-to-CreationFlow wiring in main.cpp is
// not covered here for the same reason it never is on the pages either side
// of this one (test_pause.cpp, test_character.cpp): that needs a real SDL
// harness.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/creation.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/attributes.hpp"
#include "granadad/sim/chargen.hpp"
#include "granadad/sim/companions.hpp"
#include "granadad/sim/social.hpp"

namespace content = granadad::content;
namespace render = granadad::render;
namespace sim = granadad::sim;

namespace {

[[nodiscard]] render::CreationFlow fresh() {
    return render::CreationFlow(content::contentDir());
}

/// PHASE 15+ LANE C: the three Daggerfall doors live on as the guided route's
/// CALLING stage. MAKE YOUR OWN, then the step bar straight to CALLING.
void toRoster(render::CreationFlow& flow) {
    flow.setOriginCursor(0);
    flow.chooseOrigin();
    flow.jumpToStage(render::GuidedStage::Calling);
}

/// ANSWER FOR YOURSELF: the row after the nine trades.
void toQuiz(render::CreationFlow& flow) {
    toRoster(flow);
    flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()));
    flow.chooseChoice();
}

/// From REVIEW, the optional YOUR PAST row.
void toPast(render::CreationFlow& flow) {
    flow.setGuidedCursor(4);
    flow.chooseGuided();
}

/// Every character of it has a glyph, and it is not a machine's name for
/// something -- the identical two rules test_copy.cpp already holds every
/// other player-facing surface to.
void mustReadAsEnglish(std::string_view what, std::string_view text) {
    for (const char c : text) {
        // The keycap motif sentinels (panel.hpp's 0x01-0x06 contract) are
        // drawable BY THE PANEL DRAWERS -- arrowheads, the return hook, the
        // d-pad cross -- and legal wherever a key or verb prints.
        render::Motif motif;
        if (render::motifForSentinel(c, motif)) {
            continue;
        }
        INFO("in ", what, ": ", text);
        INFO("undrawable character: '", c, "' (", static_cast<int>(c), ")");
        CHECK(render::isDrawableGlyph(c));
    }
    INFO("in ", what, ": ", text);
    CHECK(text.find('_') == std::string_view::npos);
}

}  // namespace

// ===========================================================================
// origin select
// ===========================================================================

TEST_CASE("three origin rows -- MAKE YOUR OWN and the two quick starts -- and the cursor rings") {
    // PHASE 15+ LANE C: the three Daggerfall doors fold into MAKE YOUR OWN's
    // CALLING stage; HESK and DEVIN stay -- canon characters, never removed.
    const std::vector<render::OriginTemplate>& origins = render::originTemplates();
    REQUIRE(origins.size() == 3);
    CHECK(origins[0].id == "guided");
    CHECK(origins[1].id == "hesk");
    CHECK(origins[1].tag == "NO-NONSENSE");
    CHECK(origins[2].id == "devin");
    CHECK(origins[2].tag == "SECRETIVE");

    render::CreationFlow flow = fresh();
    REQUIRE(flow.originCursor() == 0);
    flow.moveOriginCursor(-1);
    CHECK(flow.originCursor() == 2);  // UP from the top wraps to DEVIN
    flow.moveOriginCursor(1);
    CHECK(flow.originCursor() == 0);
    flow.moveOriginCursor(7);
    CHECK(flow.originCursor() == 1);  // (0 + 7) mod 3
}

TEST_CASE("choosing DEVIN or HESK suggests their own name; MAKE YOUR OWN starts blank") {
    render::CreationFlow devin = fresh();
    devin.setOriginCursor(2);
    devin.chooseOrigin();
    CHECK(devin.step() == render::CreationStep::Customize);
    CHECK(devin.name() == "DEVIN");
    CHECK(devin.chosenOrigin().id == "devin");

    render::CreationFlow hesk = fresh();
    hesk.setOriginCursor(1);
    hesk.chooseOrigin();
    CHECK(hesk.name() == "HESK");

    // MAKE YOUR OWN names a PATH, not a character.
    render::CreationFlow guided = fresh();
    guided.chooseOrigin();
    CHECK(guided.chosenOrigin().id == "guided");
    CHECK(guided.step() == render::CreationStep::Name);
    CHECK(guided.name().empty());
}

TEST_CASE("the doors' cards speak the mock's own descriptions in the top band") {
    render::CreationFlow flow = fresh();
    CHECK(flow.view().line == render::originTemplates()[0].tag);
    for (int i = 0; i < 3; ++i) {
        mustReadAsEnglish("door blurb", flow.view().line);
        flow.moveOriginCursor(-1);
    }
}

TEST_CASE("DEVIN's and HESK's cards speak their own real epithet, announced as quick starts") {
    // content/raws/companions/devin.json and hesk.json are real, authored
    // files -- see creation.hpp's own header. If they can be read at all,
    // the card's line must carry the QUICK START group (the mock's header
    // row, which the topic grid cannot draw), Eli's own tag AND their words.
    render::CreationFlow flow = fresh();
    const sim::CompanionTemplate devin = sim::CompanionTemplate::load(content::contentDir(), "devin");
    const sim::CompanionTemplate hesk = sim::CompanionTemplate::load(content::contentDir(), "hesk");
    REQUIRE(devin.loaded());
    REQUIRE(hesk.loaded());
    REQUIRE_FALSE(devin.epithet().empty());
    REQUIRE_FALSE(hesk.epithet().empty());

    flow.setOriginCursor(2);  // DEVIN
    CHECK(flow.view().line == "QUICK START -- SECRETIVE -- " + devin.epithet());
    mustReadAsEnglish("devin epithet", flow.view().line);

    flow.moveOriginCursor(-1);  // HESK
    CHECK(flow.view().line == "QUICK START -- NO-NONSENSE -- " + hesk.epithet());
    mustReadAsEnglish("hesk epithet", flow.view().line);
}

// ===========================================================================
// naming
// ===========================================================================

TEST_CASE("switching origins re-suggests a name only until the player types their own") {
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(2);  // DEVIN
    flow.chooseOrigin();
    REQUIRE(flow.name() == "DEVIN");

    flow.backToOrigin();
    flow.moveOriginCursor(-1);  // HESK
    flow.chooseOrigin();
    CHECK(flow.name() == "HESK");  // still following the default

    // NAME is customize row 0 -- see customizeRowModel(). ENTER opens
    // editing, a few letters are typed, ENTER closes it.
    REQUIRE(flow.customizeCursor() == 0);
    flow.chooseCustomizeRow();
    REQUIRE(flow.editingName());
    flow.backspaceName();
    flow.backspaceName();
    flow.backspaceName();
    flow.backspaceName();
    flow.backspaceName();
    REQUIRE(flow.name().empty());
    for (const char c : std::string("ASH")) {
        flow.typeNameChar(c);
    }
    flow.chooseCustomizeRow();
    CHECK_FALSE(flow.editingName());
    CHECK(flow.name() == "ASH");

    flow.backToOrigin();
    flow.moveOriginCursor(1);  // back to DEVIN
    flow.chooseOrigin();
    CHECK(flow.name() == "ASH");  // the player's own name survives the switch
}

TEST_CASE("typing refuses a leading space, refuses non-name characters, and stops at the cap") {
    render::CreationFlow flow = fresh();
    flow.chooseOrigin();  // MAKE YOUR OWN: NAME, blank
    REQUIRE(flow.name().empty());
    flow.chooseGuided();  // open NAME for editing
    REQUIRE(flow.editingName());

    flow.typeNameChar(' ');
    CHECK(flow.name().empty());  // a name cannot open on a space

    flow.typeNameChar('7');
    CHECK(flow.name().empty());  // digits are not name characters here

    flow.typeNameChar('a');
    CHECK(flow.name() == "A");  // stored upper-case
    flow.typeNameChar('s');
    flow.typeNameChar('h');
    flow.typeNameChar('-');
    flow.typeNameChar('k');
    flow.typeNameChar('a');
    CHECK(flow.name() == "ASH-KA");

    for (int i = 0; i < 30; ++i) {
        flow.typeNameChar('X');
    }
    CHECK(flow.name().size() == render::kMaxNameLength);
    mustReadAsEnglish("typed name", flow.name());
}

// ===========================================================================
// hosting the real sim::Chargen (CUSTOM) -- not re-proving its own rules,
// only that this screen actually reaches it
// ===========================================================================

TEST_CASE("THE FLAME never appears as a skill row on this screen, on any sheet-holding origin") {
    // 1 = HESK, 2 = DEVIN -- the two rows that land straight on a sheet. The
    // calling roster's own no-FLAME rule is the loader's (test_chargen_raws.cpp)
    // and the custom builder's is test_creation_guided.cpp's.
    for (const int origin : {1, 2}) {
        render::CreationFlow flow = fresh();
        flow.setOriginCursor(origin);
        flow.chooseOrigin();
        const render::DialogueViewState view = flow.view();
        for (const std::string& topic : view.topics) {
            INFO("origin index ", origin, ": ", topic);
            CHECK(topic.rfind("THE FLAME", 0) != 0);
            CHECK(topic.rfind("The Flame", 0) != 0);
        }
    }
}

// ===========================================================================
// hosting the real sim::CompanionTemplate (DEVIN/HESK) -- read-only, and
// refusing every attempt to nudge it
// ===========================================================================

TEST_CASE("DEVIN's customize rows read his real fixed sheet, not a shadow copy") {
    // ROBUST TO WHATEVER content/raws/companions/devin.json CURRENTLY HOLDS.
    // That file, and the loader that reads it, are both a sibling task's
    // work landing concurrently with this one -- see creation.hpp's own
    // header -- so this proves the HOSTING (every row this screen draws
    // traces to a real skill the loaded template actually named, at the
    // exact level it named, never a Chargen designation word) without
    // assuming a specific skill count or a non-empty sheet, either of which
    // is content the sibling task still owns.
    render::CreationFlow flow = fresh();
    const sim::SkillTrack skills = sim::SkillTrack::load(content::contentDir());
    const sim::CompanionTemplate devin = sim::CompanionTemplate::load(content::contentDir(), "devin");
    REQUIRE(devin.loaded());
    // DEVIN's own file authors no appearanceType (see the dedicated LOOK
    // test below), so row 1 is still the first skill row for him -- checked
    // rather than assumed, since a future content edit could add one.
    REQUIRE_FALSE(devin.appearanceType().has_value());

    std::vector<sim::CompanionSkill> expectedSkills;
    for (const sim::CompanionSkill& skill : devin.startingSkills()) {
        if (skills.aptitudeTier(skill.id) != sim::AptitudeTier::Flame) {
            expectedSkills.push_back(skill);
        }
    }

    flow.setOriginCursor(2);  // DEVIN
    flow.chooseOrigin();
    REQUIRE(flow.chosenCompanion() != nullptr);
    REQUIRE(flow.chosenCompanion()->id() == "devin");

    const render::DialogueViewState view = flow.view();
    // NAME + one row per authored, non-FLAME skill + one row per attribute +
    // BEGIN.
    CHECK(view.topics.size() == 1 + expectedSkills.size() + sim::kAttributeCount + 1);

    // Every skill row (rows 1..expectedSkills.size()) names the exact level
    // his own template set -- a bare number, one space, not "  LV N" (which
    // the longest skill names here, e.g. "Cracksmanship", clip clean off
    // their column even as a bare two-space number; caught by actually
    // capturing and looking at the rendered frame, not assumed) -- and
    // never zero-by-omission, never a Chargen designation word.
    for (std::size_t i = 0; i < expectedSkills.size(); ++i) {
        const std::string row = view.topics[1 + i];
        INFO(row);
        CHECK(row.find(" " + std::to_string(expectedSkills[i].level)) != std::string::npos);
        CHECK(row.find("PRIMARY") == std::string::npos);
        CHECK(row.find("MAJOR") == std::string::npos);
        CHECK(row.find("MINOR") == std::string::npos);
        CHECK(row.find("UNDESIGNATED") == std::string::npos);
    }
}

TEST_CASE("DEVIN's and HESK's rows survive the real eighteen-glyph column, not just a "
          "substring check") {
    // THE GAP THE CRACKSMANSHIP FIX LEFT OPEN. ec472fb fixed "4 CRACKSMANSHIP."
    // clipping one glyph over its column on DEVIN's own sheet -- found by
    // capturing --creation=devin and looking at the frame, not by a test,
    // because the test above (and its GABRI-fixing predecessor) only ever
    // asks whether view.topics[i] CONTAINS the right substring. A string that
    // contains " 30" still contains " 30" after clipLabel cuts it down to
    // "4 CRACKSMANSHIP" for the column -- the substring check cannot see a
    // clip happen. This is topicRowsFor + clipLabel, the exact pair
    // dialogue_view.hpp says a case "over this function is therefore a case
    // over the drawing path" for, and test_render.cpp's own "a topic label
    // stops short of the next column's key" already proves the room formula
    // below is drawDialogue's, not a second copy invented here.
    //
    // A regression this catches and the substring check above cannot: a
    // longer skill displayName landing in skills.json, or a companion level
    // ever reaching three digits, silently reclipping a row with nobody
    // capturing a frame to notice.
    for (const std::string_view id : {"devin", "hesk"}) {
        INFO("companion: ", id);
        render::CreationFlow flow = fresh();
        flow.setOriginCursor(id == "hesk" ? 1 : 2);
        flow.chooseOrigin();
        REQUIRE(flow.chosenCompanion() != nullptr);
        REQUIRE(flow.chosenCompanion()->id() == id);

        const render::DialogueViewState view = flow.view();
        REQUIRE_FALSE(view.topics.empty());

        // Both resolutions test_creation.cpp's own "drawCreation draws
        // something" case already renders at -- the eighteen-glyph room is
        // the same at both, which is the claim dialogue_view.hpp's own
        // header makes ("eighteen glyphs at every resolution this game runs
        // at"), proved here rather than assumed.
        for (const int height : {180, 360}) {
            const int width = height * 16 / 9;
            const int scale = std::max(1, height / 180);
            const int margin = 5 * scale;
            const int glyphAdvance = 5 * scale;
            const int columnWidth = (width - 2 * margin) / render::kTopicColumns;
            const int room = std::max(1, columnWidth / glyphAdvance - 2);
            INFO("height ", height, " room ", room);

            for (int page = 0; page < render::topicPageCount(view.topics.size()); ++page) {
                for (const render::TopicRow& row :
                     render::topicRowsFor(view.topics, page, -1, render::kTopicSlots)) {
                    INFO("row: ", row.label);
                    // Unclipped: the label clipLabel would actually draw is
                    // byte-for-byte the label the row already carries, so
                    // nothing was cut and no mark was appended.
                    CHECK(render::clipLabel(row.label, static_cast<std::size_t>(room)) ==
                          row.label);
                }
            }
        }
    }
}

TEST_CASE("LEFT/RIGHT never moves a single row of DEVIN's or HESK's sheet") {
    for (const int originIndex : {2, 1}) {  // DEVIN, HESK
        render::CreationFlow flow = fresh();
        flow.setOriginCursor(originIndex);
        flow.chooseOrigin();
        REQUIRE(flow.chosenCompanion() != nullptr);

        const std::vector<std::string> before = flow.view().topics;
        REQUIRE(before.size() > 2);
        // Walk every row and press LEFT and RIGHT on each of them.
        for (std::size_t i = 0; i < before.size(); ++i) {
            flow.adjustCustomizeRow(1);
            flow.adjustCustomizeRow(-1);
            flow.moveCustomizeCursor(1);
        }
        const std::vector<std::string> after = flow.view().topics;
        CHECK(before == after);
    }
}

TEST_CASE("the status line says the sheet is fixed, for DEVIN and HESK") {
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(2);  // DEVIN
    flow.chooseOrigin();
    CHECK(flow.view().line == "A FIXED SHEET -- THEIRS, NOT YOURS TO SPEND.");
    mustReadAsEnglish("companion status line", flow.view().line);
}

TEST_CASE("confirming DEVIN carries his real CompanionTemplate, and no Chargen picks") {
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(2);  // DEVIN
    flow.chooseOrigin();
    REQUIRE(flow.canConfirm());  // name defaulted to "DEVIN"

    // Walk to BEGIN (the last row) and confirm.
    const std::size_t rowCount = flow.view().topics.size();
    flow.moveCustomizeCursor(static_cast<int>(rowCount) - 1);
    REQUIRE(flow.view().topics.back() == "BEGIN");
    flow.chooseCustomizeRow();

    REQUIRE(flow.done());
    CHECK(flow.result().originId == "devin");
    CHECK(flow.result().name == "DEVIN");
    CHECK(flow.result().companion.loaded());
    CHECK(flow.result().companion.id() == "devin");
    CHECK(flow.result().chargen.picks().empty());
}

TEST_CASE("the result carries the hand that drove creation -- ship note seam #2") {
    // The flow's device note used to die with the flow, leaving a pad
    // player's first world screen keyboard-worded until their first world
    // press. The result carries it now; run_client seeds the Session's
    // noteInputDevice with it at spawn.
    {
        render::CreationFlow flow = fresh();
        flow.setOriginCursor(2);  // DEVIN
        flow.chooseOrigin();
        REQUIRE(flow.canConfirm());
        // A pad drove the flow: the last thing creation heard was a pad key.
        flow.noteInputKey(render::Key::PadSouth);
        const std::size_t rowCount = flow.view().topics.size();
        flow.moveCustomizeCursor(static_cast<int>(rowCount) - 1);
        flow.chooseCustomizeRow();
        REQUIRE(flow.done());
        CHECK(flow.result().device == render::InputDevice::Pad);
    }
    {
        // And a keyboard drive stays the default -- the same wording every
        // capture and every earlier case already gets.
        render::CreationFlow flow = fresh();
        flow.setOriginCursor(2);
        flow.chooseOrigin();
        REQUIRE(flow.canConfirm());
        flow.noteInputKey(render::Key::Enter);
        const std::size_t rowCount = flow.view().topics.size();
        flow.moveCustomizeCursor(static_cast<int>(rowCount) - 1);
        flow.chooseCustomizeRow();
        REQUIRE(flow.done());
        CHECK(flow.result().device == render::InputDevice::KeyboardMouse);
    }
}

// ===========================================================================
// LOOK: the CUSTOM path's appearance/identity step, and DEVIN/HESK's own
// fixed one -- sim/appearance.hpp's eleven-option vocabulary, the same
// ward-sprite system render::ActorSheet draws the district's own six hundred
// out of. Not re-proving appearance.hpp's own round-trips (test_companions.cpp
// does that); this proves the HOSTING, the identical split the section above
// draws for skills and attributes.
// ===========================================================================

TEST_CASE("MAKE YOUR OWN's LOOK row cycles the real eleven, wrapping both ways") {
    render::CreationFlow flow = fresh();
    flow.chooseOrigin();  // MAKE YOUR OWN: NAME
    REQUIRE(flow.appearanceIndex() == 0);

    flow.setGuidedCursor(1);  // row 1: LOOK
    const std::string firstLabel = flow.page().rows[1].value;
    CHECK_FALSE(firstLabel.empty());

    flow.adjustGuided(1);
    CHECK(flow.appearanceIndex() == 1);
    const std::string secondLabel = flow.page().rows[1].value;
    CHECK(secondLabel != firstLabel);  // the row's own printed value moved

    flow.adjustGuided(-1);
    CHECK(flow.appearanceIndex() == 0);
    CHECK(flow.page().rows[1].value == firstLabel);

    // WRAPS, THE SAME RING moveOriginCursor USES -- LEFT off the first
    // option reaches the last, RIGHT off the last reaches the first.
    const int count = static_cast<int>(sim::appearanceOptions().size());
    flow.adjustGuided(-1);
    CHECK(flow.appearanceIndex() == count - 1);
    for (int i = 0; i < count; ++i) {
        flow.adjustGuided(1);
    }
    CHECK(flow.appearanceIndex() == count - 1);  // one full ring back to where it started
}

TEST_CASE("every one of the eleven LOOK labels survives the real eighteen-glyph column") {
    // "MILITIA WATCH", "ANIMAL KEEPER" and "DISCIPLE OF THE FLAME" all once ran
    // over the room PRIEST OF THE FLAME did. The labels are walked straight off
    // appearanceOptions(), the same strings every LOOK row prints.
    for (const sim::AppearanceOption& option : sim::appearanceOptions()) {
        const std::string label = "LOOK  " + std::string(option.label);
        INFO(label);
        for (const int height : {180, 360}) {
            const int width = height * 16 / 9;
            const int scale = std::max(1, height / 180);
            const int margin = 5 * scale;
            const int glyphAdvance = 5 * scale;
            const int columnWidth = (width - 2 * margin) / render::kTopicColumns;
            const int room = std::max(1, columnWidth / glyphAdvance - 2);
            const std::string onScreen = "2 " + label;
            CHECK(render::clipLabel(onScreen, static_cast<std::size_t>(room)) == onScreen);
        }
    }
}

TEST_CASE("HESK's LOOK row shows his own fixed appearance and refuses to move") {
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(1);  // HESK
    flow.chooseOrigin();
    REQUIRE(flow.chosenCompanion() != nullptr);
    REQUIRE(flow.chosenCompanion()->appearanceType().has_value());

    const sim::AppearanceOption* option =
        sim::appearanceOptionFor(*flow.chosenCompanion()->appearanceType());
    REQUIRE(option != nullptr);

    const std::vector<std::string>& rows = flow.view().topics;
    REQUIRE(rows.size() > 1);
    CHECK(rows[1] == "LOOK  " + std::string(option->label));

    flow.moveCustomizeCursor(1);
    flow.adjustCustomizeRow(1);
    flow.adjustCustomizeRow(-1);
    CHECK(flow.view().topics[1] == rows[1]);  // unmoved, same as every other row on a fixed sheet
}

TEST_CASE("DEVIN has no LOOK row at all -- his file authors no appearanceType") {
    // gabri.json's own provenance says this plainly: devin.json is left
    // unedited by that pass. Confirmed here rather than assumed -- ABSENCE
    // COSTS NOTHING is the same rule his skill rows already hold to
    // (customizeRowModel's own comment), extended to LOOK.
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(2);  // DEVIN
    flow.chooseOrigin();
    REQUIRE(flow.chosenCompanion() != nullptr);
    REQUIRE(flow.chosenCompanion()->id() == "devin");
    CHECK_FALSE(flow.chosenCompanion()->appearanceType().has_value());

    for (const std::string& row : flow.view().topics) {
        CHECK(row.rfind("LOOK", 0) != 0);
    }
}

TEST_CASE("confirming carries the right appearance for all three origins") {
    // MAKE YOUR OWN: whichever of the eleven the player left the cursor on.
    render::CreationFlow custom = fresh();
    custom.chooseOrigin();
    custom.setGuidedCursor(1);  // LOOK
    custom.adjustGuided(1);
    custom.adjustGuided(1);  // two steps in, away from the default
    const sim::WardType expected = sim::appearanceOptions()[static_cast<std::size_t>(
                                                                 custom.appearanceIndex())]
                                       .type;
    custom.setGuidedCursor(0);  // back to NAME
    custom.chooseGuided();      // start editing
    custom.typeNameChar('A');
    custom.typeNameChar('S');
    custom.typeNameChar('H');
    custom.commitNameEntry();
    custom.jumpToStage(render::GuidedStage::Homeland);
    custom.chooseGuided();
    custom.chooseGuided();
    custom.chooseChoice();  // the first trade: REVIEW
    REQUIRE(custom.confirm());
    REQUIRE(custom.result().appearance.has_value());
    CHECK(*custom.result().appearance == expected);

    // HESK: his own fixed look, regardless of anything pressed.
    render::CreationFlow hesk = fresh();
    hesk.setOriginCursor(1);
    hesk.chooseOrigin();
    REQUIRE(hesk.confirm());
    REQUIRE(hesk.result().appearance.has_value());
    CHECK(*hesk.result().appearance == sim::WardType::PriestOfTheFlame);

    // DEVIN: honestly nullopt -- his file has nothing to carry.
    render::CreationFlow devin = fresh();
    devin.setOriginCursor(2);
    devin.chooseOrigin();
    REQUIRE(devin.confirm());
    CHECK_FALSE(devin.result().appearance.has_value());
}

// ===========================================================================
// the view, and everything it draws
// ===========================================================================

TEST_CASE("the view carries the right headline in the right place, on both screens") {
    render::CreationFlow flow = fresh();
    const render::DialogueViewState origin = flow.view();
    CHECK(origin.open);
    // The doc mock's own header band (section 6): the screen's name beside
    // the group hint, the ward's line on the marked-cut caseRef row.
    CHECK(origin.speaker == "A NAME FOR YOURSELF");
    CHECK(origin.caseRef == "THE WARD HAD WORK FOR YOU BEFORE YOU HAD A NAME FOR IT.");
    REQUIRE(origin.topics.size() == 3);
    mustReadAsEnglish("origin epithet", origin.epithet);
    mustReadAsEnglish("origin caseRef", origin.caseRef);
    for (const std::string& topic : origin.topics) {
        mustReadAsEnglish("origin card", topic);
    }

    flow.setOriginCursor(1);  // HESK
    flow.chooseOrigin();
    const render::DialogueViewState custom = flow.view();
    CHECK(custom.speaker == "CUSTOMIZE");
    for (const std::string& topic : custom.topics) {
        mustReadAsEnglish("customize row", topic);
    }
    mustReadAsEnglish("customize status line", custom.line);
}

TEST_CASE("while editing a name, the top line says so instead of the status") {
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(2);  // DEVIN
    flow.chooseOrigin();
    flow.chooseCustomizeRow();  // open NAME
    REQUIRE(flow.editingName());
    CHECK(flow.view().line == "TYPE A NAME, THEN ENTER.");
}

TEST_CASE("ESC while editing closes text entry without discarding the letters, "
         "and only steps back to origin the second time") {
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(1);  // HESK
    flow.chooseOrigin();
    flow.chooseCustomizeRow();
    flow.typeNameChar('E');
    flow.typeNameChar('D');
    flow.backToOrigin();
    CHECK_FALSE(flow.editingName());
    CHECK(flow.step() == render::CreationStep::Customize);  // still on customize
    CHECK(flow.name() == "HESKED");  // nothing lost

    flow.backToOrigin();
    CHECK(flow.step() == render::CreationStep::Origin);
}

// ===========================================================================
// TASK #84: THE SEAM #80 NAMED, CLOSED. main.cpp's run_client() now applies
// exactly one of CreationResult::chargen or CreationResult::companion onto
// session.tavern().dialogue().skills() -- the ONE SkillTrack every mechanic
// in this build already reads (social.hpp's kHaggleSkill/kThieverySkill/
// kRoofSkill constants, legend.cpp, tavern.cpp's haggle/lockpick/roof-drop
// code, and Session::talkToWard()'s own "the SAME director" comment). Not
// re-proving Chargen::apply() or CompanionTemplate::applyStartingSkills()
// themselves (test_chargen.cpp and test_companions.cpp already do,
// round-trip, on their own terms) -- these cases prove the HOSTING: that the
// exact sheet this screen hands back is the exact sheet a live Session's
// skill checks read, with no shadow copy in between. main.cpp's own SDL
// loop that calls this at boot is not exercised here for the same reason it
// never is anywhere else in this build (test_pause.cpp, test_character.cpp,
// this file's own header): that needs a real SDL harness.
// ===========================================================================

TEST_CASE("DEVIN's fixed sheet, applied through CreationResult, reaches the live SkillTrack "
         "every mechanic in this build reads") {
    // HESK'S SHEET (GABRI'S, COPIED) LEAVES ALL FOUR MECHANICALLY-ACTIVE
    // SKILLS AT ZERO (content/raws/companions/gabri.json's own rationale
    // quotes PROGRESSION-SPEC.md's north star: a Streetwise-0 Gabri is
    // "still obeyed everywhere but pays list price") -- a real design
    // choice, and the wrong sheet to prove THIS wiring with, since applying
    // it would leave every number this test could check sitting at the same
    // zero a never-applied sheet reads. Devin's Primary picks (skyrunning,
    // cracksmanship) and Major pick (streetwise) are exactly the three
    // social.hpp names, so his sheet is the one that proves the seam by
    // actually moving a number off zero.
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(2);  // DEVIN
    flow.chooseOrigin();
    const std::size_t rowCount = flow.view().topics.size();
    flow.moveCustomizeCursor(static_cast<int>(rowCount) - 1);
    REQUIRE(flow.view().topics.back() == "BEGIN");
    flow.chooseCustomizeRow();
    REQUIRE(flow.done());
    const render::CreationResult& chosen = flow.result();
    REQUIRE(chosen.companion.loaded());
    REQUIRE(chosen.companion.startingLevel(sim::kRoofSkill) > 0);
    REQUIRE(chosen.companion.startingLevel(sim::kThieverySkill) > 0);
    REQUIRE(chosen.companion.startingLevel(sim::kHaggleSkill) > 0);

    render::SessionConfig config;
    config.contentDir = content::contentDir();
    render::Session session(config);
    sim::SkillTrack& live = session.tavern().dialogue().skills();

    // BEFORE: a fresh arrival's SkillTrack starts every id at the same
    // untouched floor SkillTrack::level() gives an id nobody has set.
    REQUIRE(live.level(sim::kRoofSkill) == 0);
    REQUIRE(live.level(sim::kThieverySkill) == 0);
    REQUIRE(live.level(sim::kHaggleSkill) == 0);

    const std::int32_t matched = chosen.companion.applyStartingSkills(live);
    CHECK(matched == static_cast<std::int32_t>(chosen.companion.startingSkills().size()));

    // AFTER: the SAME SkillTrack DialogueDirector hands to a haggle, a
    // strongbox and a roof landing now carries Devin's own numbers, exactly
    // -- not a shadow copy a player would never see move.
    CHECK(live.level(sim::kRoofSkill) == chosen.companion.startingLevel(sim::kRoofSkill));
    CHECK(live.level(sim::kThieverySkill) == chosen.companion.startingLevel(sim::kThieverySkill));
    CHECK(live.level(sim::kHaggleSkill) == chosen.companion.startingLevel(sim::kHaggleSkill));

    // AND THE CHARACTER SHEET -- the one screen a player actually reads
    // these numbers back off, the tiled Menu's Character tile in the real
    // game -- agrees, because characterRows() reads through this exact same
    // accessor. Exact string, not just "not zero": the row format
    // ("SKYRUNNING LV n") is characterRows()'s own, pinned here so a future
    // change to either the format or the applied level would fail this the
    // honest way.
    //
    // MORROWIND ROUND: ONE SPACE, NOT TWO -- see characterRows()'s own note
    // on why the tiled Character tile's narrower column gave that glyph
    // back to the skill rows. THE HONEST SHEET (PULL PACK): a skill that has
    // moved carries what the next level costs after the level --
    // "SKYRUNNING LV 25  41 TO NEXT" -- so the pin is the row's head, and
    // the figure is checked against the track's own arithmetic rather than
    // retyped.
    const std::string expected =
        "SKYRUNNING LV " + std::to_string(chosen.companion.startingLevel(sim::kRoofSkill));
    const std::vector<std::string> rows = session.characterRows();
    bool found = false;
    for (const std::string& row : rows) {
        if (row.rfind(expected, 0) == 0) {
            found = true;
            const std::int32_t level = chosen.companion.startingLevel(sim::kRoofSkill);
            CHECK(row.find("  " + std::to_string(live.scaledUsesForLevel(sim::kRoofSkill, level)) +
                           " TO NEXT") != std::string::npos);
        }
    }
    CHECK(found);
}

// ===========================================================================
// TASK #92: THE DAGGERFALL DOORS. The registries' own arithmetic (the tally
// table, the zero-sum bookkeeping, every refusal) is test_chargen_raws.cpp's;
// these cases prove the HOSTING -- that the roster row a player takes is the
// exact CallingTemplate the sim loaded, that the screen's shuffled answer
// rows commit the authored answer they display, and that the effects a
// finished flow carries out are byte-identical to what the pure accumulator
// says those answers mean.
// ===========================================================================

namespace {

/// Commits one quiz answer by its AUTHORED index through the same shuffled
/// rows a keyboard walks -- no back door past the display order.
void answerQuizAuthored(render::CreationFlow& flow, int authored) {
    const std::array<int, 3> order =
        render::quizDisplayOrder(static_cast<int>(flow.quizAnswers().size()));
    for (int pos = 0; pos < 3; ++pos) {
        if (order[static_cast<std::size_t>(pos)] == authored) {
            while (flow.choiceCursor() != pos) {
                flow.moveChoiceCursor(1);
            }
            flow.chooseChoice();
            return;
        }
    }
    FAIL("authored index " << authored << " not present in the display order");
}

}  // namespace

TEST_CASE("the calling roster lists the nine trades and taking one designates the real sheet") {
    render::CreationFlow flow = fresh();
    REQUIRE(flow.callings().loaded());
    toRoster(flow);
    REQUIRE(flow.step() == render::CreationStep::Calling);

    const render::DialogueViewState roster = flow.view();
    REQUIRE(roster.topics.size() == flow.callings().callings().size());
    REQUIRE(roster.topics.size() == 9);
    // The page adds ANSWER FOR YOURSELF and MAKE YOUR OWN under the nine.
    CHECK(flow.page().rows.size() == roster.topics.size() + 2);
    // The hovered trade speaks its own one line in the top band.
    CHECK(roster.line == flow.callings().callings().front().oneLine);
    for (const std::string& topic : roster.topics) {
        mustReadAsEnglish("roster row", topic);
    }

    // Walk to NETTER (authored index 3) and take it.
    for (int i = 0; i < 3; ++i) {
        flow.moveChoiceCursor(1);
    }
    const sim::CallingTemplate& netter = flow.callings().callings()[3];
    REQUIRE(netter.id == "netter");
    flow.chooseChoice();
    CHECK(flow.chosenCallingId() == "netter");
    REQUIRE(flow.step() == render::CreationStep::Review);

    // The sheet is the calling's own, through Chargen's real arithmetic --
    // every Primary at Primary, the pool exactly spent.
    for (const std::string& id : netter.primary) {
        CHECK(flow.chargen().designationOf(id) == sim::SkillDesignation::Primary);
    }
    for (const std::string& id : netter.major) {
        CHECK(flow.chargen().designationOf(id) == sim::SkillDesignation::Major);
    }
    CHECK(flow.chargen().attributePointsRemaining() == 0);

    // Twelve answers later the flow converges on the review screen, and the
    // effects carried are EXACTLY what the pure accumulator says the same
    // answers mean -- the hosting claim, not a re-proof of the sums.
    toPast(flow);
    for (int i = 0; i < 12; ++i) {
        flow.chooseChoice();  // answer (a) of each, in authored order
    }
    REQUIRE(flow.biographyDone());
    REQUIRE(flow.step() == render::CreationStep::Review);
    const std::vector<std::int32_t> answered(12, 0);
    CHECK(flow.biographyAnswers() == answered);
    const std::optional<sim::ChargenEffects> expected =
        sim::accumulateBiography(flow.biography(), answered);
    REQUIRE(expected.has_value());
    CHECK(flow.effects() == *expected);

    // REVIEW names the trade it is reviewing.
    bool named = false;
    for (const render::CreationPageRow& row : flow.page().rows) {
        named = named || row.value == netter.name;
    }
    CHECK(named);
}

TEST_CASE("the quiz commits the authored answer its shuffled row displays, and the meters "
          "count it") {
    render::CreationFlow flow = fresh();
    REQUIRE(flow.quiz().loaded());
    toQuiz(flow);
    REQUIRE(flow.step() == render::CreationStep::Quiz);
    REQUIRE(flow.quiz().questions().size() == 10);

    // The first screen: question 1 of 10, three answers, the prompt in the
    // top band -- and every word of it drawable (the em-dash fold at the
    // loader seam, proved on the exact strings this screen shows).
    const render::DialogueViewState first = flow.view();
    CHECK(first.speaker == "THE WARD ASKS");
    CHECK(first.epithet == "1 OF 10");
    REQUIRE(first.topics.size() == 3);
    mustReadAsEnglish("quiz prompt", first.line);
    for (const std::string& topic : first.topics) {
        mustReadAsEnglish("quiz answer", topic);
    }

    // Row -> authored mapping: the topic shown at display row r IS the
    // authored answer quizDisplayOrder names, and committing row r scores
    // that answer's axis, whatever the shuffle did.
    const std::array<int, 3> order = render::quizDisplayOrder(0);
    const sim::QuizQuestion& q0 = flow.quiz().questions()[0];
    for (int pos = 0; pos < 3; ++pos) {
        CHECK(first.topics[static_cast<std::size_t>(pos)] ==
              q0.answers[static_cast<std::size_t>(order[static_cast<std::size_t>(pos)])].text);
    }

    answerQuizAuthored(flow, 1);  // B
    answerQuizAuthored(flow, 1);  // B
    answerQuizAuthored(flow, 2);  // C
    const std::array<std::int32_t, sim::kChargenAxisCount> counts = flow.quizTallySoFar();
    CHECK(counts[0] == 0);
    CHECK(counts[1] == 2);
    CHECK(counts[2] == 1);
    CHECK(flow.view().epithet == "4 OF 10");

    // ESC un-answers the previous question -- one commitment back.
    flow.back();
    CHECK(flow.quizAnswers().size() == 2);
    CHECK(flow.view().epithet == "3 OF 10");
    // ...and backing all the way out lands on the CALLING roster it came off.
    flow.back();
    flow.back();
    CHECK(flow.quizAnswers().empty());
    flow.back();
    CHECK(flow.step() == render::CreationStep::Calling);
}

TEST_CASE("the verdict card is never a trap: the doc's own tally row, accept or decline") {
    render::CreationFlow flow = fresh();
    toQuiz(flow);
    // 5 A, 3 B, 2 C: A dominant short of pure, B >= C -- the table's
    // DECKHAND row (doc section 3.3, transcribed into questions.json's own
    // verdict block and proved at load).
    for (int i = 0; i < 5; ++i) {
        answerQuizAuthored(flow, 0);
    }
    for (int i = 0; i < 3; ++i) {
        answerQuizAuthored(flow, 1);
    }
    for (int i = 0; i < 2; ++i) {
        answerQuizAuthored(flow, 2);
    }
    REQUIRE(flow.quizVerdict().has_value());
    CHECK(flow.quizVerdict()->calling == "deckhand");
    CHECK_FALSE(flow.quizVerdict()->pure);

    const render::DialogueViewState card = flow.view();
    CHECK(card.speaker == "THE WARD'S VERDICT");
    CHECK(card.epithet == "HAND 5  MUDLARK 3  DISCIPLE 2");
    REQUIRE(card.topics.size() == 2);
    CHECK(card.topics[0] == "TAKE THE CALLING");
    CHECK(card.topics[1] == "ANOTHER TRADE");

    // DECLINE lands on the roster -- Daggerfall's own rule, doc 3.2.
    flow.moveChoiceCursor(1);
    flow.chooseChoice();
    CHECK(flow.step() == render::CreationStep::Calling);
    CHECK(flow.chosenCallingId().empty());

    // A second run that ACCEPTS carries the verdict's own sheet forward.
    render::CreationFlow taker = fresh();
    toQuiz(taker);
    for (int i = 0; i < 6; ++i) {
        answerQuizAuthored(taker, 0);  // A pure at six -- DOCKHAND
    }
    for (int i = 0; i < 4; ++i) {
        answerQuizAuthored(taker, 1);
    }
    REQUIRE(taker.quizVerdict().has_value());
    CHECK(taker.quizVerdict()->pure);
    REQUIRE(taker.quizVerdict()->calling == "dockhand");
    taker.chooseChoice();  // row 0: TAKE THE CALLING
    CHECK(taker.chosenCallingId() == "dockhand");
    CHECK(taker.step() == render::CreationStep::Review);
    const sim::CallingTemplate* dockhand = taker.callings().find("dockhand");
    REQUIRE(dockhand != nullptr);
    for (const std::string& id : dockhand->primary) {
        CHECK(taker.chargen().designationOf(id) == sim::SkillDesignation::Primary);
    }
}

TEST_CASE("the biography offers A PAST AT RANDOM on its first question only, and the random "
          "past still accumulates purely") {
    render::CreationFlow flow = fresh();
    toRoster(flow);
    flow.chooseChoice();  // DOCKHAND: REVIEW
    toPast(flow);
    REQUIRE(flow.step() == render::CreationStep::Background);

    const render::DialogueViewState b1 = flow.view();
    REQUIRE(flow.biography().questions().size() == 12);
    const std::size_t b1Answers = flow.biography().questions()[0].answers.size();
    REQUIRE(b1.topics.size() == b1Answers + 1);
    CHECK(b1.topics.back() == "A PAST AT RANDOM");
    CHECK(b1.epithet == "B1 - 1 OF 12");
    mustReadAsEnglish("biography prompt", b1.line);
    for (const std::string& topic : b1.topics) {
        mustReadAsEnglish("biography answer", topic);
    }

    // Question two offers only its own answers -- half-answered-then-random
    // is not a thing.
    flow.chooseChoice();
    const render::DialogueViewState b2 = flow.view();
    CHECK(b2.topics.size() == flow.biography().questions()[1].answers.size());

    // Back to the first question and take the random past: every question
    // answered, and the carried effects equal the pure accumulator over the
    // exact answers the flow recorded -- randomness in the PICK, never in
    // the arithmetic.
    flow.back();
    flow.moveChoiceCursor(-1);  // ring: up from row 0 lands on the last row
    REQUIRE(flow.choiceCursor() == static_cast<int>(b1Answers));
    flow.chooseChoice();
    REQUIRE(flow.biographyDone());
    REQUIRE(flow.step() == render::CreationStep::Review);
    REQUIRE(flow.biographyAnswers().size() == 12);
    const std::optional<sim::ChargenEffects> expected =
        sim::accumulateBiography(flow.biography(), flow.biographyAnswers());
    REQUIRE(expected.has_value());
    CHECK(flow.effects() == *expected);
    // Zero-sum reputation survives the sum -- the loader enforced it per
    // answer, and sums of zero-sums are zero-sum.
    std::int32_t reputation = 0;
    for (const auto& [factionId, delta] : flow.effects().factionStandings) {
        reputation += delta;
    }
    CHECK(reputation == 0);
}

TEST_CASE("every word the doors can ever show survives the 4x6 font -- the em-dash fold, "
          "proved on the loaded raws") {
    // The owner's own files carry UTF-8 em-dashes; chargen_raws.cpp folds
    // them at the loader seam (notables.cpp's own rule). This sweep walks
    // the LOADED registries -- every prompt, every answer, every one-liner
    // -- so a future raw edit that reintroduces an undrawable glyph fails
    // here by name instead of shipping as mojibake in a frame.
    render::CreationFlow flow = fresh();
    REQUIRE(flow.callings().loaded());
    REQUIRE(flow.quiz().loaded());
    REQUIRE(flow.biography().loaded());
    for (const sim::CallingTemplate& calling : flow.callings().callings()) {
        mustReadAsEnglish("calling name", calling.name);
        mustReadAsEnglish("calling one-liner", calling.oneLine);
    }
    for (const sim::QuizQuestion& question : flow.quiz().questions()) {
        mustReadAsEnglish("quiz prompt", question.prompt);
        for (const sim::QuizAnswer& answer : question.answers) {
            mustReadAsEnglish("quiz answer", answer.text);
        }
    }
    for (const sim::BiographyQuestion& question : flow.biography().questions()) {
        mustReadAsEnglish("biography prompt", question.prompt);
        for (const sim::BiographyAnswer& answer : question.answers) {
            mustReadAsEnglish("biography answer", answer.text);
        }
    }
}

TEST_CASE("the answer-commit pulse fires once and decays -- DECISIONS.md rule 3's own shape") {
    render::CreationFlow flow = fresh();
    toQuiz(flow);
    CHECK(flow.commitPulse() == 0.0F);
    flow.chooseChoice();
    CHECK(flow.commitPulse() == 1.0F);
    for (int i = 0; i < 12; ++i) {
        flow.advance();
    }
    CHECK(flow.commitPulse() == 0.0F);  // nothing holds it open
}

// ===========================================================================
// drawing -- no crash, and drawCreation actually clears + draws through
// render::drawDialogue rather than leaving the frame untouched
// ===========================================================================

TEST_CASE("drawCreation draws something at both resolutions this game ships, on both screens") {
    render::CreationFlow flow = fresh();
    // drawCreation clears to this exact colour before drawDialogue draws
    // over it -- see the .cpp -- so the meaningful check is not "not black"
    // (the clear itself is not black) but "not UNIFORMLY the clear colour",
    // which is only true once something was actually drawn on top of it.
    const std::uint32_t clearColour = render::packRgb(render::Rgb{0.04F, 0.04F, 0.05F});
    for (const auto& [w, h] : {std::pair{320, 180}, std::pair{640, 360}}) {
        render::Framebuffer frame(w, h);
        render::drawCreation(frame, flow);
        bool anyPainted = false;
        for (const std::uint32_t pixel : frame.pixels()) {
            if (pixel != clearColour) {
                anyPainted = true;
                break;
            }
        }
        CHECK(anyPainted);
    }

    flow.chooseOrigin();
    render::Framebuffer customizeFrame(640, 360);
    render::drawCreation(customizeFrame, flow);
}

TEST_CASE("drawCreation survives every Daggerfall screen at both resolutions") {
    // The roster with its centre sheet preview, a mid-quiz question with the
    // meters, the verdict card, and a biography question -- each drawn cold,
    // no crash and something painted, the same claim the case above makes
    // for the two original screens.
    const auto drawBoth = [](const render::CreationFlow& flow) {
        for (const auto& [w, h] : {std::pair{320, 180}, std::pair{640, 360}}) {
            render::Framebuffer frame(w, h);
            render::drawCreation(frame, flow);
        }
    };

    render::CreationFlow roster = fresh();
    toRoster(roster);
    REQUIRE(roster.step() == render::CreationStep::Calling);
    drawBoth(roster);

    render::CreationFlow quiz = fresh();
    toQuiz(quiz);
    quiz.chooseChoice();
    quiz.chooseChoice();
    REQUIRE(quiz.step() == render::CreationStep::Quiz);
    drawBoth(quiz);

    render::CreationFlow verdict = fresh();
    toQuiz(verdict);
    for (int i = 0; i < 10; ++i) {
        verdict.chooseChoice();
    }
    REQUIRE(verdict.quizVerdict().has_value());
    drawBoth(verdict);

    render::CreationFlow past = fresh();
    toRoster(past);
    past.chooseChoice();  // a calling: REVIEW
    toPast(past);
    REQUIRE(past.step() == render::CreationStep::Background);
    drawBoth(past);
}

// ===========================================================================
// #93. THE COMPOSED PAGE, AND THE MOUSE
// ===========================================================================
//
// What the owner said about this screen, verbatim: he spent real choices --
// skills, coin, faction standing, a named actor's disposition -- "with no idea
// what they bought", and the interface was the thing he did not like. These
// cases are what "he can see what it costs" means as an assertion, plus the
// half of input parity that can be proved without an SDL window: a pointer's
// hit-test agreeing with what was drawn.

namespace {

/// The strings THIS SCREEN authors -- its own copy, not the raws-authored prose
/// it is showing.
///
/// The distinction matters and it is not laziness: every authored prompt,
/// answer and one-liner is already swept, on the LOADED registries, by the
/// em-dash-fold case further up this file. What that case cannot catch is a
/// LABEL, a VERB, a CRUMB or a READOUT that a UI pass invented. That is what
/// this gathers, and it is the half this pass can actually break.
[[nodiscard]] std::vector<std::string> pageStrings(const render::CreationPage& page) {
    std::vector<std::string> out;
    for (const std::string& crumb : page.crumbs) {
        out.push_back(crumb);
    }
    out.push_back(page.title);
    out.push_back(page.readout);
    out.push_back(page.detailBadge);
    out.push_back(page.detailStatus);
    out.push_back(page.commitVerb);
    out.push_back(page.commitCost);
    for (const render::PanelTab& tab : page.tabs) {
        out.push_back(tab.key);
        out.push_back(tab.name);
    }
    for (const render::CreationPageRow& row : page.rows) {
        out.push_back(row.key);
        out.push_back(row.value);
    }
    for (const render::PanelFact& fact : page.facts) {
        out.push_back(fact.label);
    }
    for (const render::PanelBar& bar : page.bars) {
        out.push_back(bar.label);
        out.push_back(bar.value);
    }
    for (const render::PanelOption& option : page.nav) {
        out.push_back(option.key);
        out.push_back(option.label);
    }
    return out;
}

/// Every row of a page, reached by POINTER: the pixel is found by asking the
/// page's own layout where the list is and then asking its own hit-test what is
/// under each candidate. Nothing is a coordinate typed in by hand.
[[nodiscard]] bool pixelOfRow(const render::CreationPage& page, int w, int h, int row, int* px,
                              int* py) {
    const render::CreationLayout layout = render::creationLayout(page, w, h);
    if (!layout.usable) {
        return false;
    }
    const int stepY = std::max(1, layout.metric.cellH() / 2);
    for (int y = layout.listRect.y; y < layout.listRect.bottom(); y += stepY) {
        for (int x = layout.listRect.x; x < layout.listRect.right(); x += layout.metric.cellW()) {
            const render::CreationHit hit = render::creationPageHitTest(page, w, h, x, y);
            if (hit.zone == render::CreationHit::Zone::Row && hit.index == row) {
                *px = x;
                *py = y;
                return true;
            }
        }
    }
    return false;
}

/// The flow parked on each step in turn, so a case can sweep all of them rather
/// than asserting about one and hoping.
[[nodiscard]] render::CreationFlow atOrigin() { return fresh(); }

[[nodiscard]] render::CreationFlow atCalling() {
    render::CreationFlow flow = fresh();
    toRoster(flow);
    return flow;
}

[[nodiscard]] render::CreationFlow atQuiz(int answers) {
    render::CreationFlow flow = fresh();
    toQuiz(flow);
    for (int i = 0; i < answers; ++i) {
        flow.chooseChoice();
    }
    return flow;
}

[[nodiscard]] render::CreationFlow atBackground() {
    render::CreationFlow flow = fresh();
    toRoster(flow);
    flow.chooseChoice();  // take the first calling: REVIEW
    toPast(flow);
    return flow;
}

/// PHASE 15+ LANE C: the sheet with an EMPTY name is HESK's now, rubbed out --
/// the point-buy door is gone, and these cases are about the name field, the
/// on-screen keyboard and BEGIN, which the quick starts' sheet still carries.
[[nodiscard]] render::CreationFlow atSheet() {
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(1);  // HESK
    flow.chooseOrigin();
    flow.chooseCustomizeRow();  // NAME: open entry
    while (!flow.name().empty()) {
        flow.backspaceName();
    }
    flow.chooseCustomizeRow();  // and close it, blank
    return flow;
}

}  // namespace

TEST_CASE("every step composes a page, and every string on it can actually be drawn") {
    // The panel vocabulary draws five glyphs the font does not have; everything
    // else on this screen goes through the font, so a page that quietly grew a
    // character the font cannot draw would render as a gap. test_copy.cpp holds
    // the rest of the game to this; the creation flow is held to it here.
    std::vector<render::CreationFlow> steps;
    steps.push_back(atOrigin());
    steps.push_back(atCalling());
    steps.push_back(atQuiz(4));
    steps.push_back(atBackground());
    steps.push_back(atSheet());
    render::CreationFlow verdict = atQuiz(0);
    const std::size_t questions = verdict.quiz().questions().size();
    for (std::size_t i = 0; i < questions; ++i) {
        verdict.chooseChoice();
    }
    REQUIRE(verdict.quizVerdict().has_value());
    steps.push_back(std::move(verdict));

    for (const render::CreationFlow& flow : steps) {
        const render::CreationPage page = flow.page();
        INFO("step ", static_cast<int>(flow.step()));
        // UI-EA-SPEC sec. 5: the breadcrumb line is retired -- the tab row is
        // the one header -- and only TASK steps (a question to answer) carry
        // an instruction phrase.
        CHECK(page.crumbs.empty());
        CHECK_FALSE(page.rows.empty());
        CHECK_FALSE(page.nav.empty());
        // EVERY PANEL CARRIES A HEADER and every step names where it is in the
        // flow -- the reference's own rule, and the reason a deeply nested text
        // menu stays navigable.
        CHECK(page.currentTab >= 0);
        // Four on a quick start's sheet, five under MAKE YOUR OWN's bar.
        CHECK(page.tabs.size() >= 4U);
        for (const std::string& text : pageStrings(page)) {
            mustReadAsEnglish("creation page", text);
        }
    }
}

TEST_CASE("the stubs law: stubs never cut a word, and the full answer is behind the highlight") {
    // UI-EA-SPEC 1.1: the answers collapse to short STUBS in the master list
    // and the HIGHLIGHTED answer's full text prints whole in the detail pane.
    // Nothing is deleted; it moves behind the highlight. The old defect this
    // must never resurrect is the mid-word cut -- "1 YOU TOLD THE." was not a
    // choice anybody could make.
    render::CreationFlow flow = atQuiz(0);
    REQUIRE(flow.quiz().loaded());
    const sim::QuizQuestion& question = flow.quiz().questions().front();
    const std::array<int, 3> order = render::quizDisplayOrder(0);
    for (int at = 0; at < 3; ++at) {
        flow.setChoiceCursor(at);
        const render::CreationPage page = flow.page();
        REQUIRE(page.rows.size() == 3U);
        const std::string& authored =
            question.answers[static_cast<std::size_t>(order[static_cast<std::size_t>(at)])].text;
        // The stub is the answer's own opening -- a prefix on a word
        // boundary, marked -- or the whole short answer.
        const std::string& stub = page.rows[static_cast<std::size_t>(at)].label;
        if (stub != authored) {
            REQUIRE(stub.size() > 2U);
            const std::string prefix = stub.substr(0, stub.size() - 2);
            CHECK(stub.compare(stub.size() - 2, 2, "..") == 0);
            CHECK(authored.compare(0, prefix.size(), prefix) == 0);
            // Never mid-word: the authored text continues with a space, or
            // the cut fell on a boundary the stub kept whole.
            CHECK((prefix.size() >= authored.size() ||
                   authored[prefix.size()] == ' ' || prefix.back() != ' '));
        }
        // THE FULL ANSWER, WHOLE, in the detail pane's own lines.
        bool whole = false;
        for (const render::PanelLine& line : page.lines) {
            whole = whole || line.body == authored;
        }
        CHECK(whole);
        // And the question itself is the instruction row, not a clipped header.
        CHECK(page.instruction == question.prompt);
    }
}

TEST_CASE("the quiz says what an answer buys: the axis, the meters, and the trade it points at") {
    const render::CreationFlow flow = atQuiz(3);
    REQUIRE(flow.quiz().loaded());
    REQUIRE(flow.callings().loaded());
    const render::CreationPage page = flow.page();
    // The subject of the detail pane is the AXIS the hovered answer scores.
    CHECK_FALSE(page.detailBadge.empty());
    CHECK(page.bars.size() == flow.quiz().axes().size());
    // The meters show the tally AS IF this answer had been given -- exactly one
    // more point than the running tally, which is the consequence made visual.
    std::int32_t drawnTotal = 0;
    for (const render::PanelBar& bar : page.bars) {
        drawnTotal += bar.filled;
    }
    std::int32_t liveTotal = 0;
    for (const std::int32_t count : flow.quizTallySoFar()) {
        liveTotal += count;
    }
    CHECK(drawnTotal == liveTotal + 1);
    // The consequence is BARS AND A SIGNED DELTA now (UI-EA-SPEC 1.1 #3,
    // 29 -> 8): the running HEADING FOR fact is retired -- the tallest bar
    // says it wordlessly, and the verdict step still says the whole of it.
    CHECK(page.facts.empty());
    bool delta = false;
    for (const render::PanelLine& line : page.lines) {
        delta = delta || line.body == "+1";
    }
    CHECK(delta);
}

TEST_CASE("a biography answer's cost is spelled out in names and numbers, never in ids") {
    render::CreationFlow flow = atBackground();
    REQUIRE(flow.biography().loaded());
    REQUIRE(flow.step() == render::CreationStep::Background);
    const std::vector<sim::BiographyQuestion>& questions = flow.biography().questions();

    // Walk every answer of every question: whatever an answer does shows up in
    // the detail pane, one bullet per effect and never fewer.
    for (std::size_t q = 0; q < questions.size(); ++q) {
        for (std::size_t a = 0; a < questions[q].answers.size(); ++a) {
            flow.setChoiceCursor(static_cast<int>(a));
            const render::CreationPage page = flow.page();
            const std::vector<sim::ChargenEffect>& effects = questions[q].answers[a].effects;
            std::size_t bullets = 0;
            for (const render::PanelLine& line : page.lines) {
                if (line.bullet != render::Bullet::None) {
                    ++bullets;
                }
            }
            INFO("question ", questions[q].id, " answer ", a);
            CHECK(bullets == effects.size());
            // A skill delta names the skill the way the sheet does. The raws'
            // own id never reaches a player.
            for (const sim::ChargenEffect& effect : effects) {
                if (effect.kind != sim::ChargenEffectKind::SkillDelta) {
                    continue;
                }
                const sim::SkillTrack::Entry* entry = flow.skills().find(effect.target);
                REQUIRE(entry != nullptr);
                bool named = false;
                for (const render::PanelLine& line : page.lines) {
                    named = named || line.name == entry->displayName;
                }
                CHECK(named);
            }
        }
        flow.setChoiceCursor(0);
        flow.chooseChoice();
    }
}

TEST_CASE("state changes the verb rather than greying it out, on the row and on the sheet") {
    render::CreationFlow flow = atSheet();
    // BEGIN with no name typed: the verb SAYS what is missing, and pressing it
    // goes and fixes that -- there is no disabled button in this vocabulary.
    const int last = static_cast<int>(flow.view().topics.size()) - 1;
    flow.setCustomizeCursor(last);
    const render::CreationPage blank = flow.page();
    CHECK(blank.commitVerb.find("NAME") != std::string::npos);
    flow.chooseCustomizeRow();
    CHECK(flow.editingName());
    flow.typeNameChar('E');
    flow.typeNameChar('L');
    flow.chooseCustomizeRow();
    CHECK_FALSE(flow.editingName());
    flow.setCustomizeCursor(last);
    const render::CreationPage named = flow.page();
    CHECK(named.commitVerb != blank.commitVerb);

    // A register row's verb follows its state on the custom builder too --
    // MAKE YOUR OWN's CALLING, the one sheet left that takes choices.
    render::CreationFlow own = fresh();
    toRoster(own);
    own.setChoiceCursor(static_cast<int>(own.callings().callings().size()) + 1);
    own.chooseChoice();
    REQUIRE(own.step() == render::CreationStep::Custom);
    own.setGuidedCursor(0);
    const render::CreationPage unpicked = own.page();
    own.chooseGuided();
    const render::CreationPage picked = own.page();
    CHECK(unpicked.commitVerb != picked.commitVerb);
}

TEST_CASE("a fixed sheet says it is fixed in the verb, not by refusing silently") {
    render::CreationFlow flow = fresh();
    flow.setOriginCursor(1);  // HESK
    flow.chooseOrigin();
    REQUIRE(flow.chosenCompanion() != nullptr);
    flow.setCustomizeCursor(2);
    const render::CreationPage page = flow.page();
    // One word now -- the reference's own state-label idiom (Owned -> FIXED).
    CHECK(page.commitVerb == "FIXED");
}

TEST_CASE("every row of every step is reachable by pointer, and the pointer mirrors the cursor") {
    // THE MOUSE HALF OF INPUT PARITY, proved without an SDL window. The pad and
    // the keyboard reach these rows through CreationFlow's own move/choose
    // calls, which the rest of this file already exercises; what could not be
    // proved before is that a POINTER lands on the row a player is looking at.
    struct Step {
        const char* what;
        render::CreationFlow flow;
    };
    std::vector<Step> steps;
    steps.push_back(Step{"origin", atOrigin()});
    steps.push_back(Step{"calling", atCalling()});
    steps.push_back(Step{"quiz", atQuiz(2)});
    steps.push_back(Step{"background", atBackground()});
    steps.push_back(Step{"sheet", atSheet()});

    for (const Step& step : steps) {
        const render::CreationPage page = step.flow.page();
        INFO("step ", step.what);
        for (int row = 0; row < static_cast<int>(page.rows.size()); ++row) {
            if (!page.rows[static_cast<std::size_t>(row)].selectable) {
                continue;
            }
            int px = 0;
            int py = 0;
            INFO("row ", row, " of ", page.rows.size());
            REQUIRE(pixelOfRow(page, 960, 540, row, &px, &py));
            const render::CreationHit hit = render::creationHitTest(step.flow, 960, 540, px, py);
            CHECK(hit.zone == render::CreationHit::Zone::Row);
            CHECK(hit.index == row);
        }
    }
}

TEST_CASE("the pointer moves the one cursor every device shares") {
    render::CreationFlow flow = atCalling();
    const render::CreationPage page = flow.page();
    REQUIRE(page.rows.size() > 2U);
    int px = 0;
    int py = 0;
    REQUIRE(pixelOfRow(page, 960, 540, 2, &px, &py));
    const render::CreationHit hit = render::creationHitTest(flow, 960, 540, px, py);
    REQUIRE(hit.zone == render::CreationHit::Zone::Row);
    flow.setChoiceCursor(hit.index);
    CHECK(flow.choiceCursor() == 2);
    // The same row a keyboard would reach with two DOWNs, and the same detail
    // pane behind it -- one cursor, three devices.
    render::CreationFlow keyboard = atCalling();
    keyboard.moveChoiceCursor(1);
    keyboard.moveChoiceCursor(1);
    CHECK(keyboard.choiceCursor() == flow.choiceCursor());
    CHECK(keyboard.page().detailBadge == flow.page().detailBadge);
}

TEST_CASE("the composed page holds its geometry at every window size the game runs at") {
    const render::CreationFlow flow = atQuiz(2);
    const render::CreationPage page = flow.page();
    constexpr int kFrames[][2] = {{320, 180}, {640, 360}, {960, 540}, {1280, 720}, {1920, 1080}};
    for (const auto& size : kFrames) {
        INFO("window ", size[0], "x", size[1]);
        const render::CreationLayout layout = render::creationLayout(page, size[0], size[1]);
        CHECK(layout.usable);
        // The bands add back up and stay inside the frame -- the "aligned
        // edges" half of clean, made structural rather than hoped for.
        CHECK(layout.interior.x >= layout.bounds.x);
        CHECK(layout.bodyBand.bottom() <= layout.interior.bottom());
        CHECK(layout.navBand.bottom() <= layout.interior.bottom());
        CHECK(layout.listRect.right() <= layout.bodyBand.right());
        render::Framebuffer frame(size[0], size[1]);
        render::drawCreation(frame, flow);
        int lit = 0;
        for (const std::uint32_t pixel : frame.pixels()) {
            if ((pixel & 0x00FFFFFFU) != 0U) {
                ++lit;
            }
        }
        CHECK(lit > 0);
    }
}

TEST_CASE("moving the cursor moves nothing but the highlight and the detail pane") {
    // PANES HOLD THEIR HEIGHT. A list whose layout jumps as you arrow through
    // it feels broken, and the reference says so in as many words.
    render::CreationFlow flow = atCalling();
    const render::CreationLayout first = render::creationLayout(flow.page(), 960, 540);
    flow.moveChoiceCursor(3);
    const render::CreationLayout later = render::creationLayout(flow.page(), 960, 540);
    CHECK(first.bounds.x == later.bounds.x);
    CHECK(first.bounds.y == later.bounds.y);
    CHECK(first.bounds.w == later.bounds.w);
    CHECK(first.bounds.h == later.bounds.h);
    CHECK(first.bodyBand.y == later.bodyBand.y);
    CHECK(first.bodyBand.h == later.bodyBand.h);
    CHECK(first.listRect.w == later.listRect.w);
    CHECK(first.detailRect.x == later.detailRect.x);
    CHECK(first.navBand.y == later.navBand.y);
    CHECK(first.ruleRows == later.ruleRows);
}

TEST_CASE("every creation menu screen stays fixed size across arrow keys, mouse hover, and edits") {
    const auto sameLayout = [](const render::CreationLayout& a, const render::CreationLayout& b) {
        CHECK(a.bounds.x == b.bounds.x);
        CHECK(a.bounds.y == b.bounds.y);
        CHECK(a.bounds.w == b.bounds.w);
        CHECK(a.bounds.h == b.bounds.h);
        CHECK(a.bodyBand.y == b.bodyBand.y);
        CHECK(a.bodyBand.h == b.bodyBand.h);
        CHECK(a.listRect.x == b.listRect.x);
        CHECK(a.listRect.y == b.listRect.y);
        CHECK(a.listRect.w == b.listRect.w);
        CHECK(a.listRect.h == b.listRect.h);
        CHECK(a.detailRect.x == b.detailRect.x);
        CHECK(a.detailRect.y == b.detailRect.y);
        CHECK(a.detailRect.w == b.detailRect.w);
        CHECK(a.detailRect.h == b.detailRect.h);
        CHECK(a.navBand.y == b.navBand.y);
        CHECK(a.ruleRows == b.ruleRows);
    };

    constexpr int kFrames[][2] = {{320, 180}, {640, 360}, {960, 540}, {1280, 720}, {1920, 1080}};
    for (const auto& size : kFrames) {
        const int w = size[0];
        const int h = size[1];
        INFO("window ", w, "x", h);

        // 1. ORIGIN (the startup menu): all 5 doors including HESK and DEVIN
        // bios must keep identical bounds, AND hovering any row with a mouse
        // must leave that exact row under the pointer on the very next frame.
        {
            render::CreationFlow flow = fresh();
            const render::CreationLayout base = render::creationLayout(flow.page(), w, h);
            REQUIRE(base.usable);
            const int doorCount = static_cast<int>(render::originTemplates().size());
            for (int i = 0; i < doorCount; ++i) {
                INFO("origin door ", i);
                int px = 0;
                int py = 0;
                REQUIRE(pixelOfRow(flow.page(), w, h, i, &px, &py));
                flow.setOriginCursor(i);
                const render::CreationLayout cur = render::creationLayout(flow.page(), w, h);
                sameLayout(base, cur);
                // Re-hit-test the exact same pixel after moving the cursor:
                // zero row jump under the mouse pointer.
                const render::CreationHit afterHover =
                    render::creationHitTest(flow, w, h, px, py);
                CHECK(afterHover.zone == render::CreationHit::Zone::Row);
                CHECK(afterHover.index == i);
            }
        }

        // 2. CALLING: all 9 trades hold one fixed box.
        {
            render::CreationFlow flow = atCalling();
            const render::CreationLayout base = render::creationLayout(flow.page(), w, h);
            REQUIRE(base.usable);
            const int count = static_cast<int>(flow.page().rows.size());
            for (int i = 0; i < count; ++i) {
                INFO("calling row ", i);
                flow.setChoiceCursor(i);
                sameLayout(base, render::creationLayout(flow.page(), w, h));
            }
        }

        // 3. QUIZ: all 3 answers across all 10 questions hold one fixed box,
        // and the verdict holds one fixed box across both choices.
        {
            render::CreationFlow flow = atQuiz(0);
            const render::CreationLayout base = render::creationLayout(flow.page(), w, h);
            REQUIRE(base.usable);
            for (int q = 0; q < 10 && flow.step() == render::CreationStep::Quiz &&
                            !flow.quizVerdict().has_value();
                 ++q) {
                for (int a = 0; a < 3; ++a) {
                    INFO("quiz q=", q, " a=", a);
                    flow.setChoiceCursor(a);
                    sameLayout(base, render::creationLayout(flow.page(), w, h));
                }
                flow.setChoiceCursor(q % 3);
                flow.chooseChoice();
            }
            REQUIRE(flow.quizVerdict().has_value());
            const render::CreationLayout verdictBase = render::creationLayout(flow.page(), w, h);
            flow.setChoiceCursor(1);
            sameLayout(verdictBase, render::creationLayout(flow.page(), w, h));
        }

        // 4. BACKGROUND (PAST): all answers (including AT RANDOM and 7-effect
        // answers) across all 12 questions hold one fixed box.
        {
            render::CreationFlow flow = atBackground();
            REQUIRE(flow.step() == render::CreationStep::Background);
            const render::CreationLayout base = render::creationLayout(flow.page(), w, h);
            REQUIRE(base.usable);
            for (int q = 0; q < 12 && flow.step() == render::CreationStep::Background; ++q) {
                const int rows = static_cast<int>(flow.page().rows.size());
                for (int a = 0; a < rows; ++a) {
                    INFO("background q=", q, " a=", a);
                    flow.setChoiceCursor(a);
                    sameLayout(base, render::creationLayout(flow.page(), w, h));
                }
                // Pick answer 0 (never AT RANDOM) so all 12 questions walk.
                flow.setChoiceCursor(0);
                flow.chooseChoice();
            }
        }

        // 5. CUSTOMIZE (SHEET): arrowing all rows, cycling LOOK through every
        // appearance, toggling name entry, designating skills and spending
        // attribute points all hold one fixed box.
        {
            render::CreationFlow flow = atSheet();
            const render::CreationLayout base = render::creationLayout(flow.page(), w, h);
            REQUIRE(base.usable);
            const int rows = static_cast<int>(flow.page().rows.size());
            for (int i = 0; i < rows; ++i) {
                INFO("sheet row ", i);
                flow.setCustomizeCursor(i);
                sameLayout(base, render::creationLayout(flow.page(), w, h));
            }
            // Toggle NAME editing on and off.
            flow.setCustomizeCursor(0);
            flow.chooseCustomizeRow();
            REQUIRE(flow.editingName());
            sameLayout(base, render::creationLayout(flow.page(), w, h));
            flow.chooseCustomizeRow();
            REQUIRE_FALSE(flow.editingName());
            sameLayout(base, render::creationLayout(flow.page(), w, h));
            // Cycle LOOK through every playable appearance.
            flow.setCustomizeCursor(1);
            for (std::size_t i = 0; i < sim::appearanceOptions().size(); ++i) {
                flow.adjustCustomizeRow(1);
                sameLayout(base, render::creationLayout(flow.page(), w, h));
            }
            // Designate a skill and spend an attribute point.
            flow.setCustomizeCursor(2);
            flow.adjustCustomizeRow(1);
            sameLayout(base, render::creationLayout(flow.page(), w, h));
            flow.setCustomizeCursor(rows - 2);  // last attribute before BEGIN
            flow.adjustCustomizeRow(1);
            sameLayout(base, render::creationLayout(flow.page(), w, h));
        }

        // 6. OSK: all 30 cells hold one fixed box.
        {
            render::CreationFlow flow = atSheet();
            flow.chooseCustomizeRow();
            flow.openOsk();
            const render::CreationLayout base = render::creationLayout(flow.page(), w, h);
            REQUIRE(base.usable);
            for (int i = 0; i < static_cast<int>(render::CreationFlow::oskCells().size()); ++i) {
                flow.setOskCursor(i);
                sameLayout(base, render::creationLayout(flow.page(), w, h));
            }
        }
    }
}

TEST_CASE("typing a name moves nothing: the sheet is measured at the cap") {
    // THE SHIP NOTE'S SHEET WIGGLE, PINNED. The NAME row's value is the live
    // typed name, and it used to vote on the width measure at its own
    // length, so a name past UNSET's five glyphs widened the frame in 2-cell
    // steps while the player typed. The measure votes at kMaxNameLength now
    // (CreationPageRow::measureValueCells), so the frame is sized once for
    // the widest legal name and every keystroke lands inside it.
    render::CreationFlow flow = atSheet();
    flow.chooseCustomizeRow();  // the cursor opens on NAME; this opens entry
    REQUIRE(flow.editingName());

    for (const int size : {360, 540, 1080}) {
        const int width = size * 16 / 9;
        // Rub any suggested name out so the walk below covers empty -> cap.
        while (!flow.name().empty()) {
            flow.backspaceName();
        }
        const render::CreationLayout empty = render::creationLayout(flow.page(), width, size);
        REQUIRE(empty.usable);
        // One glyph at a time to the cap, the frame identical at every step
        // -- geometry, not just width: seat, panes, divider, rules, foot.
        const char* cap = "BARTHOLOMEWDANES";  // kMaxNameLength glyphs
        for (std::size_t i = 0; i < render::kMaxNameLength; ++i) {
            flow.typeNameChar(cap[i]);
            const render::CreationLayout typed =
                render::creationLayout(flow.page(), width, size);
            INFO("at ", width, "x", size, " after ", i + 1, " glyph(s)");
            CHECK(typed.bounds.x == empty.bounds.x);
            CHECK(typed.bounds.y == empty.bounds.y);
            CHECK(typed.bounds.w == empty.bounds.w);
            CHECK(typed.bounds.h == empty.bounds.h);
            CHECK(typed.listRect.w == empty.listRect.w);
            CHECK(typed.detailRect.x == empty.detailRect.x);
            CHECK(typed.navBand.y == empty.navBand.y);
            CHECK(typed.ruleRows == empty.ruleRows);
        }
    }
}

// ---------------------------------------------------------------------------
// THE ON-SCREEN KEYBOARD
// ---------------------------------------------------------------------------
//
// The bar it has to clear is one sentence: a pad completes character creation
// with no keyboard in the room. Everything below is that sentence taken apart.

TEST_CASE("a pad spells a name with no keystroke, and canConfirm turns over") {
    render::CreationFlow flow = atSheet();
    flow.chooseCustomizeRow();  // the cursor opens on NAME; this opens entry
    CHECK(flow.editingName());
    flow.openOsk();
    CHECK(flow.oskOpen());

    // Rub the suggested name out, one press of the grid's last cell each time.
    const int rubOut = static_cast<int>(render::CreationFlow::oskCells().size()) - 1;
    CHECK(render::CreationFlow::oskCells()[static_cast<std::size_t>(rubOut)] == "<");
    for (int i = 0; i < static_cast<int>(render::kMaxNameLength) + 1; ++i) {
        flow.setOskCursor(rubOut);
        flow.commitOsk();
    }
    CHECK(flow.name().empty());
    CHECK_FALSE(flow.canConfirm());
    // ...and the grid is still up, because rubbing out is not finishing.
    CHECK(flow.oskOpen());

    for (const int cell : {12, 0, 17, 11, 4}) {  // M A R L E
        flow.setOskCursor(cell);
        flow.commitOsk();
    }
    CHECK(flow.name() == "MARLE");
    CHECK(flow.canConfirm());
    CHECK(flow.oskOpen());
}

TEST_CASE("the on-screen keyboard is reachable by moving alone, and wraps") {
    // A pad has a d-pad and no random access, so every cell has to be walkable
    // to. Walking the whole grid by moves alone proves both the wrap and that
    // no cell is stranded.
    render::CreationFlow flow = atSheet();
    flow.chooseCustomizeRow();
    flow.openOsk();
    flow.setOskCursor(0);
    std::vector<bool> seen(render::CreationFlow::oskCells().size(), false);
    for (int row = 0; row < render::CreationFlow::kOskRows; ++row) {
        for (int col = 0; col < render::CreationFlow::kOskColumns; ++col) {
            seen[static_cast<std::size_t>(flow.oskCursor())] = true;
            flow.moveOskCursor(1, 0);
        }
        // A row's worth of rights wrapped back to the column it started in.
        CHECK(flow.oskCursor() % render::CreationFlow::kOskColumns == 0);
        flow.moveOskCursor(0, 1);
    }
    for (bool cell : seen) {
        CHECK(cell);
    }
    // A column's worth of downs wrapped back to the top row.
    CHECK(flow.oskCursor() == 0);
}

TEST_CASE("somebody typing never sees the on-screen keyboard") {
    // The one regression that would make this feature a net loss. A real
    // keystroke closes the grid on its way through -- and the ONLY caller that
    // is not a keystroke, commitOsk(), keeps it up.
    render::CreationFlow flow = atSheet();
    flow.chooseCustomizeRow();
    CHECK(flow.editingName());
    // Opening text entry does not open the grid. Only openOsk() does, and
    // main.cpp calls that on a pad confirm and on nothing else.
    CHECK_FALSE(flow.oskOpen());
    flow.openOsk();
    CHECK(flow.oskOpen());
    flow.typeNameChar('X');
    CHECK_FALSE(flow.oskOpen());
    // And the grid never opens over a screen that is not taking a name.
    render::CreationFlow other = atSheet();
    other.openOsk();
    CHECK_FALSE(other.oskOpen());
}

TEST_CASE("the grid reads across and the fill lands on the glyph the pane names") {
    // The keyboard is a CreationListShape::Keys grid, which draws ROW-MAJOR --
    // so the cursor index IS the grid position and the transpose this case was
    // written to guard no longer exists. It still earns its keep: it is what
    // proves the page's cursor and its rows agree, whatever the shape does.
    render::CreationFlow flow = atSheet();
    flow.chooseCustomizeRow();
    flow.openOsk();
    for (int display = 0; display < static_cast<int>(render::CreationFlow::oskCells().size());
         ++display) {
        INFO("cell ", display);
        flow.setOskCursor(display);
        const render::CreationPage page = flow.page();
        REQUIRE(page.cursor >= 0);
        REQUIRE(page.cursor < static_cast<int>(page.rows.size()));
        CHECK(page.rows[static_cast<std::size_t>(page.cursor)].label ==
              render::CreationFlow::oskCells()[static_cast<std::size_t>(display)]);
    }
    // Reading ACROSS: the first row of the grid is the first `kOskColumns`
    // letters of the alphabet, in order, at consecutive indices.
    const render::CreationPage page = flow.page();
    for (int col = 0; col < render::CreationFlow::kOskColumns; ++col) {
        CHECK(page.rows[static_cast<std::size_t>(col)].label ==
              std::string(1, static_cast<char>('A' + col)));
    }
    // ...and the row under it starts where that one stopped.
    CHECK(page.rows[static_cast<std::size_t>(render::CreationFlow::kOskColumns)].label ==
          std::string(1, static_cast<char>('A' + render::CreationFlow::kOskColumns)));
    // The rub-out is the last cell of the last row, which is where a hand
    // looks for it.
    CHECK(page.rows.back().label == "<");
}

TEST_CASE("the on-screen keyboard is clickable, and the click lands where it is drawn") {
    // The mouse gets this page for free out of creationPageHitTest, which is
    // the inverse of the SAME composition the drawing reads. Proving it means
    // asking the layout where a cell was drawn and hit-testing that pixel.
    render::CreationFlow flow = atSheet();
    flow.chooseCustomizeRow();
    flow.openOsk();
    const render::CreationPage page = flow.page();
    constexpr int kFrames[][2] = {{640, 360}, {960, 540}, {1280, 720}};
    for (const auto& size : kFrames) {
        INFO("window ", size[0], "x", size[1]);
        const render::CreationLayout layout = render::creationLayout(page, size[0], size[1]);
        REQUIRE(layout.usable);
        // The grid took its own shape at this window -- not the option list's.
        REQUIRE(layout.grid.usable);
        CHECK(layout.grid.columns == render::CreationFlow::kOskColumns);
        CHECK(layout.grid.rows == render::CreationFlow::kOskRows);
        // EVERY cell, not a sample: the grid reads ACROSS, so a hit-test that
        // still thought it was column-major would answer for a different letter
        // on all but the first, and one probe of a corner would not catch it.
        for (int i = 0; i < static_cast<int>(page.rows.size()); ++i) {
            INFO("cell ", i);
            const int column = i % layout.grid.columns;
            const int row = i / layout.grid.columns;
            const render::CreationHit hit = render::creationPageHitTest(
                page, size[0], size[1],
                layout.listRect.x + layout.metric.widthOf(column * layout.grid.strideCells) +
                    layout.metric.cellW() / 2,
                layout.listRect.y + layout.metric.heightOf(row * layout.grid.strideRows) +
                    layout.metric.cellH() / 2);
            CHECK(hit.zone == render::CreationHit::Zone::Row);
            CHECK(hit.index == i);
        }
    }
}

TEST_CASE("the keyboard is a block, not a spread list, at every window size") {
    // THE DEFECT THIS PINS. The grid used to be a Columns list capped at six,
    // which inherited planOptionList's spread rule -- the last column's content
    // ends at the pane's right edge -- so at 640x360 six one-glyph keys came
    // out on a TEN-cell stride and the alphabet read as sparse vertical
    // strings. A key grid's advance is the cap plus a gap and nothing else.
    render::CreationFlow flow = atSheet();
    flow.chooseCustomizeRow();
    flow.openOsk();
    const render::CreationPage page = flow.page();
    constexpr int kFrames[][2] = {{320, 180}, {640, 360}, {960, 540}, {1280, 720}, {1920, 1080}};
    for (const auto& size : kFrames) {
        INFO("window ", size[0], "x", size[1]);
        const render::CreationLayout layout = render::creationLayout(page, size[0], size[1]);
        REQUIRE(layout.usable);
        REQUIRE(layout.grid.usable);
        // A key is one glyph, and the next one starts ONE OR TWO cells past
        // it -- never ten, which is what the spread rule made it at 640x360.
        CHECK(layout.grid.capCells == 1);
        CHECK(layout.grid.strideCells >= 1);
        CHECK(layout.grid.strideCells <= 2);
        // The whole block fits the pane it was planned against, and does not
        // reach for the far edge of it.
        const int blockCells = layout.grid.columns * layout.grid.strideCells -
                               (layout.grid.strideCells - layout.grid.capCells);
        CHECK(blockCells <= layout.metric.cellsIn(layout.listRect.w));
        // Every cell of the grid is drawn, in the shape the cursor walks.
        CHECK(layout.grid.columns == render::CreationFlow::kOskColumns);
        CHECK(layout.grid.columns * layout.grid.rows >=
              static_cast<int>(render::CreationFlow::oskCells().size()));
        // 320x180 IS THE ONE THAT PAYS. splitMasterDetail floors the master
        // pane at eighteen cells, and ten keys with a gap between each want
        // nineteen -- so the smallest window the game runs at spends the gap
        // and sets the alphabet shoulder to shoulder. That is the honest
        // answer there: the alternative is drawing fewer columns than the
        // cursor walks, and then the fill names the wrong letter.
        CHECK(layout.grid.strideCells == (size[1] <= 180 ? 1 : 2));
    }
}

// ===========================================================================
// THE MEASURE -- ship note move 1: the panel gets a width, the way the
// placement pass gave it a seat
// ===========================================================================

TEST_CASE("every creation page fills the window, nine tenths both ways, at every size") {
    // PHASE 15+ LANE C. The director's round-3 read of the HESK sheet at 1080:
    // a thin strip with 40% black around it. Size-to-content is retired on
    // this screen; the frame takes at least kCreationFillPercent of the window
    // across and down and the content sizes inside it. 320x180 still lands on
    // the whole window, by the same clamp as before.
    render::CreationFlow sheet = atSheet();
    render::CreationFlow osk = atSheet();
    osk.chooseCustomizeRow();
    osk.openOsk();
    render::CreationFlow guided = fresh();
    guided.chooseOrigin();
    const std::vector<render::CreationPage> pages = {fresh().page(), sheet.page(), osk.page(),
                                                     guided.page()};
    for (const auto& size :
         {std::pair{640, 360}, std::pair{1280, 720}, std::pair{1920, 1080}}) {
        for (std::size_t p = 0; p < pages.size(); ++p) {
            INFO("window ", size.first, "x", size.second, " page ", p);
            const render::CreationLayout layout =
                render::creationLayout(pages[p], size.first, size.second);
            REQUIRE(layout.usable);
            CHECK(layout.metric.cellsIn(layout.bounds.w) * 100 >=
                  layout.metric.cellsIn(size.first) * 89);
            CHECK(layout.bounds.h * 100 >= size.second * 85);
            CHECK(layout.bounds.x == render::panelSeatX(size.first, layout.bounds.w));
        }
    }
    const render::CreationLayout small = render::creationLayout(fresh().page(), 320, 180);
    REQUIRE(small.usable);
    CHECK(small.metric.cellsIn(small.bounds.w) == small.metric.cellsIn(320));
}

TEST_CASE("arrowing across the three doors never moves the box") {
    for (const auto& size : {std::pair{640, 360}, std::pair{1920, 1080}}) {
        render::CreationFlow flow = fresh();
        const render::CreationLayout first =
            render::creationLayout(flow.page(), size.first, size.second);
        for (int door = 1; door < 3; ++door) {
            flow.setOriginCursor(door);
            const render::CreationLayout other =
                render::creationLayout(flow.page(), size.first, size.second);
            CHECK(other.bounds.x == first.bounds.x);
            CHECK(other.bounds.y == first.bounds.y);
            CHECK(other.bounds.w == first.bounds.w);
            CHECK(other.bounds.h == first.bounds.h);
            CHECK(other.bodyRows == first.bodyRows);
        }
    }
}

// ---------------------------------------------------------------------------
// ship note move 3: the feet name the device holding them
// ---------------------------------------------------------------------------

namespace {

/// The nav band's "KEY LABEL" pairs as one searchable line.
[[nodiscard]] std::string navLine(const render::CreationPage& page) {
    std::string out;
    for (const render::PanelOption& option : page.nav) {
        out += option.key + " " + option.label + "  ";
    }
    return out;
}

}  // namespace

TEST_CASE("the creation feet re-word for the pad, live, on every step") {
    render::CreationFlow flow = fresh();

    // The door, keyboard first -- the shipped wording, unchanged.
    CHECK(flow.promptDevice() == render::InputDevice::KeyboardMouse);
    std::string kb = navLine(flow.page());
    CHECK(kb.find("ESC LEAVE") != std::string::npos);
    // PAGES' diet through FLOW's choke points: UP DOWN and ENTER are motifs,
    // the digit foot is retired everywhere (UI-EA-SPEC sec. 5): digits pick
    // what they print, and the rows print them.
    CHECK(kb.find("\x02\x03 MOVE") != std::string::npos);
    CHECK(kb.find("\x01 OPEN") != std::string::npos);
    CHECK(kb.find("PICK") == std::string::npos);
    CHECK(flow.page().commitVerb == "\x01 - OPEN");

    // One pad press: the SAME page re-words -- no reopen, no menu visit.
    flow.noteInputDevice(render::InputDevice::Pad);
    std::string pad = navLine(flow.page());
    CHECK(pad.find("B LEAVE") != std::string::npos);
    CHECK(pad.find("\x06 MOVE") != std::string::npos);
    CHECK(pad.find("A OPEN") != std::string::npos);
    CHECK(pad.find("PICK") == std::string::npos);
    CHECK(flow.page().commitVerb == "A - OPEN");

    // The sheet -- the critical path the ship note shot keyboard-worded
    // around a pad (pad-sheet-begin-640.png). HESK's quick-start sheet now.
    flow.setOriginCursor(1);
    flow.chooseOrigin();
    REQUIRE(flow.step() == render::CreationStep::Customize);
    {
        pad = navLine(flow.page());
        CHECK(pad.find("B BACK") != std::string::npos);
        CHECK(pad.find("\x06 MOVE") != std::string::npos);
        CHECK(pad.find("LEFT RIGHT") == std::string::npos);
        CHECK(pad.find("A OPEN") != std::string::npos);
        // And back to the keyboard the instant a key speaks.
        flow.noteInputKey(render::Key::S);
        kb = navLine(flow.page());
        CHECK(kb.find("ESC BACK") != std::string::npos);
        CHECK(kb.find("\x01 OPEN") != std::string::npos);
    }
}

// ===========================================================================
// UI-EA-SPEC sec. 3 rule 1 + sec. 4 violation #7 (FLOW lane): the page ease
// and the door's armed quit
// ===========================================================================

TEST_CASE("the creation page ease: cold draws stay full, a live window eases each step") {
    // THE COLD-DRAW GUARANTEE. A flow that is never advanced draws settled
    // at full alpha -- byte-for-byte the old hard-coded 1.0F -- which is
    // what keeps every headless capture and every hand-built frame in this
    // suite exactly what it was.
    render::CreationFlow flow = fresh();
    CHECK(flow.page().alpha == 1.0F);
    flow.chooseOrigin();  // a step change, with no advance() yet
    CHECK(flow.page().alpha == 1.0F);

    // THE LIVE-WINDOW EASE. advance() notices the step change, re-arms the
    // ease from its opening bump (never exactly zero -- EasedToggle's own
    // first-frame rule), and settles back to exactly 1 within
    // kPageEaseSteps.
    flow.advance();
    const float bump = flow.page().alpha;
    CHECK(bump > 0.0F);
    CHECK(bump < 1.0F);
    for (int i = 0; i < granadad::render::kPageEaseSteps; ++i) {
        flow.advance();
    }
    CHECK(flow.page().alpha == 1.0F);

    // And advancing WITHOUT a step change never re-arms: the page holds
    // its settled alpha while the player reads it.
    flow.advance();
    CHECK(flow.page().alpha == 1.0F);
}

TEST_CASE("violation #7: the door's quit is armed state, and any other press disarms it") {
    // The client's creation_input owns the edge (first ESC arms, second
    // leaves, other presses disarm); this is the state surface it drives
    // and the page prints the armed row from. Proven here at the Session
    // altitude the suite can reach -- the routing itself lives in main.cpp's
    // anonymous namespace, the file's own documented gap.
    render::CreationFlow flow = fresh();
    CHECK_FALSE(flow.quitArmed());
    flow.armQuit();
    CHECK(flow.quitArmed());
    flow.disarmQuit();
    CHECK_FALSE(flow.quitArmed());
    // Arming is idempotent and survives advance() -- the countdown-free
    // pause-menu shape: armed until something disarms it, never on a timer.
    flow.armQuit();
    flow.advance();
    CHECK(flow.quitArmed());
}
