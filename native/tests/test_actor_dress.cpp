// R3-BODIES -- THE DRESS (include/granadad/render3d/actor_dress.hpp): what
// one licensed body wears over its rig, so a street isn't five women out of
// one bolt of cloth and the story's men don't share a silhouette. Render-side
// only: a pure function of the rig and the id, packed into
// ActorInstance::dressKey, hashed only when non-zero. No licensed art needed:
// these are the tables and the meshes, not a frame.

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string_view>
#include <tuple>
#include <vector>

#include "granadad/render/scene_types.hpp"
#include "granadad/render3d/actor_dress.hpp"
#include "granadad/render3d/actor_instances.hpp"
#include "granadad/render3d/scene.hpp"

using namespace granadad;
using namespace granadad::render3d;

namespace {

[[nodiscard]] float lum(const Rgba8& c) {
    return 0.30F * static_cast<float>(c.r) + 0.59F * static_cast<float>(c.g) + 0.11F * static_cast<float>(c.b);
}

}  // namespace

TEST_CASE("the Flame's white packs past the old coat bits, and old keys read the same") {
    // Gabri's coat is the seventeenth: it spills into bit 21, and a key packed
    // with any of the first sixteen is the number it always was.
    ActorDress gabri;
    gabri.coat = kCoatFlameWhite;
    gabri.legs = 2;
    gabri.layers = static_cast<std::uint8_t>(DressLayer::LongCoat);
    CHECK(ActorDress::fromKey(gabri.key()).coat == kCoatFlameWhite);
    CHECK(ActorDress::fromKey(gabri.key()).legs == 2);
    ActorDress clerk;
    clerk.coat = kCoatClerkGrey;
    CHECK(clerk.key() == 13U);
    CHECK(dressCoatColour(kCoatFlameWhite).r > 220);
    CHECK(dressCoatColour(kCoatFlameWhite).r != dressCoatColour(kCoatClerkGrey).r);
}

TEST_CASE("a dress packs and unpacks, and the empty dress is key zero") {
    CHECK(ActorDress{}.key() == 0U);
    ActorDress d;
    d.coat = 13;
    d.under = 3;
    d.hair = 2;
    d.skin = 1;
    d.legs = 2;
    d.girth = 6;
    d.layers = static_cast<std::uint8_t>(DressLayer::Apron) | static_cast<std::uint8_t>(DressLayer::WoolCap);
    const ActorDress back = ActorDress::fromKey(d.key());
    CHECK(back.coat == d.coat);
    CHECK(back.under == d.under);
    CHECK(back.hair == d.hair);
    CHECK(back.skin == d.skin);
    CHECK(back.legs == d.legs);
    CHECK(back.girth == d.girth);
    CHECK(back.layers == d.layers);
    CHECK(back.has(DressLayer::Apron));
    CHECK(back.has(DressLayer::WoolCap));
    CHECK_FALSE(back.has(DressLayer::LongCoat));
    CHECK(dressGirth(0) == doctest::Approx(1.0F));
}

TEST_CASE("the crowd's dress is the id's own, and a street of them varies") {
    // A pure function: the same id is the same dress every time.
    for (std::int32_t id = 1; id < 50; ++id) {
        CHECK(actorCrowdDress("townswoman.glb", id).key() == actorCrowdDress("townswoman.glb", id).key());
    }
    // Five women in a row at the Gull's wall were one dress; forty ids
    // now come out as many, and no dress in the draw names a layer.
    std::set<std::uint32_t> women;
    std::set<std::uint8_t> coats;
    for (std::int32_t id = 100; id < 140; ++id) {
        const ActorDress d = actorCrowdDress("townswoman.glb", id);
        women.insert(d.key());
        coats.insert(d.coat);
        CHECK(d.layers == 0U);
    }
    CHECK(women.size() >= 30U);
    CHECK(coats.size() >= 8U);
    // A uniform stays a uniform: the Watch never wears a dyed coat.
    for (std::int32_t id = 1; id < 40; ++id) {
        CHECK(actorCrowdDress("watchman.glb", id).coat == 0U);
    }
    // No licensed file, no dress.
    CHECK(actorCrowdDress("", 7).key() == 0U);
}

TEST_CASE("a white-haired woman of the crowd never wears white under it") {
    // P15+ DRESS: white hair, pale skin, linen -- she washed out to the
    // plaster under the Gull's lamp. White hair takes the brown under.
    std::int32_t whiteHaired = 0;
    for (std::int32_t id = 1; id < 400; ++id) {
        const ActorDress d = actorCrowdDress("townswoman.glb", id);
        if (d.hair != 7U) {
            continue;
        }
        ++whiteHaired;
        CHECK(d.under != 0U);
        CHECK(d.under != 1U);
        CHECK(d.under != 7U);
    }
    CHECK(whiteHaired > 0);
}

TEST_CASE("a dye swaps the role's swatches and keeps each fold a fold") {
    ActorDress d;
    d.coat = 2;  // woad
    const std::vector<DressDye> dyes = dressDyes("townsman.glb", d);
    // The peasant's red tunic is three swatches; all three are swapped, the
    // base to the woad itself and the shades darker in the same order.
    REQUIRE(dyes.size() == 3U);
    CHECK(dyes[0].from.r == 161);
    CHECK(dyes[0].to.r == dressCoatColour(2).r);
    CHECK(dyes[0].to.b == dressCoatColour(2).b);
    CHECK(lum(dyes[1].to) < lum(dyes[0].to));
    CHECK(lum(dyes[2].to) < lum(dyes[1].to));
    // Nothing named, nothing swapped; never more than the shader holds.
    CHECK(dressDyes("townsman.glb", ActorDress{}).empty());
    ActorDress all;
    all.coat = 1;
    all.under = 1;
    all.hair = 1;
    all.skin = 1;
    all.legs = 1;
    CHECK(dressDyes("townsman.glb", all).size() <= kDressDyeMax);
    CHECK(dressDyes("no-such.glb", all).empty());
}

TEST_CASE("a garment layer is a closed, weighted mesh on the named bones") {
    for (const DressLayer layer : {DressLayer::LongCoat, DressLayer::Apron, DressLayer::WoolCap}) {
        INFO(static_cast<int>(layer));
        const DressLayerMesh mesh = buildDressLayer(layer, Rgba8{100, 100, 100, 255});
        const std::size_t n = mesh.vertexCount();
        REQUIRE(n > 20U);
        CHECK(mesh.normals.size() == n * 3);
        CHECK(mesh.colours.size() == n * 4);
        CHECK(mesh.bones.size() == n * 4);
        CHECK(mesh.weights.size() == n * 4);
        CHECK(n < 65536U);
        REQUIRE(mesh.indices.size() % 3 == 0U);
        for (const std::uint16_t i : mesh.indices) {
            CHECK(i < n);
        }
        for (std::size_t v = 0; v < n; ++v) {
            float total = 0.0F;
            for (std::size_t k = 0; k < 4; ++k) {
                CHECK(mesh.bones[v * 4 + k] < kDressBoneCount);
                total += mesh.weights[v * 4 + k];
            }
            CHECK(total == doctest::Approx(1.0F).epsilon(0.001));
        }
        // On a body 1.87 tall: the cap on the head, the coat and the apron
        // between the shin and the chest.
        float lo = 10.0F;
        float hi = -10.0F;
        for (std::size_t v = 0; v < n; ++v) {
            lo = std::min(lo, mesh.positions[v * 3 + 1]);
            hi = std::max(hi, mesh.positions[v * 3 + 1]);
        }
        if (layer == DressLayer::WoolCap) {
            CHECK(lo > 1.55F);
            CHECK(hi < 1.98F);
        } else {
            CHECK(lo > 0.30F);
            CHECK(hi < 1.52F);
        }
    }
}

TEST_CASE("the story's four men never share a silhouette") {
    render::Camera eye;
    const std::vector<ActorInstance> cast = castLineup(eye, 0.0F, 4.0F);
    REQUIRE(cast.size() == 4U);
    // Brann, the smuggler, the Thin Fellow, Merle -- each on a licensed rig,
    // each in his own dress.
    std::set<std::tuple<std::string_view, std::uint8_t, std::uint8_t>> shapes;
    for (const ActorInstance& man : cast) {
        CHECK_FALSE(actorRigFile(man.rig).empty());
        CHECK(man.dressKey != 0U);
        const ActorDress d = ActorDress::fromKey(man.dressKey);
        shapes.insert({actorRigFile(man.rig), d.girth, d.layers});
    }
    CHECK(shapes.size() == 4U);
    const ActorDress brann = ActorDress::fromKey(cast[0].dressKey);
    const ActorDress smuggler = ActorDress::fromKey(cast[1].dressKey);
    const ActorDress thin = ActorDress::fromKey(cast[2].dressKey);
    const ActorDress merle = ActorDress::fromKey(cast[3].dressKey);
    // The Thin Fellow: slight, in a clerk's long grey coat.
    CHECK(thin.has(DressLayer::LongCoat));
    CHECK(thin.coat == kCoatClerkGrey);
    CHECK(dressGirth(thin.girth) < 0.9F);
    // Merle: heavy, an apron and a wool cap.
    CHECK(merle.has(DressLayer::Apron));
    CHECK(merle.has(DressLayer::WoolCap));
    CHECK(dressGirth(merle.girth) > 1.2F);
    // The smuggler: the prisoner's sacking, dyed, under a cap.
    CHECK(actorRigFile(cast[1].rig) == "wastrel.glb");
    CHECK(smuggler.has(DressLayer::WoolCap));
    // Brann: no garment of theirs.
    CHECK(brann.layers == 0U);
    CHECK(brann.coat != merle.coat);
    CHECK(brann.coat != thin.coat);
}

TEST_CASE("the dress hashes only when it is worn") {
    SceneDescription a;
    ActorInstance body;
    body.rig = 0;
    a.actors.push_back(body);
    SceneDescription b = a;
    CHECK(sceneHash(a) == sceneHash(b));
    b.actors[0].dressKey = actorCrowdDress("townsman.glb", 12).key() | 1U;
    CHECK(sceneHash(a) != sceneHash(b));
}

TEST_CASE("nobody is drawn inside the eye: a body at the elbow stands back to its clearance") {
    render::Camera eye;
    eye.x = 10.0F;
    eye.y = 20.0F;
    eye.z = 1.7F;
    eye.yaw = 0.0F;  // north, -y
    std::vector<ActorInstance> actors(5);
    actors[0].instance.position = toScene(10.3F, 20.0F, 0.0F);  // at the elbow, talking
    actors[1].instance.position = toScene(10.0F, 19.0F, 0.0F);  // a fighter a tile off
    actors[1].clip = ActorClip::Block;
    actors[2].instance.position = toScene(10.0F, 20.0F, 0.0F);  // in the eye itself
    actors[3].instance.position = toScene(10.2F, 20.0F, -4.0F);  // the floor below
    actors[4].instance.position = toScene(10.2F, 20.0F, 0.0F);  // a corpse at the feet
    actors[4].clip = ActorClip::Death;
    keepBodiesOffTheEye(actors, eye);
    const auto across = [&eye](const ActorInstance& a) {
        return std::hypot(a.instance.position.x - eye.x, a.instance.position.z - eye.y);
    };
    CHECK(across(actors[0]) == doctest::Approx(kBodyEyeClearance));
    CHECK(actors[0].instance.position.z == doctest::Approx(20.0F));  // straight back, not sideways
    CHECK(across(actors[1]) == doctest::Approx(kFighterEyeClearance));
    CHECK(actors[2].instance.position.z == doctest::Approx(20.0F - kBodyEyeClearance));  // pushed ahead
    CHECK(across(actors[3]) == doctest::Approx(0.2F));
    CHECK(across(actors[4]) == doctest::Approx(0.2F));
    // Bodies already clear of the eye do not move.
    std::vector<ActorInstance> clear(1);
    clear[0].instance.position = toScene(12.0F, 20.0F, 0.0F);
    keepBodiesOffTheEye(clear, eye);
    CHECK(clear[0].instance.position.x == doctest::Approx(12.0F));
}
