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
// legs (walkBodyTo below) -- nothing is placed. What it still sets is said
// where it's set: the sheet topped up before each leg.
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
struct WalkTile {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t band = 0;
};
[[nodiscard]] bool walkBodyTo(Session& session, std::int32_t x, std::int32_t y,
                              std::int32_t band, std::int32_t reach = 0,
                              std::string* note = nullptr,
                              std::vector<WalkTile>* trace = nullptr);

[[nodiscard]] PlaythroughResult runPlaythroughLine(const SessionConfig& baseConfig,
                                                   const PlaythroughShutter& onBeat = {});

}  // namespace granadad::render
