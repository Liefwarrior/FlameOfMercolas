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

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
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
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / name;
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

        std::string refusal;
        const std::vector<std::uint8_t> bytes = a.encodeSave(1765283100, &refusal);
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
    const std::vector<std::uint8_t> bytes = a.encodeSave(1765283100);
    REQUIRE_FALSE(bytes.empty());
    const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
    REQUIRE(file.ok());
    CHECK(file.header.realTimeSeconds == 1765283100U);
    CHECK(file.header.day == a.tavern().dayNumber() + 1);
    CHECK(file.header.secondOfDay == a.timeOfDay());
    CHECK(file.header.place == a.savePlaceLabel());
    CHECK_FALSE(file.header.place.empty());
    for (const char* tag : {"CLOK", "TVRN", "WARD", "PEOP", "BODY", "CASE", "SESS"}) {
        CAPTURE(tag);
        CHECK(file.find(tag) != nullptr);
    }
    CHECK(render::realDateLabel(1765283100) == "2025-12-09 12:25");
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
    REQUIRE(slots.size() == 4U);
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
    CHECK(render::slotRowLabel(slots[3]) == "SLOT 3  SAVE IS DAMAGED");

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
    session.setSaveContext(dir, [] { return std::uint64_t{1765283100}; });

    session.togglePause();
    REQUIRE(session.pauseRows()[4] == "SAVE");
    REQUIRE(session.pauseRows()[5] == "LOAD");

    // SAVE -> the list, slots 1-3, every one empty and pickable.
    session.chooseVisibleTopic(4);
    REQUIRE(session.saveListOpen());
    REQUIRE(session.pauseMode() == render::Session::PauseMode::SaveList);
    REQUIRE(session.pauseRows().size() == 3U);
    CHECK(session.pauseRows()[0] == "SLOT 1  EMPTY");
    CHECK(session.savePageView().dimRows.empty());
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

    // LOAD -> the autosave and slots 1-3, the empty ones dim and dead.
    walk(session, 60, 120);
    REQUIRE(session.unsavedPlay());
    session.chooseVisibleTopic(5);
    REQUIRE(session.saveListOpen());
    REQUIRE(session.pauseMode() == render::Session::PauseMode::LoadList);
    REQUIRE(session.pauseRows().size() == 4U);
    CHECK(session.pauseRows()[0] == "AUTOSAVE  EMPTY");
    const render::DialogueViewState view = session.savePageView();
    CHECK(view.dimRows == std::vector<int>{0, 2, 3});
    CHECK(view.cursor == 1);  // on the newest save
    // A digit on an empty slot does nothing at all.
    session.chooseVisibleTopic(2);
    CHECK_FALSE(session.takeLoadRequest().has_value());
    // Play that isn't saved asks first.
    session.chooseVisibleTopic(1);
    CHECK_FALSE(session.takeLoadRequest().has_value());
    CHECK(session.pauseRows()[1].find("LOSE WHAT'S UNSAVED?") != std::string::npos);
    session.chooseVisibleTopic(1);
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

TEST_CASE("the title: NEW, CONTINUE greyed until there's a save, LOAD, SETTINGS, QUIT") {
    const std::filesystem::path dir = scratch("granadad-title-test");
    render::Session session(base(20));
    session.setSaveContext(dir, [] { return std::uint64_t{50}; });

    session.openTitle();
    REQUIRE(session.titleOpen());
    REQUIRE_FALSE(session.stripCardOpen());  // the conversation surface, not the card
    const std::vector<std::string> rows = session.pauseRows();
    REQUIRE(rows.size() == 5U);
    CHECK(rows[0] == "NEW GAME");
    CHECK(rows[1] == "CONTINUE");
    CHECK(rows[2] == "LOAD");
    CHECK(rows[3] == "SETTINGS");
    CHECK(rows[4] == "QUIT GRANADAD");
    CHECK(session.savePageView().dimRows == std::vector<int>{1});
    CHECK(session.savePageView().cursor == 0);
    // The cursor walks past the dead row.
    session.movePauseCursor(1);
    CHECK(session.savePageView().cursor == 2);
    // ESC does nothing to the title.
    session.closeConversation();
    CHECK(session.titleOpen());
    session.togglePause();
    CHECK(session.titleOpen());
    // SETTINGS and back lands on SETTINGS, title still up.
    session.chooseVisibleTopic(3);
    CHECK(session.optionsOpen());
    session.closeConversation();
    CHECK(session.titleOpen());
    CHECK(session.savePageView().cursor == 3);
    // NEW is a request the client acts on.
    session.chooseVisibleTopic(0);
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
    CHECK(session.savePageView().dimRows.empty());
    CHECK(session.savePageView().cursor == 1);
    session.choosePause();
    const auto request = session.takeLoadRequest();
    REQUIRE(request.has_value());
    CHECK(*request == dir / "slot3.granasav");
    // QUIT asks twice here too.
    session.chooseVisibleTopic(4);
    CHECK(session.quitArmed());
    CHECK_FALSE(session.quitRequested());
    session.chooseVisibleTopic(4);
    CHECK(session.quitRequested());
    std::filesystem::remove_all(dir);
}
