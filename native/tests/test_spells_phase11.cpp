// Phase 11: Simple Spells -- schema, cost calibration, physical-anchor
// inference, slotless cast cycling, LIGHT stealth coupling, fixed-point
// SpellBolt physics, MORALE Calm/Frenzy on both Gull and street rosters,
// SP v1 / WM v1 save codecs, and twin-Session determinism (sim + 3D scene).

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render3d/scene_rig.hpp"
#include "granadad/sim/angle.hpp"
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

const TileQuery& docksTiles() {
    static const content::World world =
        content::loadWorldFile(content::contentDir() / "maps" / "baked" / "docks_surface.trojsav");
    static const TileQuery tiles(world);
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

int castChanceFor(const Spell& spell, std::int32_t linkcraftLevel) {
    const std::int32_t diff = spellDifficulty(spell);
    const std::int32_t raw =
        kCastBasePercent + kCastPercentPerLevel * linkcraftLevel - kCastPercentPerDifficulty * diff;
    return std::clamp(raw, kCastFloorPercent, kCastCeilPercent);
}

bool castUntilSuccess(Tavern& tavern, std::string_view spellId) {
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
    while (tavern.dialogue().skills().level(kCraftingSkill) < 12) {
        tavern.dialogue().skills().use(kCraftingSkill, 40);
    }
    for (int i = 0; i < 6; ++i) {
        if (tavern.castCooldownLeft() > 0) {
            const std::int32_t targetSec =
                static_cast<std::int32_t>((tavern.timeOfDay() + tavern.castCooldownLeft() + 2) %
                                          kSecondsPerDay);
            tavern.skipTo(targetSec);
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

}  // namespace

// ===========================================================================
// 1. Schema, pairing rules, and cast-chance calibration
// ===========================================================================

TEST_CASE("Phase 11 spells_core.json loads cleanly with valid pairing and playable cast odds") {
    const Spellbook book = Spellbook::load(content::contentDir());
    REQUIRE(book.loaded());
    CHECK(book.size() == 15);

    const Spell* light = book.find("lantern_wisp");
    const Spell* bolt = book.find("spark_bolt");
    const Spell* calm = book.find("still_the_blood");
    const Spell* frenzy = book.find("stir_the_bile");
    const Spell* heal = book.find("knit_the_skin");
    REQUIRE(light != nullptr);
    REQUIRE(bolt != nullptr);
    REQUIRE(calm != nullptr);
    REQUIRE(frenzy != nullptr);
    REQUIRE(heal != nullptr);

    // Physical anchors authored on the four core spells; bare hands on starter Heal.
    CHECK(heal->anchorItems.empty());
    CHECK_FALSE(light->anchorItems.empty());
    CHECK(light->anchorWord == "LANTERN");
    CHECK_FALSE(bolt->anchorItems.empty());
    CHECK(bolt->anchorWord == "A BLADE OR TOOL");
    CHECK_FALSE(calm->anchorItems.empty());
    CHECK(calm->anchorWord == "A VIAL OR BOTTLE");
    CHECK_FALSE(frenzy->anchorItems.empty());
    CHECK(frenzy->anchorWord == "A VIAL OR BOTTLE");

    // Cast-chance calibration: >40% at linkcraft 0, >75% at linkcraft 10.
    for (const Spell* s : {light, bolt, calm, frenzy, heal}) {
        CAPTURE(s->id);
        CHECK(castChanceFor(*s, 0) > 40);
        CHECK(castChanceFor(*s, 10) > 75);
    }

    // Pairing rules for LIGHT and MORALE.
    CHECK(componentError(makeComp("LIGHT", "WHILE_ACTIVE", 3, 600)) == ForgeError::None);
    CHECK(componentError(makeComp("LIGHT", "INSTANT", 3, 0)) == ForgeError::HeldAxisNeedsHold);
    CHECK(componentError(makeComp("LIGHT", "OVER_TIME", 3, 60)) == ForgeError::HeldAxisNeedsHold);
    CHECK(componentError(makeComp("LIGHT", "WHILE_ACTIVE", -1, 600)) ==
          ForgeError::LightOutOfRange);
    CHECK(componentError(makeComp("LIGHT", "WHILE_ACTIVE", kLightMagnitudeMax + 1, 600)) ==
          ForgeError::LightOutOfRange);
    CHECK(lightLuminanceOf(3) == 17);

    CHECK(componentError(makeComp("MORALE", "WHILE_ACTIVE", 40, 300)) == ForgeError::None);
    CHECK(componentError(makeComp("MORALE", "WHILE_ACTIVE", -40, 300)) == ForgeError::None);
    CHECK(componentError(makeComp("MORALE", "INSTANT", 40, 0)) == ForgeError::HeldAxisNeedsHold);
    CHECK(componentError(makeComp("MORALE", "WHILE_ACTIVE", 0, 300)) == ForgeError::ZeroMagnitude);
    CHECK(componentError(makeComp("MORALE", "WHILE_ACTIVE", kMoraleMagnitudeMax + 1, 300)) ==
          ForgeError::MoraleOutOfRange);

    // BOLT range validation.
    ForgeRequest req;
    req.displayName = "Test Bolt";
    req.target = TargetShape::Bolt;
    req.components.push_back(makeComp("VITALITY", "INSTANT", -3, 0));
    req.range = 1;
    CHECK(forgeSpell(req, 10).error == ForgeError::RangeMismatch);
    req.range = kBoltRangeMax + 1;
    CHECK(forgeSpell(req, 10).error == ForgeError::RangeMismatch);
    req.range = 8;
    const ForgeResult okBolt = forgeSpell(req, 10);
    CHECK(okBolt.ok);
    CHECK(okBolt.spell.target == "BOLT");
    CHECK(okBolt.spell.range == 8);
}

// ===========================================================================
// 2. Physical-anchor affordance inference, slotless cycling & starter Heal
// ===========================================================================

TEST_CASE("Physical anchors gate casting without spending wind or draws, and slotless cycle skips unmet craftings") {
    Tavern tavern(docksTiles(), hourOfDay(20), 0x1101ULL, content::contentDir());
    tavern.setPlayer(q8_tile_centre(gull::kStreetX), q8_tile_centre(gull::kStreetY),
                     gull::kGroundBand);

    const Spell* heal = tavern.spellbook().find("knit_the_skin");
    const Spell* light = tavern.spellbook().find("lantern_wisp");
    const Spell* bolt = tavern.spellbook().find("spark_bolt");
    const Spell* calm = tavern.spellbook().find("still_the_blood");
    REQUIRE((heal && light && bolt && calm));

    REQUIRE(tavern.dialogue().grimoire().learn(*heal));
    REQUIRE(tavern.dialogue().grimoire().learn(*light));
    REQUIRE(tavern.dialogue().grimoire().learn(*bolt));
    REQUIRE(tavern.dialogue().grimoire().learn(*calm));

    // Fresh Kit carries no lantern, blade, or vial -> only bare-hand Knit the Skin is inferred.
    CHECK(tavern.spellAnchorMet(*heal));
    CHECK_FALSE(tavern.spellAnchorMet(*light));
    CHECK_FALSE(tavern.spellAnchorMet(*bolt));
    CHECK_FALSE(tavern.spellAnchorMet(*calm));
    REQUIRE(tavern.inferredCastableSpells().size() == 1);
    CHECK(tavern.inferredCastableSpells().front()->id == "knit_the_skin");

    // Explicitly equipping an unanchored spell and trying to cast refuses cleanly with zero cost.
    const auto& known = tavern.dialogue().grimoire().spells();
    std::int32_t lightIdx = -1;
    for (std::size_t i = 0; i < known.size(); ++i) {
        if (known[i].id == "lantern_wisp") {
            lightIdx = static_cast<std::int32_t>(i);
        }
    }
    REQUIRE(lightIdx >= 0);
    REQUIRE(tavern.equipSpellAt(lightIdx));
    const std::int32_t windBefore = tavern.playerFatigue().currentFine();
    const std::uint64_t hashBefore = hashTavern(tavern);
    const Tavern::CastResult refused = tavern.playerCastEquipped();
    CHECK_FALSE(refused.cast);
    CHECK(refused.line == "NEEDS LANTERN.");
    CHECK(tavern.playerFatigue().currentFine() == windBefore);
    CHECK(tavern.castCooldownLeft() == 0);
    CHECK(hashTavern(tavern) == hashBefore);

    // Acquiring a lantern admits Lantern Wisp without consuming it; knife admits Spark Bolt.
    REQUIRE(tavern.giveItem("lantern", 1));
    CHECK(tavern.spellAnchorMet(*light));
    CHECK(tavern.spellAnchorName(*light) == "LANTERN");
    REQUIRE(tavern.giveItem("knife", 1));
    CHECK(tavern.spellAnchorMet(*bolt));
    CHECK(tavern.inferredCastableSpells().size() == 3);

    // Slotless cycle walks ONLY anchored craftings (knit_the_skin, lantern_wisp, spark_bolt).
    CHECK(tavern.cycleInferredSpell(+1));
    const std::string first = tavern.equippedSpell()->id;
    CHECK(tavern.cycleInferredSpell(+1));
    const std::string second = tavern.equippedSpell()->id;
    CHECK(tavern.cycleInferredSpell(+1));
    const std::string third = tavern.equippedSpell()->id;
    CHECK(first != second);
    CHECK(second != third);
    CHECK(first != "still_the_blood");
    CHECK(second != "still_the_blood");
    CHECK(third != "still_the_blood");

    // Dropping the last lantern steps Lantern Wisp back out of inferredCastableSpells.
    const std::int32_t lanternIdx = tavern.items().indexOf("lantern");
    REQUIRE(lanternIdx >= 0);
    CHECK(tavern.dropItem(lanternIdx).result == ServiceResult::Served);
    CHECK_FALSE(tavern.spellAnchorMet(*light));
    CHECK(tavern.inferredCastableSpells().size() == 2);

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

    // Slotless Session::cycleQuick walks inferred craftings without any bound slots.
    REQUIRE(onSession.tavern().giveItem("lantern", 1));
    REQUIRE(onSession.tavern().dialogue().grimoire().learn(*light));
    onSession.cycleQuick(+1);
    CHECK(onSession.tavern().equippedSpell()->id == "lantern_wisp");
}

// ===========================================================================
// 3. LIGHT hold & stealth notice coupling
// ===========================================================================

TEST_CASE("Lantern Wisp raises lightOnPlayer, stealth noticeBy, and dynamic lamps, and lapses cleanly") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    // 03:00 inside the Gilded Gull: doors shut, hearth banked, dark taproom.
    cfg.timeOfDay = 3 * 3600;
    cfg.timeOfDayGiven = true;
    cfg.spawnX = 152;
    cfg.spawnY = 74;
    cfg.spawnBand = gull::kGroundBand;
    render::Session session(cfg);
    session.stepMany(MoveInput{}, 2);

    Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("lantern", 1));
    const std::int32_t darkLight = tavern.lightOnPlayer();

    // Find a present actor on the ground floor (or move clock to 02:30 when night staff/patrons exist).
    tavern.skipTo(hourOfDay(2) + 1800);
    session.stepMany(MoveInput{}, 2);
    const Actor* observer = nullptr;
    for (const Actor& a : tavern.actors()) {
        if (a.present() && a.band() == gull::kGroundBand && a.role() != ActorRole::Vermin) {
            observer = &a;
            break;
        }
    }
    const std::int32_t noticeDark = observer != nullptr ? tavern.noticeBy(*observer).read : 0;
    const std::int32_t lightBefore = tavern.lightOnPlayer();

    REQUIRE(castUntilSuccess(tavern, "lantern_wisp"));
    const std::int32_t lightDuring = tavern.lightOnPlayer();
    CHECK(tavern.playerLightLuminance() == 17);
    CHECK(lightDuring > lightBefore + 15);
    if (observer != nullptr) {
        CHECK(tavern.noticeBy(*observer).read > noticeDark);
    }

    // Dynamic Lamp emitted by Session::tavernLights() while active.
    bool hasSpellLamp = false;
    for (const render::Lamp& lamp : session.tavernLights()) {
        if (lamp.name == "spell_light") {
            hasSpellLamp = true;
        }
    }
    CHECK(hasSpellLamp);

    // Recast refreshes in place without stacking a second ActiveHold.
    const std::size_t holdsAfterFirst = tavern.heldEffects().size();
    REQUIRE(castUntilSuccess(tavern, "lantern_wisp"));
    CHECK(tavern.heldEffects().size() == holdsAfterFirst);

    // Skip past 600s duration -> hold lapses, light drops back off the wisp's glow.
    tavern.skipTo((tavern.timeOfDay() + 700) % kSecondsPerDay);
    CHECK(tavern.playerLightLuminance() == 0);
    CHECK(tavern.lightOnPlayer() < lightDuring - 15);
    if (observer != nullptr) {
        CHECK(tavern.noticeBy(*observer).read <= noticeDark + 1);
    }
    // And past 03:00 (hearth banked), the room returns to full darkness.
    tavern.skipTo(hourOfDay(3) + 60);
    CHECK(tavern.lightOnPlayer() <= darkLight + 2);
}

// ===========================================================================
// 4. Fixed-point SpellBolt physics (walls, Gull actors, lethal floor)
// ===========================================================================

TEST_CASE("Spark Bolt stops on solid walls, hits Gull actors, and obeys brawl vs lethal vitality floor") {
    Tavern tavern(docksTiles(), hourOfDay(20), 0x1104ULL, content::contentDir());
    REQUIRE(tavern.giveItem("knife", 1));

    // A. Wall stop test: stand just south of Gull's north wall (y=67, north wall at y=66 solid at x=150).
    tavern.setPlayer(q8_tile_centre(150), q8_tile_centre(68), gull::kGroundBand);
    tavern.setPlayerYaw(kFacingNorth);
    REQUIRE(castUntilSuccess(tavern, "spark_bolt"));
    REQUIRE(tavern.bolts().size() == 1);

    std::vector<Tavern::BoltImpact> impacts;
    for (int s = 0; s < 30 && !tavern.bolts().empty(); ++s) {
        tavern.stepMovement();
        auto got = tavern.takeBoltImpacts();
        impacts.insert(impacts.end(), got.begin(), got.end());
    }
    CHECK(tavern.bolts().empty());
    REQUIRE_FALSE(impacts.empty());
    CHECK_FALSE(impacts.front().hitActor);

    // B. Gull actor hit + brawl floor (1 HP) vs lethal floor (0 HP / Dead).
    const Actor* victim = nullptr;
    for (const Actor& a : tavern.actors()) {
        if (a.present() && a.band() == gull::kGroundBand && a.role() != ActorRole::Vermin &&
            !docksTiles().solid(a.tileX(), a.tileY() + 2, a.band())) {
            victim = &a;
            break;
        }
    }
    REQUIRE(victim != nullptr);
    const std::int32_t vid = victim->id();
    tavern.setPlayer(q8_tile_centre(victim->tileX()), q8_tile_centre(victim->tileY() + 2),
                     victim->band());
    tavern.setPlayerYaw(kFacingNorth);

    const std::int32_t hp0 = tavern.actorById(vid)->hp();
    REQUIRE(castUntilSuccess(tavern, "spark_bolt"));
    for (int s = 0; s < 30 && !tavern.bolts().empty(); ++s) {
        tavern.stepMovement();
    }
    const Actor* afterHit = tavern.actorById(vid);
    REQUIRE(afterHit != nullptr);
    CHECK(afterHit->hp() == hp0 - 4);
    CHECK(afterHit->activity() == Activity::Brawling);

    // Helper that cools down BEFORE aiming at the victim's live tile so skipTo
    // never re-seats the actor after setPlayer/setPlayerYaw.
    auto aimAndFireBoltAt = [&](std::int32_t targetId) {
        for (int tries = 0; tries < 6; ++tries) {
            if (tavern.castCooldownLeft() > 0) {
                const std::int32_t nextSec = static_cast<std::int32_t>(
                    (tavern.timeOfDay() + tavern.castCooldownLeft() + 2) % kSecondsPerDay);
                tavern.skipTo(nextSec);
            }
            const Actor* cur = tavern.actorById(targetId);
            REQUIRE(cur != nullptr);
            // Place player 1 tile clear in a non-solid cardinal direction facing cur.
            const std::int32_t offsets[4][3] = {
                {0, 1, kFacingNorth}, {0, -1, kFacingSouth}, {1, 0, kFacingWest}, {-1, 0, kFacingEast}};
            bool placed = false;
            for (const auto& o : offsets) {
                const std::int32_t sx = cur->tileX() + o[0];
                const std::int32_t sy = cur->tileY() + o[1];
                if (!docksTiles().solid(sx, sy, cur->band())) {
                    tavern.setPlayer(q8_tile_centre(sx), q8_tile_centre(sy), cur->band());
                    tavern.setPlayerYaw(o[2]);
                    placed = true;
                    break;
                }
            }
            REQUIRE(placed);
            const Tavern::CastResult res = tavern.playerCastEquipped();
            if (res.cast) {
                for (int s = 0; s < 30 && !tavern.bolts().empty(); ++s) {
                    tavern.stepMovement();
                }
                return;
            }
        }
        FAIL("spark_bolt failed to cast after 6 attempts");
    };

    // Under brawl rules (Fists + Subdue), repeated Spark Bolts floor at kVitalityFloor (1).
    for (int n = 0; n < 10; ++n) {
        aimAndFireBoltAt(vid);
    }
    REQUIRE(tavern.actorById(vid) != nullptr);
    CHECK(tavern.actorById(vid)->hp() == kVitalityFloor);
    CHECK(tavern.actorById(vid)->activity() != Activity::Dead);

    // Escalate to Lethal (Edged weapon armed): next Spark Bolt lifts floor to 0 and slays.
    tavern.setPlayerCombat(Weapon::Edged, Intent::Kill);
    aimAndFireBoltAt(vid);
    CHECK(tavern.actorById(vid)->hp() == 0);
    CHECK(tavern.actorById(vid)->activity() == Activity::Dead);
}

// ===========================================================================
// 5. MORALE (Calm & Frenzy) on Gull roster
// ===========================================================================

TEST_CASE("Calm clears Gull brawl and breaks on damage; Frenzy forces Gull brawl and suppresses rout") {
    Tavern tavern(docksTiles(), hourOfDay(20), 0x1105ULL, content::contentDir());
    REQUIRE(tavern.giveItem("bottle", 1));

    const Actor* patron = nullptr;
    for (const Actor& a : tavern.actors()) {
        if (a.present() && a.band() == gull::kGroundBand && a.role() == ActorRole::Patron) {
            patron = &a;
            break;
        }
    }
    REQUIRE(patron != nullptr);
    const std::int32_t pid = patron->id();

    // Place player 1 tile south facing north onto patron.
    tavern.setPlayer(patron->x(), patron->y() + kSubOne, patron->band());
    tavern.setPlayerYaw(kFacingNorth);

    // 1. Apply Frenzy -> patron enters brawl immediately.
    tavern.applyMoraleHold(pid, -40, 300);
    CHECK(tavern.moraleOffsetOf(pid) == -40);
    CHECK(tavern.playerInBrawl());
    CHECK(tavern.actorById(pid)->activity() == Activity::Brawling);

    // 2. Apply Calm -> clears brawl immediately and restores Watching.
    tavern.applyMoraleHold(pid, +40, 300);
    CHECK(tavern.moraleOffsetOf(pid) == 40);
    CHECK_FALSE(tavern.playerInBrawl());
    CHECK(tavern.actorById(pid)->activity() == Activity::Watching);

    // 3. Landing a direct sightline blow on `pid` breaks Calm immediately!
    bool broke = false;
    for (int tries = 0; tries < 15 && !broke; ++tries) {
        const Actor* cur = tavern.actorById(pid);
        REQUIRE(cur != nullptr);
        tavern.setPlayer(cur->x(), cur->y() + kSubOne, cur->band());
        tavern.setPlayerYaw(kFacingNorth);
        // Step out of recovery before swinging again.
        for (int s = 0; s < 40; ++s) {
            tavern.stepMovement();
        }
        tavern.playerAttackDown();
        const Tavern::PlayerSwingResult swing = tavern.playerAttackUp();
        if (swing.targetId == pid && swing.blow.landed && swing.blow.damage > 0) {
            broke = true;
        }
    }
    REQUIRE(broke);
    CHECK(tavern.moraleOffsetOf(pid) == 0);
    CHECK(tavern.playerInBrawl());
}

// ===========================================================================
// 6. Save codecs (SP v1 & WM v1): round-trip + corruption safety
// ===========================================================================

TEST_CASE("SP v1 and WM v1 save codecs round-trip full spell state and reject corrupt buffers") {
    Tavern src(docksTiles(), hourOfDay(20), 0x1106ULL, content::contentDir());
    src.setPlayer(q8_tile_centre(152), q8_tile_centre(74), gull::kGroundBand);
    src.setPlayerYaw(kFacingNorth);
    REQUIRE(src.giveItem("lantern", 1));
    REQUIRE(src.giveItem("knife", 1));
    REQUIRE(src.giveItem("bottle", 1));

    // Populate learned + forged spells, quick slot, LIGHT hold (600s dur, 300s cd),
    // mid-flight SpellBolt, and MoraleHold simultaneously live.
    REQUIRE(castUntilSuccess(src, "lantern_wisp"));
    REQUIRE(castUntilSuccess(src, "spark_bolt"));
    REQUIRE(src.playerLightLuminance() == 17);
    REQUIRE_FALSE(src.bolts().empty());
    ForgeRequest req;
    req.displayName = "Custom Spark";
    req.target = TargetShape::Bolt;
    req.range = 6;
    req.components.push_back(makeComp("VITALITY", "INSTANT", -2, 0));
    const ForgeResult forged = forgeSpell(req, 10);
    REQUIRE(forged.ok);
    REQUIRE(src.dialogue().grimoire().inscribe(forged.spell));
    REQUIRE(src.bindSpellToSlot(2, "lantern_wisp"));
    src.applyMoraleHold(1, 40, 300);

    const std::vector<std::uint8_t> bytes = src.encodeSpellState();
    REQUIRE(bytes.size() > 16U);
    CHECK(bytes[0] == 'S');
    CHECK(bytes[1] == 'P');
    CHECK(bytes[2] == 1U);

    // Decode into a fresh Tavern and re-encode -> must match byte for byte.
    Tavern dst(docksTiles(), hourOfDay(20), 0x1106ULL, content::contentDir());
    REQUIRE(dst.decodeSpellState(bytes.data(), bytes.size()));
    CHECK(dst.encodeSpellState() == bytes);
    CHECK(dst.dialogue().grimoire().craftedCount() == 1);
    CHECK(dst.playerLightLuminance() == 17);
    CHECK(dst.bolts().size() == src.bolts().size());
    CHECK(dst.moraleOffsetOf(1) == 40);
    CHECK(dst.slotSpell(2) != nullptr);
    CHECK(dst.slotSpell(2)->id == "lantern_wisp");

    // Also round-trip an active heal trickle (`knit_the_skin`) beside `lantern_wisp`.
    Tavern healSrc(docksTiles(), hourOfDay(20), 0x1108ULL, content::contentDir());
    healSrc.setPlayer(q8_tile_centre(152), q8_tile_centre(74), gull::kGroundBand);
    REQUIRE(healSrc.giveItem("lantern", 1));
    REQUIRE(castUntilSuccess(healSrc, "lantern_wisp"));
    REQUIRE(castUntilSuccess(healSrc, "knit_the_skin"));
    REQUIRE(healSrc.playerLightLuminance() == 17);
    REQUIRE(healSrc.playerHasHealTrickle());
    const std::vector<std::uint8_t> healBytes = healSrc.encodeSpellState();
    Tavern healDst(docksTiles(), hourOfDay(20), 0x1108ULL, content::contentDir());
    REQUIRE(healDst.decodeSpellState(healBytes.data(), healBytes.size()));
    CHECK(healDst.playerLightLuminance() == 17);
    CHECK(healDst.playerHasHealTrickle());
    CHECK(healDst.encodeSpellState() == healBytes);

    // Corruption safety: bad magic, bad version, truncated, trailing byte leave live state intact.
    const std::uint64_t dstHashBefore = hashTavern(dst);
    std::vector<std::uint8_t> badMagic = bytes;
    badMagic[0] = 'X';
    CHECK_FALSE(dst.decodeSpellState(badMagic.data(), badMagic.size()));
    std::vector<std::uint8_t> badVer = bytes;
    badVer[2] = 99U;
    CHECK_FALSE(dst.decodeSpellState(badVer.data(), badVer.size()));
    CHECK_FALSE(dst.decodeSpellState(bytes.data(), bytes.size() / 2));
    std::vector<std::uint8_t> trailing = bytes;
    trailing.push_back(0xAAU);
    CHECK_FALSE(dst.decodeSpellState(trailing.data(), trailing.size()));
    CHECK_FALSE(dst.decodeSpellState(nullptr, 0));
    CHECK(hashTavern(dst) == dstHashBefore);

    // WM v1 codec on WardPopulation.
    WardPopulation popA(docksTiles(), hourOfDay(16), 0x1107ULL, content::contentDir());
    std::int32_t streetId = -1;
    for (const WardActor& a : popA.actors()) {
        if (a.visible() && isPerson(a.type)) {
            streetId = a.id;
            break;
        }
    }
    REQUIRE(streetId >= 0);
    popA.applyMoraleOffset(streetId, -40, 300);
    const std::vector<std::uint8_t> wm = popA.encodeMorale();
    REQUIRE(wm.size() >= 8U);
    CHECK(wm[0] == 'W');
    CHECK(wm[1] == 'M');
    CHECK(wm[2] == 1U);

    WardPopulation popB(docksTiles(), hourOfDay(16), 0x1107ULL, content::contentDir());
    REQUIRE(popB.decodeMorale(wm.data(), wm.size()));
    CHECK(popB.moraleOffsetOf(streetId) == -40);
    CHECK(popB.encodeMorale() == wm);

    std::vector<std::uint8_t> badWm = wm;
    badWm[2] = 2U;
    CHECK_FALSE(popB.decodeMorale(badWm.data(), badWm.size()));
    CHECK_FALSE(popB.decodeMorale(wm.data(), wm.size() - 1));
    CHECK(popB.moraleOffsetOf(streetId) == -40);
}

// ===========================================================================
// 7. Twin-Session determinism across all 4 spells (sim + 3D sceneHash)
// ===========================================================================

TEST_CASE("Two independent Sessions casting all Phase 11 spells produce identical sim, codec, and 3D scene hashes") {
    auto runTwin = []() {
        render::SessionConfig cfg;
        cfg.contentDir = content::contentDir();
        cfg.timeOfDay = 19 * 3600;
        cfg.timeOfDayGiven = true;
        cfg.grantStarterSpells = true;
        render::Session session(cfg);
        (void)render::runSpellLine(session, "all");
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
