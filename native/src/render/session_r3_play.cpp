// PHASE 15 R3-PLAY: the player critic's fixes that wanted a home of their own
// rather than a fifth block in somebody else's file -- where the surface is
// reckoned from under the ward (D6), the face slipping through what you DO
// (D4), one row one mouth for the Session's own barks (D12) and the wounds a
// wait binds (D17). Presentation and the ward's own verbs only: nothing here
// is hashed, nothing is saved.

#include "session_internal.hpp"

#include "granadad/render/map_view.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/persona.hpp"
#include "granadad/sim/ward_actors.hpp"

namespace granadad::render {

namespace {

/// D4: how long a bare blade can be up under a face before the street reads
/// it as the man and not the coat -- a second and a half, so drawing to see
/// what's in your hand and putting it away again isn't a crime of character.
constexpr std::int32_t kGuiseSteelGraceSteps = 90;

}  // namespace

// ---------------------------------------------------------------------------
// D6: the surface, reckoned from where you actually are
// ---------------------------------------------------------------------------

Session::Reckon Session::reckonPoint() const noexcept {
    if (inOutfallDungeon()) {
        // The grate on the quay you climbed down by: the one honest answer to
        // "where am I on the street map" when the answer is "under it".
        return Reckon{sim::outfall::kSurfaceOutfallX, sim::outfall::kSurfaceOutfallY,
                      sim::docks::kBandQuayside, true};
    }
    return Reckon{body_->tileX(), body_->tileY(), body_->band(), false};
}

int Session::placeAtTile(std::int32_t x, std::int32_t y, std::int32_t wayReach,
                         bool underground) {
    if (underground) {
        return -1;
    }
    const int place = mapPlaceUnder(x, y);
    return place >= 0 || wayReach < 0 ? place : mapWayUnder(x, y, wayReach);
}

int Session::bodyPlaceUnder(std::int32_t x, std::int32_t y) const {
    return placeAtTile(x, y, -1, inOutfallDungeon());
}

// ---------------------------------------------------------------------------
// D4: the face slips through what you do
// ---------------------------------------------------------------------------

void Session::stepGuiseActs() {
    if (slipHoldSteps_ > 0) {
        --slipHoldSteps_;
    }
    if (inOutfallDungeon() || tavern_->presentedGuise() == sim::Guise::None) {
        guiseSteelSteps_ = 0;
        return;
    }
    // A BARE BLADE, HELD. The Watch's own sheathe demand only fires with a
    // watchman in sight; a priest walking the Tarwalk with a knife out in
    // front of a crowd is out of his character whoever's looking. Past the
    // grace, once a second, the act is judged against the face and whoever
    // can see him (Tavern::noteSeenActUnderPersona) -- a watchman's coat
    // carries steel, a priest's white doesn't.
    const bool bare =
        tavern_->playerHandsUp() && tavern_->playerWeapon() >= sim::kFirstLethalWeapon;
    if (!bare) {
        guiseSteelSteps_ = 0;
        return;
    }
    ++guiseSteelSteps_;
    if (guiseSteelSteps_ >= kGuiseSteelGraceSteps &&
        (guiseSteelSteps_ - kGuiseSteelGraceSteps) % sim::kStepsPerSecond == 0) {
        (void)tavern_->noteSeenActUnderPersona(sim::GuiseAct::Steel);
    }
}

void Session::answerGuiseSlip() {
    guiseSteelSteps_ = 0;
    // The slip holds the row its own couple of seconds: the Watch's demands
    // that follow it queue behind (session_step's speak).
    slipHoldSteps_ = kSlipHoldSteps;
    if (people_ == nullptr || inOutfallDungeon() || tavern_->playerInside()) {
        return;  // the Gull's own room and Cull's watch answer indoors
    }
    // The ward sees the true man from this step on: no coat for the Watch to
    // count as its own, no posture for the street to step aside for.
    people_->setPlayerGuise(tavern_->presentedGuise(), tavern_->presentedWatchKin(),
                            tavern_->presentedPosture());
    // THE WATCH CLOSES. A face that slipped in front of people is a man in a
    // disguise, and that's the Watch's business whatever he did to drop it --
    // the ward's own alarm at the BLOW tier: the common folk give him room,
    // any watchman in sight comes for him (WardPopulation::alarm).
    people_->alarm(body_->tileX(), body_->tileY(), body_->band(),
                   sim::alarmRadius(sim::AlarmSeverity::Blow), sim::AlarmSeverity::Blow);
    // AND SOMEBODY SAYS SO -- the nearest common body in sight, in its own
    // row (street.unmasked), never the deference line it was saying a moment
    // ago.
    const sim::WardActor* nearest = nullptr;
    std::int32_t best = 7;
    for (const sim::WardActor& actor : people_->actors()) {
        if (!actor.visible() || actor.band != body_->band() || !sim::isPerson(actor.type) ||
            actor.type == sim::WardType::MilitiaWatch) {
            continue;
        }
        const std::int32_t d =
            std::max(std::abs(actor.x - body_->tileX()), std::abs(actor.y - body_->tileY()));
        if (d < best) {
            best = d;
            nearest = &actor;
        }
    }
    if (nearest == nullptr) {
        return;
    }
    const std::string name = people_->identity(nearest->id).name;
    const std::string line =
        ownedBarkLine("street.unmasked", "crowd.flee", name,
                      static_cast<std::int32_t>(elapsedSeconds_ % 1024) + nearest->id);
    if (!line.empty()) {
        // Behind the slip, never over it: "THE FACE SLIPS" is the beat, and
        // the street's answer is the next one.
        sayQueue_.insert(sayQueue_.begin(), name + ": " + line);
    }
    // The deference rows are done for this face; the next posture (a new
    // guise) waits its own beat.
    deferBarkAt_ = elapsedSeconds_ + 15;
}

// ---------------------------------------------------------------------------
// D12: one row, one mouth
// ---------------------------------------------------------------------------

std::string Session::ownedBarkLine(const std::string& key, const std::string& fallback,
                                   const std::string& speaker, std::int32_t salt) {
    const sim::BarkTables& barks = tavern_->dialogue().barks();
    for (const std::string& rung : {key, fallback}) {
        const std::vector<std::string>* rows = barks.rows(rung);
        if (rows == nullptr || rows->empty()) {
            continue;
        }
        const std::int32_t count = static_cast<std::int32_t>(rows->size());
        for (std::int32_t skip = 0; skip < count; ++skip) {
            const std::string_view row = barks.line(rung, salt + skip);
            const auto owner = barkOwners_.find(row);
            if (owner == barkOwners_.end()) {
                std::string text(row);
                barkOwners_.emplace(text, speaker);
                return text;
            }
            if (owner->second == speaker) {
                return std::string(row);
            }
        }
    }
    return {};
}

// ---------------------------------------------------------------------------
// D17: a wait binds wounds
// ---------------------------------------------------------------------------

std::int32_t Session::bindWoundsOverWait(std::int32_t hours) {
    return tavern_->bindWounds(hours);
}

}  // namespace granadad::render
