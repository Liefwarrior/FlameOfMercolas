// Phase 11: Simple Spells -- schema & canon cost wall (R2), vitality floor
// across all spells (R1), wind cost & WIT-scaled cooldown (S6/S9), LIGHT
// stealth coupling in Gull + street WardPopulation (B3), smooth Q8 ScenePointLight
// out of dynamicLamps (B2), translucent impact veils (N1), fixed-point
// SpellBolt physics (wall position, diagonal corner S5, full-range street hit
// B4, self-hit immunity, range expiry, single multi-component bolt S4), MORALE
// binary Calm/Frenzy on Gull + street + rout suppression + Calm fight
// classification across punch/swing/touch-cast (B1/S3/S9), hardened SP v1 &
// WM v1 codecs (S8), conditional hash-fold baseline isolation proof (R4/B5),
// and twin-Session determinism (sim + codec + 3D sceneHash).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render3d/scene_rig.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/engine.hpp"
#include "granadad/sim/fatigue.hpp"
#include "granadad/sim/spellbook.hpp"
#include "granadad/sim/spellforge.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/tile_query.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/world_hash.hpp"

namespace content = granadad::content;
namespace render = granadad::render;
namespace render3d = granadad::render3d;
using namespace granadad::sim;

namespace {

content::World& docksWorld() {
    static content::World world =
        content::loadWorldFile(content::contentDir() / "maps" / "baked" / "docks_surface.trojsav");
    return world;
}

const TileQuery& docksTiles() {
    static const TileQuery tiles(docksWorld());
    return tiles;
}

SpellComponent makeComp(std::string effect, std::string mode, std::int32_t mag,
                        std::int32_t dur, std::string param = {}) {
    SpellComponent c;
    c.effect = std::move(effect);
    c.mode = std::move(mode);
    c.magnitude = mag;
    c.durationTicks = dur;
    c.param = std::move(param);
    return c;
}

bool castUntilSuccess(Tavern& tavern, std::string_view spellId, std::int32_t skillLevel = 60,
                      render::Session* session = nullptr) {
    const Spell* spell = tavern.spellbook().find(spellId);
    if (spell == nullptr) {
        return false;
    }
    (void)tavern.dialogue().grimoire().learn(*spell);
    const std::vector<Spell>& known = tavern.dialogue().grimoire().spells();
    for (std::size_t i = 0; i < known.size(); ++i) {
        if (known[i].id == spellId) {
            (void)tavern.equipSpellAt(static_cast<std::int32_t>(i));
            break;
        }
    }
    if (tavern.dialogue().skills().level(kCraftingSkill) < skillLevel) {
        (void)tavern.dialogue().skills().setLevel(kCraftingSkill, skillLevel);
    }
    const std::int32_t neededWind = spellWindCost(*spell);
    for (int i = 0; i < 8; ++i) {
        if (tavern.castCooldownLeft() > 0) {
            const int waitSec = static_cast<int>(tavern.castCooldownLeft() + 2);
            if (session != nullptr) {
                session->skipSeconds(waitSec);
            } else {
                const std::int32_t targetSec =
                    static_cast<std::int32_t>((tavern.timeOfDay() + waitSec) % kSecondsPerDay);
                tavern.skipTo(targetSec);
            }
        }
        // Recover wind through standing fatigue ticks if prior casts spent the pool.
        for (int r = 0;
             r < 600 &&
             (tavern.playerWinded() || tavern.playerFatigue().currentPoints() < neededWind);
             ++r) {
            tavern.stepPlayerFatigue(false, false);
        }
        const Tavern::CastResult res = tavern.playerCastEquipped();
        if (res.cast) {
            return true;
        }
    }
    return false;
}

std::uint64_t hashTavern(const Tavern& tavern) {
    HashSink sink(0x5011ULL);
    tavern.hash_into(sink);
    return sink.finished();
}

std::uint64_t hashPopulation(const WardPopulation& people) {
    HashSink sink(0x5012ULL);
    people.hash_into(sink);
    return sink.finished();
}

/// Minimal PhasedEngine wrapper driving Tavern ticks and movement steps cleanly.
struct GullHarness {
    PhasedEngine engine;
    Tavern* tavern = nullptr;

    GullHarness(std::int32_t startSec, std::uint64_t seed) : engine(seed, docksWorld()) {
        auto t = std::make_unique<Tavern>(docksTiles(), startSec, seed, content::contentDir());
        tavern = t.get();
        engine.register_system(std::move(t));
        engine.boot();
    }

    void runSeconds(int seconds) {
        for (int s = 0; s < seconds; ++s) {
            for (int step = 0; step < kStepsPerSecond; ++step) {
                tavern->stepMovement();
            }
            engine.tick();
        }
    }
};

/// Minimal PhasedEngine wrapper driving WardPopulation ticks cleanly.
struct WardHarness {
    PhasedEngine engine;
    WardPopulation* people = nullptr;

    WardHarness(std::int32_t startSec, std::uint64_t seed) : engine(seed, docksWorld()) {
        auto p = std::make_unique<WardPopulation>(docksTiles(), startSec, seed,
                                                  content::contentDir());
        people = p.get();
        engine.register_system(std::move(p));
        engine.boot();
    }

    void runSeconds(int seconds) {
        for (int s = 0; s < seconds; ++s) {
            engine.tick();
        }
    }
};

/// Finds a non-solid cardinal tile `dist` tiles away from `(tx, ty, band)` and
/// returns `(sx, sy, yawFacingTarget)` or false if none exists.
bool cardinalStandNear(std::int32_t tx, std::int32_t ty, std::int32_t band, std::int32_t dist,
                       std::int32_t& sxOut, std::int32_t& syOut, Angle& yawOut) {
    const std::int32_t offsets[4][3] = {
        {0, 1, kFacingNorth}, {0, -1, kFacingSouth}, {1, 0, kFacingWest}, {-1, 0, kFacingEast}};
    for (const auto& o : offsets) {
        const std::int32_t sx = tx + o[0] * dist;
        const std::int32_t sy = ty + o[1] * dist;
        if (!docksTiles().standable(sx, sy, band)) {
            continue;
        }
        bool clear = true;
        for (std::int32_t k = 1; k < dist; ++k) {
            if (docksTiles().solid(tx + o[0] * k, ty + o[1] * k, band)) {
                clear = false;
                break;
            }
        }
        if (clear) {
            sxOut = sx;
            syOut = sy;
            yawOut = static_cast<Angle>(o[2]);
            return true;
        }
    }
    return false;
}

}  // namespace

// ===========================================================================
// 1. Schema, canon BOLT cost wall (R2), binary Morale (S3), teach order (N5)
// ===========================================================================

TEST_CASE("Phase 11 spells_core.json loads cleanly with canon BOLT pricing, binary Morale, and sorted teaching order") {
    const Spellbook book = Spellbook::load(content::contentDir());
    REQUIRE(book.loaded());
    CHECK(book.size() == 15);

    const Spell* light = book.find("lantern_wisp");
    const Spell* bolt = book.find("spark_bolt");
    const Spell* calm = book.find("still_the_blood");
    const Spell* frenzy = book.find("stir_the_bile");
    const Spell* heal = book.find("knit_the_skin");
    REQUIRE((light && bolt && calm && frenzy && heal));

    // R2: BOLT pays canon's unbridged cost wall + kResistPerTile * range.
    // Lantern Wisp: LIGHT magnitude 3 * (600s / 300s cadence = 2 periods) = 6.
    CHECK(spellDifficulty(*light) == 6);
    CHECK(spellDifficulty(*heal) == 4);
    CHECK(spellDifficulty(*bolt) == 4 + bolt->range * kResistPerTile + kResistUnbridged);
    CHECK(spellDifficulty(*calm) == 1 + calm->range * kResistPerTile + kResistUnbridged);
    CHECK(spellDifficulty(*frenzy) == 1 + frenzy->range * kResistPerTile + kResistUnbridged);

    // S6: real per-spell wind cost scales with difficulty (floor kCastFatiguePoints = 5).
    CHECK(spellWindCost(*light) == kCastFatiguePoints);
    CHECK(spellWindCost(*heal) == kCastFatiguePoints);
    CHECK(spellWindCost(*calm) > kCastFatiguePoints);
    CHECK(spellWindCost(*bolt) > spellWindCost(*calm));

    // Pairing rules for LIGHT and binary MORALE (S3).
    CHECK(componentError(makeComp("LIGHT", "WHILE_ACTIVE", 3, 600)) == ForgeError::None);
    CHECK(componentError(makeComp("LIGHT", "INSTANT", 3, 0)) == ForgeError::HeldAxisNeedsHold);
    CHECK(componentError(makeComp("LIGHT", "OVER_TIME", 3, 60)) == ForgeError::HeldAxisNeedsHold);
    CHECK(componentError(makeComp("LIGHT", "WHILE_ACTIVE", -1, 600)) ==
          ForgeError::LightOutOfRange);
    CHECK(componentError(makeComp("LIGHT", "WHILE_ACTIVE", kLightMagnitudeMax + 1, 600)) ==
          ForgeError::LightOutOfRange);
    CHECK(lightLuminanceOf(3) == 17);

    CHECK(kMoraleMagnitudeMax == 1);
    CHECK(componentError(makeComp("MORALE", "WHILE_ACTIVE", 1, 300)) == ForgeError::None);
    CHECK(componentError(makeComp("MORALE", "WHILE_ACTIVE", -1, 300)) == ForgeError::None);
    CHECK(componentError(makeComp("MORALE", "INSTANT", 1, 0)) == ForgeError::HeldAxisNeedsHold);
    CHECK(componentError(makeComp("MORALE", "WHILE_ACTIVE", 0, 300)) == ForgeError::ZeroMagnitude);
    CHECK(componentError(makeComp("MORALE", "WHILE_ACTIVE", 2, 300)) ==
          ForgeError::MoraleOutOfRange);
    CHECK(componentError(makeComp("MORALE", "WHILE_ACTIVE", -40, 300)) ==
          ForgeError::MoraleOutOfRange);

    // BOLT range validation & forge ceiling under canon cost.
    ForgeRequest req;
    req.displayName = "Test Bolt";
    req.target = TargetShape::Bolt;
    req.components.push_back(makeComp("VITALITY", "INSTANT", -3, 0));
    req.range = 1;
    CHECK(forgeSpell(req, 30).error == ForgeError::RangeMismatch);
    req.range = kBoltRangeMax + 1;
    CHECK(forgeSpell(req, 30).error == ForgeError::RangeMismatch);
    req.range = 6;
    CHECK(forgeSpell(req, 0).error == ForgeError::BeyondSkill);
    const ForgeResult okBolt = forgeSpell(req, 20);
    CHECK(okBolt.ok);
    CHECK(okBolt.spell.target == "BOLT");
    CHECK(okBolt.spell.range == 6);
    CHECK(okBolt.difficulty == 3 + 6 * kResistPerTile + kResistUnbridged);

    // N5: teachableAt() orders by (minLevel, difficulty, id) so new rows
    // interleave naturally instead of sitting after every earlier same-level row.
    const std::vector<const Spell*> tier0 = book.teachableAt(kCraftingSkill, 0);
    REQUIRE_FALSE(tier0.empty());
    for (std::size_t i = 1; i < tier0.size(); ++i) {
        const std::int32_t dPrev = spellDifficulty(*tier0[i - 1]);
        const std::int32_t dCur = spellDifficulty(*tier0[i]);
        CHECK(tier0[i - 1]->minLevel <= tier0[i]->minLevel);
        if (tier0[i - 1]->minLevel == tier0[i]->minLevel) {
            CHECK(dPrev <= dCur);
        }
    }

    // Starter Heal flag: off by default, on when SessionConfig::grantStarterSpells is set.
    render::SessionConfig offCfg;
    offCfg.contentDir = content::contentDir();
    render::Session offSession(offCfg);
    CHECK(offSession.tavern().dialogue().grimoire().size() == 0);

    render::SessionConfig onCfg;
    onCfg.contentDir = content::contentDir();
    onCfg.grantStarterSpells = true;
    render::Session onSession(onCfg);
    CHECK(onSession.tavern().dialogue().grimoire().knows("knit_the_skin"));
    CHECK(onSession.spellLine().find("KNIT THE SKIN") != std::string::npos);
}

// ===========================================================================
// 2. Wind cost, winded refusal, and WIT-scaled cooldown (S6, S9)
// ===========================================================================

TEST_CASE("Cast spends spellWindCost, sets witScaledCooldown, and refuses cleanly with no wind") {
    Tavern tavern(docksTiles(), hourOfDay(20), 0x1102ULL, content::contentDir());
    tavern.setPlayer(q8_tile_centre(152), q8_tile_centre(74), gull::kGroundBand);
    tavern.setPlayerYaw(kFacingNorth);

    const Spell* bolt = tavern.spellbook().find("spark_bolt");
    REQUIRE(bolt != nullptr);
    REQUIRE(tavern.dialogue().grimoire().learn(*bolt));
    REQUIRE(tavern.equipSpellAt(0));
    (void)tavern.dialogue().skills().setLevel(kCraftingSkill, 60);

    // Elevate WIT to 100 so witScaledCooldown differs visibly from raw cooldownTicks.
    AttributeBlock sharp;
    sharp.setValue(AttributeId::Wit, 100);
    tavern.setPlayerAttributes(sharp);
    const std::int64_t expectedCd = witScaledCooldown(bolt->cooldownTicks, 100);
    REQUIRE(expectedCd < bolt->cooldownTicks);

    const std::int32_t windBefore = tavern.playerFatigue().currentFine();
    const std::int32_t expectedWind = spellWindCost(*bolt) * kFatiguePointFine;
    REQUIRE(expectedWind > kCastFatiguePoints * kFatiguePointFine);

    // Cast until success (first or second try at 95% odds).
    Tavern::CastResult res;
    std::int32_t windPreCast = windBefore;
    for (int i = 0; i < 6; ++i) {
        if (tavern.castCooldownLeft() > 0) {
            tavern.skipTo(static_cast<std::int32_t>(
                (tavern.timeOfDay() + tavern.castCooldownLeft() + 2) % kSecondsPerDay));
        }
        windPreCast = tavern.playerFatigue().currentFine();
        res = tavern.playerCastEquipped();
        if (res.cast) {
            break;
        }
    }
    REQUIRE(res.cast);
    CHECK(windPreCast - tavern.playerFatigue().currentFine() == expectedWind);
    CHECK(tavern.castCooldownLeft() == expectedCd);

    // Drain wind to zero (winded) and verify cast refuses BEFORE spending wind, cooldown, or RNG.
    tavern.skipTo(static_cast<std::int32_t>((tavern.timeOfDay() + expectedCd + 2) % kSecondsPerDay));
    REQUIRE(tavern.castCooldownLeft() == 0);
    // Repeated swings/casts drain the pool to winded.
    for (int s = 0; s < 40 && !tavern.playerWinded(); ++s) {
        tavern.playerAttackDown();
        for (int k = 0; k < kHardSwingHoldSteps + 1; ++k) {
            tavern.stepMovement();
        }
        (void)tavern.playerAttackUp();
        for (int k = 0; k < kHardSwingRecoverySteps + 2; ++k) {
            tavern.stepMovement();
        }
    }
    // If regen kept it above 0, drain directly via rapid casts/punches on a low-VIG sheet.
    AttributeBlock frail;
    frail.setValue(AttributeId::Vigor, 10);
    frail.setValue(AttributeId::Might, 10);
    frail.setValue(AttributeId::Agility, 10);
    frail.setValue(AttributeId::Wit, 100);
    tavern.setPlayerAttributes(frail);
    while (!tavern.playerWinded() && tavern.playerFatigue().currentFine() >= expectedWind) {
        if (tavern.castCooldownLeft() > 0) {
            tavern.skipTo(static_cast<std::int32_t>(
                (tavern.timeOfDay() + tavern.castCooldownLeft() + 2) % kSecondsPerDay));
        }
        (void)tavern.playerCastEquipped();
    }
    if (tavern.castCooldownLeft() > 0) {
        tavern.skipTo(static_cast<std::int32_t>(
            (tavern.timeOfDay() + tavern.castCooldownLeft() + 2) % kSecondsPerDay));
    }
    const std::int32_t lowWind = tavern.playerFatigue().currentFine();
    const std::uint64_t hashBeforeRefusal = hashTavern(tavern);
    const Tavern::CastResult refused = tavern.playerCastEquipped();
    CHECK_FALSE(refused.cast);
    CHECK(refused.line.find("NO WIND") != std::string::npos);
    CHECK(tavern.playerFatigue().currentFine() == lowWind);
    CHECK(tavern.castCooldownLeft() == 0);
    CHECK(hashTavern(tavern) == hashBeforeRefusal);
}

// ===========================================================================
// 3. LIGHT hold: Gull stealth, no dynamicLamps churn (B2), street sight (B3)
// ===========================================================================

TEST_CASE("Lantern Wisp raises Gull light & notice, stays out of dynamicLamps, emits one Q8 point light, and lapses") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    // 23:00 inside the Gilded Gull: night patrons & staff present on the ground floor.
    cfg.timeOfDay = 23 * 3600;
    cfg.timeOfDayGiven = true;
    cfg.spawnX = 152;
    cfg.spawnY = 74;
    cfg.spawnBand = gull::kGroundBand;
    render::Session session(cfg);
    session.stepMany(MoveInput{}, 2);

    Tavern& tavern = session.tavern();
    const Actor* observer = nullptr;
    for (const Actor& a : tavern.actors()) {
        if (a.present() && a.band() == gull::kGroundBand && a.role() != ActorRole::Vermin) {
            observer = &a;
            break;
        }
    }
    // B3: observer lookup must be a hard REQUIRE so the notice check is never vacuous.
    REQUIRE(observer != nullptr);
    const std::int32_t obsId = observer->id();
    const std::int32_t noticeDark = tavern.noticeBy(*tavern.actorById(obsId)).read;
    const std::int32_t lightBefore = tavern.lightOnPlayer();

    render3d::SceneRig rig;
    rig.refresh(session, 16.0F / 9.0F);
    const std::size_t lightsBefore = rig.scene.lights.size();

    REQUIRE(castUntilSuccess(tavern, "lantern_wisp", 60, &session));
    session.stepMany(MoveInput{}, 2);
    const std::int32_t lightDuring = tavern.lightOnPlayer();
    CHECK(tavern.playerLightLuminance() == 17);
    CHECK(lightDuring > lightBefore + 10);
    CHECK(tavern.noticeBy(*tavern.actorById(obsId)).read > noticeDark);

    // B2: moving spell lamps MUST stay out of Session::tavernLights() (dynamicLamps)
    // and emit exactly ONE smooth Q8 ScenePointLight in SceneRig::scene.lights.
    for (const render::Lamp& lamp : session.tavernLights()) {
        CHECK(lamp.name != "spell_light");
        CHECK(lamp.name != "spell_bolt");
        CHECK(lamp.name != "spell_calm");
        CHECK(lamp.name != "spell_frenzy");
    }
    rig.refresh(session, 16.0F / 9.0F);
    CHECK(rig.scene.lights.size() == lightsBefore + 1U);

    // Recast refreshes in place without stacking a second ActiveHold.
    // Advance cooldown through Session::skipSeconds (not raw tavern.skipTo) so
    // Session's clock stays in sync with Tavern's clock (S1).
    const std::size_t holdsAfterFirst = tavern.heldEffects().size();
    REQUIRE(castUntilSuccess(tavern, "lantern_wisp", 60, &session));
    CHECK(tavern.heldEffects().size() == holdsAfterFirst);

    // Skip past 600s duration -> hold lapses, light & notice drop back.
    session.skipSeconds(660);
    session.stepMany(MoveInput{}, 2);
    CHECK(tavern.playerLightLuminance() == 0);
    CHECK(tavern.lightOnPlayer() < lightDuring - 10);
    CHECK(tavern.noticeBy(*tavern.actorById(obsId)).read <= noticeDark + 1);
}

TEST_CASE("Lantern Wisp widens WardPopulation street sight detection (canSeePlayer & witnessesInSight, B3)") {
    WardHarness ward(hourOfDay(22), 0x1103ULL);
    WardPopulation& people = *ward.people;
    ward.runSeconds(2);

    // Find a visible street person and an open-LOS player tile 10 tiles away
    // (outside unlit kWatchSightTiles = 8, inside lit 8 + 4 = 12).
    const WardActor* spotter = nullptr;
    std::int32_t px = 0;
    std::int32_t py = 0;
    std::int32_t pband = 0;
    const std::int32_t dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const WardActor& actor : people.actors()) {
        if (!actor.visible() || !isPerson(actor.type)) {
            continue;
        }
        for (const auto& d : dirs) {
            const std::int32_t tx = actor.x + d[0] * 10;
            const std::int32_t ty = actor.y + d[1] * 10;
            if (docksTiles().standable(tx, ty, actor.band) &&
                docksTiles().lineOfSight(actor.x, actor.y, tx, ty, actor.band)) {
                spotter = &actor;
                px = tx;
                py = ty;
                pband = actor.band;
                break;
            }
        }
        if (spotter != nullptr) {
            break;
        }
    }
    REQUIRE(spotter != nullptr);
    const std::int32_t spotterId = spotter->id;

    people.setPlayer(px, py, pband);
    people.setPlayerLightLuminance(0);
    CHECK(people.playerLightSightBonus() == 0);
    CHECK_FALSE(people.canSeePlayer(*people.byId(spotterId)));
    const std::int32_t darkWitnesses = people.witnessesInSight(px, py, pband, kWatchSightTiles, -1);

    // Lantern Wisp luminance (17) widens street sight by +4 tiles -> 10 tiles is now seen.
    people.setPlayerLightLuminance(lightLuminanceOf(3));
    CHECK(people.playerLightSightBonus() >= 4);
    CHECK(people.canSeePlayer(*people.byId(spotterId)));
    const std::int32_t litWitnesses = people.witnessesInSight(px, py, pband, kWatchSightTiles, -1);
    CHECK(litWitnesses > darkWitnesses);

    // Turning Light back off restores dark detection immediately.
    people.setPlayerLightLuminance(0);
    CHECK_FALSE(people.canSeePlayer(*people.byId(spotterId)));
    CHECK(people.witnessesInSight(px, py, pband, kWatchSightTiles, -1) == darkWitnesses);
}

// ===========================================================================
// 4. SpellBolt physics: walls, diagonal corners (S5), expiry, self-immunity,
//    R1 vitality floor at Lethal, and translucent impact veils (N1)
// ===========================================================================

TEST_CASE("Spark Bolt lands wall impact accurately, prevents self-hit & diagonal tunnelling, expires at range, and obeys R1 floor even at Lethal") {
    Tavern tavern(docksTiles(), hourOfDay(20), 0x1104ULL, content::contentDir());

    // A. Wall stop test: stand at (150, 68), fire North at solid north wall (150, 66).
    tavern.setPlayer(q8_tile_centre(150), q8_tile_centre(68), gull::kGroundBand);
    tavern.setPlayerYaw(kFacingNorth);
    const std::int32_t selfHp0 = tavern.playerHp();
    REQUIRE(castUntilSuccess(tavern, "spark_bolt"));
    REQUIRE(tavern.bolts().size() == 1);

    std::vector<Tavern::BoltImpact> impacts;
    for (int s = 0; s < 30 && !tavern.bolts().empty(); ++s) {
        tavern.stepMovement();
        auto got = tavern.takeBoltImpacts();
        impacts.insert(impacts.end(), got.begin(), got.end());
    }
    CHECK(tavern.bolts().empty());
    REQUIRE(impacts.size() == 1U);
    CHECK_FALSE(impacts.front().hitActor);
    // S9: wall impact lands at the exact solid wall tile (150, 66) and never hits caster.
    CHECK(q8_tile(impacts.front().xQ8) == 150);
    CHECK(q8_tile(impacts.front().yQ8) == 66);
    CHECK(tavern.playerHp() == selfHp0);

    // S9: firing point-blank into an adjacent wall (spawn falls back to player tile) still never hurts caster.
    tavern.setPlayer(q8_tile_centre(150), q8_tile_centre(67), gull::kGroundBand);
    tavern.setPlayerYaw(kFacingNorth);
    REQUIRE(castUntilSuccess(tavern, "spark_bolt"));
    for (int s = 0; s < 10 && !tavern.bolts().empty(); ++s) {
        tavern.stepMovement();
    }
    (void)tavern.takeBoltImpacts();
    CHECK(tavern.playerHp() == selfHp0);

    // S9: bolt misses and expires cleanly at authored range with zero BoltImpact.
    // Open Tarwalk corridor west-to-east at y=63, x=120..135 (zero walls for 15 tiles).
    bool foundOpenStretch = false;
    std::int32_t openX = 0;
    std::int32_t openY = 63;
    for (std::int32_t x = 90; x <= 140; ++x) {
        bool clear = true;
        for (std::int32_t k = 0; k <= 8; ++k) {
            if (docksTiles().solid(x + k, openY, docks::kSpawnBand)) {
                clear = false;
                break;
            }
        }
        if (clear) {
            openX = x;
            foundOpenStretch = true;
            break;
        }
    }
    REQUIRE(foundOpenStretch);
    tavern.setPlayer(q8_tile_centre(openX), q8_tile_centre(openY), docks::kSpawnBand);
    tavern.setPlayerYaw(kFacingEast);
    REQUIRE(castUntilSuccess(tavern, "spark_bolt"));
    REQUIRE(tavern.bolts().size() == 1U);
    for (int s = 0; s < 50 && !tavern.bolts().empty(); ++s) {
        tavern.stepMovement();
    }
    CHECK(tavern.bolts().empty());
    CHECK(tavern.takeBoltImpacts().empty());

    // S5: diagonal corner check -- find any tile (cx, cy) where (cx+1, cy+1) is open
    // while BOTH orthogonal neighbours (cx+1, cy) and (cx, cy+1) are solid, or one is solid.
    // Even simpler: test a 45-degree NE/SE/SW/NW shot passing a corner where solid(tx, prevTy) || solid(prevTx, ty).
    bool testedCorner = false;
    const std::int32_t diag[4][3] = {
        {1, -1, kTurnFull / 8},          // NE (+x, -y)
        {1, 1, 3 * kTurnFull / 8},       // SE (+x, +y)
        {-1, 1, 5 * kTurnFull / 8},      // SW (-x, +y)
        {-1, -1, 7 * kTurnFull / 8},     // NW (-x, -y)
    };
    for (std::int32_t y = 55; y <= 95 && !testedCorner; ++y) {
        for (std::int32_t x = 135; x <= 175 && !testedCorner; ++x) {
            if (docksTiles().solid(x, y, docks::kSpawnBand)) {
                continue;
            }
            for (const auto& d : diag) {
                const std::int32_t nx = x + d[0];
                const std::int32_t ny = y + d[1];
                if (!docksTiles().solid(nx, ny, docks::kSpawnBand) &&
                    docksTiles().solid(nx, y, docks::kSpawnBand) &&
                    docksTiles().solid(x, ny, docks::kSpawnBand)) {
                    // Place right near the corner edge and fire diagonally across it.
                    tavern.setPlayer(q8_tile_centre(x) + d[0] * 100,
                                     q8_tile_centre(y) + d[1] * 100, docks::kSpawnBand);
                    tavern.setPlayerYaw(static_cast<Angle>(d[2]));
                    REQUIRE(castUntilSuccess(tavern, "spark_bolt"));
                    bool hitCorner = false;
                    for (int s = 0; s < 15 && !tavern.bolts().empty(); ++s) {
                        tavern.stepMovement();
                        auto hits = tavern.takeBoltImpacts();
                        if (!hits.empty() && !hits.front().hitActor) {
                            hitCorner = true;
                        }
                    }
                    CHECK(hitCorner);
                    testedCorner = true;
                    break;
                }
            }
        }
    }
    // If the baked Docks grid has no checkerboard two-solid diagonal gap, also test a
    // single-solid corner (where one orthogonal side is solid) using a custom tiny world-less
    // check via any L-corner on the Docks map.
    if (!testedCorner) {
        for (std::int32_t y = 55; y <= 100 && !testedCorner; ++y) {
            for (std::int32_t x = 120; x <= 180 && !testedCorner; ++x) {
                if (docksTiles().solid(x, y, docks::kSpawnBand)) {
                    continue;
                }
                for (const auto& d : diag) {
                    const std::int32_t nx = x + d[0];
                    const std::int32_t ny = y + d[1];
                    if (!docksTiles().solid(nx, ny, docks::kSpawnBand) &&
                        (docksTiles().solid(nx, y, docks::kSpawnBand) ||
                         docksTiles().solid(x, ny, docks::kSpawnBand))) {
                        // Stand at tile centre and fire at 45 deg across the corner so the
                        // bolt spawns inside (x, y) and crosses both axes in stepBolts().
                        tavern.setPlayer(q8_tile_centre(x), q8_tile_centre(y), docks::kSpawnBand);
                        tavern.setPlayerYaw(static_cast<Angle>(d[2]));
                        REQUIRE(castUntilSuccess(tavern, "spark_bolt"));
                        bool hitCorner = false;
                        for (int s = 0; s < 6 && !tavern.bolts().empty(); ++s) {
                            tavern.stepMovement();
                            auto hits = tavern.takeBoltImpacts();
                            if (!hits.empty() && !hits.front().hitActor) {
                                hitCorner = true;
                                break;
                            }
                        }
                        CHECK(hitCorner);
                        testedCorner = true;
                        break;
                    }
                }
            }
        }
    }
    REQUIRE(testedCorner);

    // B. R1: Bolts NEVER kill -- floor holds at kVitalityFloor (1) even at Weapon::Edged + Intent::Kill.
    const Actor* victim = nullptr;
    std::int32_t sx = 0;
    std::int32_t sy = 0;
    Angle yaw = 0;
    for (const Actor& a : tavern.actors()) {
        if (a.present() && a.band() == gull::kGroundBand && a.role() != ActorRole::Vermin &&
            cardinalStandNear(a.tileX(), a.tileY(), a.band(), 2, sx, sy, yaw)) {
            victim = &a;
            break;
        }
    }
    REQUIRE(victim != nullptr);
    const std::int32_t vid = victim->id();

    auto aimAndFireBoltAt = [&](std::int32_t targetId) {
        const Spell* spark = tavern.spellbook().find("spark_bolt");
        REQUIRE(spark != nullptr);
        const std::int32_t needWind = spellWindCost(*spark);
        for (int r = 0;
             r < 600 &&
             (tavern.playerWinded() || tavern.playerFatigue().currentPoints() < needWind);
             ++r) {
            tavern.stepPlayerFatigue(false, false);
        }
        const Actor* cur = tavern.actorById(targetId);
        REQUIRE(cur != nullptr);
        std::int32_t psx = 0;
        std::int32_t psy = 0;
        Angle pyaw = 0;
        REQUIRE(cardinalStandNear(cur->tileX(), cur->tileY(), cur->band(), 1, psx, psy, pyaw));
        tavern.setPlayer(q8_tile_centre(psx), q8_tile_centre(psy), cur->band());
        tavern.setPlayerYaw(pyaw);
        REQUIRE(castUntilSuccess(tavern, "spark_bolt"));
        for (int s = 0; s < 30 && !tavern.bolts().empty(); ++s) {
            tavern.stepMovement();
        }
    };

    const std::int32_t hp0 = tavern.actorById(vid)->hp();
    aimAndFireBoltAt(vid);
    CHECK(tavern.actorById(vid)->hp() == hp0 - 4);
    CHECK(tavern.actorById(vid)->activity() == Activity::Brawling);

    for (int n = 0; n < 10; ++n) {
        aimAndFireBoltAt(vid);
    }
    CHECK(tavern.actorById(vid)->hp() == kVitalityFloor);
    CHECK(tavern.actorById(vid)->activity() != Activity::Dead);

    // R1: Even at Lethal (Weapon::Edged + Intent::Kill), Spark Bolt STILL floors at kVitalityFloor (1).
    tavern.setPlayerCombat(Weapon::Edged, Intent::Kill);
    aimAndFireBoltAt(vid);
    CHECK(tavern.actorById(vid)->hp() == kVitalityFloor);
    CHECK(tavern.actorById(vid)->activity() != Activity::Dead);
}

TEST_CASE("Bolt impact flashes draw in translucent scene.veils instead of opaque scene.instances (N1)") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.timeOfDay = 20 * 3600;
    cfg.timeOfDayGiven = true;
    cfg.spawnX = 150;
    cfg.spawnY = 67;
    cfg.spawnBand = gull::kGroundBand;
    render::Session session(cfg);
    session.body().setYaw(kFacingNorth);
    session.stepMany(MoveInput{}, 2);

    render3d::SceneRig rig;
    rig.refresh(session, 16.0F / 9.0F);
    const std::size_t veilsBefore = rig.scene.veils.size();
    const std::size_t instancesBefore = rig.scene.instances.size();

    REQUIRE(castUntilSuccess(session.tavern(), "spark_bolt"));
    for (int s = 0; s < 15 && session.impactMotes().empty(); ++s) {
        session.stepMany(MoveInput{}, 1);
    }
    REQUIRE_FALSE(session.impactMotes().empty());
    REQUIRE(session.tavern().bolts().empty());

    rig.refresh(session, 16.0F / 9.0F);
    CHECK(rig.scene.veils.size() == veilsBefore + 1U);
    CHECK(rig.scene.instances.size() == instancesBefore);
}

// ===========================================================================
// 5. Full-range street bolt hit (B4) & single multi-component forged bolt (S4)
// ===========================================================================

TEST_CASE("Spark Bolt hits street WardActors at exact full range (B4) and never kills them (R1)") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.timeOfDay = 14 * 3600;
    cfg.timeOfDayGiven = true;
    render::Session session(cfg);
    session.stepMany(MoveInput{}, 2);

    // Find a visible street person with a clear 6-tile line (exact authored range of spark_bolt).
    const WardActor* target = nullptr;
    std::int32_t standX = 0;
    std::int32_t standY = 0;
    Angle yaw = 0;
    const std::int32_t dirs[4][3] = {
        {0, 1, kFacingNorth}, {0, -1, kFacingSouth}, {1, 0, kFacingWest}, {-1, 0, kFacingEast}};
    for (const WardActor& actor : session.people().actors()) {
        if (!actor.visible() || !isPerson(actor.type) || actor.type == WardType::MilitiaWatch) {
            continue;
        }
        for (const auto& d : dirs) {
            const std::int32_t sx = actor.x + d[0] * 6;
            const std::int32_t sy = actor.y + d[1] * 6;
            if (!docksTiles().standable(sx, sy, actor.band)) {
                continue;
            }
            bool clear = true;
            for (std::int32_t k = 1; k < 6; ++k) {
                const std::int32_t cx = actor.x + d[0] * k;
                const std::int32_t cy = actor.y + d[1] * k;
                if (docksTiles().solid(cx, cy, actor.band) ||
                    session.people().boltTargetAt(cx * 256 + 128, cy * 256 + 128, actor.band, 120) !=
                        nullptr) {
                    clear = false;
                    break;
                }
            }
            if (clear) {
                target = &actor;
                standX = sx;
                standY = sy;
                yaw = static_cast<Angle>(d[2]);
                break;
            }
        }
        if (target != nullptr) {
            break;
        }
    }
    REQUIRE(target != nullptr);
    const std::int32_t tid = target->id;
    const std::int32_t hpBefore = target->hp;

    session.placeBodyAt(standX, standY, target->band);
    session.body().setYaw(yaw);
    session.stepMany(MoveInput{}, 1);
    REQUIRE(castUntilSuccess(session.tavern(), "spark_bolt"));
    for (int s = 0; s < 40 && !session.tavern().bolts().empty(); ++s) {
        session.stepMany(MoveInput{}, 1);
    }
    const WardActor* after = session.people().byId(tid);
    REQUIRE(after != nullptr);
    CHECK(after->hp == hpBefore - 4);
    CHECK_FALSE(after->dead);
}

TEST_CASE("A multi-component forged bolt spawns one projectile and records one Struck deed (S4)") {
    Tavern tavern(docksTiles(), hourOfDay(20), 0x1109ULL, content::contentDir());

    ForgeRequest req;
    req.displayName = "Bitter Spark";
    req.target = TargetShape::Bolt;
    req.range = 4;
    req.components.push_back(makeComp("VITALITY", "INSTANT", -2, 0));
    req.components.push_back(makeComp("MORALE", "WHILE_ACTIVE", -1, 300));
    const ForgeResult forged = forgeSpell(req, 30);
    REQUIRE(forged.ok);
    REQUIRE(forged.spell.components.size() == 2U);
    REQUIRE(tavern.dialogue().grimoire().inscribe(forged.spell));
    REQUIRE(tavern.equipSpellAt(0));
    (void)tavern.dialogue().skills().setLevel(kCraftingSkill, 60);

    const Actor* victim = nullptr;
    std::int32_t sx = 0;
    std::int32_t sy = 0;
    Angle yaw = 0;
    for (const Actor& a : tavern.actors()) {
        if (a.present() && a.band() == gull::kGroundBand && a.role() == ActorRole::Patron &&
            cardinalStandNear(a.tileX(), a.tileY(), a.band(), 2, sx, sy, yaw)) {
            victim = &a;
            break;
        }
    }
    REQUIRE(victim != nullptr);
    const std::int32_t vid = victim->id();
    const std::int32_t hp0 = victim->hp();
    const auto* memBefore = tavern.dialogue().ledger().memoryOf(vid);
    const std::int32_t injuriesBefore = memBefore != nullptr ? memBefore->injuries : 0;

    tavern.setPlayer(q8_tile_centre(sx), q8_tile_centre(sy), victim->band());
    tavern.setPlayerYaw(yaw);
    bool fired = false;
    for (int i = 0; i < 6 && !fired; ++i) {
        if (tavern.castCooldownLeft() > 0) {
            tavern.skipTo(static_cast<std::int32_t>(
                (tavern.timeOfDay() + tavern.castCooldownLeft() + 2) % kSecondsPerDay));
        }
        fired = tavern.playerCastEquipped().cast;
    }
    REQUIRE(fired);
    // S4: ONE projectile carrying BOTH components.
    REQUIRE(tavern.bolts().size() == 1U);
    CHECK(tavern.bolts().front().components.size() == 2U);

    for (int s = 0; s < 30 && !tavern.bolts().empty(); ++s) {
        tavern.stepMovement();
    }
    CHECK(tavern.bolts().empty());
    CHECK(tavern.actorById(vid)->hp() == hp0 - 2);
    CHECK(tavern.moraleOffsetOf(vid) == -1);
    const auto* memAfter = tavern.dialogue().ledger().memoryOf(vid);
    REQUIRE(memAfter != nullptr);
    CHECK(memAfter->injuries == injuriesBefore + 1);
    CHECK(memAfter->lastDeed == Deed::Struck);
}

// ===========================================================================
// 6. MORALE via flown bolts (S9), Frenzy rout suppression (S9),
//    Calm fight classification on punch/swing/touch-cast (B1),
//    and street selectPolicy Calm/Frenzy + panic lift (S9)
// ===========================================================================

TEST_CASE("Flown bolts deliver Calm and Frenzy on Gull actors, and Frenzy suppresses rout when bloodied (S9)") {
    GullHarness gull(hourOfDay(20), 0x1105ULL);
    Tavern& tavern = *gull.tavern;
    gull.runSeconds(2);

    const Actor* patron = nullptr;
    std::int32_t sx = 0;
    std::int32_t sy = 0;
    Angle yaw = 0;
    for (const Actor& a : tavern.actors()) {
        if (a.present() && a.band() == gull::kGroundBand && a.role() == ActorRole::Patron &&
            cardinalStandNear(a.tileX(), a.tileY(), a.band(), 2, sx, sy, yaw)) {
            patron = &a;
            break;
        }
    }
    REQUIRE(patron != nullptr);
    const std::int32_t pid = patron->id();

    // 1. Deliver Frenzy via flown `stir_the_bile` bolt (not direct applyMoraleHold).
    tavern.setPlayer(q8_tile_centre(sx), q8_tile_centre(sy), patron->band());
    tavern.setPlayerYaw(yaw);
    REQUIRE(castUntilSuccess(tavern, "stir_the_bile"));
    REQUIRE(tavern.bolts().size() == 1U);
    for (int s = 0; s < 30 && !tavern.bolts().empty(); ++s) {
        tavern.stepMovement();
    }
    CHECK(tavern.moraleOffsetOf(pid) == -1);
    CHECK(tavern.playerInBrawl());
    CHECK(tavern.actorById(pid)->activity() == Activity::Brawling);

    // 2. S9: Explicitly prove Frenzy suppresses rout on a bloodied patron under Lethal rules.
    // Bring patron down to bloodied (<= 1/4 hp) with Spark Bolts, then switch to Weapon::Edged
    // and step movement: while frenzied, patron must NOT enter routing()!
    for (int n = 0; n < 8; ++n) {
        if (isBloodied(tavern.actorById(pid)->hp(), tavern.actorById(pid)->hpMax())) {
            break;
        }
        const Actor* cur = tavern.actorById(pid);
        REQUIRE(cardinalStandNear(cur->tileX(), cur->tileY(), cur->band(), 1, sx, sy, yaw));
        tavern.setPlayer(q8_tile_centre(sx), q8_tile_centre(sy), cur->band());
        tavern.setPlayerYaw(yaw);
        REQUIRE(castUntilSuccess(tavern, "spark_bolt"));
        for (int s = 0; s < 20 && !tavern.bolts().empty(); ++s) {
            tavern.stepMovement();
        }
    }
    REQUIRE(isBloodied(tavern.actorById(pid)->hp(), tavern.actorById(pid)->hpMax()));
    // Wait out Spark Bolt's cast cooldown BEFORE staging the rout + Calm bolt,
    // so casting `still_the_blood` later does not invoke skipTo() and teleport
    // the routing patron back to their scheduled seat.
    if (tavern.castCooldownLeft() > 0) {
        tavern.skipTo(static_cast<std::int32_t>(
            (tavern.timeOfDay() + tavern.castCooldownLeft() + 2) % kSecondsPerDay));
    }
    // Re-apply fresh Frenzy hold (in case cooldown skips ran out the first 300s hold).
    tavern.applyMoraleHold(pid, -1, 300);
    tavern.setPlayerCombat(Weapon::Edged, Intent::Harm);
    for (int s = 0; s < 20; ++s) {
        tavern.stepMovement();
    }
    CHECK(tavern.moraleOffsetOf(pid) == -1);
    CHECK_FALSE(tavern.actorById(pid)->routing());

    // Now clear Frenzy -> the very next step under Lethal rules routes the bloodied patron!
    tavern.clearMoraleHold(pid);
    for (int s = 0; s < 5; ++s) {
        tavern.stepMovement();
    }
    CHECK(tavern.actorById(pid)->routing());

    // 3. Deliver Calm via flown `still_the_blood` bolt -> clears brawl & routing.
    // Recover wind BEFORE aiming so the routing patron stays on the firing line.
    const Spell* calmSpell = tavern.spellbook().find("still_the_blood");
    REQUIRE(calmSpell != nullptr);
    const std::int32_t calmWind = spellWindCost(*calmSpell);
    for (int r = 0;
         r < 600 &&
         (tavern.playerWinded() || tavern.playerFatigue().currentPoints() < calmWind);
         ++r) {
        tavern.stepPlayerFatigue(false, false);
    }
    tavern.setPlayerCombat(Weapon::Fists, Intent::Subdue);
    const Actor* cur = tavern.actorById(pid);
    REQUIRE(cur != nullptr);
    REQUIRE(cur->routing());
    REQUIRE(cardinalStandNear(cur->tileX(), cur->tileY(), cur->band(), 1, sx, sy, yaw));
    // Match the patron's exact sub-tile coordinate on the perpendicular axis so
    // the bolt intercepts the fleeing actor cleanly within 1-2 movement steps.
    const std::int32_t castPx =
        (sx == cur->tileX()) ? cur->x() : q8_tile_centre(sx);
    const std::int32_t castPy =
        (sy == cur->tileY()) ? cur->y() : q8_tile_centre(sy);
    tavern.setPlayer(castPx, castPy, cur->band());
    tavern.setPlayerYaw(yaw);
    REQUIRE(castUntilSuccess(tavern, "still_the_blood"));
    for (int s = 0; s < 30 && !tavern.bolts().empty(); ++s) {
        tavern.stepMovement();
    }
    CHECK(tavern.moraleOffsetOf(pid) == 1);
    CHECK_FALSE(tavern.playerInBrawl());
    CHECK_FALSE(tavern.actorById(pid)->routing());
    CHECK(tavern.actorById(pid)->activity() != Activity::Brawling);
}

TEST_CASE("B1: hitting a calmed closing watchman clears Calm BEFORE joinBrawl in punch, swing, and touch-cast") {
    enum class Verb { Punch, Swing, TouchCast };
    for (const Verb verb : {Verb::Punch, Verb::Swing, Verb::TouchCast}) {
        CAPTURE(static_cast<int>(verb));
        GullHarness gull(hourOfDay(23), 0x11B1ULL);
        Tavern& tavern = *gull.tavern;
        gull.runSeconds(2);

        const Actor* cull = nullptr;
        for (const Actor& a : tavern.actors()) {
            if (a.present() && a.name() == "Watchman Cull") {
                cull = &a;
                break;
            }
        }
        REQUIRE(cull != nullptr);
        const std::int32_t cullId = cull->id();

        // Draw steel in Cull's sight to put him into WatchStance::Closing.
        auto raiseHands = [&tavern]() {
            tavern.playerAttackDown();
            tavern.cancelPlayerCharge();
        };
        std::int32_t sx = 0;
        std::int32_t sy = 0;
        Angle yaw = 0;
        REQUIRE(cardinalStandNear(cull->tileX(), cull->tileY(), cull->band(), 1, sx, sy, yaw));
        tavern.setPlayer(q8_tile_centre(sx), q8_tile_centre(sy), cull->band());
        tavern.setPlayerYaw(yaw);
        tavern.setPlayerCombat(Weapon::Edged, Intent::Subdue);
        raiseHands();
        bool closing = false;
        for (int s = 0; s < 20 && !closing; ++s) {
            if (!tavern.playerHandsUp()) {
                raiseHands();
            }
            gull.runSeconds(1);
            closing = tavern.watchStance() == Tavern::WatchStance::Closing &&
                      tavern.respondingWatchman() != nullptr &&
                      tavern.respondingWatchman()->id() == cullId;
        }
        REQUIRE(closing);
        REQUIRE(tavern.actorById(cullId)->intent() == Intent::Subdue);

        // Put a Calm hold on the closing watchman, then switch to fists (so ONLY
        // Watchman Cull's own Intent::Kill from joinBrawl makes the fight Lethal!).
        tavern.setPlayerCombat(Weapon::Fists, Intent::Subdue);
        tavern.applyMoraleHold(cullId, +1, 300);
        REQUIRE(tavern.moraleOffsetOf(cullId) == 1);

        // Stand close to Cull on a clear side where Cull is strictly the nearest
        // actor, facing him dead-on so punch, swing, and touch-cast all hit Cull.
        const Actor* cur = tavern.actorById(cullId);
        REQUIRE(cur != nullptr);
        const std::int32_t dirs[4][3] = {
            {0, 1, kFacingNorth}, {0, -1, kFacingSouth}, {1, 0, kFacingWest}, {-1, 0, kFacingEast}};
        bool placed = false;
        for (const auto& d : dirs) {
            const std::int32_t px = cur->x() + d[0] * 112;
            const std::int32_t py = cur->y() + d[1] * 112;
            if (docksTiles().solid(q8_tile(px), q8_tile(py), cur->band())) {
                continue;
            }
            const std::int32_t distCull = cur->distanceTo(px, py);
            bool cullClosest = true;
            for (const Actor& other : tavern.actors()) {
                if (!other.present() || other.id() == cullId || other.band() != cur->band()) {
                    continue;
                }
                if (other.distanceTo(px, py) <= distCull) {
                    cullClosest = false;
                    break;
                }
            }
            if (cullClosest) {
                tavern.setPlayer(px, py, cur->band());
                tavern.setPlayerYaw(static_cast<Angle>(d[2]));
                placed = true;
                break;
            }
        }
        REQUIRE(placed);

        if (verb == Verb::Punch) {
            const Tavern::PunchResult pr = tavern.playerPunchNearest();
            REQUIRE(pr.targetId == cullId);
            CHECK(tavern.moraleOffsetOf(cullId) == 0);
            CHECK(tavern.actorById(cullId)->intent() == Intent::Kill);
            CHECK(pr.fight == FightClass::Lethal);
            CHECK(tavern.escalated());
        } else if (verb == Verb::Swing) {
            tavern.playerAttackDown();
            const Tavern::PlayerSwingResult sr = tavern.playerAttackUp();
            REQUIRE(sr.targetId == cullId);
            CHECK(tavern.moraleOffsetOf(cullId) == 0);
            CHECK(tavern.actorById(cullId)->intent() == Intent::Kill);
            CHECK(sr.fight == FightClass::Lethal);
            CHECK(sr.lethal);
            CHECK(tavern.escalated());
        } else {
            const Spell* sting = tavern.spellbook().find("sting");
            REQUIRE(sting != nullptr);
            (void)tavern.dialogue().grimoire().learn(*sting);
            std::int32_t stingIdx = -1;
            const auto& known = tavern.dialogue().grimoire().spells();
            for (std::size_t k = 0; k < known.size(); ++k) {
                if (known[k].id == "sting") {
                    stingIdx = static_cast<std::int32_t>(k);
                    break;
                }
            }
            REQUIRE(stingIdx >= 0);
            REQUIRE(tavern.equipSpellAt(stingIdx));
            const Tavern::CastResult cr = tavern.playerCastEquipped();
            REQUIRE(cr.targetId == cullId);
            CHECK(tavern.moraleOffsetOf(cullId) == 0);
            CHECK(tavern.actorById(cullId)->intent() == Intent::Kill);
            CHECK(cr.fight == FightClass::Lethal);
            CHECK(cr.line == "STEEL OUT. THE ROOM STANDS BACK.");
            CHECK(tavern.escalated());
        }
    }
}

TEST_CASE("Street selectPolicy obeys Frenzy -> Brawl, Calm clears Brawl, and Calm lifts panic (S9)") {
    WardHarness ward(hourOfDay(14), 0x110AULL);
    WardPopulation& people = *ward.people;
    ward.runSeconds(2);

    const WardActor* serf = nullptr;
    for (const WardActor& a : people.actors()) {
        if (a.visible() && a.type == WardType::Serf) {
            serf = &a;
            break;
        }
    }
    REQUIRE(serf != nullptr);
    const std::int32_t sid = serf->id;
    people.setPlayer(serf->x, serf->y, serf->band);

    // 1. Frenzy forces peaceful Serf into WardPolicy::Brawl.
    people.applyMoraleOffset(sid, -1, 300);
    CHECK(people.moraleOffsetOf(sid) == -1);
    ward.runSeconds(1);
    CHECK(people.byId(sid)->policy == WardPolicy::Brawl);

    // 2. Calm clears Brawl immediately.
    people.applyMoraleOffset(sid, +1, 300);
    CHECK(people.moraleOffsetOf(sid) == 1);
    ward.runSeconds(1);
    CHECK(people.byId(sid)->policy != WardPolicy::Brawl);

    // 3. Panic the Serf via street alarm (Safety < kNeedCritical -> Flee), then Calm lifts panic.
    people.clearMoraleOffset(sid);
    (void)people.alarm(people.byId(sid)->x, people.byId(sid)->y, people.byId(sid)->band,
                       alarmRadius(AlarmSeverity::Kill), AlarmSeverity::Kill);
    ward.runSeconds(1);
    REQUIRE(people.byId(sid)->policy == WardPolicy::Flee);

    people.applyMoraleOffset(sid, +1, 300);
    ward.runSeconds(1);
    CHECK(people.byId(sid)->policy != WardPolicy::Flee);
    CHECK(people.byId(sid)->policy != WardPolicy::Cower);
}

// ===========================================================================
// 7. Hardened SP v1 & WM v1 save codecs (S8)
// ===========================================================================

TEST_CASE("SP v1 and WM v1 save codecs round-trip full state and reject malformed/duplicate/unvalidated records (S8)") {
    Tavern src(docksTiles(), hourOfDay(20), 0x1106ULL, content::contentDir());
    src.setPlayer(q8_tile_centre(152), q8_tile_centre(74), gull::kGroundBand);
    src.setPlayerYaw(kFacingNorth);

    REQUIRE(castUntilSuccess(src, "lantern_wisp"));
    REQUIRE(castUntilSuccess(src, "spark_bolt"));
    REQUIRE(src.playerLightLuminance() == 17);
    REQUIRE_FALSE(src.bolts().empty());
    ForgeRequest req;
    req.displayName = "Custom Spark";
    req.target = TargetShape::Bolt;
    req.range = 6;
    req.components.push_back(makeComp("VITALITY", "INSTANT", -2, 0));
    const ForgeResult forged = forgeSpell(req, 20);
    REQUIRE(forged.ok);
    REQUIRE(src.dialogue().grimoire().inscribe(forged.spell));
    REQUIRE(src.bindSpellToSlot(2, "lantern_wisp"));
    src.applyMoraleHold(1, +1, 300);

    const std::vector<std::uint8_t> bytes = src.encodeSpellState();
    REQUIRE(bytes.size() > 16U);
    CHECK(bytes[0] == 'S');
    CHECK(bytes[1] == 'P');
    CHECK(bytes[2] == 1U);
    CHECK(bytes[3] == 0U);

    Tavern dst(docksTiles(), hourOfDay(20), 0x1106ULL, content::contentDir());
    REQUIRE(dst.decodeSpellState(bytes.data(), bytes.size()));
    CHECK(dst.encodeSpellState() == bytes);
    CHECK(dst.dialogue().grimoire().craftedCount() == 1);
    CHECK(dst.playerLightLuminance() == 17);
    CHECK(dst.bolts().size() == src.bolts().size());
    CHECK(dst.moraleOffsetOf(1) == 1);
    CHECK(dst.slotSpell(2) != nullptr);
    CHECK(dst.slotSpell(2)->id == "lantern_wisp");

    // Corruption safety: bad magic, bad version, non-zero flags, truncated, trailing.
    const std::uint64_t dstHashBefore = hashTavern(dst);
    auto corruptAndCheck = [&](std::vector<std::uint8_t> buf) {
        CHECK_FALSE(dst.decodeSpellState(buf.data(), buf.size()));
        CHECK(hashTavern(dst) == dstHashBefore);
    };
    {
        auto b = bytes;
        b[0] = 'X';
        corruptAndCheck(std::move(b));
    }
    {
        auto b = bytes;
        b[2] = 99U;
        corruptAndCheck(std::move(b));
    }
    {
        auto b = bytes;
        b[3] = 1U;
        corruptAndCheck(std::move(b));
    }
    CHECK_FALSE(dst.decodeSpellState(bytes.data(), bytes.size() / 2));
    {
        auto b = bytes;
        b.push_back(0xAAU);
        corruptAndCheck(std::move(b));
    }
    CHECK_FALSE(dst.decodeSpellState(nullptr, 0));

    // S8: SP v1 rejects duplicate morale actor ids, nextBoltId <= max(bolt.id), and invalid Spell definitions.
    auto putU32 = [](std::vector<std::uint8_t>& v, std::uint32_t x) {
        v.push_back(static_cast<std::uint8_t>(x & 0xFFU));
        v.push_back(static_cast<std::uint8_t>((x >> 8U) & 0xFFU));
        v.push_back(static_cast<std::uint8_t>((x >> 16U) & 0xFFU));
        v.push_back(static_cast<std::uint8_t>((x >> 24U) & 0xFFU));
    };
    auto putU64 = [&](std::vector<std::uint8_t>& v, std::uint64_t x) {
        putU32(v, static_cast<std::uint32_t>(x & 0xFFFFFFFFULL));
        putU32(v, static_cast<std::uint32_t>((x >> 32U) & 0xFFFFFFFFULL));
    };
    auto putStr = [&](std::vector<std::uint8_t>& v, std::string_view s) {
        putU32(v, static_cast<std::uint32_t>(s.size()));
        for (char c : s) {
            v.push_back(static_cast<std::uint8_t>(static_cast<unsigned char>(c)));
        }
    };

    // 1) Duplicate morale actorId in SP v1:
    {
        std::vector<std::uint8_t> dup{'S', 'P', 1U, 0U};
        putU32(dup, 0U);  // spells
        putU32(dup, 0U);  // crafted
        putStr(dup, "");  // equipped
        putU64(dup, 0ULL);  // cool
        for (int i = 0; i < Tavern::kQuickSlotCount; ++i) {
            putStr(dup, "");
        }
        putU32(dup, 0U);  // holds
        putU32(dup, 0U);  // trickles
        putU32(dup, 1U);  // nextBoltId
        putU32(dup, 0U);  // bolts
        putU32(dup, 2U);  // 2 morale holds with SAME actorId 7
        putU32(dup, 7U);
        putU32(dup, 1U);
        putU64(dup, 500ULL);
        putU32(dup, 7U);
        putU32(dup, static_cast<std::uint32_t>(-1));
        putU64(dup, 600ULL);
        corruptAndCheck(std::move(dup));
    }

    // 2) nextBoltId <= max(bolt.id) in SP v1:
    {
        std::vector<std::uint8_t> badNext{'S', 'P', 1U, 0U};
        putU32(badNext, 0U);
        putU32(badNext, 0U);
        putStr(badNext, "");
        putU64(badNext, 0ULL);
        for (int i = 0; i < Tavern::kQuickSlotCount; ++i) {
            putStr(badNext, "");
        }
        putU32(badNext, 0U);
        putU32(badNext, 0U);
        putU32(badNext, 5U);  // nextBoltId = 5
        putU32(badNext, 1U);  // 1 bolt with id = 5 (NOT < nextBoltId!)
        putU32(badNext, 5U);  // bolt.id
        putU32(badNext, 100U);
        putU32(badNext, 100U);
        putU32(badNext, 19U);
        putU32(badNext, 48U);
        putU32(badNext, 0U);
        putU32(badNext, 256U);
        putStr(badNext, "spark_bolt");
        putU32(badNext, 1U);  // 1 component
        putStr(badNext, "VITALITY");
        putStr(badNext, "INSTANT");
        putU32(badNext, static_cast<std::uint32_t>(-4));
        putU32(badNext, 0U);
        putStr(badNext, "");
        badNext.push_back(1U);  // fromPlayer
        putU32(badNext, 0U);    // morale
        corruptAndCheck(std::move(badNext));
    }

    // 3) Invalid Spell definition (VITALITY + WHILE_ACTIVE violates pairing rule) in SP v1:
    {
        std::vector<std::uint8_t> badSpell{'S', 'P', 1U, 0U};
        putU32(badSpell, 1U);  // 1 spell
        putU32(badSpell, 1U);  // crafted
        putStr(badSpell, "forged.bogus");
        putStr(badSpell, "Bogus");
        putStr(badSpell, "linkcraft");
        putU32(badSpell, 0U);
        putStr(badSpell, "SELF");
        putU32(badSpell, 0U);
        putU32(badSpell, 0U);
        putU32(badSpell, 200U);
        putU32(badSpell, 1U);
        putStr(badSpell, "VITALITY");
        putStr(badSpell, "WHILE_ACTIVE");  // illegal: delivered axis cannot hold
        putU32(badSpell, 1U);
        putU32(badSpell, 300U);
        putStr(badSpell, "");
        putStr(badSpell, "");
        putU64(badSpell, 0ULL);
        for (int i = 0; i < Tavern::kQuickSlotCount; ++i) {
            putStr(badSpell, "");
        }
        putU32(badSpell, 0U);
        putU32(badSpell, 0U);
        putU32(badSpell, 1U);
        putU32(badSpell, 0U);
        putU32(badSpell, 0U);
        corruptAndCheck(std::move(badSpell));
    }

    // WM v1 codec on WardPopulation: round-trip + reject bad flags byte & duplicate actor id (S8).
    WardPopulation popA(docksTiles(), hourOfDay(16), 0x1107ULL, content::contentDir());
    std::int32_t streetId = -1;
    for (const WardActor& a : popA.actors()) {
        if (a.visible() && isPerson(a.type)) {
            streetId = a.id;
            break;
        }
    }
    REQUIRE(streetId >= 0);
    popA.applyMoraleOffset(streetId, -1, 300);
    const std::vector<std::uint8_t> wm = popA.encodeMorale();
    REQUIRE(wm.size() >= 8U);
    CHECK(wm[0] == 'W');
    CHECK(wm[1] == 'M');
    CHECK(wm[2] == 1U);
    CHECK(wm[3] == 0U);

    WardPopulation popB(docksTiles(), hourOfDay(16), 0x1107ULL, content::contentDir());
    REQUIRE(popB.decodeMorale(wm.data(), wm.size()));
    CHECK(popB.moraleOffsetOf(streetId) == -1);
    CHECK(popB.encodeMorale() == wm);

    // Reject bad version, non-zero flags byte (data[3]), truncated, and duplicate actor ids.
    {
        auto b = wm;
        b[2] = 2U;
        CHECK_FALSE(popB.decodeMorale(b.data(), b.size()));
    }
    {
        auto b = wm;
        b[3] = 1U;  // S8: flags byte must be 0
        CHECK_FALSE(popB.decodeMorale(b.data(), b.size()));
    }
    CHECK_FALSE(popB.decodeMorale(wm.data(), wm.size() - 1));
    {
        std::vector<std::uint8_t> dupWm{'W', 'M', 1U, 0U};
        putU32(dupWm, 2U);
        putU32(dupWm, static_cast<std::uint32_t>(streetId));
        putU32(dupWm, 1U);
        putU64(dupWm, 500ULL);
        putU32(dupWm, static_cast<std::uint32_t>(streetId));
        putU32(dupWm, static_cast<std::uint32_t>(-1));
        putU64(dupWm, 600ULL);
        CHECK_FALSE(popB.decodeMorale(dupWm.data(), dupWm.size()));
    }
    CHECK(popB.moraleOffsetOf(streetId) == -1);
}

// ===========================================================================
// 8. Conditional hash-fold proof (R4/B5) & Twin-Session determinism
// ===========================================================================

TEST_CASE("Conditional hash folds only enter when Phase 11 state is present, and twin Sessions agree identically (R4/B5)") {
    // Population side: zero morale & zero player light leaves hash untouched;
    // adding either changes the hash, clearing restores it byte-for-byte.
    WardPopulation pop(docksTiles(), hourOfDay(16), 0x110CULL, content::contentDir());
    const std::uint64_t popBase = hashPopulation(pop);

    pop.setPlayerLightLuminance(17);
    const std::uint64_t popLit = hashPopulation(pop);
    CHECK(popLit != popBase);
    pop.setPlayerLightLuminance(0);
    CHECK(hashPopulation(pop) == popBase);

    std::int32_t streetId = -1;
    for (const WardActor& a : pop.actors()) {
        if (a.visible() && isPerson(a.type)) {
            streetId = a.id;
            break;
        }
    }
    REQUIRE(streetId >= 0);
    pop.applyMoraleOffset(streetId, +1, 300);
    CHECK(hashPopulation(pop) != popBase);
    pop.clearMoraleOffset(streetId);
    // Re-check hash after clearing morale (note Calm may lift Safety only if it was < kNeedLow;
    // at boot Safety is max, so clearing morale returns pop to exact popBase!).
    CHECK(hashPopulation(pop) == popBase);

    // Same-process twin-Session determinism across all Phase 11 spells (sim + codecs + 3D scene).
    auto runTwin = []() {
        render::SessionConfig cfg;
        cfg.contentDir = content::contentDir();
        cfg.timeOfDay = 19 * 3600;
        cfg.timeOfDayGiven = true;
        cfg.grantStarterSpells = true;
        render::Session session(cfg);
        const render::SpellLineResult res = render::runSpellLine(session, "all");
        CHECK(res.lightCast);
        CHECK(res.healCast);
        CHECK(res.boltMidFlight);
        CHECK(res.boltHit);
        CHECK(res.calmCleared);
        CHECK(res.frenzyBrawled);
        session.stepMany(MoveInput{}, 180);
        session.skipToHour(20);
        session.stepMany(MoveInput{}, 30);

        render3d::SceneRig rig;
        rig.refresh(session, 16.0F / 9.0F);
        struct Snap {
            std::vector<std::uint8_t> sp;
            std::vector<std::uint8_t> wm;
            std::uint64_t tavernH;
            std::uint64_t popH;
            std::uint64_t sceneH;
        };
        return Snap{
            session.tavern().encodeSpellState(),
            session.people().encodeMorale(),
            hashTavern(session.tavern()),
            hashPopulation(session.people()),
            render3d::sceneHash(rig.scene),
        };
    };

    const auto a = runTwin();
    const auto b = runTwin();
    CHECK(a.sp == b.sp);
    CHECK(a.wm == b.wm);
    CHECK(a.tavernH == b.tavernH);
    CHECK(a.popH == b.popH);
    CHECK(a.sceneH == b.sceneH);
}
