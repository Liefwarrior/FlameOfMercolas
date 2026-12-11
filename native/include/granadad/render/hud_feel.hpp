#pragma once

// PHASE 15+ LANE H: THE OBLIVION-FEEL HUD, Session's half.
//
// hud.hpp is the drawing; this is the memory the drawing needs and a frame
// cannot hold -- where the health bar stood a beat ago (the catch-up trail),
// how long the ward has been calm (the vitals' fade), how long an effect was
// laid for (its ring), which places the compass ticks and in what state.
// Render state, every byte of it: nothing here is read by the simulation,
// nothing is hashed, nothing is saved, and the twin baselines cannot move.
//
// The pure rules live here too, as free functions, so a test can prove them
// without standing up a Session.

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "granadad/render/anim.hpp"
#include "granadad/render/hud.hpp"

namespace granadad::render {

/// How long a blow's pale trail stands still before it starts to drain: a
/// beat, not a pause (0.6 s at 60 steps a second).
inline constexpr int kTrailHoldSteps = 36;
/// How long a heal stands before the bar climbs to meet it.
inline constexpr int kFillHoldSteps = 6;
/// How long the ward must be calm, both pools full, before the vitals sleep.
/// The earned-text law's own wake (kHudWakeSteps' 2.5 s) and a breath more,
/// so a bar never fades in the same instant a row beside it does.
inline constexpr int kVitalsCalmSteps = 180;

/// THE VITALS' MEMORY. Stepped once a step (stepVitals), read every frame.
struct VitalsFeel {
    bool seeded = false;
    int lastHp = 0;
    int lastWind = 0;
    /// The pale trail's top, in hit points; -1 when no trail is standing.
    int trailHp = -1;
    int trailHold = 0;
    /// The heal's solid edge, in hit points; -1 when no heal is arriving.
    int fillHp = -1;
    int fillHold = 0;
    /// Steps the ward has been calm (both pools full, hands down, no fight).
    int calmSteps = 0;
    /// The vitals' own ease: up fast (a bar must be there the instant a blow
    /// lands), down slow (sleeping is not news).
    EasedToggle anim{6, 45};
};

/// One step of the vitals. `alert` is anything that must keep the bars up
/// whatever the pools say (a fight, the hands up). `autoFade` false keeps
/// them up always -- the option, for a player who wants the bars pinned.
void stepVitals(VitalsFeel& feel, int hp, int hpMax, int wind, int windMax, bool alert,
                bool autoFade) noexcept;

/// THE EFFECT RING'S MEMORY: an effect's length is not stored anywhere in
/// the sim (only when it lapses), so the ring's whole is the most seconds
/// this hold has ever had left -- which is its length from the step it was
/// laid, and its new length the step a recast refreshes it.
struct EffectFeel {
    std::string id;
    std::string name;
    std::string monogram;
    std::int64_t most = 0;
    float remaining = 1.0F;
};

/// Folds this step's seconds-left into the ring. A new id (or a refresh that
/// put more time on it) restarts the whole.
void stepEffect(EffectFeel& feel, std::string_view id, std::int64_t secondsLeft) noexcept;

/// The two letters a ledger would write for an effect: the first letter of
/// each of its first two words that are not a small word (THE, OF, A, AN, TO,
/// AND), uppercase. "SET THE SHOULDERS" -> "SS", "STEADY THE HAND" -> "SH",
/// "WARMTH" -> "WA". Empty in, empty out.
[[nodiscard]] std::string effectMonogram(std::string_view name);

/// THE RETICLE IN THE GAME'S OWN WORDS. The verb the crosshair SHOWS for the
/// verb interactTarget() resolved -- display only; the press and every test of
/// interactPrompt() still see the resolver's word. PICKPOCKET is LIFT (the
/// sim's own name for the act: Tavern::lift, kLiftReachQ8), PICK LOCK is PICK
/// THE LOCK, and a quiet take that is a crime is a LIFT too. Anything else is
/// itself.
[[nodiscard]] std::string_view displayVerb(std::string_view verb, bool crime) noexcept;

/// Whether the act on the crosshair is a crime: taking THEIRS (the Owned
/// kind), a lift, or a stranger's box (`strangersBox`: the strongbox of a
/// room that is not the one rented).
[[nodiscard]] bool aimIsCrime(std::string_view verb, int kind, bool strangersBox) noexcept;

/// Session's whole Lane H memory, one member.
/// Which way a blow came from, relative to the eye. The sim says where the
/// blow came from; the HUD only lights that edge.
enum class HitSide : std::int8_t { Ahead = 0, Right = 1, Behind = 2, Left = 3 };

/// ROUND 3: how far off the eye's line a person may stand and still be
/// named on the reticle -- twenty-four degrees either side, about the inner
/// third of the frame at the game's field of view. Read where the aimed
/// target is resolved (Session::resolveInteract), so the reticle and the key
/// share it.
inline constexpr std::int32_t kAimConeBam = 24 * 65536 / 360;

/// How long the edge glows, in steps (a third of a second up, then gone).
inline constexpr int kHitFlashSteps = 24;

struct HudFeel {
    VitalsFeel vitals;
    /// The hit-direction flash: the edge and the steps left on it.
    int hitSide = -1;
    int hitSteps = 0;
    /// The weapon plate's words, rebuilt only when the hand changes.
    std::string weaponName;
    std::string weaponNote;
    std::string linkName;
    float linkCooling = 0.0F;
    std::int64_t linkCoolMost = 0;
    /// What the plate was last built from, so it is rebuilt on a change only.
    const void* plateItem = nullptr;
    int plateWeapon = -1;
    int plateLo = -1;
    int plateHi = -1;
    std::string plateSpellId;
    std::array<EffectFeel, 4> effects{};
    /// The compass ticks, rebuilt when the body crosses a tile (or the books
    /// move), copied into the frame's HudState by value -- no allocation.
    std::array<HudState::CompassTick, HudState::kCompassTickMax> ticks{};
    int tickCount = 0;
    std::int32_t tickTileX = INT32_MIN;
    std::int32_t tickTileY = INT32_MIN;
    int tickAge = 0;
    /// The reticle's extras for the target interactTarget() named this step.
    bool aimCrime = false;
    int aimAttitude = -1;
    std::string aimVerb;
    std::string aimNote;
    bool aimNoteOverride = false;
    /// The person the verb would reach is not in front of the reticle.
    bool aimOffAxis = false;
};

}  // namespace granadad::render
