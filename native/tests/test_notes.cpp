// PHASE 15+ (LANE J): THE NOTES -- five full-screen tabs on Tab.
//
// The pure half first (the strip, the layout, the mouse as the draw's
// inverse, the fitting and the wrapping), then the session's half driven
// through the same calls the keys and the pad make: open on Tab, flip with
// Q/E, back out on Esc, the PACK's filters, sort, wear and drop and its live
// comparison, the GRIMOIRE's reach filters and READY, the held effects, the
// CASEBOOK's log and its letters, the empty states, and the world held still.

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/journal_view.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/spellforge.hpp"
#include "granadad/sim/tavern.hpp"

using namespace granadad::render;
namespace sim = granadad::sim;
namespace content = granadad::content;

namespace {

[[nodiscard]] SessionConfig fresh(int width = 1280, int height = 720) {
    SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 16 * 3600;
    config.openingPage = true;
    config.width = width;
    config.height = height;
    return config;
}

/// The opening page put down by a step of walking, as a player does.
void standUp(Session& session) {
    sim::MoveInput walk;
    walk.forward = 1;
    session.step(walk);
    REQUIRE_FALSE(session.notesUp());
}

void learn(Session& session, std::string_view id) {
    const sim::Spell* spell = session.tavern().spellbook().find(id);
    REQUIRE(spell != nullptr);
    REQUIRE(session.tavern().dialogue().grimoire().learn(*spell));
}

/// Pixel x of the middle of strip tab `tab`, found by walking the strip row.
[[nodiscard]] int stripTabX(const NotesLayout& l, int tab) {
    for (int x = l.bounds.x; x < l.bounds.right(); ++x) {
        if (notesStripTabAt(l.bounds, l.metric, "Q", "E", x, l.bounds.y + 2) == tab) {
            int end = x;
            while (notesStripTabAt(l.bounds, l.metric, "Q", "E", end, l.bounds.y + 2) == tab) {
                ++end;
            }
            return (x + end) / 2;
        }
    }
    return -1;
}

}  // namespace

TEST_CASE("the notes lay out on the map page's own bounds at every size the game ships") {
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}, std::pair{960, 540}}) {
        const NotesLayout l = notesLayout(w, h);
        REQUIRE(l.usable);
        CHECK(l.metric.scale == panelMetric(w, h).scale);
        // ROUND 5: inset off the frame's edge (panelEdgeInset), so the strip
        // on the top border never sits on the screen's own edge.
        const int inset = panelEdgeInset(h, l.metric);
        CHECK(l.bounds.w == l.metric.widthOf(l.metric.cellsIn(w - 2 * inset)));
        CHECK(l.bounds.y >= inset);
        CHECK(l.bodyRows >= 12);
        CHECK(l.dividerCell > 30);
        CHECK(notesDetailCells(l) >= 28);
        // The five tabs all sit on the top border, in order, none hidden.
        int last = -1;
        for (int tab = 0; tab < kNotesTabCount; ++tab) {
            const int x = stripTabX(l, tab);
            REQUIRE(x > last);
            last = x;
        }
    }
    CHECK_FALSE(notesLayout(160, 90).usable);
}

TEST_CASE("the list keeps its cursor in view, stateless, the same answer for the draw and the mouse") {
    CHECK(notesScrollFor(0, 5, 10) == 0);
    CHECK(notesScrollFor(4, 5, 10) == 0);
    CHECK(notesScrollFor(0, 40, 10) == 0);
    CHECK(notesScrollFor(20, 40, 10) == 15);
    CHECK(notesScrollFor(39, 40, 10) == 30);
}

TEST_CASE("a long line is shortened on purpose, never clipped, and prose wraps on words") {
    CHECK(notesFit("a short line", 20) == "A SHORT LINE");
    // THE goes first, then the small words, then a stem with a stop.
    CHECK(notesFit("the temple of the flame", 19) == "TEMPLE OF THE FLAME");
    CHECK(notesFit("the temple of the flame", 12) == "TEMPLE FLAME");
    CHECK(notesFit("merchant row", 10) == "MERCH. ROW");
    CHECK(notesFit("  outside", 9) == "  OUTSIDE");
    for (const char* line : {"a much longer line than fits", "already the boathouse keeper",
                             "no blow reaches them from here"}) {
        for (int cells = 4; cells < 30; ++cells) {
            const std::string fitted = notesFit(line, cells);
            CHECK(static_cast<int>(fitted.size()) <= cells);
            CHECK(fitted.find("..") == std::string::npos);
            CHECK_FALSE(fitted.empty());
        }
    }
    std::vector<NotesLine> lines;
    notesWrap(lines, "the quick brown fox jumps over the lazy dog", 14, NotesInk::Prose);
    REQUIRE(lines.size() >= 3);
    for (const NotesLine& line : lines) {
        CHECK(static_cast<int>(line.text.size()) <= 14);
        CHECK(line.text.find("..") == std::string::npos);
    }
}

TEST_CASE("Tab opens the notes on the sheet, Q and E flip all five and wrap, Esc closes") {
    Session session(fresh());
    standUp(session);
    session.toggleNotesRemembered();
    REQUIRE(session.notesUp());
    CHECK(session.notesTab() == NotesTab::Sheet);
    CHECK(session.menuOpen());
    CHECK(session.notesPausesWorld());
    CHECK(session.routeNotesKey(Key::E) == Session::NotesKey::Taken);
    CHECK(session.notesTab() == NotesTab::Pack);
    CHECK(session.routeNotesKey(Key::E) == Session::NotesKey::Taken);
    CHECK(session.notesTab() == NotesTab::Grimoire);
    CHECK(session.grimoireOpen());
    CHECK(session.routeNotesKey(Key::PadRightBumper) == Session::NotesKey::Taken);
    CHECK(session.notesTab() == NotesTab::Map);
    CHECK(session.districtMapOpen());
    CHECK(session.routeNotesKey(Key::E) == Session::NotesKey::Taken);
    CHECK(session.notesTab() == NotesTab::Casebook);
    CHECK(session.routeNotesKey(Key::E) == Session::NotesKey::Taken);
    CHECK(session.notesTab() == NotesTab::Sheet);
    CHECK(session.routeNotesKey(Key::Q) == Session::NotesKey::Taken);
    CHECK(session.notesTab() == NotesTab::Casebook);
    // Esc closes from the list; the next Tab reopens where you left off.
    CHECK(session.routeNotesKey(Key::Escape) == Session::NotesKey::Taken);
    CHECK_FALSE(session.notesUp());
    CHECK_FALSE(session.menuOpen());
    session.toggleNotesRemembered();
    CHECK(session.notesTab() == NotesTab::Casebook);
    CHECK(session.routeNotesKey(Key::Tab) == Session::NotesKey::Taken);
    CHECK_FALSE(session.notesUp());
}

TEST_CASE("M opens the notes on the map and closes them from it; the map keeps its own keys") {
    Session session(fresh());
    standUp(session);
    session.toggleNotes(NotesTab::Map);
    REQUIRE(session.notesUp());
    CHECK(session.notesTab() == NotesTab::Map);
    // An arrow is the map's cursor: not the notes' to answer.
    CHECK(session.routeNotesKey(Key::Down) == Session::NotesKey::Pass);
    CHECK(session.routeNotesKey(Key::M) == Session::NotesKey::Taken);
    CHECK_FALSE(session.notesUp());
}

TEST_CASE("the opening page is not held still: walking is what puts it down") {
    Session session(fresh());
    REQUIRE(session.firstRun());
    REQUIRE(session.notesUp());
    CHECK(session.notesTab() == NotesTab::Casebook);
    CHECK_FALSE(session.notesPausesWorld());
}

TEST_CASE("the pack lists, filters by the game's categories, sorts, wears and drops") {
    Session session(fresh());
    standUp(session);
    sim::Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("coat"));
    REQUIRE(tavern.giveItem("cudgel"));
    REQUIRE(tavern.giveItem("knife"));
    REQUIRE(tavern.giveItem("rope"));
    session.openNotes(NotesTab::Pack);
    REQUIRE(session.notesTab() == NotesTab::Pack);
    const NotesView& all = session.notesView(1280, 720);
    REQUIRE(all.table.rows.size() >= 4);
    CHECK(all.filters.size() == static_cast<std::size_t>(kPackFilterCount));
    CHECK(all.filters[1] == "ARMS");

    // NAME A-Z by default.
    for (std::size_t i = 1; i < all.table.rows.size(); ++i) {
        CHECK(all.table.rows[i - 1].cells[0] <= all.table.rows[i].cells[0]);
    }
    // Z walks the sort: WT, heaviest first.
    CHECK(session.routeNotesKey(Key::Z) == Session::NotesKey::Taken);
    CHECK(session.notesSortColumn() == 2);
    const NotesView& byWeight = session.notesView(1280, 720);
    for (std::size_t i = 1; i < byWeight.table.rows.size(); ++i) {
        CHECK(std::stoi(byWeight.table.rows[i - 1].cells[2]) >=
              std::stoi(byWeight.table.rows[i].cells[2]));
    }
    // A click on the same head flips it.
    session.sortNotesBy(2);
    CHECK_FALSE(session.notesSortDescending());

    // ARMS: the two weapons and nothing else.
    session.setNotesFilter(1);
    const NotesView& arms = session.notesView(1280, 720);
    REQUIRE(arms.table.rows.size() == 2);
    for (const NotesRow& row : arms.table.rows) {
        const sim::ItemDef* thing = tavern.items().at(row.ref);
        REQUIRE(thing != nullptr);
        CHECK(sim::itemCategory(*thing) == sim::ItemCategory::Weapon);
    }

    // Wear the first, then the other one shows a live diff against it.
    session.setNotesCursor(0);
    const std::int32_t first = session.notesView(1280, 720).table.rows[0].ref;
    session.notesConfirm();
    CHECK(tavern.kit().isWorn(first));
    const NotesView& worn = session.notesView(1280, 720);
    int other = -1;
    for (std::size_t i = 0; i < worn.table.rows.size(); ++i) {
        if (worn.table.rows[i].ref != first) {
            other = static_cast<int>(i);
        } else {
            CHECK(worn.table.rows[i].marked);
            CHECK(worn.table.rows[i].cells[1] == "HAND");  // named in its slot
        }
    }
    REQUIRE(other >= 0);
    session.setNotesCursor(other);
    const NotesView& diff = session.notesView(1280, 720);
    CHECK_FALSE(diff.detail.compare.empty());
    CHECK(diff.detail.compareTitle.find("AGAINST THE") == 0);
    CHECK_FALSE(diff.note.empty());  // the wear's own answer

    // X drops it: one fewer under ARMS.
    CHECK(session.routeNotesKey(Key::X) == Session::NotesKey::Taken);
    CHECK(session.notesView(1280, 720).table.rows.size() == 1);

    // REMEDIES with none: the empty list says so in its own words.
    session.setNotesFilter(3);
    const NotesView& none = session.notesView(1280, 720);
    CHECK(none.table.rows.empty());
    CHECK(none.table.empty == "NO REMEDIES CARRIED.");
}

TEST_CASE("the grimoire filters by reach, readies a link, and lists what holds on you") {
    Session session(fresh());
    standUp(session);
    learn(session, "warm_the_hands");
    learn(session, "lend_the_warmth");
    learn(session, "steady_the_hand");
    session.openNotes(NotesTab::Grimoire);
    REQUIRE(session.notesTab() == NotesTab::Grimoire);
    CHECK(session.notesView(1280, 720).table.rows.size() == 3);
    session.setNotesFilter(3);  // ON YOURSELF
    CHECK(session.notesView(1280, 720).table.rows.size() == 2);
    session.setNotesFilter(2);  // BY TOUCH
    CHECK(session.notesView(1280, 720).table.rows.size() == 1);
    session.setNotesFilter(1);  // AT A TARGET: nothing learned reaches that far
    const NotesView& far = session.notesView(1280, 720);
    CHECK(far.table.rows.empty());
    CHECK_FALSE(far.table.empty.empty());

    session.setNotesFilter(0);
    session.setNotesCursor(2);
    session.notesConfirm();
    const sim::Spell* ready = session.tavern().equippedSpell();
    REQUIRE(ready != nullptr);
    CHECK(ready->id == session.tavern().dialogue().grimoire().spells()[2].id);
    const NotesView& readied = session.notesView(1280, 720);
    CHECK(readied.table.rows[2].marked);
    CHECK(readied.detail.alert == "READY IN THE HAND");
    CHECK_FALSE(readied.detail.facts.empty());

    // A digit puts it in a quick slot, the same digit takes it out.
    session.notesBindSlot(3);
    CHECK(session.tavern().slotSpell(3) != nullptr);
    session.notesBindSlot(3);
    CHECK(session.tavern().slotSpell(3) == nullptr);

    session.setNotesFilter(kGrimoireFilterHeld);
    const NotesView& held = session.notesView(1280, 720);
    CHECK(held.table.rows.size() == session.tavern().heldEffects().size());
    if (held.table.rows.empty()) {
        CHECK(held.table.empty == "NOTHING HOLDS ON YOU NOW.");
    }
}

TEST_CASE("the sheet names attributes, major and minor skills with progress, standing and the ward") {
    Session session(fresh());
    standUp(session);
    session.openNotes(NotesTab::Sheet);
    const NotesView& view = session.notesView(1280, 720);
    REQUIRE(view.sheet[0].size() >= 5);
    CHECK(view.sheet[0][0].label == "ATTRIBUTES");
    bool major = false;
    for (const NotesSheetRow& row : view.sheet[1]) {
        major = major || row.label == "MAJOR SKILLS";
        // NO LEVELS (R5): no skill row says LV.
        CHECK(row.label.find(" LV") == std::string::npos);
        if (row.kind == NotesSheetRow::Kind::Bar) {
            CHECK(row.total > 0);
            CHECK(row.filled <= row.total);
        }
    }
    CHECK(major);
    bool ward = false;
    for (const NotesSheetRow& row : view.sheet[2]) {
        ward = ward || row.label == "THE WARD";
    }
    CHECK(ward);
}

TEST_CASE("the casebook's lists: open, closed, and the letters, each with its own empty words") {
    Session session(fresh());
    standUp(session);
    session.openNotes(NotesTab::Casebook);
    REQUIRE(session.notesTab() == NotesTab::Casebook);
    const NotesView& open = session.notesView(1280, 720);
    CHECK(open.filters.size() == static_cast<std::size_t>(kCaseFilterCount));
    if (open.table.rows.empty()) {
        CHECK(open.table.empty == "NO CASE OPEN.");
    } else {
        // ENTER steps into the case's log; Esc steps back out, not shut.
        session.notesConfirm();
        if (session.notesLogFocus()) {
            CHECK(session.routeNotesKey(Key::Escape) == Session::NotesKey::Taken);
            CHECK_FALSE(session.notesLogFocus());
            CHECK(session.notesUp());
        }
    }
    session.setNotesFilter(kCaseFilterClosed);
    CHECK(session.notesView(1280, 720).table.rows.empty());
    CHECK(session.notesView(1280, 720).table.empty == "NOTHING CLOSED YET.");
    session.setNotesFilter(kCaseFilterLetters);
    const NotesView& letters = session.notesView(1280, 720);
    if (letters.table.rows.empty()) {
        CHECK(letters.table.empty == "NO LETTERS KEPT.");
    }
}

TEST_CASE("the mouse: a strip tab is a click away, a row is a hover, a column head sorts") {
    Session session(fresh());
    standUp(session);
    REQUIRE(session.tavern().giveItem("coat"));
    REQUIRE(session.tavern().giveItem("rope"));
    session.openNotes(NotesTab::Sheet);
    const NotesLayout l = notesLayout(1280, 720);
    const int packX = stripTabX(l, static_cast<int>(NotesTab::Pack));
    REQUIRE(packX > 0);
    CHECK(session.notesPointer(1280, 720, packX, l.bounds.y + 2, true) ==
          Session::NotesKey::Taken);
    CHECK(session.notesTab() == NotesTab::Pack);
    // The second row, hovered: the cursor moves to it.
    const int rowY = l.interior.y + l.metric.heightOf(l.bodyRow + 2) + 2;
    CHECK(session.notesPointer(1280, 720, l.interior.x + l.metric.widthOf(4), rowY, false) ==
          Session::NotesKey::Taken);
    CHECK(session.notesCursor() == 1);
    // The list's own head row reads as a column, not a row (NAME starts past the mark's two cells).
    const NotesView& view = session.notesView(1280, 720);
    const NotesHit miss = notesHitAt(view, l.interior.x + l.metric.widthOf(3) + 1,
                                     l.interior.y + l.metric.heightOf(l.bodyRow) + 2);
    CHECK(miss.kind == NotesHit::Kind::Column);
    CHECK(miss.index == 0);
}

TEST_CASE("a worn thing is named in its slot: the purse reads TRINKET, AT THE BELT") {
    Session session(fresh());
    standUp(session);
    sim::Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("purse"));
    const std::int32_t purse = tavern.items().indexOf("purse");
    REQUIRE(purse >= 0);
    session.openNotes(NotesTab::Pack);
    const auto rowOf = [&]() {
        const NotesView& view = session.notesView(1280, 720);
        for (std::size_t i = 0; i < view.table.rows.size(); ++i) {
            if (view.table.rows[i].ref == purse) {
                return static_cast<int>(i);
            }
        }
        return -1;
    };
    REQUIRE(rowOf() >= 0);
    session.setNotesCursor(rowOf());
    session.notesConfirm();
    REQUIRE(tavern.kit().isWorn(purse));
    const int at = rowOf();
    REQUIRE(at >= 0);
    session.setNotesCursor(at);
    const NotesView& view = session.notesView(1280, 720);
    CHECK(view.table.rows[static_cast<std::size_t>(at)].cells[1] == "TRINKET");
    REQUIRE_FALSE(view.detail.facts.empty());
    CHECK(view.detail.facts.front().label == "WORN");
    CHECK(view.detail.facts.front().value == "AT THE BELT");
}

TEST_CASE("the frame: the strip's current tab is the amber fill, the page owns the screen") {
    Session session(fresh());
    standUp(session);
    session.openNotes(NotesTab::Pack);
    Framebuffer frame(1280, 720);
    session.drawFrame(frame);
    const NotesLayout l = notesLayout(1280, 720);
    const int x = stripTabX(l, static_cast<int>(NotesTab::Pack));
    const std::uint32_t at = frame.pixels()[frame.index(x - l.metric.cellW() + 1, l.bounds.y + 1)];
    const Rgb accent = panelInk().accent;
    const auto channel = [](std::uint32_t px, int shift) {
        return static_cast<int>((px >> shift) & 0xFFU);
    };
    // Some channel of the fill reads the accent's strong red; the ground's
    // near-black would not.
    const int r = std::max({channel(at, 0), channel(at, 16)});
    CHECK(r > static_cast<int>(accent.r * 255.0F) - 40);
}

TEST_CASE("the page is a kept picture on an opaque ground, and the world stands down under it") {
    Session session(fresh());
    standUp(session);
    CHECK_FALSE(session.notesCoverWorld());
    session.openNotes(NotesTab::Sheet);
    CHECK(session.notesCoverWorld());
    Framebuffer first(1280, 720);
    first.clearTransparent();
    session.drawFrame(first);
    // Edge to edge, the margins included: not a pixel of the world shows.
    CHECK((first.pixels()[first.index(0, 0)] >> 24U) == 0xFFU);
    CHECK((first.pixels()[first.index(1279, 719)] >> 24U) == 0xFFU);
    // The second frame is the same picture, copied.
    Framebuffer second(1280, 720);
    second.clearTransparent();
    session.drawFrame(second);
    CHECK(first.pixels() == second.pixels());
    // The map is drawn on the same opaque ground.
    session.setNotesTab(NotesTab::Map);
    CHECK(session.notesCoverWorld());
    session.closeNotes();
    CHECK_FALSE(session.notesCoverWorld());
}
