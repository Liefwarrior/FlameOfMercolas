#pragma once

// THE SOUND MAP -- which files every SoundId speaks, as DATA.
//
// content/raws/audio/sound_map.json names, per event (a SoundId by its enum
// name), an ordered list of TIERS. A tier is one root (a key in the map's own
// "roots" table: the committed Little Robot pack, the gitignored Kenney and
// LOT trees, or anything a new pack adds) and the files under it. The bank
// takes the FIRST tier with any file that loads, so a licensed tree that a
// fresh checkout lacks simply falls through to the next tier, and an event
// whose every tier is missing (or that lists none) is silent -- never a crash.
//
// Per event the map also carries the play tuning: a gain, a random volume
// range and a random pitch range (small variation keeps repeats natural), and
// "with": other events fired alongside it.
//
// A new pack drops in by editing the map (or swapping files in a folder) --
// no rebuild. The client re-reads it on a background thread when it changes
// (AudioEngine::watchSoundMap), so the swap happens while the game runs.
//
// CLIENT-SIDE ONLY, like everything under granadad/audio/: nothing here may
// reach the sim, and the twin hashes cannot see it.

#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "granadad/audio/sound_ids.hpp"

namespace granadad::audio {

/// Where the map lives, relative to contentDir().
inline constexpr std::string_view kSoundMapRel = "raws/audio/sound_map.json";

/// How one event is played. The defaults are the identity: a bank with no map
/// (synthetic(), empty(), the compiled fallback) plays exactly as it always did.
struct EventTuning {
    float gain = 1.0F;     ///< multiplies the call site's gain
    float volumeLo = 1.0F;  ///< random gain multiplier, uniform in [lo, hi]
    float volumeHi = 1.0F;
    float pitchLo = 1.0F;   ///< random pitch multiplier, uniform in [lo, hi]
    float pitchHi = 1.0F;
    std::vector<SoundId> with;  ///< fired alongside, one level deep

    [[nodiscard]] bool identity() const noexcept {
        return gain == 1.0F && volumeLo == 1.0F && volumeHi == 1.0F && pitchLo == 1.0F &&
               pitchHi == 1.0F && with.empty();
    }
};

struct SoundMapFile {
    std::string rel;     ///< relative to the tier's root
    float gainDb = 0.0F;  ///< baked into the PCM at load
};

struct SoundMapTier {
    std::string root;  ///< a key into SoundMap::roots
    std::vector<SoundMapFile> files;
};

struct SoundMapEvent {
    bool present = false;  ///< false: the map does not name this id at all
    EventTuning tuning;
    std::vector<SoundMapTier> tiers;  ///< empty + present = silent on purpose
};

struct SoundMap {
    /// root key -> directory relative to contentDir(), in file order.
    std::vector<std::pair<std::string, std::string>> roots;
    std::array<SoundMapEvent, kSoundIdCount> events{};

    /// The directory a root key names; nullopt for an unknown key.
    [[nodiscard]] std::optional<std::string> rootDir(std::string_view key) const;
};

/// The enum's own spelling ("UiTick", "FootstepWet"...). Every id has one;
/// the test suite round-trips the whole vocabulary.
[[nodiscard]] std::string_view soundIdName(SoundId id) noexcept;
[[nodiscard]] std::optional<SoundId> soundIdFromName(std::string_view name) noexcept;

/// Parses the map's JSON text. nullopt (with `error` filled when given) on
/// malformed JSON, an unknown event name, an unknown root key, or a bad
/// range. Never throws.
[[nodiscard]] std::optional<SoundMap> parseSoundMap(std::string_view json,
                                                    std::string* error = nullptr);

/// Reads and parses contentDir/kSoundMapRel. nullopt when absent (error
/// says so) or malformed.
[[nodiscard]] std::optional<SoundMap> readSoundMap(const std::filesystem::path& contentDir,
                                                   std::string* error = nullptr);

}  // namespace granadad::audio
