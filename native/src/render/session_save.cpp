// PHASE 14: save and load. The Session's half of the .granasav -- which
// sections it writes, the load order, the post-load snaps -- and the three
// pages that ride the pause page (the title, the SAVE list, the LOAD list).
//
// See session.hpp's PHASE 14 blocks for the contract, savefile.hpp for the
// container and docs/design/PHASE-14-PLAN.md for the why.

#include "session_internal.hpp"

#include <chrono>
#include <cstdio>
#include <exception>

#include "granadad/render/epilogue.hpp"
#include "granadad/render/save_facts.hpp"
#include "granadad/sim/difficulty.hpp"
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
constexpr const char* kDungeonTag = "DUNG";
// PHASE 15 F1: the optional sections, each written only when it has something.
constexpr const char* kPersonaTag = "PRSN";
constexpr const char* kStreetGuiseTag = "WPRS";
constexpr const char* kSurfaceTag = "SURF";
// PHASE 15+ LANE C: where the character came from and the omen's gift --
// optional, written only for a character made through the guided steps.
constexpr const char* kOriginTag = "BORN";
// PHASE 15+ LANE M: the map's memory -- the fog of war and the passage stops
// a hand has called. Optional; written only once there's something in it.
constexpr const char* kMapMemoryTag = "FOGM";
// PHASE 15+ (A3): what's been put on bodies (Tavern::putOnCorpse). Optional;
// written only once something has been.
constexpr const char* kCorpseStashTag = "STSH";
// AUDIT ROUND 5 (A22): the duel's lesson, taught -- one byte, written only
// once it has been, so a save that never saw the lesson is the same bytes
// it always was. Presentation, never hashed: the lesson's hold is the
// Session's, not the dungeon's.
constexpr const char* kDuelLessonTag = "LESN";

/// Every section is version 1 in this build. A section's own layout moving
/// bumps its byte, never the container's.
constexpr std::uint8_t kSectionVersion = 1;

constexpr std::uint8_t kClockVersion = 1;
constexpr std::uint8_t kBooksVersion = 1;
/// Still version 1. PHASE 15 APPENDS (`epilogueSeen_`) rather than bumping:
/// a Phase 14 save just ends sooner and reads as the defaults.
constexpr std::uint8_t kSessionVersion = 1;

[[nodiscard]] bool readSessionHead(Reader& r, std::uint8_t& version) noexcept {
    const std::uint8_t a = r.u8();
    const std::uint8_t b = r.u8();
    const std::uint8_t v = r.u8();
    if (!r.ok() || a != 'S' || b != 'N' || v != kSessionVersion) {
        return false;
    }
    version = v;
    return true;
}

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

/// "20:00" from a second of the day.
[[nodiscard]] std::string clockLabel(std::int32_t second) {
    const auto two = [](std::int32_t v) {
        return (v < 10 ? std::string("0") : std::string()) + std::to_string(v);
    };
    return two((second / 3600) % 24) + ":" + two((second / 60) % 60);
}

/// Title rows, by index. OPTIONS keeps the digit the pause menu's own
/// OPTIONS row has (3), so BACK out of the options page lands on it from
/// either opener with the one returnToPause(3). PHASE 15+ (Lane F):
/// CONTINUE leads -- the row a returning player came for is the first one.
constexpr int kTitleContinue = 0;
constexpr int kTitleNew = 1;
constexpr int kTitleLoad = 2;
constexpr int kTitleSettings = 3;
// PHASE 15+ (A8): who made it, and the licences, before you've played a step.
constexpr int kTitleCredits = 4;
constexpr int kTitleQuit = 5;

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
    // A world built without its raws is a different world: a save from it
    // won't load into a good install. Checked once, here, where saving starts.
    rawsMissing_ = content::firstMissingRaw(config_.contentDir);
    // A NEW RUN: a new game, or a load. Never the sim's to know or hash --
    // it only answers "did THIS run write the autosave on disk?" for the
    // rotation, so the machine's clocks are fine to draw it from.
    const auto mix = [](std::uint64_t x) {
        x += 0x9E3779B97F4A7C15ull;
        x = (x ^ (x >> 30U)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27U)) * 0x94D049BB133111EBull;
        return x ^ (x >> 31U);
    };
    const auto wall = static_cast<std::uint64_t>(
        std::chrono::system_clock::now().time_since_epoch().count());
    const auto steady = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    branchId_ = mix(wall ^ mix(steady) ^ mix(reinterpret_cast<std::uintptr_t>(this)));
    if (branchId_ == 0) {
        branchId_ = 1;
    }
}

std::string Session::saveRefusal() const {
    if (!rawsMissing_.empty()) {
        return "CAN'T SAVE -- THE GAME'S FILES ARE INCOMPLETE.";
    }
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
    if (epilogueOpen() || creditsOpen()) {
        return "FINISH THE ENDING FIRST.";
    }
    if (!tavern_->canSave()) {
        // The room's own word on it -- today the same conversation the first
        // clause caught, said again in case the two ever drift.
        return "CAN'T SAVE WHILE YOU'RE TALKING.";
    }
    return {};
}

std::string Session::savePlaceLabel() const {
    if (inOutfallDungeon()) {
        return placeLabel();
    }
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
    // Which run wrote it -- the autosave rotation's question (save_slots.hpp).
    putU64(out, branchId_);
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
    // What the player picked to follow (the pull's arrow and the objective
    // row): losing it on a load is a visible loss, so it's carried.
    putU8(out, static_cast<std::uint32_t>(followedLead_.book));
    putI32(out, followedLead_.lead);
    // The quick bar's picked slot, and how many times the wheel's how-to has
    // been shown -- a hint the player has already had twice doesn't come
    // back because they loaded.
    putI32(out, quickSlot_);
    putI32(out, wheelHintShows_);
    // PHASE 15, appended: whether the player already watched the ending
    // epilogue and chose to continue in the district. A Phase 14 save stops
    // before it.
    putBool(out, epilogueSeen_);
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
    return encodeSaveBytes(realTimeSeconds);
}

std::vector<std::uint8_t> Session::encodeSaveBytes(std::uint64_t realTimeSeconds) const {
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
    if (dungeon_.active()) {
        std::vector<std::uint8_t> bytes;
        dungeon_.encodeSave(bytes);
        sections.push_back(section(kDungeonTag, std::move(bytes)));
    }
    // PHASE 15 F1: the optional sections. A save with none of these up is
    // laid out exactly as a Phase 14 one.
    if (tavern_->persona().active()) {
        std::vector<std::uint8_t> bytes;
        tavern_->persona().encodeSave(bytes);
        sections.push_back(section(kPersonaTag, std::move(bytes)));
    }
    if (people_ != nullptr && people_->guiseUp()) {
        std::vector<std::uint8_t> bytes;
        people_->encodeGuiseSave(bytes);
        sections.push_back(section(kStreetGuiseTag, std::move(bytes)));
    }
    if (!surfaceStash_.empty()) {
        sections.push_back(section(kSurfaceTag, surfaceStash_));
    }
    // PHASE 15+ (Lane F): FRNT (who, how long, the dial) and THMB (the
    // picture) -- optional, unhashed, read by the save browser.
    encodeFrontSections(sections);
    // PHASE 15+ LANE C: BORN, only when there is an origin to keep.
    if (tavern_->origin().active()) {
        std::vector<std::uint8_t> bytes;
        tavern_->origin().encodeSave(bytes);
        sections.push_back(section(kOriginTag, std::move(bytes)));
    }
    // PHASE 15+ (A3): STSH, only once something's been put on a body.
    if (!tavern_->corpseStash().empty()) {
        std::vector<std::uint8_t> bytes;
        tavern_->encodeCorpseStash(bytes);
        sections.push_back(section(kCorpseStashTag, std::move(bytes)));
    }
    // AUDIT ROUND 5 (A22): LESN, only once the lesson's been taught.
    if (duelFeel_.teachStage >= 3) {
        sections.push_back(section(kDuelLessonTag, std::vector<std::uint8_t>{1}));
    }
    // ===== PHASE 15+ LANE M =====
    if (!mapFog_.empty() || !stagesHeard_.empty()) {
        std::vector<std::uint8_t> bytes;
        encodeMapMemory(bytes);
        sections.push_back(section(kMapMemoryTag, std::move(bytes)));
    }
    // ===== END PHASE 15+ LANE M =====
    return sim::encodeSaveFile(header, sections);
}

// ---------------------------------------------------------------------------
// decode
// ---------------------------------------------------------------------------

bool Session::decodeSessionSection(std::span<const std::uint8_t> in) {
    Reader r(in);
    std::uint8_t version = 0;
    if (!readSessionHead(r, version)) {
        return false;
    }
    const SavedBoot boot = readBoot(r);
    // The session this decodes onto was built FROM these four; anything else
    // is a section from some other file.
    if (boot.world != config_.world || boot.seed != config_.worldSeed ||
        boot.startTimeOfDay != config_.timeOfDay || boot.courier != config_.courier) {
        return false;
    }
    // The run that wrote it. Not taken: a load is a new run, and its id
    // comes with the save context (setSaveContext).
    (void)r.u64();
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
    const std::uint8_t followedBook = r.u8();
    const std::int32_t followedLead = r.i32();
    const std::int32_t quickSlot = r.i32();
    const std::int32_t wheelHints = r.i32();
    (void)version;
    // PHASE 15, appended. A Phase 14 SESS ends right here.
    const bool epilogueSeen = r.done() ? false : r.boolean();
    if (!r.done()) {
        return false;
    }
    if (courierStage < 0 || courierStage > 2 || courierSteps < 0 ||
        landingMove > static_cast<std::uint8_t>(sim::RoofMove::Winded)) {
        return false;
    }
    if (followedBook >= static_cast<std::uint8_t>(kCaseBookCount) || followedLead < -1 ||
        quickSlot < 0 || quickSlot > 9 || wheelHints < 0) {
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
    followedLead_.book = static_cast<CaseBookId>(followedBook);
    followedLead_.lead = followedLead;
    quickSlot_ = quickSlot;
    wheelHintShows_ = std::min(wheelHints, kWheelHintShows);
    epilogueSeen_ = epilogueSeen;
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
        std::uint8_t sessVersion = 0;
        if (!readSessionHead(peek, sessVersion)) {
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
    if (const sim::SaveSection* dung = file.find(kDungeonTag); dung != nullptr) {
        if (dung->version > kSectionVersion) {
            return refuse("SAVED BY A NEWER BUILD");
        }
        if (!out->dungeon_.decodeSave(dung->bytes)) {
            return refuse("SAVE IS MALFORMED");
        }
    }
    // PHASE 15. A Phase 14 save that finished the trail read the Drowned Hold
    // when it still closed the case. The case closes in the Parlour now, so it
    // comes back open, the outfall turned around and the dungeon ahead. CK
    // can't see the dungeon, so it's settled here, once DUNG is in.
    (void)out->casebook_.reopenOldTrailClose(out->dungeon_.thinFellowState() ==
                                             sim::DungeonBossState::Settled);
    // PHASE 15 F1: the optional sections, each after the one it rides on.
    // PHASE 15+ LANE C: BORN rides the room. Absent on every older save and
    // every quick start, which load exactly as before.
    if (const sim::SaveSection* born = file.find(kOriginTag); born != nullptr) {
        if (born->version > kSectionVersion) {
            return refuse("SAVED BY A NEWER BUILD");
        }
        if (!out->tavern_->origin().decodeSave(born->bytes)) {
            return refuse("SAVE IS MALFORMED");
        }
    }
    // PHASE 15+ (A3): STSH rides the room too. Absent on every older save.
    if (const sim::SaveSection* stash = file.find(kCorpseStashTag); stash != nullptr) {
        if (stash->version > kSectionVersion) {
            return refuse("SAVED BY A NEWER BUILD");
        }
        if (!out->tavern_->decodeCorpseStash(stash->bytes)) {
            return refuse("SAVE IS MALFORMED");
        }
    }
    // AUDIT ROUND 5 (A22): the lesson, taught, stays taught across a load.
    if (const sim::SaveSection* lesson = file.find(kDuelLessonTag); lesson != nullptr) {
        if (lesson->version > kSectionVersion) {
            return refuse("SAVED BY A NEWER BUILD");
        }
        if (lesson->bytes.size() != 1 || lesson->bytes[0] != 1) {
            return refuse("SAVE IS MALFORMED");
        }
        out->duelFeel_.teachStage = 3;
    }
    for (const char* tag : {kPersonaTag, kStreetGuiseTag, kSurfaceTag}) {
        const sim::SaveSection* one = file.find(tag);
        if (one == nullptr) {
            continue;
        }
        if (one->version > kSectionVersion) {
            return refuse("SAVED BY A NEWER BUILD");
        }
        bool ok = true;
        if (tag == kPersonaTag) {
            ok = out->tavern_->persona().decodeSave(one->bytes);
        } else if (tag == kStreetGuiseTag) {
            ok = out->people_ != nullptr && out->people_->decodeGuiseSave(one->bytes);
        } else {
            // The surface waiting at the top of the grate. Checked the way a
            // load checks any file, so a bad one is refused now, not at Merle's.
            ok = out->inOutfallDungeon() && sim::decodeSaveFile(one->bytes).ok();
            if (ok) {
                out->surfaceStash_ = one->bytes;
            }
        }
        if (!ok) {
            return refuse("SAVE IS MALFORMED");
        }
    }
    // PHASE 15+ (Lane F): the browser's facts and the dial, when the file has
    // them; a save from before them plays exactly as it always did.
    (void)out->decodeFrontSections(file);
    // ===== PHASE 15+ LANE M: the map's memory (optional) =====
    if (const sim::SaveSection* fog = file.find(kMapMemoryTag); fog != nullptr) {
        if (fog->version > kSectionVersion) {
            return refuse("SAVED BY A NEWER BUILD");
        }
        if (!out->decodeMapMemory(fog->bytes)) {
            return refuse("SAVE IS MALFORMED");
        }
    }
    // ===== END PHASE 15+ LANE M =====
    out->timeOfDay_ = timeOfDay;
    out->elapsedSeconds_ = elapsed;
    out->stepsThisSecond_ = stepsThisSecond;

    // 5. AND NOTHING REPLAYS AS NEW: the constructor's frame-one pass again,
    //    over the state that is there now.
    // PHASE 15 G3: except the room's idea of where the body is. That pass
    // re-tells the room from the body, and a save taken after a placement or
    // a turn with no step since (the escape capture's eye on the gap, the
    // entry capture by the bars) came back with a different room and a
    // different hash. The room keeps what it saved; the next step tells it,
    // exactly as it would have told the session that saved.
    const std::int32_t roomX = out->tavern_->playerXQ8();
    const std::int32_t roomY = out->tavern_->playerYQ8();
    const std::int32_t roomBand = out->tavern_->playerBand();
    const sim::Angle roomYaw = out->tavern_->playerYaw();
    out->seedAfterLoad();
    out->tavern_->setPlayer(roomX, roomY, roomBand);
    out->tavern_->setPlayerYaw(roomYaw);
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
    // G1: nor do the lines queued behind it (a fresh dungeon session's
    // hand-over, before the save put the real ember back).
    sayQueue_.clear();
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
        std::fprintf(stderr, "granadad: save failed: %s\n", error.c_str());
        return fail("COULDN'T WRITE THE SAVE -- " + slotName(slot) + " IS AS IT WAS.");
    }
    lastSavedTick_ = engine_->current_tick();
    return true;
}

bool Session::autosave() {
    if (!saveEnabled() || !saveRefusal().empty()) {
        return false;
    }
    const std::uint64_t now = wallClock_ ? wallClock_() : 0;
    std::string refusal;
    const std::vector<std::uint8_t> bytes = encodeSave(now, &refusal);
    if (bytes.empty()) {
        return false;
    }
    const std::filesystem::path live = saveSlotPath(saveDir_, kAutosaveSlot);
    const std::filesystem::path older = saveSlotPath(saveDir_, kOlderAutosaveSlot);

    // THE ROTATION (save_slots.hpp). Only a GOOD autosave from ANOTHER run
    // steps down to OLDER AUTOSAVE. One that won't open -- damaged, cut
    // short, a newer build's -- is worth nothing as a fallback and must never
    // push a good older copy off the disk: it's written over in place and
    // the older one is left alone. This run's own is just written over.
    std::vector<std::uint8_t> liveBytes;
    std::error_code ec;
    const std::uint64_t liveBranch =
        std::filesystem::is_regular_file(live, ec) && readSaveBytes(live, liveBytes, nullptr)
            ? saveBranchOf(liveBytes)
            : 0;
    const bool rotate = liveBranch != 0 && liveBranch != branchId_;

    const auto failed = [&](const std::string& error) {
        discardStagedSave(live);
        discardStagedSave(older);
        std::fprintf(stderr, "granadad: autosave failed: %s\n", error.c_str());
        // Where the progress the player can still count on is.
        std::string safe = "NO EARLIER AUTOSAVE TO FALL BACK ON";
        if (liveBranch != 0) {
            safe = "THE AUTOSAVE IS AS IT WAS";
        } else if (readSaveSlot(saveDir_, kOlderAutosaveSlot).readable) {
            safe = "OLDER AUTOSAVE IS AS IT WAS";
        }
        say("AUTOSAVE FAILED -- " + safe + ".");
        saveToast_ = "AUTOSAVE FAILED -- " + safe;
        return false;
    };
    // 1. EVERYTHING NEW ON THE DISK FIRST: the new autosave, and (rotating)
    //    a copy of the one it replaces, both staged and flushed. Nothing
    //    live has moved, so a write that fails here leaves both slots as
    //    they were.
    std::string error;
    if (!stageSaveFile(live, bytes, &error)) {
        return failed(error);
    }
    if (rotate && !stageSaveFile(older, liveBytes, &error)) {
        return failed(error);
    }
    // 2. The new autosave into place, in one move. Refused: both slots are
    //    still exactly as they were.
    if (!commitStagedSave(live, &error)) {
        return failed(error);
    }
    lastSavedTick_ = engine_->current_tick();
    // 3. The other run's copy into OLDER AUTOSAVE. It was on the disk before
    //    step 2 moved anything, so even a refusal here loses nothing: the
    //    copy stays as autosave-older.granasav.tmp and the player is told.
    if (rotate && !commitStagedSave(older, &error)) {
        std::fprintf(stderr, "granadad: autosave rotation failed: %s\n", error.c_str());
        say("AUTOSAVED -- THE LAST RUN'S IS IN AUTOSAVE-OLDER.GRANASAV.TMP.");
        saveToast_ = "AUTOSAVED -- THE LAST RUN'S IS IN THE .TMP";
        return true;
    }
    saveToast_ = rotate ? "AUTOSAVED -- THE LAST RUN'S IS OLDER AUTOSAVE" : "AUTOSAVED";
    return true;
}

std::uint64_t Session::saveBranchOf(std::span<const std::uint8_t> bytes) {
    const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
    if (!file.ok()) {
        return 0;
    }
    const sim::SaveSection* sess = file.find(kSessionTag);
    if (sess == nullptr) {
        return 0;
    }
    Reader r(sess->bytes);
    std::uint8_t sessVersion = 0;
    if (!readSessionHead(r, sessVersion)) {
        return 0;
    }
    (void)readBoot(r);
    const std::uint64_t branch = r.u64();
    return r.ok() ? branch : 0;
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
    ++saveSlotsGen_;  // PHASE 15+ (Lane F): the browser's cache key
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
    const std::string why = saveEnabled() ? saveRefusal() : std::string("SAVING IS OFF THIS RUN.");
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
    deleteArmed_ = -1;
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
    deleteArmed_ = -1;
    // On the newest save, the one a player most likely came for -- the top
    // row, now the list is newest first.
    pauseCursor_ = 0;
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
    return {"CONTINUE", "NEW GAME", "LOAD", "OPTIONS", "CREDITS",
            quitArmed_ ? sure : std::string("QUIT GRANADAD")};
}

std::vector<int> Session::slotListSlots() const {
    std::vector<int> out;
    if (pauseMode_ == PauseMode::LoadList) {
        // PHASE 15+ (Lane F): THE LOAD LIST IS THE SAVES ON THE DISK, NEWEST
        // FIRST -- the two autosaves and the three slots mixed by when they
        // were written, a damaged one under every good one, and no empty
        // slot taking a row. Nothing on the disk is the empty state.
        return slotsNewestFirst(saveSlots_);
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
        if (slot == deleteArmed_) {
            // PHASE 15+ (Lane F): the browser's DELETE asks in the row, the
            // way WRITE OVER IT does, and names the key that answers it.
            out.push_back(slotName(slot) + " -- DELETE IT FOR GOOD? " +
                          std::string(promptDeleteKey(promptDevice_)));
            continue;
        }
        if (info == nullptr) {
            SaveSlotInfo empty;
            empty.slot = slot;
            out.push_back(slotRowLabel(empty));
        } else if (info->readable && info->facts.has_value() && !info->facts->name.empty()) {
            // PHASE 15+ (Lane F): who, what, where. The rank, the time played
            // and the real-world stamp ride the right-hand column.
            std::string row = slotName(slot) + "  " + info->facts->name;
            if (!info->facts->calling.empty()) {
                row += ", " + info->facts->calling;
            }
            if (!info->header.place.empty()) {
                row += "  " + info->header.place;
            }
            out.push_back(row);
        } else {
            out.push_back(slotRowLabel(*info));
        }
    }
    return out;
}

std::vector<std::string> Session::slotListRight() const {
    // PHASE 15+ (Lane F): the browser's second column, parallel to
    // slotListRows(): the Legend rank and the time played when the save
    // knows them, then when it was written, short.
    std::vector<std::string> out;
    for (const int slot : slotListSlots()) {
        const SaveSlotInfo* info = slotInfo(slot);
        if (info == nullptr || !info->readable || slot == slotArmed_ || slot == deleteArmed_) {
            out.emplace_back();
            continue;
        }
        std::string right;
        if (info->facts.has_value()) {
            if (!info->facts->rank.empty()) {
                right += info->facts->rank + "  ";
            }
            right += playTimeShort(info->facts->playSeconds) + "  ";
        }
        right += realDateShort(localClockSeconds(info->header.realTimeSeconds));
        out.push_back(std::move(right));
    }
    return out;
}

bool Session::slotRowLive(int row) const {
    if (pauseMode_ == PauseMode::Menu) {
        // Every menu row takes the cursor -- a dimmed SAVE included, so
        // ENTER on it can say why.
        return row >= 0 && row < static_cast<int>(pauseRows().size());
    }
    if (pauseMode_ == PauseMode::Title) {
        return row != kTitleContinue || newestSaveSlot(saveSlots_) >= 0;
    }
    if (pauseMode_ == PauseMode::SaveList) {
        return true;
    }
    if (pauseMode_ == PauseMode::Epilogue || pauseMode_ == PauseMode::Credits) {
        return row >= 0 && row < static_cast<int>(pauseRows().size());
    }
    if (pauseMode_ == PauseMode::Guise) {
        const auto rows = static_cast<int>(tavern_->guises().rows().size());
        if (row < 0 || row > rows) {
            return false;
        }
        return row < rows || tavern_->presentedGuise() != sim::Guise::None;
    }
    const std::vector<int> slots = slotListSlots();
    if (row < 0 || row >= static_cast<int>(slots.size())) {
        return false;
    }
    for (const SaveSlotInfo& info : saveSlots_) {
        if (info.slot == slots[static_cast<std::size_t>(row)]) {
            // PHASE 15+ (Lane F): a file that won't open still takes the
            // cursor -- dimmed, ENTER says why, and DELETE clears it off.
            return info.present;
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
    if (!frontPageOpen() || row == pauseCursor_ || !slotRowLive(row) || row < 0 ||
        row >= static_cast<int>(pauseRows().size())) {
        return;
    }
    slotArmed_ = -1;
    deleteArmed_ = -1;
    quitArmed_ = false;
    pauseNote_.clear();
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
        case kTitleCredits:
            openCredits();
            creditsFromTitle_ = true;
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
    deleteArmed_ = -1;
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
        saveToast_ = "SAVED -- " + slotName(slot);
        // Back to the menu it came from, on the SAVE row, the answer printed
        // where the question was asked.
        pauseMode_ = PauseMode::Menu;
        pauseCursor_ = kPauseSaveRow;
        pauseNote_ = "SAVED -- " + slotName(slot) + ".";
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
    if (pauseMode_ == PauseMode::Epilogue) {
        if (epilogueCard_ > 0) {
            --epilogueCard_;
            pauseCursor_ = 0;
        }
        return;
    }
    if (pauseMode_ == PauseMode::Credits && creditsFromTitle_) {
        // PHASE 15+ (A8): off the title, ESC goes home to the title.
        creditsBackToTitle();
        return;
    }
    if (pauseMode_ == PauseMode::Credits) {
        // ESC from credits returns the player cleanly to the district.
        epilogueSeen_ = true;
        pauseOpen_ = false;
        pauseMode_ = PauseMode::Menu;
        pauseCursor_ = 0;
        quitArmed_ = false;
        syncPanelAnim();
        return;
    }
    if (pauseMode_ == PauseMode::Guise) {
        pauseOpen_ = false;
        pauseMode_ = PauseMode::Menu;
        pauseCursor_ = 0;
        quitArmed_ = false;
        syncPanelAnim();
        return;
    }
    if (slotArmed_ >= 0 || deleteArmed_ >= 0) {
        slotArmed_ = -1;
        deleteArmed_ = -1;
        return;
    }
    const bool fromTitle = listOpener_ == PauseMode::Title;
    const bool wasSave = pauseMode_ == PauseMode::SaveList;
    pauseMode_ = fromTitle ? PauseMode::Title : PauseMode::Menu;
    pauseCursor_ = fromTitle ? kTitleLoad : (wasSave ? kPauseSaveRow : kPauseLoadRow);
    quitArmed_ = false;
    syncPanelAnim();
}

FrontPageState Session::frontPageView() const {
    FrontPageState view;
    const InputDevice dev = promptDevice_;
    view.open = true;
    view.openAmount = std::max(panelAnim_.value(), 0.0F);
    view.showDigits = dev != InputDevice::Pad;
    view.rows = pauseRows();
    view.cursor = std::clamp(pauseCursor_, 0, std::max(0, static_cast<int>(view.rows.size()) - 1));
    const std::string confirm(promptConfirmKey(dev));
    const std::string back(promptBackKey(dev));
    const std::string move(promptMoveKeys(dev));
    const auto findSlot = [this](int slot) -> const SaveSlotInfo* {
        for (const SaveSlotInfo& info : saveSlots_) {
            if (info.slot == slot) {
                return &info;
            }
        }
        return nullptr;
    };
    // A save's own answer ("SAVED -- SLOT 2.", a refusal said out loud) is
    // printed on the page it was asked from, in the alert ink.
    const std::string said = messageSteps_ > 0 ? message_ : std::string();

    if (pauseMode_ == PauseMode::Title) {
        view.title = true;
        view.heading = "GRANADAD";
        view.subheading = "THE DARKSTREETS";
        // PHASE 15+ (Lane F): THE EPIGRAPH. The novel's own line on where
        // the city really lives -- Lord of Trojia L2328, Zradist's first look
        // at the suburbs this whole game is set in.
        view.epigraph = "OUTSIDE THE INNER WALLS WAS WHERE THE TRUE CHARACTER OF THE CITY WAS.";
        for (int i = 0; i < static_cast<int>(view.rows.size()); ++i) {
            if (!slotRowLive(i)) {
                view.dimRows.push_back(i);
            }
        }
        const int newest = newestSaveSlot(saveSlots_);
        switch (view.cursor) {
            case kTitleNew:
                // R3 (D15): the MC is Gabri's apprentice, never the Wielder
                // (the owner's ruling, 2026-12-10; Gabri's own sheet holds the
                // title, content/raws/companions/gabri.json).
                view.detail.push_back("GABRI'S APPRENTICE, OFF THE BOAT AT DAWN.");
                break;
            case kTitleContinue:
                if (const SaveSlotInfo* info = findSlot(newest); info != nullptr) {
                    // A sentence, not a slot readout: where the game picks up.
                    const std::int32_t second = std::max(info->header.secondOfDay, 0);
                    // PHASE 15+ (Lane F): and who, when the save knows.
                    std::string line;
                    if (info->facts.has_value() && !info->facts->name.empty()) {
                        line = info->facts->name;
                        if (!info->facts->calling.empty()) {
                            line += ", " + info->facts->calling;
                        }
                        line += " -- DAY ";
                    } else {
                        line = "CONTINUE -- DAY ";
                    }
                    line += std::to_string(info->header.day) + ", " + clockLabel(second);
                    if (!info->header.place.empty()) {
                        line += ", " + info->header.place;
                    }
                    view.detail.push_back(line + ".");
                } else {
                    view.detail.push_back("NOTHING SAVED YET.");
                }
                break;
            case kTitleLoad: {
                int count = 0;
                for (const SaveSlotInfo& info : saveSlots_) {
                    count += info.readable ? 1 : 0;
                }
                view.detail.push_back(count == 0 ? std::string("NOTHING SAVED YET.")
                                                 : std::to_string(count) +
                                                       (count == 1 ? " SAVE" : " SAVES") +
                                                       " ON DISK. PICK ONE.");
                break;
            }
            case kTitleSettings:
                view.detail.push_back("THE KEYS, THE WINDOW, THE SOUND, HOW HARD IT HITS.");
                break;
            case kTitleCredits:
                view.detail.push_back("WHO MADE IT, AND WHOSE ART AND SOUND IT CARRIES.");
                break;
            default:
                view.detail.push_back("BACK TO THE DESKTOP.");
                break;
        }
        // The note: a load that just refused, or -- said up front, not left
        // for CONTINUE to skip in silence -- an autosave that won't open.
        view.note = titleNote_;
        if (view.note.empty()) {
            for (const int slot : {kAutosaveSlot, kOlderAutosaveSlot}) {
                const SaveSlotInfo* info = findSlot(slot);
                if (info != nullptr && info->present && !info->readable) {
                    view.note = slotProblemLine(*info) +
                                (newest >= 0 ? " -- CONTINUE LOADS " + slotName(newest)
                                             : std::string(" -- NOTHING ELSE TO CONTINUE"));
                    break;
                }
            }
        }
        // ROUND 5 (the player): NOT THE STREET'S LINE. The title runs the
        // ward behind it, and the row's own toasts ("HARL'S YARD IS OPEN --
        // E 17...") took the note and pushed CONTINUE's who-and-where off
        // the band at 720. The title's notes are its own (above); a load's
        // refusal comes through titleNote_ (noteLoadRefused).
        view.keys = {FrontPageKey{move, "MOVE"}, FrontPageKey{confirm, "PICK"}};
        return view;
    }

    if (pauseMode_ == PauseMode::Menu) {
        // The build stamp rides the menu's heading, where it always has.
        view.heading = "GRANADAD";
        view.subheading = std::string(sim::build_info().version);
        // The clock and the place, here rather than in the corner: the
        // header band has the top edge while the menu's up, and the pause
        // is where a player stands still to read the hour.
        view.detail.push_back(gameTimeLabel(tavern_->dayNumber() + 1,
                                            static_cast<std::int32_t>(timeOfDay_)) +
                              ", " + savePlaceLabel() + ".");
        // SAVE dims while it would refuse; the row still takes the cursor,
        // and ENTER on it says why.
        // And it says why without being pressed: the reason is the note by
        // default, the row keeps its digit, and a key never changes meaning.
        std::string why;
        if (!saveEnabled()) {
            why = "SAVING IS OFF THIS RUN.";
        } else {
            why = saveRefusal();
        }
        if (!why.empty()) {
            view.dimRows.push_back(kPauseSaveRow);
        }
        view.note = !pauseNote_.empty() ? pauseNote_ : why;
        view.keys = {FrontPageKey{move, "MOVE"}, FrontPageKey{confirm, "PICK"},
                     FrontPageKey{back, "BACK"}};
        return view;
    }

    if (pauseMode_ == PauseMode::Epilogue) {
        view.title = true;
        view.wrapDetail = true;
        view.heading = "THE DOCKS";
        const int total = std::max(1, static_cast<int>(epilogueLines_.size()));
        const int at = std::clamp(epilogueCard_, 0, total - 1);
        view.subheading = "AFTER THE OUTFALL  " + std::to_string(at + 1) + "/" +
                          std::to_string(total);
        if (!epilogueLines_.empty()) {
            view.detail.push_back(epilogueLines_[static_cast<std::size_t>(at)]);
        }
        // PHASE 15 (F3): no key row here. NEXT and SKIP TO CREDITS are the
        // page's own rows; MOVE and PICK under them only said it twice.
        return view;
    }

    if (pauseMode_ == PauseMode::Credits) {
        view.title = true;
        view.wrapDetail = true;
        view.holdDetail = true;
        view.heading = "GRANADAD";
        const std::vector<std::vector<std::string>> pages = creditPages();
        const int page = std::clamp(creditsPage_, 0, static_cast<int>(pages.size()) - 1);
        view.subheading = "THE DARKSTREETS  " + std::to_string(page + 1) + "/" + std::to_string(pages.size());
        view.detail = pages[static_cast<std::size_t>(page)];
        view.keys = {FrontPageKey{std::string(promptPageKeys(dev)), "MORE"}, FrontPageKey{confirm, "PICK"},
                     FrontPageKey{back, creditsFromTitle_ ? "BACK" : "CONTINUE"}};
        return view;
    }

    if (pauseMode_ == PauseMode::Guise) {
        view.heading = "RING OF ILLUSION";
        view.subheading = "ACT AS";
        const auto& rows = tavern_->guises().rows();
        for (int i = 0; i < static_cast<int>(view.rows.size()); ++i) {
            if (!slotRowLive(i)) {
                view.dimRows.push_back(i);
            }
        }
        if (!tavern_->guises().menuLine().empty()) {
            view.detail.push_back(tavern_->guises().menuLine());
        }
        if (view.cursor >= 0 && view.cursor < static_cast<int>(rows.size())) {
            const sim::GuiseRow& picked = rows[static_cast<std::size_t>(view.cursor)];
            if (!picked.line.empty()) {
                view.detail.push_back(picked.line);
            }
        } else {
            view.detail.push_back("LET THE ILLUSION FALL. WALK AS YOURSELF.");
        }
        view.note = said;
        view.keys = {FrontPageKey{move, "MOVE"}, FrontPageKey{confirm, "WEAR FACE"},
                     FrontPageKey{back, "BACK"}};
        return view;
    }

    const bool saving = pauseMode_ == PauseMode::SaveList;
    const std::vector<int> slots = slotListSlots();
    view.heading = saving ? "SAVE" : "LOAD";
    // PHASE 15+ (Lane F): THE BROWSER. The subheading counts what's there;
    // the right-hand column carries the rank, the time played and the stamp;
    // the header band carries the picture and the rest of the facts.
    if (saving) {
        view.subheading = "PICK A SLOT";
    } else if (slots.empty()) {
        view.subheading = "NOTHING ON THE DISK";
    } else {
        view.subheading = std::to_string(slots.size()) +
                          (slots.size() == 1 ? " SAVE" : " SAVES") + ", NEWEST FIRST";
    }
    view.rowsRight = slotListRight();
    for (int i = 0; i < static_cast<int>(view.rows.size()); ++i) {
        const SaveSlotInfo* rowInfo =
            i < static_cast<int>(slots.size()) ? findSlot(slots[static_cast<std::size_t>(i)])
                                               : nullptr;
        if (!slotRowLive(i) || (!saving && (rowInfo == nullptr || !rowInfo->readable))) {
            view.dimRows.push_back(i);
        }
    }
    const int slot = slots.empty() ? -1 : slots[static_cast<std::size_t>(view.cursor)];
    const SaveSlotInfo* info = findSlot(slot);
    if (!saving && slots.empty()) {
        // THE EMPTY STATE: said plainly, with where saves come from.
        view.detail.push_back("NOTHING SAVED YET.");
        view.detail.push_back("A NIGHT IN A BED SAVES, AND SO DOES QUITTING.");
    } else if (info == nullptr || !info->present) {
        view.pictureBox = true;
        view.pictureNote = "EMPTY";
        view.detail.push_back(saving ? "EMPTY -- SAVE HERE." : "EMPTY.");
    } else if (!info->readable) {
        view.pictureBox = true;
        view.pictureNote = "WON'T OPEN";
        view.detail.push_back(slotProblemLine(*info) + ".");
        view.detail.push_back(saving ? "SAVING HERE WRITES OVER IT."
                                     : std::string(promptDeleteKey(dev)) + " CLEARS IT OFF THE DISK.");
    } else {
        view.pictureBox = true;
        view.picture = info->thumb.has_value() ? &*info->thumb : nullptr;
        view.pictureNote = "NO PICTURE";
        if (info->facts.has_value() && !info->facts->name.empty()) {
            std::string who = info->facts->name;
            if (!info->facts->calling.empty()) {
                who += ", " + info->facts->calling;
            }
            view.detail.push_back(who + ".");
        } else if (!info->facts.has_value()) {
            // A save from before names: what it does know, and no guessing.
            view.detail.push_back("SAVED BEFORE THE GAME KEPT NAMES.");
        }
        std::string where = gameTimeLabel(info->header.day, info->header.secondOfDay);
        if (!info->header.place.empty()) {
            where += ", " + info->header.place;
        }
        view.detail.push_back(where + ".");
        if (info->facts.has_value()) {
            std::string record;
            if (!info->facts->rank.empty()) {
                record = "KNOWN AS " + info->facts->rank + ". ";
            }
            record += "PLAYED " + playTimeWords(info->facts->playSeconds) + ".";
            if (info->facts->difficulty != 0) {
                record += " " + sim::difficultyLabel(info->facts->difficulty) + ".";
            }
            view.detail.push_back(record);
        }
        view.detail.push_back(
            "SAVED " + realDateWords(localClockSeconds(info->header.realTimeSeconds)) + ".");
        if (saving) {
            view.detail.push_back("SAVING HERE WRITES OVER IT.");
        }
    }
    if (!saving && listOpener_ == PauseMode::Menu && unsavedPlay() && info != nullptr &&
        info->readable) {
        view.detail.push_back("WHAT YOU'VE DONE SINCE YOUR LAST SAVE GOES.");
    }
    view.note = said;
    if (view.note.empty() && !saveEnabled()) {
        view.note = "SAVING IS OFF THIS RUN.";
    }
    view.keys.clear();
    if (saving || !slots.empty()) {
        view.keys.push_back(FrontPageKey{move, "MOVE"});
    }
    if (saving || (info != nullptr && info->readable)) {
        view.keys.push_back(FrontPageKey{confirm, saving ? "SAVE" : "LOAD"});
    }
    if (info != nullptr && info->present) {
        view.keys.push_back(FrontPageKey{std::string(promptDeleteKey(dev)), "DELETE"});
    }
    view.keys.push_back(FrontPageKey{back, "BACK"});
    return view;
}

// ---------------------------------------------------------------------------
// PHASE 15 (Lane A): ending -- epilogue, credits, continue / new game
// ---------------------------------------------------------------------------

void Session::openEpilogue() {
    dismissOverlays();
    epilogueLines_ = epilogueLines(casebook_, legend());
    epilogueCard_ = 0;
    pauseOpen_ = true;
    pauseMode_ = PauseMode::Epilogue;
    listOpener_ = PauseMode::Epilogue;
    slotArmed_ = -1;
    quitArmed_ = false;
    pauseNote_.clear();
    pauseCursor_ = 0;
    firstRun_ = false;
    syncPanelAnim();
}

void Session::openCredits() {
    dismissOverlays();
    creditsPage_ = 0;
    creditsFromTitle_ = false;
    pauseOpen_ = true;
    pauseMode_ = PauseMode::Credits;
    listOpener_ = PauseMode::Credits;
    slotArmed_ = -1;
    quitArmed_ = false;
    pauseNote_.clear();
    pauseCursor_ = 0;
    firstRun_ = false;
    syncPanelAnim();
}

void Session::finishOutfallCase() {
    casebook_.markClosed();
    if (!epilogueSeen_) {
        openEpilogue();
    }
}

std::optional<Session::PendingWorldTransition> Session::takeWorldTransition() {
    std::optional<PendingWorldTransition> out = std::move(pendingWorldTransition_);
    pendingWorldTransition_.reset();
    return out;
}

void Session::carryRunTo(Session& next) const {
    // THE RUN'S OWN FLAGS -- what SESS carries for a load, carried across the
    // hop the same way, so nothing re-arms on the far side. The courier above
    // all: a fresh session used to start its count again and hand you paper in
    // the drowned crypt.
    next.writServed_ = writServed_;
    next.evictKnocked_ = evictKnocked_;
    next.evictEverKnocked_ = evictEverKnocked_;
    next.evictDoorSaid_ = evictDoorSaid_;
    next.courierStage_ = courierStage_;
    next.courierSteps_ = courierSteps_;
    next.sheetCarry_ = sheetCarry_;
    next.sheetTakeSaid_ = sheetTakeSaid_;
    next.firstRun_ = firstRun_;
    next.followedLead_ = followedLead_;
    next.quickSlot_ = quickSlot_;
    next.wheelHintShows_ = wheelHintShows_;
    next.epilogueSeen_ = epilogueSeen_;
    // PHASE 15+ LANE M: the map remembers both sides of the grate.
    next.mapFog_ = mapFog_;
    next.stagesHeard_ = stagesHeard_;
    // AUDIT ROUND 5 (A22): a lesson taught is taught on the far side too.
    if (duelFeel_.teachStage >= 3) {
        next.duelFeel_.teachStage = 3;
    }
    // THE CLOCK KEEPS RUNNING. Time spent under the ward is time gone up top.
    next.engine_->restore_tick(engine_->current_tick());
    next.timeOfDay_ = timeOfDay_;
    next.elapsedSeconds_ = elapsedSeconds_;
    next.stepsThisSecond_ = stepsThisSecond_;
    next.lastSavedTick_ = lastSavedTick_;
    // AND THE DUNGEON, both ways: the bosses stay settled and the grate knows
    // you came out through Merle's.
    if (dungeon_.active()) {
        std::vector<std::uint8_t> buf;
        dungeon_.encodeSave(buf);
        (void)next.dungeon_.decodeSave(buf);
    }
}

std::unique_ptr<Session> Session::executeWorldTransition(const SessionConfig& baseConfig) {
    const std::optional<PendingWorldTransition> req = takeWorldTransition();
    if (!req.has_value() || req->world.empty()) {
        return nullptr;
    }
    SessionConfig nextCfg = baseConfig;
    if (nextCfg.contentDir.empty()) {
        nextCfg.contentDir = config_.contentDir;
    }
    nextCfg.world = req->world;
    nextCfg.worldSeed = config_.worldSeed;
    nextCfg.timeOfDay = timeOfDay_;
    nextCfg.timeOfDayGiven = true;
    nextCfg.courier = config_.courier;
    nextCfg.openingPage = false;
    nextCfg.grantStarterSpells = false;
    nextCfg.spawnX = req->spawnX;
    nextCfg.spawnY = req->spawnY;
    nextCfg.spawnBand = req->spawnBand;
    nextCfg.spawnYaw = req->spawnYaw;
    nextCfg.spawnYawGiven = true;

    // PHASE 15 F1. COMING BACK UP, THE WARD IS THE ONE YOU LEFT. Going down the
    // grate stashes the surface's own save; coming out through Merle's floor
    // loads it back -- the dead stay dead, the shops keep what you sold them,
    // the Gull keeps your room -- and the player's sheet goes on top. Only a
    // dungeon nobody walked into (a capture, --world) builds a fresh surface.
    const bool goingDown = req->world == "outfall_dungeon" && !inOutfallDungeon();
    std::unique_ptr<Session> next;
    if (!goingDown && !surfaceStash_.empty() && req->world != config_.world) {
        SessionConfig back = baseConfig;
        if (back.contentDir.empty()) {
            back.contentDir = config_.contentDir;
        }
        next = loadSave(back, surfaceStash_, nullptr);
    }
    const bool restored = next != nullptr;
    if (restored) {
        // The ward didn't stop while you were under it: wind it on by the time
        // spent below, the way a wait does (skipSeconds), before the run's own
        // ledgers go on top. A skip is less than a day round the clock face,
        // so a long stay below goes on a day at a time: the ward's calendar
        // and its hour end up where the run's clock says, however long it was.
        std::int64_t below = elapsedSeconds_ - next->elapsedSeconds_;
        while (below > 0) {
            const std::int64_t leg = below < sim::kSecondsPerDay ? below : sim::kSecondsPerDay - 1;
            next->skipSeconds(static_cast<int>(leg));
            below -= leg;
        }
    } else {
        next = std::make_unique<Session>(nextCfg);
    }
    next->setControls(controls_);
    if (!saveDir_.empty()) {
        next->setSaveContext(saveDir_, wallClock_);
    }
    // WHO YOU ARE GOES DOWN THE GRATE WITH YOU. The save browser's name,
    // calling and PLAYED are the run's, not the world's -- a save made below
    // (or back up top) is still yours. The picture too, until a page over the
    // new world stages a fresher one.
    next->characterName_ = characterName_;
    next->characterCalling_ = characterCalling_;
    next->playSteps_ = playSteps_;
    if (next->saveThumb_.empty()) {
        next->saveThumb_ = saveThumb_;
    }
    if (goingDown) {
        next->surfaceStash_ = encodeSaveBytes(wallClock_ ? wallClock_() : 0);
    }

    // Carry casebooks, full dialogue ledgers (factions, crimes/stash, skills,
    // social memory, contracts, learned topics, journal), grimoire, attributes,
    // purse, kit + worn gear, full persona (guise + per-guise heat/warrants/
    // breaks), and epilogue state into the destination world.
    {
        std::vector<std::uint8_t> buf;
        casebook_.encodeSave(buf);
        (void)next->casebook_.decodeSave(buf);
        buf.clear();
        sheetBook_.encodeSave(buf);
        (void)next->sheetBook_.decodeSave(buf);
        buf.clear();
        evictBook_.encodeSave(buf);
        (void)next->evictBook_.decodeSave(buf);
        buf.clear();
        tavern_->dialogue().encodeSave(buf);
        (void)next->tavern_->dialogue().decodeSave(buf);
        const std::vector<std::uint8_t> sp = tavern_->encodeSpellState();
        (void)next->tavern_->decodeSpellState(sp.data(), sp.size());
    }
    next->applyPlayerAttributes(tavern_->playerAttributes());
    next->tavern_->setPlayerCoin(tavern_->playerCoin());
    // The pack exactly as it is, worn slots and THEIRS marks included -- onto
    // a fresh room or over the one the stash put back alike.
    next->tavern_->adoptPlayerKit(tavern_->kit());
    // PHASE 15+ LANE C: the origin and today's gift cross the hop too.
    if (tavern_->origin().active()) {
        std::vector<std::uint8_t> obuf;
        tavern_->origin().encodeSave(obuf);
        (void)next->tavern_->origin().decodeSave(obuf);
    }
    {
        std::vector<std::uint8_t> pbuf;
        tavern_->persona().encodeSave(pbuf);
        (void)next->tavern_->persona().decodeSave(pbuf);
        if (next->people_ != nullptr) {
            next->people_->setPlayerGuise(next->tavern_->presentedGuise(),
                                          next->tavern_->presentedWatchKin(),
                                          next->tavern_->presentedPosture());
        }
    }
    next->tavern_->lowerPlayerHands();
    carryRunTo(*next);
    if (restored) {
        // Standing where the hop said, not where the stash left you (the grate).
        next->placeBodyAt(req->spawnX, req->spawnY, req->spawnBand);
        next->body_->setYaw(req->spawnYaw);
        next->syncTavernToBody();
    }
    // Every last-seen edge read off the world as it now stands, so the hop
    // doesn't replay a case close or a purse change as news. The arrival line
    // the constructor set (the grate's) survives it. G1: Gabri's hand-over
    // doesn't -- a dungeon carried back down already had its ember handed
    // (carryRunTo put the real one back), so he isn't at the bars twice.
    std::vector<std::string> queued = std::move(next->sayQueue_);
    if (dungeon_.active()) {
        const std::vector<std::string> his = gabriBeats();
        queued.erase(std::remove_if(queued.begin(), queued.end(),
                                    [&his](const std::string& line) {
                                        return std::find(his.begin(), his.end(), line) != his.end();
                                    }),
                     queued.end());
    }
    {
        std::string line = std::move(next->message_);
        const auto lineSteps = next->messageSteps_;
        const std::int64_t savedTick = next->lastSavedTick_;
        next->seedAfterLoad();
        next->message_ = std::move(line);
        next->messageSteps_ = lineSteps;
        next->lastSavedTick_ = savedTick;
    }
    next->sayQueue_ = std::move(queued);
    // G1: a rung earned below waits for the street to hear of it. The plates
    // held under the ward ride the hop up and say themselves once the
    // ending's pages are closed (rungPlatesHeld).
    if (inOutfallDungeon()) {
        next->rungPlateQueue_.insert(next->rungPlateQueue_.end(), rungPlateQueue_.begin(),
                                     rungPlateQueue_.end());
    }
    if (req->openEpilogueOnArrive) {
        next->finishOutfallCase();
    }
    return next;
}

std::vector<std::string> Session::epilogueRows() const {
    const int total = static_cast<int>(epilogueLines_.size());
    if (epilogueCard_ + 1 < total) {
        return {"NEXT", "SKIP TO CREDITS"};
    }
    return {"CREDITS"};
}

std::vector<std::string> Session::creditsRows() const {
    if (creditsFromTitle_) {
        return {"BACK TO THE TITLE"};
    }
    return {"CONTINUE IN THE DISTRICT", "NEW GAME"};
}

void Session::creditsBackToTitle() {
    creditsFromTitle_ = false;
    creditsPage_ = 0;
    pauseOpen_ = true;
    pauseMode_ = PauseMode::Title;
    listOpener_ = PauseMode::Title;
    pauseCursor_ = kTitleCredits;
    quitArmed_ = false;
    pauseNote_.clear();
    syncPanelAnim();
}

void Session::chooseEpilogue() {
    const int total = static_cast<int>(epilogueLines_.size());
    if (pauseCursor_ == 0 && epilogueCard_ + 1 < total) {
        ++epilogueCard_;
        pauseCursor_ = 0;
        return;
    }
    openCredits();
}

void Session::pageCredits(int delta) {
    if (!creditsOpen() || delta == 0) {
        return;
    }
    const int count = static_cast<int>(creditPages().size());
    creditsPage_ = ((creditsPage_ + delta) % count + count) % count;
}

void Session::chooseCredits() {
    if (creditsFromTitle_) {
        creditsBackToTitle();
        return;
    }
    epilogueSeen_ = true;
    if (pauseCursor_ == 1) {
        newGameRequested_ = true;
        return;
    }
    pauseOpen_ = false;
    pauseMode_ = PauseMode::Menu;
    pauseCursor_ = 0;
    quitArmed_ = false;
    syncPanelAnim();
}

// ---------------------------------------------------------------------------
// PHASE 15 (Lane R): Ring of Illusion guise picker
// ---------------------------------------------------------------------------

void Session::openGuiseMenu() {
    if (!tavern_->wearingIllusionRing()) {
        say("PUT THE RING ON FIRST.");
        return;
    }
    dismissOverlays();
    pauseOpen_ = true;
    pauseMode_ = PauseMode::Guise;
    listOpener_ = PauseMode::Guise;
    slotArmed_ = -1;
    quitArmed_ = false;
    pauseNote_.clear();
    pauseCursor_ = 0;
    const sim::Guise active = tavern_->presentedGuise();
    const auto& rows = tavern_->guises().rows();
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].guise == active) {
            pauseCursor_ = static_cast<int>(i);
            break;
        }
    }
    firstRun_ = false;
    syncPanelAnim();
}

std::vector<std::string> Session::guiseRows() const {
    std::vector<std::string> out;
    const sim::Guise active = tavern_->presentedGuise();
    for (const sim::GuiseRow& row : tavern_->guises().rows()) {
        out.push_back(row.guise == active ? row.name + "  (WORN)" : row.name);
    }
    out.emplace_back("DROP GUISE");
    return out;
}

void Session::chooseGuiseRow() {
    const auto& rows = tavern_->guises().rows();
    std::string line;
    if (pauseCursor_ >= 0 && pauseCursor_ < static_cast<int>(rows.size())) {
        (void)tavern_->setGuise(rows[static_cast<std::size_t>(pauseCursor_)].guise, &line);
    } else {
        (void)tavern_->setGuise(sim::Guise::None, &line);
    }
    if (people_ != nullptr) {
        people_->setPlayerGuise(tavern_->presentedGuise(), tavern_->presentedWatchKin(),
                                tavern_->presentedPosture());
    }
    if (!line.empty()) {
        say(line);
    }
    pauseOpen_ = false;
    pauseMode_ = PauseMode::Menu;
    pauseCursor_ = 0;
    quitArmed_ = false;
    syncPanelAnim();
}

}  // namespace granadad::render
