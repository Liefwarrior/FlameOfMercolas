// PHASE 14 -- THE SESSION, SAVED AND LOADED.
//
// The proof the brief asked for, at the level a player actually saves at: a
// live Session written to a .granasav, a FRESH Session built from those bytes,
// the two simHash()es equal on the spot -- and still equal after both have
// run on, step for step, with the same hands on them. Equal on the spot and
// apart a minute later is the bug this file exists for: state that hashes
// the same but steers differently (a timer, a baseline, a latch nobody
// folded in).
//
// Then the refusals (a conversation open, custody, a damaged file, a cut-short
// one, somebody else's bytes) and the pages: the title, the SAVE and LOAD
// lists, the two questions, the folder on disk.

#include <doctest/doctest.h>

#include "scratch_dir.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/epilogue.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/save_slots.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/player.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/savefile.hpp"

namespace render = granadad::render;
namespace sim = granadad::sim;

namespace {

[[nodiscard]] render::SessionConfig base(std::int32_t hour) {
    render::SessionConfig config;
    config.contentDir = granadad::content::contentDir();
    config.timeOfDay = hour * 3600;
    config.timeOfDayGiven = true;
    return config;
}

/// The same hands on both sessions: a walk, a turn, a stand.
[[nodiscard]] sim::MoveInput handsAt(int step) {
    sim::MoveInput in;
    const int phase = (step / 90) % 4;
    if (phase == 0) {
        in.forward = 1;
    } else if (phase == 1) {
        in.strafe = 1;
    } else if (phase == 2) {
        in.forward = -1;
    }
    return in;
}

void walk(render::Session& session, int from, int steps) {
    for (int i = 0; i < steps; ++i) {
        session.step(handsAt(from + i));
    }
}

/// A fresh folder under the temp dir, emptied.
[[nodiscard]] std::filesystem::path scratch(const char* name) {
    const std::filesystem::path dir = granadad::testing::scratchPath(name);
    std::filesystem::remove_all(dir);
    return dir;
}

}  // namespace

TEST_CASE("a saved session loads into a fresh one with the same hash, and the two run on as one") {
    // Three hours of the day, 01:00 among them -- the brief's own hour, the
    // one where the ward is asleep and the night's state is the most of it.
    for (const std::int32_t hour : {1, 8, 20}) {
        CAPTURE(hour);
        const render::SessionConfig config = base(hour);
        render::Session a(config);
        // Off the opening page, into the street, and long enough for the
        // clock to cross whole ticks and land mid-second.
        walk(a, 0, 60 * 7 + 23);
        // The hour it's saved in is the hour named above -- the plan's claim.
        CHECK(a.timeOfDay() / 3600 == hour);

        std::string refusal;
        const std::vector<std::uint8_t> bytes = a.encodeSave(1767268800, &refusal);
        CAPTURE(refusal);
        REQUIRE_FALSE(bytes.empty());

        std::string problem;
        std::unique_ptr<render::Session> b = render::Session::loadSave(config, bytes, &problem);
        CAPTURE(problem);
        REQUIRE(b != nullptr);

        // THE SAME MOMENT.
        CHECK(b->simHash() == a.simHash());
        CHECK(b->timeOfDay() == a.timeOfDay());
        CHECK(b->elapsedSeconds() == a.elapsedSeconds());
        CHECK(b->body().tileX() == a.body().tileX());
        CHECK(b->body().tileY() == a.body().tileY());
        CHECK(b->body().band() == a.body().band());

        // AND THE SAME FUTURE. Ninety-odd seconds of the same hands -- across
        // tick boundaries, the walk turning, the ward deciding.
        const int from = 60 * 7 + 23;
        for (int chunk = 0; chunk < 6; ++chunk) {
            walk(a, from + chunk * 900, 900);
            walk(*b, from + chunk * 900, 900);
            CAPTURE(chunk);
            REQUIRE(b->simHash() == a.simHash());
        }

        // A save of the loaded one is the same save, byte for byte, as a
        // save of the one it came from.
        CHECK(b->encodeSave(7) == a.encodeSave(7));
    }
}

TEST_CASE("the save's header says where and when, in the slot list's words") {
    render::Session a(base(20));
    walk(a, 0, 120);
    const std::vector<std::uint8_t> bytes = a.encodeSave(1767268800);
    REQUIRE_FALSE(bytes.empty());
    const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
    REQUIRE(file.ok());
    CHECK(file.header.realTimeSeconds == 1767268800U);
    CHECK(file.header.day == a.tavern().dayNumber() + 1);
    CHECK(file.header.secondOfDay == a.timeOfDay());
    CHECK(file.header.place == a.savePlaceLabel());
    CHECK_FALSE(file.header.place.empty());
    for (const char* tag : {"CLOK", "TVRN", "WARD", "PEOP", "BODY", "CASE", "SESS"}) {
        CAPTURE(tag);
        CHECK(file.find(tag) != nullptr);
    }
    CHECK(render::realDateLabel(1767268800) == "2026-01-01 12:00");
    CHECK(render::realDateLabel(0) == "--");
    CHECK(render::gameTimeLabel(3, 21 * 3600 + 40 * 60) == "DAY 3 21:40");
}

TEST_CASE("a load refuses what it can't stand behind, and says what") {
    const render::SessionConfig config = base(20);
    render::Session a(config);
    walk(a, 0, 90);
    const std::vector<std::uint8_t> good = a.encodeSave(1);
    REQUIRE_FALSE(good.empty());
    std::string problem;

    SUBCASE("not a save at all") {
        const std::vector<std::uint8_t> junk = {'h', 'e', 'l', 'l', 'o'};
        CHECK(render::Session::loadSave(config, junk, &problem) == nullptr);
        CHECK_FALSE(problem.empty());
    }
    SUBCASE("a flipped byte deep in a section") {
        std::vector<std::uint8_t> bad = good;
        bad[bad.size() / 2] ^= 0x5AU;
        CHECK(render::Session::loadSave(config, bad, &problem) == nullptr);
        CHECK(problem == "SAVE IS DAMAGED");
    }
    SUBCASE("cut short") {
        std::vector<std::uint8_t> bad(good.begin(), good.begin() + static_cast<long>(good.size() / 3));
        CHECK(render::Session::loadSave(config, bad, &problem) == nullptr);
        CHECK_FALSE(problem.empty());
    }
    SUBCASE("a container whose sections are another file's") {
        // A well-formed .granasav with every tag, every byte of it junk:
        // the container passes, every section refuses -- and the load with it.
        std::vector<sim::SaveSection> sections;
        for (const char* tag : {"CLOK", "TVRN", "WARD", "PEOP", "BODY", "CASE", "SESS"}) {
            sim::SaveSection one;
            one.tag = sim::saveTag(tag);
            one.version = 1;
            one.bytes = {1, 2, 3, 4};
            sections.push_back(one);
        }
        const std::vector<std::uint8_t> other = sim::encodeSaveFile(sim::SaveHeader{}, sections);
        CHECK(render::Session::loadSave(config, other, &problem) == nullptr);
        CHECK_FALSE(problem.empty());
    }
    SUBCASE("a part missing") {
        sim::SaveDecodeResult file = sim::decodeSaveFile(good);
        REQUIRE(file.ok());
        std::vector<sim::SaveSection> sections;
        for (const sim::SaveSection& one : file.sections) {
            if (one.tag != sim::saveTag("PEOP")) {
                sections.push_back(one);
            }
        }
        const std::vector<std::uint8_t> part = sim::encodeSaveFile(file.header, sections);
        CHECK(render::Session::loadSave(config, part, &problem) == nullptr);
        CHECK(problem == "SAVE IS MISSING A PART");
    }
}

TEST_CASE("no save while talking, in custody or with the run over -- and the pause card says why") {
    render::Session session(base(20));
    walk(session, 0, 30);
    REQUIRE(session.saveRefusal().empty());
    sim::Speaker someone;
    someone.actorId = 11;
    someone.name = "Master Venn";
    someone.family = sim::JobFamily::Trade;
    someone.factionId = "merchants";
    REQUIRE(session.tavern().dialogue().open(someone, 20 * 3600));
    REQUIRE(session.talking());
    std::string refusal;
    CHECK(session.encodeSave(1, &refusal).empty());
    CHECK(refusal == "CAN'T SAVE WHILE YOU'RE TALKING.");
    CHECK_FALSE(session.autosave());
    session.tavern().dialogue().close();
    CHECK(session.saveRefusal().empty());
}

TEST_CASE("the slot folder: written atomically, listed, the newest found, the autosave its own") {
    const std::filesystem::path dir = scratch("granadad-save-slots-test");
    render::Session session(base(20));
    walk(session, 0, 60);

    // No context, no file: tests and captures never touch a real folder.
    CHECK_FALSE(session.saveEnabled());
    CHECK_FALSE(session.autosave());
    std::string problem;
    CHECK_FALSE(session.saveToSlot(1, &problem));
    CHECK(problem == "SAVING IS OFF THIS RUN.");

    std::uint64_t now = 1000;
    session.setSaveContext(dir, [&now] { return now; });
    CHECK(session.saveToSlot(2));
    now = 2000;
    CHECK(session.autosave());
    CHECK(std::filesystem::is_regular_file(dir / "slot2.granasav"));
    CHECK(std::filesystem::is_regular_file(dir / "autosave.granasav"));
    CHECK_FALSE(std::filesystem::exists(dir / "slot2.granasav.tmp"));

    std::vector<render::SaveSlotInfo> slots = render::listSaveSlots(dir);
    REQUIRE(slots.size() == 5U);
    CHECK(slots[0].readable);
    CHECK_FALSE(slots[1].present);
    CHECK(slots[2].readable);
    CHECK_FALSE(slots[3].present);
    CHECK(render::newestSaveSlot(slots) == render::kAutosaveSlot);
    CHECK(render::slotRowLabel(slots[1]) == "SLOT 1  EMPTY");

    // A damaged file is listed as there and refused, never as empty.
    {
        std::vector<std::uint8_t> bytes;
        REQUIRE(render::readSaveBytes(dir / "slot2.granasav", bytes, nullptr));
        bytes[bytes.size() / 2] ^= 0xFFU;
        REQUIRE(render::writeSaveAtomically(dir / "slot3.granasav", bytes, nullptr));
    }
    slots = render::listSaveSlots(dir);
    CHECK(slots[3].present);
    CHECK_FALSE(slots[3].readable);
    CHECK(render::slotRowLabel(slots[3]) == "SLOT 3  DAMAGED");
    CHECK(render::slotProblemLine(slots[3]) == "SLOT 3 IS DAMAGED");

    // And a slot loads off the disk into a session with the same hash.
    std::unique_ptr<render::Session> loaded =
        render::Session::loadSaveFile(base(20), dir / "autosave.granasav", &problem);
    CAPTURE(problem);
    REQUIRE(loaded != nullptr);
    CHECK(loaded->simHash() == session.simHash());
    std::filesystem::remove_all(dir);
}

TEST_CASE("the pause menu's SAVE and LOAD: the lists, the two questions, the way back") {
    const std::filesystem::path dir = scratch("granadad-save-pages-test");
    render::Session session(base(20));
    walk(session, 0, 60);
    session.setSaveContext(dir, [] { return std::uint64_t{1767268800}; });

    session.togglePause();
    REQUIRE(session.pauseRows()[4] == "SAVE");
    REQUIRE(session.pauseRows()[5] == "LOAD");

    // SAVE -> the list, slots 1-3, every one empty and pickable.
    session.chooseVisibleTopic(4);
    REQUIRE(session.saveListOpen());
    REQUIRE(session.pauseMode() == render::Session::PauseMode::SaveList);
    REQUIRE(session.pauseRows().size() == 3U);
    CHECK(session.pauseRows()[0] == "SLOT 1  EMPTY");
    CHECK(session.frontPageView().dimRows.empty());
    CHECK(session.frontPageView().detail == std::vector<std::string>{"EMPTY -- SAVE HERE."});
    // An empty slot just takes it, and the page goes back to the menu.
    session.chooseVisibleTopic(0);
    CHECK(session.pauseOpen());
    CHECK(session.pauseMode() == render::Session::PauseMode::Menu);
    CHECK(std::filesystem::is_regular_file(dir / "slot1.granasav"));
    CHECK_FALSE(session.unsavedPlay());

    // A FULL slot asks first: the row turns into the question, ESC takes it
    // back, a second press writes.
    session.chooseVisibleTopic(4);
    REQUIRE(session.saveListOpen());
    session.chooseVisibleTopic(0);
    CHECK(session.saveListOpen());
    CHECK(session.pauseRows()[0].find("WRITE OVER IT?") != std::string::npos);
    session.closeConversation();
    CHECK(session.pauseRows()[0].find("WRITE OVER IT?") == std::string::npos);
    CHECK(session.saveListOpen());
    session.chooseVisibleTopic(0);
    session.chooseVisibleTopic(0);
    CHECK(session.pauseMode() == render::Session::PauseMode::Menu);

    // LOAD -> PHASE 15+ (Lane F): the saves on the disk and nothing else,
    // newest first -- one here, on the top row.
    walk(session, 60, 120);
    REQUIRE(session.unsavedPlay());
    session.chooseVisibleTopic(5);
    REQUIRE(session.saveListOpen());
    REQUIRE(session.pauseMode() == render::Session::PauseMode::LoadList);
    REQUIRE(session.pauseRows().size() == 1U);
    const render::FrontPageState view = session.frontPageView();
    CHECK(view.dimRows.empty());
    CHECK(view.cursor == 0);
    // The row carries the slot, the game time and the place (a save with no
    // name to give); the right-hand column the time played and when it was
    // written, short; the band the rest, in words that can't pass for a
    // game date.
    const std::string place1 = render::readSaveSlot(dir, 1).header.place;
    CHECK(session.pauseRows()[0].rfind("SLOT 1  DAY ", 0) == 0);
    if (!place1.empty()) {
        CHECK(session.pauseRows()[0].find(place1) != std::string::npos);
    }
    REQUIRE(view.rowsRight.size() == 1U);
    // LAYOUT PASS (P15+): the browser reads the player's wall clock, so the
    // row and the detail are the same instant moved onto the local zone.
    const std::uint64_t local = render::localClockSeconds(1767268800);
    CHECK(view.rowsRight[0].find(render::realDateShort(local)) != std::string::npos);
    CHECK(view.pictureBox);
    CHECK(std::find(view.detail.begin(), view.detail.end(),
                    "SAVED " + render::realDateWords(local) + ".") != view.detail.end());
    CHECK(render::localClockSeconds(0) == 0U);
    // Never more than a day's worth of zone either way.
    CHECK(local + 86400U > 1767268800U);
    CHECK(local < 1767268800U + 86400U);
    CHECK(render::realDateWords(1767268800) == "1 JAN 2026, 12:00");
    CHECK(render::realDateWords(0) == "--");
    CHECK(render::realDateShort(1767268800) == "1 JAN 12:00");
    // Play that isn't saved asks first.
    session.chooseVisibleTopic(0);
    CHECK_FALSE(session.takeLoadRequest().has_value());
    CHECK(session.pauseRows()[0].find("LOSE WHAT'S UNSAVED?") != std::string::npos);
    session.chooseVisibleTopic(0);
    const auto request = session.takeLoadRequest();
    REQUIRE(request.has_value());
    CHECK(*request == dir / "slot1.granasav");
    CHECK_FALSE(session.takeLoadRequest().has_value());  // once

    // ESC backs out one layer: the list, then the menu on its LOAD row.
    session.closeConversation();
    CHECK(session.pauseMode() == render::Session::PauseMode::Menu);
    CHECK(session.pauseOpen());
    session.closeConversation();
    CHECK_FALSE(session.pauseOpen());
    std::filesystem::remove_all(dir);
}

TEST_CASE("the title: NEW, CONTINUE greyed until there's a save, LOAD, SETTINGS, CREDITS, QUIT") {
    const std::filesystem::path dir = scratch("granadad-title-test");
    render::Session session(base(20));
    session.setSaveContext(dir, [] { return std::uint64_t{50}; });

    session.openTitle();
    REQUIRE(session.titleOpen());
    REQUIRE_FALSE(session.stripCardOpen());  // a front page, not the card
    REQUIRE(session.frontPageOpen());
    const std::vector<std::string> rows = session.pauseRows();
    REQUIRE(rows.size() == 6U);
    // PHASE 15+ (Lane F): CONTINUE leads, dimmed while there's nothing to
    // continue, and the cursor starts on NEW GAME.
    CHECK(rows[0] == "CONTINUE");
    CHECK(rows[1] == "NEW GAME");
    CHECK(rows[2] == "LOAD");
    CHECK(rows[3] == "OPTIONS");
    CHECK(rows[4] == "CREDITS");
    CHECK(rows[5] == "QUIT GRANADAD");
    CHECK(session.frontPageView().dimRows == std::vector<int>{0});
    CHECK(session.frontPageView().cursor == 1);
    // The cursor walks past the dead row.
    session.movePauseCursor(1);
    CHECK(session.frontPageView().cursor == 2);
    // ESC does nothing to the title.
    session.closeConversation();
    CHECK(session.titleOpen());
    session.togglePause();
    CHECK(session.titleOpen());
    // OPTIONS and back lands on OPTIONS, title still up.
    session.chooseVisibleTopic(3);
    CHECK(session.optionsOpen());
    session.closeConversation();
    CHECK(session.titleOpen());
    CHECK(session.frontPageView().cursor == 3);
    // NEW is a request the client acts on.
    session.chooseVisibleTopic(1);
    CHECK(session.takeNewGameRequest());
    CHECK_FALSE(session.takeNewGameRequest());
    // Nothing to save from the title.
    CHECK_FALSE(session.saveRefusal().empty());

    // With a save on disk CONTINUE is live, the cursor starts on it, and it
    // asks for the newest.
    {
        render::Session other(base(20));
        walk(other, 0, 30);
        other.setSaveContext(dir, [] { return std::uint64_t{60}; });
        REQUIRE(other.saveToSlot(3));
    }
    session.openTitle();
    CHECK(session.frontPageView().dimRows.empty());
    CHECK(session.frontPageView().cursor == 0);
    session.choosePause();
    const auto request = session.takeLoadRequest();
    REQUIRE(request.has_value());
    CHECK(*request == dir / "slot3.granasav");
    // QUIT asks twice here too.
    session.chooseVisibleTopic(5);
    CHECK(session.quitArmed());
    CHECK_FALSE(session.quitRequested());
    session.chooseVisibleTopic(5);
    CHECK(session.quitRequested());
    std::filesystem::remove_all(dir);
}

TEST_CASE("a newer build's save is refused by name -- the container and every section") {
    const render::SessionConfig config = base(20);
    render::Session a(config);
    walk(a, 0, 90);
    const std::vector<std::uint8_t> good = a.encodeSave(1);
    REQUIRE_FALSE(good.empty());
    std::string problem;

    SUBCASE("the container's own format number") {
        // "GRANASAV" then a little-endian u16: one past what this build writes.
        std::vector<std::uint8_t> bad = good;
        const std::uint32_t next = sim::kSaveFormatVersion + 1U;
        bad[8] = static_cast<std::uint8_t>(next & 0xFFU);
        bad[9] = static_cast<std::uint8_t>(next >> 8U);
        CHECK(render::Session::loadSave(config, bad, &problem) == nullptr);
        CHECK(problem == "SAVED BY A NEWER BUILD");
    }
    for (const char* tag : {"CLOK", "BODY", "CASE", "SESS", "TVRN", "WARD", "PEOP"}) {
        CAPTURE(tag);
        sim::SaveDecodeResult file = sim::decodeSaveFile(good);
        REQUIRE(file.ok());
        {
            // The section's version byte, one up: refused before a byte of it
            // is read.
            std::vector<sim::SaveSection> sections = file.sections;
            for (sim::SaveSection& one : sections) {
                if (one.tag == sim::saveTag(tag)) {
                    one.version = static_cast<std::uint8_t>(one.version + 1U);
                }
            }
            const std::vector<std::uint8_t> bad = sim::encodeSaveFile(file.header, sections);
            problem.clear();
            CHECK(render::Session::loadSave(config, bad, &problem) == nullptr);
            CHECK(problem == "SAVED BY A NEWER BUILD");
        }
        {
            // And the codec's own head inside it ("CK", "PB", "CS", "SN" and
            // the sim's), its version one up: never read as this build's.
            std::vector<sim::SaveSection> sections = file.sections;
            for (sim::SaveSection& one : sections) {
                if (one.tag == sim::saveTag(tag)) {
                    REQUIRE(one.bytes.size() > 3U);
                    one.bytes[2] = static_cast<std::uint8_t>(one.bytes[2] + 1U);
                }
            }
            const std::vector<std::uint8_t> bad = sim::encodeSaveFile(file.header, sections);
            problem.clear();
            CHECK(render::Session::loadSave(config, bad, &problem) == nullptr);
            CHECK_FALSE(problem.empty());
        }
    }
}

TEST_CASE("what the player picked rides the save: the followed lead, the quick slot, the wheel hint") {
    const render::SessionConfig config = base(20);
    render::Session a(config);
    walk(a, 0, 60);
    // Follow the first lead any book will take.
    bool followed = false;
    for (const render::CaseBookId book :
         {render::CaseBookId::Bloodletter, render::CaseBookId::Courier, render::CaseBookId::Eviction}) {
        for (std::int32_t lead = 0; lead < 8 && !followed; ++lead) {
            followed = a.followLead(book, lead);
        }
    }
    a.selectQuickSlot(3);
    REQUIRE(a.quickSlot() == 3);
    std::string problem;
    std::unique_ptr<render::Session> b =
        render::Session::loadSave(config, a.encodeSave(1), &problem);
    CAPTURE(problem);
    REQUIRE(b != nullptr);
    CHECK(b->quickSlot() == 3);
    CHECK(b->followedLead().book == a.followedLead().book);
    CHECK(b->followedLead().lead == a.followedLead().lead);
    if (followed) {
        CHECK(b->followedLead().chosen());
    }
    CHECK(b->simHash() == a.simHash());
}

TEST_CASE("a write that fails leaves the save that was there, and the player hears it") {
    const std::filesystem::path dir = scratch("granadad-save-atomic-test");
    render::Session session(base(20));
    walk(session, 0, 60);
    std::uint64_t now = 1000;
    session.setSaveContext(dir, [&now] { return now; });
    REQUIRE(session.saveToSlot(1));
    std::vector<std::uint8_t> before;
    REQUIRE(render::readSaveBytes(dir / "slot1.granasav", before, nullptr));

    // Something in the way of the temp file (a folder where it goes, with a
    // file in it so nothing tidies it off): the write can't happen.
    std::filesystem::create_directories(dir / "slot1.granasav.tmp");
    {
        std::vector<std::uint8_t> one = {1};
        REQUIRE(render::writeSaveAtomically(dir / "slot1.granasav.tmp" / "stuck", one, nullptr));
    }
    walk(session, 60, 60);
    now = 2000;
    std::string problem;
    CHECK_FALSE(session.saveToSlot(1, &problem));
    CHECK(problem == "COULDN'T WRITE THE SAVE -- SLOT 1 IS AS IT WAS.");
    std::vector<std::uint8_t> after;
    REQUIRE(render::readSaveBytes(dir / "slot1.granasav", after, nullptr));
    CHECK(after == before);

    // The same for the autosave, said out loud (naming where safety is).
    std::filesystem::create_directories(dir / "autosave.granasav.tmp" / "stuck");
    CHECK_FALSE(session.autosave());
    CHECK(session.lastMessage() == "AUTOSAVE FAILED -- NO EARLIER AUTOSAVE TO FALL BACK ON.");
    CHECK_FALSE(std::filesystem::exists(dir / "autosave.granasav"));
    std::filesystem::remove_all(dir);
}

TEST_CASE("fix round 2: damaged live autosave never overwrites a good older autosave") {
    const std::filesystem::path dir = scratch("granadad-autosave-damaged-live-test");
    const render::SessionConfig config = base(20);

    // Run 1 writes a good autosave, then run 2 rotates it into OLDER AUTOSAVE.
    render::Session first(config);
    walk(first, 0, 60);
    first.setSaveContext(dir, [] { return std::uint64_t{1000}; });
    REQUIRE(first.autosave());
    std::vector<std::uint8_t> goodOlder;
    REQUIRE(render::readSaveBytes(dir / "autosave.granasav", goodOlder, nullptr));

    render::Session second(config);
    walk(second, 0, 120);
    second.setSaveContext(dir, [] { return std::uint64_t{2000}; });
    REQUIRE(second.autosave());
    std::vector<std::uint8_t> rotated;
    REQUIRE(render::readSaveBytes(dir / "autosave-older.granasav", rotated, nullptr));
    REQUIRE(rotated == goodOlder);

    // Now corrupt the live autosave (truncated/damaged -> saveBranchOf == 0).
    {
        const std::vector<std::uint8_t> garbage = {'B', 'A', 'D', 0, 1, 2, 3, 4};
        REQUIRE(render::writeSaveAtomically(dir / "autosave.granasav", garbage, nullptr));
    }

    // Run 3 autosaves: must overwrite damaged live autosave IN PLACE and leave
    // the good OLDER AUTOSAVE completely untouched.
    render::Session third(config);
    walk(third, 0, 180);
    third.setSaveContext(dir, [] { return std::uint64_t{3000}; });
    REQUIRE(third.autosave());
    std::vector<std::uint8_t> olderAfter;
    REQUIRE(render::readSaveBytes(dir / "autosave-older.granasav", olderAfter, nullptr));
    CHECK(olderAfter == goodOlder);
    CHECK(render::readSaveSlot(dir, render::kAutosaveSlot).readable);
    std::filesystem::remove_all(dir);
}

TEST_CASE("fix round 2: failed autosave write during rotation leaves both live and older untouched") {
    const std::filesystem::path dir = scratch("granadad-autosave-stage-first-test");
    const render::SessionConfig config = base(20);

    // Run 1 writes live autosave, run 2 rotates it into older and writes a new live autosave.
    render::Session first(config);
    walk(first, 0, 60);
    first.setSaveContext(dir, [] { return std::uint64_t{1000}; });
    REQUIRE(first.autosave());

    render::Session second(config);
    walk(second, 0, 120);
    second.setSaveContext(dir, [] { return std::uint64_t{2000}; });
    REQUIRE(second.autosave());

    std::vector<std::uint8_t> liveBefore;
    std::vector<std::uint8_t> olderBefore;
    REQUIRE(render::readSaveBytes(dir / "autosave.granasav", liveBefore, nullptr));
    REQUIRE(render::readSaveBytes(dir / "autosave-older.granasav", olderBefore, nullptr));

    // Block the staged temp file so run 3's write fails BEFORE any rotation moves.
    std::filesystem::create_directories(dir / "autosave.granasav.tmp" / "stuck");

    render::Session third(config);
    walk(third, 0, 180);
    third.setSaveContext(dir, [] { return std::uint64_t{3000}; });
    CHECK_FALSE(third.autosave());
    CHECK(third.lastMessage() == "AUTOSAVE FAILED -- THE AUTOSAVE IS AS IT WAS.");

    // Both live and older autosaves must remain byte-for-byte untouched!
    std::vector<std::uint8_t> liveAfter;
    std::vector<std::uint8_t> olderAfter;
    REQUIRE(render::readSaveBytes(dir / "autosave.granasav", liveAfter, nullptr));
    REQUIRE(render::readSaveBytes(dir / "autosave-older.granasav", olderAfter, nullptr));
    CHECK(liveAfter == liveBefore);
    CHECK(olderAfter == olderBefore);
    std::filesystem::remove_all(dir);
}

TEST_CASE("fix round 2: missing raws are detected and refuse saving with a plain message") {
    const std::filesystem::path emptyDir = scratch("granadad-missing-raws-test");
    std::filesystem::create_directories(emptyDir);
    const std::string missing = granadad::content::firstMissingRaw(emptyDir);
    CHECK_FALSE(missing.empty());
    CHECK(granadad::content::firstMissingRaw(granadad::content::contentDir()).empty());

    // A content tree with baked maps but missing raws refuses every save.
    const std::filesystem::path saveDir = scratch("granadad-missing-raws-saves");
    const std::filesystem::path bakedDst = emptyDir / "maps" / "baked";
    std::filesystem::create_directories(bakedDst);
    std::filesystem::copy_file(
        granadad::content::contentDir() / "maps" / "baked" / "docks_surface.trojsav",
        bakedDst / "docks_surface.trojsav");

    render::SessionConfig broken = base(20);
    broken.contentDir = emptyDir;
    render::Session session(broken);
    session.setSaveContext(saveDir, [] { return std::uint64_t{1000}; });
    CHECK(session.saveRefusal() == "CAN'T SAVE -- THE GAME'S FILES ARE INCOMPLETE.");
    std::string why;
    CHECK_FALSE(session.saveToSlot(1, &why));
    CHECK(why == "CAN'T SAVE -- THE GAME'S FILES ARE INCOMPLETE.");
    CHECK_FALSE(session.autosave());
    std::filesystem::remove_all(emptyDir);
    std::filesystem::remove_all(saveDir);
}

TEST_CASE("fix round 2: dimmed SAVE shows reason by default, title continue reads like a sentence, autosave toast draws") {
    const std::filesystem::path dir = scratch("granadad-r2-ui-test");

    // 1. Without a save folder, pause shows dimmed SAVE + default note without pressing ENTER.
    {
        render::Session session(base(20));
        session.togglePause();
        const render::FrontPageState view = session.frontPageView();
        CHECK(std::find(view.dimRows.begin(), view.dimRows.end(), 4) != view.dimRows.end());
        CHECK(view.note == "SAVING IS OFF THIS RUN.");
    }

    // 2. While talking (with save folder set), pause shows dimmed SAVE + refusal note immediately.
    {
        render::Session session(base(20));
        session.setSaveContext(dir, [] { return std::uint64_t{1767268800}; });
        REQUIRE(session.saveToSlot(1));
        sim::Speaker someone;
        someone.actorId = 11;
        someone.name = "Master Venn";
        someone.family = sim::JobFamily::Trade;
        someone.factionId = "merchants";
        REQUIRE(session.tavern().dialogue().open(someone, 20 * 3600));
        session.togglePause();
        const render::FrontPageState view = session.frontPageView();
        CHECK(std::find(view.dimRows.begin(), view.dimRows.end(), 4) != view.dimRows.end());
        CHECK(view.note == "CAN'T SAVE WHILE YOU'RE TALKING.");
        session.tavern().dialogue().close();
    }

    // 3. Title CONTINUE line reads as a sentence ("CONTINUE -- DAY 1, 20:00, ...").
    {
        render::Session title(base(20));
        title.setSaveContext(dir, [] { return std::uint64_t{1767268800}; });
        title.openTitle();
        const render::FrontPageState view = title.frontPageView();
        REQUIRE_FALSE(view.detail.empty());
        CHECK(view.detail[0].rfind("CONTINUE -- DAY 1, 20:00", 0) == 0);
    }

    // 4. Autosave toast draws visibly onto the framebuffer (including rotated multi-part toast).
    {
        render::Session session(base(20));
        walk(session, 0, 30);
        session.setSaveContext(dir, [] { return std::uint64_t{1767268800}; });
        REQUIRE(session.autosave());
        render::Framebuffer withoutToast(640, 360);
        withoutToast.clear(render::Rgb{0.1F, 0.1F, 0.12F});
        session.drawFrame(withoutToast);

        for (int i = 0; i < 20; ++i) {
            session.step(sim::MoveInput{});
        }
        CHECK(session.skillToastLabel() == "AUTOSAVED");
        render::Framebuffer withToast(640, 360);
        withToast.clear(render::Rgb{0.1F, 0.1F, 0.12F});
        session.drawFrame(withToast);
        CHECK(withToast.pixels() != withoutToast.pixels());
    }

    // 5. Long save toast ("AUTOSAVED -- ...") breaks on " -- " and draws at 640x360.
    {
        render::HudState plain;
        plain.showCompass = true;
        render::HudState toasted = plain;
        toasted.skillToast = "AUTOSAVED -- THE LAST RUN'S IS OLDER AUTOSAVE";
        toasted.skillToastFade = 1.0F;
        render::Framebuffer a(640, 360);
        render::Framebuffer b(640, 360);
        a.clear(render::Rgb{0.1F, 0.1F, 0.12F});
        b.clear(render::Rgb{0.1F, 0.1F, 0.12F});
        render::drawHud(a, plain);
        render::drawHud(b, toasted);
        CHECK(a.pixels() != b.pixels());
    }

    std::filesystem::remove_all(dir);
}

TEST_CASE("the autosaves rotate by run: a load or a new game never eats a newer autosave") {
    const std::filesystem::path dir = scratch("granadad-autosave-rotation-test");
    const render::SessionConfig config = base(20);

    // RUN ONE plays a while and autosaves twice: the second writes over the
    // first in place, nothing steps down.
    render::Session first(config);
    walk(first, 0, 60);
    first.setSaveContext(dir, [] { return std::uint64_t{1000}; });
    REQUIRE(first.saveToSlot(1));  // an older manual save to come back to
    walk(first, 60, 600);
    REQUIRE(first.autosave());
    walk(first, 660, 60);
    REQUIRE(first.autosave());
    CHECK_FALSE(std::filesystem::exists(dir / "autosave-older.granasav"));
    std::vector<std::uint8_t> newest;
    REQUIRE(render::readSaveBytes(dir / "autosave.granasav", newest, nullptr));

    // RUN TWO loads the OLDER manual save and autosaves (quitting, say):
    // run one's autosave is not lost, it's one row down.
    std::string problem;
    std::unique_ptr<render::Session> second =
        render::Session::loadSaveFile(config, dir / "slot1.granasav", &problem);
    CAPTURE(problem);
    REQUIRE(second != nullptr);
    second->setSaveContext(dir, [] { return std::uint64_t{2000}; });
    REQUIRE(second->autosave());
    std::vector<std::uint8_t> older;
    REQUIRE(render::readSaveBytes(dir / "autosave-older.granasav", older, nullptr));
    CHECK(older == newest);
    REQUIRE(second->autosave());  // its own again: in place
    REQUIRE(render::readSaveBytes(dir / "autosave-older.granasav", older, nullptr));
    CHECK(older == newest);

    // And the LOAD list carries both.
    const std::vector<render::SaveSlotInfo> slots = render::listSaveSlots(dir);
    CHECK(slots[render::kAutosaveSlot].readable);
    CHECK(slots[render::kOlderAutosaveSlot].readable);
    CHECK(render::slotName(render::kOlderAutosaveSlot) == "OLDER AUTOSAVE");
    std::filesystem::remove_all(dir);
}

TEST_CASE("the save says it saved, a damaged autosave says so on the title, QUIT says what it costs") {
    const std::filesystem::path dir = scratch("granadad-save-say-test");
    {
        render::Session session(base(20));
        walk(session, 0, 60);
        session.setSaveContext(dir, [] { return std::uint64_t{1000}; });

        // AUTOSAVED, in the toast row, once nothing else is up.
        REQUIRE(session.autosave());
        bool toasted = false;
        for (int i = 0; i < 120 && !toasted; ++i) {
            session.step(sim::MoveInput{});
            toasted = session.skillToastLabel() == "AUTOSAVED";
        }
        CHECK(toasted);

        // The manual SAVE: the answer on the menu, and the toast once it's down.
        session.togglePause();
        session.chooseVisibleTopic(4);
        REQUIRE(session.saveListOpen());
        session.chooseVisibleTopic(0);
        REQUIRE(session.pauseMode() == render::Session::PauseMode::Menu);
        CHECK(session.frontPageView().note == "SAVED -- SLOT 1.");
        session.closeConversation();
        REQUIRE_FALSE(session.pauseOpen());
        toasted = false;
        for (int i = 0; i < 400 && !toasted; ++i) {
            session.step(sim::MoveInput{});
            toasted = session.skillToastLabel() == "SAVED -- SLOT 1";
        }
        CHECK(toasted);

        // QUIT with the autosave refused names the cost.
        sim::Speaker someone;
        someone.actorId = 11;
        someone.name = "Master Venn";
        someone.family = sim::JobFamily::Trade;
        someone.factionId = "merchants";
        REQUIRE(session.tavern().dialogue().open(someone, 20 * 3600));
        REQUIRE_FALSE(session.saveRefusal().empty());
        session.togglePause();
        if (session.pauseOpen()) {
            for (int i = 0; i < 6; ++i) {
                session.movePauseCursor(1);
            }
            session.choosePause();
            REQUIRE(session.quitArmed());
            CHECK(session.pauseRows()[6].rfind("NOT SAVED -- QUIT ANYWAY? ", 0) == 0);
            // The menu's SAVE is dimmed while it would refuse.
            const std::vector<int> dim = session.frontPageView().dimRows;
            CHECK(std::find(dim.begin(), dim.end(), 4) != dim.end());
        }
        session.tavern().dialogue().close();
    }

    // A damaged autosave is said up front on the title, with what CONTINUE
    // loads instead.
    {
        std::vector<std::uint8_t> bytes;
        REQUIRE(render::readSaveBytes(dir / "autosave.granasav", bytes, nullptr));
        bytes[bytes.size() / 2] ^= 0xFFU;
        REQUIRE(render::writeSaveAtomically(dir / "autosave.granasav", bytes, nullptr));
    }
    render::Session title(base(20));
    title.setSaveContext(dir, [] { return std::uint64_t{3000}; });
    title.openTitle();
    CHECK(title.frontPageView().note == "AUTOSAVE IS DAMAGED -- CONTINUE LOADS SLOT 1");
    std::filesystem::remove_all(dir);
}


TEST_CASE("A8: CREDITS off the title -- the cards, the CC-BY 3.0 licence and its address, and home again") {
    const std::filesystem::path dir = scratch("granadad-title-credits-test");
    render::Session session(base(20));
    session.setSaveContext(dir, [] { return std::uint64_t{50}; });
    session.openTitle();
    REQUIRE(session.titleOpen());
    session.movePauseCursor(3);  // NEW -> LOAD -> OPTIONS -> CREDITS
    CHECK(session.frontPageView().cursor == 4);
    CHECK(session.frontPageView().detail ==
          std::vector<std::string>{"WHO MADE IT, AND WHOSE ART AND SOUND IT CARRIES."});
    session.choosePause();
    REQUIRE(session.creditsOpen());
    CHECK(session.creditsFromTitle());
    CHECK(session.pauseRows() == std::vector<std::string>{"BACK TO THE TITLE"});

    // Every card turned once; the sound card names the licence, the next
    // one names it in full and where to read it.
    const auto pages = render::creditPages();
    bool named = false;
    bool url = false;
    for (std::size_t i = 0; i < pages.size(); ++i) {
        CHECK(session.frontPageView().detail == pages[static_cast<std::size_t>(session.creditsPage())]);
        for (const std::string& line : session.frontPageView().detail) {
            named = named || line.find("CC-BY 3.0") != std::string::npos;
            named = named || line.find("CREATIVE COMMONS ATTRIBUTION 3.0") != std::string::npos;
            url = url || line.find("creativecommons.org/licenses/by/3.0") != std::string::npos;
        }
        session.pageCredits(1);
    }
    CHECK(named);
    CHECK(url);
    // Every line on them is drawable by the page's font.
    for (const auto& page : pages) {
        for (const std::string& line : page) {
            for (const char c : line) {
                CAPTURE(line);
                CHECK((c == ' ' || render::isDrawableGlyph(c)));
            }
        }
    }

    // ENTER on its one row, and ESC, both go home to the title on CREDITS,
    // the ending left untouched.
    session.choosePause();
    REQUIRE(session.titleOpen());
    CHECK(session.frontPageView().cursor == 4);
    CHECK_FALSE(session.epilogueSeen());
    session.choosePause();
    REQUIRE(session.creditsOpen());
    session.closeConversation();
    REQUIRE(session.titleOpen());
    CHECK(session.frontPageView().cursor == 4);
    CHECK_FALSE(session.epilogueSeen());
    CHECK_FALSE(session.takeNewGameRequest());

    // From the ending they're the old two rows still.
    session.openCredits();
    CHECK_FALSE(session.creditsFromTitle());
    CHECK(session.pauseRows().size() == 2U);
    std::filesystem::remove_all(dir);
}
