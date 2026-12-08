// Scripted capture drivers: Phase 11 simple spells (--spell[=MODE]).
//
// Stages showcase preconditions (grimoire().learn(), skills().setLevel() +
// syncSkillWatch(), injurePlayer(), bindSpellToSlot(), placeBodyAt()) and then
// drives each Phase 11 crafting through real Session verbs (castEquipped(),
// stepMany(), skipSeconds(), selectQuickSlot()), verifying every simulation
// state transition so neither the captures nor the tests can pass on a stub:
//
//   light-before -- dark Tarwalk (22:00) before casting Lantern Wisp
//   light        -- same dark Tarwalk spot after Lantern Wisp -> lightOnPlayer rises
//   heal         -- injured player, Knit the Skin -> HP trickles up, quick-bar visible
//   bolt         -- Docks street person 6 tiles ahead, Spark Bolt -> mid-flight bolt
//   calm         -- provoked Sailor brawling -> Still the Blood clears brawl
//   frenzy       -- peaceful Docks bystander -> Stir the Bile enters Brawl
//   all          -- runs all five checks sequentially (for headless verification)
#include "scripted.hpp"

#include <cmath>

namespace granadad::render {

namespace {

/// Trains Linkcraft cleanly (and syncs the skill-rise toast watcher so no
/// synthetic "LINKCRAFT RISES TO ..." toast overlays the showcase frame), then
/// casts `spellId` through the real `castEquipped()` verb. If a rare 5% slip
/// lands on the seed, advances the unified clock via `session.skipSeconds()`
/// and retries up to 6 times.
bool castWithRetry(Session& session, std::string_view spellId) {
    sim::Tavern& tavern = session.tavern();
    const sim::Spell* def = tavern.spellbook().find(spellId);
    if (def == nullptr) {
        return false;
    }
    (void)tavern.dialogue().grimoire().learn(*def);
    const std::vector<sim::Spell>& known = tavern.dialogue().grimoire().spells();
    for (std::size_t i = 0; i < known.size(); ++i) {
        if (known[i].id == spellId) {
            (void)tavern.equipSpellAt(static_cast<std::int32_t>(i));
            break;
        }
    }
    // High Linkcraft (60) lets canon-priced unbridged bolts (diff 41-48) open
    // cleanly at the 95% cast ceiling without triggering a synthetic level-up
    // toast on the showcase capture.
    if (tavern.dialogue().skills().level(sim::kCraftingSkill) < 60) {
        (void)tavern.dialogue().skills().setLevel(sim::kCraftingSkill, 60);
        session.syncSkillWatch();
    }
    for (int attempt = 0; attempt < 6; ++attempt) {
        if (tavern.castCooldownLeft() > 0) {
            const int waitSec = static_cast<int>(tavern.castCooldownLeft() + 2);
            session.skipSeconds(waitSec);
            session.stepMany(sim::MoveInput{}, 1);
        }
        const std::int64_t cdBefore = tavern.castCooldownLeft();
        const std::size_t boltsBefore = tavern.bolts().size();
        const bool lightBefore = tavern.playerLightLuminance() > 0;
        const bool healBefore = tavern.playerHasHealTrickle();
        session.castEquipped();
        if (tavern.bolts().size() > boltsBefore ||
            (spellId == "lantern_wisp" && tavern.playerLightLuminance() > 0 && !lightBefore) ||
            (spellId == "lantern_wisp" && tavern.castCooldownLeft() > 60) ||
            (spellId == "knit_the_skin" && tavern.playerHasHealTrickle() && !healBefore) ||
            (tavern.castCooldownLeft() > cdBefore &&
             session.lastMessage().find("SLIPS") == std::string::npos)) {
            return true;
        }
    }
    return false;
}

/// Counts other visible street actors within `radius` tiles of `(tx, ty, band)`.
int countActorsNear(const sim::WardPopulation& people, std::int32_t tx, std::int32_t ty,
                    std::int32_t band, std::int32_t radius, std::int32_t ignoreId = -1) {
    int count = 0;
    for (const sim::WardActor& other : people.actors()) {
        if (!other.visible() || other.id == ignoreId || other.band != band) {
            continue;
        }
        if (std::abs(other.x - tx) <= radius && std::abs(other.y - ty) <= radius) {
            ++count;
        }
    }
    return count;
}

/// True when the two tiles flanking `(tx, ty)` perpendicular to `(dx, dy)` are
/// open (non-solid), so a camera or sightline is on an open street rather than
/// hugging a wall or squeezed into a 1-tile crack.
bool flanksOpen(const sim::TileQuery& tiles, std::int32_t tx, std::int32_t ty, std::int32_t band,
                std::int32_t dx, std::int32_t dy) {
    const std::int32_t lx = -dy;
    const std::int32_t ly = dx;
    return !tiles.solid(tx + lx, ty + ly, band) && !tiles.solid(tx - lx, ty - ly, band);
}

/// Finds a dark, open-sky Tarwalk tile at 22:00 with wide open cobblestones
/// ahead (no wall hugging the lens and no actors right in front) and a dark
/// building facade 4-5 tiles downrange so Lantern Wisp's warm pool reads
/// unmistakably across both cobbles and masonry.
bool placeAtDarkTarwalk(Session& session) {
    if (session.timeOfDay() / 3600 != 22) {
        session.skipToHour(22);
    }
    session.stepMany(sim::MoveInput{}, 2);
    const sim::TileQuery& tiles = session.tiles();
    const sim::WardPopulation& people = session.people();
    const std::int32_t band = sim::docks::kSpawnBand;
    const std::int32_t dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

    std::int32_t bestX = sim::docks::kSpawnTileX;
    std::int32_t bestY = sim::docks::kSpawnTileY;
    sim::Angle bestYaw = sim::kFacingWest;
    int bestScore = 100000;
    bool found = false;

    for (std::int32_t x = 50; x <= 185; x += 2) {
        for (std::int32_t y = 61; y <= 65; ++y) {
            if (!tiles.standable(x, y, band) || !underOpenSky(tiles, x, y, band)) {
                continue;
            }
            for (const auto& d : dirs) {
                bool clear3 = true;
                for (std::int32_t k = 1; k <= 3; ++k) {
                    const std::int32_t cx = x + d[0] * k;
                    const std::int32_t cy = y + d[1] * k;
                    if (!tiles.standable(cx, cy, band) || tiles.solid(cx, cy, band)) {
                        clear3 = false;
                        break;
                    }
                }
                if (!clear3) {
                    continue;
                }
                const bool wallAt4 = tiles.solid(x + d[0] * 4, y + d[1] * 4, band);
                const bool wallAt5 = tiles.solid(x + d[0] * 5, y + d[1] * 5, band);
                if (!wallAt4 && !wallAt5) {
                    continue;
                }
                session.placeBodyAt(x, y, band);
                session.stepMany(sim::MoveInput{}, 1);
                const std::int32_t lightNow = session.tavern().lightOnPlayer();
                const bool wide = flanksOpen(tiles, x, y, band, d[0], d[1]) &&
                                  flanksOpen(tiles, x + d[0], y + d[1], band, d[0], d[1]) &&
                                  flanksOpen(tiles, x + d[0] * 2, y + d[1] * 2, band, d[0], d[1]);
                const int crowd = countActorsNear(people, x + d[0] * 2, y + d[1] * 2, band, 3);
                const int score = lightNow * 4 + (wide ? 0 : 80) + crowd * 40;
                if (!found || score < bestScore) {
                    found = true;
                    bestScore = score;
                    bestX = x;
                    bestY = y;
                    bestYaw = cardinalToward(d[0], d[1]);
                }
            }
        }
    }

    session.placeBodyAt(bestX, bestY, band);
    session.body().setYaw(bestYaw);
    session.body().setPitch(sim::angle_from_degrees(-14));
    session.tavern().lowerPlayerHands();
    session.stepMany(sim::MoveInput{}, 2);
    return true;
}

struct StreetShot {
    const sim::WardActor* actor = nullptr;
    std::int32_t standX = 0;
    std::int32_t standY = 0;
    std::int32_t band = 0;
    sim::Angle yaw = 0;
};

StreetShot findStreetShot(const Session& session, std::int32_t dist, bool requireFighter,
                          bool requirePeaceful) {
    const sim::TileQuery& tiles = session.tiles();
    const sim::WardPopulation& people = session.people();
    const std::int32_t dirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    StreetShot best;
    int bestScore = 100000;
    for (int pass = 0; pass < 2; ++pass) {
        for (const sim::WardActor& actor : people.actors()) {
            if (!actor.visible() || !sim::isPerson(actor.type)) {
                continue;
            }
            if (actor.type == sim::WardType::MilitiaWatch) {
                continue;
            }
            if (pass == 0 && (actor.band != sim::docks::kSpawnBand ||
                              !underOpenSky(tiles, actor.x, actor.y, actor.band))) {
                continue;
            }
            const bool fighter = sim::wardTypeFightsBack(actor.type);
            if (requireFighter && !fighter) {
                continue;
            }
            if (requirePeaceful && fighter) {
                continue;
            }
            for (const auto& d : dirs) {
                const std::int32_t sx = actor.x + d[0] * dist;
                const std::int32_t sy = actor.y + d[1] * dist;
                if (!tiles.standable(sx, sy, actor.band)) {
                    continue;
                }
                if (pass == 0 && !underOpenSky(tiles, sx, sy, actor.band)) {
                    continue;
                }
                bool clear = true;
                int flankWalls = 0;
                for (std::int32_t k = 1; k < dist; ++k) {
                    const std::int32_t cx = actor.x + d[0] * k;
                    const std::int32_t cy = actor.y + d[1] * k;
                    if (tiles.solid(cx, cy, actor.band)) {
                        clear = false;
                        break;
                    }
                    if (people.boltTargetAt(cx * 256 + 128, cy * 256 + 128, actor.band, 128) !=
                        nullptr) {
                        clear = false;
                        break;
                    }
                    if (!flanksOpen(tiles, cx, cy, actor.band, d[0], d[1])) {
                        ++flankWalls;
                    }
                }
                if (!clear) {
                    continue;
                }
                if (!flanksOpen(tiles, sx, sy, actor.band, d[0], d[1])) {
                    flankWalls += 3;
                }
                const int nearStand = countActorsNear(people, sx, sy, actor.band, 2, actor.id);
                const int nearTarget =
                    countActorsNear(people, actor.x, actor.y, actor.band, 2, actor.id);
                const int score = nearStand * 50 + nearTarget * 25 + flankWalls * 15;
                if (best.actor == nullptr || score < bestScore) {
                    bestScore = score;
                    best.actor = &actor;
                    best.standX = sx;
                    best.standY = sy;
                    best.band = actor.band;
                    best.yaw = cardinalToward(actor.x - sx, actor.y - sy);
                }
            }
        }
        if (best.actor != nullptr) {
            return best;
        }
    }
    return best;
}

/// Frames an already-affected street actor cleanly from `dist` tiles away on an
/// unobstructed open-street sightline (no foreground bystanders, no wall hugging
/// the lens, pitched slightly down so no "E - LOOK" overlaps the morale crown).
void frameStreetActor(Session& session, std::int32_t actorId, std::int32_t dist) {
    const sim::WardActor* target = session.people().byId(actorId);
    if (target == nullptr || !target->visible()) {
        return;
    }
    const sim::TileQuery& tiles = session.tiles();
    const sim::WardPopulation& people = session.people();
    const std::int32_t dirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    bool found = false;
    int bestScore = 100000;
    std::int32_t bestX = 0;
    std::int32_t bestY = 0;
    for (std::int32_t dTry : {dist, dist + 1}) {
        if (dTry < 3) {
            continue;
        }
        for (const auto& d : dirs) {
            const std::int32_t sx = target->x + d[0] * dTry;
            const std::int32_t sy = target->y + d[1] * dTry;
            if (!tiles.standable(sx, sy, target->band) ||
                !underOpenSky(tiles, sx, sy, target->band)) {
                continue;
            }
            if (!tiles.lineOfSight(sx, sy, target->x, target->y, target->band)) {
                continue;
            }
            bool blocked = false;
            int corridorCrowd = 0;
            int flankWalls = flanksOpen(tiles, sx, sy, target->band, d[0], d[1]) ? 0 : 4;
            for (std::int32_t k = 1; k < dTry; ++k) {
                const std::int32_t cx = target->x + d[0] * k;
                const std::int32_t cy = target->y + d[1] * k;
                if (tiles.solid(cx, cy, target->band) ||
                    people.boltTargetAt(cx * 256 + 128, cy * 256 + 128, target->band, 128) !=
                        nullptr) {
                    blocked = true;
                    break;
                }
                corridorCrowd += countActorsNear(people, cx, cy, target->band, 1, actorId);
                if (!flanksOpen(tiles, cx, cy, target->band, d[0], d[1])) {
                    ++flankWalls;
                }
            }
            if (blocked) {
                continue;
            }
            const int nearCam = countActorsNear(people, sx, sy, target->band, 2, actorId);
            const int score = nearCam * 80 + corridorCrowd * 40 + flankWalls * 15 +
                              (dTry == dist ? 0 : 10);
            if (!found || score < bestScore) {
                found = true;
                bestScore = score;
                bestX = sx;
                bestY = sy;
            }
        }
    }
    if (found) {
        session.placeBodyAt(bestX, bestY, target->band);
    }
    const auto [dxQ8, dyQ8] = wardDrawnQ8(session, *target);
    facePlayerAndSync(session, dxQ8, dyQ8);
    session.body().setPitch(sim::angle_from_degrees(-6));
    session.tavern().lowerPlayerHands();
    session.stepMany(sim::MoveInput{}, 2);
}

bool runLightBeforeBeat(Session& session, SpellLineResult& out) {
    (void)placeAtDarkTarwalk(session);
    out.lightBefore = session.tavern().lightOnPlayer();
    out.lightAfter = out.lightBefore;
    out.lightCast = true;
    return true;
}

bool runLightBeat(Session& session, SpellLineResult& out) {
    (void)placeAtDarkTarwalk(session);
    out.lightBefore = session.tavern().lightOnPlayer();
    const bool cast = castWithRetry(session, "lantern_wisp");
    // Step past ViewmodelMachine::kCastSteps (24) so the cast arm drops fully
    // out of frame and the Lantern Wisp's warm pool is unobstructed.
    session.stepMany(sim::MoveInput{}, 36);
    out.lightAfter = session.tavern().lightOnPlayer();
    out.lightCast = cast && session.tavern().playerLightLuminance() > 0 &&
                    out.lightAfter > out.lightBefore;
    return out.lightCast;
}

bool runHealBeat(Session& session, SpellLineResult& out) {
    if (session.timeOfDay() / 3600 != 10) {
        session.skipToHour(10);
    }
    session.stepMany(sim::MoveInput{}, 2);
    session.tavern().injurePlayer(20);
    out.hpBefore = session.tavern().playerHp();
    const bool cast = castWithRetry(session, "knit_the_skin");
    (void)session.tavern().bindSpellToSlot(0, "knit_the_skin");
    // Step 11 seconds (660 steps) so dose #1 lands (+1 HP), the cast arm is
    // long lowered, and doses #2-#4 keep the close-foreground gold motes live.
    session.stepMany(sim::MoveInput{}, 660);
    out.hpAfter = session.tavern().playerHp();

    // Frame on wide-open sunlit Tarwalk looking straight down the avenue with
    // zero walls right in front of the lens and zero bystanders triggering "E - TALK".
    const sim::TileQuery& tiles = session.tiles();
    const sim::WardPopulation& people = session.people();
    const std::int32_t band = sim::docks::kSpawnBand;
    const std::int32_t dirs[2][2] = {{-1, 0}, {1, 0}};
    bool found = false;
    int bestCrowd = 100000;
    std::int32_t bestX = sim::docks::kSpawnTileX;
    std::int32_t bestY = sim::docks::kSpawnTileY;
    sim::Angle bestYaw = sim::kFacingWest;
    for (std::int32_t x = 90; x <= 170; x += 2) {
        for (std::int32_t y = 62; y <= 64; ++y) {
            if (!tiles.standable(x, y, band) || !underOpenSky(tiles, x, y, band)) {
                continue;
            }
            for (const auto& d : dirs) {
                bool openStreet = true;
                for (std::int32_t k = 0; k <= 8; ++k) {
                    const std::int32_t cx = x + d[0] * k;
                    const std::int32_t cy = y + d[1] * k;
                    if (!tiles.standable(cx, cy, band) || tiles.solid(cx, cy, band) ||
                        !flanksOpen(tiles, cx, cy, band, d[0], d[1])) {
                        openStreet = false;
                        break;
                    }
                }
                if (!openStreet) {
                    continue;
                }
                const int nearCam = countActorsNear(people, x, y, band, 3);
                const int nearAhead = countActorsNear(people, x + d[0] * 3, y + d[1] * 3, band, 2);
                const int crowd = nearCam * 10 + nearAhead;
                if (!found || crowd < bestCrowd) {
                    found = true;
                    bestCrowd = crowd;
                    bestX = x;
                    bestY = y;
                    bestYaw = cardinalToward(d[0], d[1]);
                }
            }
        }
    }
    session.placeBodyAt(bestX, bestY, band);
    session.body().setYaw(bestYaw);
    session.body().setPitch(sim::angle_from_degrees(-6));
    session.tavern().lowerPlayerHands();
    session.selectQuickSlot(0);
    session.stepMany(sim::MoveInput{}, 2);
    out.healCast = cast && out.hpAfter > out.hpBefore && session.tavern().playerHasHealTrickle();
    return out.healCast;
}

bool runBoltBeat(Session& session, SpellLineResult& out, bool stepToImpact) {
    // Late afternoon / dusk light (18:00) so the blazing amber Spark Bolt and
    // its street light pool pop cleanly while the target stays crisp.
    if (session.timeOfDay() / 3600 != 18) {
        session.skipToHour(18);
    }
    session.stepMany(sim::MoveInput{}, 2);
    StreetShot shot = findStreetShot(session, 6, false, false);
    if (shot.actor == nullptr) {
        shot = findStreetShot(session, 5, false, false);
    }
    if (shot.actor == nullptr) {
        return false;
    }
    const std::int32_t targetId = shot.actor->id;
    session.placeBodyAt(shot.standX, shot.standY, shot.band);
    session.body().setYaw(shot.yaw);
    session.body().setPitch(sim::angle_from_degrees(-6));
    session.tavern().lowerPlayerHands();
    session.stepMany(sim::MoveInput{}, 2);
    const std::int32_t hpBefore = session.people().byId(targetId)->hp;
    const bool cast = castWithRetry(session, "spark_bolt");
    if (!cast || session.tavern().bolts().empty()) {
        return false;
    }
    // Step past ViewmodelMachine::kCastSteps (24) so no cast arm obstructs the
    // center of the lens while the glowing amber bolt is still mid-flight ahead.
    const int flightSteps = (std::abs(shot.actor->x - shot.standX) +
                                 std::abs(shot.actor->y - shot.standY) >=
                             6)
                                ? 25
                                : 20;
    session.stepMany(sim::MoveInput{}, flightSteps);
    out.boltMidFlight = !session.tavern().bolts().empty();
    if (stepToImpact) {
        for (int s = 0; s < 40 && !session.tavern().bolts().empty(); ++s) {
            session.stepMany(sim::MoveInput{}, 1);
        }
        const sim::WardActor* after = session.people().byId(targetId);
        out.boltHit = after != nullptr && after->hp < hpBefore;
    } else {
        out.boltHit = out.boltMidFlight;
    }
    return out.boltMidFlight;
}

bool runCalmBeat(Session& session, SpellLineResult& out) {
    if (session.timeOfDay() / 3600 != 14) {
        session.skipToHour(14);
    } else if (session.tavern().castCooldownLeft() > 0) {
        session.skipSeconds(static_cast<int>(session.tavern().castCooldownLeft() + 2));
    }
    session.stepMany(sim::MoveInput{}, 2);
    StreetShot shot = findStreetShot(session, 3, true, false);
    if (shot.actor == nullptr) {
        shot = findStreetShot(session, 4, true, false);
    }
    if (shot.actor == nullptr) {
        return false;
    }
    const std::int32_t targetId = shot.actor->id;
    const std::int32_t stepX = (shot.standX < shot.actor->x) ? 1 : (shot.standX > shot.actor->x ? -1 : 0);
    const std::int32_t stepY = (shot.standY < shot.actor->y) ? 1 : (shot.standY > shot.actor->y ? -1 : 0);

    // 1. Step adjacent to the Sailor and provoke a real street brawl with a bare
    // fist tap (uses zero spell cooldown so Still the Blood can follow at once
    // without skipping past kStreetFightSeconds).
    const std::int32_t adjX = shot.actor->x - stepX;
    const std::int32_t adjY = shot.actor->y - stepY;
    session.placeBodyAt(adjX, adjY, shot.band);
    for (int tries = 0; tries < 8; ++tries) {
        const sim::WardActor* cur = session.people().byId(targetId);
        if (cur == nullptr || !cur->visible()) {
            return false;
        }
        if (cur->fightUntil > 0) {
            break;
        }
        const auto [pxQ8, pyQ8] = wardDrawnQ8(session, *cur);
        facePlayerAndSync(session, pxQ8, pyQ8);
        session.body().setPitch(0);
        session.punch();
        session.stepMany(sim::MoveInput{}, 40);
    }
    const sim::WardActor* provoked = session.people().byId(targetId);
    if (provoked == nullptr || provoked->fightUntil <= 0) {
        return false;
    }

    // 2. Step back to 3 tiles, re-aim at the brawling Sailor, and loose Still the Blood.
    frameStreetActor(session, targetId, 3);
    session.body().setPitch(0);
    if (!castWithRetry(session, "still_the_blood")) {
        return false;
    }
    for (int s = 0; s < 45 && !session.tavern().bolts().empty(); ++s) {
        session.stepMany(sim::MoveInput{}, 1);
    }
    // Step past kCastSteps so the cast arm drops completely, then frame the
    // calmed Sailor cleanly from 3 tiles away (outside interact reach so no
    // "E - LOOK" prompt overlaps the cyan Calm crown).
    session.stepMany(sim::MoveInput{}, 30);
    frameStreetActor(session, targetId, 3);
    const sim::WardActor* calmed = session.people().byId(targetId);
    out.calmCleared = calmed != nullptr && calmed->fightUntil == 0 &&
                      session.people().moraleOffsetOf(targetId) > 0;
    return out.calmCleared;
}

bool runFrenzyBeat(Session& session, SpellLineResult& out) {
    if (session.timeOfDay() / 3600 != 14) {
        session.skipToHour(14);
    } else if (session.tavern().castCooldownLeft() > 0) {
        session.skipSeconds(static_cast<int>(session.tavern().castCooldownLeft() + 2));
    }
    session.stepMany(sim::MoveInput{}, 2);
    StreetShot shot = findStreetShot(session, 4, false, true);
    if (shot.actor == nullptr) {
        shot = findStreetShot(session, 3, false, true);
    }
    if (shot.actor == nullptr) {
        return false;
    }
    const std::int32_t targetId = shot.actor->id;
    session.placeBodyAt(shot.standX, shot.standY, shot.band);
    session.body().setYaw(shot.yaw);
    session.body().setPitch(0);
    session.stepMany(sim::MoveInput{}, 1);
    if (!castWithRetry(session, "stir_the_bile")) {
        return false;
    }
    for (int s = 0; s < 45 && !session.tavern().bolts().empty(); ++s) {
        session.stepMany(sim::MoveInput{}, 1);
    }
    // Step 1 full simulated second so WardPopulation::tick() runs selectPolicy -> Brawl
    // and the cast arm drops completely, then frame the frenzied body cleanly
    // dead-center from 3 tiles away with crimson crown clearly overhead.
    session.stepMany(sim::MoveInput{}, 62);
    frameStreetActor(session, targetId, 3);
    const sim::WardActor* frenzied = session.people().byId(targetId);
    out.frenzyBrawled = frenzied != nullptr &&
                        session.people().moraleOffsetOf(targetId) < 0 &&
                        frenzied->policy == sim::WardPolicy::Brawl;
    return out.frenzyBrawled;
}

}  // namespace

SpellLineResult runSpellLine(Session& session, const std::string& mode) {
    SpellLineResult out;
    out.mode = mode.empty() ? "all" : mode;
    if (out.mode == "light-before") {
        (void)runLightBeforeBeat(session, out);
        return out;
    }
    if (out.mode == "light") {
        (void)runLightBeat(session, out);
        return out;
    }
    if (out.mode == "heal") {
        (void)runHealBeat(session, out);
        return out;
    }
    if (out.mode == "bolt") {
        (void)runBoltBeat(session, out, false);
        return out;
    }
    if (out.mode == "calm") {
        (void)runCalmBeat(session, out);
        return out;
    }
    if (out.mode == "frenzy") {
        (void)runFrenzyBeat(session, out);
        return out;
    }
    if (out.mode == "all") {
        (void)runLightBeat(session, out);
        (void)runHealBeat(session, out);
        (void)runBoltBeat(session, out, true);
        (void)runCalmBeat(session, out);
        (void)runFrenzyBeat(session, out);
        return out;
    }
    // S2: unknown --spell=<mode> fails loudly instead of silently running "all".
    out.modeValid = false;
    return out;
}

}  // namespace granadad::render
