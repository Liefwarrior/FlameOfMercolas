#pragma once

// PHASE 15 -- THE VOLUME SLIDERS, AS BUS GAINS.
//
// The OPTIONS page has three volume rows (VOLUME, EFFECTS, MUSIC), each a
// whole step 0..10, kept in the controls file (render::ControlSettings). This
// is the one place a step turns into a mixer gain, and the one place that
// says which bus answers to which row:
//
//   VOLUME   -> Master, which scales everything
//   MUSIC    -> Music, the MusicDirector's loops and nothing else
//   EFFECTS  -> every other bus: the beds, footsteps, UI, the world and the
//               fights. Combat keeps its resting trim under it (the Malbers
//               impacts are hot masters), so EFFECTS at 10 is exactly the
//               mix the engine has always made.
//
// SQUARED, not linear. Loudness doesn't track amplitude, and a straight line
// puts all the useful range in the top three steps -- 5 on a linear slider
// still sounds nearly full. step^2 / 100 gives 5 a quarter of the amplitude
// (about -12 dB), which is roughly where an ear puts "half as loud".
//
// Header only and audio-side only, like the rest of granadad/audio: floats
// are fine here, nothing in it ever reaches the sim.

#include <algorithm>
#include <cstdint>

#include "granadad/audio/sound_ids.hpp"

namespace granadad::audio {

/// The top of every volume row. render::kMaxVolumeStep says the same and
/// session.cpp holds the two together with a static_assert.
inline constexpr std::int32_t kVolumeSteps = 10;

/// The Combat bus's resting gain -- under unity because the impact masters
/// are hot. The engine sets it at birth and the EFFECTS row scales it.
inline constexpr float kCombatRestGain = 0.85F;

/// A volume step as a linear gain: 0 is silence, kVolumeSteps is unity,
/// squared in between. Out-of-range steps clamp.
[[nodiscard]] inline float volumeStepGain(std::int32_t step) noexcept {
    const std::int32_t s = std::clamp(step, std::int32_t{0}, kVolumeSteps);
    return static_cast<float>(s * s) / static_cast<float>(kVolumeSteps * kVolumeSteps);
}

/// The gain one bus gets for the three rows. See the table at the top.
[[nodiscard]] inline float settingsBusGain(Bus bus, std::int32_t master, std::int32_t effects,
                                           std::int32_t music) noexcept {
    switch (bus) {
        case Bus::Master:
            return volumeStepGain(master);
        case Bus::Music:
            return volumeStepGain(music);
        case Bus::Combat:
            return kCombatRestGain * volumeStepGain(effects);
        case Bus::Ambient:
        case Bus::Footsteps:
        case Bus::Ui:
        case Bus::World:
            return volumeStepGain(effects);
    }
    return 1.0F;
}

}  // namespace granadad::audio
