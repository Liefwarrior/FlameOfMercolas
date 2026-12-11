#pragma once

// WHAT THE SAVE BROWSER READS -- PHASE 15+ (Lane F).
//
// Two optional sections a save carries beside the game itself, and nothing
// in either one is ever read back INTO the game except the dial:
//
//   FRNT  who you are and how long you've been at it: the name the creation
//         screen took, the calling, the Legend rank, real play time, and the
//         difficulty dial (the dial rides here too so a save carries it; a
//         load puts it back on the Tavern, where it is hashed when it isn't 0)
//   THMB  a small picture of the street at the moment you saved -- the 3D
//         frame under the HUD, read back once through render3d/rl/capture.cpp
//         (the one file allowed to), shrunk on the CPU, kept as raw RGB
//
// A save from before Phase 15+ has neither: the browser lists it with the
// header it always had and a plain placeholder where the picture would be.
// Neither section is in the hash, and SESS stays version 1.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "granadad/sim/savefile.hpp"

namespace granadad::render {

/// The section tags.
inline constexpr const char* kFrontFactsTag = "FRNT";
inline constexpr const char* kThumbTag = "THMB";

/// The thumbnail's size on disk: a sixteen-by-nine card, 320 x 180 RGB
/// (172,800 bytes a save). Shown as stored at 1080p, halved below it.
inline constexpr int kThumbWidth = 320;
inline constexpr int kThumbHeight = 180;

struct SaveFacts {
    std::string name;
    std::string calling;
    /// The Legend title at save time ("CUTPURSE"), or empty for none yet.
    std::string rank;
    /// Real seconds of play: steps taken / 60. Never in the hash.
    std::uint64_t playSeconds = 0;
    /// -100..+100, 0 the game as tuned.
    std::int32_t difficulty = 0;
};

struct SaveThumb {
    int width = 0;
    int height = 0;
    /// width * height * 3, top row first.
    std::vector<std::uint8_t> rgb;
    [[nodiscard]] bool empty() const noexcept { return width <= 0 || height <= 0 || rgb.empty(); }
};

[[nodiscard]] std::vector<std::uint8_t> encodeSaveFacts(const SaveFacts& facts);
[[nodiscard]] std::optional<SaveFacts> decodeSaveFacts(std::span<const std::uint8_t> bytes);
[[nodiscard]] std::vector<std::uint8_t> encodeSaveThumb(const SaveThumb& thumb);
[[nodiscard]] std::optional<SaveThumb> decodeSaveThumb(std::span<const std::uint8_t> bytes);

/// Both, off a decoded file. Missing or malformed reads as nullopt -- the
/// browser's placeholder, never a refusal: the game in the file is fine.
[[nodiscard]] std::optional<SaveFacts> saveFactsOf(const sim::SaveDecodeResult& file);
[[nodiscard]] std::optional<SaveThumb> saveThumbOf(const sim::SaveDecodeResult& file);

/// "4H 12M", "38M", "UNDER A MINUTE".
[[nodiscard]] std::string playTimeWords(std::uint64_t seconds);
/// "4H 12M", "38M", "0M" -- the browser column's own, never a sentence.
[[nodiscard]] std::string playTimeShort(std::uint64_t seconds);
/// "2 DEC 21:40" -- realDateWords without the year, for a row. "--" for 0.
[[nodiscard]] std::string realDateShort(std::uint64_t secondsSince1970);

}  // namespace granadad::render
