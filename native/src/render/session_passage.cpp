// PHASE 15+ LANE M -- the map screen's session side: the local map and its
// fog of war, what you know of the ward's places, and PAID PASSAGE.
//
// PAID PASSAGE IS THE ONLY FAST TRAVEL (owner ruling). A waterman's boat or a
// carter's cart, between the stages in content/raws/passage/stages.json, for
// a fare in coin and hours on the clock. The sim rules (sim/passage.hpp) say
// what a trip costs and why one is refused; this file asks them with the
// session's own facts and, on a yes, spends the trip through the same seams
// a wait and a relocation already use -- skipSeconds, placeBodyAt,
// dressInstantCut -- so a passage is a wait, a move and a fare, and nothing
// is a second time system.
#include "session_internal.hpp"

#include "granadad/audio/audio_engine.hpp"
#include "granadad/sim/save_bytes.hpp"

namespace granadad::render {

namespace {

[[nodiscard]] std::string upperOf(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return out;
}

/// WHERE NEXT, UNDER THE WARD -- the compass's own rule (session_casebook's
/// outfallNextRoom, restated here because that one is private to its file):
/// the first room on the run not yet stood in, then Merle's lift floor.
[[nodiscard]] bool nextRoomBelow(const sim::OutfallDungeon& dungeon,
                                 const sim::OutfallDungeonRaws& raws, sim::LeadSite& site,
                                 std::string& name) {
    const sim::DungeonRoomDef* next = nullptr;
    for (const sim::DungeonRoomDef& room : raws.rooms()) {
        if (room.id < 1 || room.id > 32) {
            continue;
        }
        const std::uint32_t bit = 1U << static_cast<std::uint32_t>(room.id - 1);
        if ((dungeon.roomsSeenMask() & bit) == 0U && (next == nullptr || room.id < next->id)) {
            next = &room;
        }
    }
    if (next != nullptr) {
        site = sim::LeadSite{(next->x0 + next->x1) / 2, (next->y0 + next->y1) / 2, next->band};
        name = next->name;
        return true;
    }
    if (!raws.loaded()) {
        return false;
    }
    site = sim::LeadSite{sim::outfall::kExitTileX, sim::outfall::kExitTileY,
                         sim::outfall::kLevel2Band};
    name = "MERLE'S LIFT FLOOR";
    return true;
}

[[nodiscard]] std::string clockOf(int secondOfDay) {
    const int hour = ((secondOfDay / 3600) % 24 + 24) % 24;
    const int minute = ((secondOfDay / 60) % 60 + 60) % 60;
    return (hour < 10 ? std::string("0") : std::string()) + std::to_string(hour) + ":" +
           (minute < 10 ? std::string("0") : std::string()) + std::to_string(minute);
}

}  // namespace

// ---------------------------------------------------------------------------
// the fog
// ---------------------------------------------------------------------------

std::string Session::fogWorld() const { return config_.world; }

std::int32_t Session::fogKey() const noexcept {
    // The ward is one plan; each level of the outfall is its own.
    return sim::mapFogLayerKey(inOutfallDungeon(), body_->band());
}

MapBounds Session::fogBounds() const { return mapBounds_; }

const sim::MapFogLayer* Session::mapFogHere() const {
    return mapFog_.layer(fogWorld(), fogKey());
}

void Session::stepMapFog() {
    const std::int32_t tx = body_->tileX();
    const std::int32_t ty = body_->tileY();
    const std::int32_t band = body_->band();
    if (tx == fogTileX_ && ty == fogTileY_ && band == fogBand_) {
        return;
    }
    fogTileX_ = tx;
    fogTileY_ = ty;
    fogBand_ = band;
    const MapBounds b = fogBounds();
    if (b.tilesX() <= 0 || b.tilesY() <= 0) {
        return;
    }
    sim::MapFogLayer& layer =
        mapFog_.ensure(fogWorld(), fogKey(), b.minX, b.minY, b.tilesX(), b.tilesY());
    (void)mapFog_.look(layer, *tiles_, tx, ty, band);
    hearStagesAround();
}

void Session::hearStagesAround() {
    if (inOutfallDungeon()) {
        return;
    }
    const sim::PassageRaws& raws = passageRaws();
    if (!raws.loaded()) {
        return;
    }
    const int at =
        sim::passageStageInHail(raws, body_->tileX(), body_->tileY(), body_->band());
    if (at < 0) {
        return;
    }
    // THE HAND CALLS HIS ROUND. Stand at a waterman's stair and you hear
    // every stair he rows to; a carter's stop, every stop on the round.
    // That's how a stranger to the ward learns where the boats go.
    stagesHeard_.resize(raws.stages().size(), 0);
    const sim::PassageMode mode = raws.stages()[static_cast<std::size_t>(at)].mode;
    for (std::size_t i = 0; i < raws.stages().size(); ++i) {
        if (raws.stages()[i].mode == mode) {
            stagesHeard_[i] = 1;
        }
    }
}

void Session::encodeMapMemory(std::vector<std::uint8_t>& out) const {
    using namespace sim::savebytes;
    putHead(out, 'M', 'K', 1);
    std::vector<std::uint8_t> fog;
    mapFog_.encodeSave(fog);
    putBlob(out, std::span<const std::uint8_t>(fog.data(), fog.size()));
    putBlob(out, std::span<const std::uint8_t>(stagesHeard_.data(), stagesHeard_.size()));
}

bool Session::decodeMapMemory(std::span<const std::uint8_t> in) {
    using namespace sim::savebytes;
    Reader r(in);
    if (!r.head('M', 'K', 1)) {
        return false;
    }
    const std::span<const std::uint8_t> fogBytes = r.blob();
    const std::vector<std::uint8_t> fog(fogBytes.begin(), fogBytes.end());
    const std::span<const std::uint8_t> heardBytes = r.blob();
    std::vector<std::uint8_t> heard(heardBytes.begin(), heardBytes.end());
    if (!r.ok() || !r.done()) {
        return false;
    }
    sim::MapFog next;
    if (!next.decodeSave(fog)) {
        return false;
    }
    for (const std::uint8_t b : heard) {
        if (b > 1U) {
            return false;
        }
    }
    mapFog_ = std::move(next);
    stagesHeard_ = std::move(heard);
    // Look round again from wherever the load stands you.
    fogTileX_ = INT32_MIN;
    return true;
}

// ---------------------------------------------------------------------------
// what you know of the ward's places
// ---------------------------------------------------------------------------

std::vector<std::uint8_t> Session::mapKnowledge() const {
    const std::vector<MapPlace>& places = mapPlaces();
    std::vector<std::uint8_t> known(places.size(), kMapPlaceUnknown);
    const auto raise = [&known](int at, std::uint8_t to) {
        if (at >= 0 && static_cast<std::size_t>(at) < known.size() &&
            known[static_cast<std::size_t>(at)] < to) {
            known[static_cast<std::size_t>(at)] = to;
        }
    };
    for (std::size_t i = 0; i < places.size(); ++i) {
        // A street is signed for anybody to read.
        if (places[i].way) {
            known[i] = kMapPlaceFound;
        }
        if (i < placesStood_.size() && placesStood_[i] != 0) {
            known[i] = kMapPlaceFound;
        }
    }
    // HEARD: a lead in any book names it (the compass's own definition)...
    for (int b = 0; b < kCaseBookCount; ++b) {
        const CaseBookId id = static_cast<CaseBookId>(b);
        const sim::Casebook& book = bookOf(id);
        const sim::CasebookRaws& raws = rawsOf(id);
        if (!book.active() || !raws.loaded()) {
            continue;
        }
        for (const std::int32_t index : book.known()) {
            raise(placeIndexOfLead(raws.leads()[static_cast<std::size_t>(index)]),
                  kMapPlaceHeard);
        }
    }
    // ...or a hand at a stage has called it.
    const sim::PassageRaws& raws = passageRaws();
    for (std::size_t i = 0; i < stagesHeard_.size() && i < raws.stages().size(); ++i) {
        if (stagesHeard_[i] != 0) {
            raise(mapPlaceIndex(raws.stages()[i].place), kMapPlaceHeard);
        }
    }
    return known;
}

// ---------------------------------------------------------------------------
// the map screen
// ---------------------------------------------------------------------------

void Session::toggleMapView() {
    if (!districtMapOpen_) {
        return;
    }
    if (inOutfallDungeon()) {
        say("NO WARD MAP UNDER THE WARD.");
        return;
    }
    setMapView(mapView_ == MapScreenView::Ward ? MapScreenView::Local : MapScreenView::Ward);
}

void Session::setMapView(MapScreenView view) {
    mapView_ = view;
    passageConfirmOpen_ = false;
    if (view == MapScreenView::Local) {
        stepMapFog();
    }
}

void Session::panLocalMap(int dx, int dy) {
    // A quarter of the plan a press, in tiles at the current rung.
    const LocalMapLayout layout =
        localMapLayout(config_.width, config_.height, localMapState());
    const int scale = std::max(1, layout.viewport.scale);
    const std::int32_t stepX = std::max(4, layout.viewport.pane.w / scale / 4);
    const std::int32_t stepY = std::max(4, layout.viewport.pane.h / scale / 4);
    const MapBounds b = fogBounds();
    const std::int32_t px = body_->tileX();
    const std::int32_t py = body_->tileY();
    // Clamped so the centre stays on the level: a pan past the edge would
    // only pile up presses the way back has to undo.
    localPanX_ = std::clamp(localPanX_ + dx * stepX, b.minX - px, b.maxX - px);
    localPanY_ = std::clamp(localPanY_ + dy * stepY, b.minY - py, b.maxY - py);
}

void Session::adjustLocalMapZoom(int delta) {
    localMapZoom_ = std::clamp(localMapZoom_ + delta, 0, localMapZoomSteps() - 1);
}

void Session::centreLocalMap() {
    localPanX_ = 0;
    localPanY_ = 0;
}

LocalMapState Session::localMapState() const {
    LocalMapState state;
    state.tiles = tiles_.get();
    state.palette = &mapPalette_;
    state.fog = mapFogHere();
    state.fogRevision = mapFog_.revision();
    state.band = body_->band();
    state.bounds = fogBounds();
    state.zoom = localMapZoom_;
    const std::int32_t px = body_->tileX();
    const std::int32_t py = body_->tileY();
    state.centreX = static_cast<float>(px + localPanX_) + 0.5F;
    state.centreY = static_cast<float>(py + localPanY_) + 0.5F;
    state.playerX = static_cast<float>(body_->x()) / static_cast<float>(sim::kSubOne);
    state.playerY = static_cast<float>(body_->y()) / static_cast<float>(sim::kSubOne);
    state.yawBam = body_->yaw();
    state.openAmount = districtMapAnim_.value();
    state.readout = clockOf(timeOfDay_);
    state.alert = journalMapBanner();

    const bool below = inOutfallDungeon();
    if (below) {
        // THE OUTFALL, a floor at a time. The rooms are the dungeon's own
        // names (quests/dungeon_outfall.json), printed in the room. A floor,
        // never a "level": the game has no levels (owner ruling), and the
        // word on screen shouldn't hint at one. UPPER is the Grate Arm's
        // floor, LOWER the one down the stair.
        state.title = "THE OUTFALL";
        state.level = body_->band() == sim::outfall::kLevel1Band   ? "UPPER"
                      : body_->band() == sim::outfall::kLevel2Band ? "LOWER"
                                                                   : "";
        for (const sim::DungeonRoomDef& room : dungeonRaws_.rooms()) {
            if (room.band != body_->band()) {
                continue;
            }
            LocalMapMark mark;
            mark.kind = LocalMarkKind::Room;
            mark.name = room.name;
            mark.x = room.x0;
            mark.y = room.y0;
            mark.x1 = room.x1;
            mark.y1 = room.y1;
            state.marks.push_back(std::move(mark));
            if (room.x0 <= px && px <= room.x1 && room.y0 <= py && py <= room.y1) {
                state.where = room.name;
            }
        }
        if (body_->band() == sim::outfall::kLevel1Band) {
            state.marks.push_back(LocalMapMark{sim::outfall::kEntryTileX,
                                               sim::outfall::kEntryTileY, LocalMarkKind::Grate,
                                               "GRATE", 0, 0});
        }
        state.marks.push_back(LocalMapMark{sim::outfall::kStairTileX, sim::outfall::kStairTileY,
                                           LocalMarkKind::Stair, "STAIR", 0, 0});
        if (body_->band() == sim::outfall::kLevel2Band) {
            state.marks.push_back(LocalMapMark{sim::outfall::kExitTileX,
                                               sim::outfall::kExitTileY, LocalMarkKind::Lift,
                                               "LIFT", 0, 0});
        }
        sim::LeadSite site;
        std::string name;
        if (nextRoomBelow(dungeon_, dungeonRaws_, site, name) &&
            (site.x != px || site.y != py)) {
            state.hasBearing = true;
            state.bearingBam = sim::bearingTo(px, py, site.x, site.y);
            state.bearingName = name;
        }
        state.viewRefusal = "NO WARD MAP UNDER THE WARD.";
    } else {
        state.title = "THE DOCKS";
        state.where = placeLabel();
        // Doors: every authored door, printed where you've seen it.
        const std::vector<MapPlace>& places = mapPlaces();
        for (const MapPlace& place : places) {
            if (place.way) {
                continue;
            }
            state.marks.push_back(LocalMapMark{static_cast<std::int32_t>(place.anchorX),
                                               static_cast<std::int32_t>(place.anchorY),
                                               LocalMarkKind::Door, place.name, 0, 0});
        }
        const sim::PassageRaws& raws = passageRaws();
        for (const sim::PassageStage& stage : raws.stages()) {
            // The glyph says it; the place's own door name sits beside it.
            state.marks.push_back(
                LocalMapMark{stage.x, stage.y, LocalMarkKind::Stage, std::string(), 0, 0});
        }
        // People you know, where they stand now.
        const sim::SocialLedger& ledger = tavern_->dialogue().ledger();
        for (const sim::Actor& actor : tavern_->actors()) {
            if (actor.present() && ledger.knows(actor.id())) {
                state.people.push_back(LocalMapMark{actor.tileX(), actor.tileY(),
                                                    LocalMarkKind::Person, actor.name(), 0, 0});
            }
        }
        if (people_ != nullptr) {
            for (const sim::Memory& memory : ledger.memories()) {
                if (memory.actorId < sim::kWardSpeakerIdBase) {
                    continue;
                }
                const sim::WardActor* actor = people_->byId(memory.actorId - sim::kWardSpeakerIdBase);
                if (actor == nullptr || !actor->visible()) {
                    continue;
                }
                const sim::WardIdentity& who = people_->identity(actor->id);
                state.people.push_back(LocalMapMark{actor->x, actor->y, LocalMarkKind::Person,
                                                    who.name.empty() ? std::string("SOMEBODY")
                                                                     : who.name,
                                                    0, 0});
            }
        }
        // THE FOLLOWED BEARING (D8): the compass's one bearing.
        const PullTarget target = pullTarget();
        if (target.set) {
            const sim::CasebookRaws& book = rawsOf(target.book);
            if (static_cast<std::size_t>(target.lead) < book.leads().size()) {
                const sim::Lead& lead = book.leads()[static_cast<std::size_t>(target.lead)];
                if (lead.site.x != px || lead.site.y != py) {
                    state.hasBearing = true;
                    state.bearingBam = sim::bearingTo(px, py, lead.site.x, lead.site.y);
                    state.bearingName = lead.place;
                }
            }
        }
    }

    // SEEN, in whole percent: recounted when the fog or the band moves.
    if (state.fog != nullptr) {
        if (exploredRevision_ != mapFog_.revision() || exploredBand_ != body_->band()) {
            std::int64_t ground = 0;
            std::int64_t seen = 0;
            const sim::MapFogLayer& layer = *state.fog;
            for (std::int32_t y = layer.y0; y < layer.y0 + layer.h; ++y) {
                for (std::int32_t x = layer.x0; x < layer.x0 + layer.w; ++x) {
                    if (mapCellAt(*tiles_, x, y, body_->band()) == MapCell::Void) {
                        continue;
                    }
                    ++ground;
                    if (layer.revealed(x, y)) {
                        ++seen;
                    }
                }
            }
            exploredRevision_ = mapFog_.revision();
            exploredBand_ = body_->band();
            exploredPercent_ =
                ground > 0 ? static_cast<std::int32_t>(std::min<std::int64_t>(100, seen * 100 / ground))
                           : -1;
        }
        state.exploredPercent = exploredPercent_;
    }

    // The nav band, in the device's own words.
    if (promptDevice_ == InputDevice::Pad) {
        state.navPanKeys = std::string(kGlyphCross);
        state.navZoomKeys = "RS";
        state.navCentreKey = "A";
        state.navCloseKey = std::string(promptBackKey(promptDevice_));
        state.navViewKey = below ? std::string() : std::string("Y");
    } else {
        state.navPanKeys = std::string(kGlyphMoveKeys);
        state.navZoomKeys = "+ -";
        state.navCentreKey = "C";
        state.navCloseKey = std::string(promptLabel(controls_, Action::Map, promptDevice_));
        state.navViewKey = below ? std::string() : std::string("L");
    }
    return state;
}

MapScreenState Session::mapScreenState() const {
    MapScreenState screen;
    screen.view = mapView();
    if (screen.view == MapScreenView::Ward) {
        screen.ward = districtMapState();
    } else {
        screen.local = localMapState();
    }
    screen.confirm = passageConfirmState();
    return screen;
}

PassageConfirmState Session::passageConfirmState() const {
    PassageConfirmState c;
    if (!passageConfirmOpen_ || !districtMapOpen_ || mapView() != MapScreenView::Ward) {
        return c;
    }
    const sim::PassageRaws& raws = passageRaws();
    const PassagePlan plan = passagePlan();
    if (plan.refusal != sim::PassageRefusal::None || plan.to < 0 || plan.from < 0) {
        return c;
    }
    const sim::PassageStage& from = raws.stages()[static_cast<std::size_t>(plan.from)];
    const sim::PassageStage& to = raws.stages()[static_cast<std::size_t>(plan.to)];
    c.open = true;
    c.title = plan.quote.mode == sim::PassageMode::Boat ? "BY BOAT" : "BY CART";
    c.hand = from.hand;
    c.from = from.place;
    c.to = to.place;
    c.fare = sim::passageFareText(plan.quote.fare);
    c.hours = sim::passageHoursText(plan.quote.hours);
    c.arrive = clockOf(timeOfDay_ + plan.quote.hours * 3600);
    c.purse = std::to_string(tavern_->playerCoin() - plan.quote.fare) + " C";
    c.confirmKey = std::string(promptConfirmKey(promptDevice_));
    c.cancelKey = std::string(promptBackKey(promptDevice_));
    return c;
}

void Session::drawMapScreenInto(Framebuffer& target) const {
    drawMapScreen(target, mapScreenState(), &mapScreenCache_);
}

// ---------------------------------------------------------------------------
// PAID PASSAGE
// ---------------------------------------------------------------------------

const sim::PassageRaws& Session::passageRaws() const {
    if (!passageRaws_) {
        passageRaws_ = std::make_unique<sim::PassageRaws>(sim::PassageRaws::load(config_.contentDir));
    }
    return *passageRaws_;
}

Session::PassagePlan Session::passagePlan() const {
    PassagePlan plan;
    const sim::PassageRaws& raws = passageRaws();
    const std::vector<MapPlace>& places = mapPlaces();
    if (!raws.loaded() || places.empty()) {
        return plan;
    }
    const MapPlace& place =
        places[static_cast<std::size_t>(std::clamp(districtMapSelected_, 0,
                                                   static_cast<int>(places.size()) - 1))];
    plan.to = raws.stageAtPlace(place.name);
    plan.offered = plan.to >= 0;
    const std::int32_t px = body_->tileX();
    const std::int32_t py = body_->tileY();
    plan.from = sim::passageStageInHail(raws, px, py, body_->band());

    // IN A FIGHT: the wait page's own fight clauses -- on the floor, fists up,
    // an enemy at arm's length, a knife awake below.
    const std::string waitNo = waitRefusal();
    const bool fighting = tavern_->playerFloored() || tavern_->playerInBrawl() ||
                          waitNo == "NOT WITH AN ENEMY THIS CLOSE." ||
                          waitNo == "NOT WITH A KNIFE THIS CLOSE.";
    sim::PassageAsk ask;
    ask.from = plan.from;
    ask.to = plan.to;
    ask.coin = tavern_->playerCoin();
    ask.underground = inOutfallDungeon();
    ask.inCombat = fighting;
    // THE GUISE THAT FORBIDS IT: a face the Watch would know. Watermen and
    // carters run the ward's smuggled freight (DOCKS-GAZETTEER K20; the
    // carter rounds of sec. 2.7) and no hand takes a Watch face aboard.
    ask.watchKin = tavern_->presentedWatchKin();
    const std::vector<std::uint8_t> known = mapKnowledge();
    const int placeIndex = std::clamp(districtMapSelected_, 0, static_cast<int>(places.size()) - 1);
    ask.destinationKnown = static_cast<std::size_t>(placeIndex) < known.size() &&
                           known[static_cast<std::size_t>(placeIndex)] != kMapPlaceUnknown;
    plan.refusal = sim::passageRefusal(raws, ask);
    if (plan.from >= 0 && plan.to >= 0) {
        plan.quote = sim::passageQuote(raws, plan.from, plan.to);
    }
    const sim::PassageMode mode =
        plan.to >= 0 ? raws.stages()[static_cast<std::size_t>(plan.to)].mode
        : plan.from >= 0 ? raws.stages()[static_cast<std::size_t>(plan.from)].mode
                         : sim::PassageMode::Boat;
    std::string nearest;
    const int near = sim::passageNearestStage(raws, mode, px, py);
    if (near >= 0) {
        nearest = raws.stages()[static_cast<std::size_t>(near)].place;
    }
    plan.line = sim::passageRefusalLine(plan.refusal, mode, nearest);
    // AND EVERY DOOR THAT REFUSES A WALK REFUSES A RIDE: the man you're
    // carrying, the Watch crossing the room at you, the air, the water.
    if (plan.refusal == sim::PassageRefusal::None) {
        const std::string other = travelRefusal();
        if (!other.empty()) {
            plan.refusal = sim::PassageRefusal::InCombat;
            plan.line = other;
        }
    }
    return plan;
}

void Session::askPassage() {
    if (!districtMapOpen_ || mapView() != MapScreenView::Ward) {
        return;
    }
    const PassagePlan plan = passagePlan();
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiConfirm);
    }
    if (plan.refusal != sim::PassageRefusal::None) {
        if (!plan.line.empty()) {
            say(plan.line);
        }
        return;
    }
    passageConfirmOpen_ = true;
    passageConfirmTo_ = plan.to;
}

bool Session::askPassageTo(std::string_view placeName) {
    if (!districtMapOpen_) {
        toggleDistrictMap();
    }
    setMapView(MapScreenView::Ward);
    if (!selectDistrictMapPlace(placeName)) {
        return false;
    }
    askPassage();
    return passageConfirmOpen_;
}

void Session::cancelPassage() {
    passageConfirmOpen_ = false;
    passageConfirmTo_ = -1;
}

void Session::confirmPassage() {
    if (!passageConfirmOpen_ || !districtMapOpen_) {
        return;
    }
    // RE-ASKED ON THE PRESS: the purse and the room can change under a modal.
    const PassagePlan plan = passagePlan();
    passageConfirmOpen_ = false;
    if (plan.refusal != sim::PassageRefusal::None || plan.to != passageConfirmTo_ ||
        !plan.quote.exists) {
        if (!plan.line.empty()) {
            say(plan.line);
        }
        return;
    }
    const sim::PassageRaws& raws = passageRaws();
    const sim::PassageStage& to = raws.stages()[static_cast<std::size_t>(plan.to)];
    std::int32_t landX = 0;
    std::int32_t landY = 0;
    if (!travelStandable(*tiles_, to.x, to.y, to.band, &landX, &landY)) {
        say("NO GROUND TO STAND ON.");
        return;
    }
    if (audio_ != nullptr) {
        audio_->playOneShot(audio::SoundId::UiConfirm);
    }
    // 1. The page goes down first (the walk-travel's own order: a plate armed
    // under an open panel is eaten).
    districtMapOpen_ = false;
    // 2. THE FARE, then THE HOURS ON THE WATER (or the road), through the wait
    // machinery: the ward and everyone in it lives those hours.
    tavern_->setPlayerCoin(tavern_->playerCoin() - plan.quote.fare);
    skipSeconds(plan.quote.hours * 3600);
    placeBodyAt(landX, landY, to.band);
    // 3. Ashore facing the place you came for -- its door, where it has one.
    const int placeAt = mapPlaceIndex(to.place);
    if (placeAt >= 0) {
        const MapPlace& place = mapPlaces()[static_cast<std::size_t>(placeAt)];
        const std::int32_t doorX = static_cast<std::int32_t>(place.anchorX);
        const std::int32_t doorY = static_cast<std::int32_t>(place.anchorY);
        if (doorX != landX || doorY != landY) {
            body_->setYaw(sim::bearingTo(landX, landY, doorX, doorY));
        }
    }
    // 4. The threshold plate, armed by hand (a crossing whose walk was elided).
    const std::string_view ground = sim::docks::placeNameAt(landX, landY, to.band);
    lastPlaceName_.assign(!ground.empty() ? std::string(ground) : upperOf(to.place));
    placePlateName_ = lastPlaceName_;
    placePlateShowSteps_ = kPlacePlateShowSteps;
    // 5. The seam, and the line.
    dressInstantCut();
    stepMapFog();
    const std::string who = plan.quote.mode == sim::PassageMode::Boat
                                ? "THE WATERMAN PUTS YOU ASHORE AT "
                                : "THE CARTER SETS YOU DOWN AT ";
    say(who + upperOf(to.place) + ". " + travelClockText(timeOfDay_) + ".");
    syncPanelAnim();
}

}  // namespace granadad::render
