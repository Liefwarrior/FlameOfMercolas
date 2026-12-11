// PHASE 15 -- THE SETTINGS ROWS AND THE DOOR.
//
// The OPTIONS page's four new rows (VOLUME, EFFECTS, MUSIC, DAY): the controls
// file round trip, the clamps a hand-edited file goes through, the row
// indices with the bindings starting after them, the step-to-bus-gain table,
// the day length as a clock scale (and the proof that only a non-default one
// moves the world), and the Gull's door heard on a headless engine.

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "granadad/audio/audio_engine.hpp"
#include "granadad/audio/mixer.hpp"
#include "granadad/audio/sound_bank.hpp"
#include "granadad/audio/sound_ids.hpp"
#include "granadad/audio/volume.hpp"
#include "granadad/content/content_dir.hpp"
#include "granadad/render/controls.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/player.hpp"
#include "granadad/sim/tavern.hpp"

using granadad::audio::AudioEngine;
using granadad::audio::Bus;
using granadad::audio::SoundBank;
using granadad::audio::SoundId;
using granadad::render::Action;
using granadad::render::ControlSettings;
using granadad::render::Key;
using granadad::render::Session;
using granadad::render::SessionConfig;
namespace audio = granadad::audio;
namespace content = granadad::content;
namespace render = granadad::render;
namespace sim = granadad::sim;

namespace {

[[nodiscard]] SessionConfig plainConfig() {
    SessionConfig config;
    config.contentDir = content::contentDir();
    return config;
}

/// Walks the options cursor onto `row` the way the arrows do.
void cursorTo(Session& session, int row) {
    for (int guard = 0; guard < 200 && session.optionCursor() != row; ++guard) {
        session.moveOptionCursor(1);
    }
    REQUIRE(session.optionCursor() == row);
}

[[nodiscard]] bool near(float a, float b) {
    const float d = a - b;
    return d < 1.0e-6F && d > -1.0e-6F;
}

}  // namespace

// ---------------------------------------------------------------------------
// the file
// ---------------------------------------------------------------------------

TEST_CASE("the sound and the day ride the controls file and come back as written") {
    ControlSettings mine = ControlSettings::defaults();
    mine.volumeMaster = 7;
    mine.volumeEffects = 3;
    mine.volumeMusic = 0;
    mine.dayMinutes = 120;
    const std::string text = mine.toText();
    CHECK(text.find("set volume 7\n") != std::string::npos);
    CHECK(text.find("set effects 3\n") != std::string::npos);
    CHECK(text.find("set music 0\n") != std::string::npos);
    CHECK(text.find("set day_minutes 120\n") != std::string::npos);

    const ControlSettings back = ControlSettings::fromText(text);
    CHECK(back.volumeMaster == 7);
    CHECK(back.volumeEffects == 3);
    CHECK(back.volumeMusic == 0);
    CHECK(back.dayMinutes == 120);
    CHECK(back.toText() == text);
}

TEST_CASE("a file from before the settings rows reads as full volume and real time") {
    // An older build's file names none of the four; the shipped values stand.
    const ControlSettings old = ControlSettings::fromText("set sensitivity 20\nset fov 100\n");
    CHECK(old.volumeMaster == render::kMaxVolumeStep);
    CHECK(old.volumeEffects == render::kMaxVolumeStep);
    CHECK(old.volumeMusic == render::kMaxVolumeStep);
    CHECK(old.dayMinutes == render::kRealTimeDayMinutes);
    CHECK(ControlSettings::defaults().dayMinutes == 1440);
}

TEST_CASE("a hand-edited file is clamped onto the rows the page can print") {
    const ControlSettings wild = ControlSettings::fromText(
        "set volume 99\nset effects -3\nset music 6\nset day_minutes 100\n");
    CHECK(wild.volumeMaster == 10);
    CHECK(wild.volumeEffects == 0);
    CHECK(wild.volumeMusic == 6);
    CHECK(wild.dayMinutes == 120);  // nearest preset

    // Garbage days read as real time; a tie keeps the longer day; past the
    // top is the top.
    CHECK(ControlSettings::fromText("set day_minutes 0\n").dayMinutes == 1440);
    CHECK(ControlSettings::fromText("set day_minutes -60\n").dayMinutes == 1440);
    CHECK(ControlSettings::fromText("set day_minutes 45\n").dayMinutes == 60);
    CHECK(ControlSettings::fromText("set day_minutes 99999\n").dayMinutes == 1440);
    CHECK(ControlSettings::fromText("set day_minutes 1\n").dayMinutes == 30);
}

// ---------------------------------------------------------------------------
// the day length
// ---------------------------------------------------------------------------

TEST_CASE("every day length is a whole clock scale, and the picker wraps") {
    const std::int32_t scales[] = {1, 2, 4, 12, 24, 48};
    REQUIRE(render::kDayLengthCount == 6);
    for (std::int32_t i = 0; i < render::kDayLengthCount; ++i) {
        const std::int32_t minutes = render::kDayLengths[i].minutes;
        CHECK(render::kRealTimeDayMinutes % minutes == 0);
        CHECK(render::dayLengthScale(minutes) == scales[i]);
        CHECK(render::dayLengthIndex(minutes) == i);
    }
    CHECK(render::dayLengthLabel(1440) == "24 HOURS");
    CHECK(render::dayLengthLabel(30) == "30 MINUTES");
    CHECK(render::stepDayLength(1440, 1) == 720);
    CHECK(render::stepDayLength(1440, -1) == 30);
    CHECK(render::stepDayLength(30, 1) == 1440);
    CHECK(render::stepDayLength(120, 2) == 30);
}

TEST_CASE("the day length moves the world only when it isn't real time") {
    // A session whose clock was set to real time on purpose is the same
    // session as one nobody touched; a 2-hour day ticks the engine twelve
    // times a second and the hash says so.
    Session untouched(plainConfig());
    Session realTime(plainConfig());
    Session quick(plainConfig());
    realTime.setClockScale(render::dayLengthScale(1440));
    quick.setClockScale(render::dayLengthScale(120));
    CHECK(realTime.clockScale() == 1);
    CHECK(quick.clockScale() == 12);
    const sim::MoveInput still{};
    untouched.stepMany(still, 180);
    realTime.stepMany(still, 180);
    quick.stepMany(still, 180);
    CHECK(realTime.simHash() == untouched.simHash());
    CHECK(quick.simHash() != untouched.simHash());

    // Clamped to --clock='s own range.
    quick.setClockScale(0);
    CHECK(quick.clockScale() == 1);
    quick.setClockScale(99999);
    CHECK(quick.clockScale() == 3600);
}

// ---------------------------------------------------------------------------
// the page
// ---------------------------------------------------------------------------

TEST_CASE("the options page: eight slider rows, then every verb, then the front door's three") {
    Session session(plainConfig());
    session.toggleOptions();
    REQUIRE(session.optionsOpen());
    const std::vector<std::string> rows = session.optionRows();
    // PHASE 15+ (Lane F): then WINDOW, DIFFICULTY and RESET KEYS.
    REQUIRE(rows.size() == static_cast<std::size_t>(Session::kOptionRowCount));
    CHECK(Session::kOptionRowCount ==
          Session::kSliderRows + static_cast<int>(render::kActionCount) + 8);
    CHECK(rows[Session::kDifficultyRow] == "DIFFICULTY  FAIR");
    CHECK(Session::kSliderRows == Session::kControlSliderRows + 4);
    CHECK(rows[0].rfind("SENSITIVITY", 0) == 0);
    CHECK(rows[3].rfind("PAD DEADZONE", 0) == 0);
    CHECK(rows[Session::kVolumeRow] == "VOLUME  10");
    CHECK(rows[Session::kEffectsRow] == "EFFECTS  10");
    CHECK(rows[Session::kMusicRow] == "MUSIC  10");
    CHECK(rows[Session::kDayLengthRow] == "DAY LENGTH  24 HOURS");
    // The first binding row sits right after the last slider.
    const std::string first(render::actionLabel(static_cast<Action>(0)));
    CHECK(rows[Session::kSliderRows].rfind(first + "  ", 0) == 0);
    // None of the new rows widens the measured card. The card measures its
    // label column and its value column apart (session_panels.cpp), so the
    // bound is per column: no label wider than PAD DEADZONE, no value wider
    // than the longest day, 30 MINUTES (PHASE 15 F3: DAY LENGTH reads as
    // what it is, and still fits the old label column).
    for (int row = Session::kControlSliderRows; row < Session::kSliderRows; ++row) {
        const std::string& text = rows[static_cast<std::size_t>(row)];
        const std::size_t gap = text.find("  ");
        REQUIRE(gap != std::string::npos);
        CHECK(gap <= std::string("PAD DEADZONE").size());
        CHECK(text.size() - gap - 2 <= std::string("30 MINUTES").size());
    }
}

TEST_CASE("left and right step the new rows, clamped, and the day wraps") {
    Session session(plainConfig());
    session.toggleOptions();
    REQUIRE(session.optionsOpen());

    cursorTo(session, Session::kVolumeRow);
    session.adjustOption(-1);
    CHECK(session.controls().volumeMaster == 9);
    CHECK(session.optionRows()[Session::kVolumeRow] == "VOLUME  9");
    session.adjustOption(1);
    session.adjustOption(1);  // past the top: stays at ten
    CHECK(session.controls().volumeMaster == 10);
    session.chooseOption();   // ENTER is a nudge up, clamped the same
    CHECK(session.controls().volumeMaster == 10);
    CHECK_FALSE(session.awaitingKey());

    cursorTo(session, Session::kEffectsRow);
    for (int i = 0; i < 14; ++i) {
        session.adjustOption(-1);
    }
    CHECK(session.controls().volumeEffects == 0);

    cursorTo(session, Session::kMusicRow);
    for (int i = 0; i < 10; ++i) {
        session.adjustOption(-1);
    }
    CHECK(session.controls().volumeMusic == 0);
    CHECK(session.optionRows()[Session::kMusicRow] == "MUSIC  OFF");

    cursorTo(session, Session::kDayLengthRow);
    CHECK(session.clockScale() == 1);
    session.adjustOption(1);
    CHECK(session.controls().dayMinutes == 720);
    CHECK(session.clockScale() == 2);
    CHECK(session.optionRows()[Session::kDayLengthRow] == "DAY LENGTH  12 HOURS");
    session.adjustOption(-1);
    session.adjustOption(-1);  // wraps from real time to the shortest
    CHECK(session.controls().dayMinutes == 30);
    CHECK(session.clockScale() == 48);
    session.chooseOption();    // ENTER on the last wraps round to the first
    CHECK(session.controls().dayMinutes == 1440);
    CHECK(session.clockScale() == 1);
    CHECK_FALSE(session.awaitingKey());
}

TEST_CASE("a rebind after the new sliders lands on the verb the row names") {
    Session session(plainConfig());
    session.toggleOptions();
    REQUIRE(session.optionsOpen());
    const int swingRow = Session::kSliderRows + static_cast<int>(Action::Attack);
    cursorTo(session, swingRow);
    CHECK(session.optionRows()[static_cast<std::size_t>(swingRow)].rfind("SWING  ", 0) == 0);
    session.chooseOption();
    REQUIRE(session.awaitingKey());
    session.bindAwaited(Key::F);
    CHECK(session.controls().bound(Action::Attack, Key::F));
    // Nothing on the slider rows moved.
    CHECK(session.controls().volumeMaster == 10);
    CHECK(session.controls().dayMinutes == 1440);

    // And a nudge on a binding row does nothing at all.
    const ControlSettings before = session.controls();
    session.adjustOption(1);
    CHECK(session.controls().toText() == before.toText());

    // The first binding row is the first verb, not the DAY row's neighbour.
    cursorTo(session, Session::kSliderRows);
    session.chooseOption();
    REQUIRE(session.awaitingKey());
    session.bindAwaited(Key::G);
    CHECK(session.controls().bound(static_cast<Action>(0), Key::G));
}

// ---------------------------------------------------------------------------
// the buses
// ---------------------------------------------------------------------------

TEST_CASE("the volume steps map onto the buses, and ten is the mix as authored") {
    CHECK(near(audio::volumeStepGain(10), 1.0F));
    CHECK(near(audio::volumeStepGain(0), 0.0F));
    CHECK(near(audio::volumeStepGain(5), 0.25F));
    CHECK(near(audio::volumeStepGain(-4), 0.0F));
    CHECK(near(audio::volumeStepGain(40), 1.0F));
    for (std::int32_t s = 1; s <= audio::kVolumeSteps; ++s) {
        CHECK(audio::volumeStepGain(s) > audio::volumeStepGain(s - 1));
    }

    // Defaults: exactly what a fresh engine already rests at.
    auto fresh = AudioEngine::createNull(5, SoundBank::synthetic());
    for (std::size_t i = 0; i < audio::kBusCount; ++i) {
        const auto bus = static_cast<Bus>(i);
        CHECK(near(audio::settingsBusGain(bus, 10, 10, 10), fresh->mixer().busGain(bus)));
    }

    // Which row drives which bus.
    CHECK(near(audio::settingsBusGain(Bus::Master, 5, 10, 10), 0.25F));
    CHECK(near(audio::settingsBusGain(Bus::Music, 10, 10, 0), 0.0F));
    CHECK(near(audio::settingsBusGain(Bus::Music, 10, 0, 10), 1.0F));
    for (const Bus bus : {Bus::Ambient, Bus::Footsteps, Bus::Ui, Bus::World, Bus::Combat}) {
        CHECK(near(audio::settingsBusGain(bus, 10, 0, 10), 0.0F));
        CHECK(near(audio::settingsBusGain(bus, 0, 10, 0), bus == Bus::Combat
                                                               ? audio::kCombatRestGain
                                                               : 1.0F));
    }
    CHECK(near(audio::settingsBusGain(Bus::Combat, 10, 5, 10), audio::kCombatRestGain * 0.25F));
}

TEST_CASE("the rows reach a live engine, and MUSIC at zero parks the director") {
    Session session(plainConfig());
    auto engine = AudioEngine::createNull(9, SoundBank::synthetic());
    session.setAudio(engine.get());
    // Attaching at the defaults moves no bus.
    CHECK(near(engine->mixer().busGain(Bus::Master), 1.0F));
    CHECK(near(engine->mixer().busGain(Bus::Combat), audio::kCombatRestGain));
    CHECK(engine->music().enabled());

    session.toggleOptions();
    cursorTo(session, Session::kVolumeRow);
    session.adjustOption(-5);
    CHECK(near(engine->mixer().busGain(Bus::Master), 0.25F));

    cursorTo(session, Session::kMusicRow);
    session.adjustOption(-10);
    CHECK(near(engine->mixer().busGain(Bus::Music), 0.0F));
    CHECK_FALSE(engine->music().enabled());
    session.adjustOption(3);
    CHECK(engine->music().enabled());

    // The file's values reach the engine through setControls too.
    ControlSettings file = session.controls();
    file.volumeEffects = 0;
    session.setControls(file);
    CHECK(near(engine->mixer().busGain(Bus::Footsteps), 0.0F));
    CHECK(near(engine->mixer().busGain(Bus::Combat), 0.0F));
}

TEST_CASE("music the command line turned off stays off whatever the row says") {
    Session session(plainConfig());
    auto engine = AudioEngine::createNull(11, SoundBank::synthetic());
    engine->music().setEnabled(false);  // --music-off
    session.setAudio(engine.get());
    session.toggleOptions();
    cursorTo(session, Session::kMusicRow);
    session.adjustOption(-10);
    session.adjustOption(5);
    CHECK_FALSE(engine->music().enabled());
}

// ---------------------------------------------------------------------------
// the door
// ---------------------------------------------------------------------------

TEST_CASE("the Gull's door opens as you cross and shuts behind you, either way") {
    // The --threshold=gull walk: the Tarwalk just north of the door, facing
    // in, straight through.
    SessionConfig config = plainConfig();
    config.spawnX = 153;
    config.spawnY = 64;
    config.spawnBand = sim::docks::kBandQuayside;
    Session session(config);
    session.body().setYaw(sim::kFacingSouth);
    session.stepMany(sim::MoveInput{}, 2);
    REQUIRE_FALSE(session.tavern().playerInside());

    auto engine = AudioEngine::createNull(13, SoundBank::synthetic());
    session.setAudio(engine.get());
    session.stepMany(sim::MoveInput{}, 4);
    CHECK(engine->lastVariant(SoundId::DoorOpen) == -1);
    CHECK(engine->lastVariant(SoundId::DoorClose) == -1);

    sim::MoveInput in;
    in.forward = 1;
    for (int guard = 0; guard < 600 && !session.tavern().playerInside(); ++guard) {
        session.step(in);
    }
    REQUIRE(session.tavern().playerInside());
    const int opened = engine->lastVariant(SoundId::DoorOpen);
    CHECK(opened >= 0);
    CHECK(engine->lastVariant(SoundId::DoorClose) == -1);

    // Not yet... then shut.
    session.stepMany(sim::MoveInput{}, Session::kDoorSwingSteps - 1);
    CHECK(engine->lastVariant(SoundId::DoorClose) == -1);
    session.stepMany(sim::MoveInput{}, 1);
    const int closed = engine->lastVariant(SoundId::DoorClose);
    CHECK(closed >= 0);
    // Exactly once: the synthetic bank has two takes and never repeats one
    // back to back, so a second creak would have flipped the variant.
    CHECK(engine->lastVariant(SoundId::DoorOpen) == opened);

    // And out again: the same pair.
    session.body().setYaw(sim::kFacingNorth);
    for (int guard = 0; guard < 600 && session.tavern().playerInside(); ++guard) {
        session.step(in);
    }
    REQUIRE_FALSE(session.tavern().playerInside());
    CHECK(engine->lastVariant(SoundId::DoorOpen) != opened);
    session.stepMany(sim::MoveInput{}, Session::kDoorSwingSteps);
    CHECK(engine->lastVariant(SoundId::DoorClose) != closed);
}

TEST_CASE("ears arriving indoors aren't a crossing") {
    // A load or the title's backdrop: the engine is attached with the body
    // already inside, and nothing creaks.
    SessionConfig config = plainConfig();
    config.spawnX = sim::gull::kBartenderX;
    config.spawnY = sim::gull::kBartenderY + 1;
    config.spawnBand = sim::gull::kGroundBand;
    Session session(config);
    session.stepMany(sim::MoveInput{}, 2);
    REQUIRE(session.tavern().playerInside());
    auto engine = AudioEngine::createNull(15, SoundBank::synthetic());
    session.setAudio(engine.get());
    session.stepMany(sim::MoveInput{}, Session::kDoorSwingSteps + 10);
    CHECK(engine->lastVariant(SoundId::DoorOpen) == -1);
    CHECK(engine->lastVariant(SoundId::DoorClose) == -1);
}

// ---------------------------------------------------------------------------
// LAYOUT PASS (P15+, the round-4 player): the VIDEO tab's four new rows
// ---------------------------------------------------------------------------

TEST_CASE("brightness, the subtitles, their size and the window size ride the controls file") {
    ControlSettings mine = ControlSettings::defaults();
    CHECK(mine.brightness == render::kBrightnessAsMade);
    CHECK(render::brightnessGamma(render::kBrightnessAsMade) == 1.0F);
    CHECK(mine.subtitles == 1);
    CHECK(mine.subtitleSize == 0);
    CHECK(mine.windowSize == 0);
    CHECK(mine.textSize == 0);
    mine.textSize = 1;
    mine.brightness = 8;
    mine.subtitles = 0;
    mine.subtitleSize = 1;
    mine.windowSize = 3;
    const std::string text = mine.toText();
    CHECK(text.find("set brightness 8\n") != std::string::npos);
    CHECK(text.find("set subtitles 0\n") != std::string::npos);
    CHECK(text.find("set subtitle_size 1\n") != std::string::npos);
    CHECK(text.find("set window_size 3\n") != std::string::npos);
    CHECK(text.find("set text_size 1\n") != std::string::npos);
    const ControlSettings back = ControlSettings::fromText(text);
    CHECK(back.brightness == 8);
    CHECK(back.subtitles == 0);
    CHECK(back.subtitleSize == 1);
    CHECK(back.windowSize == 3);
    CHECK(back.textSize == 1);
    CHECK(back.toText() == text);
    // A hand-edited file is clamped onto the rows.
    const ControlSettings wild = ControlSettings::fromText(
        "set brightness 99\nset subtitles 7\nset subtitle_size -3\nset window_size 40\n"
        "set text_size 9\n");
    CHECK(wild.brightness == render::kMaxBrightnessStep);
    CHECK(wild.subtitles == 1);
    CHECK(wild.subtitleSize == 0);
    CHECK(wild.windowSize == render::kWindowSizeCount);
    CHECK(wild.textSize == 1);
}

TEST_CASE("the VIDEO tab holds the window, its size, brightness, view angle, text size and the subtitles") {
    Session session(plainConfig());
    session.toggleOptions();
    session.openOptionTab(Session::OptionTab::Video);
    const render::OptionsPageState page = session.optionsPageView();
    std::vector<std::string> labels;
    for (const render::OptionsPageRow& row : page.rows) {
        labels.push_back(row.label);
    }
    CHECK(labels == std::vector<std::string>{"WINDOW", "WINDOW SIZE", "BRIGHTNESS", "VIEW ANGLE",
                                             "TEXT SIZE", "SUBTITLES", "SUBTITLE SIZE"});
    // Each one moves its own setting and nothing else.
    const ControlSettings before = session.controls();
    cursorTo(session, Session::kBrightnessRow);
    session.adjustOption(-1);
    CHECK(session.controls().brightness == render::kBrightnessAsMade - 1);
    cursorTo(session, Session::kSubtitlesRow);
    session.chooseOption();
    CHECK(session.controls().subtitles == 0);
    cursorTo(session, Session::kSubtitleSizeRow);
    session.adjustOption(1);
    CHECK(session.controls().subtitleSize == 1);
    cursorTo(session, Session::kWindowSizeRow);
    session.adjustOption(-1);  // wraps off AS OPENED onto the largest
    CHECK(session.controls().windowSize == render::kWindowSizeCount);
    cursorTo(session, Session::kTextSizeRow);
    session.chooseOption();
    CHECK(session.controls().textSize == 1);
    CHECK(session.controls().fovDegrees == before.fovDegrees);
    CHECK(session.controls().windowMode == before.windowMode);
    const std::vector<std::string> rows = session.optionRows();
    CHECK(rows[Session::kBrightnessRow] == "BRIGHTNESS  4");
    CHECK(rows[Session::kSubtitlesRow] == "SUBTITLES  OFF");
    CHECK(rows[Session::kSubtitleSizeRow] == "SUBTITLE SIZE  LARGE");
    CHECK(rows[Session::kWindowSizeRow] == "WINDOW SIZE  2560 X 1440");
    CHECK(rows[Session::kTextSizeRow] == "TEXT SIZE  LARGE");
}
