// PHASE 15+ FEEL. THE DUEL FOR A HUMAN, AND THE FIRST RATS -- the Session's
// half of render/duel_feel.hpp. Mostly presentation and pacing (the ring, the
// lesson plate, the rat's edge), but not all of it stays out of the sim:
//   - a caught blow calls OutfallDungeon::openFoe, which writes the foe's
//     openIn -- dungeon state that's hashed and saved (OD v5)
//   - the aim assist and the start-of-fight centring set the body's yaw
//     (only with SessionConfig::duelFeel on, which the twins never set)
// Nothing in the twins reaches any of it: the dungeon only steps under the
// ward, and the tavern and population baselines never enter the Outfall.

#include "session_internal.hpp"

#include "granadad/audio/audio_engine.hpp"
#include "granadad/render/pull.hpp"
#include "granadad/sim/difficulty.hpp"

namespace granadad::render {

namespace {

/// The signed shortest turn from `from` to `to`, in BAM.
[[nodiscard]] std::int32_t turnBetween(std::int32_t from, std::int32_t to) noexcept {
    std::int32_t d = (to - from) & (sim::kTurnFull - 1);
    if (d >= sim::kTurnHalf) {
        d -= sim::kTurnFull;
    }
    return d;
}

/// The gentle hand on the head: a fraction of the way there, never more than
/// a cap a step, and nothing at all outside the cone.
inline constexpr std::int32_t kAssistConeBam = 40 * sim::kTurnFull / 360;
inline constexpr std::int32_t kAssistCapBam = 110;
inline constexpr std::int32_t kAssistShare = 10;
/// How far past arm's reach the assist still leans you (Q8).
inline constexpr std::int32_t kAssistReachQ8 = sim::kMeleeReach + 256;

}  // namespace

void Session::noteGuardCatch(std::size_t foe, bool guardWasUp, std::int32_t blockedBefore,
                             bool landed) {
    if (!guardWasUp || foe >= dungeon_.foes().size()) {
        return;
    }
    // A CLEAN CATCH: his blade met the guard and the guard held (a hard blow
    // breaks it -- kBlockStaggerSteps -- and that's his win, not yours), or
    // he swung at a raised guard and missed. Either way he's over-reached.
    const bool caught = landed ? (tavern_->blowsBlocked() != blockedBefore &&
                                  tavern_->playerBlockStaggerSteps() <= 0)
                               : true;
    if (!caught) {
        return;
    }
    const std::int32_t window =
        sim::scaleTellSteps(sim::outfall::kAnswerOpenSteps, tavern_->difficulty());
    if (!dungeon_.openFoe(foe, window)) {
        return;
    }
    duelFeel_.clashSteps = kDuelClashSteps;
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::SwordClash);
        audio_->music().noteCombat();
    }
}

void Session::stepDuelFeel(const sim::MoveInput& input) {
    DuelFeel& duel = duelFeel_;
    ++duel.ringClock;
    if (duel.clashSteps > 0) {
        --duel.clashSteps;
    }
    if (duel.warnSteps > 0) {
        --duel.warnSteps;
    }
    if (duel.squeakGap > 0) {
        --duel.squeakGap;
    }
    if (duel.teachShow > 0) {
        --duel.teachShow;
    }
    // THE ANSWER'S WEIGHT, off the dial: three times over at FAIR and gentler,
    // falling toward half that at the top (sim::outfall::kAnswerDamageQ8).
    {
        const std::int32_t dial = tavern_->difficulty();
        dungeon_.setAnswerScaleQ8(
            dial <= 0 ? sim::outfall::kAnswerDamageQ8
                      : sim::outfall::kAnswerDamageQ8 -
                            (sim::outfall::kAnswerDamageQ8 - sim::outfall::kAnswerDamageAtBrutalQ8) *
                                dial / sim::kDifficultyMax);
    }
    if (!inOutfallDungeon()) {
        duel.teachHold = 0;
        duel.lastTell.clear();
        duel.fightingWas = false;
        return;
    }
    const std::vector<sim::DungeonFoe>& foes = dungeon_.foes();
    if (duel.lastTell.size() != foes.size()) {
        duel.lastTell.assign(foes.size(), 0);
    }
    const sim::DungeonFoe& tf = foes[sim::outfall::kThinFellowFoe];
    const bool fighting = dungeon_.thinFellowState() == sim::DungeonBossState::Fighting && !tf.down;

    // --- THE EDGES: a squeak and an amber edge for a rat gathering to bite,
    // a scrape of steel for a blade drawn back. -----------------------------
    const std::int64_t fx = sim::forward_x_q16(body_->yaw());
    const std::int64_t fy = sim::forward_y_q16(body_->yaw());
    for (std::size_t i = 0; i < foes.size(); ++i) {
        const sim::FoeTell tell = dungeon_.tellOf(i);
        const auto was = static_cast<sim::FoeTell>(duel.lastTell[i]);
        duel.lastTell[i] = static_cast<std::uint8_t>(tell);
        if (tell != sim::FoeTell::WindUp || was == sim::FoeTell::WindUp) {
            continue;
        }
        const sim::DungeonFoe& f = foes[i];
        if (f.kind != sim::DungeonFoeKind::Rat) {
            if (audio_ != nullptr) {
                audio_->playOneShot(audio::SoundId::SwordDraw);
            }
            continue;
        }
        if (audio_ != nullptr && duel.squeakGap == 0) {
            audio_->playOneShot(audio::SoundId::RatSqueak);
            duel.squeakGap = 12;
        }
        // Where is it, to the eye? Clearly in the frame -- a tile and a bit
        // out, inside the middle of the view -- needs no edge. Anything nearer
        // is under the frame's bottom; anything wider is beside or behind.
        const std::int64_t dx = static_cast<std::int64_t>(sim::q8_tile_centre(f.x)) - body_->x();
        const std::int64_t dy = static_cast<std::int64_t>(sim::q8_tile_centre(f.y)) - body_->y();
        const std::int64_t along = (fx * dx + fy * dy) >> 16;
        const std::int64_t perp = (-fy * dx + fx * dy) >> 16;
        const std::int64_t absPerp = perp < 0 ? -perp : perp;
        const bool inView = along > 320 && absPerp * 10 < along * 7;
        if (inView) {
            continue;
        }
        int side = 0;
        if (along >= absPerp) {
            side = 0;  // ahead, under the frame
        } else if (-along >= absPerp) {
            side = 2;
        } else {
            side = perp > 0 ? 1 : 3;
        }
        duel.warnSide = side;
        duel.warnSteps = kDuelWarnSteps;
    }

    // --- THE TURN TOWARD HIM, the step the duel starts. --------------------
    if (fighting && !duel.fightingWas) {
        duel.turnSteps = kDuelTurnSteps;
    }
    duel.fightingWas = fighting;

    // --- THE LESSON, ONCE. ---------------------------------------------------
    const sim::FoeTell tfTell = fighting ? dungeon_.tellOf(sim::outfall::kThinFellowFoe)
                                         : sim::FoeTell::Down;
    const std::string guardKey(
        promptKeyName(promptKey(controls_, Action::Block, promptDevice_)));
    const std::string swingKey(
        promptKeyName(promptKey(controls_, Action::Attack, promptDevice_)));
    if (duel.teachHold > 0) {
        --duel.teachHold;
    }
    switch (duel.teachStage) {
        case 0:
            if (config_.duelFeel && fighting && tfTell == sim::FoeTell::WindUp) {
                duel.teachStage = 1;
                duel.teachHold = kDuelTeachHoldSteps;
                duel.guardHoldSpent = true;
                duel.teachHead = "GUARD";
                duel.teachBody = "HE'S DRAWN BACK. HOLD " + guardKey + ". TAKE IT ON YOURS.";
            }
            break;
        case 1:
            if (!fighting) {
                break;
            }
            if (tavern_->playerBlocking()) {
                duel.teachHold = 0;  // the guard's up: let him swing
            }
            if (tfTell == sim::FoeTell::Open) {
                duel.teachStage = 2;
                duel.teachHold = duel.strikeHoldSpent ? 0 : kDuelTeachHoldSteps;
                duel.strikeHoldSpent = true;
                duel.teachHead = "NOW -- SWING";
                duel.teachBody = "HIS BLADE TURNED ON YOURS. HE'S OPEN. " + swingKey + ".";
            } else if (tfTell == sim::FoeTell::WindUp) {
                duel.teachHead = "GUARD";
                duel.teachBody = "HE'S DRAWN BACK. HOLD " + guardKey + ". TAKE IT ON YOURS.";
            }
            break;
        case 2:
            if (!fighting) {
                break;
            }
            if (tfTell != sim::FoeTell::Open && tfTell != sim::FoeTell::Reeling) {
                // The window shut without the answer: the lesson stands.
                duel.teachStage = 1;
                duel.teachHold = 0;
            }
            break;
        default:
            break;
    }
    if (!fighting && duel.teachStage > 0 && duel.teachStage < 3) {
        // He went down, or you ran: the lesson waits for the next duel.
        duel.teachHold = 0;
    }

    // --- THE HEAD: the turn toward him, then the gentle assist. ------------
    // Only while nothing is turning it: a mouse that moves this step, an
    // arrow held, owns the head outright.
    const bool handsOnHead = input.yawDelta != 0 || input.turn != 0;
    std::int32_t target = -1;
    std::int64_t bestNear = 0;
    for (std::size_t i = 0; i < foes.size(); ++i) {
        const sim::DungeonFoe& f = foes[i];
        if (f.down || !f.awake || f.band != body_->band()) {
            continue;
        }
        const std::int64_t dx = static_cast<std::int64_t>(sim::q8_tile_centre(f.x)) - body_->x();
        const std::int64_t dy = static_cast<std::int64_t>(sim::q8_tile_centre(f.y)) - body_->y();
        const std::int64_t near = std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
        const bool isTf = i == sim::outfall::kThinFellowFoe && fighting;
        if (near > (isTf ? 4 * 256 : kAssistReachQ8)) {
            continue;
        }
        // The Thin Fellow outranks anybody while the duel's on.
        const std::int64_t rank = isTf ? -1 : near;
        if (target < 0 || rank < bestNear) {
            target = static_cast<std::int32_t>(i);
            bestNear = rank;
        }
    }
    if (config_.duelFeel && target >= 0 && !handsOnHead) {
        const sim::DungeonFoe& f = foes[static_cast<std::size_t>(target)];
        const std::int32_t want =
            pullTickBam(body_->x(), body_->y(), sim::q8_tile_centre(f.x), sim::q8_tile_centre(f.y));
        const std::int32_t err = turnBetween(static_cast<std::int32_t>(body_->yaw()), want);
        std::int32_t turn = 0;
        if (duel.turnSteps > 0 && static_cast<std::size_t>(target) == sim::outfall::kThinFellowFoe) {
            turn = err / duel.turnSteps;  // the ease in: all the way by the last step
        } else if ((err < 0 ? -err : err) <= kAssistConeBam) {
            turn = std::clamp(err / kAssistShare, -kAssistCapBam, kAssistCapBam);
        }
        if (turn != 0) {
            body_->setYaw(static_cast<sim::Angle>(static_cast<std::int32_t>(body_->yaw()) + turn));
        }
    }
    if (duel.turnSteps > 0) {
        --duel.turnSteps;
    }
}

void Session::composeDuelCue(HudState& hud) const {
    const DuelFeel& duel = duelFeel_;
    DuelCue cue;
    if (inOutfallDungeon() && !conversingNow()) {
        // THE RING: anybody in reach drawn back is red, anybody open is gold.
        // Read off the tells, so it never says what the fight isn't doing.
        for (std::size_t i = 0; i < dungeon_.foes().size(); ++i) {
            const sim::FoeTell tell = dungeon_.tellOf(i);
            if (tell == sim::FoeTell::Open) {
                cue.ring = 2;
            } else if (tell == sim::FoeTell::WindUp && cue.ring == 0 &&
                       dungeon_.foes()[i].kind != sim::DungeonFoeKind::Rat) {
                cue.ring = 1;
            }
        }
        const float phase = static_cast<float>(duel.ringClock % 20) / 20.0F;
        cue.ringPulse = phase < 0.5F ? phase * 2.0F : (1.0F - phase) * 2.0F;
        cue.clash = static_cast<float>(duel.clashSteps) / static_cast<float>(kDuelClashSteps);
        if (duel.warnSteps > 0) {
            cue.warnSide = duel.warnSide;
            cue.warnFade = static_cast<float>(duel.warnSteps) / static_cast<float>(kDuelWarnSteps);
        }
        const bool teaching = (duel.teachStage == 1 || duel.teachStage == 2) &&
                              dungeon_.thinFellowState() == sim::DungeonBossState::Fighting;
        if (teaching || duel.teachShow > 0) {
            cue.teachHead = duel.teachHead;
            cue.teachBody = duel.teachBody;
            cue.teachFade = teaching ? 1.0F
                                     : std::min(1.0F, static_cast<float>(duel.teachShow) / 30.0F);
        }
    }
    hud.duel = cue;
}

}  // namespace granadad::render
