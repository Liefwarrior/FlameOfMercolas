// PHASE 14: save and load. The Session's half of the .granasav -- which
// sections it writes, the load order, the post-load snaps -- and the three
// pages that ride the pause page (the title, the SAVE list, the LOAD list).
//
// See session.hpp's PHASE 14 blocks for the contract, savefile.hpp for the
// container and docs/design/PHASE-14-PLAN.md for the why.

#include "session_internal.hpp"

#include <exception>

#include "granadad/sim/save_bytes.hpp"
#include "granadad/sim/savefile.hpp"

namespace granadad::render {

namespace {

using namespace sim::savebytes;

// The section tags, one per owner, unique within a file.
constexpr const char* kClockTag = "CLOK";
constexpr const char* kTavernTag = "TVRN";
constexpr const char* kWardTag = "WARD";
constexpr const char* kPeopleTag = "PEOP";
constexpr const char* kBodyTag = "BODY";
constexpr const char* kBooksTag = "CASE";
constexpr const char* kSessionTag = "SESS";

/// Every section is version 1 in this build. A section's own layout moving
/// bumps its byte, never the container's.
constexpr std::uint8_t kSectionVersion = 1;

constexpr std::uint8_t kClockVersion = 1;
constexpr std::uint8_t kBooksVersion = 1;
constexpr std::uint8_t kSessionVersion = 1;

/// What SESS opens with: enough to build the fresh session the rest of the
/// file decodes onto, read before there is a session to read it into.
struct SavedBoot {
    std::string world;
    std::uint64_t seed = 0;
    std::int32_t startTimeOfDay = 0;
    bool courier = false;
};

void putBoot(std::vector<std::uint8_t>& out, const SavedBoot& boot) {
    putStr(out, boot.world);
    putU64(out, boot.seed);
    putI32(out, boot.startTimeOfDay);
    putBool(out, boot.courier);
}

[[nodiscard]] SavedBoot readBoot(Reader& in) {
    SavedBoot boot;
    boot.world = in.str();
    boot.seed = in.u64();
    boot.startTimeOfDay = in.i32();
    boot.courier = in.boolean();
    return boot;
}

[[nodiscard]] sim::SaveSection section(const char* tag, std::vector<std::uint8_t> bytes) {
    sim::SaveSection out;
    out.tag = sim::saveTag(tag);
    out.version = kSectionVersion;
    out.bytes = std::move(bytes);
    return out;
}

[[nodiscard]] PanelOption pageFootKey(std::string key, std::string verb) {
    return PanelOption{std::move(key), std::move(verb), "", panelInk().accent, InkRole::Dim,
                       false};
}

/// Title rows, by index. NEW and SETTINGS keep the digits the pause menu's
/// own SETTINGS row has (3), so BACK out of the settings page lands on it
/// from either opener with the one returnToPause(3).
constexpr int kTitleNew = 0;
constexpr int kTitleContinue = 1;
constexpr int kTitleLoad = 2;
constexpr int kTitleSettings = 3;
constexpr int kTitleQuit = 4;

/// The pause menu's own rows, by index (pauseRows()).
constexpr int kPauseSaveRow = 4;
constexpr int kPauseLoadRow = 5;

}  // namespace

// ---------------------------------------------------------------------------
// the context
// ---------------------------------------------------------------------------

void Session::setSaveContext(std::filesystem::path dir, std::function<std::uint64_t()> wallClock) {
    saveDir_ = std::move(dir);
    wallClock_ = std::move(wallClock);
}

std::string Session::saveRefusal() const {
    if (talking()) {
        return "CAN'T SAVE WHILE YOU'RE TALKING.";
    }
    if (picking()) {
        return "CAN'T SAVE WITH A PICK IN THE LOCK.";
    }
    if (runEnded_ || ropeCeremonyUp() || tavern_->executed()) {
        return "THE RUN'S OVER. NOTHING TO SAVE.";
    }
    if (inCustody() || courtServing_ || tavern_->hearingPending()) {
        return "CAN'T SAVE IN CUSTODY.";
    }
    if (titleOpen()) {
        return "NOTHING TO SAVE YET.";
    }
    if (!tavern_->canSave()) {
        // The room's own word on it -- today the same conversation the first
        // clause caught, said again in case the two ever drift.
        return "CAN'T SAVE WHILE YOU'RE TALKING.";
    }
    return {};
}

std::string Session::savePlaceLabel() const {
    return std::string(sim::docks::placeLabelAt(body_->tileX(), body_->tileY(), body_->band()));
}

bool Session::unsavedPlay() const noexcept { return engine_->current_tick() != lastSavedTick_; }

// ---------------------------------------------------------------------------
// encode
// ---------------------------------------------------------------------------

void Session::encodeSessionSection(std::vector<std::uint8_t>& out) const {
    putHead(out, 'S', 'N', kSessionVersion);
    SavedBoot boot;
    boot.world = config_.world;
    boot.seed = config_.worldSeed;
    boot.startTimeOfDay = static_cast<std::int32_t>(config_.timeOfDay);
    boot.courier = config_.courier;
    putBoot(out, boot);
    // The errands' own flags -- what the courier and eviction machines read
    // on the next step.
    putBool(out, writServed_);
    putBool(out, evictKnocked_);
    putBool(out, evictEverKnocked_);
    putBool(out, evictDoorSaid_);
    putI32(out, static_cast<std::int32_t>(courierStage_));
    putI32(out, static_cast<std::int32_t>(courierSteps_));
    putBool(out, sheetCarry_);
    putBool(out, sheetTakeSaid_);
    putBool(out, firstRun_);
    // A leap in the air: the landing step settles it against this.
    putBool(out, awaitingLanding_);
    putU8(out, static_cast<std::uint32_t>(pendingLanding_.move));
    putI32(out, pendingLanding_.bands);
    putI32(out, pendingLanding_.tiles);
    putStr(out, roofMove_);
    // The places stood (the map's ticks) and the tile it last counted.
    putBlob(out, std::span<const std::uint8_t>(placesStood_.data(), placesStood_.size()));
    putI32(out, placesStoodTileX_);
    putI32(out, placesStoodTileY_);
    // The street-alarm baselines: the next step compares the room against
    // these, and a stale one would fire (or swallow) an alarm the saved run
    // never would have.
    putI32(out, lastRoomHpForAlarm_);
    putI32(out, lastCorpsesForAlarm_);
}

std::vector<std::uint8_t> Session::encodeSave(std::uint64_t realTimeSeconds,
                                              std::string* refusal) const {
    const std::string why = saveRefusal();
    if (!why.empty()) {
        if (refusal != nullptr) {
            *refusal = why;
        }
        return {};
    }
    sim::SaveHeader header;
    header.revision = std::string(sim::build_info().revision);
    header.day = tavern_->dayNumber() + 1;
    header.secondOfDay = static_cast<std::int32_t>(timeOfDay_);
    header.place = savePlaceLabel();
    header.realTimeSeconds = realTimeSeconds;

    std::vector<sim::SaveSection> sections;
    {
        std::vector<std::uint8_t> clock;
        putHead(clock, 'C', 'K', kClockVersion);
        putI64(clock, engine_->current_tick());
        putI32(clock, static_cast<std::int32_t>(timeOfDay_));
        putI64(clock, elapsedSeconds_);
        putI32(clock, stepsThisSecond_);
        sections.push_back(section(kClockTag, std::move(clock)));
    }
    {
        std::vector<std::uint8_t> bytes;
        tavern_->encodeSave(bytes);
        sections.push_back(section(kTavernTag, std::move(bytes)));
    }
    {
        std::vector<std::uint8_t> bytes;
        ward_->encodeSave(bytes);
        sections.push_back(section(kWardTag, std::move(bytes)));
    }
    {
        std::vector<std::uint8_t> bytes;
        people_->encodeSave(bytes);
        sections.push_back(section(kPeopleTag, std::move(bytes)));
    }
    {
        std::vector<std::uint8_t> bytes;
        body_->encodeSave(bytes);
        sections.push_back(section(kBodyTag, std::move(bytes)));
    }
    {
        std::vector<std::uint8_t> books;
        putHead(books, 'C', 'S', kBooksVersion);
        for (const sim::Casebook* book : {&casebook_, &sheetBook_, &evictBook_}) {
            std::vector<std::uint8_t> one;
            book->encodeSave(one);
            putBlob(books, one);
        }
        sections.push_back(section(kBooksTag, std::move(books)));
    }
    {
        std::vector<std::uint8_t> bytes;
        encodeSessionSection(bytes);
        sections.push_back(section(kSessionTag, std::move(bytes)));
    }
    return sim::encodeSaveFile(header, sections);
}

// ---------------------------------------------------------------------------
// decode
// ---------------------------------------------------------------------------

bool Session::decodeSessionSection(std::span<const std::uint8_t> in) {
    Reader r(in);
    if (!r.head('S', 'N', kSessionVersion)) {
        return false;
    }
    const SavedBoot boot = readBoot(r);
    // The session this decodes onto was built FROM these four; anything else
    // is a section from some other file.
    if (boot.world != config_.world || boot.seed != config_.worldSeed ||
        boot.startTimeOfDay != config_.timeOfDay || boot.courier != config_.courier) {
        return false;
    }
    const bool writServed = r.boolean();
    const bool evictKnocked = r.boolean();
    const bool evictEverKnocked = r.boolean();
    const bool evictDoorSaid = r.boolean();
    const std::int32_t courierStage = r.i32();
    const std::int32_t courierSteps = r.i32();
    const bool sheetCarry = r.boolean();
    const bool sheetTakeSaid = r.boolean();
    const bool firstRun = r.boolean();
    const bool awaitingLanding = r.boolean();
    const std::uint8_t landingMove = r.u8();
    const std::int32_t landingBands = r.i32();
    const std::int32_t landingTiles = r.i32();
    std::string roofMove = r.str();
    const std::span<const std::uint8_t> stood = r.blob();
    std::vector<std::uint8_t> placesStood(stood.begin(), stood.end());
    const std::int32_t stoodX = r.i32();
    const std::int32_t stoodY = r.i32();
    const std::int32_t roomHp = r.i32();
    const std::int32_t corpses = r.i32();
    if (!r.done()) {
        return false;
    }
    if (courierStage < 0 || courierStage > 2 || courierSteps < 0 ||
        landingMove > static_cast<std::uint8_t>(sim::RoofMove::Winded)) {
        return false;
    }
    for (const std::uint8_t flag : placesStood) {
        if (flag > 1U) {
            return false;
        }
    }
    writServed_ = writServed;
    evictKnocked_ = evictKnocked;
    evictEverKnocked_ = evictEverKnocked;
    evictDoorSaid_ = evictDoorSaid;
    courierStage_ = courierStage;
    courierSteps_ = courierSteps;
    sheetCarry_ = sheetCarry;
    sheetTakeSaid_ = sheetTakeSaid;
    firstRun_ = firstRun;
    awaitingLanding_ = awaitingLanding;
    pendingLanding_ = sim::RoofResult{static_cast<sim::RoofMove>(landingMove), landingBands,
                                      landingTiles};
    roofMove_ = std::move(roofMove);
    placesStood_ = std::move(placesStood);
    placesStoodTileX_ = stoodX;
    placesStoodTileY_ = stoodY;
    lastRoomHpForAlarm_ = roomHp;
    lastCorpsesForAlarm_ = corpses;
    return true;
}

std::unique_ptr<Session> Session::loadSave(const SessionConfig& base,
                                           std::span<const std::uint8_t> bytes,
                                           std::string* problem) {
    const auto refuse = [problem](std::string why) -> std::unique_ptr<Session> {
        if (problem != nullptr) {
            *problem = std::move(why);
        }
        return nullptr;
    };
    const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
    if (!file.ok()) {
        return refuse(file.message);
    }
    const sim::SaveSection* sess = file.find(kSessionTag);
    const sim::SaveSection* clock = file.find(kClockTag);
    const sim::SaveSection* room = file.find(kTavernTag);
    const sim::SaveSection* ward = file.find(kWardTag);
    const sim::SaveSection* people = file.find(kPeopleTag);
    const sim::SaveSection* body = file.find(kBodyTag);
    const sim::SaveSection* books = file.find(kBooksTag);
    if (sess == nullptr || clock == nullptr || room == nullptr || ward == nullptr ||
        people == nullptr || body == nullptr || books == nullptr) {
        return refuse("SAVE IS MISSING A PART");
    }
    for (const sim::SaveSection* one : {sess, clock, room, ward, people, body, books}) {
        if (one->version > kSectionVersion) {
            return refuse("SAVED BY A NEWER BUILD");
        }
    }

    // 1. WHAT TO BUILD: the save's own world, seed, starting hour and
    //    courier switch; everything else (the window, the content folder,
    //    the clock scale, the weather) is the caller's.
    SavedBoot boot;
    {
        Reader peek(sess->bytes);
        if (!peek.head('S', 'N', kSessionVersion)) {
            return refuse("SAVE IS MALFORMED");
        }
        boot = readBoot(peek);
        if (!peek.ok()) {
            return refuse("SAVE IS MALFORMED");
        }
    }
    SessionConfig config = base;
    config.world = boot.world;
    config.worldSeed = boot.seed;
    config.timeOfDay = boot.startTimeOfDay;
    config.timeOfDayGiven = true;
    config.courier = boot.courier;
    // Nothing a new game does at boot: the save carries the casebook state,
    // the grimoire and the spawn, and a load opens on the world.
    config.openingPage = false;
    config.grantStarterSpells = false;

    // 2. A FRESH SESSION, exactly as a boot builds one.
    std::unique_ptr<Session> out;
    try {
        out = std::make_unique<Session>(config);
    } catch (const std::exception&) {
        return refuse("SAVE IS FROM ANOTHER WORLD");
    }

    // 3. THE CLOCK, before anything that reads it.
    std::int64_t tick = 0;
    std::int32_t timeOfDay = 0;
    std::int64_t elapsed = 0;
    std::int32_t stepsThisSecond = 0;
    {
        Reader r(clock->bytes);
        if (!r.head('C', 'K', kClockVersion)) {
            return refuse("SAVE IS MALFORMED");
        }
        tick = r.i64();
        timeOfDay = r.i32();
        elapsed = r.i64();
        stepsThisSecond = r.i32();
        if (!r.done() || tick < 0 || elapsed < 0 || timeOfDay < 0 ||
            timeOfDay >= sim::kSecondsPerDay || stepsThisSecond < 0 ||
            stepsThisSecond >= sim::kStepsPerSecond) {
            return refuse("SAVE IS MALFORMED");
        }
    }
    try {
        out->engine_->restore_tick(tick);
    } catch (const std::exception&) {
        return refuse("SAVE IS MALFORMED");
    }

    // 4. EVERY SECTION, the roll and the people before the room that
    //    borrows them. Each decode is atomic on its own; the session as a
    //    whole is atomic because a refusal here drops `out` unseen.
    if (!out->ward_->decodeSave(ward->bytes)) {
        return refuse("SAVE IS FROM ANOTHER WORLD");
    }
    if (!out->people_->decodeSave(people->bytes)) {
        return refuse("SAVE IS FROM ANOTHER WORLD");
    }
    if (!out->tavern_->decodeSave(room->bytes)) {
        return refuse("SAVE IS FROM ANOTHER WORLD");
    }
    if (!out->body_->decodeSave(body->bytes)) {
        return refuse("SAVE IS MALFORMED");
    }
    {
        Reader r(books->bytes);
        if (!r.head('C', 'S', kBooksVersion)) {
            return refuse("SAVE IS MALFORMED");
        }
        const std::span<const std::uint8_t> one = r.blob();
        const std::span<const std::uint8_t> two = r.blob();
        const std::span<const std::uint8_t> three = r.blob();
        if (!r.done() || !out->casebook_.decodeSave(one) || !out->sheetBook_.decodeSave(two) ||
            !out->evictBook_.decodeSave(three)) {
            return refuse("SAVE IS FROM ANOTHER WORLD");
        }
    }
    if (!out->decodeSessionSection(sess->bytes)) {
        return refuse("SAVE IS MALFORMED");
    }
    out->timeOfDay_ = timeOfDay;
    out->elapsedSeconds_ = elapsed;
    out->stepsThisSecond_ = stepsThisSecond;

    // 5. AND NOTHING REPLAYS AS NEW: the constructor's frame-one pass again,
    //    over the state that is there now.
    out->seedAfterLoad();
    return out;
}

std::unique_ptr<Session> Session::loadSaveFile(const SessionConfig& base,
                                               const std::filesystem::path& file,
                                               std::string* problem) {
    std::vector<std::uint8_t> bytes;
    if (!readSaveBytes(file, bytes, nullptr)) {
        if (problem != nullptr) {
            *problem = "SAVE CAN'T BE READ";
        }
        return nullptr;
    }
    return loadSave(base, bytes, problem);
}

void Session::seedAfterLoad() {
    // Every page down -- the constructor of a load has none up (openingPage
    // is off), and a message from the boot has nothing to say about the
    // save.
    message_.clear();
    messageMouth_.clear();
    messageSteps_ = 0;
    // The HUD's earned-text edges re-read off the loaded world, not the
    // boot's, so the clock and the purse don't wake for a "change" that is
    // only the load.
    hudEdgesSeeded_ = false;
    snapPresentation();
    // The comparison baselines the constructor leaves at zero because at
    // boot zero IS the state. Loaded, the state is whatever it was.
    lastBlowsBlocked_ = tavern_->blowsBlocked();
    lastBlowsTurned_ = tavern_->blowsTurned();
    lastEscalated_ = tavern_->escalated();
    lastHandsUp_ = tavern_->playerHandsUp();
    lastClosedBooks_ = closedBookCount();
    lastJoinSpoken_ = tavern_->lastJoin();
    lastFleeSpoken_ = tavern_->lastFlee();
    lastDemandSpoken_ = tavern_->lastDemand();
    windedSprintSaid_ = tavern_->playerWinded();
    lastSavedTick_ = engine_->current_tick();
}

// ---------------------------------------------------------------------------
// the disk
// ---------------------------------------------------------------------------

bool Session::saveToSlot(int slot, std::string* problem) {
    const auto fail = [problem](std::string why) {
        if (problem != nullptr) {
            *problem = std::move(why);
        }
        return false;
    };
    if (slot < 0 || slot >= kSaveSlotCount) {
        return fail("NO SUCH SLOT.");
    }
    if (!saveEnabled()) {
        return fail("SAVING IS OFF THIS RUN.");
    }
    const std::uint64_t now = wallClock_ ? wallClock_() : 0;
    std::string refusal;
    const std::vector<std::uint8_t> bytes = encodeSave(now, &refusal);
    if (bytes.empty()) {
        return fail(refusal.empty() ? std::string("CAN'T SAVE RIGHT NOW.") : refusal);
    }
    std::string error;
    if (!writeSaveAtomically(saveSlotPath(saveDir_, slot), bytes, &error)) {
        return fail("COULDN'T WRITE THE SAVE.");
    }
    lastSavedTick_ = engine_->current_tick();
    return true;
}

bool Session::autosave() {
    if (!saveEnabled() || !saveRefusal().empty()) {
        return false;
    }
    return saveToSlot(kAutosaveSlot, nullptr);
}

// ---------------------------------------------------------------------------
// the pages
// ---------------------------------------------------------------------------

void Session::refreshSaveSlots() {
    if (saveDir_.empty()) {
        saveSlots_.clear();
        for (int slot = 0; slot < kSaveSlotCount; ++slot) {
            SaveSlotInfo info;
            info.slot = slot;
            saveSlots_.push_back(std::move(info));
        }
        return;
    }
    saveSlots_ = listSaveSlots(saveDir_);
}

void Session::openTitle(std::string note) {
    // Everything else stands down, the pause menu's own rule, and the page
    // that comes up is the title.
    dismissOverlays();
    titleNote_ = std::move(note);
    refreshSaveSlots();
    pauseOpen_ = true;
    pauseMode_ = PauseMode::Title;
    listOpener_ = PauseMode::Title;
    slotArmed_ = -1;
    quitArmed_ = false;
    // On CONTINUE when there's something to continue, NEW when there isn't.
    pauseCursor_ = newestSaveSlot(saveSlots_) >= 0 ? kTitleContinue : kTitleNew;
    firstRun_ = false;
    syncPanelAnim();
}

void Session::openSaveList() {
    const std::string why = saveRefusal();
    if (!why.empty()) {
        // THE PLAIN REFUSAL: said, and printed on the card it was asked
        // from, the menu left standing.
        say(why);
        pauseNote_ = why;
        return;
    }
    pauseNote_.clear();
    refreshSaveSlots();
    listOpener_ = pauseMode_ == PauseMode::Title ? PauseMode::Title : PauseMode::Menu;
    pauseOpen_ = true;
    pauseMode_ = PauseMode::SaveList;
    slotArmed_ = -1;
    quitArmed_ = false;
    pauseCursor_ = 0;
    syncPanelAnim();
}

void Session::openLoadList() {
    refreshSaveSlots();
    listOpener_ = pauseMode_ == PauseMode::Title ? PauseMode::Title : PauseMode::Menu;
    pauseOpen_ = true;
    pauseMode_ = PauseMode::LoadList;
    slotArmed_ = -1;
    quitArmed_ = false;
    // On the newest save, the one a player most likely came for.
    const int newest = newestSaveSlot(saveSlots_);
    pauseCursor_ = 0;
    const std::vector<int> slots = slotListSlots();
    for (std::size_t i = 0; i < slots.size(); ++i) {
        if (slots[i] == newest) {
            pauseCursor_ = static_cast<int>(i);
        }
    }
    syncPanelAnim();
}

std::optional<std::filesystem::path> Session::takeLoadRequest() {
    std::optional<std::filesystem::path> out = std::move(loadRequest_);
    loadRequest_.reset();
    return out;
}

bool Session::takeNewGameRequest() noexcept {
    const bool out = newGameRequested_;
    newGameRequested_ = false;
    return out;
}

std::vector<std::string> Session::titleRows() const {
    const std::string sure = "QUIT -- SURE? " + std::string(promptConfirmKey(promptDevice_));
    return {"NEW GAME", "CONTINUE", "LOAD", "SETTINGS",
            quitArmed_ ? sure : std::string("QUIT GRANADAD")};
}

std::vector<int> Session::slotListSlots() const {
    std::vector<int> out;
    if (pauseMode_ == PauseMode::LoadList) {
        out.push_back(kAutosaveSlot);
    }
    for (int slot = 1; slot <= kManualSaveSlots; ++slot) {
        out.push_back(slot);
    }
    return out;
}

std::vector<std::string> Session::slotListRows() const {
    std::vector<std::string> out;
    const std::string confirm(promptConfirmKey(promptDevice_));
    for (const int slot : slotListSlots()) {
        const SaveSlotInfo* info = nullptr;
        for (const SaveSlotInfo& one : saveSlots_) {
            if (one.slot == slot) {
                info = &one;
            }
        }
        if (slot == slotArmed_) {
            out.push_back(slotName(slot) + (pauseMode_ == PauseMode::SaveList
                                                ? " -- WRITE OVER IT? " + confirm
                                                : " -- LOSE WHAT'S UNSAVED? " + confirm));
            continue;
        }
        if (info == nullptr) {
            SaveSlotInfo empty;
            empty.slot = slot;
            out.push_back(slotRowLabel(empty));
        } else {
            out.push_back(slotRowLabel(*info));
        }
    }
    return out;
}

bool Session::slotRowLive(int row) const {
    if (pauseMode_ == PauseMode::Title) {
        return row != kTitleContinue || newestSaveSlot(saveSlots_) >= 0;
    }
    if (pauseMode_ == PauseMode::SaveList) {
        return true;
    }
    const std::vector<int> slots = slotListSlots();
    if (row < 0 || row >= static_cast<int>(slots.size())) {
        return false;
    }
    for (const SaveSlotInfo& info : saveSlots_) {
        if (info.slot == slots[static_cast<std::size_t>(row)]) {
            return info.readable;
        }
    }
    return false;
}

void Session::moveSavePageCursor(int delta) {
    const int count = static_cast<int>(pauseRows().size());
    if (count <= 0 || delta == 0) {
        return;
    }
    // Walks past the rows nothing can be done with -- an empty slot on the
    // LOAD list, CONTINUE with nothing saved -- the way the casebook walks
    // past its headings. All dead and it stays put.
    const int step = delta > 0 ? 1 : -1;
    int at = pauseCursor_;
    for (int moved = 0; moved < std::abs(delta); ++moved) {
        int next = at;
        for (int tries = 0; tries < count; ++tries) {
            next = ((next + step) % count + count) % count;
            if (slotRowLive(next)) {
                break;
            }
        }
        if (!slotRowLive(next)) {
            return;
        }
        at = next;
    }
    pauseCursor_ = at;
}

void Session::noteLoadRefused(std::string problem) {
    if (titleOpen()) {
        titleNote_ = problem;
    }
    say(std::move(problem));
}

void Session::pointSavePageCursor(int row) {
    if (!savePageOpen() || row == pauseCursor_ || !slotRowLive(row) || row < 0 ||
        row >= static_cast<int>(pauseRows().size())) {
        return;
    }
    slotArmed_ = -1;
    quitArmed_ = false;
    pauseCursor_ = row;
}

void Session::chooseTitle() {
    switch (pauseCursor_) {
        case kTitleNew:
            newGameRequested_ = true;
            return;
        case kTitleContinue: {
            const int newest = newestSaveSlot(saveSlots_);
            if (newest < 0) {
                say("NOTHING SAVED YET.");
                return;
            }
            loadRequest_ = saveSlotPath(saveDir_, newest);
            return;
        }
        case kTitleLoad:
            openLoadList();
            return;
        case kTitleSettings:
            // The options page, over the title; BACK comes home to this row
            // (returnToPause(3) -- SETTINGS sits on the same row in both).
            toggleOptions();
            return;
        case kTitleQuit:
            if (!quitArmed_) {
                quitArmed_ = true;
                return;
            }
            quitArmed_ = false;
            quitRequested_ = true;
            return;
        default:
            return;
    }
}

void Session::chooseSlotRow() {
    const std::vector<int> slots = slotListSlots();
    if (pauseCursor_ < 0 || pauseCursor_ >= static_cast<int>(slots.size())) {
        return;
    }
    const int slot = slots[static_cast<std::size_t>(pauseCursor_)];
    const SaveSlotInfo* info = nullptr;
    for (const SaveSlotInfo& one : saveSlots_) {
        if (one.slot == slot) {
            info = &one;
        }
    }
    if (pauseMode_ == PauseMode::SaveList) {
        // A FULL SLOT ASKS FIRST: the row turns into the question and the
        // second ENTER writes. An empty one just takes it.
        if (info != nullptr && info->present && slotArmed_ != slot) {
            slotArmed_ = slot;
            return;
        }
        slotArmed_ = -1;
        std::string problem;
        if (!saveToSlot(slot, &problem)) {
            say(problem);
            refreshSaveSlots();
            return;
        }
        refreshSaveSlots();
        say("SAVED -- " + slotName(slot) + ".");
        // Back to the menu it came from, on the SAVE row.
        pauseMode_ = PauseMode::Menu;
        pauseCursor_ = kPauseSaveRow;
        syncPanelAnim();
        return;
    }
    // LOAD.
    if (info == nullptr || !info->readable) {
        say(info != nullptr && info->present ? info->problem : std::string("THAT SLOT'S EMPTY."));
        return;
    }
    // LOADING OVER PLAY THAT ISN'T SAVED ASKS FIRST. From the title there's
    // nothing to lose and it just goes.
    if (listOpener_ == PauseMode::Menu && unsavedPlay() && slotArmed_ != slot) {
        slotArmed_ = slot;
        return;
    }
    slotArmed_ = -1;
    loadRequest_ = info->file;
}

void Session::backOutOfSavePage() {
    if (pauseMode_ == PauseMode::Title) {
        // The title has nowhere to go back to. ESC takes back a QUIT that was
        // half-pressed and otherwise does nothing.
        quitArmed_ = false;
        return;
    }
    if (slotArmed_ >= 0) {
        slotArmed_ = -1;
        return;
    }
    const bool fromTitle = listOpener_ == PauseMode::Title;
    const bool wasSave = pauseMode_ == PauseMode::SaveList;
    pauseMode_ = fromTitle ? PauseMode::Title : PauseMode::Menu;
    pauseCursor_ = fromTitle ? kTitleLoad : (wasSave ? kPauseSaveRow : kPauseLoadRow);
    quitArmed_ = false;
    syncPanelAnim();
}

DialogueViewState Session::savePageView() const {
    DialogueViewState view;
    const InputDevice dev = promptDevice_;
    const bool pad = dev == InputDevice::Pad;
    view.open = true;
    view.openAmount = std::max(panelAnim_.value(), 0.0F);
    view.phase = static_cast<float>(body_->stepCount()) / 60.0F;
    view.confirmKey = std::string(promptConfirmKey(dev));
    view.backKey = std::string(promptBackKey(dev));
    view.showDigits = !pad;
    view.replyAnchorTop = true;
    view.keywordCursor = -1;
    view.topics = pauseRows();
    view.cursor = std::clamp(pauseCursor_, 0, std::max(0, static_cast<int>(view.topics.size()) - 1));
    for (int i = 0; i < static_cast<int>(view.topics.size()); ++i) {
        if (!slotRowLive(i)) {
            view.dimRows.push_back(i);
        }
    }
    const std::string confirm(promptConfirmKey(dev));
    const std::string back(promptBackKey(dev));
    const std::string move(promptMoveKeys(dev));
    const auto line = [&view](std::string text) {
        view.replyHistory.push_back(DialogueHistoryEntry{std::move(text), {}});
    };

    if (pauseMode_ == PauseMode::Title) {
        view.speaker = "GRANADAD";
        view.epithet = "THE DARKSTREETS";
        view.bandSubject = "TITLE";
        const int newest = newestSaveSlot(saveSlots_);
        switch (view.cursor) {
            case kTitleNew:
                line("A NEW WIELDER, OFF THE BOAT AT DAWN.");
                break;
            case kTitleContinue:
                if (newest < 0) {
                    line("NOTHING SAVED YET.");
                } else {
                    for (const SaveSlotInfo& info : saveSlots_) {
                        if (info.slot == newest) {
                            line("PICK UP WHERE YOU LEFT OFF -- " + slotName(newest) + ".");
                            line(gameTimeLabel(info.header.day, info.header.secondOfDay) + ", " +
                                 info.header.place + ".");
                        }
                    }
                }
                break;
            case kTitleLoad: {
                int count = 0;
                for (const SaveSlotInfo& info : saveSlots_) {
                    count += info.readable ? 1 : 0;
                }
                line(count == 0 ? std::string("NOTHING SAVED YET.")
                                : std::to_string(count) + (count == 1 ? " SAVE" : " SAVES") +
                                      " ON DISK. PICK ONE.");
                break;
            }
            case kTitleSettings:
                line("KEYS, THE PAD, THE VIEW.");
                break;
            default:
                line("BACK TO THE DESKTOP.");
                break;
        }
        if (!titleNote_.empty()) {
            view.alert = titleNote_;
        }
        view.footKeys = {pageFootKey(move, "MOVE"), pageFootKey(confirm, "PICK")};
        return view;
    }

    const bool saving = pauseMode_ == PauseMode::SaveList;
    view.speaker = saving ? "SAVE" : "LOAD";
    view.bandSubject = saving ? "SAVE -- PICK A SLOT" : "LOAD -- PICK A SAVE";
    const std::vector<int> slots = slotListSlots();
    const int slot = slots.empty() ? -1 : slots[static_cast<std::size_t>(view.cursor)];
    const SaveSlotInfo* info = nullptr;
    for (const SaveSlotInfo& one : saveSlots_) {
        if (one.slot == slot) {
            info = &one;
        }
    }
    view.epithet = slotName(slot);
    if (info == nullptr || !info->present) {
        line(saving ? "EMPTY. IT'S YOURS." : "EMPTY.");
    } else if (!info->readable) {
        line(info->problem + ".");
        if (saving) {
            line("SAVING HERE WRITES OVER IT.");
        }
    } else {
        line(gameTimeLabel(info->header.day, info->header.secondOfDay) + ", " +
             info->header.place + ".");
        line("SAVED " + realDateLabel(info->header.realTimeSeconds) + ".");
        if (saving) {
            line("SAVING HERE WRITES OVER IT.");
        }
    }
    if (!saving && listOpener_ == PauseMode::Menu && unsavedPlay()) {
        line("WHAT YOU'VE DONE SINCE YOUR LAST SAVE GOES.");
    }
    if (!saveEnabled()) {
        view.alert = "SAVING IS OFF THIS RUN.";
    }
    view.footKeys = {pageFootKey(move, "MOVE"), pageFootKey(confirm, saving ? "SAVE" : "LOAD"),
                     pageFootKey(back, "BACK")};
    return view;
}

}  // namespace granadad::render
