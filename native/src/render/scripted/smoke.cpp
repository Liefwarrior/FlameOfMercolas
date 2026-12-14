// Scripted capture drivers: smoke.
#include "scripted.hpp"

#include <map>
#include <algorithm>  // CLIMAX (V18): std::max
#include <cctype>  // R3-BODIES: std::toupper
#include <cstdlib>  // CLIMAX (V18): std::abs

#include "granadad/render/playthrough.hpp"  // PHASE 15+ LANE M: --map-walk

namespace granadad::render {

namespace {

/// Whether a body at a Q8 point is IN THE FRAME from where the player
/// stands: inside the horizontal field of view the live settings give the
/// camera, with a clear lens line to it (cameraSightClear) and nobody drawn
/// in the way (bodyBetween). The proof a composed shot owes -- a frame of a
/// voice line is a frame of its speaker, or the summary says it is not.
[[nodiscard]] bool speakerInView(const Session& session, std::int32_t xQ8, std::int32_t yQ8,
                                 std::int32_t band, std::int32_t speakerId) noexcept {
    if (band != session.body().band()) {
        return false;
    }
    const std::int32_t dx = xQ8 - session.body().x();
    const std::int32_t dy = yQ8 - session.body().y();
    if (dx == 0 && dy == 0) {
        return false;
    }
    // The bearing to the body against the facing, in BAM, folded to a
    // signed half turn; inside the half field of view with a small margin so
    // a body on the very edge of the frame does not count as in it.
    const sim::Angle bearing = bearingToward(session, xQ8, yQ8);
    std::int32_t off = static_cast<std::int32_t>((bearing - session.body().yaw()) & (sim::kTurnFull - 1));
    if (off > sim::kTurnFull / 2) {
        off -= sim::kTurnFull;
    }
    // hfovTan is tan(half the horizontal field of view): the half angle
    // back out of it, in BAM.
    constexpr double kTwoPi = 6.283185307179586;
    const double halfFovRadians = std::atan(static_cast<double>(session.camera().hfovTan));
    const std::int32_t halfFov =
        static_cast<std::int32_t>(halfFovRadians * static_cast<double>(sim::kTurnFull) / kTwoPi);
    constexpr std::int32_t kEdgeMarginBam = 1024;  // ~5.6 degrees
    if (std::abs(off) > halfFov - kEdgeMarginBam) {
        return false;
    }
    return cameraSightClear(session.tiles(), session.body().x(), session.body().y(), xQ8, yQ8, band,
                            false) &&
           !bodyBetween(session, xQ8, yQ8, band, speakerId);
}

/// How many beats runContractLine tries to land.
constexpr std::int32_t kContractBeats = 6;

/// And how many the `held` ending stops after -- taken and sanctioned, the
/// job still live. See the ending's own note inside runContractLine.
constexpr std::int32_t kContractHeldBeats = 2;

/// How many beats runNemesisLine tries to land: he was nobody, a fist fight
/// lost in the world, a rematch fought to the lethal flip AND lost to the
/// room's own blows, a third loss fought and lost the same way with a cudgel
/// in his hand (each with the death ceremony over the revive), the blade and
/// the Kill three wins put in his hands, a house, and a charge on the roll.
constexpr std::int32_t kNemesisBeats = 7;

/// 3D SLICE ONE (ship lane). What `--nemesis=death` owes: it stops ON PURPOSE
/// on the boards of the rematch (beats 1-3), the death ceremony still
/// playing, so three is the whole of what that ending can land.
constexpr std::int32_t kNemesisDeathBeats = 3;

/// BARKS LANE (feel/build). THE WATCH ON SEEN VIOLENCE, played through the
/// real verbs: the walk in, the blade, one swing at a man Cull can see, the
/// halt on the alert row, the arrest at reach, the street. Five beats:
///   1. Watchman Cull is in the house and can SEE the player where they stand
///      (Tavern::noticeBy, the three-clause rule -- asked, not assumed).
///   2. Steel drawn and a swing thrown at a patron: a LETHAL-class fight is
///      live with the fists-up stance holding a blade.
///   3. He goes Closing on VIOLENCE within seconds -- no glance gate, no die --
///      and the halt is on the alert row in HIS name, out of watch.halt.
///   4. The arrest at reach, the report's cause VIOLENCE (the contraband path,
///      applyArrest), the sentence in the report.
///   5. Turned loose on the Tarwalk with the arrest line on the row.
/// "halt" ends the drive at beat 3 so a capture holds the halt itself.
constexpr std::int32_t kWatchHaltBeats = 5;

/// What `--watch-halt=halt` owes: it stops the step he starts Closing.
constexpr std::int32_t kWatchHaltStopBeats = 3;

/// What `--voice=watch` owes. See runWatchRevealLine.
constexpr std::int32_t kWatchRevealBeats = 4;

/// How many beats each `--voice=` ending owes. See runVoiceLine.
[[nodiscard]] std::int32_t voiceBeatsFor(const std::string& ending) noexcept {
    if (ending == "farewell" || ending == "moved" || ending == "react") {
        return 3;
    }
    if (ending == "watch") {
        return kWatchRevealBeats;
    }
    return 2;  // pass, overheard, hold
}

// ---------------------------------------------------------------------------
// KIT BUILD: the Kit, played
// ---------------------------------------------------------------------------

/// THE KIT LINE, through the real verbs. Two in the afternoon on the Tarwalk
/// (daylight for the coil on the boards), the clock forward to four the next
/// morning for the lifts (the house empty, so a thing on a chair can be
/// named and taken with nobody to see it and no bouncer's ladder started),
/// and forward again to two for Ox on the door. Ten beats, each an ending:
///   1. take     the crosshair reads TAKE ROPE  48DR over the coil on the
///               Tarwalk (nobody's), and the press takes it
///   2. theirs   in the house at four: the lantern on Hobbin's table from
///               Maell's chair -- TAKE LANTERN  THEIRS in the Owned accent --
///               then the knife on Edda's and the coat on Colm's, each a lift
///               under the witness rule with nobody to witness it
///   3. sheet    the clock at two; the Character tile open on the carried
///               rows: IN HAND FISTS, the four worn slots at NOTHING, LOAD n
///               / 240 DRAMS, the rows with their weights and worths
///   4. equip    the coat WORN and the knife IN HAND by the tile's own press
///   5. slot     the knife bound to slot 3 by LEFT/RIGHT, the number pressed,
///               the strip up with KNIFE on it
///   6. dr       the knife bared, fists on Ox Gullbane, his blow turned by the
///               coat -- COAT TURNS n on the row, stopped on that step
///   7. search   the knife back in hand, Ox put down for good, SEARCH OX
///               GULLBANE  DEAD on the crosshair and his kit on the list
///   8. load     everything off him and the bottle and the hood off the
///               tables: the body near its budget, the legs at half, the tile
///               open on the LOAD line
///   9. drop     out to the Tarwalk, the coil put down through the tile's own
///               X, the body stepped back to look at it on the boards -- the
///               3D frame
///  10. done     the tile again on what is left (the default)
constexpr std::int32_t kKitBeats = 10;

[[nodiscard]] std::int32_t kitBeatsFor(const std::string& ending) {
    if (ending == "take") {
        return 1;
    }
    if (ending == "theirs") {
        return 2;
    }
    if (ending == "sheet") {
        return 3;
    }
    if (ending == "equip") {
        return 4;
    }
    if (ending == "pack") {
        return 5;
    }
    if (ending == "slot") {
        return 5;
    }
    if (ending == "dr") {
        return 6;
    }
    if (ending == "search") {
        return 7;
    }
    if (ending == "load") {
        return 8;
    }
    if (ending == "drop") {
        return 9;
    }
    return kKitBeats;
}

// ---------------------------------------------------------------------------
// JUSTICE BUILD (HEARING PAGE LANE): the court, played
// ---------------------------------------------------------------------------

/// How many beats runCourtLine tries to land, by ending. THE PAGE (the
/// default): Cull can SEE the player beside a patron; the paper -- lifts in
/// his sight until the row reads WANTED; taken at reach with paper, his own
/// line on the row with his hand on you; the plate, and the body at the
/// Mission's door with the page up. Three. "cull" stops on the second beat,
/// his line on the alert row in the room (two); "taken" stops on the plate,
/// TAKEN TO THE MISSION over black before the page (three); "paper" adds
/// HEAR THE PAPER open (four); "armed" presses I DID IT once, the row armed
/// with SURE on its tail and the priest pressing for the answer (four);
/// "plea" adds I DID IT pleaded and the check block on the page (four);
/// "deny" is the other plea, I DID NOT, weighed with THE PRIEST IS A MAN in
/// the block (four); "hand" takes the Skyrunners' oath off Finch first and
/// then the same road, so the paper asks for the hand and I DID IT lands
/// THE HAND (four); "serve" pleads I DID IT and TAKES the sentence row --
/// the coin paid, the nights or the days on the world clock, the record
/// closed, TURNED LOOSE on the row with the day it ended on (five).
///
/// The killing's endings: "bloodtag" stops on the corpse, WANTED FOR BLOOD
/// on the HUD (one); "ropepage" is a killing before the Watch drinks, the
/// paper with blood on it, taken to a rope hearing, I DID IT and THE ROPE
/// passed -- the rope hearing page, THE DROP offered and not taken (four);
/// "rope" takes the drop: the plate with the end rows under it (five);
/// "newman" arms the rope's own first row after the plate (six) and takes
/// it, the answer main() reads to open the creation window again (seven).
/// "wanted" stops on the first beat: the tag on the HUD, paper out, nobody's
/// hand on you yet (one).
///
/// BARKS & GATE LANE. A line before this one may leave the clock at eight
/// (--flame, the Mission's own hour: what you gave at the door is the only
/// coin the Flame reads, so the fine's tier is reached by GIVING first); the
/// court then waits for Cull through the wait page's own jump, exactly as
/// the rope line does after its killing.
constexpr std::int32_t kCourtBeats = 3;

constexpr std::int32_t kCourtCullBeats = 2;

constexpr std::int32_t kCourtTakenBeats = 3;

constexpr std::int32_t kCourtPaperBeats = 4;

constexpr std::int32_t kCourtArmedBeats = 4;

constexpr std::int32_t kCourtPleaBeats = 4;

constexpr std::int32_t kCourtServeBeats = 5;

constexpr std::int32_t kCourtBloodTagBeats = 1;

constexpr std::int32_t kCourtRopeBeats = 5;

constexpr std::int32_t kCourtNewManBeats = 7;

[[nodiscard]] std::int32_t courtBeatsFor(const std::string& ending) {
    if (ending == "wanted" || ending == "bloodtag") {
        return ending == "wanted" ? 1 : kCourtBloodTagBeats;
    }
    if (ending == "cull") {
        return kCourtCullBeats;
    }
    if (ending == "taken") {
        return kCourtTakenBeats;
    }
    if (ending == "paper") {
        return kCourtPaperBeats;
    }
    if (ending == "armed") {
        return kCourtArmedBeats;
    }
    if (ending == "plea" || ending == "deny" || ending == "hand") {
        return kCourtPleaBeats;
    }
    if (ending == "serve") {
        return kCourtServeBeats;
    }
    if (ending == "ropepage" || ending == "streetblood") {
        return kCourtRopePageBeats;
    }
    if (ending == "rope") {
        return kCourtRopeBeats;
    }
    if (ending == "newman") {
        return kCourtNewManBeats;
    }
    return kCourtBeats;
}

// ---------------------------------------------------------------------------
// S9: the burglary, played
// ---------------------------------------------------------------------------

/// How many beats runBurgleLine tries to land: crouch, stand in a dark doorway
/// unseen, a hand in a coat, up the stair, wire into a guest's box, the lock
/// open, and the box emptied.
constexpr std::int32_t kBurgleBeats = 7;

/// How many beats runCaseLine tries to land: the sheet in hand, the sheet
/// read, the Gull door lead, the wait to the small hours, the box lead on the
/// guest floor, Finch put down with fists, taken up, and delivered to the
/// Mission. Eight.
constexpr std::int32_t kCaseBeats = 8;

/// How many beats runEvictionLine tries to land on the PARTICIPATE path: the
/// hire off Maell (the writ heard, the open-hand bar passed), the writ read
/// on the Letters tile, the Netters' gate lead read, the wait to the evening
/// the door will answer, the Marrow door lead read, the knock, the serve, and
/// the walk back to the Mission with the writ -- The Evictor in hand and the
/// book closed. Nine.
constexpr std::int32_t kEvictBeats = 9;

/// The DISRUPT path owes fewer: everything up to and including the knock (six
/// beats), then the walk-back-unserved to Maell and the yield -- eight, and
/// no weapon.
constexpr std::int32_t kEvictRefuseBeats = 8;

// ---------------------------------------------------------------------------
// THE RUNG PLATE: --rung, a rung raised through the real verbs
// ---------------------------------------------------------------------------

/// The two beats a `--rung` run owes: the rung rose, and the plate is up.
constexpr std::int32_t kRungBeats = 2;

}  // namespace

int scriptedStartHour(const SmokeRunConfig& config) noexcept {
    // ONE IN THE MORNING, and the hour is the point.
    //
    // Finch keeps the snug from ten at night, so the line cannot start before
    // then -- but S6 put the ward's law in the same taproom between nine and
    // one, and a man who commits all six of the ward's crimes in one evening
    // with the impound keeper three tables away is a man who loses a hand for
    // it. That is the game working: the run was arrested on its way back from
    // the last delivery and lost two of its nine beats, with `sentence=maimed`
    // printed in its own summary.
    //
    // So the scripted burglar does what a burglar does and starts after the
    // Watch has gone home. Finch is still in the snug until three; Watchman
    // Cull left at one. Nothing about the line changed -- the hour did, and the
    // hour is now part of what the line teaches.
    if (config.skyrun) {
        return 1;
    }
    if (config.spell) {
        // Phase 11: light showcase at 22:00 dark night; heal at 10:00 morning;
        // bolt/calm/frenzy at 19:00 dusk so figures and spell light both pop.
        if (config.spellMode == "light") {
            return 22;
        }
        if (config.spellMode == "heal") {
            return 10;
        }
        return 19;
    }
    if (config.dialoguePage || config.journal) {
        return 20;
    }
    // THE RUNG PLATE. Each track's shortest path is one of the smoke's own
    // lines' beats, so each borrows that line's hour -- see runRungLine.
    if (!config.rung.empty()) {
        sim::LegendTrack track = sim::LegendTrack::Wire;
        if (legendTrackFromKey(config.rung, track)) {
            switch (track) {
                case sim::LegendTrack::Wire:
                    return 2;  // the burglar's hour: doors barred, lanterns out
                case sim::LegendTrack::Roofs:
                    return 18;  // six in the evening: the lead, the Gull and the harbour under the plate, not a black sky (the skyrun's own one in the morning is a card over nothing)
                case sim::LegendTrack::Flame:
                    return 9;  // the trail's: nine, the Mission's door open (test_casebook's own hour for it)
                case sim::LegendTrack::Trade:
                    return 21;  // the bounty's: Cull and Maell in one room
                case sim::LegendTrack::Law:
                    return 23;  // Cull on his stool, the Watch tests' own hour
            }
        }
    }
    // KIT BUILD. Two in the afternoon: daylight on the quay for the coil
    // the crosshair names and the coil put down at the end. The line moves
    // its own clock to four the next morning for the lifts (the house
    // empty, nobody to see them, no bouncer's ladder started) and back to
    // two for Ox and the coat's turn -- see runKitLine.
    if (config.kit || config.pack) {
        return 14;
    }
    // OBLIVION-PLAN phase 9. Eight in the morning: daylight on the quay for
    // the stands, and an hour short of the loadouts' frame, which the line
    // puts on nine itself (the same morning) once the body is dressed and
    // back on the spawn -- the hour the before frames (--time=9) were taken
    // at. The line moves its own clock to four for a stand that is somebody's,
    // to two in the afternoon for Ox, and to eight in the evening for the
    // Gull's frame -- see runGearLine.
    if (config.gear) {
        return 8;
    }
    // Father Maell takes an evening hour in the Gull between seven and half
    // past nine. Eight is the middle of it, which is also the default.
    if (config.flame) {
        return 20;
    }
    // The bounty wants two men in one room: Watchman Cull comes in at nine and
    // Father Maell leaves at half past. Quarter past is the only quarter of an
    // hour in the day when the ward will both sell you the work and sign for
    // it.
    if (config.contract) {
        return 21;
    }
    // The nemesis arc wants a labourer on shift and a room with his own guild
    // in it: Tarn Wrenhale keeps the taproom from six in the evening until one,
    // and the crowd he is enlisted out of is there from seven. Eight.
    if (config.nemesis) {
        return 20;
    }
    // The Watch line wants the impound keeper in the room and the room full
    // enough to swing at somebody in his sight: Watchman Cull keeps the Gull
    // from nine until one. Eleven, the watch tests' own hour.
    if (config.watchHalt) {
        return 23;
    }
    // VOICE LANE. The Watch ending is the Watch line's own hour; the Gull
    // ending wants the room full (eight); the street endings want the
    // Tarwalk crowded, which it is at four in the afternoon.
    if (config.voice) {
        if (config.voiceEnd == "watch") {
            return 23;
        }
        return (config.voiceEnd == "react" || config.voiceEnd == "hold") ? 20 : 16;
    }
    // STREET SENSES (9a completion). The street assault wants the Tarwalk at
    // its fullest: the day trades start at seven and work the quay through the
    // afternoon. Sixteen, the panic tests' and the gate's violence leg's own
    // hour -- a crowd to scatter.
    if (config.streetAssault) {
        return 16;
    }
    // JUSTICE BUILD. The court line wants Cull on his stool for the arrest
    // (eleven, the Watch line's own hour) -- except the rope, whose killing
    // is made at eight before he arrives and waits for him through the wait
    // page's own jump.
    if (config.court) {
        return courtEndingHangs(config.courtEnd) ? 20 : 23;
    }
    // TWO IN THE MORNING, and the hour is the whole point of the line.
    //
    // The Gull shuts at two: the doors are barred, the lanterns and the table
    // candles are out (Tavern::houseLights only shows them while isOpen()), the
    // hearth is banked from three, and the crowd has gone. What is left is a
    // dark room with a handful of night staff in it -- which is the only state
    // of this building a burglary is actually possible in, and proving that is
    // the point of `--burgle`. Later than three and there is nobody left to
    // creep past at all; earlier than two and the doors are open and the room
    // is lit. Run it at eight in the evening and it lands fewer beats and says
    // so, which is the game working.
    if (config.burgle) {
        return 2;
    }
    // COURIER CASE. Eight in the evening: the courier hail and the door lead
    // want the Gull open and the ward awake, and runCaseLine waits to two on
    // its own for the break-in -- demonstrating the clock the tutorial
    // teaches rather than skipping the lesson by starting in the dark.
    if (config.caseRun) {
        return 20;
    }
    // EVICTION CASE. Eight in the evening: Father Maell takes his hour in the
    // Gull between seven and half past nine (the courier and flame lines lean
    // on the same fact), so the hire is answerable at the start, and the
    // family-door beat wants the rota to have walked the serfs home -- which
    // eight is past. runEvictionLine skips forward to the door hour on its
    // own if the run started earlier, but starting IN Maell's hour is what
    // lets the hire be the first thing that happens.
    if (config.evictionRun) {
        return 20;
    }
    // The roof line needs the door open and nobody in particular.
    return -1;
}

void applyCaptureStaging(SmokeRunConfig& config, bool sheetGear, bool headless) noexcept {
    config.session.clearStage = headless && config.gear;
    // A gear FIGHT frame holds it too: the house's warning has the alert
    // row, and a passer-by's bark captioned under it stacked two subtitle
    // bars over the fight (round 4's shield, guard and gull blocks).
    const bool gearFightShot =
        config.gear && (config.punch || config.chargeSteps > 0 || config.block);
    config.session.holdVoiceBand = headless && (sheetGear || gearFightShot);
    config.session.hideInteractPrompt = headless && sheetGear;
    // --yaw on --sheet=gear is an ORBIT round the figure, not the body's
    // facing (which the gear frame sets): moved off the spawn's yaw.
    config.session.figureOrbitDegrees = 0.0F;
    if (headless && sheetGear && config.gear && config.session.spawnYawGiven) {
        config.session.figureOrbitDegrees =
            static_cast<float>(config.session.spawnYaw) * (360.0F / 65536.0F);
        config.session.spawnYawGiven = false;
        config.session.spawnYaw = 0;
    }
}

// ==== PHASE 15+ LANE F: THE FRONT DOOR'S DRIVE ===============================
//
// The saves a returning player would have, made the way the game makes them:
// a real session per save, standing in a real place at a real hour, its
// picture read off the 3D frame by the client's own thumbnail readback
// (config.thumbShutter), written by saveToSlot / autosave. Then one save from
// before pictures and names (the same file with FRNT and THMB taken out, as a
// Phase 15 build wrote it) and one cut short on the disk. Then the page,
// opened by the calls a keypress makes.
//
// The names are the ward's own (content/raws/names/names.json: serf given
// "Sella", surname "Tarbeck"; Hesk is companions/hesk.json); the callings are
// callings.json's Dockhand and Hesk's own epithet.
namespace {

struct FrontSeed {
    int slot = 0;
    std::string world;
    std::int32_t x = -1;
    std::int32_t y = -1;
    std::int32_t band = -1;
    std::int32_t yaw = 0;
    int hour = 20;
    std::string name;
    std::string calling;
    int steps = 60;
    std::uint64_t ago = 0;
    std::int32_t dial = 0;
};

bool seedFrontSave(const SmokeRunConfig& config, const std::filesystem::path& dir,
                   std::uint64_t stamp, const FrontSeed& one) {
    SessionConfig cfg = config.session;
    cfg.timeOfDay = one.hour * 3600;
    cfg.timeOfDayGiven = true;
    if (!one.world.empty()) {
        cfg.world = one.world;
    }
    if (one.x >= 0) {
        cfg.spawnX = one.x;
        cfg.spawnY = one.y;
        cfg.spawnBand = one.band;
        cfg.spawnYaw = one.yaw;
        cfg.spawnYawGiven = true;
    }
    Session other(cfg);
    other.stepMany(sim::MoveInput{}, one.steps);
    other.setCharacterIdentity(one.name, one.calling);
    other.setDifficulty(one.dial);
    if (config.thumbShutter) {
        SaveThumb thumb;
        if (config.thumbShutter(other, thumb)) {
            other.stageSaveThumbnail(std::move(thumb));
        }
    }
    const std::uint64_t when = stamp - one.ago;
    other.setSaveContext(dir, [when] { return when; });
    return one.slot == kAutosaveSlot ? other.autosave() : other.saveToSlot(one.slot);
}

/// The file in `slot` as a build before Phase 15+ wrote it: FRNT and THMB
/// taken out, everything else byte for byte.
bool ageFrontSave(const std::filesystem::path& dir, int slot) {
    std::vector<std::uint8_t> bytes;
    if (!readSaveBytes(saveSlotPath(dir, slot), bytes, nullptr)) {
        return false;
    }
    const sim::SaveDecodeResult file = sim::decodeSaveFile(bytes);
    if (!file.ok()) {
        return false;
    }
    std::vector<sim::SaveSection> kept;
    for (const sim::SaveSection& one : file.sections) {
        if (one.tag != sim::saveTag(kFrontFactsTag) && one.tag != sim::saveTag(kThumbTag)) {
            kept.push_back(one);
        }
    }
    return writeSaveAtomically(saveSlotPath(dir, slot), sim::encodeSaveFile(file.header, kept),
                               nullptr);
}

void seedFrontSaves(const SmokeRunConfig& config, const std::filesystem::path& dir,
                    std::uint64_t stamp, bool withBroken, bool& ok) {
    // On the Tarwalk at nine at night, ten minutes ago -- the autosave.
    FrontSeed street;
    street.slot = kAutosaveSlot;
    street.hour = 21;
    street.name = "SELLA TARBECK";
    street.calling = "DOCKHAND";
    street.steps = 3 * 60 * 60;
    street.ago = 10 * 60;
    ok = seedFrontSave(config, dir, stamp, street) && ok;
    // In the Gull, earlier that evening, looking in off the door.
    FrontSeed gull = street;
    gull.slot = 1;
    gull.x = 153;
    gull.y = 68;
    gull.band = 19;
    gull.yaw = sim::angle_from_degrees(180);
    gull.hour = 19;
    gull.steps = 2 * 60 * 60;
    gull.ago = 2 * 60 * 60;
    ok = seedFrontSave(config, dir, stamp, gull) && ok;
    // Hesk, under the ward, two nights back, on HARD.
    FrontSeed hold;
    hold.slot = 2;
    hold.world = "outfall_dungeon";
    hold.hour = 2;
    hold.name = "HESK";
    hold.calling = "GABRI'S APPRENTICE";
    hold.steps = 60 * 60;
    hold.ago = 2 * 24 * 60 * 60 + 5 * 60 * 60;
    hold.dial = 40;
    ok = seedFrontSave(config, dir, stamp, hold) && ok;
    // A save from before names and pictures, a month old.
    FrontSeed old = street;
    old.slot = 3;
    old.hour = 8;
    old.steps = 60;
    old.ago = 31 * 24 * 60 * 60;
    ok = seedFrontSave(config, dir, stamp, old) && ageFrontSave(dir, 3) && ok;
    // And, for the browser, one cut short on the disk: the first half of a
    // good file. (The title says so too, up front -- but its frame is the
    // one a player sees most, so that frame is shot without it.)
    std::vector<std::uint8_t> bytes;
    if (withBroken && readSaveBytes(saveSlotPath(dir, 1), bytes, nullptr)) {
        bytes.resize(bytes.size() / 2);
        ok = writeSaveAtomically(saveSlotPath(dir, kOlderAutosaveSlot), bytes, nullptr) && ok;
    }
}

void landedFront(Session& session, const SmokeRunConfig& config, const std::filesystem::path& dir,
                 std::uint64_t stamp, SmokeRunResult& result) {
    const std::string& page = config.front;
    bool landed = false;
    const bool empty = page == "title-empty" || page == "load-empty";
    const bool withSaves = !empty && (page.rfind("title", 0) == 0 || page.rfind("load", 0) == 0 ||
                                      page == "save" || page == "delete");
    bool seeded = true;
    if (withSaves) {
        seedFrontSaves(config, dir, stamp, page.rfind("title", 0) != 0, seeded);
    }
    const auto pauseTo = [&session](int row) {
        session.togglePause();
        session.movePauseCursor(row);
        session.choosePause();
    };
    if (page == "title" || page == "title-empty") {
        session.openTitle();
        landed = session.titleOpen();
    } else if (page.rfind("load", 0) == 0 || page == "delete") {
        pauseTo(5);
        landed = session.saveListOpen() &&
                 session.pauseMode() == Session::PauseMode::LoadList;
        // load-N: the cursor N rows down the list.
        if (page.size() > 5 && page[4] == '-' && page != "load-empty") {
            session.movePauseCursor(std::atoi(page.c_str() + 5));
        }
        if (page == "delete") {
            session.deleteSelectedSave();
            landed = landed && session.deleteArmed();
        }
    } else if (page == "save") {
        pauseTo(4);
        landed = session.saveListOpen();
    } else if (page.rfind("options", 0) == 0 || page.rfind("rebind", 0) == 0) {
        session.togglePause();
        session.movePauseCursor(3);
        session.choosePause();  // OPTIONS, the way the pause menu opens it
        Session::OptionTab tab = Session::OptionTab::Controls;
        if (page == "options-video") {
            tab = Session::OptionTab::Video;
        } else if (page == "options-sound") {
            tab = Session::OptionTab::Sound;
        } else if (page == "options-game") {
            tab = Session::OptionTab::Game;
        }
        session.openOptionTab(tab);
        if (page == "options-game") {
            // The dial moved off the middle, so the frame shows what it says.
            session.moveOptionCursor(0);
            session.adjustOption(-1);
            session.adjustOption(-1);
            session.adjustOption(-1);
        }
        if (page.rfind("rebind", 0) == 0) {
            const int swing = Session::kSliderRows + static_cast<int>(Action::Attack);
            session.pointOptionRow(swing);
            session.chooseOption();
            if (page == "rebind-conflict") {
                // E is USE's: binding it here takes it off USE, and says so.
                session.bindAwaited(Key::E);
                landed = !session.awaitingKey();
            } else {
                landed = session.awaitingKey();
            }
        } else {
            landed = session.optionsOpen() && session.optionTab() == tab;
        }
    }
    result.scriptedLanded += (landed && seeded) ? 1 : 0;
}

}  // namespace
// ==== end PHASE 15+ LANE F ===================================================

// ---- PHASE 15+ (LANE J): `--refocus=notes:TAB[:FILTER[:ROW[:SORT[:log|stock|follow]]]]`
// opens THE NOTES the way Tab does and walks them with the same public calls
// the keys make: TAB is sheet|pack|grimoire|map|casebook, FILTER the sub-tab
// index, ROW the cursor, SORT how many presses of the sort key, and `log`
// steps into the picked case's log. The world stands still under the notes
// in the window, so the eases run through stepNotesPaused, never step().
// A trailing `stock` part is staging for the long-list frame: one of every
// thing the registry knows goes into the pack first, lightest first, until
// the load refuses -- the same giveItem a purchase or a scripted grant uses --
// on a character at the ceiling of MIGHT (a strong back carries more).
namespace {
[[nodiscard]] bool openNotesForCapture(Session& session, std::string_view spec) {
    std::vector<std::string> part;
    std::string cell;
    for (const char c : spec) {
        if (c == ':') {
            part.push_back(cell);
            cell.clear();
        } else {
            cell.push_back(c);
        }
    }
    part.push_back(cell);
    if (part.size() < 2 || part[0] != "notes") {
        return false;
    }
    int tab = -1;
    for (int t = 0; t < kNotesTabCount; ++t) {
        std::string name(notesTabName(static_cast<NotesTab>(t)));
        for (char& c : name) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        if (name == part[1] || (t == static_cast<int>(NotesTab::Sheet) && part[1] == "stats") ||
            (t == static_cast<int>(NotesTab::Pack) && part[1] == "inventory") ||
            (t == static_cast<int>(NotesTab::Grimoire) && part[1] == "magic") ||
            (t == static_cast<int>(NotesTab::Casebook) && part[1] == "quests")) {
            tab = t;
        }
    }
    if (tab < 0) {
        return false;
    }
    if (std::find(part.begin(), part.end(), "stock") != part.end()) {
        sim::Tavern& tavern = session.tavern();
        sim::AttributeBlock strong = tavern.playerAttributes();
        strong.setValue(sim::AttributeId::Might, sim::kAttributeCeiling);
        tavern.setPlayerAttributes(strong);
        std::vector<const sim::ItemDef*> things;
        for (std::size_t i = 0; i < tavern.items().size(); ++i) {
            if (const sim::ItemDef* thing = tavern.items().at(static_cast<std::int32_t>(i));
                thing != nullptr) {
                things.push_back(thing);
            }
        }
        std::stable_sort(things.begin(), things.end(),
                         [](const sim::ItemDef* a, const sim::ItemDef* b) {
                             return a->drams < b->drams;
                         });
        for (const sim::ItemDef* thing : things) {
            (void)tavern.giveItem(thing->id);
        }
    }
    session.openNotes(static_cast<NotesTab>(tab));
    const auto number = [&part](std::size_t i) {
        return i < part.size() && !part[i].empty() ? std::atoi(part[i].c_str()) : 0;
    };
    session.setNotesFilter(number(2));
    for (int i = 0; i < number(4); ++i) {
        session.cycleNotesSort();
    }
    session.setNotesCursor(number(3));
    if (std::find(part.begin(), part.end(), "log") != part.end()) {
        session.notesConfirm();
    }
    if (std::find(part.begin(), part.end(), "follow") != part.end()) {
        session.notesFollow();
    }
    for (int i = 0; i < 40; ++i) {
        session.stepNotesPaused();
    }
    return session.notesUp() && session.notesTab() == static_cast<NotesTab>(tab);
}
}  // namespace
// ---- end PHASE 15+ (LANE J) -------------------------------------------------

SmokeRunResult runSmoke(const SmokeRunConfig& config) {
    SmokeRunResult result;
    SessionConfig started = config.session;
    if (!started.timeOfDayGiven) {
        const int hour = scriptedStartHour(config);
        if (hour >= 0) {
            started.timeOfDay = hour * 3600;
        }
    }
    if (config.spell) {
        // Hold passer-by street barks off --spell frames so they never stack
        // over the spell alert bar (same showcase polish as --gear).
        started.holdVoiceBand = true;
    }
    if (config.dialoguePage || config.journal) {
        started.holdVoiceBand = true;
    }
    Session session(started);
    if (!config.controlsFile.empty()) {
        // The one door the window has: loadControls, then setControls. The
        // file's own fov rides with it, as it does at the window's boot.
        ControlSettings controls = loadControls(config.controlsFile);
        controls.sanitise();
        session.setControls(controls);
    }

    // A scripted walk, so a capture at N steps is a picture of the game moving
    // rather than a picture of the spawn. Forward, with a slow drift of the
    // head, which is enough to exercise collision and band changes. `walk` off
    // holds position and lets the ROOM move instead, which is what a capture of
    // a tavern at two different hours wants.
    sim::MoveInput input;
    input.forward = config.walk ? 1 : 0;
    for (int i = 0; i < config.steps; ++i) {
        input.turn = (config.walk && (i / 90) % 4 == 3) ? 1 : 0;
        session.step(input);
    }

    // A capture OF a conversation, not of somebody standing beside one. Driven
    // through exactly the calls a keypress makes, so the frame a sprint proves
    // itself with is a picture of the game and not of a test harness.
    if (config.talk) {
        session.interact();
        result.talking = session.talking();
        for (const int topic : config.topics) {
            if (topic >= 0) {
                session.chooseTopic(static_cast<std::size_t>(topic));
            }
        }
        if (config.offer >= 0 && session.haggling()) {
            const int delta = config.offer - session.haggleOffer();
            session.adjustOffer(delta);
        }
        if (config.again) {
            session.closeConversation();
            session.interact();
        }
        result.talking = session.talking();
    }

    // PHASE 14 CAPTURES: any capture that shows the pause card, a save/load
    // page, a roundtrip, or the autosave toast gets a temp save folder (never
    // touching the player's own saves/ beside the exe) and a pinned wall-clock
    // stamp (2026-01-01 12:00 UTC) so SAVE shows its real live state and frames
    // stay deterministic. Plain world captures (including the 7 standard shots)
    // do not touch this path.
    constexpr std::uint64_t kCaptureStamp = 1767268800;
    std::filesystem::path captureSaveDir;
    if (config.pause || !config.savePage.empty() || config.saveRoundtrip ||
        !config.front.empty()) {  // PHASE 15+ (Lane F): the --front= drive too
        captureSaveDir = config.saveDir;
        if (captureSaveDir.empty()) {
            captureSaveDir = std::filesystem::temp_directory_path() / "granadad-capture-saves";
            std::error_code ec;
            std::filesystem::remove_all(captureSaveDir, ec);
        }
        session.setSaveContext(captureSaveDir, [] { return kCaptureStamp; });
    }

    if (config.pause) {
        // THE SAME THREE CALLS ESC, DOWN, DOWN AND ENTER MAKE -- see
        // Session::togglePause's own header on why this exists at all.
        session.togglePause();
        bool landed = false;
        if (config.pauseEnd == "settings") {
            // TIME-AND-TENURE BUILD: one further press than before -- WAIT
            // took the second row, so every door below it moved down one.
            session.movePauseCursor(3);  // RESUME -> WAIT -> CONTROLS -> SETTINGS
            session.choosePause();
            landed = session.optionsOpen();
        } else if (config.pauseEnd == "controls") {
            // MORROWIND ROUND: KEYS' OWN NEW PAUSE-SIDE DOOR.
            session.movePauseCursor(2);  // RESUME -> WAIT -> CONTROLS
            session.choosePause();
            landed = session.keysOpen();
        } else if (config.pauseEnd == "armed") {
            // PHASE 14: two further -- SAVE and LOAD sit above QUIT now.
            session.movePauseCursor(6);  // ... -> SETTINGS -> SAVE -> LOAD -> QUIT
            session.choosePause();       // arms it; does not fire on one press
            landed = session.pauseOpen() && session.quitArmed();
        } else {
            landed = session.pauseOpen();
        }
        result.scriptedWanted += 1;
        result.scriptedLanded += landed ? 1 : 0;
    }

    // SHEETS BUILD: THE MENU-OPENING FLAGS (`--character`, `--map`,
    // `--refocus`) MOVED BELOW THE SCRIPTED LINES. They used to run here,
    // before them, and the combination was silently useless: every scripted
    // line closes whatever page is up on its way through, so
    // `--flame --character` photographed a CLOSED menu over a finished line,
    // and there was no way at all to photograph a tile WITH the state a line
    // had just driven into existence. Opening the page is now the last thing
    // the script does before the shutter, which is also the order a player's
    // own evening runs in.

    if (config.sprintSteps > 0) {
        // VERIFICATION ONLY. See SmokeRunConfig::sprintSteps's own header:
        // real sprint steps through the real gate, so the frame taken after
        // this shows whatever the pool honestly reads -- mid at a thousand
        // steps, empty-plus-refusal past two thousand.
        sim::MoveInput sprintInput;
        sprintInput.forward = 1;
        sprintInput.sprint = true;
        session.stepMany(sprintInput, config.sprintSteps);
    }

    if (config.gear) {
        // OBLIVION-PLAN phase 9. The gear, played through the real verbs --
        // see runGearLine. Each ending owes its own count. Run AHEAD of the
        // --punch / --charge / --block verifications below, so a loadout end
        // is the body those verbs then swing, wind and guard with
        // (`--gear=heavy --charge=3` is the maul's own wind-up), rather than
        // the bare spawn they used to act on before the line dressed it.
        const std::int32_t landed =
            static_cast<std::int32_t>(runGearLine(session, config.gearEnd));
        result.gearBeats = landed;
        result.scriptedWanted += gearBeatsFor(config.gearEnd);
        result.scriptedLanded += landed;
    }

    // PHASE 9 ROUND 3: A GEAR FIGHT HAS A MAN IN IT. Every gear ending stands
    // somewhere the nearest of the Gull's own people is the wrong man -- the
    // loadouts on the street spot at nine (a wall between), the line's stops
    // at the stands at dawn (the camera inside a passer-by) -- so a gear run
    // followed by a fight verb is stood in front of the reach line's man
    // first (stageGearFight), and the verbs below throw at HIM. One more
    // beat, landed only when he is there, on the crosshair, inside the held
    // grip's reach. When he cannot be stood before, the verbs are NOT thrown
    // at whoever is nearest instead: each is a beat short, and the summary
    // names them (gGearShort).
    std::int32_t gearFoe = -1;
    const bool gearFight = config.gear && (config.punch || config.chargeSteps > 0 || config.block);
    const auto noteShort = [](const char* beat) {
        gGearShort += std::string(gGearShort.empty() ? "" : ",") + beat;
    };
    if (gearFight) {
        gearFoe = stageGearFight(session);
        result.scriptedWanted += 1;
        result.scriptedLanded += gearFoe >= 0 ? 1 : 0;
        if (gearFoe < 0) {
            noteShort("stage");
        }
    }
    const auto fightMark = [&session, gearFoe, gearFight]() -> const sim::Actor* {
        if (gearFoe >= 0) {
            return session.tavern().actorById(gearFoe);
        }
        return gearFight ? nullptr : nearestMark(session);
    };
    // PHASE 9 ROUND 5: A BODY'S WIDTH OFF THE LENS. Every gear fight frame is
    // checked at its own shutter: the eye at least kGearMinEye from his face,
    // or the verb's beat does not land and the summary says why (`eye`).
    const auto eyeClear = [&session, gearFoe, &noteShort]() {
        const std::int64_t along = gearFoeAlong(session, gearFoe);
        gGearNote += " eye=" + std::to_string(along);
        if (along < kGearMinEye) {
            noteShort("eye");
            return false;
        }
        return true;
    };

    if (config.punch) {
        // VERIFICATION ONLY. See SmokeRunConfig::punch's own header. The
        // SAME key F makes -- Session::punch() -- thrown at whoever is
        // nearest and retried until it actually connects, since a swing that
        // misses leaves nothing on screen for punchLandedPulse_ to draw.
        //
        // ACTION-COMBAT BUILD: a swing hits the first body ON THE LOOK-RAY
        // (Tavern::sightlineTarget), not the nearest body in reach, so a tap
        // thrown from wherever the smoke walk left the body is a tap at air --
        // this drive landed 0/1 at the Tarwalk spawn for exactly that reason.
        // It now throws the beat the nemesis and tenant lines throw: walk up
        // to the mark, put him dead on the crosshair, tap, step the recovery
        // lockout through, re-face him (a man who is hit back shifts his
        // feet), tap again. See tapUntilItConnects.
        session.closeConversation();
        bool landed = false;
        std::int32_t dealt = 0;
        if (const sim::Actor* mark = fightMark()) {
            const std::int32_t markId = mark->id();
            const std::int32_t hpBefore = mark->hp();
            landed = tapUntilItConnects(session, markId, 16);
            const sim::Actor* struck = session.tavern().actorById(markId);
            dealt = hpBefore - (struck != nullptr ? struck->hp() : hpBefore);
            // His guard caught it (Blow::blocked): the say row names it
            // (session_combat.cpp), and the summary counts it.
            const bool guarded = session.lastMessage().find("ON THE GUARD") != std::string::npos;
            if (gearFight) {
                gGearNote += std::string(" guarded=") + (guarded ? "1" : "0");
            }
            if (gearFoe >= 0 && landed) {
                // THE CONTACT STEP: the weapon at full stretch on him and
                // his flinch begun, not the arm still cocked. A BARE fist at
                // full stretch is the whole lens (the licensed arms' own
                // punch), so bare hands are shot a few steps sooner, the fist
                // on its way and his face past it.
                const bool bare = session.tavern().heldItem() == nullptr &&
                                  session.tavern().playerWeapon() == sim::Weapon::Fists;
                session.stepMany(sim::MoveInput{}, bare ? kGearBareContactSteps : kGearContactSteps);
                gGearShutterNow = true;
            }
        }
        if (gearFight) {
            gGearNote += std::string(" punch=") + (landed ? "hit" : "miss") +
                         " dmg=" + std::to_string(dealt);
            if (!landed) {
                noteShort("punch");
            }
            if (gearFoe >= 0) {
                landed = eyeClear() && landed;
            }
        }
        result.scriptedWanted += 1;
        result.scriptedLanded += landed ? 1 : 0;
    }

    if (config.chargeSteps > 0) {
        // VERIFICATION ONLY. See SmokeRunConfig::chargeSteps. The same
        // walk-up and re-face --punch uses, then the Attack DOWN-EDGE a held
        // left mouse button makes and NO release: the room's own hold clock
        // (Tavern::playerAttackDown) measures the charge in steps, and the
        // shutter goes with the key still down. Landed means the man was
        // closed on and faced, so the wind-up is photographed over a person.
        session.closeConversation();
        bool faced = false;
        if (const sim::Actor* mark = fightMark()) {
            const std::int32_t markId = mark->id();
            // PHASE 9 ROUND 5: A GEAR FIGHT'S WIND-UP IS THROWN IN A FIGHT.
            // A man stood slack-armed at his post under a raised maul read
            // as nobody's fight: the exchange comes first -- a tap that
            // connects puts him in the brawl, squared up to you -- and then
            // the longest lockout any grip pays is stepped through, since a
            // down-edge in recovery is dropped, not buffered. Every end the
            // same, so --charge=N is the same N steps of hold on every end.
            if (gearFoe >= 0) {
                if (!inTheFight(session, markId)) {
                    (void)tapUntilItConnects(session, markId, 16);
                }
                session.stepMany(sim::MoveInput{},
                                 sim::gripTiming(sim::WeaponGrip::TwoHanded).hardRecoverySteps + 1);
            }
            faced = closeOnAndFace(session, markId);
        }
        session.attackDown();
        session.stepMany(sim::MoveInput{}, config.chargeSteps);
        if (gearFight) {
            // Shot on the hold's own last step, every end alike: the settle
            // would hold the button through four seconds of his blows.
            gGearShutterNow = faced;
            if (!faced) {
                noteShort("charge");
            }
            if (gearFoe >= 0) {
                faced = eyeClear() && faced;
            }
        }
        result.scriptedWanted += 1;
        result.scriptedLanded += faced ? 1 : 0;
    }

    if (config.block) {
        // VERIFICATION ONLY. See SmokeRunConfig::block's own header. The
        // brawl starts the way --punch starts one -- walked up to, faced and
        // tapped until the tap connects, so there is a man IN the fight to
        // throw the blows the guard is meant to catch -- the guard goes up
        // through the SAME Session::setBlocking() the right mouse button
        // calls, and the wait is until the room itself says a blow was
        // softened -- blowsBlocked() moving -- because a run of whiffs leaves
        // a GUARD UP row over a fight the guard never actually worked in.
        // The wait runs even if no tap connected: a sightline that found him
        // put him in the brawl whether or not the roll landed, and his blows
        // are what the beat is about. A man already in the fight (a gear
        // run's reach or dr) is not tapped again.
        session.closeConversation();
        const sim::Actor* opener = fightMark();
        const std::int32_t blockMark = opener != nullptr ? opener->id() : -1;
        if (blockMark >= 0 && !inTheFight(session, blockMark)) {
            (void)tapUntilItConnects(session, blockMark, 16);
        }
        // ACTION-COMBAT BUILD: the swing dropped the guard clause to false for
        // its recovery window (section 1.3), so let the hand return to idle
        // before raising the guard -- otherwise the first steps of the wait
        // below would be spent with the guard derived down.
        session.stepMany(sim::MoveInput{}, sim::kSwingRecoverySteps + 1);
        session.setBlocking(true);
        const std::int32_t before = session.tavern().blowsBlocked();
        // Blows land once a simulated second; a dozen seconds of held guard
        // is enough for several, and the bound keeps a pathological room from
        // hanging the capture.
        // THE PULL PACK: `--block=N` waits for N softened blows (a dozen
        // seconds each), so shieldwall's first level -- five -- is earned in
        // the fight and the toast is on the frame with the GUARD UP row.
        const std::int32_t wanted = std::max(1, config.blockBlows);
        const int kBlockWaitSteps = 12 * 60 * wanted;
        int waited = 0;
        const std::int32_t hpGuarded = session.tavern().playerHp();
        while ((blockMark >= 0 || !gearFight) &&
               session.tavern().blowsBlocked() < before + wanted && waited < kBlockWaitSteps) {
            // A gear fight keeps its man on the crosshair four times a
            // second, so the blow the guard catches is thrown in the frame.
            // The guard stays up through the turn: facing is the mouse, not
            // a verb, and setBlocking holds until it is let go.
            if (gearFoe >= 0 && waited % (sim::kStepsPerSecond / 4) == 0) {
                if (const sim::Actor* foe = session.tavern().actorById(gearFoe)) {
                    // PHASE 9 ROUND 5: a man pressing in is given back a
                    // step, guard up, so the lens never ends up in his face.
                    if (gearFoeAlong(session, gearFoe) < kGearMinEye + 64) {
                        sim::MoveInput back;
                        back.forward = -1;
                        back.autoTraverse = false;
                        back.snapVelocity = true;
                        session.step(back);
                    }
                    facePlayerAndSync(session, foe->x(), foe->y());
                }
            }
            session.stepMany(sim::MoveInput{}, 1);
            ++waited;
        }
        bool caught = session.tavern().blowsBlocked() >= before + wanted;
        if (gearFight) {
            gGearShutterNow = caught;
            if (gearFoe >= 0) {
                caught = eyeClear() && caught;
            }
            gGearNote += " block=" + std::to_string(session.tavern().blowsBlocked() - before) +
                         " took=" + std::to_string(hpGuarded - session.tavern().playerHp()) +
                         " guard=" + (session.tavern().playerBlocking() ? "up" : "down");
            if (!caught) {
                noteShort("block");
            }
        }
        result.scriptedWanted += 1;
        result.scriptedLanded += caught ? 1 : 0;
    }

    // PHASE 9 ROUND 3: --yaw and --pitch on a gear end. Every end sets its
    // own facing and levels the eye for its frame, so a capture's look is
    // applied AFTER the line and its fight verbs: --yaw turns the body by
    // that much from the frame's own facing (an end faces where its beat
    // is; the turn is relative to that), --pitch sets the eye. On
    // --sheet=gear the yaw is the orbit round the figure instead
    // (applyCaptureStaging moved it there), and the pitch tilts the look.
    if (config.gear) {
        if (config.session.spawnYawGiven) {
            const sim::Angle turned =
                (session.body().yaw() + config.session.spawnYaw) & (sim::kTurnFull - 1);
            session.body().setYaw(turned);
        }
        if (config.session.spawnPitchGiven) {
            session.body().setPitch(config.session.spawnPitch);
        }
    }

    if (config.street) {
        const StreetLineResult street = runStreetLine(session, config.streetWho,
                                                      config.streetTopic);
        result.talking = session.talking();
        // ONE BEAT, AND IT EITHER LANDED OR IT DID NOT. The whole claim of #79
        // is that a body in the open district answers, so the run reports it
        // the same way every other scripted line reports its beats and a
        // capture that photographed nobody cannot pass as one that did.
        result.scriptedWanted += 1;
        result.scriptedLanded += street.opened ? 1 : 0;
        result.streetSpeaker = street.name;
        result.streetKey = street.barkKey;
    }

    if (!config.tone.empty()) {
        // THE TONE DIAL. The row a player presses, pressed until the register
        // reads what was asked -- at most three presses, the dial's length.
        result.scriptedWanted += 1;
        // toneName answers in capitals; the flag is typed however it is typed.
        const std::string want = upperAscii(config.tone);
        bool landed = false;
        for (int press = 0; press < 3 && session.talking() && !landed; ++press) {
            std::string now(sim::toneName(session.tavern().dialogue().tone()));
            landed = now == want;
            if (landed) {
                break;
            }
            const std::vector<sim::Topic>& topics = session.tavern().dialogue().topics();
            for (std::size_t i = 0; i < topics.size(); ++i) {
                if (topics[i].kind == sim::TopicKind::Tone) {
                    session.chooseTopic(i);
                    break;
                }
            }
            landed = std::string(sim::toneName(session.tavern().dialogue().tone())) == want;
        }
        result.scriptedLanded += landed ? 1 : 0;
        result.talking = session.talking();
    }

    if (config.flame) {
        result.flameStages = runFlameLine(session, config.flameEnd);
        result.talking = session.talking();
        const sim::Questline* line = session.tavern().dialogue().quests().find("flame-disciple");
        result.scriptedWanted += line == nullptr ? 0 : static_cast<std::int32_t>(
                                                          line->stages.size());
        result.scriptedLanded += result.flameStages;
    }

    if (config.petition) {
        // TIME-AND-TENURE BUILD. See SmokeRunConfig::petition's own header.
        // Three beats: somebody of the cloth found ON a plot, the roll read,
        // the charge petitioned -- and the third only counts when the ROLL
        // says it did (playerIsDuke), not when a sentence was merely said.
        result.petitionResult = runPetitionLine(session, true);
        result.talking = session.talking();
        result.scriptedWanted += 3;
        result.scriptedLanded += (result.petitionResult.opened ? 1 : 0) +
                                 (result.petitionResult.rollLine.empty() ? 0 : 1) +
                                 (result.petitionResult.becameDuke ? 1 : 0);
    }

    if (config.shop) {
        // SHOPS. See SmokeRunConfig::shop: the beats each end owes.
        result.shopResult = runShopLine(session, config.shopEnd);
        result.talking = session.talking();
        const ShopLineResult& shop = result.shopResult;
        // PHASE 15+ (LANE T): talk and slide owe the chandler, the wares
        // (the button stood on, or the page up) and the beat; oversell owes
        // the whole sell line with the box up in place of the sale.
        const int wanted = config.shopEnd == "wares"     ? 2
                           : config.shopEnd == "talk"    ? 3
                           : config.shopEnd == "slide"   ? 3
                           : config.shopEnd == "haggle"  ? 3
                           : config.shopEnd == "bought"  ? 3
                           : config.shopEnd == "refused" ? 5
                           : config.shopEnd == "pawn"    ? 5
                                                         : 6;
        const int landed = (shop.chandler ? 1 : 0) + (shop.wares ? 1 : 0) +
                           (config.shopEnd == "haggle" || config.shopEnd == "talk" ||
                                    config.shopEnd == "slide"
                                ? (shop.haggled ? 1 : 0)
                                : ((shop.bought ? 1 : 0) + (shop.pawnbroker ? 1 : 0) +
                                   (config.shopEnd == "refused"
                                        ? (shop.refused ? 1 : 0)
                                        : ((shop.pawnList ? 1 : 0) +
                                           (shop.sold ? 1 : 0)))));
        result.scriptedWanted += wanted;
        result.scriptedLanded += std::min(wanted, landed);
    }

    if (config.dialoguePage) {
        result.dialoguePageResult = runDialoguePageLine(session, config.dialoguePageMode);
        result.talking = session.talking();
        const DialoguePageResult& dp = result.dialoguePageResult;
        result.scriptedWanted += 1;
        result.scriptedLanded += (dp.modeValid && dp.ok) ? 1 : 0;
    }

    if (config.journal) {
        result.journalResult = runJournalLine(session, config.journalMode, config.journalArg);
        result.talking = session.talking();
        const JournalLineResult& jr = result.journalResult;
        result.scriptedWanted += 1;
        result.scriptedLanded += (jr.modeValid && jr.ok) ? 1 : 0;
    }

    if (config.spell) {
        result.spellResult = runSpellLine(session, config.spellMode);
        const SpellLineResult& sp = result.spellResult;
        int wanted = 1;
        int landed = 0;
        if (!sp.modeValid) {
            wanted = 1;
            landed = 0;
        } else if (sp.mode == "light" || sp.mode == "light-before") {
            landed = sp.lightCast ? 1 : 0;
        } else if (sp.mode == "heal") {
            landed = sp.healCast ? 1 : 0;
        } else if (sp.mode == "bolt") {
            landed = sp.boltMidFlight ? 1 : 0;
        } else if (sp.mode == "calm") {
            landed = sp.calmCleared ? 1 : 0;
        } else if (sp.mode == "frenzy") {
            landed = sp.frenzyBrawled ? 1 : 0;
        } else if (sp.mode == "all") {
            wanted = 5;
            landed = (sp.lightCast ? 1 : 0) + (sp.healCast ? 1 : 0) +
                     (sp.boltHit ? 1 : 0) + (sp.calmCleared ? 1 : 0) +
                     (sp.frenzyBrawled ? 1 : 0);
        }
        result.scriptedWanted += wanted;
        result.scriptedLanded += landed;
    }

    if (config.radiant) {
        // RADIANT BUILD. See SmokeRunConfig::radiant. The "offer" end owes
        // one beat (the giver's own row on the visible list, conversation
        // left open for the shutter); "taken" owes three -- offered, the
        // board moved, the journal shows it.
        const bool takeIt = config.radiantEnd != "offer";
        result.radiantResult = runRadiantLine(session, config.radiantEnd);
        result.talking = session.talking();
        const RadiantLineResult& job = result.radiantResult;
        if (config.radiantEnd == "ask") {
            result.scriptedWanted += 2;
            result.scriptedLanded += (job.opened ? 1 : 0) + (job.asked ? 1 : 0);
        } else if (config.radiantEnd == "settled") {
            // ERRANDS A HUMAN CAN FINISH: offered, taken, the journal, the
            // shelf, the target reached, the word passed, the board and the
            // purse agreeing it was paid. `walked` is printed, not owed: a
            // target on another band is placed beside, said so.
            result.scriptedWanted += 7;
            result.scriptedLanded += (job.offered ? 1 : 0) + (job.taken ? 1 : 0) +
                                     (job.journal ? 1 : 0) + (job.shelf ? 1 : 0) +
                                     (job.reached ? 1 : 0) + (job.passed ? 1 : 0) +
                                     (job.settled ? 1 : 0);
        } else if (config.radiantEnd == "shelf") {
            result.scriptedWanted += 4;
            result.scriptedLanded += (job.offered ? 1 : 0) + (job.taken ? 1 : 0) +
                                     (job.journal ? 1 : 0) + (job.shelf ? 1 : 0);
        } else if (takeIt) {
            result.scriptedWanted += 3;
            result.scriptedLanded += (result.radiantResult.offered ? 1 : 0) +
                                     (result.radiantResult.taken ? 1 : 0) +
                                     (result.radiantResult.journal ? 1 : 0);
        } else {
            result.scriptedWanted += 1;
            result.scriptedLanded += result.radiantResult.offered ? 1 : 0;
        }
    }

    if (config.quickbar) {
        // VERIFICATION ONLY. See SmokeRunConfig::quickbar's own header: the
        // same public verbs a keypress calls, end to end -- page open, the
        // cursor's crafting walked onto slot 3 (three RIGHT presses from
        // NONE), page down, number pressed. The beat lands only if the slot
        // genuinely holds a crafting AND the hand genuinely equipped it,
        // which is the round-trip the whole task exists to close. BEFORE the
        // cast block below, deliberately, so `--flame --quickbar --cast` is
        // a true equip-then-cast sequence: what C spends is what the number
        // row just readied.
        session.closeConversation();
        session.toggleGrimoire();
        bool landed = false;
        if (session.grimoireOpen()) {
            session.adjustGrimoireSlot(3);
            session.closeConversation();
            // THE CELLS PASS: the Grimoire's own binding line (CLEAR THE HEAD
            // -- SLOT 3.) holds say()'s four seconds on the alert row, and
            // with the press a step behind it every strip frame carried that
            // shout under the strip, so no frame ever showed the quiet the
            // press has now. In play the binding and the press are seconds
            // apart; the drive waits the line out (say()'s own clock, not
            // the plates'), then presses.
            session.stepMany(sim::MoveInput{}, 4 * sim::kStepsPerSecond + 10);
            session.selectQuickSlot(2);
            const sim::Spell* bound = session.tavern().slotSpell(2);
            const sim::Spell* held = session.tavern().equippedSpell();
            landed = bound != nullptr && held != nullptr && bound->id == held->id;
        }
        result.scriptedWanted += 1;
        result.scriptedLanded += landed ? 1 : 0;
    }

    if (config.cast) {
        // VERIFICATION ONLY. See SmokeRunConfig::cast's own header: the same
        // call C makes, once. AFTER the flame block above, deliberately --
        // that line's teaching beat is what stocks the grimoire, so
        // `--flame --flameEnd=away --cast` photographs the CAST row with a
        // crafting actually in the hand; --cast alone photographs the
        // empty-grimoire refusal on the alert row, the common state.
        session.closeConversation();
        session.castEquipped();
        result.scriptedWanted += 1;
        result.scriptedLanded += session.lastMessage().empty() ? 0 : 1;
    }

    if (!config.heldSpells.empty()) {
        // HELD-EFFECTS BUILD. See SmokeRunConfig::heldSpells's own header:
        // each id equipped and cast until its link opens, in order, so the
        // frame photographs live holds with their clocks -- and, for the
        // two-id run, the second crafting's recovery printed off a mind the
        // first is still holding. One beat per id.
        session.closeConversation();
        std::size_t start = 0;
        while (start <= config.heldSpells.size()) {
            const std::size_t comma = config.heldSpells.find(',', start);
            const std::string id =
                comma == std::string::npos
                    ? config.heldSpells.substr(start)
                    : config.heldSpells.substr(start, comma - start);
            if (!id.empty()) {
                result.scriptedWanted += 1;
                result.scriptedLanded += runHeldCast(session, id) ? 1 : 0;
            }
            if (comma == std::string::npos) {
                break;
            }
            start = comma + 1;
        }
    }

    if (config.grimoire) {
        // VERIFICATION ONLY. See SmokeRunConfig::grimoire's own header. After
        // the quickbar block, deliberately, so `--flame --quickbar --grimoire`
        // photographs the page WITH a slot column on it.
        session.closeConversation();
        session.toggleGrimoire();
        result.scriptedWanted += 1;
        result.scriptedLanded += session.grimoireOpen() ? 1 : 0;
    }

    if (config.wait) {
        // TIME-AND-TENURE BUILD. See SmokeRunConfig::wait's own header: the
        // pause menu's own WAIT row, pressed the way a hand presses it, so
        // the capture is a picture of the DOOR working and not only of the
        // page existing.
        session.closeConversation();
        session.togglePause();
        session.movePauseCursor(1);  // RESUME -> WAIT
        session.choosePause();
        result.scriptedWanted += 1;
        result.scriptedLanded += session.waitOpen() && !session.waitSleeping() ? 1 : 0;
    }

    if (config.roofs) {
        // Four beats: the stair, the floor above it, the wall, the lead.
        constexpr std::int32_t kRoofBeats = 4;
        const std::int32_t landed = static_cast<std::int32_t>(
            runRoofLine(session, config.roofsEnd));
        result.scriptedWanted += kRoofBeats;
        result.scriptedLanded += landed;
        result.talking = session.talking();
    }

    if (config.contract) {
        const std::int32_t landed =
            static_cast<std::int32_t>(runContractLine(session, config.contractEnd));
        result.contractBeats = landed;
        // `held` stops the line after two beats ON PURPOSE (see its note in
        // runContractLine), so two is what it owes -- asking for six would
        // print the fell-short warning over a run that did exactly what was
        // asked of it.
        result.scriptedWanted +=
            config.contractEnd == "held" ? kContractHeldBeats : kContractBeats;
        result.scriptedLanded += landed;
        result.talking = session.talking();
    }

    if (config.nemesis) {
        const std::int32_t landed =
            static_cast<std::int32_t>(runNemesisLine(session, config.nemesisEnd));
        result.nemesisBeats = landed;
        result.scriptedWanted +=
            config.nemesisEnd == "death" ? kNemesisDeathBeats : kNemesisBeats;
        result.scriptedLanded += landed;
        result.talking = session.talking();
    }

    if (config.watchHalt) {
        const std::int32_t landed =
            static_cast<std::int32_t>(runWatchHaltLine(session, config.watchHaltEnd));
        result.watchHaltBeats = landed;
        // "halt" stops on the third beat by design; it owes three, not five.
        result.scriptedWanted += config.watchHaltEnd == "halt" ? kWatchHaltStopBeats : kWatchHaltBeats;
        result.scriptedLanded += landed;
    }

    if (config.voice) {
        // VOICE LANE. The one voice channel, played -- see runVoiceLine.
        const std::int32_t landed =
            static_cast<std::int32_t>(runVoiceLine(session, config.voiceEnd));
        result.voiceBeats = landed;
        result.scriptedWanted += voiceBeatsFor(config.voiceEnd);
        result.scriptedLanded += landed;
        result.talking = session.talking();
        const VoiceLine& line = session.voice().current();
        result.voiceChannel = std::string(voiceChannelName(line.channel));
        result.voiceKey = line.key;
        result.voiceSpeaker = line.name;
        result.voiceRow = line.text;
        result.voiceAlertSpeaker = std::string(session.alertSpeakerNow());
        // AND WHETHER THE SPEAKER IS IN THE FRAME, from where the body stands
        // and faces at the shutter: the field of view, a clear lens line and
        // nobody drawn in the way (speakerInView), and the distance in
        // tenths of a tile. The body the frame is ABOUT: the row's speaker,
        // or with a panel open (the moved ending) the one you are talking
        // to, whose reply and worded reaction the panel is showing.
        std::int32_t sx = 0;
        std::int32_t sy = 0;
        std::int32_t sband = 0;
        std::int32_t speakerId = session.voice().current().actorId;
        bool framed = false;
        if (session.talking() && session.wardTalkingTo() >= 0) {
            if (const sim::WardActor* who = session.people().byId(session.wardTalkingTo());
                who != nullptr && who->visible()) {
                const std::pair<std::int32_t, std::int32_t> at = wardDrawnQ8(session, *who);
                sx = at.first;
                sy = at.second;
                sband = who->band;
                speakerId = who->id + sim::kWardSpeakerIdBase;
                framed = true;
            }
        } else {
            framed = speakerDrawnQ8(session, sx, sy, sband);
        }
        if (framed) {
            result.voiceSpeakerInView = speakerInView(session, sx, sy, sband, speakerId);
            const double dx = static_cast<double>(sx - session.body().x());
            const double dy = static_cast<double>(sy - session.body().y());
            result.voiceSpeakerTenths = static_cast<std::int32_t>(
                std::lround(std::sqrt(dx * dx + dy * dy) * 10.0 / static_cast<double>(sim::kSubOne)));
            std::int32_t off = static_cast<std::int32_t>(
                (bearingToward(session, sx, sy) - session.body().yaw()) & (sim::kTurnFull - 1));
            if (off > sim::kTurnFull / 2) {
                off -= sim::kTurnFull;
            }
            result.voiceSpeakerOffDeg =
                std::abs(off) * 360 / sim::kTurnFull;
        }
    }

    if (config.kit) {
        // KIT BUILD. The Kit, played through the real verbs -- see
        // runKitLine. Each ending owes its own count.
        const std::int32_t landed =
            static_cast<std::int32_t>(runKitLine(session, config.kitEnd));
        result.kitBeats = landed;
        result.scriptedWanted += kitBeatsFor(config.kitEnd);
        result.scriptedLanded += landed;
    }

    if (config.pack) {
        // OBLIVION-PLAN phase 8. The pack, played through the real verbs --
        // see runPackLine. Each ending owes its own count.
        const std::int32_t landed =
            static_cast<std::int32_t>(runPackLine(session, config.packEnd));
        result.packBeats = landed;
        result.scriptedWanted += packBeatsFor(config.packEnd);
        result.scriptedLanded += landed;
    }

    if (config.streetAssault) {
        // STREET SENSES. PROOF. Stand in the crowd and raise steel (the settle
        // window below scatters the street), or -- leg (b) -- put a docker
        // down, up, or dead, or take the killing to the bench. Landed = a
        // crowd tile was found and stood in, and the ending's own beat came
        // true (a blow that landed, a man floored, a man up, a corpse, the
        // rope hearing page).
        const StreetLineResult assault = runStreetAssault(session, config.streetAssaultWhere);
        const bool steelOnly = config.streetAssaultWhere.empty() || config.streetAssaultWhere == "steel";
        result.scriptedWanted += 1;
        result.scriptedLanded += (assault.found && (steelOnly || assault.opened)) ? 1 : 0;
    }

    if (config.court) {
        // JUSTICE BUILD (HEARING PAGE LANE). The bench, played through the
        // real verbs -- see runCourtLine. Each ending owes its own count.
        const std::int32_t landed =
            static_cast<std::int32_t>(runCourtLine(session, config.courtEnd));
        result.courtBeats = landed;
        result.scriptedWanted += courtBeatsFor(config.courtEnd);
        result.scriptedLanded += landed;
    }

    if (config.trail) {
        // NOT A FIXED BEAT COUNT. The trail is authored data; how many leads
        // there are is casebook.json's business, and a target typed in here
        // would be a second source of truth for it. What the run owes is that
        // every lead it WALKED TO it also read -- an unreachable lead fails the
        // run, which is exactly the failure a coordinate drifting would cause.
        result.trailRead = static_cast<std::int32_t>(runTrailLine(session, config.trailEnd));
        result.trailWalked = gTrailWalked;
        result.scriptedWanted += gTrailWalked;
        result.scriptedLanded += result.trailRead;
        result.talking = session.talking();
    }

    if (!config.follow.empty()) {
        // THE PULL PACK. FOLLOW, through the page's own verbs -- see
        // SmokeRunConfig::follow. What LANDED is the ribbon actually carrying
        // the lead asked for: a follow that quietly fell back to the default
        // is the failure this counter exists to make loud.
        if (!session.casebookPageOpen()) {
            session.toggleCasebook();
        }
        result.scriptedWanted += 1;
        if (session.casebookPageOpen() && session.selectCasebookLead(config.follow)) {
            session.followCasebookSelection();
            const PullTarget target = session.pullTarget();
            const sim::CasebookRaws& raws =
                target.book == CaseBookId::Courier    ? session.sheetRaws()
                : target.book == CaseBookId::Eviction ? session.evictRaws()
                                                      : *session.casebook().raws();
            const bool took = target.set && target.chosen &&
                              static_cast<std::size_t>(target.lead) < raws.leads().size() &&
                              raws.leads()[static_cast<std::size_t>(target.lead)].id == config.follow;
            // A REFUSAL THAT WAS READ is the page answering too: a lead
            // already stood over refuses in the page's own band.
            const bool refused = !took && !session.casebookPageState().alert.empty();
            result.scriptedLanded += (took || refused) ? 1 : 0;
        }
        if (config.followEnd == "street") {
            // THE BOOK DOWN, the same call the Menu key makes, and a walk
            // forward so the paces on the ribbon are a picture of movement.
            session.toggleCasebook();
            sim::MoveInput walk;
            walk.forward = 1;
            for (int i = 0; i < config.followWalk; ++i) {
                session.step(walk);
            }
        }
    }

    if (config.burgle) {
        const std::int32_t landed =
            static_cast<std::int32_t>(runBurgleLine(session, config.burgleEnd));
        result.burgleBeats = landed;
        result.burgleBeatMask = gBurgleBeatMask;
        result.watchersInReach = gBurgleWatchers;
        result.scriptedWanted += kBurgleBeats;
        result.scriptedLanded += landed;
        result.talking = session.talking();
    }

    if (config.caseRun) {
        // COURIER CASE. A short `ending` owes only the beats up to its shutter,
        // exactly runContractLine's `held` rule -- so the fell-short warning
        // never fires over a run that stopped where it was told to.
        const std::int32_t landed =
            static_cast<std::int32_t>(runCaseLine(session, config.caseEnd));
        result.caseBeats = landed;
        result.caseBeatMask = gCaseBeatMask;
        const std::int32_t owed = config.caseEnd == "sheet"  ? 2
                                  : config.caseEnd == "gull"  ? 3
                                  : config.caseEnd == "night" ? 5
                                  : config.caseEnd == "down"  ? 6
                                  : config.caseEnd == "taken" ? 7
                                                              : kCaseBeats;
        result.scriptedWanted += owed;
        result.scriptedLanded += landed;
        result.talking = session.talking();
    }

    if (config.evictionRun) {
        // EVICTION CASE. A short `ending` owes only the beats up to its
        // shutter, and the two paths owe different totals -- the participate
        // path nine, the disrupt path eight -- so the fell-short warning
        // never fires over a run that stopped where it was told to, on either
        // fork.
        const std::int32_t landed =
            static_cast<std::int32_t>(runEvictionLine(session, config.evictionEnd));
        result.evictBeats = landed;
        result.evictBeatMask = gEvictBeatMask;
        const std::int32_t owed = config.evictionEnd == "writ"    ? 2
                                  : config.evictionEnd == "gate"  ? 3
                                  : config.evictionEnd == "knock" ? 6
                                  : config.evictionEnd == "served" ? 7
                                  : config.evictionEnd == "refused" ? kEvictRefuseBeats
                                                                    : kEvictBeats;
        result.scriptedWanted += owed;
        result.scriptedLanded += landed;
        result.talking = session.talking();
    }

    if (config.skyrun) {
        result.skyrunStages = runSkyrunLine(session, config.skyrunEnd);
        result.talking = session.talking();
        const sim::Questline* line =
            session.tavern().dialogue().quests().find("skyrunner-tenant");
        result.scriptedWanted += line == nullptr ? 0 : static_cast<std::int32_t>(
                                                           line->stages.size());
        result.scriptedLanded += result.skyrunStages;
    }

    if (!config.rung.empty()) {
        // THE RUNG PLATE. See SmokeRunConfig::rung and runRungLine. Two
        // beats: the track's rung genuinely rose off the real verbs, and the
        // plate is up, fully risen, with that rung's own words on it. A
        // track word that is none of the five lands neither and says so.
        result.rungResult = runRungLine(session, config.rung);
        result.scriptedWanted += kRungBeats;
        result.scriptedLanded += (result.rungResult.rose ? 1 : 0) +
                                 (result.rungResult.plateUp ? 1 : 0);
        result.talking = session.talking();
    }

    // DISTRICT PHASE D. THE CROSSING, AFTER every scripted line above it and
    // BEFORE the menu-opening flags below -- which is the only order that lets
    // `--threshold=saltgate --map-overlay` photograph the stand-down rule
    // itself: the plate is armed by a real walk and then a page takes the
    // screen, and the frame proves it does not draw over one. See
    // SmokeRunConfig::threshold.
    if (!config.threshold.empty()) {
        result.thresholdResult =
            runThresholdLine(session, config.threshold, config.thresholdEnd);
        // THREE BEATS, AND THE THIRD IS THE DELIVERABLE: the crossing is in
        // the table, the body genuinely ended up on the far side of it, and
        // the plate was live when the shutter went. A capture that walks the
        // walk and announces nothing is the failure this counter exists to
        // make loud rather than leave for somebody to notice in a PNG.
        result.scriptedWanted += 3;
        result.scriptedLanded += result.thresholdResult.found ? 1 : 0;
        result.scriptedLanded += result.thresholdResult.crossed ? 1 : 0;
        result.scriptedLanded += result.thresholdResult.announced ? 1 : 0;
    }

    // SHEETS BUILD: THE MENU-OPENING FLAGS RUN HERE NOW, AFTER every scripted
    // line -- see the note where they used to sit, above `--punch` -- so a
    // capture can finally photograph a tile WITH the state a line just drove
    // into existence (`--flame --flameEnd=away --refocus=character` is a
    // sheet with rungs on it; `--contract --contractEnd=held
    // --refocus=journal` is a journal with a live job on it). `--character`/
    // `--map` alone behave exactly as they always did: nothing above runs
    // without its own flag.
    if (config.character) {
        // THE SAME CALL `C` MAKES -- see SmokeRunConfig::character's own
        // header on why this exists at all.
        session.toggleCharacter();
        result.scriptedWanted += 1;
        result.scriptedLanded += session.characterOpen() ? 1 : 0;
    }

    if (config.map) {
        // THE TILED MENU'S CHART TILE -- see SmokeRunConfig::map's own header.
        // (M no longer reaches this: core action #13 gave M to the ward map
        // below; the Chart tile is reached through the Menu key as ever.)
        session.toggleMap();
        result.scriptedWanted += 1;
        result.scriptedLanded += session.mapOpen() ? 1 : 0;
    }

    // THE CASEBOOK PASS. The book's own cursor, view and commit verb, each
    // through the same public method a key press calls. Runs BEFORE the ward
    // map's flags on purpose: `--case-route` OPENS the ward map, so a command
    // line that asks for both gets the route's answer rather than a map the
    // route then overwrote.
    if (!config.caseLead.empty() || !config.caseTab.empty() || config.caseRoute) {
        if (!session.casebookPageOpen()) {
            // THE SAME CALL THE MENU KEY MAKES.
            session.toggleCasebook();
        }
        result.scriptedWanted += 1;
        result.scriptedLanded += session.casebookPageOpen() ? 1 : 0;
        if (!config.caseLead.empty()) {
            result.scriptedWanted += 1;
            result.scriptedLanded += session.selectCasebookLead(config.caseLead) ? 1 : 0;
        }
        if (!config.caseTab.empty()) {
            std::string want = config.caseTab;
            for (char& c : want) {
                if (c >= 'A' && c <= 'Z') {
                    c = static_cast<char>(c - 'A' + 'a');
                }
            }
            result.scriptedWanted += 1;
            if (want == "leads") {
                while (session.casebookTab() != CasebookTab::Leads) {
                    session.cycleCasebookTab(1);
                }
                result.scriptedLanded += 1;
            } else if (want == "case") {
                while (session.casebookTab() != CasebookTab::Case) {
                    session.cycleCasebookTab(1);
                }
                result.scriptedLanded += 1;
            } else if (want == "cases") {
                // THE PULL PACK: the shelf.
                while (session.casebookTab() != CasebookTab::Cases) {
                    session.cycleCasebookTab(1);
                }
                result.scriptedLanded += 1;
            }
        }
        if (config.caseRoute) {
            // ENTER ON THE COMMIT VERB. What LANDED is the ward map being open
            // on the lead's own place -- a route that quietly did nothing is
            // exactly the failure this flag exists to catch.
            const std::vector<std::int32_t> book = session.casebook().known();
            std::int32_t lead = -1;
            if (!book.empty()) {
                const int at = std::clamp(session.casebookLeadCursor(), 0,
                                          static_cast<int>(book.size()) - 1);
                lead = book[static_cast<std::size_t>(at)];
            }
            const int wanted = session.mapPlaceForLead(lead);
            session.commitCasebookLead();
            result.scriptedWanted += 1;
            result.scriptedLanded +=
                (wanted >= 0 && session.districtMapOpen() &&
                 session.districtMapSelected() == wanted)
                    ? 1
                    : 0;
        }
    }

    // ===== PHASE 15+ LANE M: a real walk before the map, for the fog =====
    if (!config.mapWalk.empty()) {
        std::string rest = config.mapWalk;
        while (!rest.empty()) {
            const std::size_t semi = rest.find(';');
            const std::string leg = rest.substr(0, semi);
            rest = semi == std::string::npos ? std::string() : rest.substr(semi + 1);
            std::int32_t wx = 0;
            std::int32_t wy = 0;
            std::int32_t wb = session.body().band();
            const std::size_t c1 = leg.find(',');
            if (c1 == std::string::npos) {
                continue;
            }
            wx = std::atoi(leg.c_str());
            wy = std::atoi(leg.c_str() + c1 + 1);
            const std::size_t c2 = leg.find(',', c1 + 1);
            if (c2 != std::string::npos) {
                wb = std::atoi(leg.c_str() + c2 + 1);
            }
            result.scriptedWanted += 1;
            result.scriptedLanded += walkBodyTo(session, wx, wy, wb, 1) ? 1 : 0;
        }
    }
    // ===== END PHASE 15+ LANE M =====

    if (config.mapOverlay) {
        // THE WARD MAP -- THE SAME CALL `M` MAKES. See
        // SmokeRunConfig::mapOverlay's own header.
        session.toggleDistrictMap();
        result.scriptedWanted += 1;
        result.scriptedLanded += session.districtMapOpen() ? 1 : 0;
        // THE MAP PASS. The page has a cursor, four views and a zoom ladder,
        // and every one of them goes through the SAME public method a key
        // press calls -- selectDistrictMapPlace, setDistrictMapTab,
        // adjustDistrictMapZoom -- so a captured frame is a picture of the game
        // and not of a capture path that happens to look like it.
        if (!config.mapPlace.empty()) {
            result.scriptedWanted += 1;
            result.scriptedLanded += session.selectDistrictMapPlace(config.mapPlace) ? 1 : 0;
        }
        if (!config.mapTab.empty()) {
            std::string want = config.mapTab;
            for (char& c : want) {
                if (c >= 'A' && c <= 'Z') {
                    c = static_cast<char>(c - 'A' + 'a');
                }
            }
            const int index = want == "overview" ? 0
                              : want == "people" ? 1
                              : want == "index"  ? 2
                              : want == "legend" ? 3
                                                 : -1;
            result.scriptedWanted += 1;
            if (index >= 0) {
                session.setDistrictMapTab(index);
                result.scriptedLanded += 1;
            }
        }
        if (config.mapZoom > 0) {
            session.adjustDistrictMapZoom(config.mapZoom);
            result.scriptedWanted += 1;
            result.scriptedLanded += session.districtMapZoom() == config.mapZoom ? 1 : 0;
        }
    }

    // ===== PHASE 15+ LANE M: the map's view, the local map, paid passage =====
    if (session.districtMapOpen() && !config.mapView.empty()) {
        result.scriptedWanted += 1;
        if (config.mapView == "local") {
            session.setMapView(MapScreenView::Local);
            result.scriptedLanded += session.mapView() == MapScreenView::Local ? 1 : 0;
        } else if (config.mapView == "ward") {
            session.setMapView(MapScreenView::Ward);
            result.scriptedLanded += session.mapView() == MapScreenView::Ward ? 1 : 0;
        }
    }
    if (session.districtMapOpen() && config.mapLocalZoom >= 0) {
        session.adjustLocalMapZoom(config.mapLocalZoom - session.localMapZoom());
    }
    if (session.districtMapOpen() && (config.mapPanX != 0 || config.mapPanY != 0)) {
        for (int i = 0; i < std::abs(config.mapPanX); ++i) {
            session.panLocalMap(config.mapPanX > 0 ? 1 : -1, 0);
        }
        for (int i = 0; i < std::abs(config.mapPanY); ++i) {
            session.panLocalMap(0, config.mapPanY > 0 ? 1 : -1);
        }
    }
    if (!config.passageTo.empty()) {
        result.scriptedWanted += 1;
        const bool asked = session.askPassageTo(config.passageTo);
        if (config.passageGo) {
            const std::int32_t coinBefore = session.tavern().playerCoin();
            session.confirmPassage();
            result.scriptedLanded +=
                asked && !session.districtMapOpen() && session.tavern().playerCoin() < coinBefore
                    ? 1
                    : 0;
        } else {
            result.scriptedLanded += asked ? 1 : 0;
        }
    }
    // ===== END PHASE 15+ LANE M =====

    // FAST TRAVEL (TRAVEL lane). The probe: cursor onto the named place and
    // the TRAVEL verb pressed, through the same public methods the T key
    // spends. AFTER the scripted lines on purpose, so a carry or a stance a
    // line just drove is what the press is refused against (`--case=taken
    // --travel=...` is the carry refusal probed for real); BEFORE `--face`,
    // which closes the page this needs open. Two beats: the name matched,
    // and the press RESOLVED HONESTLY -- an available plan must land the
    // body on its own tile with the clock advanced by exactly the restated
    // minutes, and a refused one must move nothing at all with the page
    // still up. Anything between those is the failure this probe exists to
    // make loud.
    if (!config.travelTo.empty()) {
        TravelLineResult& probe = result.travelResult;
        if (!session.districtMapOpen()) {
            session.toggleDistrictMap();
        }
        probe.found = session.selectDistrictMapPlace(config.travelTo);
        result.scriptedWanted += 2;
        if (probe.found) {
            result.scriptedLanded += 1;
            probe.plan = session.districtMapTravelPlan();
            probe.clockFrom = session.timeOfDay();
            session.travelDistrictMapSelection();
            probe.clockTo = session.timeOfDay();
            probe.endX = session.body().tileX();
            probe.endY = session.body().tileY();
            probe.endBand = session.body().band();
            probe.plateUp = session.placePlateWanted();
            probe.plate = std::string(session.placePlateLabel());
            probe.moved = probe.plan.available && !session.districtMapOpen() &&
                          probe.endX == probe.plan.toX && probe.endY == probe.plan.toY &&
                          probe.endBand == probe.plan.toBand;
            const bool clockExact =
                (probe.clockFrom + probe.plan.minutes * 60) % sim::kSecondsPerDay ==
                probe.clockTo;
            const bool refusedClean = !probe.plan.available && session.districtMapOpen() &&
                                      probe.clockFrom == probe.clockTo;
            result.scriptedLanded +=
                (probe.plan.available ? (probe.moved && clockExact) : refusedClean) ? 1 : 0;
        }
    }

    // THE CROSSHAIR PASS. TURN AND STAND. See SmokeRunConfig::face's own
    // header: this is how a door gets photographed with its name on the
    // crosshair. It runs AFTER the menu flags and closes the ward map by
    // construction (faceDistrictMapSelection does), so `--face` and
    // `--map-overlay` in the same command line resolve the way a player
    // pressing ENTER on the map does rather than fighting.
    if (!config.face.empty()) {
        result.scriptedWanted += 1;
        if (session.selectDistrictMapPlace(config.face)) {
            session.faceDistrictMapSelection();
            result.scriptedLanded += 1;
        }
    }

    // PLANNING SPRINT (item #1). THE GAP `--character --map` COULD NEVER
    // CLOSE, closed. See SmokeRunConfig::refocus's own header for what this
    // fixes and why: with nothing here, a caller wanting a mid-crossfade
    // frame had to fire both toggle*() calls back to back (`config.character`
    // and `config.map` above, with zero step() calls between them) and could
    // only ever photograph the SECOND tile's animation from a cold start.
    //
    // THIS RUNS BEFORE `settleSteps`' OWN GENERAL LOOP FURTHER DOWN, on
    // purpose: it spends its own settle budget getting the ORIGIN tile
    // (`character`/`map` above) genuinely open first, switches focus, spends
    // a SECOND, separate budget (`refocusSteps`) easing the switch partway
    // (or all the way -- the caller's choice), and only then falls through to
    // the ordinary settle logic below, which sees `config.refocus` non-empty
    // and stands down rather than spending a third, redundant round of steps.
    if (!config.refocus.empty()) {
        // UI-EA-SPEC sec. 0 (FLOW): the settle default is kCaptureRestSteps
        // now -- see the general loop below for the whole argument.
        const int preSteps = config.settleSteps >= 0 ? config.settleSteps
                                                     : (config.settle ? kCaptureRestSteps : 0);
        const sim::MoveInput still{};
        for (int i = 0; i < preSteps; ++i) {
            session.step(still);
        }
        // THE SAME FOUR PUBLIC TOGGLES A KEYPRESS CALLS -- toggleCharacter()/
        // toggleMap()/toggleLetters()/toggleCasebook() -- never
        // toggleMenuFocused() directly, so this capture proves nothing a
        // player's own keyboard could not also have produced.
        bool refocused = false;
        if (config.refocus == "character") {
            session.toggleCharacter();
            refocused = true;
        } else if (config.refocus == "map") {
            session.toggleMap();
            refocused = true;
        } else if (config.refocus == "letters") {
            session.toggleLetters();
            refocused = true;
        } else if (config.refocus == "journal") {
            session.toggleCasebook();
            refocused = true;
        } else if (config.refocus.rfind("notes:", 0) == 0) {  // PHASE 15+ (LANE J)
            refocused = openNotesForCapture(session, config.refocus);
        }
        result.scriptedWanted += 1;
        result.scriptedLanded += refocused ? 1 : 0;
        for (int i = 0; i < config.refocusSteps; ++i) {
            session.step(still);
        }
    }

    // SHEETS BUILD. See SmokeRunConfig::tilePage's own header: N presses of
    // the same public call the 0/MORE key makes, so a tile's second page --
    // where the faction-ladder rows live -- can actually be photographed.
    // After the menu-opening flags above, which is the only order in which
    // there is a page to turn.
    for (int i = 0; i < config.tilePage; ++i) {
        session.nextTopicPage();
    }

    // S7. The cursor, last, so it survives every scripted line above it. This
    // is the flag that lets a frame be taken OF the row that does not fit --
    // see SmokeRunConfig::cursorRow on why that had to be possible.
    if (config.cursorRow > 0 && session.talking()) {
        const int want = config.cursorRow - 1;
        session.moveTopicCursor(want - session.topicCursor());
    }
    // PANES PASS: THE SAME IDEA ON THE CONVERTED CONTROLS PAGE -- see
    // SmokeRunConfig::keysRow on why it is its own flag. moveTopicCursor
    // already routes to the keys page's own cursor (its keysOpen_ branch), so
    // this is the identical call the arrow keys make and there is no
    // capture-only path through the drawing.
    if (config.keysRow > 0 && session.keysOpen()) {
        session.moveTopicCursor(config.keysRow - 1);
    }

    // PHASE 14 CAPTURES. See SmokeRunConfig::savePage and ::saveRoundtrip.
    // captureSaveDir and setSaveContext were already wired above (before
    // config.pause) so every pause/save capture uses the same temp folder and
    // pinned 2026-01-01 12:00 UTC date stamp.
    if (!config.savePage.empty()) {
        const auto standInMerlesBoathouse = [&session]() {
            session.placeBodyAt(sim::outfall::kMerleFloorX, sim::outfall::kMerleFloorY,
                                sim::outfall::kMerleFloorBand);
            session.body().setYaw(sim::outfall::kMerleFloorYaw);
        };
        result.scriptedWanted += 1;
        // The pause menu, fresh, from the street -- the same press ESC makes.
        const auto pauseFresh = [&session]() {
            for (int i = 0; i < 4 && session.pauseOpen(); ++i) {
                session.closeConversation();
            }
            session.togglePause();
        };
        bool landed = false;
        if (config.savePage == "autosave-toast") {
            // Walk past any boot settle, trigger an autosave, and step past
            // the toast ease-in so AUTOSAVED draws at full opacity.
            session.stepMany(sim::MoveInput{}, 30);
            const bool saved = session.autosave();
            session.stepMany(sim::MoveInput{}, 20);
            landed = saved && session.skillToastLabel() == "AUTOSAVED" &&
                     std::filesystem::is_regular_file(
                         saveSlotPath(captureSaveDir, kAutosaveSlot));
        } else if (config.savePage == "epilogue") {
            // PHASE 15 G1: standing where play leaves you -- up through
            // Merle's floor, in his boathouse. The cards cut the eye to the
            // ending's quay themselves (Session::endingVistaUp), so this is
            // the frame the playthrough reaches, not a teleport of its own.
            standInMerlesBoathouse();
            session.openEpilogue();
            landed = session.epilogueOpen();
        } else if (config.savePage == "credits") {
            standInMerlesBoathouse();
            session.openCredits();
            session.pageCredits(config.creditsPage);  // PHASE 15+ (LANE S): --credits=N
            landed = session.creditsOpen();
        } else if (config.savePage == "refused") {
            // pause -> SAVE, over the hearing: refused, and the card says why.
            pauseFresh();
            session.movePauseCursor(4);  // RESUME -> ... -> SETTINGS -> SAVE
            session.choosePause();
            landed = session.pauseOpen() && !session.saveListOpen() &&
                     !session.saveRefusal().empty();
        } else {
            // One save on disk first, so the lists have a full row to show.
            const bool seeded = session.saveToSlot(1);
            if (config.savePage == "load-list") {
                (void)session.autosave();
            }
            if (config.savePage == "title") {
                session.openTitle();
                landed = seeded && session.titleOpen();
            } else {
                pauseFresh();
                session.movePauseCursor(config.savePage == "load-list" ? 5 : 4);
                session.choosePause();
                landed = seeded && session.saveListOpen();
            }
        }
        result.scriptedLanded += landed ? 1 : 0;
    }
    // ==== PHASE 15+ LANE F: THE FRONT DOOR'S FRAMES (--front=) ===========
    if (!config.front.empty()) {
        result.scriptedWanted += 1;
        landedFront(session, config, captureSaveDir, kCaptureStamp, result);
    }
    // ==== end PHASE 15+ LANE F ==============================================
    // PHASE 15 (Lane R): --guise=<menu|dockhand|watchman|priest|shopkeeper>.
    if (!config.guiseCapture.empty()) {
        result.scriptedWanted += 1;
        const std::int32_t ringIdx =
            session.tavern().items().indexOf(session.tavern().guises().ringId());
        bool landed = false;
        if (ringIdx >= 0) {
            (void)session.tavern().grantItem(session.tavern().guises().ringId(), 1);
            (void)session.tavern().wearItem(ringIdx);
            if (config.guiseCapture == "menu") {
                session.openGuiseMenu();
                landed = session.guiseMenuOpen();
            } else {
                // G1: "<face>-street" -- the face worn up to the nearest
                // common body on the street, two tiles off and facing him,
                // and held until he makes way out loud (the deference bark).
                const std::string_view suffix = "-street";
                std::string face = config.guiseCapture;
                const bool street = face.size() > suffix.size() &&
                                    std::string_view(face).substr(face.size() - suffix.size()) == suffix;
                if (street) {
                    face.resize(face.size() - suffix.size());
                }
                sim::Guise picked = sim::Guise::None;
                if (sim::guiseFromSymbol(face, picked) && picked != sim::Guise::None) {
                    std::string line;
                    landed = session.tavern().setGuise(picked, &line);
                    if (landed) {
                        session.stepMany(sim::MoveInput{}, 120);
                    }
                    if (landed && street) {
                        landed = false;
                        const std::int32_t band = session.body().band();
                        int hidden = 0;
                        int tried = 0;  // CLIMAX (V18): bodies stood beside, at most six
                        for (const sim::WardActor& actor : session.people().actors()) {
                            // A common body in the open: a serf, a hand off
                            // the boats, a wastrel -- not a carter behind his
                            // cart or a keeper behind his stall, and not an
                            // urchin (gone before you look).
                            if (landed || !actor.visible() || actor.band != band ||
                                (actor.type != sim::WardType::Serf && actor.type != sim::WardType::Sailor &&
                                 actor.type != sim::WardType::Fisher && actor.type != sim::WardType::Wastrel)) {
                                continue;
                            }
                            struct Stand {
                                std::int32_t dx;
                                std::int32_t dy;
                                sim::Angle facing;
                            };
                            static constexpr Stand kStands[] = {{0, 2, sim::kFacingNorth},
                                                                {0, -2, sim::kFacingSouth},
                                                                {2, 0, sim::kFacingWest},
                                                                {-2, 0, sim::kFacingEast}};
                            for (const Stand& at : kStands) {
                                if (!session.tiles().standable(actor.x + at.dx, actor.y + at.dy, band)) {
                                    continue;
                                }
                                // CLIMAX (V18): the street makes way out of whichever
                                // mouth is nearest (session_step's deference bark), not
                                // always the one stood beside -- so the bark of ANY
                                // body within the bark's reach lands the beat, and the
                                // eye goes to the one who spoke. Round 4 waited twenty
                                // seconds on each of two hundred men for the one man's
                                // own voice and ran the drive into a black night.
                                if (++tried > 8) {
                                    break;
                                }
                                std::int32_t speakerId = actor.id;
                                std::string name;
                                session.placeBodyAt(actor.x + at.dx, actor.y + at.dy, band);
                                session.body().setYaw(at.facing);
                                const std::string stale = session.lastMessage();  // said before we stood here
                                for (int i = 0; i < 20 * 60 && !landed; ++i) {
                                    // He walks on; the eye keeps step two tiles off him,
                                    // so the street's deference has a mouth in reach.
                                    if (i > 0 && i % 30 == 0) {
                                        if (const sim::WardActor* now = session.people().byId(actor.id);
                                            now != nullptr && now->visible() &&
                                            session.tiles().standable(now->x + at.dx, now->y + at.dy, band)) {
                                            session.placeBodyAt(now->x + at.dx, now->y + at.dy, band);
                                            session.body().setYaw(at.facing);
                                        }
                                    }
                                    session.stepMany(sim::MoveInput{}, 1);
                                    const std::string& said = session.lastMessage();
                                    const std::size_t colon = said.find(':');
                                    if (said == stale || colon == std::string::npos || colon == 0) {
                                        continue;
                                    }
                                    const std::string_view speaker(said.data(), colon);
                                    for (const sim::WardActor& by : session.people().actors()) {
                                        if (!by.visible() || by.band != band ||
                                            std::max(std::abs(by.x - session.body().tileX()),
                                                     std::abs(by.y - session.body().tileY())) > 4) {
                                            continue;
                                        }
                                        // identity() hands back a copy: hold the name, not a view of it.
                                        const std::string his = session.people().identity(by.id).name;
                                        if (!his.empty() && his == speaker) {
                                            speakerId = by.id;
                                            name = std::string(his);
                                            landed = true;
                                            break;
                                        }
                                    }
                                }
                                // R3-BODIES: his name as the reticle prints it.
                                std::string shouting = name;
                                for (char& ch : shouting) {
                                    ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
                                }
                                // And the eye on him where he stands now,
                                // from three tiles off with the line between
                                // open, so the frame holds the one making way.
                                if (const sim::WardActor* who = session.people().byId(speakerId);
                                    landed && who != nullptr) {
                                    // A prop (his cart, a sign post) can
                                    // stand in the tile grid's open line.
                                    static constexpr std::int32_t kBack[][2] = {{0, 3},  {3, 0},  {-3, 0}, {0, -3},
                                                                                {2, 2},  {-2, 2}, {2, -2}, {-2, -2},
                                                                                {0, 2},  {2, 0},  {-2, 0}, {0, -2}};
                                    // Best: the crosshair on him. Next: on
                                    // nothing in the way. Last: the first
                                    // open line.
                                    const auto stand = [&](const std::int32_t* back) {
                                        session.placeBodyAt(who->x + back[0], who->y + back[1], band);
                                        const double degrees =
                                            std::atan2(static_cast<double>(-back[0]), static_cast<double>(back[1])) *
                                                180.0 / 3.14159265358979 +
                                            360.0;
                                        session.body().setYaw(
                                            sim::angle_from_degrees(static_cast<std::int32_t>(std::lround(degrees)) % 360));
                                        session.stepMany(sim::MoveInput{}, 2);
                                    };
                                    // R3-BODIES: somebody else stood in the line from
                                    // the eye at (ex, ey) to him (a watchman's back, a
                                    // bear hood a foot from the lens) -- that's a frame
                                    // of the wrong man too.
                                    const auto crowded = [&](std::int32_t ex, std::int32_t ey) {
                                        const sim::WardActor* him = session.people().byId(speakerId);
                                        if (him == nullptr) {
                                            return true;
                                        }
                                        const double lx = him->x - ex;
                                        const double ly = him->y - ey;
                                        const double len2 = lx * lx + ly * ly;
                                        for (const sim::WardActor& other : session.people().actors()) {
                                            if (other.id == speakerId || !other.visible() || other.band != band ||
                                                len2 <= 0.0) {
                                                continue;
                                            }
                                            const double ox = other.x - ex;
                                            const double oy = other.y - ey;
                                            const double t = (ox * lx + oy * ly) / len2;
                                            const double across = std::fabs(ox * ly - oy * lx) / std::sqrt(len2);
                                            if (t > 0.1 && t < 0.95 && across < 0.7) {
                                                return true;
                                            }
                                        }
                                        return false;
                                    };
                                    const std::int32_t* clear = nullptr;
                                    const std::int32_t* open = nullptr;
                                    const std::int32_t* onHim = nullptr;
                                    for (const auto& back : kBack) {
                                        const std::int32_t sx = who->x + back[0];
                                        const std::int32_t sy = who->y + back[1];
                                        if (!session.tiles().standable(sx, sy, band) ||
                                            !session.tiles().lineOfSight(sx, sy, who->x, who->y, band) ||
                                            crowded(sx, sy)) {
                                            continue;
                                        }
                                        if (open == nullptr) {
                                            open = back;
                                        }
                                        const sim::WardActor* now = session.people().byId(speakerId);
                                        if (now == nullptr || now->x != who->x || now->y != who->y) {
                                            break;
                                        }
                                        stand(back);
                                        const Session::InteractTarget aim = session.interactTarget();
                                        // R3-BODIES: on HIM -- the crosshair on a watchman
                                        // standing in front of the one who spoke was a
                                        // frame of the wrong man.
                                        if (aim.verb == "TALK" && aim.subject == shouting) {
                                            onHim = back;
                                            break;
                                        }
                                        if (clear == nullptr && aim.verb != "LOOK") {
                                            clear = back;
                                        }
                                    }
                                    const std::int32_t* pick = onHim != nullptr ? onHim : (clear != nullptr ? clear : open);
                                    if (pick != nullptr && pick != onHim) {
                                        stand(pick);
                                    }
                                    // He walks on while you stand: the eye
                                    // follows him to where he is now.
                                    if (const sim::WardActor* now = session.people().byId(speakerId); now != nullptr) {
                                        const double dx = now->x - session.body().tileX();
                                        const double dy = now->y - session.body().tileY();
                                        if (dx != 0.0 || dy != 0.0) {
                                            const double degrees = std::atan2(dx, -dy) * 180.0 / 3.14159265358979 + 360.0;
                                            session.body().setYaw(sim::angle_from_degrees(
                                                static_cast<std::int32_t>(std::lround(degrees)) % 360));
                                            session.stepMany(sim::MoveInput{}, 1);
                                        }
                                    }
                                    // A post or a cart still across the
                                    // eye: the next body on the street.
                                    // R3-BODIES: or somebody else's face across it.
                                    const Session::InteractTarget last = session.interactTarget();
                                    if ((last.verb == "LOOK" || (last.verb == "TALK" && last.subject != shouting) ||
                                         crowded(session.body().tileX(), session.body().tileY())) &&
                                        ++hidden < 4) {  // CLIMAX (V18): the fourth bark is the frame
                                        landed = false;
                                    }
                                }
                                break;
                            }
                        }
                    }
                }
            }
        }
        result.scriptedLanded += landed ? 1 : 0;
    }
    // PHASE 15 (Lane D): --dungeon=<entry|parlour|escape|merle>.
    // R3-STAGE: the duels and the ember are shot ON the moment (the drive
    // steps its own beat; no four-second settle walks him into your face),
    // and Gabri, the knife and the skin each have a beat of their own.
    if (!config.dungeonCapture.empty()) {
        result.scriptedWanted += 1;
        bool landed = false;
        // The eye turned onto a tile point, a float bearing (the sim's own
        // bearingTo is eighths), `pitch` in BAM.
        const auto lookAt = [&session](float tx, float ty, std::int32_t pitch) {
            const render::Camera eye = session.camera();
            const double dx = static_cast<double>(tx - eye.x);
            const double dy = static_cast<double>(ty - eye.y);
            const double turn = std::atan2(dx, -dy) / (2.0 * 3.14159265358979323846);
            const auto bam = static_cast<std::int32_t>(std::lround((turn < 0.0 ? turn + 1.0 : turn) * 65536.0));
            session.body().setYaw(static_cast<sim::Angle>(bam & 0xFFFF));
            session.body().setPitch(pitch);
        };
        if (session.inOutfallDungeon()) {
            if (config.dungeonCapture == "entry") {
                // G1: the first view down is the one play gives you -- off
                // the bars at the grate, facing down the arm into the outfall
                // (the session's own arrival), not the bars and the brick.
                landed = session.dungeon().entered() && !session.lastMessage().empty();
            } else if (config.dungeonCapture == "entry-gabri" || config.dungeonCapture == "entry-hand") {
                // G1: and Gabri's own moment after it, the ruled line said.
                // R3-STAGE: "GABRI'S AT THE BARS." -- and you turn round to
                // the bars, as anyone would, and there he is, the lantern
                // lit in his hand. "entry-hand": on to his own words, the
                // lantern in yours.
                const std::string_view cue =
                    config.dungeonCapture == "entry-hand" ? std::string_view("GABRI:") : std::string_view("GABRI'S");
                for (int i = 0; i < 40 * 60 && session.lastMessage().find(cue) == std::string::npos; ++i) {
                    session.stepMany(sim::MoveInput{}, 1);
                }
                // CLIMAX (V10): the eye on the lantern he's holding out
                // (on him, at the gap), not on his face -- where the
                // reticle would be taking it from him.
                lookAt(47.5F, 39.0F, -2300);
                landed = (config.dungeonCapture == "entry-hand" || session.aimsAtGabri()) && session.lastMessage().find(cue) != std::string::npos && session.gabriAtBars();
            } else if (config.dungeonCapture == "parlour") {
                // R3-STAGE: the duel opens at three tiles, eye level, south
                // of the table, and is shot on its first second.
                session.placeBodyAt(63, 59, sim::outfall::kLevel2Band);
                lookAt(60.5F, 58.5F, -200);
                session.stepMany(sim::MoveInput{}, 4);
                session.interact();
                session.stepMany(sim::MoveInput{}, 20);
                landed = session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting &&
                         !session.lastMessage().empty();
            } else if (config.dungeonCapture == "escape" || config.dungeonCapture == "escape-knife" ||
                       config.dungeonCapture == "escape-skin") {
                // PHASE 15 (F3): the escape staged -- the parlour's fight
                // started, Gabri's ember opened in his face.
                session.placeBodyAt(62, 58, sim::outfall::kLevel2Band);
                session.body().setYaw(sim::kFacingWest);
                session.stepMany(sim::MoveInput{}, 4);
                session.interact();
                // G1: worn down first, steel to his last, the way the fight
                // goes now -- the ember won't take him fresh.
                for (int i = 0; i < 60 && session.dungeon().thinFellowHp() > 1; ++i) {
                    session.tavern().setPlayerHealth(400, 400);
                    const sim::DungeonFoe& at = session.dungeon().foes()[sim::outfall::kThinFellowFoe];
                    session.placeBodyAt(at.x + 1, at.y, at.band);
                    session.body().setYaw(sim::bearingTo(at.x + 1, at.y, at.x, at.y));
                    session.stepMany(sim::MoveInput{}, 2);
                    session.attackDown();
                    session.stepMany(sim::MoveInput{}, 2);
                    session.attackUp();
                    session.stepMany(sim::MoveInput{}, 35);
                }
                session.tavern().setPlayerHealth(400, 400);
                const sim::DungeonFoe thin = session.dungeon().foes()[sim::outfall::kThinFellowFoe];
                session.placeBodyAt(thin.x + 1, thin.y, thin.band);
                session.body().setYaw(sim::bearingTo(thin.x + 1, thin.y, thin.x, thin.y));
                session.interact();  // the use key, facing him: the shutter opens
                const float cx = static_cast<float>(thin.x) + 0.5F;
                const float cy = static_cast<float>(thin.y) + 0.5F;
                if (config.dungeonCapture == "escape") {
                    // R3-STAGE: THE MOMENT, in one frame -- a step back and
                    // up the room from him, the flare still on his face, the
                    // skin dropping, him going for the gap south.
                    session.placeBodyAt(thin.x - 1, thin.y - 3, thin.band);
                    lookAt(cx + 0.6F, cy + 2.4F, -1700);
                    session.stepMany(sim::MoveInput{}, 15);
                } else if (config.dungeonCapture == "escape-knife") {
                    // G1: stands still until the row says the knife's beat
                    // (the escape read whole, a beat at a time), looking at
                    // where it fell.
                    session.placeBodyAt(thin.x - 1, thin.y - 2, thin.band);
                    lookAt(cx + 0.3F, cy + 0.2F, -4200);
                    for (int i = 0; i < 30 * 60 && session.lastMessage().find("SLEEVE-KNIFE") == std::string::npos;
                         ++i) {
                        session.stepMany(sim::MoveInput{}, 1);
                    }
                } else {
                    // "escape-skin": what he left, from a step off it.
                    session.placeBodyAt(thin.x, thin.y - 2, thin.band);
                    lookAt(cx, cy + 0.2F, -5200);
                }
                landed = session.dungeon().emberSpent();
            } else if (config.dungeonCapture == "merle") {
                // R3-STAGE: three tiles off him down the run, level, lit,
                // shot on the duel's first second.
                session.placeBodyAt(47, 50, sim::outfall::kLevel2Band);
                lookAt(static_cast<float>(sim::outfall::kMerleX) + 0.5F,
                       static_cast<float>(sim::outfall::kMerleY) + 0.5F, -200);
                session.stepMany(sim::MoveInput{}, 4);
                session.interact();
                session.stepMany(sim::MoveInput{}, 20);
                landed = session.dungeon().merleState() == sim::DungeonBossState::Fighting &&
                         !session.lastMessage().empty();
            }
        } else if (config.dungeonCapture == "grate") {
            // R3-STAGE: up top, at the quay's edge over the sawn grate (the
            // trail walked first, --trail=outfall, so the seam's open).
            session.placeBodyAt(sim::outfall::kSurfaceOutfallX, sim::outfall::kSurfaceOutfallY + 2,
                                sim::docks::kBandQuayside);
            lookAt(204.0F, 57.5F, -4200);
            session.stepMany(sim::MoveInput{}, 4);
            landed = session.canEnterOutfall();
        }
        result.scriptedLanded += landed ? 1 : 0;
    }
    // --- R3-BODIES: `--hands-up`, after every scripted line ---------------
    if (config.raiseHands) {
        // The guard down and back up: the raise rule's own door (rule 2),
        // and a guard lifted again never lowers them.
        session.tavern().setPlayerBlocking(true);
        session.tavern().setPlayerBlocking(false);
    }
    // --- end R3-BODIES ---------------------------------------------------------
    // --save-roundtrip: saved, written, read back, loaded into a fresh
    // session -- and the fresh one is what gets settled and shot.
    std::unique_ptr<Session> reloaded;
    std::string roundtripNote;
    if (config.saveRoundtrip) {
        result.scriptedWanted += 1;
        std::string why;
        const std::vector<std::uint8_t> bytes = session.encodeSave(kCaptureStamp, &why);
        const std::filesystem::path file = saveSlotPath(captureSaveDir, 1);
        if (!bytes.empty() && writeSaveAtomically(file, bytes, &why)) {
            reloaded = Session::loadSaveFile(started, file, &why);
        }
        if (reloaded != nullptr) {
            if (!config.controlsFile.empty()) {
                ControlSettings controls = loadControls(config.controlsFile);
                controls.sanitise();
                reloaded->setControls(controls);
            }
            const bool same = reloaded->simHash() == session.simHash();
            roundtripNote = same ? " | roundtrip same-hash " : " | roundtrip HASH DIFFERS ";
            roundtripNote += std::to_string(bytes.size()) + " bytes";
            result.scriptedLanded += same ? 1 : 0;
        } else {
            roundtripNote = " | roundtrip refused: " + why;
        }
    }
    Session& shot = reloaded != nullptr ? *reloaded : session;

    // VERIFICATION. See SmokeRunConfig::settle's own header. Zero-input
    // steps, same as `--hold`'s own loop -- nothing walks, nothing turns --
    // run comfortably past EasedToggle's default riseSteps (8) so the panel
    // this capture opened is fully open, not caught on its first tick.
    //
    // GATED ON A SCREENSHOT ACTUALLY BEING TAKEN, not on config.settle alone.
    // The field defaults true, but a scripted run that only reads back
    // scriptedWanted/scriptedLanded counters (most of this suite) never asked
    // for a picture, and the twelve-odd extra ticks of a live world this loop
    // runs are twelve-odd ticks a counter-only test has no reason to absorb.
    // "the default behavior for screenshot captures" is what was asked for,
    // not "sixteen more ticks of every scripted line in this project" --
    // those are the same sixteen ticks that were always safe for the frame
    // this exists to fix and never free for a hash or a count nobody asked to
    // move.
    // PLANNING SPRINT (item #1). SKIPPED WHEN `refocus` ALREADY SPENT ITS OWN
    // TWO BUDGETS, above -- running this too would spend a THIRD, unasked-for
    // round of settle steps past the deliberately mid-crossfade point a
    // `refocusSteps` capture asked to stop at, silently finishing the swap
    // the caller wanted photographed partway through.
    if (!config.screenshot.empty() && config.refocus.empty()) {
        // UI-EA-SPEC sec. 0 (FLOW lane): THE DEFAULT SHUTTER IS THE AT-REST
        // FRAME. kCaptureRestSteps (~4s of zero-input steps, anim.hpp) is
        // past every disclosure countdown -- the tutor bands' page-open
        // raise has held its kTutorHoldSteps and fully eased down -- and
        // short of the kIdleWakeSteps re-raise, so what a default
        // screenshot shows is the state the word budgets bind. It was 16:
        // enough for the panel's own rise, nothing else. --settle-steps=N
        // still overrides exactly (0 photographs the raised state;
        // --no-settle still means the opening bump).
        // PHASE 9 ROUND 3: a gear frame that ends on a blow is shot on it
        // (gGearShutterNow), not four seconds of the fight later.
        const bool onTheBlow = (config.gear && gGearShutterNow) || config.spell ||
                               config.dialoguePage || config.journal ||
                               config.savePage == "autosave-toast" ||
                               // R3-STAGE: the duels' first second, the ember's moment.
                               config.dungeonCapture == "parlour" || config.dungeonCapture == "merle" ||
                               config.dungeonCapture == "escape";
        // --- R3-BODIES: a street bark is shot while its speaker is still
        // there. The ward walks on through four seconds of settle -- the
        // one who made way was out of frame behind a post by the shutter --
        // so a "<face>-street" line settles a stance's ease and no more.
        const bool streetBark = config.guiseCapture.size() > 7 &&
                                config.guiseCapture.compare(config.guiseCapture.size() - 7, 7, "-street") == 0;
        constexpr int kStreetBarkSettle = 16;
        // --- end R3-BODIES ---------------------------------------------------
        const int steps = config.settleSteps >= 0 ? config.settleSteps
                          : onTheBlow             ? 0
                          : streetBark            ? kStreetBarkSettle
                                                  : (config.settle ? kCaptureRestSteps : 0);
        const sim::MoveInput still{};
        for (int i = 0; i < steps; ++i) {
            shot.step(still);
        }
        result.settleStepsRun = steps;
    }

    // PHASE 15+ LANE H (begin): --radial holds the quick wheel open at the
    // shutter, through the same openRadial()/radialStickAt() the key and the
    // stick reach, and steps it past its own ease.
    if (config.radialSlot != 0 && !config.screenshot.empty()) {
        shot.openRadial();
        if (config.radialSlot > 0) {
            const float angle = 6.2831853F * static_cast<float>(config.radialSlot - 1) /
                                static_cast<float>(kRadialSlots);
            shot.radialStickAt(std::sin(angle), -std::cos(angle));
        }
        const sim::MoveInput still{};
        for (int i = 0; i < 12; ++i) {
            shot.step(still);
        }
    }
    // PHASE 15+ LANE H (end)
    if (config.settleOverlays) {
        shot.settleOverlaysForInspection();
    }
    Framebuffer frame(config.session.width, config.session.height);
    // LAYOUT PASS (P15+): the words on the frame, audited as it is drawn --
    // cut lines, rows off a pane's foot, runs off the frame, runs on runs.
    TextProbe textAudit;
    textAudit.width = config.session.width;
    textAudit.height = config.session.height;
    setTextProbe(&textAudit);
    shot.drawFrame(frame);
    setTextProbe(nullptr);
    // PLANNING SPRINT (item #1). THE NUMBERS BESIDE THE PICTURE -- see
    // SmokeRunResult::characterFocusAtCapture's own header. Read AFTER every
    // step() above has already run, so this is the exact value the frame
    // just drawn was a picture of.
    result.characterFocusAtCapture = shot.characterFocusValue();
    result.pullLineAtCapture = shot.pullLineNow();
    result.mapFocusAtCapture = shot.mapFocusValue();
    result.lettersFocusAtCapture = shot.lettersFocusValue();
    result.journalFocusAtCapture = shot.journalFocusValue();
    result.lampCount = shot.lampCount();
    result.endTileX = shot.body().tileX();
    result.endTileY = shot.body().tileY();
    result.endBand = shot.body().band();
    result.gullPresent = shot.tavern().presentCount();
    {
        // How much of the ward is about: the roll, and how many of it stand
        // within twelve tiles of the camera whether or not the camera is
        // pointed at them. How many the frame DREW is the 3D shutter's own
        // line (`bodies`), counted where they are drawn.
        const sim::WardCensus roll = shot.people().census();
        result.wardRoll = roll.alive;
        result.roofHomed = roll.roofHomed;
        result.onRoofNow = roll.onRoofNow;
        result.prey = roll.prey;
        result.preyUp = roll.preyUp;
        result.catches = shot.people().catches();
        const Camera view = shot.camera();
        for (const sim::WardActor& actor : shot.people().actors()) {
            if (!actor.visible()) {
                continue;
            }
            const float dx = static_cast<float>(actor.x) + 0.5F - view.x;
            const float dy = static_cast<float>(actor.y) + 0.5F - view.y;
            if (dx * dx + dy * dy <= 144.0F) {
                ++result.wardNear;
            }
        }
    }
    result.craftLevel = shot.tavern().dialogue().skills().level(sim::kThieverySkill);
    result.pinsSet = shot.picking() ? shot.lockpicking().pinsSet() : 0;

    const int hour = shot.timeOfDay() / 3600;
    const int minute = (shot.timeOfDay() / 60) % 60;
    // WEATHER: what sky the frame was shot under, beside the hour it was shot
    // at, so a picture says what it shows. `weather=fog 0.83` is a fog most
    // of the way in; `weather=clear 0.00` is the sky every earlier frame had.
    // Two decimals, by integer arithmetic, so the line needs no <iomanip>.
    const Weather shotUnder = shot.weather();
    const int hundredths = static_cast<int>(shotUnder.intensity * 100.0F + 0.5F);
    std::ostringstream summary;
    summary << "steps=" << config.steps << " at (" << result.endTileX << ',' << result.endTileY
            << ",z" << result.endBand << ") facing " << sim::compass_point(shot.body().yaw())
            << " | " << (hour < 10 ? "0" : "") << hour << ':' << (minute < 10 ? "0" : "") << minute
            << ' ' << shot.placeLabel() << " weather=" << weatherKindName(shotUnder.kind) << ' '
            << hundredths / 100 << '.' << (hundredths % 100 < 10 ? "0" : "") << hundredths % 100
            << " | lamps=" << result.lampCount
            // #79: `gull=`, and it used to say `actors=`. Printed one space from
            // `ward=661` it read as "one of the six hundred is on screen", which
            // it never was: it is how many of the Gilded Gull's own seventeen
            // are inside K03, a different population in a different building,
            // and it has no relationship to the frame at all. The HUD has always
            // called it "THE GULL n IN"; so does this now.
            << " gull=" << result.gullPresent
            << " art=" << (shot.atlas().fromAuthoredArt() ? "custom" : "procedural")
            // #78: THE WARD'S OWN ROLL, PRINTED BESIDE THE TAPROOM'S. `ward` is
            // how many bodies the district holds and `near` is how many stand
            // within twelve tiles of the camera. The two differing is the
            // normal case and is exactly what the owner ruled OUT as a gate: a
            // cellar or a back lane at four in the morning is legitimately
            // empty, so this is EVIDENCE for a person to read and never a
            // threshold a build fails on.
            << " ward=" << result.wardRoll
            << " near=" << result.wardNear
            // #80. THE TWO THINGS THIS ROUND ADDED, ON THE FRAME'S OWN LINE.
            // `roof` is beds-on-a-deck / bodies-standing-on-one-right-now, so a
            // capture at midnight and a capture at noon can be told apart by
            // reading it. `mice` is prey on the board out of prey on the roll,
            // and `ate` is how many the ward's cats and strays have caught
            // since the roster was baked -- which is the difference between a
            // dock district with a food chain and one with vermin nobody eats.
            << " roof=" << result.roofHomed << '/' << result.onRoofNow
            << " mice=" << result.preyUp << '/' << result.prey
            << " ate=" << result.catches
            << " figures=" << (shot.actorSheet().fromAuthoredArt() ? "sheet" : "procedural");
    if (config.street) {
        // WHO ANSWERED AND OUT OF WHICH TABLE, printed beside the frame. A
        // capture that says only "a conversation is open" cannot tell a
        // dockhand from a watchman, which is the entire claim being made.
        summary << " | street who=" << config.streetWho
                << " speaker=\"" << result.streetSpeaker << "\""
                << " key=" << (result.streetKey.empty() ? "-" : result.streetKey)
                << " talking=" << (result.talking ? "yes" : "no");
    }
    if (config.petition) {
        // TIME-AND-TENURE BUILD: which ground, who read the roll, and whether
        // the ROLL says the charge moved -- the claim is a changed register,
        // so the register's own answer is what gets printed.
        const PetitionLineResult& pet = result.petitionResult;
        summary << " | petition plot=" << (pet.plotId.empty() ? "-" : pet.plotId)
                << " speaker=\"" << pet.speaker << "\""
                << " opened=" << (pet.opened ? "yes" : "no")
                << " roll=\"" << pet.rollLine << "\""
                << " answer=\"" << pet.petitionLine << "\""
                << " duke=" << (pet.becameDuke ? "yes" : "no");
    }
    if (!config.tone.empty()) {
        summary << " | tone=" << sim::toneName(shot.tavern().dialogue().tone());
    }
    if (config.shop) {
        const ShopLineResult& shop = result.shopResult;
        summary << " | shop chandler=" << (shop.chandler ? "yes" : "no")
                << " wares=" << (shop.wares ? "yes" : "no") << " price=" << shop.price
                << " bought=" << (shop.bought ? "yes" : "no")
                << " pawnbroker=" << (shop.pawnbroker ? "yes" : "no")
                << " listed=" << (shop.pawnList ? "yes" : "no") << " offer=" << shop.offer
                << " sold=" << (shop.sold ? "yes" : "no")
                << " refused=" << (shop.refused ? "yes" : "no")
                << " haggled=" << (shop.haggled ? "yes" : "no") << " coin=" << shop.coinStart
                << "->"
                << shop.coinEnd << " granted=" << shop.granted << " bought_line=\""
                << shop.boughtLine << "\" sold_line=\"" << shop.soldLine << "\"";
    }
    if (config.spell) {
        const SpellLineResult& sp = result.spellResult;
        summary << " | spell mode=" << sp.mode
                << " light=" << (sp.lightCast ? "yes" : "no")
                << "(" << sp.lightBefore << "->" << sp.lightAfter << ")"
                << " heal=" << (sp.healCast ? "yes" : "no")
                << "(" << sp.hpBefore << "->" << sp.hpAfter << ")"
                << " bolt=" << (sp.boltMidFlight ? "yes" : "no")
                << " hit=" << (sp.boltHit ? "yes" : "no")
                << " calm=" << (sp.calmCleared ? "yes" : "no")
                << " frenzy=" << (sp.frenzyBrawled ? "yes" : "no");
    }
    if (config.dialoguePage) {
        const DialoguePageResult& dp = result.dialoguePageResult;
        summary << " | dialogue_page mode=" << dp.mode
                << " ok=" << (dp.ok ? "yes" : "no")
                << " speaker=\"" << dp.speaker << "\""
                << " history=" << dp.historyCount
                << " keywords=" << dp.keywordCount
                << " kw_cursor=" << dp.keywordCursor
                << " scroll=" << dp.scrollOffset;
        if (dp.mode == "drive-kb" || dp.mode == "drive-pad") {
            summary << " all_kw=" << (dp.allKeywordsReached ? "yes" : "no")
                    << " enter_kw=" << (dp.enterAskedCursor ? "yes" : "no")
                    << " digits=" << (dp.digitsWork ? "yes" : "no")
                    << " new_shown=" << (dp.newMarkShown ? "yes" : "no")
                    << " new_cleared=" << (dp.newMarkCleared ? "yes" : "no")
                    << " scroll_both=" << (dp.scrollUpAndDown ? "yes" : "no");
        }
        summary << " reply=\"" << dp.replyLine << "\"";
    }
    if (config.journal) {
        const JournalLineResult& jr = result.journalResult;
        summary << " | journal mode=" << jr.mode << " arg=\"" << jr.arg << "\""
                << " ok=" << (jr.ok ? "yes" : "no") << " asks=" << jr.asks
                << " entries=" << jr.entries << " visible=" << jr.visible
                << " filter=" << jr.filter << " search=\"" << jr.search << "\"";
        if (!jr.entryTitle.empty()) {
            summary << " entry=\"" << jr.entryTitle << "\" links=" << jr.links
                    << " refused=" << jr.refused << " rows=" << jr.rows << " first=\""
                    << jr.firstRow << "\"";
        }
        if (jr.mode == "talk" || jr.mode == "away") {
            summary << " talk=" << jr.talk << " speaker=\"" << jr.speaker << "\""
                    << " banner=\"" << jr.banner << "\"";
        }
        if (jr.mode == "book") {
            summary << " index_key=\"" << jr.indexKey << "\"";
        }
        if (!jr.note.empty()) {
            summary << " short=" << jr.note;
        }
    }
    if (config.radiant) {
        // RADIANT BUILD: which errand, whose word it is, and whether the
        // BOARD says it moved -- the claim is a reachable generator, so the
        // board's own answer is what gets printed.
        const RadiantLineResult& job = result.radiantResult;
        summary << " | radiant id=" << job.objectiveId
                << " giver=\"" << job.giver << "\""
                << " opened=" << (job.opened ? "yes" : "no")
                << " offered=" << (job.offered ? "yes" : "no")
                << " taken=" << (job.taken ? "yes" : "no")
                << " journal=" << (job.journal ? "yes" : "no");
        if (config.radiantEnd == "shelf" || config.radiantEnd == "settled") {
            summary << " shelf=" << (job.shelf ? "yes" : "no");
        }
        if (config.radiantEnd == "settled") {
            summary << " target=\"" << job.target << "\""
                    << " reached=" << (job.reached ? "yes" : "no")
                    << " walked=" << (job.walked ? "yes" : "no")
                    << " passed=" << (job.passed ? "yes" : "no")
                    << " settled=" << (job.settled ? "yes" : "no") << " pay=" << job.pay;
        }
        if (config.radiantEnd == "ask") {
            summary << " asked=" << (job.asked ? "yes" : "no") << " answer=\"" << job.answer
                    << "\"";
        }
        summary << " brief=\"" << job.brief << "\"";
    }
    if (!config.threshold.empty()) {
        // DISTRICT PHASE D: WHICH BOUNDARY, WHICH WAY, AND WHETHER THE PLATE
        // WAS ACTUALLY UP. A screenshot of a plate that never fired is
        // indistinguishable from a screenshot of a street, so the one thing a
        // PNG cannot report about itself is printed beside it.
        const ThresholdLineResult& cross = result.thresholdResult;
        summary << " | threshold " << config.threshold
                << " from=\"" << (cross.from.empty() ? "-" : cross.from) << "\""
                << " to=\"" << (cross.to.empty() ? "-" : cross.to) << "\""
                << " crossed=" << (cross.crossed ? "yes" : "no")
                << " plate=\"" << cross.plate << "\""
                << " up=" << (cross.announced ? "yes" : "no")
                << " end=" << config.thresholdEnd;
    }
    if (config.wait) {
        summary << " | wait open=" << (shot.waitOpen() ? "yes" : "no")
                << " rows=" << shot.waitRows().size()
                << " refusal=\"" << shot.waitRefusal() << "\"";
    }
    if (!config.travelTo.empty()) {
        // TRAVEL lane. The whole claim on one line, byte-comparable across
        // two runs: the plan (route steps, octile units, honest seconds, the
        // minutes actually charged), the clock either side of the press, the
        // landing, the plate, and any refusal in its exact words.
        const TravelLineResult& probe = result.travelResult;
        summary << " | travel to=\"" << config.travelTo << "\""
                << " found=" << (probe.found ? "yes" : "no")
                << " route=" << probe.plan.routeSteps
                << " units=" << probe.plan.units
                << " walk=" << probe.plan.seconds << "s"
                << " charged=" << probe.plan.minutes << "min"
                << " clock=" << probe.clockFrom << "->" << probe.clockTo
                << " body=(" << probe.endX << "," << probe.endY << "," << probe.endBand
                << ")"
                << " moved=" << (probe.moved ? "yes" : "no")
                << " plate=\"" << probe.plate << "\""
                << " up=" << (probe.plateUp ? "yes" : "no")
                << " refusal=\"" << probe.plan.refusal << "\"";
    }
    if (config.trail) {
        const sim::Casebook& notes = shot.casebook();
        summary << " | trail read=" << result.trailRead << '/' << result.trailWalked
                << " leads=" << notes.known().size()
                << " cold=" << notes.coldCount()
                << " unreached=" << gTrailUnreached
                << " dread=" << notes.dread()
                << " closed=" << (notes.closed() ? "yes" : "no")
                << " flame=" << shot.legend().row(sim::LegendTrack::Flame).rung
                << " called=" << shot.legend().title()
                << " notes=" << (shot.casebookOpen() ? "open" : "shut");
    }
    if (config.burgle) {
        summary << " | burgle beats=" << result.burgleBeats << '/' << kBurgleBeats
                << " mask=" << gBurgleBeatMask
                << " lift=" << (shot.tavern().dialogue().crimes().tally(sim::Crime::Lift) > 0
                                    ? "tried"
                                    : "none")
                << " light=" << shot.tavern().lightOnPlayer()
                << " noise=" << shot.tavern().playerNoise()
                // WHETHER THE STEALTH BEAT PROVED ANYTHING, printed beside it.
                // `watchers=` is how many awake, upright bodies were in range
                // when beat 2 was judged; a `hidden` with `watchers=0` beside it
                // is a fact about the hour and not about being unseen, and the
                // S9 review had to read the source to work that out. Now it is
                // one word away from the claim.
                << " watchers=" << gBurgleWatchers
                << " " << (shot.hidden() ? "hidden" : "seen") << " "
                << " picking=" << (shot.picking() ? "yes" : "no")
                << " pins=" << (shot.picking() ? shot.lockpicking().pinsSet() : 0)
                << " nextprobes=" << gLockEndingProbes
                << " picks=" << shot.picks()
                << " locks open=" << shot.tavern().openedLocks()
                << " jammed=" << shot.tavern().jammedLocks()
                << " forced=" << shot.tavern().forcedLocks()
                << " cracked=" << shot.tavern().crackedBoxes()
                << " cracksmanship="
                << shot.tavern().dialogue().skills().level(sim::kThieverySkill)
                << " skyrunning="
                << shot.tavern().dialogue().skills().level(sim::kRoofSkill);
    }
    if (config.caseRun) {
        // COURIER CASE. The errand's own summary: beats and the mask (which
        // one dropped, not only how many), the live book's read/known, whether
        // the tenant is down and whether he is in hand, and where the case
        // stands -- so a short run says exactly what it proved.
        const sim::Casebook& book = shot.sheetBook();
        summary << " | case beats=" << result.caseBeats << '/' << kCaseBeats
                << " mask=" << gCaseBeatMask
                << " read=" << book.readCount() << '/' << book.known().size()
                << " dread=" << book.dread()
                << " tenant=" << (shot.tenantDown() ? "down" : "up")
                << " carry=" << (shot.sheetCarry() ? "yes" : "no")
                << " closed=" << (book.closed() ? "yes" : "no")
                << " live=" << (shot.sheetCaseLive() ? "yes" : "no")
                << " letters=" << shot.unlockedLetters().size();
    }
    if (config.evictionRun) {
        // EVICTION CASE. The errand's own summary, the courier segment's
        // twin: beats and the mask, the live book's read/known, whether the
        // door was knocked and the writ served, whether the book closed, and
        // -- the fact both paths are judged on -- what is in the player's
        // hands. `served=no weapon=fists closed=yes` is the disrupt path
        // proved; `served=yes weapon=armed closed=yes` is the participate
        // path proved.
        const sim::Casebook& book = shot.evictBook();
        summary << " | evict beats=" << result.evictBeats << '/' << kEvictBeats
                << " mask=" << gEvictBeatMask
                << " read=" << book.readCount() << '/' << book.known().size()
                << " dread=" << book.dread()
                << " knocked=" << (shot.evictEverKnocked() ? "yes" : "no")
                << " served=" << (shot.writServed() ? "yes" : "no")
                << " closed=" << (book.closed() ? "yes" : "no")
                << " live=" << (shot.evictCaseLive() ? "yes" : "no")
                << " weapon="
                << (shot.tavern().playerWeapon() == sim::Weapon::Fists ? "fists" : "armed")
                << " letters=" << shot.unlockedLetters().size();
    }
    if (config.watchHalt) {
        summary << " | watch-halt beats=" << result.watchHaltBeats << '/' << kWatchHaltBeats
                << " stance="
                << (shot.tavern().watchStance() == sim::Tavern::WatchStance::Closing
                        ? "closing"
                        : "idle")
                << " cause=" << sim::watchCauseName(shot.tavern().watchInterest())
                << " arrest="
                << (shot.tavern().lastArrest().happened
                        ? sim::watchCauseName(shot.tavern().lastArrest().cause)
                        : "no")
                << gWatchHaltNote << " row=\"" << shot.lastMessage() << '"';
    }
    if (config.voice) {
        // WHO SPOKE, OUT OF WHICH KEY, AND THE ROW ITSELF, beside the frame:
        // a capture that says only "a line is up" cannot tell a goodbye from
        // a witness, which is the whole claim being made. The reaction row
        // is printed too, for the `moved` ending.
        summary << " | voice end=" << config.voiceEnd << " beats=" << result.voiceBeats << '/'
                << voiceBeatsFor(config.voiceEnd)
                << " up=" << (shot.voice().up() ? "yes" : "no")
                << " channel=" << (result.voiceChannel.empty() ? "-" : result.voiceChannel)
                << " key=" << (result.voiceKey.empty() ? "-" : result.voiceKey)
                << " speaker=\"" << result.voiceSpeaker << "\""
                << " row=\"" << result.voiceRow << "\""
                << " spoken=" << shot.voice().linesSpoken()
                << " inview=" << (result.voiceSpeakerTenths < 0 ? "-" : (result.voiceSpeakerInView ? "yes" : "no"))
                << " off=" << (result.voiceSpeakerOffDeg < 0 ? std::string("-")
                                                             : std::to_string(result.voiceSpeakerOffDeg) + "deg")
                << " apart=" << (result.voiceSpeakerTenths < 0 ? std::string("-")
                                                              : std::to_string(result.voiceSpeakerTenths / 10) + "." +
                                                                    std::to_string(result.voiceSpeakerTenths % 10))
                << gWatchHaltNote
                << " alert=\"" << shot.alertSpeakerNow() << "\""
                << " reaction=\"" << shot.reactionLine() << "\""
                << " talking=" << (shot.talking() ? "yes" : "no");
    }
    if (config.kit) {
        summary << " | kit beats=" << result.kitBeats << '/' << kitBeatsFor(config.kitEnd)
                << gKitNote << " hand=" << gearHandLine(shot)
                << " dr=" << shot.tavern().wornDr()
                << " ground=" << shot.tavern().groundItems().size();
    }
    if (config.pack) {
        summary << " | pack beats=" << result.packBeats << '/' << packBeatsFor(config.packEnd)
                << gPackNote << " load=" << shot.tavern().loadDrams() << '/'
                << shot.tavern().loadBudget() << " hp=" << shot.tavern().playerHp()
                << " ground=" << shot.tavern().groundItems().size();
    }
    if (config.gear) {
        summary << " | gear beats=" << result.gearBeats << '/' << gearBeatsFor(config.gearEnd)
                << gGearNote << " hand=" << gearHandLine(shot)
                << " dr=" << shot.tavern().wornDr() << " load=" << shot.tavern().loadDrams()
                << '/' << shot.tavern().loadBudget() << " hour=" << shot.timeOfDay() / 3600
                << " worn=" << gearWornIds(shot);
        if (!gGearShort.empty()) {
            // A RUN THAT FELL SHORT SAYS WHICH BEAT, not only how many.
            summary << " short=" << gGearShort;
        }
        if (config.chargeSteps > 0) {
            // The wind-up AT THE SHUTTER -- the settle holds the button on,
            // so the frame's charge is longer than the flag's own steps.
            summary << " charge=" << shot.tavern().playerChargeSteps()
                    << (shot.tavern().playerChargeHard() ? "/hard" : "/light");
        }
    }
    if (config.court) {
        summary << " | court beats=" << result.courtBeats << '/' << courtBeatsFor(config.courtEnd)
                << " page=" << (shot.courtOpen() ? "up" : "down")
                << " plate=" << (shot.takenPlateUp() ? "up" : (shot.takenBeatUp() ? "beat" : "down"))
                << " hearing=" << (shot.tavern().hearingPending() ? "pending" : "none")
                << " executed=" << (shot.tavern().executed() ? "yes" : "no")
                << " rows=" << (shot.ropeRowsUp() ? "up" : "down")
                << " armed=" << (shot.courtPleaArmed() ? "yes" : (shot.ropeRowArmed() >= 0 ? "end-row" : "no"))
                << gCourtNote << " row=\""
                << shot.lastMessage() << '"';
    }
    if (config.nemesis) {
        const sim::Nemesis* worst = shot.tavern().nemesis().worst();
        summary << " | nemesis beats=" << result.nemesisBeats << '/'
                << (config.nemesisEnd == "death" ? kNemesisDeathBeats : kNemesisBeats)
                << " mask=" << gNemesisBeatMask;
        // WHO IS ON THE FRAME, named, so a capture cannot quietly photograph
        // the wrong docker. The first shipped attempt at the `talk` ending did
        // exactly that -- his stool and Wick Hempson's are one tile apart.
        if (shot.talking()) {
            summary << " talking to " << shot.tavern().dialogue().speaker().name;
        }
        if (worst != nullptr) {
            summary << " " << worst->who << " x" << worst->wins;
            if (!worst->title.empty()) {
                summary << " " << worst->title;
            }
            const sim::ChapterRaw* house =
                shot.tavern().nemesis().chapters().at(worst->chapter);
            if (house != nullptr) {
                summary << " of " << house->displayName << " (" << worst->members.size()
                        << " members, toll "
                        << shot.tavern().nemesis().tollPercent(worst->faction) << "%)";
            }
            if (worst->holdsGround()) {
                summary << " holds "
                        << shot.ward()
                               .raws()
                               .plots()[static_cast<std::size_t>(
                                   shot.ward().plots()[static_cast<std::size_t>(worst->plot)]
                                       .raw)]
                               .name;
            }
        }
    }
    if (config.roofs || config.skyrun) {
        const sim::DialogueDirector& talk = shot.tavern().dialogue();
        const std::int32_t roofs = talk.factions().indexOf("skyrunners");
        const std::int32_t watch = talk.factions().indexOf("watch");
        summary << " | roofs stages=" << result.skyrunStages << " rank="
                << talk.standings().rank(roofs) << ' ' << talk.standings().rankTitle(roofs)
                << " standing=" << talk.standings().standing(roofs)
                << " watch=" << talk.standings().standing(watch)
                << " climbs=" << talk.crimes().tally(sim::Crime::RoofRun)
                << " lifts=" << talk.crimes().tally(sim::Crime::Lift)
                << " cracks=" << talk.crimes().tally(sim::Crime::Burgle)
                << " leans=" << talk.crimes().tally(sim::Crime::Extort)
                << " fences=" << talk.crimes().tally(sim::Crime::Fence)
                << " runs=" << talk.crimes().tally(sim::Crime::Smuggle)
                << " heat=" << talk.crimes().heat()
                << " warrant=" << (talk.crimes().warrant() ? "yes" : "no")
                << " skyrunning=" << talk.skills().level(sim::kRoofSkill)
                // S6: and whether the ward took him for any of it. A scripted
                // line that fell short because a watchman crossed the room is a
                // very different failure from one that fell short because a
                // beat is broken, and the summary has to be able to tell them
                // apart.
                << " arrests=" << talk.crimes().arrests() << " sentence="
                << sim::sentenceName(talk.crimes().lastSentence());
    }
    if (config.contract) {
        const sim::DialogueDirector& talk = shot.tavern().dialogue();
        const sim::Stash& sack = talk.crimes().stash();
        summary << " | work beats=" << result.contractBeats << '/' << kContractBeats
                << " day=" << talk.contracts().day()
                << " open=" << talk.contracts().contracts().size()
                << " taken=" << talk.contracts().takenCount()
                << " paid=" << talk.contracts().paidCount()
                << " lost=" << talk.contracts().failedCount()
                << " earned=" << talk.contracts().coinEarned()
                << " scalps=" << sack.count(sim::Contraband::Scalp)
                << " load=" << sack.illicitWeight() << "dr"
                << " heat=" << talk.crimes().heat();
    }
    if (config.flame) {
        const sim::DialogueDirector& talk = shot.tavern().dialogue();
        const std::int32_t temple = talk.factions().indexOf("temple");
        summary << " | flame stages=" << result.flameStages << '/'
                << (talk.quests().find("flame-disciple") == nullptr
                        ? 0
                        : static_cast<int>(talk.quests().find("flame-disciple")->stages.size()))
                << " rank=" << talk.standings().rank(temple) << ' '
                << talk.standings().rankTitle(temple)
                << " standing=" << talk.standings().standing(temple)
                << " influence=" << talk.standings().influence(temple)
                << " known=" << talk.grimoire().size() << " forged="
                << talk.grimoire().craftedCount()
                << " linkcraft=" << talk.skills().level(sim::kCraftingSkill);
    }
    if (!config.rung.empty()) {
        // THE RUNG PLATE. The track, the rung either side of the line, and
        // THE WORDS ON THE PLATE -- a frame of a plate is a frame of words,
        // and the words are the claim: the head off legend.cpp's own tables,
        // the row out of legend_barks.json, whether the plate is genuinely
        // up at the shutter, and whether the word named a track at all.
        const RungLineResult& rung = result.rungResult;
        summary << " | rung=" << config.rung << ' ' << rung.from << "->" << rung.to
                << " row=\"" << rung.row << '"'
                << " head=\"" << rung.head << '"'
                << " plate=" << (rung.plateUp ? "up" : "down")
                << " found=" << (rung.found ? "yes" : "no")
                << " called=" << shot.legend().title() << " aim=\"" << rung.aim << '"'
                << " rose=" << (rung.rose ? "yes" : "no");
        if (!rung.reason.empty()) {
            summary << " reason=\"" << rung.reason << '"';
        }
    }
    // A SCRIPTED RUN THAT FELL SHORT SAYS SO, AND FAILS.
    //
    // S4's did neither: runFlameLine returned a stage count that runSmoke threw
    // away, and a run that landed ZERO of six stages photographed the wrong
    // person and exited 0. The S4 review found it. A capture tool that reports
    // success while photographing the wrong thing will mislabel a future
    // sprint's evidence, so this is a hard failure and not a warning.
    // THE PULL PACK: what the compass read at the shutter, so a run's own
    // summary says which door the street was pointing at.
    if (!result.pullLineAtCapture.empty()) {
        summary << " | compass \"" << result.pullLineAtCapture << "\"";
    }
    if (result.scriptFellShort()) {
        summary << " | WARNING: scripted run landed " << result.scriptedLanded << " of "
                << result.scriptedWanted << " beats";
    }
    summary << roundtripNote;
    {
        std::string firstOverlap;
        const int overlaps = textAudit.overlaps(&firstOverlap);
        result.textRuns = static_cast<int>(textAudit.runs.size());
        result.textCuts = static_cast<int>(textAudit.cuts.size());
        result.textDropped = textAudit.droppedRows;
        result.textOffFrame = textAudit.offFrame;
        result.textOverlaps = overlaps;
        result.textBorderHits = textAudit.borderHits(&result.textFirstBorderHit);
        result.textLayoutHits = textAudit.layoutHits(&result.textFirstLayoutHit);
        result.textLayoutLog = textAudit.hitLog;
        {
            std::map<int, int> heights;
            for (const TextProbe::Run& run : textAudit.runs) {
                ++heights[run.y1 - run.y0];
            }
            int most = 0;
            for (const auto& [height, count] : heights) {
                if (count >= most) {
                    most = count;
                    result.textCommonHeight = height;
                }
            }
        }
        result.textFirstCut = textAudit.cuts.empty() ? std::string() : textAudit.cuts.front();
        result.textFirstOverlap = firstOverlap;
        result.textFirstOffFrame = textAudit.firstOffFrame;
        summary << " | text runs=" << textAudit.runs.size() << " cut=" << textAudit.cuts.size() << " dropped=" << textAudit.droppedRows
                << " off=" << textAudit.offFrame << " overlap=" << overlaps
                << " rail=" << result.textBorderHits << " layout=" << result.textLayoutHits;
        for (std::size_t i = 0; i < textAudit.cuts.size() && i < 4; ++i) {
            summary << " cut\"" << textAudit.cuts[i] << '"';
        }
        if (overlaps > 0) {
            summary << " first " << firstOverlap;
        }
        if (textAudit.offFrame > 0) {
            summary << " off " << textAudit.firstOffFrame;
        }
        if (result.textBorderHits > 0) {
            summary << " rail " << result.textFirstBorderHit;
        }
        if (result.textLayoutHits > 0) {
            summary << " layout " << result.textFirstLayoutHit;
        }
    }
    result.summary = summary.str();

    // UI-EA (LANE HUD): THE CORNER STAMP IS GONE, from captures too. The
    // spec's row table deletes "GRANADAD 0.10.0" from every frame -- the
    // version rides the pause/keys title rule instead (dialogueView already
    // prints it in the CONTROLS epithet, and the pause title carries it under
    // the PAGES lane), which is where a player actually goes to ask what
    // build this is. The census transcribes captures, so the two words had to
    // leave the capture path as well as the HUD; provenance lives in the PNG
    // filenames, the ship notes and the F1 page, not in the sky. config.stamp
    // is kept as an accepted no-op so every existing caller and capture
    // script still parses.
    (void)config.stamp;

    result.ok = !result.scriptFellShort();
    if (!config.screenshot.empty()) {
        // The PNG is still written. A frame of a run that fell short is
        // evidence OF the shortfall, and deleting it would make the failure
        // harder to diagnose rather than easier -- but ok stays false.
        if (config.shutter) {
            // 3D BUILD: the client's shutter composites this frame through
            // the raylib backend and writes what the window shows.
            result.ok = config.shutter(shot, frame) && result.ok;
        } else {
            const Framebuffer output =
                config.captureScale > 1 ? upscaleNearest(frame, config.captureScale) : frame;
            result.ok = writePng(output, config.screenshot) && result.ok;
        }
    }
    // PHASE 15+ (LANE P): the timed live hold behind --perf-log, after the
    // shutter, on the session the line left standing.
    if (config.perfHold) {
        result.ok = config.perfHold(shot) && result.ok;
    }
    return result;
}

// ---------------------------------------------------------------------------
// CASE WATCH -- the drive, recorded
// ---------------------------------------------------------------------------

WatchFingerprint watchFingerprintOf(const Session& session) {
    WatchFingerprint print;
    print.timeOfDay = session.timeOfDay();
    print.elapsedSeconds = session.elapsedSeconds();
    print.tileX = session.body().tileX();
    print.tileY = session.body().tileY();
    print.band = session.body().band();
    print.yaw = session.body().yaw();
    const sim::Casebook& book = session.sheetBook();
    print.read = book.readCount();
    print.known = static_cast<std::int32_t>(book.known().size());
    print.dread = book.dread();
    print.letters = static_cast<std::int32_t>(session.unlockedLetters().size());
    print.closed = book.closed();
    print.live = session.sheetCaseLive();
    print.carry = session.sheetCarry();
    print.tenantDown = session.tenantDown();
    return print;
}

CaseWatchDrive recordCaseDrive(const SmokeRunConfig& config) {
    CaseWatchDrive drive;
    // THE SAME SESSION runSmoke BUILDS for --case: same config, and the same
    // scripted hour unless the caller named one -- a tape recorded against a
    // different ward would be a tape of a different errand.
    SessionConfig started = config.session;
    if (!started.timeOfDayGiven) {
        const int hour = scriptedStartHour(config);
        if (hour >= 0) {
            started.timeOfDay = hour * 3600;
        }
    }
    if (config.spell) {
        // Hold passer-by street barks off --spell frames so they never stack
        // over the spell alert bar (same showcase polish as --gear).
        started.holdVoiceBand = true;
    }
    if (config.dialoguePage || config.journal) {
        started.holdVoiceBand = true;
    }
    Session session(started);
    session.setWatchRecorder(&drive.ops);
    drive.beats = static_cast<std::int32_t>(runCaseLine(session, config.caseEnd));
    session.setWatchRecorder(nullptr);
    drive.mask = gCaseBeatMask;
    // A short ending owes only the beats up to its shutter -- runSmoke's own
    // rule, restated here so the watch's end line says X/owed and not X/8.
    drive.beatsWanted = config.caseEnd == "sheet"   ? 2
                        : config.caseEnd == "gull"  ? 3
                        : config.caseEnd == "night" ? 5
                        : config.caseEnd == "down"  ? 6
                                                    : kCaseBeats;
    for (const WatchOp& op : drive.ops) {
        if (op.kind == WatchOpKind::Step) {
            ++drive.stepCount;
        }
    }
    drive.end = watchFingerprintOf(session);
    return drive;
}

}  // namespace granadad::render
