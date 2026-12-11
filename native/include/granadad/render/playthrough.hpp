#pragma once

// PHASE 15 (Lane C) -- SCRIPTED FULL PLAYTHROUGH (`--playthrough[=DIR]`).
//
// Plays a single character through the entire vertical slice end to end:
//   creation -> exploring & talking -> trading & equipping -> fighting,
//   casting & resting -> saving to disk & reloading into a fresh Session
//   (asserting identical simHash) -> reopening the outfall -> nine-room
//   Outfall Dungeon (Thin Fellow -> sleeve_knife -> Tam Sedge's skin,
//   Merle -> ring_of_illusion + Watchman guise) -> Epilogue -> Credits ->
//   Continue in the district.
//
// PHASE 15 F1: it WALKS. The trail is walked lead to lead, the quay to the
// grate, and the dungeon from the Grate Arm to Merle's lift on the body's own
// legs (walkBodyTo below) -- nothing is placed. PHASE 15 G3: and nothing's
// topped up -- the fights below are fought on the MC's own sheet (duelFoe,
// clearOldStone, fightBoss), mending only at the dungeon's own rest spots.
//
// Each beat invokes an optional shutter callback so `granadad --playthrough=DIR`
// photographs every beat through the real 3D backend while headless tests run
// the exact same driver with no window.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/render/creation.hpp"
#include "granadad/render/session.hpp"

namespace granadad::render {

struct PlaythroughBeat {
    std::string name;
    bool ok = false;
    std::string detail;
};

struct PlaythroughResult {
    bool ok = false;
    std::uint64_t hashBeforeReload = 0;
    std::uint64_t hashAfterReload = 0;
    std::size_t saveBytes = 0;
    std::vector<PlaythroughBeat> beats;
    std::string summary;
};

using PlaythroughShutter = std::function<bool(const Session&, std::string_view beatName)>;

/// PHASE 15 F1. THE BODY WALKS THERE. Routes the REAL player body on foot to
/// within `reach` tiles (Manhattan, same band) of (x, y, band): a breadth-first
/// search over the walking rule (TileQuery::stepBand) plus the flights of
/// stairs, then drives it with ordinary movement steps -- jogging legs with
/// their own momentum, turned through MoveInput::yawDelta the way a mouse
/// turns them -- and takes every stair with the use key, the way the prompt
/// says. Never places the body. False when there's no route or the legs got
/// stuck on the way; `note` says where. `trace`, when given, gets the body's
/// tile after every step it took, so a test can prove nothing ever jumped.
/// `everyStep`, when given, runs after every step the legs take (R3: the
/// duel's eyes keep looking while the body walks).
struct WalkTile {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t band = 0;
};
[[nodiscard]] bool walkBodyTo(Session& session, std::int32_t x, std::int32_t y,
                              std::int32_t band, std::int32_t reach = 0,
                              std::string* note = nullptr,
                              std::vector<WalkTile>* trace = nullptr,
                              const std::function<void()>& everyStep = {});

/// PHASE 15 G3. A FIGHT PLAYED, NOT TOPPED UP. Fights dungeon foe `foe` the
/// way a careful player does, with the real verbs on the real sheet: lets a
/// foe who's coming come to you, faces him, taps while he's got his guard up,
/// holds the guard through his wind-up, and on the Thin Fellow opens Gabri's
/// ember when the crosshair says he's open. Stops when he's down (or, the
/// Thin Fellow, gone through the gap), or the MC's down to `fallBackHp`, or
/// the MC was put down. Nothing is set on either sheet.
///
/// R3: IT ONLY READS WHAT A PLAYER SEES. The foe's tell (OutfallDungeon::
/// tellOf, the pose the renderer draws), where he stands, and the crosshair's
/// note -- all a quarter second late (15 steps), and the body turns at most a
/// full turn a second through MoveInput's yawDelta. Never his swing clock.
struct DuelOutcome {
    bool won = false;
    bool putDown = false;
    std::int32_t hpLost = 0;
    std::int32_t swings = 0;
    std::int32_t guards = 0;
    std::string note;
};
[[nodiscard]] DuelOutcome duelFoe(Session& session, std::size_t foe, std::int32_t fallBackHp,
                                  std::vector<WalkTile>* trace = nullptr);
/// G3: walks to the crew's bedroll (level 1, `bedroll`) or the Parlour's
/// basin and lies up with the use key. True when the MC got up whole.
[[nodiscard]] bool restBelowAt(Session& session, bool bedroll, std::string* note = nullptr,
                               std::vector<WalkTile>* trace = nullptr);
/// G3: THE OLD STONE, CROSSED THE WAY IT'S LAID OUT TO BE. From the foot of
/// the stair: draw the door-keeper to the stair end and fight him alone, mend
/// at the bedroll if it cost, then creep up crouched behind the two at the
/// glowstone and take them one at a time from behind. True when all three
/// knives are down and the MC is standing.
[[nodiscard]] bool clearOldStone(Session& session, std::string* note = nullptr,
                                 std::vector<WalkTile>* trace = nullptr);
/// G3: from wherever on level 2, mend if hurt, then the Thin Fellow's duel
/// to the ember (`tf`) or Merle's to the floor, falling back to mend and
/// coming again as a careful player does. True when the boss is settled.
[[nodiscard]] bool fightBoss(Session& session, bool tf, std::string* note = nullptr,
                             std::vector<WalkTile>* trace = nullptr);

// --- R3: the first hour's beats, through the paths a player presses -----------

/// R3. client/main.cpp's run_client applies a confirmed CreationResult to the
/// new Session in two blocks (#84: the fixed or point-bought sheet and its
/// attributes; #92: the biography's effects). This is those two blocks, for
/// the playthrough and the suite; run_client should call it too.
void applyCreationResult(Session& session, const CreationResult& chosen);
/// R3 BEAT 01. The creation screen pressed through: DOWN the origin cards to
/// `origin` ("devin" or "hesk"), ENTER, END onto BEGIN, ENTER. True with
/// `out` the flow's own confirmed result.
[[nodiscard]] bool pressThroughCreation(const std::filesystem::path& contentDir,
                                        std::string_view origin, CreationResult& out,
                                        std::string* note = nullptr);
/// R3 BEAT 03. BOUGHT, NOT GRANTED: walks the body on foot to `keeperNotable`
/// at his counter, opens the talk with the use key, SEE THE WARES, the row,
/// ENTER on the trade page. `bought` is the same four-way check the --shop
/// line makes: kit +1, shelf -1, purse -price, the keeper's +price. Nothing is
/// put in the purse first. Short of his price, it haggles (H, name a number,
/// ENTER -- what the purse can spare, holding back `keepBack` for the night's
/// bed, then the whole purse on the last round), then pawns something carried;
/// a purse that still can't pay is a failure, said in `note`.
[[nodiscard]] ShopLineResult buyAtCounter(Session& session, std::string_view keeperNotable,
                                          std::string_view counterId, std::string_view itemId,
                                          std::string* note = nullptr,
                                          std::int32_t keepBack = 0);
/// R3 BEAT 04: what the fight, the link and the rest actually did.
struct SurfaceHourResult {
    /// The worn blade on a rat on the Gull's skirting: a blow that landed.
    bool swingLanded = false;
    std::int32_t swings = 0;
    std::string swingLine;
    /// Knit the Skin opened: the cooldown ran, the wind was spent, no slip.
    bool cast = false;
    std::int32_t casts = 0;
    std::string castLine;
    /// Master Venn let a room, and the night in its bed passed the clock
    /// through the sleep page and mended the sheet.
    bool rented = false;
    std::string rentLine;
    bool rested = false;
    std::int32_t hpBeforeRest = 0;
    std::string restLine;
    std::string note;
};
/// R3 BEAT 04. A rat on the Gull's floor and the worn blade on it, the
/// equipped link cast with the key, a room let from Master Venn and two hours
/// in its bed through the sleep page. Every step a Session verb.
[[nodiscard]] SurfaceHourResult playFightCastRest(Session& session);

[[nodiscard]] PlaythroughResult runPlaythroughLine(const SessionConfig& baseConfig,
                                                   const PlaythroughShutter& onBeat = {});

}  // namespace granadad::render
