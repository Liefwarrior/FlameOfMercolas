// Scripted capture drivers: Phase 11 simple spells (--spell[=MODE]).
//
// Drives each of the five Phase 11 core spell showcases through real player
// verbs (`castSpell`, `stepMany`, `selectQuickSlot`, `giveItem`), verifying
// every simulation state transition so neither the capture nor the tests can
// pass on a visual stub:
//
//   light  -- dark Tarwalk (22:00), lantern anchor + Lantern Wisp -> lightOnPlayer rises
//   heal   -- injured player, bare-hand Knit the Skin -> HP trickles up, quick-bar visible
//   bolt   -- Docks street person 5 tiles ahead, knife anchor + Spark Bolt -> mid-flight bolt
//   calm   -- provoked Sailor brawling -> bottle anchor + Still the Blood clears brawl
//   frenzy -- peaceful Docks bystander -> bottle anchor + Stir the Bile enters Brawl
//   all    -- runs all five checks sequentially (for headless verification)
#include "scripted.hpp"

#include <cmath>

namespace granadad::render {

namespace {

/// Trains linkcraft up to a high level so scripted showcase casts open reliably
/// on the first try; if a rare 5% slip still lands on the seed, cools down and
/// retries up to 6 times through the real castSpell() verb.
bool castWithRetry(Session& session, std::string_view spellId) {
    sim::Tavern& tavern = session.tavern();
    const sim::Spell* def = tavern.spellbook().find(spellId);
    if (def == nullptr) {
        return false;
    }
    (void)tavern.dialogue().grimoire().learn(*def);
    // Equip by grimoire index through the real equipSpellAt door.
    const std::vector<sim::Spell>& known = tavern.dialogue().grimoire().spells();
    for (std::size_t i = 0; i < known.size(); ++i) {
        if (known[i].id == spellId) {
            (void)tavern.equipSpellAt(static_cast<std::int32_t>(i));
            break;
        }
    }
    // Give the scripted showcase caster solid linkcraft (12) cleanly without
    // triggering a synthetic skill-up toast over the showcase frame.
    if (tavern.dialogue().skills().level(sim::kCraftingSkill) < 12) {
        (void)tavern.dialogue().skills().setLevel(sim::kCraftingSkill, 12);
    }
    for (int attempt = 0; attempt < 6; ++attempt) {
        if (tavern.castCooldownLeft() > 0) {
            const std::int64_t waitSec = tavern.castCooldownLeft() + 2;
            const std::int32_t nextSec =
                static_cast<std::int32_t>((session.timeOfDay() + waitSec) % sim::kSecondsPerDay);
            tavern.skipTo(nextSec);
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

/// Finds a visible Docks street person with a clear cardinal line of `dist`
/// standable non-solid tiles in front of them, and returns the player stand tile
/// and facing yaw. Prefers `wantFighter` (Sailor/Thief for calm) or peaceful
/// non-fighter bystanders (for frenzy).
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
    // Pass 0 prefers open-sky ground streets (band == kSpawnBand, no roof overhead);
    // Pass 1 falls back to any visible band.
    for (int pass = 0; pass < 2; ++pass) {
        for (const sim::WardActor& actor : people.actors()) {
            if (!actor.visible() || !sim::isPerson(actor.type)) {
                continue;
            }
            if (actor.type == sim::WardType::MilitiaWatch) {
                continue;
            }
            if (pass == 0 && (actor.band != sim::docks::kSpawnBand ||
                              tiles.solid(actor.x, actor.y, actor.band + 1))) {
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
                if (pass == 0 && tiles.solid(sx, sy, actor.band + 1)) {
                    continue;
                }
                bool clear = true;
                for (std::int32_t k = 1; k < dist; ++k) {
                    const std::int32_t cx = actor.x + d[0] * k;
                    const std::int32_t cy = actor.y + d[1] * k;
                    if (tiles.solid(cx, cy, actor.band)) {
                        clear = false;
                        break;
                    }
                    // Ensure no bystander blocks the corridor between player and target.
                    if (people.boltTargetAt(cx * 256 + 128, cy * 256 + 128, actor.band, 110) !=
                        nullptr) {
                        clear = false;
                        break;
                    }
                }
                if (!clear) {
                    continue;
                }
                StreetShot shot;
                shot.actor = &actor;
                shot.standX = sx;
                shot.standY = sy;
                shot.band = actor.band;
                shot.yaw = cardinalToward(actor.x - sx, actor.y - sy);
                return shot;
            }
        }
    }
    return {};
}

bool runLightBeat(Session& session, SpellLineResult& out) {
    // Dark Tarwalk at 22:00 so the Lantern Wisp's warm pool is unmistakable.
    if (session.timeOfDay() / 3600 != 22) {
        session.skipToHour(22);
    }
    session.stepMany(sim::MoveInput{}, 2);
    (void)session.tavern().giveItem("lantern", 1);
    out.lightBefore = session.tavern().lightOnPlayer();
    const bool cast = castWithRetry(session, "lantern_wisp");
    session.stepMany(sim::MoveInput{}, 12);
    out.lightAfter = session.tavern().lightOnPlayer();
    out.lightCast = cast && session.tavern().playerLightLuminance() > 0 &&
                    out.lightAfter > out.lightBefore;
    return out.lightCast;
}

bool runHealBeat(Session& session, SpellLineResult& out) {
    session.tavern().injurePlayer(20);
    out.hpBefore = session.tavern().playerHp();
    const bool cast = castWithRetry(session, "knit_the_skin");
    (void)session.tavern().bindSpellToSlot(0, "knit_the_skin");
    // Step 11 seconds (660 movement steps) so dose #1 lands (+1 HP) while
    // doses #2-#4 remain live for rising gold heal motes.
    session.stepMany(sim::MoveInput{}, 660);
    out.hpAfter = session.tavern().playerHp();
    session.selectQuickSlot(0);
    session.stepMany(sim::MoveInput{}, 2);
    out.healCast = cast && out.hpAfter > out.hpBefore && session.tavern().playerHasHealTrickle();
    return out.healCast;
}

bool runBoltBeat(Session& session, SpellLineResult& out, bool stepToImpact) {
    const StreetShot shot = findStreetShot(session, 5, false, false);
    if (shot.actor == nullptr) {
        return false;
    }
    const std::int32_t targetId = shot.actor->id;
    session.placeBodyAt(shot.standX, shot.standY, shot.band);
    session.body().setYaw(shot.yaw);
    session.body().setPitch(0);
    session.stepMany(sim::MoveInput{}, 1);
    (void)session.tavern().giveItem("knife", 1);
    const std::int32_t hpBefore = session.people().byId(targetId)->hp;
    const bool cast = castWithRetry(session, "spark_bolt");
    if (!cast || session.tavern().bolts().empty()) {
        return false;
    }
    // Step 11 frames so the glowing amber bolt is ~2.5 tiles down the street mid-air.
    session.stepMany(sim::MoveInput{}, 11);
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
    StreetShot shot = findStreetShot(session, 4, true, false);
    if (shot.actor == nullptr) {
        shot = findStreetShot(session, 3, true, false);
    }
    if (shot.actor == nullptr) {
        return false;
    }
    const std::int32_t targetId = shot.actor->id;
    session.placeBodyAt(shot.standX, shot.standY, shot.band);
    session.body().setYaw(shot.yaw);
    session.body().setPitch(0);
    session.stepMany(sim::MoveInput{}, 1);
    (void)session.tavern().giveItem("knife", 1);
    (void)session.tavern().giveItem("bottle", 1);

    // 1. Provoke the Sailor into a real street brawl via Spark Bolt.
    if (!castWithRetry(session, "spark_bolt")) {
        return false;
    }
    for (int s = 0; s < 45 && !session.tavern().bolts().empty(); ++s) {
        session.stepMany(sim::MoveInput{}, 1);
    }
    const sim::WardActor* provoked = session.people().byId(targetId);
    if (provoked == nullptr || provoked->fightUntil <= 0) {
        return false;
    }

    // 2. Re-aim at the Sailor's live tile and cast Still the Blood (Calm).
    const sim::Angle aimNow =
        cardinalToward(provoked->x - session.body().tileX(), provoked->y - session.body().tileY());
    session.body().setYaw(aimNow);
    session.stepMany(sim::MoveInput{}, 1);
    if (!castWithRetry(session, "still_the_blood")) {
        return false;
    }
    for (int s = 0; s < 45 && !session.tavern().bolts().empty(); ++s) {
        session.stepMany(sim::MoveInput{}, 1);
    }
    session.stepMany(sim::MoveInput{}, 10);
    const sim::WardActor* calmed = session.people().byId(targetId);
    out.calmCleared = calmed != nullptr && calmed->fightUntil == 0 &&
                      session.people().moraleOffsetOf(targetId) > 0;
    return out.calmCleared;
}

bool runFrenzyBeat(Session& session, SpellLineResult& out) {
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
    (void)session.tavern().giveItem("bottle", 1);
    if (!castWithRetry(session, "stir_the_bile")) {
        return false;
    }
    for (int s = 0; s < 45 && !session.tavern().bolts().empty(); ++s) {
        session.stepMany(sim::MoveInput{}, 1);
    }
    // Step 1 full simulated second so WardPopulation::tick() runs selectPolicy -> Brawl.
    session.stepMany(sim::MoveInput{}, 62);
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
    // "all": exercise every core Phase 11 crafting end-to-end.
    (void)runLightBeat(session, out);
    (void)runHealBeat(session, out);
    (void)runBoltBeat(session, out, true);
    (void)runCalmBeat(session, out);
    (void)runFrenzyBeat(session, out);
    return out;
}

}  // namespace granadad::render
