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

[[nodiscard]] PlaythroughResult runPlaythroughLine(const SessionConfig& baseConfig,
                                                   const PlaythroughShutter& onBeat = {});

}  // namespace granadad::render
