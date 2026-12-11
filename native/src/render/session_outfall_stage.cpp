// PHASE 15 R3-STAGE -- THE OUTFALL'S STAGED MOMENTS, SESSION SIDE.
//
// The clocks render3d/outfall_stage.cpp draws Gabri at the bars, the
// hand-over and the ember catching the Thin Fellow by, and the aim test that
// puts the dungeon's prompts ON the things they name. Render state only:
// nothing here is hashed, saved or read by the sim, and every clock reads
// the body's own step count, so a scripted capture is the same frame twice.

#include <algorithm>
#include <cmath>
#include <string_view>

#include "session_internal.hpp"

namespace granadad::render {

namespace {

/// The middle of the sawn gap in the bars (static_pieces' grate row, the
/// two sawn bars at x 47.375 / 47.625, y 39.86).
constexpr float kBarsX = 47.5F;
constexpr float kBarsY = 39.6F;
/// Gabri goes once his beats are said, you've turned and seen him, and
/// this long after -- or once you're this far down the arm.
constexpr std::int64_t kGabriLingerSteps = 75;
constexpr float kGabriWalkOnTiles = 7.5F;
/// The ember's moment: how long the stage keeps the knife on the boards
/// before you've stood over it, at most.
constexpr std::int64_t kKnifeBoardsSteps = 60 * 90;

/// One of Gabri's own beats on the row (gabriBeats(): the narration's
/// sentences, then his own line in his name). `handOnly`: only the beats
/// said BEFORE the lantern is in your hand.
[[nodiscard]] bool isGabriBeat(std::string_view line, bool handOnly) noexcept {
    if (line.empty()) {
        return false;
    }
    if (line == "GABRI'S AT THE BARS.") {
        return true;
    }
    if (handOnly) {
        return false;
    }
    return line.find("SHUTTERED LANTERN IN YOUR HAND") != std::string_view::npos ||
           line.find(sim::outfall::kGabriEmberLine) != std::string_view::npos;
}

struct CluePoint {
    std::string_view id;
    float x, y, z;
};

/// THE CLUES' OWN PROPS, where the prompt sits (static_pieces' dungeonProps
/// and render3d/outfall_stage.cpp draw them there): tiles, and height over
/// the band's floor in tiles.
constexpr CluePoint kCluePoints[] = {
    // The sawn gap in the grate and the drag marks under it.
    {"clue_d1", kBarsX, kBarsY, 1.1F},
    {"clue_d1", 47.4F, 42.5F, 0.0F},
    // The chalk count on the brick by the barred drain.
    {"clue_d2", 52.8F, 64.9F, 1.15F},
    // Stave's barrels, the four stacks and the pair by the door.
    {"clue_d3", 63.5F, 55.5F, 0.7F},
    {"clue_d3", 69.5F, 55.5F, 0.7F},
    {"clue_d3", 63.5F, 61.5F, 0.7F},
    {"clue_d3", 69.5F, 61.5F, 0.7F},
    {"clue_d3", 60.0F, 52.7F, 0.5F},
    // The two crate-beds under the breach, the full and the empty.
    {"clue_d4", 65.5F, 43.5F, 0.35F},
    {"clue_d4", 73.5F, 43.5F, 0.2F},
    {"clue_d4", 69.5F, 43.2F, 0.2F},
    // The crew's bedrolls behind the barricade, by the stove.
    {"clue_d5", 96.0F, 61.2F, 0.15F},
    {"clue_d5", 98.6F, 61.4F, 0.15F},
    {"clue_d5", 94.0F, 65.3F, 0.15F},
    {"clue_d5", 98.0F, 65.3F, 0.15F},
    // The watchman among the hung, the tally-board on his belt.
    {"clue_d6", 79.5F, 58.5F, 1.4F},
};

}  // namespace

bool Session::gabriBeatPending(bool handOnly) const {
    if (isGabriBeat(message_, handOnly)) {
        return true;
    }
    return std::any_of(sayQueue_.begin(), sayQueue_.end(),
                       [handOnly](const std::string& line) { return isGabriBeat(line, handOnly); });
}

bool Session::emberInHand() const {
    if (!inOutfallDungeon() || !dungeon_.emberHeld() || dungeon_.emberSpent()) {
        return false;
    }
    // Not his yet while "GABRI'S AT THE BARS." is still to say or on the
    // row: the lantern's in Gabri's hand through the bars till the next beat.
    if (isGabriBeat(message_, true)) {
        return false;
    }
    return std::none_of(sayQueue_.begin(), sayQueue_.end(),
                        [](const std::string& line) { return isGabriBeat(line, true); });
}

bool Session::gabriAtBars() const {
    if (!inOutfallDungeon() || (gabriLastBeatStep_ < 0 && !gabriBeatPending(false))) {
        return false;
    }
    if (gabriLeaveStep_ < 0) {
        return true;
    }
    // Walking back up the culvert into the dark, two seconds of it.
    return body_->stepCount() - gabriLeaveStep_ < 120;
}

std::int64_t Session::gabriLeavingSteps() const {
    return gabriLeaveStep_ < 0 ? -1 : body_->stepCount() - gabriLeaveStep_;
}

std::int64_t Session::emberFlareSteps() const {
    if (!inOutfallDungeon() || emberOpenedStep_ < 0) {
        return -1;
    }
    return body_->stepCount() - emberOpenedStep_;
}

bool Session::sleeveKnifeOnBoards() const {
    const std::int64_t since = emberFlareSteps();
    return since >= 0 && knifeLiftedStep_ < 0 && since < kKnifeBoardsSteps;
}

void Session::stepOutfallStage() {
    if (!inOutfallDungeon()) {
        return;
    }
    const std::int64_t now = body_->stepCount();
    // GABRI. His beats came up (the row's own queue says them); he stays at
    // the bars till they're said, you've turned and seen him, and a moment
    // more -- or you've walked on down the arm without looking back.
    const bool pending = gabriBeatPending(false);
    if (isGabriBeat(message_, false)) {
        gabriLastBeatStep_ = now;
    }
    if (gabriLeaveStep_ < 0 && gabriLastBeatStep_ >= 0) {
        const Camera eye = camera();
        const float dx = kBarsX - eye.x;
        const float dy = kBarsY - 0.6F - eye.y;
        const float dist = std::sqrt(dx * dx + dy * dy);
        const float along = dx * std::sin(eye.yaw) - dy * std::cos(eye.yaw);
        const float across = dx * std::cos(eye.yaw) + dy * std::sin(eye.yaw);
        const bool looking = body_->band() == sim::outfall::kLevel1Band && along > 0.0F &&
                             std::fabs(across) < along * 0.55F && dist < 12.0F;
        if (looking && gabriSeenStep_ < 0) {
            gabriSeenStep_ = now;
        }
        const bool said = !pending && now - gabriLastBeatStep_ > 30;
        const bool seenLongEnough = gabriSeenStep_ >= 0 && now - gabriSeenStep_ > kGabriLingerSteps;
        const bool walkedOn = dist > kGabriWalkOnTiles || body_->band() != sim::outfall::kLevel1Band;
        if (said && (seenLongEnough || walkedOn)) {
            gabriLeaveStep_ = now;
        }
    }
    // THE SLEEVE-KNIFE. It's in your kit the moment he drops it (the sim's
    // grant); on the boards it lies till you stand over it.
    if (emberOpenedStep_ >= 0 && knifeLiftedStep_ < 0) {
        const sim::DungeonFoe& caught = dungeon_.foes()[sim::outfall::kThinFellowFoe];
        const std::int32_t dx = body_->tileX() - caught.x;
        const std::int32_t dy = body_->tileY() - caught.y;
        if (now - emberOpenedStep_ > 90 && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 &&
            body_->band() == caught.band) {
            knifeLiftedStep_ = now;
        }
    }
}

bool Session::aimsAtGabri() const {
    // CLIMAX (V10): him, behind the gap, at the height of the lantern he's
    // holding out -- and only while he's still got something to give.
    if (!gabriAtBars() || gabriLeaveStep_ >= 0 || body_->band() != sim::outfall::kLevel1Band) {
        return false;
    }
    // Something of his still to hear: a line in the queue, not just his last
    // one left on the row (that's said -- the bars are the bars again).
    if (!std::any_of(sayQueue_.begin(), sayQueue_.end(),
                     [](const std::string& line) { return isGabriBeat(line, false); })) {
        return false;
    }
    // P15+ STAGE: HIM, NOT THE BARS, while he's still got something to say.
    // A level look at him named the bars (round 5's gabri-hand): the bars
    // stand in front of him, so whoever's looking at the man is looking at
    // the man. Glance off him to climb.
    // And where he IS: the lantern given, he's stepped back and west of the
    // gap (outfall_stage.cpp, Stage::gabri's kStepAside) -- aim at him there.
    if (emberInHand()) {
        return aimsAtPoint(kBarsX - 0.46F, 38.42F, 1.3F, 6.0F, 0.45F);
    }
    return aimsAtPoint(kBarsX, kBarsY - 0.7F, 1.25F, 6.0F, 0.8F);
}

bool Session::takeGabriBeat() {
    if (!isGabriBeat(message_, false) || sayQueue_.empty()) {
        return false;
    }
    std::string next = std::move(sayQueue_.front());
    sayQueue_.erase(sayQueue_.begin());
    say(std::move(next));
    return true;
}

bool Session::aimsAtPoint(float x, float y, float z, float reach, float slack,
                          float pitchSlack) const {
    const Camera eye = camera();
    const float dx = x - eye.x;
    const float dy = y - eye.y;
    const float along = dx * std::sin(eye.yaw) - dy * std::cos(eye.yaw);
    const float across = dx * std::cos(eye.yaw) + dy * std::sin(eye.yaw);
    const float flat = std::sqrt(dx * dx + dy * dy);
    if (along <= 0.05F || flat > reach) {
        return false;
    }
    // Across the look: within `slack` tiles of the line, or a fair cone up close.
    if (std::fabs(across) > slack + along * 0.12F) {
        return false;
    }
    // Up and down: the thing's height against the eye's pitch, generous --
    // a prop on the floor at your feet still reads -- but never the vault
    // when the thing's on the floor (the crate-beds under a ceiling lamp).
    const float eyeOver = eye.z - render::bandSurface(body_->band());
    const float elevation = std::atan2(z - eyeOver, std::max(0.05F, flat));
    const float allowed = pitchSlack + std::atan2(slack, std::max(0.05F, flat));
    return std::fabs(elevation - eye.pitch) <= allowed;
}

bool Session::aimsAtOutfallClue(std::string_view id) const {
    for (const CluePoint& point : kCluePoints) {
        if (point.id == id && aimsAtPoint(point.x, point.y, point.z, 7.0F, 0.9F)) {
            return true;
        }
    }
    return false;
}

}  // namespace granadad::render
