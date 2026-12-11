// PHASE 15+ (Lane F): THE FRONT DOOR. The options page's tabs and rows, the
// difficulty dial's seam, who you are for the save browser, the picture a
// save carries and the browser's DELETE. See session.hpp's LANE F block.

#include "session_internal.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "granadad/audio/audio_engine.hpp"
#include "granadad/render/save_facts.hpp"
#include "granadad/sim/difficulty.hpp"
#include "granadad/sim/savefile.hpp"

namespace granadad::render {

namespace {

[[nodiscard]] sim::SaveSection frontSection(const char* tag, std::vector<std::uint8_t> bytes) {
    sim::SaveSection out;
    out.tag = sim::saveTag(tag);
    out.version = 1;
    out.bytes = std::move(bytes);
    return out;
}

/// A page revision no other page, in any session, has used: the draw keeps
/// its layout by this number alone.
[[nodiscard]] std::uint64_t nextPageRevision() noexcept {
    static std::atomic<std::uint64_t> next{0};
    return ++next;
}

/// "OFF" at zero for the music row, the number otherwise -- optionRows' own
/// wording, so the list and the old strip never disagree.
[[nodiscard]] std::string volumeWord(std::int32_t step, bool offAtZero) {
    return offAtZero && step == 0 ? std::string("OFF") : std::to_string(step);
}

/// The WINDOW SIZE row's word: "AS OPENED", or the preset.
[[nodiscard]] std::string windowSizeWord(std::int32_t index) {
    if (index <= 0 || index > kWindowSizeCount) {
        return "AS OPENED";
    }
    return kWindowSizes[static_cast<std::size_t>(index - 1)].label;
}

}  // namespace

// ---------------------------------------------------------------------------
// the tabs
// ---------------------------------------------------------------------------

namespace {

// The four tabs' rows, built once at compile time: the page asks for them
// every frame, and a list that never changes is never allocated.
constexpr int kControlsTabRows = 3 + static_cast<int>(kActionCount) + 1;
constexpr std::array<int, kControlsTabRows> kControlsTab = [] {
    std::array<int, kControlsTabRows> rows{};
    rows[0] = 0;
    rows[1] = 1;
    rows[2] = 3;
    for (int i = 0; i < static_cast<int>(kActionCount); ++i) {
        rows[static_cast<std::size_t>(3 + i)] = Session::kSliderRows + i;
    }
    rows[static_cast<std::size_t>(kControlsTabRows - 1)] = Session::kResetKeysRow;
    return rows;
}();
constexpr std::array<int, 7> kVideoTab{Session::kWindowRow,     Session::kWindowSizeRow,
                                       Session::kBrightnessRow, 2,
                                       Session::kTextSizeRow,   Session::kSubtitlesRow,
                                       Session::kSubtitleSizeRow};
constexpr std::array<int, 3> kSoundTab{Session::kVolumeRow, Session::kEffectsRow,
                                       Session::kMusicRow};
constexpr std::array<int, 2> kGameTab{Session::kDifficultyRow, Session::kDayLengthRow};

}  // namespace

std::span<const int> Session::optionTabRows(OptionTab tab) noexcept {
    switch (tab) {
        case OptionTab::Video:
            return kVideoTab;
        case OptionTab::Sound:
            return kSoundTab;
        case OptionTab::Game:
            return kGameTab;
        case OptionTab::Controls:
        default:
            return kControlsTab;
    }
}

std::string_view Session::optionTabName(OptionTab tab) noexcept {
    switch (tab) {
        case OptionTab::Video:
            return "VIDEO";
        case OptionTab::Sound:
            return "SOUND";
        case OptionTab::Game:
            return "GAME";
        case OptionTab::Controls:
        default:
            return "CONTROLS";
    }
}

Session::OptionTab Session::optionTab() const noexcept {
    // A row is on exactly one tab; the four lists are short.
    for (int t = 0; t < kOptionTabCount; ++t) {
        const auto tab = static_cast<OptionTab>(t);
        for (const int row : optionTabRows(tab)) {
            if (row == optionCursor_) {
                return tab;
            }
        }
    }
    return OptionTab::Controls;
}

void Session::stepOptionTab(int delta) {
    if (!optionsOpen_ || awaitingKey_ || delta == 0) {
        return;
    }
    const int at = static_cast<int>(optionTab());
    const int next = ((at + (delta > 0 ? 1 : -1)) % kOptionTabCount + kOptionTabCount) %
                     kOptionTabCount;
    openOptionTab(static_cast<OptionTab>(next));
}

void Session::openOptionTab(OptionTab tab) {
    if (!optionsOpen_ || awaitingKey_) {
        return;
    }
    if (audio_ != nullptr && tab != optionTab()) {
        audio_->playOneShot(audio::SoundId::UiTick);
    }
    optionCursor_ = optionTabRows(tab).front();
    optionPage_ = static_cast<int>(tab);
    resetKeysArmed_ = false;
    optionNote_.clear();
}

void Session::pointOptionRow(int row) {
    if (!optionsOpen_ || awaitingKey_ || row == optionCursor_ || row < 0 ||
        row >= kOptionRowCount) {
        return;
    }
    optionCursor_ = row;
    resetKeysArmed_ = false;
    optionNote_.clear();
}

// ---------------------------------------------------------------------------
// the page
// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// the page caches -- THE 60 FPS RULE
// ---------------------------------------------------------------------------
//
// Both pages are a pile of short strings. Built every frame they're a few
// hundred small allocations a frame for a page that's usually just being
// read, so each is built once and kept until something it shows changes. The
// key is everything the build reads, compared field for field (no strings
// built to compare); the animation values are written over the kept copy
// every frame, which allocates nothing.

const OptionsPageState& Session::optionsPageCached() const {
    const OptionsViewKey key{controls_,
                             optionCursor_,
                             awaitingKey_,
                             resetKeysArmed_,
                             promptDevice_,
                             titleOpen() || (pageOpenedFromPause_ && pauseMode_ == PauseMode::Title),
                             tavern_->difficulty()};
    if (!optionsViewValid_ || !(key == optionsViewKey_) || optionNote_ != optionsViewNote_) {
        optionsViewCache_ = optionsPageView();
        optionsViewCache_.revision = nextPageRevision();
        optionsViewKey_ = key;
        optionsViewNote_ = optionNote_;
        optionsViewValid_ = true;
    }
    optionsViewCache_.open = optionsOpen_;
    optionsViewCache_.openAmount = panelAnim_.value();
    optionsViewCache_.commitPulse = commitPulse_.value();
    return optionsViewCache_;
}

const FrontPageState& Session::frontPageCached() const {
    // The title and the two lists are this lane's; the pause menu, the
    // epilogue and the credits read the clock and the case, so they're built
    // every frame the way they always were.
    const bool kept = pauseMode_ == PauseMode::Title || pauseMode_ == PauseMode::SaveList ||
                      pauseMode_ == PauseMode::LoadList;
    if (!kept) {
        frontViewValid_ = false;
        frontViewCache_ = frontPageView();
        frontViewCache_.revision = 0;
        return frontViewCache_;
    }
    const FrontViewKey key{pauseMode_,    pauseCursor_,    saveSlotsGen_,  slotArmed_,
                           quitArmed_,    deleteArmed_,    listOpener_,    promptDevice_,
                           unsavedPlay(), saveEnabled(),   messageSteps_ > 0,
                           controls_.textSize};
    const bool sameWords = (messageSteps_ <= 0 || message_ == frontViewMessage_) &&
                           titleNote_ == frontViewTitleNote_;
    if (!frontViewValid_ || !(key == frontViewKey_) || !sameWords) {
        frontViewCache_ = frontPageView();
        frontViewCache_.revision = nextPageRevision();
        frontViewKey_ = key;
        if (messageSteps_ > 0) {
            frontViewMessage_ = message_;
        }
        frontViewTitleNote_ = titleNote_;
        frontViewValid_ = true;
    }
    frontViewCache_.openAmount = std::max(panelAnim_.value(), 0.0F);
    return frontViewCache_;
}

OptionsPageState Session::optionsPageView() const {
    OptionsPageState view;
    view.open = optionsOpen_;
    view.openAmount = panelAnim_.value();
    const OptionTab tab = optionTab();
    view.tab = static_cast<int>(tab);
    for (int t = 0; t < kOptionTabCount; ++t) {
        view.tabs.emplace_back(optionTabName(static_cast<OptionTab>(t)));
    }
    view.readout = titleOpen() || (pageOpenedFromPause_ && pauseMode_ == PauseMode::Title)
                       ? std::string("FROM THE TITLE")
                       : std::string();
    const InputDevice dev = promptDevice_;
    const std::string confirm(promptConfirmKey(dev));
    const ControlSettings fresh = ControlSettings::defaults();
    const std::span<const int> rows = optionTabRows(tab);
    view.rows.reserve(rows.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const int flat = rows[i];
        if (flat == optionCursor_) {
            view.cursor = static_cast<int>(i);
        }
        OptionsPageRow row;
        row.verb = "LEFT RIGHT - CHANGE";
        switch (flat) {
            case 0:
                row.label = "MOUSE SPEED";
                row.value = std::to_string(controls_.mouse.sensitivity);
                row.fallback = std::to_string(fresh.mouse.sensitivity);
                row.filled = controls_.mouse.sensitivity / 10;
                row.total = kMaxSensitivity / 10;
                row.help = "HOW FAR THE VIEW TURNS FOR AN INCH OF MOUSE. RAW -- NO SMOOTHING, NO "
                           "ACCELERATION.";
                break;
            case 1:
                row.label = "INVERT Y";
                row.value = controls_.mouse.invertY ? "ON" : "OFF";
                row.fallback = fresh.mouse.invertY ? "ON" : "OFF";
                row.help = "PUSH UP TO LOOK DOWN. THE PAD'S RIGHT STICK FOLLOWS IT TOO.";
                break;
            case 2:
                row.label = "VIEW ANGLE";
                row.value = std::to_string(controls_.fovDegrees) + " DEG";
                row.fallback = std::to_string(fresh.fovDegrees) + " DEG";
                row.filled = (controls_.fovDegrees - kMinFov) / kFovStep;
                row.total = (kMaxFov - kMinFov) / kFovStep;
                row.help = "HOW WIDE YOU SEE, SIDE TO SIDE. WIDER SHOWS MORE OF THE STREET AND "
                           "MAKES IT LOOK LONGER.";
                break;
            case 3:
                row.label = "PAD DEADZONE";
                row.value = std::to_string(controls_.pad.deadzonePercent) + "%";
                row.fallback = std::to_string(fresh.pad.deadzonePercent) + "%";
                row.filled = controls_.pad.deadzonePercent / 5;
                row.total = 12;
                row.help = "HOW FAR A STICK MOVES BEFORE THE GAME LISTENS. RAISE IT IF YOU DRIFT "
                           "WITH YOUR HANDS OFF.";
                break;
            case kVolumeRow:
                row.label = "MASTER";
                row.value = std::to_string(controls_.volumeMaster);
                row.fallback = std::to_string(fresh.volumeMaster);
                row.filled = controls_.volumeMaster;
                row.total = kMaxVolumeStep;
                row.help = "EVERYTHING AT ONCE. TEN IS THE MIX AS IT WAS MADE.";
                break;
            case kEffectsRow:
                row.label = "EFFECTS";
                row.value = std::to_string(controls_.volumeEffects);
                row.fallback = std::to_string(fresh.volumeEffects);
                row.filled = controls_.volumeEffects;
                row.total = kMaxVolumeStep;
                row.help = "FOOTSTEPS, BLOWS, DOORS, THE WARD AROUND YOU AND THE PAGES' OWN "
                           "TICKS.";
                break;
            case kMusicRow:
                row.label = "MUSIC";
                row.value = volumeWord(controls_.volumeMusic, true);
                row.fallback = volumeWord(fresh.volumeMusic, true);
                row.filled = controls_.volumeMusic;
                row.total = kMaxVolumeStep;
                row.help = "THE SCORE. AT ZERO IT'S OFF, NOT JUST QUIET -- NOTHING LOADS.";
                break;
            case kDayLengthRow:
                row.label = "DAY LENGTH";
                row.value = std::string(dayLengthLabel(controls_.dayMinutes));
                row.fallback = std::string(dayLengthLabel(fresh.dayMinutes));
                row.filled = kDayLengthCount - dayLengthIndex(controls_.dayMinutes);
                row.total = kDayLengthCount;
                row.help = "HOW LONG A DAY IN THE WARD TAKES IN REAL TIME. SHORTER DAYS TURN THE "
                           "TIDE AND THE SHIFTS FASTER.";
                break;
            case kWindowRow:
                row.label = "WINDOW";
                row.value = controls_.windowMode == 1 ? "FULL SCREEN" : "WINDOWED";
                row.fallback = fresh.windowMode == 1 ? "FULL SCREEN" : "WINDOWED";
                row.help = "FULL SCREEN TAKES THE DESKTOP AS IT IS -- NO RESOLUTION SWITCH, AND "
                           "ALT-TAB STAYS INSTANT.";
                break;
            case kWindowSizeRow:
                row.label = "WINDOW SIZE";
                row.value = windowSizeWord(controls_.windowSize);
                row.fallback = windowSizeWord(fresh.windowSize);
                row.help = "THE WINDOW'S SIZE WHILE IT IS A WINDOW. FULL SCREEN ALWAYS TAKES THE "
                           "WHOLE DESKTOP.";
                break;
            case kBrightnessRow:
                row.label = "BRIGHTNESS";
                row.value = std::to_string(controls_.brightness);
                row.fallback = std::to_string(fresh.brightness);
                row.filled = controls_.brightness;
                row.total = kMaxBrightnessStep;
                row.help = "LIFT IT TILL THE ALLEYS READ AT NIGHT AND THE SKY STILL LOOKS LIKE "
                           "NIGHT. FIVE IS THE WARD AS IT WAS LIT.";
                break;
            case kSubtitlesRow:
                row.label = "SUBTITLES";
                row.value = controls_.subtitles != 0 ? "ON" : "OFF";
                row.fallback = fresh.subtitles != 0 ? "ON" : "OFF";
                row.help = "WHAT THE STREET SAYS, WRITTEN UNDER IT. THE GAME'S OWN NEWS STAYS UP "
                           "EITHER WAY.";
                break;
            case kSubtitleSizeRow:
                row.label = "SUBTITLE SIZE";
                row.value = controls_.subtitleSize != 0 ? "LARGE" : "SMALL";
                row.fallback = fresh.subtitleSize != 0 ? "LARGE" : "SMALL";
                row.help = "LARGE SETS THE STREET'S LINES IN THE HUD'S BIG LETTERS. A LONG ONE "
                           "BREAKS ONTO A SECOND LINE.";
                break;
            case kTextSizeRow:
                row.label = "TEXT SIZE";
                row.value = controls_.textSize != 0 ? "LARGE" : "NORMAL";
                row.fallback = fresh.textSize != 0 ? "LARGE" : "NORMAL";
                row.help = "LARGE SETS EVERY PAGE A SIZE UP: THE NOTES, TALK, TRADE, THE MAP. A "
                           "PAGE THAT RUNS LONG TURNS OVER.";
                break;
            case kDifficultyRow: {
                const std::int32_t dial = difficulty();
                row.label = "DIFFICULTY";
                row.value = sim::difficultyLabel(dial);
                row.fallback = "FAIR";
                row.filled = (dial - sim::kDifficultyMin) / sim::kDifficultyStep;
                row.total = (sim::kDifficultyMax - sim::kDifficultyMin) / sim::kDifficultyStep;
                row.help = dial == 0
                               ? "THE WARD AS IT WAS MADE. LEFT IS GENTLER: YOU TAKE LESS, HIT "
                                 "HARDER, AND SEE A SWING COMING LONGER. RIGHT IS THE OTHER WAY."
                           : dial < 0
                               ? "BLOWS COST YOU LESS, YOURS COST THEM MORE, AND A MAN WINDS UP "
                                 "SLOWER. WHO LANDS WHAT STAYS THE SAME -- WHAT IT COSTS DOES NOT."
                               : "BLOWS COST YOU MORE, YOURS COST THEM LESS, AND A MAN WINDS UP "
                                 "QUICKER. WHO LANDS WHAT STAYS THE SAME -- WHAT IT COSTS DOES NOT.";
                break;
            }
            case kResetKeysRow:
                row.label = "RESET KEYS";
                row.value = resetKeysArmed_ ? "SURE?" : "";
                row.help = "EVERY VERB BACK ON THE KEY IT SHIPPED WITH. THE MOUSE, THE PAD AND "
                           "THE SOUND STAY AS THEY ARE.";
                row.verb = resetKeysArmed_ ? confirm + " AGAIN - RESET" : confirm + " - RESET";
                row.verbCost = resetKeysArmed_ ? "(EVERY KEY)" : "";
                break;
            default: {
                const int index = flat - kSliderRows;
                if (index < 0 || index >= static_cast<int>(kActionCount)) {
                    break;
                }
                const auto action = static_cast<Action>(index);
                const auto slot = static_cast<std::size_t>(index);
                row.binding = true;
                row.label = std::string(actionLabel(action));
                row.listening = awaitingKey_ && flat == optionCursor_;
                row.value = std::string(keyName(promptKey(controls_, action, dev)));
                // The other hand's key, for the facts.
                const Key shown = promptKey(controls_, action, dev);
                const Key other = controls_.primary[slot] == shown ? controls_.secondary[slot]
                                                                   : controls_.primary[slot];
                row.alternate = other == Key::None ? std::string() : std::string(keyName(other));
                row.help = "PRESS " + confirm +
                           ", THEN THE KEY. A KEY ANOTHER VERB HAS IS TAKEN OFF IT, AND THIS "
                           "PAGE SAYS WHICH.";
                row.verb = row.listening ? "PRESS A KEY" : confirm + " - REBIND";
                row.verbCost = row.listening ? (dev == InputDevice::Pad ? "(B CANCELS)"
                                                                        : "(ESC CANCELS)")
                                             : "(STEALS THE KEY)";
                break;
            }
        }
        view.rows.push_back(std::move(row));
    }
    if (awaitingKey_) {
        view.note = dev == InputDevice::Pad ? "LISTENING -- PRESS THE BUTTON. B CANCELS."
                                            : "LISTENING -- PRESS THE KEY. ESC CANCELS.";
    } else {
        view.note = optionNote_;
    }
    view.navMoveKeys = std::string(promptMoveKeys(dev));
    view.navTabKeys = std::string(promptTabKeys(dev));
    view.navChangeKeys = dev == InputDevice::Pad ? std::string("DPAD") : std::string("LEFT RIGHT");
    view.navBackKey = std::string(promptBackKey(dev));
    view.commitPulse = commitPulse_.value();
    return view;
}

// ---------------------------------------------------------------------------
// the dial, the name, the picture
// ---------------------------------------------------------------------------

void Session::setDifficulty(std::int32_t dial) {
    tavern_->setDifficulty(dial);
    // PHASE 15+ (A4): the dungeon's foes read their tells off the same dial.
    dungeon_.setDifficulty(tavern_->difficulty());
    // The machine remembers the last dial set, as the seed for a new game.
    controls_.difficulty = tavern_->difficulty();
}

std::int32_t Session::difficulty() const noexcept { return tavern_->difficulty(); }

void Session::setCharacterIdentity(std::string name, std::string calling) {
    characterName_ = std::move(name);
    characterCalling_ = std::move(calling);
}

SaveFacts Session::saveFactsNow() const {
    SaveFacts facts;
    facts.name = characterName_;
    facts.calling = characterCalling_;
    const sim::Legend lore = legend();
    facts.rank = std::string(lore.title());
    facts.playSeconds = playSeconds();
    facts.difficulty = difficulty();
    return facts;
}

void Session::stageSaveThumbnail(SaveThumb thumb) {
    if (thumb.empty()) {
        return;
    }
    saveThumb_ = std::move(thumb);
}

bool Session::wantsSaveThumbnail() const noexcept {
    // A page over PLAY: not the title (nothing is being played) and not a
    // front page opened off it.
    if (titleOpen() || (pauseOpen_ && listOpener_ == PauseMode::Title)) {
        return false;
    }
    return pauseOpen_ || waitOpen_ || optionsOpen_ || keysOpen_;
}

// ---------------------------------------------------------------------------
// the save sections
// ---------------------------------------------------------------------------

void Session::encodeFrontSections(std::vector<sim::SaveSection>& sections) const {
    sections.push_back(frontSection(kFrontFactsTag, encodeSaveFacts(saveFactsNow())));
    if (!saveThumb_.empty()) {
        sections.push_back(frontSection(kThumbTag, encodeSaveThumb(saveThumb_)));
    }
}

bool Session::decodeFrontSections(const sim::SaveDecodeResult& file) {
    // Optional, both of them, and never a refusal: what's in the file is the
    // game, and a save without its facts plays exactly the same.
    if (const std::optional<SaveFacts> facts = saveFactsOf(file); facts.has_value()) {
        characterName_ = facts->name;
        characterCalling_ = facts->calling;
        playSteps_ = facts->playSeconds * 60U;
        setDifficulty(facts->difficulty);
    }
    if (std::optional<SaveThumb> thumb = saveThumbOf(file); thumb.has_value()) {
        saveThumb_ = std::move(*thumb);
    }
    return true;
}

std::string_view Session::promptDeleteKey(InputDevice device) noexcept {
    return device == InputDevice::Pad ? keyName(Key::PadWest) : std::string_view("BACKSPACE");
}

const SaveSlotInfo* Session::slotInfo(int slot) const noexcept {
    for (const SaveSlotInfo& info : saveSlots_) {
        if (info.slot == slot) {
            return &info;
        }
    }
    return nullptr;
}

// ---------------------------------------------------------------------------
// the browser's DELETE
// ---------------------------------------------------------------------------

void Session::deleteSelectedSave() {
    if (!saveListOpen()) {
        return;
    }
    const std::vector<int> slots = slotListSlots();
    if (pauseCursor_ < 0 || pauseCursor_ >= static_cast<int>(slots.size())) {
        return;
    }
    const int slot = slots[static_cast<std::size_t>(pauseCursor_)];
    const SaveSlotInfo* info = slotInfo(slot);
    if (info == nullptr || !info->present) {
        say("THAT SLOT'S EMPTY.");
        return;
    }
    if (deleteArmed_ != slot) {
        // The row turns into the question; the second press answers it.
        slotArmed_ = -1;
        deleteArmed_ = slot;
        if (audio_ != nullptr) {
            audio_->playOneShot(audio::SoundId::UiTick);
        }
        return;
    }
    deleteArmed_ = -1;
    std::string error;
    if (!deleteSaveSlot(saveDir_, slot, &error)) {
        say("COULDN'T DELETE " + slotName(slot) + ".");
        return;
    }
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiConfirm);
    }
    say("DELETED -- " + slotName(slot) + ".");
    refreshSaveSlots();
    const int count = static_cast<int>(slotListSlots().size());
    pauseCursor_ = std::clamp(pauseCursor_, 0, std::max(0, count - 1));
    if (count > 0 && !slotRowLive(pauseCursor_)) {
        moveSavePageCursor(1);
    }
}

}  // namespace granadad::render
