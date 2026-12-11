// PHASE 15+ FEEL R2: the first hour's counters, findable. Every word here is
// READ off the ward (the keeper at his post, the clock, the Anchor job's own
// window) and nothing is written back: the schedule is the population's and
// the population is hashed.
#include <algorithm>

#include "session_internal.hpp"

#include "granadad/render/pull.hpp"
#include "granadad/render/street_voice.hpp"
#include "granadad/sim/ward_actors.hpp"

namespace granadad::render {

namespace {

[[nodiscard]] std::string hourWord(std::int32_t secondOfDay) {
    static constexpr const char* kWords[] = {"TWELVE", "ONE", "TWO",   "THREE", "FOUR",
                                             "FIVE",   "SIX", "SEVEN", "EIGHT", "NINE",
                                             "TEN",    "ELEVEN"};
    const std::int32_t hour = ((secondOfDay / 3600) % 24 + 24) % 24;
    return std::string(kWords[hour % 12]);
}

[[nodiscard]] std::string bellWord(std::int32_t secondOfDay) {
    return hourWord(secondOfDay) + " BELL";
}

}  // namespace

const std::vector<Session::TradeSite>& Session::tradeSites() const {
    if (tradeSitesBuilt_) {
        return tradeSites_;
    }
    tradeSitesBuilt_ = true;
    for (const sim::ShopCounter& counter : tavern_->shops().counters()) {
        for (const sim::WardActor& actor : people_->actors()) {
            if (people_->identity(actor.id).notableId != counter.keeper) {
                continue;
            }
            const int place = bodyPlaceUnder(actor.anchorX, actor.anchorY);
            if (place >= 0) {
                tradeSites_.push_back(TradeSite{place, actor.id, counter.name});
            }
            break;
        }
    }
    return tradeSites_;
}

std::string Session::tradeWordFor(std::int32_t wardActorId) const {
    const sim::WardActor* keeper = people_->byId(wardActorId);
    if (keeper == nullptr) {
        return {};
    }
    // ROUND 5 (the player): HOURS BELONG TO KEEPERS. Asked about anybody,
    // this answered for everybody -- a dog on the Tarwalk read "HEMP  OPEN
    // TILL SIX BELL". Only a body that keeps one of the ward's counters has
    // a counter to be open.
    const std::vector<TradeSite>& sites = tradeSites();
    if (std::none_of(sites.begin(), sites.end(),
                     [wardActorId](const TradeSite& site) { return site.keeperId == wardActorId; })) {
        return {};
    }
    const sim::JobParams& job = sim::wardJobParams(sim::WardJob::Anchor);
    const std::int32_t now = ((timeOfDay_ % sim::kSecondsPerDay) + sim::kSecondsPerDay) %
                             sim::kSecondsPerDay;
    const bool inHours = now >= job.windowFromSecond && now < job.windowToSecond;
    if (wardAtCounter(*keeper)) {
        return "OPEN TILL " + bellWord(job.windowToSecond);
    }
    if (inHours) {
        return "KEEPER'S OFF THE COUNTER";
    }
    return "SHUT TILL " + bellWord(job.windowFromSecond);
}

std::string Session::tradeWordAt(int place) const {
    if (place < 0) {
        return {};
    }
    for (const TradeSite& site : tradeSites()) {
        if (site.place == place) {
            return tradeWordFor(site.keeperId);
        }
    }
    return {};
}

std::string Session::ownFarewell(const std::string& name, std::string line,
                                 std::int32_t actorId) const {
    const std::string key = personalVoiceKey("farewell", name);
    const sim::BarkTables& barks = tavern_->dialogue().barks();
    const std::vector<std::string>* rows = key.empty() ? nullptr : barks.rows(key);
    if (line.empty() || rows == nullptr || rows->empty()) {
        return line;
    }
    return std::string(barks.line(key, actorId + static_cast<std::int32_t>(elapsedSeconds_ / 60)));
}

void Session::stepTradeHint() {
    if (tradeHintSaid_ || !config_.duelFeel || menuOpen() || talking() || inOutfallDungeon() ||
        elapsedSeconds_ < 2) {
        return;
    }
    tradeHintSaid_ = true;  // once a sitting, whatever it finds
    const TradeSite* best = nullptr;
    std::int32_t bestD = 48;  // farther than this isn't "nearby"
    for (const TradeSite& site : tradeSites()) {
        const sim::WardActor* keeper = people_->byId(site.keeperId);
        if (keeper == nullptr || !wardAtCounter(*keeper) || keeper->band != body_->band()) {
            continue;
        }
        const std::int32_t d = std::max(std::abs(keeper->anchorX - body_->tileX()),
                                        std::abs(keeper->anchorY - body_->tileY()));
        if (d < bestD) {
            bestD = d;
            best = &site;
        }
    }
    if (best == nullptr) {
        return;
    }
    const MapPlace& place = mapPlaces()[static_cast<std::size_t>(best->place)];
    const sim::LeadSite door{static_cast<std::int32_t>(std::lround(place.anchorX)),
                             static_cast<std::int32_t>(std::lround(place.anchorY)), place.band};
    say(upperAscii(best->name) + " IS OPEN -- " +
        pullBearing(body_->tileX(), body_->tileY(), body_->band(), door, false,
                    BandWord::Relative) +
        ". THE COUNTERS KEEP " +
        bellWord(sim::wardJobParams(sim::WardJob::Anchor).windowFromSecond) + " TILL " +
        hourWord(sim::wardJobParams(sim::WardJob::Anchor).windowToSecond) + ".");
}

}  // namespace granadad::render
