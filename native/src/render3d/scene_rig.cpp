#include "granadad/render3d/scene_rig.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render3d/actor_instances.hpp"
#include "granadad/render3d/gear_look.hpp"
#include "granadad/render3d/ground_items.hpp"
#include "granadad/render3d/light_model.hpp"
#include "granadad/render3d/outfall_stage.hpp"
#include "granadad/render3d/viewmodel.hpp"

namespace granadad::render3d {

namespace sim = granadad::sim;

std::string rigModelDir() {
    return (content::contentDir() / "art" / "lot-3d" / "characters").string();
}

std::string staticModelDir() {
    return (content::contentDir() / "art" / "lot-3d" / "static").string();
}

namespace {

/// PHASE 6, VERIFICATION ONLY (--sheet=): a row of figures standing in front
/// of the eye, facing it, in place of the ward's people. `mode` 1 is one
/// figure per animation clip, each caught on the frame that shows it best;
/// 2 is one per kind of body, alternately a man and a woman, standing.
std::vector<ActorInstance> figure_sheet(const render::Session& session, int mode) {
    std::vector<ActorInstance> out;
    const render::Camera cam = session.camera();
    const float fx = std::sin(cam.yaw);
    const float fy = -std::cos(cam.yaw);
    const float rx = std::cos(cam.yaw);
    const float ry = std::sin(cam.yaw);
    const float up = render::bandSurface(session.body().band());
    struct Pose {
        ActorClip clip;
        std::uint32_t frame;
    };
    const Pose clips[] = {{ActorClip::Idle, 30},       {ActorClip::Walk, 13},
                          {ActorClip::PunchRight, 17}, {ActorClip::PunchLeft, 17},
                          {ActorClip::Block, 10},      {ActorClip::Talk, 30},
                          {ActorClip::Hit, 6},         {ActorClip::Recover, 9999},
                          {ActorClip::Death, 9999}};
    const sim::WardType kinds[] = {
        sim::WardType::Serf,   sim::WardType::Shopkeeper,        sim::WardType::Sailor,
        sim::WardType::Fisher, sim::WardType::MilitiaWatch,      sim::WardType::Wastrel,
        sim::WardType::Urchin, sim::WardType::Thief,             sim::WardType::PriestOfTheFlame,
        sim::WardType::DiscipleOfTheFlame, sim::WardType::AnimalKeeper, sim::WardType::Carter};
    const int count = mode == 1 ? 9 : 12;
    for (int i = 0; i < count; ++i) {
        const float across = (static_cast<float>(i) - static_cast<float>(count - 1) * 0.5F) * 0.8F;
        const float depth = mode == 1 ? 4.4F : 5.0F;
        const float px = cam.x + fx * depth + rx * across;
        const float py = cam.y + fy * depth + ry * across;
        ActorInstance body;
        sim::WardType type = mode == 1 ? sim::WardType::Sailor : kinds[i];
        const std::int32_t id = mode == 1 ? 21 : 40 + i * 7;
        const bool female = mode == 1 ? false : (i % 2 == 1);
        const ActorLook look = actorLookFor(type, id, female);
        body.lookKey = look.key();
        body.instance.meshId = figureMeshId(look);
        body.instance.position = toScene(px, py, up);
        body.instance.yaw = cam.yaw + 3.14159265F;
        body.instance.scale = actorInstanceScale(type) * actorHeightJitter(id);
        body.instance.tint = Rgba8{255, 255, 255, 255};
        body.skinned = true;
        body.clip = mode == 1 ? clips[i].clip : ActorClip::Idle;
        body.clipFrame = mode == 1 ? clips[i].frame : 30U;
        out.push_back(body);
    }
    return out;
}

/// Phase 11: builds a clean unit faceted octahedron crystal mesh (CCW front
/// faces, bright white vertex colours tinted per instance) for glowing bolts,
/// wisps, and status motes.
[[nodiscard]] MeshData buildSpellCrystalMesh(std::uint32_t meshId, float rx, float ry) {
    MeshData mesh;
    mesh.id = meshId;
    mesh.version = 1U;
    const Vec3 verts[6] = {
        {0.0F, ry, 0.0F},    // 0 top
        {rx, 0.0F, 0.0F},    // 1 +X
        {0.0F, 0.0F, rx},    // 2 +Z
        {-rx, 0.0F, 0.0F},   // 3 -X
        {0.0F, 0.0F, -rx},   // 4 -Z
        {0.0F, -ry, 0.0F},   // 5 bottom
    };
    const std::uint16_t faces[8][3] = {
        {0, 2, 1}, {0, 3, 2}, {0, 4, 3}, {0, 1, 4},
        {5, 1, 2}, {5, 2, 3}, {5, 3, 4}, {5, 4, 1},
    };
    for (int f = 0; f < 8; ++f) {
        const Vec3& a = verts[faces[f][0]];
        const Vec3& b = verts[faces[f][1]];
        const Vec3& c = verts[faces[f][2]];
        const Vec3 e1{b.x - a.x, b.y - a.y, b.z - a.z};
        const Vec3 e2{c.x - a.x, c.y - a.y, c.z - a.z};
        Vec3 n{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
        const float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
        if (len > 1.0e-5F) {
            n.x /= len;
            n.y /= len;
            n.z /= len;
        }
        // Subtle top/bottom facet brightness gradient so crystal facets read crisp.
        const std::uint8_t shade = f < 4 ? 255U : 210U;
        const std::uint16_t base = static_cast<std::uint16_t>(mesh.positions.size() / 3U);
        const Vec3 tri[3] = {a, b, c};
        for (int k = 0; k < 3; ++k) {
            mesh.positions.push_back(tri[k].x);
            mesh.positions.push_back(tri[k].y);
            mesh.positions.push_back(tri[k].z);
            mesh.normals.push_back(n.x);
            mesh.normals.push_back(n.y);
            mesh.normals.push_back(n.z);
            mesh.colours.push_back(shade);
            mesh.colours.push_back(shade);
            mesh.colours.push_back(shade);
            mesh.colours.push_back(255U);
        }
        mesh.indices.push_back(base);
        mesh.indices.push_back(static_cast<std::uint16_t>(base + 1U));
        mesh.indices.push_back(static_cast<std::uint16_t>(base + 2U));
    }
    return mesh;
}

[[nodiscard]] Rgba8 spellColourFor(sim::EffectKind effect, std::int32_t magnitude) noexcept {
    if (effect == sim::EffectKind::Morale) {
        return magnitude > 0 ? Rgba8{115, 212, 255, 255} : Rgba8{255, 62, 38, 255};
    }
    if (effect == sim::EffectKind::Light) {
        return Rgba8{255, 218, 125, 255};
    }
    return magnitude < 0 ? Rgba8{255, 168, 48, 255} : Rgba8{255, 224, 104, 255};
}

/// Phase 11: emits deterministic render-only 3D spell visuals (flying SpellBolts,
/// Calm/Frenzy morale crown motes on Gull + street actors, player Lantern Wisp
/// shoulder orb, rising self-heal motes, and fading bolt impact bursts).
void putSpellEffects(SceneDescription& scene, const render::Session& session,
                     const StaticCatalogue& catalogue, bool perPixel) {
    const sim::Tavern& tavern = session.tavern();
    const sim::WardPopulation& people = session.people();
    const bool hasLight = tavern.playerLightLuminance() > 0;
    const bool hasHeal = tavern.playerHasHealTrickle();
    const bool hasBolts = !tavern.bolts().empty();
    const bool hasImpacts = !session.impactMotes().empty();
    const bool hasGullMorale = !tavern.moraleHolds().empty();
    const bool hasStreetMorale = !people.moraleHolds().empty();
    if (!hasLight && !hasHeal && !hasBolts && !hasImpacts && !hasGullMorale && !hasStreetMorale) {
        return;
    }

    constexpr std::uint32_t kBoltMeshId = kSpellMeshIdBase + 0U;
    constexpr std::uint32_t kMoteMeshId = kSpellMeshIdBase + 1U;
    if (scene.findMesh(kBoltMeshId) == nullptr) {
        scene.putMesh(buildSpellCrystalMesh(kBoltMeshId, 0.16F, 0.22F));
    }
    if (scene.findMesh(kMoteMeshId) == nullptr) {
        scene.putMesh(buildSpellCrystalMesh(kMoteMeshId, 0.085F, 0.115F));
    }

    const render::Camera cam = session.camera();
    const Vec3 eye = toScene(cam.x, cam.y, cam.z);
    const render::SkyState sky = session.sky();
    const float phase = static_cast<float>(session.body().stepCount() % 36000) * 0.12F;

    const PieceSpec* flame = catalogue.piece(PieceRole::Flame);
    const int flameIndex =
        flame != nullptr ? catalogue.pieceIndex(PieceRole::Flame, flame->variant) : -1;
    const bool canHalo = flame != nullptr && flameIndex >= 0 && !scene.pieces.empty();

    auto addHalo = [&](Vec3 anchor, Rgba8 colour, float size, std::uint8_t alpha) {
        if (!canHalo || alpha == 0U) {
            return;
        }
        Rgba8 tint = colour;
        tint.a = alpha;
        StaticInstance halo;
        halo.piece = static_cast<std::uint16_t>(flameIndex);
        halo.role = static_cast<std::uint8_t>(PieceRole::Flame);
        halo.scale = Vec3{size / std::max(0.01F, flame->width) * flame->scale,
                          size / std::max(0.01F, flame->height) * flame->scale,
                          -1.0F * flame->scale};
        halo.tint = tint;
        halo.tint2 = tint;
        halo.tint3 = tint;
        halo.tint4 = tint;
        halo.mode = kDrawHalo;
        halo.gradientFrom = 0.0F;
        halo.gradientTo = flame->width;
        halo.gradientFromZ = 0.0F;
        halo.gradientToZ = flame->height;
        faceHaloToEye(halo, *flame, anchor, eye, sky.veil);
        scene.statics.push_back(halo);
    };

    // 1. Mid-flight SpellBolts: bright spinning crystal core + soft outer halo
    // + ONE smooth Q8 ScenePointLight per bolt (B2, never duplicated in dynamicLamps).
    for (const sim::Tavern::SpellBolt& bolt : tavern.bolts()) {
        const float bx = static_cast<float>(bolt.xQ8) / 256.0F;
        const float by = static_cast<float>(bolt.yQ8) / 256.0F;
        const float bz = render::bandSurface(bolt.band) + 1.08F;
        const Vec3 pos = toScene(bx, by, bz);
        sim::EffectKind visualKind = sim::EffectKind::Vitality;
        std::int32_t visualMag = -1;
        if (!bolt.components.empty()) {
            visualKind = sim::effectKindOf(bolt.components.front().effect);
            visualMag = bolt.components.front().magnitude;
            for (const sim::SpellComponent& c : bolt.components) {
                const sim::EffectKind ck = sim::effectKindOf(c.effect);
                if (ck == sim::EffectKind::Vitality && c.magnitude < 0) {
                    visualKind = ck;
                    visualMag = c.magnitude;
                    break;
                }
            }
        }
        const Rgba8 colour = spellColourFor(visualKind, visualMag);

        Instance core;
        core.meshId = kBoltMeshId;
        core.position = pos;
        core.yaw = phase * 1.5F + static_cast<float>(bolt.id) * 0.7F;
        core.scale = 1.45F;
        core.tint = colour;
        core.surface = kSurfaceFar;
        scene.instances.push_back(core);

        addHalo(pos, colour, 1.35F, 240U);

        if (perPixel) {
            ScenePointLight pl;
            pl.position = pos;
            pl.colour = Vec3{static_cast<float>(colour.r) / 255.0F,
                             static_cast<float>(colour.g) / 255.0F,
                             static_cast<float>(colour.b) / 255.0F};
            pl.radius = 6.2F;
            pl.peak = 1.65F;
            pl.flicker = static_cast<std::uint32_t>(bolt.id) * 2654435761U;
            pl.flickerDepth = 0.08F;
            scene.lights.push_back(pl);
        }
    }

    // 2. Active Calm / Frenzy morale holds on Gull and street actors.
    auto emitMoraleCrown = [&](float ax, float ay, std::int32_t band, std::int32_t offset,
                               std::int32_t seedId) {
        const float dx = ax - cam.x;
        const float dy = ay - cam.y;
        if (dx * dx + dy * dy > 36.0F * 36.0F) {
            return;
        }
        const Rgba8 colour = spellColourFor(sim::EffectKind::Morale, offset);
        const float crownZ = render::bandSurface(band) + 1.98F;
        const float baseAngle = phase * (offset > 0 ? 0.55F : 1.35F) + static_cast<float>(seedId);
        const float orbitR = offset > 0 ? 0.30F : 0.26F;
        for (int k = 0; k < 3; ++k) {
            const float a = baseAngle + static_cast<float>(k) * (6.2831853F / 3.0F);
            const float bob = 0.06F * std::sin(phase * 0.9F + static_cast<float>(k) * 2.1F);
            const Vec3 mPos =
                toScene(ax + std::cos(a) * orbitR, ay + std::sin(a) * orbitR, crownZ + bob);
            Instance mote;
            mote.meshId = kMoteMeshId;
            mote.position = mPos;
            mote.yaw = a;
            mote.scale = 1.05F;
            mote.tint = colour;
            mote.surface = kSurfaceFar;
            scene.instances.push_back(mote);
        }
        const Vec3 crownPos = toScene(ax, ay, crownZ);
        addHalo(crownPos, colour, 0.90F, 215U);
        if (perPixel) {
            ScenePointLight pl;
            pl.position = crownPos;
            pl.colour = Vec3{static_cast<float>(colour.r) / 255.0F,
                             static_cast<float>(colour.g) / 255.0F,
                             static_cast<float>(colour.b) / 255.0F};
            pl.radius = 2.6F;
            pl.peak = 0.85F;
            pl.flicker = static_cast<std::uint32_t>(seedId * 2654435761U);
            pl.flickerDepth = 0.05F;
            scene.lights.push_back(pl);
        }
    };

    for (const sim::Tavern::MoraleHold& hold : tavern.moraleHolds()) {
        if (tavern.moraleOffsetOf(hold.actorId) == 0) {
            continue;
        }
        const sim::Actor* actor = tavern.actorById(hold.actorId);
        if (actor == nullptr || !actor->present() || sim::isFloored(actor->activity())) {
            continue;
        }
        emitMoraleCrown(static_cast<float>(actor->x()) / 256.0F,
                        static_cast<float>(actor->y()) / 256.0F, actor->band(), hold.offset,
                        hold.actorId);
    }

    for (const sim::WardPopulation::WardMoraleHold& hold : people.moraleHolds()) {
        if (people.moraleOffsetOf(hold.actorId) == 0) {
            continue;
        }
        if (hold.actorId < 0 ||
            static_cast<std::size_t>(hold.actorId) >= people.actors().size()) {
            continue;
        }
        const sim::WardActor& actor = people.actors()[static_cast<std::size_t>(hold.actorId)];
        if (!actor.visible()) {
            continue;
        }
        emitMoraleCrown(static_cast<float>(actor.x) + 0.5F, static_cast<float>(actor.y) + 0.5F,
                        actor.band, hold.offset, hold.actorId + 1000);
    }

    // 3. Player LIGHT hold (Lantern Wisp): smooth Q8 warm point light pool on
    // the cobbles and walls around the caster (B2 -- never enters dynamicLamps)
    // plus a warm foreground shoulder orb.
    if (hasLight) {
        const std::int32_t lum = tavern.playerLightLuminance();
        const float fx = std::sin(cam.yaw);
        const float fy = -std::cos(cam.yaw);
        const float rx = std::cos(cam.yaw);
        const float ry = std::sin(cam.yaw);
        const float bob = 0.04F * std::sin(phase * 0.7F);
        const float wx = cam.x + fx * 0.92F + rx * 0.36F;
        const float wy = cam.y + fy * 0.92F + ry * 0.36F;
        const float wz = cam.z + 0.02F + bob;
        const Vec3 wispPos = toScene(wx, wy, wz);
        const Rgba8 wispColour = spellColourFor(sim::EffectKind::Light, 3);

        Instance orb;
        orb.meshId = kMoteMeshId;
        orb.position = wispPos;
        orb.yaw = phase * 0.6F;
        orb.scale = 0.54F;
        orb.tint = wispColour;
        orb.surface = kSurfaceFar;
        scene.instances.push_back(orb);
        // Warm translucent glow shell + flame halo so the Lantern Wisp reads as
        // a warm glowing orb rather than a flat pale polygon against night sky.
        Instance wispGlow;
        wispGlow.meshId = kMoteMeshId;
        wispGlow.position = wispPos;
        wispGlow.yaw = -phase * 0.45F;
        wispGlow.scale = 1.05F;
        wispGlow.tint = Rgba8{255, 206, 108, 120};
        wispGlow.surface = kSurfaceFar;
        scene.veils.push_back(wispGlow);
        addHalo(wispPos, Rgba8{255, 214, 120, 255}, 1.05F, 235U);

        if (perPixel) {
            ScenePointLight pl;
            // Anchor the smooth Q8 point light at the wisp so the warm pool
            // radiates directly from the orb onto the cobbles and walls.
            pl.position = toScene(wx, wy, wz - 0.10F);
            pl.colour = Vec3{1.0F, 0.80F, 0.42F};
            pl.radius = static_cast<float>(sim::lightRadiusQ4(lum)) / 16.0F + 2.4F;
            pl.peak = 2.05F;
            pl.flicker = 0x57495350U;
            pl.flickerDepth = 0.04F;
            scene.lights.push_back(pl);
        }
    }

    // 4. Player self-heal trickle (Knit the Skin): close-foreground rising gold
    // peripheral motes around the caster's body (never scattered across distant air).
    if (hasHeal) {
        const float fx = std::sin(cam.yaw);
        const float fy = -std::cos(cam.yaw);
        const float rx = std::cos(cam.yaw);
        const float ry = std::sin(cam.yaw);
        const Rgba8 healColour = spellColourFor(sim::EffectKind::Vitality, 1);
        for (int k = 0; k < 4; ++k) {
            const float cycle = std::fmod(phase * 0.16F + static_cast<float>(k) * 0.25F, 1.0F);
            const float side = (k == 0 ? -0.36F : (k == 1 ? 0.36F : (k == 2 ? -0.24F : 0.26F)));
            const float forward = 0.68F + 0.04F * static_cast<float>(k & 1);
            const float mx = cam.x + fx * forward + rx * side;
            const float my = cam.y + fy * forward + ry * side;
            const float mz = cam.z - 0.30F + cycle * 0.50F;
            const Vec3 mPos = toScene(mx, my, mz);
            Instance mote;
            mote.meshId = kMoteMeshId;
            mote.position = mPos;
            mote.yaw = phase + static_cast<float>(k) * 1.7F;
            mote.scale = 0.48F;
            mote.tint = healColour;
            mote.surface = kSurfaceFar;
            scene.instances.push_back(mote);
            addHalo(mPos, healColour, 0.34F, 185U);
        }
        if (perPixel) {
            ScenePointLight pl;
            pl.position = toScene(cam.x + fx * 0.5F, cam.y + fy * 0.5F, cam.z - 0.15F);
            pl.colour = Vec3{1.0F, 0.88F, 0.42F};
            pl.radius = 2.6F;
            pl.peak = 0.55F;
            pl.flicker = 0x4845414CU;
            pl.flickerDepth = 0.06F;
            scene.lights.push_back(pl);
        }
    }

    // 5. Expanding/fading bolt impact bursts (18 steps), drawn in the translucent
    // veil pass (N1: depth-tested, no depth write so a fading flash never hides
    // the body it struck).
    for (const render::Session::ImpactMote& m : session.impactMotes()) {
        if (m.stepsLeft <= 0 || m.totalSteps <= 0) {
            continue;
        }
        const float life = static_cast<float>(m.stepsLeft) / static_cast<float>(m.totalSteps);
        const float ix = static_cast<float>(m.xQ8) / 256.0F;
        const float iy = static_cast<float>(m.yQ8) / 256.0F;
        const float iz = render::bandSurface(m.band) + 1.08F;
        const Vec3 pos = toScene(ix, iy, iz);
        const Rgba8 colour = spellColourFor(m.effect, m.magnitude);

        Instance flash;
        flash.meshId = kBoltMeshId;
        flash.position = pos;
        flash.yaw = (1.0F - life) * 4.5F;
        flash.scale = 0.75F + (1.0F - life) * 1.15F;
        flash.tint = Rgba8{colour.r, colour.g, colour.b,
                           static_cast<std::uint8_t>(std::clamp(life * 255.0F, 0.0F, 255.0F))};
        flash.surface = kSurfaceFar;
        scene.veils.push_back(flash);
        addHalo(pos, colour, 0.9F + (1.0F - life) * 0.85F,
                static_cast<std::uint8_t>(std::clamp(life * 230.0F, 0.0F, 230.0F)));
    }
}

}  // namespace

void SceneRig::refresh(const render::Session& session, float aspect) {
    if (world == nullptr) {
        catalogue = StaticCatalogue::load(
            staticCataloguePath(content::contentDir()));
        if (!catalogue.error().empty()) {
            std::printf("granadad: render3d: piece catalogue: %s -- the chunk mesh stands\n",
                        catalogue.error().c_str());
        }
        for (const std::string& warning : catalogue.warnings()) {
            std::printf("granadad: render3d: piece catalogue: %s\n", warning.c_str());
        }
        world = std::make_unique<WorldScene>(
            session.tiles(), session.atlas(), &session.glow(), &catalogue,
            &session.lamps());
    }
    WorldSceneParams params;
    params.timeOfDaySeconds = session.renderTimeOfDay();  // G1: dusk under the ending
    // WEATHER: the session's sky -- live off the seed, the day and the
    // clock, or pinned by --weather. Render-only; the sim never sees it.
    params.weather = session.weather();
    params.dynamicLamps = session.tavernLights();
    params.perPixel = perPixel;
    // The render clock the flames waver by: the body's own step count at
    // sixty a second, so a scripted capture is the same frame twice. It
    // is read by the flicker and by nothing in the sim.
    params.renderClock = static_cast<float>(session.body().stepCount() % 360000) / 60.0F;
    // CLIMAX (V7/P6): the lens kept off the walls and the bars beside it.
    const render::Camera lens = clearEyeOfWalls(session.camera(), session.tiles(), session.body().band());
    world->refresh(scene, lens, aspect, params);
    // KIT BUILD: the things on the tiles -- the room's hashed ground
    // list, the four strongboxes and the snug's bale -- as Item pieces
    // off the same catalogue, appended after the placed pieces (whose
    // table they index). Per frame, off sim state, never written back:
    // TAKE removes a thing in the sim and the next frame has one fewer.
    {
        const std::vector<StaticInstance> things = groundItemInstances(
            session, catalogue, session.camera(), 40.0F, world->pool(), &world->spill(), perPixel);
        scene.statics.insert(scene.statics.end(), things.begin(), things.end());
        // And a lantern on a table burns like one on a wall: its halo,
        // drawn last with every other (the adapter defers kDrawHalo).
        const std::vector<StaticInstance> glows =
            groundItemHalos(session, catalogue, session.camera(), 40.0F);
        // PHASE 9 ROUND 5: the gear on the ground is the hand's own meshes,
        // and the armourer's pitch its trestles and rack (putGroundGear).
        putGroundGear(scene, session, session.camera(), world->pool(), perPixel);
        scene.statics.insert(scene.statics.end(), glows.begin(), glows.end());
    }
    // PHASE 11: glowing spell bolts, Calm/Frenzy actor crown motes, Lantern
    // Wisp orb, heal motes, and bolt impact bursts (pure function of sim state).
    putSpellEffects(scene, session, catalogue, perPixel);
    // A LANE: the people. Sixteen placeholder rigs put once (the adapter
    // swaps in the glb by name where it has one), and the instances
    // rewritten every frame off the roster with wardSprites' own slide.
    putActorRigs(scene);
    // The bodies stand in the same pool the walls and cobbles wear
    // (WorldScene::pool), so a figure beside a lantern at night is lit
    // by that lantern and not drawn in its daylight coat.
    ActorSceneParams actorParams;
    actorParams.pool = world->pool();
    actorParams.spill = &world->spill();
    actorParams.perPixel = perPixel;
    scene.actors = actorInstances(session, session.camera(), actorParams);
    // PHASE 15 R3-STAGE: the Outfall's staged moments -- Gabri at the bars,
    // the ember in the Thin Fellow's face, the clue props' lights.
    putOutfallStage(scene, session, catalogue, perPixel);
    // PHASE 15 G1: the ending's quay is a set. Nobody walks through the
    // cards -- no backs to the camera, no bear pelt over the last line.
    if (session.endingVistaUp()) {
        scene.actors.clear();
    }
    // --- R3-BODIES: nobody drawn inside the eye (render-only) ---
    keepBodiesOffTheEye(scene.actors, session.camera());
    // --- end R3-BODIES ---
    // PHASE 6: and the figure of every person in sight (one mesh a look).
    if (sheet == 1 || sheet == 2) {
        scene.actors = figure_sheet(session, sheet);
    // --- R3-BODIES: --sheet=cast (4) and cast-far (5) ---
    } else if (sheet >= 4 && sheet <= 8) {
        // CLIMAX (V5): 6 is --sheet=cast-gull, the Gull's people; 7 and 8
        // its two halves, a rank each.
        scene.actors = castLineup(session.camera(), render::bandSurface(session.body().band()),
                                  sheet == 5 ? 10.0F : 4.0F, sheet >= 6 ? sheet - 5 : 0, &session.tiles(),
                                  session.body().band());
    // --- end R3-BODIES ---
    } else if (sheet == 3) {
        // PHASE 9, --sheet=gear: the player's own figure, dressed in what
        // the Kit says he is wearing, stood in front of the eye and facing
        // it -- ADDED to the crowd, so the ward's people stay where they
        // are. Off the sim's worn rows, never written back.
        // It stands on a tile a body could stand on, in sight of the eye, at
        // about three tiles -- framed head to boots at the level look -- or
        // is not added at all.
        const GearLook gear = gearLookOf(session.tavern().kit(), session.tavern().items());
        const render::Camera eye = session.camera();
        const std::int32_t band = session.body().band();
        float px = 0.0F;
        float py = 0.0F;
        if (playerFigureSpot(session.tiles(), eye, band, px, py)) {
            // The stage cleared first: nobody of the crowd at the figure's
            // elbow, at the eye's, or standing between them. Render-only;
            // the sim's people are where they are.
            clearSheetStage(scene.actors, eye, px, py);
            scene.actors.push_back(playerFigureInstance(eye, px, py, render::bandSurface(band), gear,
                                                        session.config().figureOrbitDegrees));
        }
    }
    putActorFigures(scene, scene.actors);
    // V LANE: the player's own hands. The placeholder parts put once
    // (the adapter swaps in the arms glb by name where it has one), the
    // pose rewritten every frame off Session::viewmodel() -- the machine
    // step() runs beside the sim, so a scripted swing photographs the
    // same frame on every machine.
    putViewmodelMeshes(scene);
    // CLIMAX (P5): the light at the eye, the 3D frame's, which every part
    // of the hands is dressed in (not only the licensed arms' tint).
    Rgba8 eyeLight{255, 255, 255, 255};
    const Rgba8* lightAt = nullptr;
    if (perPixel) {
        // The hands are drawn in their own pass, in view space, where the
        // per-pixel light cannot reach: they wear the light at the eye, by
        // the same model (litSurface), clipped at one.
        const Vec3 light = litSurface(
            scene.shading, scene.lights, scene.camera.position, Vec3{0.0F, 0.6F, 0.8F});
        const auto channel = [](float l) {
            return static_cast<std::uint8_t>(std::clamp(l, 0.0F, 1.0F) * 255.0F + 0.5F);
        };
        // CLIMAX (V4): with a shoulder, hue kept -- the hands light past
        // the tint (lightViewmodelPart's 1.26 key), so a tint at one blew
        // the left fist out to pure white in the ember's flare (escape.png).
        const float peak = std::max({light.x, light.y, light.z});
        constexpr float kKnee = 0.72F;
        constexpr float kCap = 0.86F;
        const float scale = peak > kKnee
                                ? (kKnee + (kCap - kKnee) * (1.0F - std::exp(-(peak - kKnee) / (kCap - kKnee)))) / peak
                                : 1.0F;
        eyeLight = Rgba8{channel(light.x * scale), channel(light.y * scale), channel(light.z * scale), 255};
        lightAt = &eyeLight;
    }
    scene.viewmodel = viewmodelInstance(session, handsKind, lightAt);
    // CLIMAX (V10): Gabri's lantern in your fist is the camp lantern the
    // quay hangs and he held out through the bars -- the licensed model,
    // its glass lit while the ember's in it -- not the placeholder box.
    if (scene.viewmodel.shield == static_cast<std::uint8_t>(ViewmodelShield::Lantern)) {
        if (const PieceSpec* lamp = catalogue.itemPiece("lantern"); lamp != nullptr) {
            scene.viewmodel.lanternPiece = catalogue.pieceIndex(lamp->role, lamp->variant);
            scene.viewmodel.lanternScale = lamp->scale * 0.62F;
            scene.viewmodel.lanternPane =
                session.emberInHand() ? Rgba8{255, 232, 178, 255} : Rgba8{58, 54, 46, 255};
        }
    }
    if (sheet == 3 || session.epilogueOpen() || session.creditsOpen() ||
        session.guiseMenuOpen() || session.titleOpen() || session.tradeOpen()) {
        // --sheet=gear, full-screen front pages (title, guise picker, epilogue,
        // credits), and the trade modal hide the player's held weapon/hands so
        // nothing bleeds across framed overlays or panes.
        scene.viewmodel.visible = false;
    }
}

}  // namespace granadad::render3d
