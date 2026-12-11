#pragma once

// PHASE 15+ FEEL. THE DUEL FOR A HUMAN, and the first rats.
//
// The round-4 player walked away from the Thin Fellow: framed half off the
// right edge, a tell you had to read frame-perfect, and nothing on screen
// saying what the fight even was. This is the render half of the fix -- the
// sim half is OutfallDungeon's answer window (DungeonFoe::openIn).
//
//   - A RING ON THE RETICLE: red while somebody in reach is winding up (GUARD
//     now), gold while one is open (SWING now). Read off the dungeon's own
//     tells, so it can't say something the fight isn't doing.
//   - THE LESSON, ONCE: the first time the Thin Fellow winds up the fight
//     holds still and the plate says GUARD; the first catch holds it again
//     and says SWING. Then it never speaks again.
//   - AN AMBER EDGE for a rat gathering to bite where the eye can't see it
//     (under the frame, beside you, behind), with a squeak for the ear.
//
// Session owns a DuelFeel (state, stepped with the world) and composes a
// DuelCue for the frame; drawHud draws the cue. Nothing here is hashed.

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace granadad::render {

class Framebuffer;

/// What the frame draws. Views into the Session's own strings.
struct DuelCue {
    /// 0 none, 1 a blow coming (guard), 2 he's open (swing).
    int ring = 0;
    /// The ring's brightness, 0..1 (it pulses).
    float ringPulse = 0.0F;
    /// The catch: a white flash on the ring, 0..1.
    float clash = 0.0F;
    std::string_view teachHead;
    std::string_view teachBody;
    float teachFade = 0.0F;
    /// The rat's edge: 0 under the frame, 1 right, 2 behind, 3 left; -1 none.
    int warnSide = -1;
    float warnFade = 0.0F;
};

/// Draws the ring, the lesson's plate and the rat's edge. A default cue draws
/// nothing.
void drawDuelCue(Framebuffer& target, const DuelCue& cue);

/// How long the lesson holds the fight still at most (3 s), waiting on the
/// guard or the answer.
inline constexpr int kDuelTeachHoldSteps = 180;
/// How long the plate lingers once the lesson's done.
inline constexpr int kDuelTeachShowSteps = 150;
/// The catch's flash.
inline constexpr int kDuelClashSteps = 18;
/// The rat's edge.
inline constexpr int kDuelWarnSteps = 36;
/// The turn toward him when the duel starts.
inline constexpr int kDuelTurnSteps = 20;

/// The Session's half: stepped with the world, never hashed.
struct DuelFeel {
    /// 0 not yet, 1 asked for the guard, 2 asked for the answer, 3 taught.
    int teachStage = 0;
    /// Steps the foes are still held for the lesson.
    int teachHold = 0;
    /// Whether the guard's hold has been spent (it's given once).
    bool guardHoldSpent = false;
    bool strikeHoldSpent = false;
    /// Steps the plate has left after the lesson closed.
    int teachShow = 0;
    float teachFade = 0.0F;
    std::string teachHead;
    std::string teachBody;
    int clashSteps = 0;
    int warnSide = -1;
    int warnSteps = 0;
    int squeakGap = 0;
    int turnSteps = 0;
    bool fightingWas = false;
    std::int64_t ringClock = 0;
    /// Each foe's tell last step (sim::FoeTell as a byte), for the edges.
    std::vector<std::uint8_t> lastTell;

    void reset() { *this = DuelFeel{}; }
};

}  // namespace granadad::render
