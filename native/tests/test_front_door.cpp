// PHASE 15+ (Lane F) -- THE FRONT DOOR: the difficulty dial, the save
// browser's facts and pictures, the options page's tabs.
//
// The dial is the one piece of this lane the sim sees, so it gets the hard
// proofs: EXACTLY the game as made at 0 (every scale an identity, the hash
// untouched), clamped at the ends, and it rides a save and comes back.

#include <doctest/doctest.h>

#include "scratch_dir.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/front_page.hpp"
#include "granadad/render/options_page.hpp"
#include "granadad/render/save_facts.hpp"
#include "granadad/render/save_slots.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/difficulty.hpp"
#include "granadad/sim/savefile.hpp"
#include "granadad/sim/tavern.hpp"

namespace render = granadad::render;
namespace sim = granadad::sim;

namespace {

[[nodiscard]] render::SessionConfig at(std::int32_t hour) {
    render::SessionConfig config;
    config.contentDir = granadad::content::contentDir();
    config.timeOfDay = hour * 3600;
    config.timeOfDayGiven = true;
    return config;
}

[[nodiscard]] std::filesystem::path scratch(const char* name) {
    const std::filesystem::path dir = granadad::testing::scratchPath(name);
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    return dir;
}

}  // namespace

TEST_CASE("the dial at 0 is the game as made: every scale is the number it was given") {
    for (std::int32_t amount = -3; amount <= 400; ++amount) {
        CHECK(sim::scaleDamageTaken(amount, 0) == amount);
        CHECK(sim::scaleDamageDealt(amount, 0) == amount);
        CHECK(sim::scaleTellSteps(amount, 0) == amount);
    }
    CHECK(sim::difficultyQ8(0, sim::kTakenAtGentleQ8, sim::kTakenAtBrutalQ8) == 256);
}

TEST_CASE("the dial clamps at its ends and scales the right way on each side") {
    CHECK(sim::clampDifficulty(-1000) == sim::kDifficultyMin);
    CHECK(sim::clampDifficulty(1000) == sim::kDifficultyMax);
    CHECK(sim::clampDifficulty(37) == 37);
    // Past the end is the end.
    CHECK(sim::scaleDamageTaken(40, 500) == sim::scaleDamageTaken(40, 100));
    CHECK(sim::scaleDamageTaken(40, -500) == sim::scaleDamageTaken(40, -100));
    // The ends are what the header says.
    CHECK(sim::scaleDamageTaken(40, 100) == 80);
    CHECK(sim::scaleDamageTaken(40, -100) == 20);
    CHECK(sim::scaleDamageDealt(40, -100) == 60);
    CHECK(sim::scaleDamageDealt(40, 100) == 30);
    CHECK(sim::scaleTellSteps(40, -100) == 60);
    CHECK(sim::scaleTellSteps(40, 100) == 30);
    // Harder hurts more, never less; a blow never scales to nothing.
    for (std::int32_t dial = -100; dial < 100; dial += 10) {
        CHECK(sim::scaleDamageTaken(9, dial) <= sim::scaleDamageTaken(9, dial + 10));
        CHECK(sim::scaleDamageDealt(9, dial) >= sim::scaleDamageDealt(9, dial + 10));
        CHECK(sim::scaleDamageTaken(1, dial) >= 1);
        CHECK(sim::scaleDamageDealt(1, dial) >= 1);
    }
    // Nothing is still nothing.
    CHECK(sim::scaleDamageTaken(0, 100) == 0);
}

TEST_CASE("the dial's words are plain ones") {
    CHECK(sim::difficultyWord(0) == "FAIR");
    CHECK(sim::difficultyWord(-100) == "GENTLE");
    CHECK(sim::difficultyWord(-40) == "FORGIVING");
    CHECK(sim::difficultyWord(40) == "HARD");
    CHECK(sim::difficultyWord(100) == "BRUTAL");
    CHECK(sim::difficultyLabel(0) == "FAIR");
    CHECK(sim::difficultyLabel(40) == "HARD  +40");
    CHECK(sim::difficultyLabel(-70) == "GENTLE  -70");
}

TEST_CASE("the dial folds into the hash only when it's off the middle") {
    render::Session a(at(20));
    render::Session b(at(20));
    a.stepMany(sim::MoveInput{}, 30);
    b.stepMany(sim::MoveInput{}, 30);
    const std::uint64_t before = a.simHash();
    a.setDifficulty(0);
    CHECK(a.simHash() == before);
    CHECK(a.simHash() == b.simHash());
    a.setDifficulty(40);
    CHECK(a.difficulty() == 40);
    CHECK(a.simHash() != before);
    a.setDifficulty(0);
    CHECK(a.simHash() == before);
    a.setDifficulty(999);
    CHECK(a.difficulty() == 100);
}

TEST_CASE("the dial, the name and the picture ride a save and come back") {
    render::Session a(at(20));
    a.stepMany(sim::MoveInput{}, 120);
    a.setDifficulty(-30);
    a.setCharacterIdentity("SELLA TARBECK", "DOCKHAND");
    render::SaveThumb thumb;
    thumb.width = render::kThumbWidth;
    thumb.height = render::kThumbHeight;
    thumb.rgb.assign(static_cast<std::size_t>(thumb.width * thumb.height * 3), 0);
    for (std::size_t i = 0; i < thumb.rgb.size(); ++i) {
        thumb.rgb[i] = static_cast<std::uint8_t>(i * 7U);
    }
    a.stageSaveThumbnail(render::SaveThumb(thumb));
    const std::vector<std::uint8_t> bytes = a.encodeSave(1767268800);
    REQUIRE_FALSE(bytes.empty());

    // The container is still version 1; the new data is two new sections.
    const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
    REQUIRE(file.ok());
    const std::optional<render::SaveFacts> facts = render::saveFactsOf(file);
    REQUIRE(facts.has_value());
    CHECK(facts->name == "SELLA TARBECK");
    CHECK(facts->calling == "DOCKHAND");
    CHECK(facts->difficulty == -30);
    CHECK(facts->playSeconds == 2);
    const std::optional<render::SaveThumb> back = render::saveThumbOf(file);
    REQUIRE(back.has_value());
    CHECK(back->width == thumb.width);
    CHECK(back->rgb == thumb.rgb);

    std::string problem;
    std::unique_ptr<render::Session> b = render::Session::loadSave(at(20), bytes, &problem);
    REQUIRE(b != nullptr);
    CHECK(b->difficulty() == -30);
    CHECK(b->characterName() == "SELLA TARBECK");
    CHECK(b->simHash() == a.simHash());
    // And both run on together.
    a.stepMany(sim::MoveInput{}, 60);
    b->stepMany(sim::MoveInput{}, 60);
    CHECK(b->simHash() == a.simHash());
}

TEST_CASE("an old save -- no names, no picture -- still loads, with the dial in the middle") {
    render::Session a(at(20));
    a.stepMany(sim::MoveInput{}, 60);
    const std::vector<std::uint8_t> bytes = a.encodeSave(7);
    sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
    REQUIRE(file.ok());
    std::vector<sim::SaveSection> kept;
    for (const sim::SaveSection& one : file.sections) {
        if (one.tag != sim::saveTag(render::kFrontFactsTag) &&
            one.tag != sim::saveTag(render::kThumbTag)) {
            kept.push_back(one);
        }
    }
    REQUIRE(kept.size() < file.sections.size());
    const std::vector<std::uint8_t> old = sim::encodeSaveFile(file.header, kept);
    const sim::SaveDecodeResult oldFile = sim::decodeSaveFile(old);
    REQUIRE(oldFile.ok());
    CHECK_FALSE(render::saveFactsOf(oldFile).has_value());
    CHECK_FALSE(render::saveThumbOf(oldFile).has_value());
    std::string problem;
    std::unique_ptr<render::Session> b = render::Session::loadSave(at(20), old, &problem);
    REQUIRE(b != nullptr);
    CHECK(b->difficulty() == 0);
    CHECK(b->simHash() == a.simHash());
}

TEST_CASE("the facts and the picture refuse bytes they don't understand") {
    render::SaveFacts facts;
    facts.name = "HESK";
    facts.difficulty = 40;
    std::vector<std::uint8_t> bytes = render::encodeSaveFacts(facts);
    REQUIRE(render::decodeSaveFacts(bytes).has_value());
    bytes.push_back(0);  // a trailing byte
    CHECK_FALSE(render::decodeSaveFacts(bytes).has_value());
    bytes.resize(3);  // cut short
    CHECK_FALSE(render::decodeSaveFacts(bytes).has_value());
    render::SaveThumb thumb;
    thumb.width = 4;
    thumb.height = 2;
    thumb.rgb.assign(24, 9);
    std::vector<std::uint8_t> picture = render::encodeSaveThumb(thumb);
    REQUIRE(render::decodeSaveThumb(picture).has_value());
    picture.pop_back();
    CHECK_FALSE(render::decodeSaveThumb(picture).has_value());
}

TEST_CASE("the browser: newest first, the facts in the row, delete asks and then deletes") {
    const std::filesystem::path dir = scratch("granadad-front-browser-test");
    const auto saveAt = [&dir](int slot, std::uint64_t when, const char* name) {
        render::Session one(at(20));
        one.stepMany(sim::MoveInput{}, 30);
        one.setCharacterIdentity(name, "DOCKHAND");
        one.setSaveContext(dir, [when] { return when; });
        return one.saveToSlot(slot);
    };
    REQUIRE(saveAt(1, 1000, "OLDEST"));
    REQUIRE(saveAt(3, 3000, "NEWEST"));
    REQUIRE(saveAt(2, 2000, "MIDDLE"));
    CHECK(render::slotsNewestFirst(render::listSaveSlots(dir)) == std::vector<int>{3, 2, 1});
    CHECK(render::playTimeShort(38 * 60) == "38M");
    CHECK(render::playTimeShort(4 * 3600 + 12 * 60) == "4H 12M");

    render::Session session(at(20));
    session.stepMany(sim::MoveInput{}, 30);
    session.setSaveContext(dir, [] { return std::uint64_t{4000}; });
    REQUIRE(session.saveToSlot(1));  // overwritten: now the newest
    session.togglePause();
    session.movePauseCursor(5);
    session.choosePause();
    REQUIRE(session.pauseMode() == render::Session::PauseMode::LoadList);
    std::vector<std::string> rows = session.pauseRows();
    REQUIRE(rows.size() == 3U);
    CHECK(rows[0].rfind("SLOT 1", 0) == 0);
    CHECK(rows[1].find("NEWEST, DOCKHAND") != std::string::npos);
    CHECK(rows[2].find("MIDDLE") != std::string::npos);
    const render::FrontPageState view = session.frontPageView();
    CHECK(view.pictureBox);
    CHECK(view.rowsRight.size() == 3U);

    // DELETE asks in the row; a move takes it back; asked again and answered,
    // the file goes and the list closes up.
    session.movePauseCursor(1);
    session.deleteSelectedSave();
    CHECK(session.deleteArmed());
    CHECK(session.pauseRows()[1].find("DELETE IT FOR GOOD?") != std::string::npos);
    session.movePauseCursor(0);
    CHECK_FALSE(session.deleteArmed());
    session.deleteSelectedSave();
    session.deleteSelectedSave();
    CHECK_FALSE(std::filesystem::exists(dir / "slot3.granasav"));
    rows = session.pauseRows();
    REQUIRE(rows.size() == 2U);
    CHECK(rows[1].find("MIDDLE") != std::string::npos);
    std::filesystem::remove_all(dir);
}

TEST_CASE("the load list with nothing on the disk says so") {
    const std::filesystem::path dir = scratch("granadad-front-empty-test");
    render::Session session(at(20));
    session.stepMany(sim::MoveInput{}, 30);
    session.setSaveContext(dir, [] { return std::uint64_t{50}; });
    session.togglePause();
    session.movePauseCursor(5);
    session.choosePause();
    REQUIRE(session.saveListOpen());
    CHECK(session.pauseRows().empty());
    const render::FrontPageState view = session.frontPageView();
    CHECK(view.subheading == "NOTHING ON THE DISK");
    REQUIRE_FALSE(view.detail.empty());
    CHECK(view.detail[0] == "NOTHING SAVED YET.");
    std::filesystem::remove_all(dir);
}

TEST_CASE("the options page: four tabs, the cursor walks across them, the dial is on GAME") {
    render::Session session(at(20));
    session.toggleOptions();
    REQUIRE(session.optionsOpen());
    CHECK(session.optionTab() == render::Session::OptionTab::Controls);
    session.stepOptionTab(1);
    CHECK(session.optionTab() == render::Session::OptionTab::Video);
    session.stepOptionTab(-1);
    session.stepOptionTab(-1);  // one tab a press, and it wraps
    CHECK(session.optionTab() == render::Session::OptionTab::Game);
    // Every row is on exactly one tab.
    std::vector<int> seen(static_cast<std::size_t>(render::Session::kOptionRowCount), 0);
    for (int t = 0; t < render::Session::kOptionTabCount; ++t) {
        for (const int row : render::Session::optionTabRows(static_cast<render::Session::OptionTab>(t))) {
            ++seen[static_cast<std::size_t>(row)];
        }
    }
    for (const int n : seen) {
        CHECK(n == 1);
    }
    session.openOptionTab(render::Session::OptionTab::Game);
    session.pointOptionRow(render::Session::kDifficultyRow);
    session.adjustOption(1);
    session.adjustOption(1);
    CHECK(session.difficulty() == 20);
    CHECK(session.controls().difficulty == 20);
    const render::OptionsPageState page = session.optionsPageView();
    CHECK(page.tab == static_cast<int>(render::Session::OptionTab::Game));
    CHECK_FALSE(page.rows.empty());
}

TEST_CASE("rebinding: a key already in use comes off the old action, and the page says so") {
    render::Session session(at(20));
    session.toggleOptions();
    const int swing = render::Session::kSliderRows + static_cast<int>(render::Action::Attack);
    session.pointOptionRow(swing);
    session.chooseOption();
    REQUIRE(session.awaitingKey());
    CHECK(session.optionsPageView().note.find("LISTENING") != std::string::npos);
    const render::Action had = session.controls().actionFor(render::Key::E);
    REQUIRE(had != render::Action::Attack);
    session.bindAwaited(render::Key::E);
    CHECK_FALSE(session.awaitingKey());
    CHECK(session.controls().actionFor(render::Key::E) == render::Action::Attack);
    CHECK(session.optionsPageView().note.find("WAS ON") != std::string::npos);
    // RESET KEYS asks, then puts every key back.
    session.pointOptionRow(render::Session::kResetKeysRow);
    session.chooseOption();
    CHECK(session.controls().actionFor(render::Key::E) == render::Action::Attack);
    session.chooseOption();
    CHECK(session.controls().actionFor(render::Key::E) == had);
}

TEST_CASE("a save that won't open is dimmed, still takes the cursor, and DELETE clears it") {
    const std::filesystem::path dir = scratch("granadad-front-broken-test");
    render::Session session(at(20));
    session.stepMany(sim::MoveInput{}, 30);
    session.setSaveContext(dir, [] { return std::uint64_t{5000}; });
    REQUIRE(session.saveToSlot(1));
    std::vector<std::uint8_t> bytes;
    REQUIRE(render::readSaveBytes(dir / "slot1.granasav", bytes, nullptr));
    bytes.resize(bytes.size() / 2);
    REQUIRE(render::writeSaveAtomically(dir / "slot2.granasav", bytes, nullptr));
    session.togglePause();
    session.movePauseCursor(5);
    session.choosePause();
    REQUIRE(session.pauseMode() == render::Session::PauseMode::LoadList);
    REQUIRE(session.pauseRows().size() == 2U);
    CHECK(session.frontPageView().dimRows == std::vector<int>{1});
    session.movePauseCursor(1);
    CHECK(session.frontPageView().cursor == 1);
    session.choosePause();  // ENTER says why, loads nothing
    CHECK_FALSE(session.takeLoadRequest().has_value());
    session.deleteSelectedSave();
    session.deleteSelectedSave();
    CHECK_FALSE(std::filesystem::exists(dir / "slot2.granasav"));
    CHECK(session.pauseRows().size() == 1U);
    std::filesystem::remove_all(dir);
}

TEST_CASE("the 60 fps rule: a held page is built once, painted once, and composited after") {
    render::Session session(at(20));
    session.toggleOptions();
    REQUIRE(session.optionsOpen());
    // Held: the same kept page, frame after frame -- nothing rebuilt.
    const std::uint64_t first = session.optionsPageCached().revision;
    CHECK(first != 0);
    for (int i = 0; i < 5; ++i) {
        CHECK(session.optionsPageCached().revision == first);
    }
    // A change rebuilds it, once.
    session.moveOptionCursor(1);
    const std::uint64_t moved = session.optionsPageCached().revision;
    CHECK(moved != first);
    CHECK(session.optionsPageCached().revision == moved);

    // The whole overlay at 1920x1080 -- the HUD and the page, every pixel the
    // client uploads -- over a held second. The time is printed for the frames
    // README, never asserted.
    session.stepMany(sim::MoveInput{}, 60);  // the page done sliding in
    render::Framebuffer frame(1920, 1080);
    const std::uint64_t beforeFirst = render::optionsPagePaintCount();
    session.drawFrame(frame);  // the first frame pays the build
    // THE PAGE IS RASTERED ONCE (the first held frame) AND COMPOSITED AFTER.
    // That is the whole optimisation, and it is counted, not timed: a
    // wall clock moves with whatever else the machine is doing.
    CHECK(render::optionsPagePaintCount() == beforeFirst + 1);
    const std::uint64_t held = render::optionsPagePaintCount();
    const auto t0 = std::chrono::steady_clock::now();
    constexpr int kFrames = 60;
    for (int i = 0; i < kFrames; ++i) {
        session.drawFrame(frame);
    }
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() /
        kFrames;
    MESSAGE("the options page, held, draws at 1920x1080 in " << ms << " ms a frame");
    CHECK(render::optionsPagePaintCount() == held);  // kFrames held frames, zero repaints
}

TEST_CASE("the 60 fps rule: the title, held, is built once and painted once") {
    render::Session session(at(20));
    session.openTitle();
    REQUIRE(session.titleOpen());
    const std::uint64_t first = session.frontPageCached().revision;
    CHECK(first != 0);
    CHECK(session.frontPageCached().revision == first);
    session.movePauseCursor(1);
    CHECK(session.frontPageCached().revision != first);
    session.stepMany(sim::MoveInput{}, 60);  // the page done sliding in
    render::Framebuffer frame(1920, 1080);
    const std::uint64_t beforeFirst = render::frontPagePaintCount();
    session.drawFrame(frame);
    // THE PAGE IS RASTERED ONCE (the first held frame) AND COMPOSITED AFTER.
    // That is the whole optimisation, and it is counted, not timed: a
    // wall clock moves with whatever else the machine is doing.
    CHECK(render::frontPagePaintCount() == beforeFirst + 1);
    const std::uint64_t held = render::frontPagePaintCount();
    const auto t0 = std::chrono::steady_clock::now();
    constexpr int kFrames = 60;
    for (int i = 0; i < kFrames; ++i) {
        session.drawFrame(frame);
    }
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() /
        kFrames;
    MESSAGE("the title, held, draws at 1920x1080 in " << ms << " ms a frame");
    CHECK(render::frontPagePaintCount() == held);  // kFrames held frames, zero repaints
}

TEST_CASE("the 60 fps rule: the LOAD list with a picture, held, is painted once") {
    const std::filesystem::path dir = scratch("granadad-front-fps-test");
    render::Session session(at(20));
    session.stepMany(sim::MoveInput{}, 30);
    session.setSaveContext(dir, [] { return std::uint64_t{5000}; });
    render::SaveThumb thumb;
    thumb.width = render::kThumbWidth;
    thumb.height = render::kThumbHeight;
    thumb.rgb.assign(static_cast<std::size_t>(thumb.width * thumb.height * 3), 90);
    session.stageSaveThumbnail(std::move(thumb));
    REQUIRE(session.saveToSlot(1));
    session.togglePause();
    session.movePauseCursor(5);
    session.choosePause();
    REQUIRE(session.saveListOpen());
    REQUIRE(session.frontPageCached().picture != nullptr);
    session.stepMany(sim::MoveInput{}, 60);  // the page done sliding in
    render::Framebuffer frame(1920, 1080);
    const std::uint64_t beforeFirst = render::frontPagePaintCount();
    session.drawFrame(frame);
    // THE PAGE IS RASTERED ONCE (the first held frame) AND COMPOSITED AFTER.
    // That is the whole optimisation, and it is counted, not timed: a
    // wall clock moves with whatever else the machine is doing.
    CHECK(render::frontPagePaintCount() == beforeFirst + 1);
    const std::uint64_t held = render::frontPagePaintCount();
    const auto t0 = std::chrono::steady_clock::now();
    constexpr int kFrames = 60;
    for (int i = 0; i < kFrames; ++i) {
        session.drawFrame(frame);
    }
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() /
        kFrames;
    MESSAGE("the LOAD list, held, draws at 1920x1080 in " << ms << " ms a frame");
    CHECK(render::frontPagePaintCount() == held);  // kFrames held frames, zero repaints
    std::filesystem::remove_all(dir);
}
