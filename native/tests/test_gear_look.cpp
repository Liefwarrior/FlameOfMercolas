// PHASE 9 -- WHAT THE WORN ROWS LOOK LIKE (include/granadad/render3d/gear_look.hpp,
// figure.hpp's kit).
//
// The plan's appearance claim (OBLIVION-PLAN 8.3): a pure function of the
// Kit's worn rows reaches the scene description -- the cap on the head, the
// coat, the blade in hand -- and the scene hash says so. These cases pin the
// function (gearLookOf), the table it reads (model key, then id, then class
// or slot), the key it packs to, the kit mesh the figure wears, and THE
// APPEARANCE HASH: the player's own figure in one loadout is a different
// digest from the same figure in another, the same loadout twice is the same
// digest, and a body that wears nothing of the Kit's -- every body of the
// ward -- adds no byte to the description.

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <set>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render3d/actor_instances.hpp"
#include "granadad/render3d/figure.hpp"
#include "granadad/render3d/gear_look.hpp"
#include "granadad/render3d/scene.hpp"
#include "granadad/sim/brawl.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/tavern.hpp"

using namespace granadad::render3d;
namespace content = granadad::content;
namespace render = granadad::render;
namespace sim = granadad::sim;

namespace {

const sim::ItemRegistry& registry() {
    static const sim::ItemRegistry items = sim::ItemRegistry::load(content::contentDir());
    return items;
}

/// A Kit carrying one of each id and wearing them, in order, through the
/// Kit's own wear rule (so the two-hand rule applies as the sim applies it).
sim::Kit wearing(const sim::ItemRegistry& items, std::initializer_list<const char*> ids) {
    sim::Kit kit(items.size());
    for (const char* id : ids) {
        const std::int32_t index = items.indexOf(id);
        INFO(id);
        REQUIRE(index >= 0);
        kit.add(index, 1);
        REQUIRE(kit.wear(items, index));
    }
    return kit;
}

GearLook lookOf(std::initializer_list<const char*> ids) {
    return gearLookOf(wearing(registry(), ids), registry());
}

std::size_t vertsOnBone(const MeshData& mesh, FigureBone bone) {
    return static_cast<std::size_t>(
        std::count(mesh.bones.begin(), mesh.bones.end(), static_cast<std::uint8_t>(bone)));
}

/// The kit as the body stands in it: skinned by the idle in the gear's own
/// stance (figureStanceFrame), on the look's rest joints.
std::vector<float> posedKit(const ActorLook& look, const GearLook& gear, ActorClip clip = ActorClip::Idle,
                            std::uint32_t frame = 30U) {
    const MeshData kit = buildFigureKit(look, gear);
    const auto joints = figureRestJoints(look);
    const FigurePose pose =
        evaluateFigurePose(joints.data(), clip, figureStanceFrame(frame, figureStanceOf(gear)));
    std::vector<float> positions;
    std::vector<float> normals;
    skinFigure(kit, pose, positions, normals);
    return positions;
}

/// The stance's pose itself, for where the hands are.
FigurePose stancePose(const ActorLook& look, const GearLook& gear, ActorClip clip = ActorClip::Idle,
                      std::uint32_t frame = 30U) {
    const auto joints = figureRestJoints(look);
    return evaluateFigurePose(joints.data(), clip, figureStanceFrame(frame, figureStanceOf(gear)));
}

struct Box {
    float minX = 1e9F, maxX = -1e9F, minY = 1e9F, maxY = -1e9F, minZ = 1e9F, maxZ = -1e9F;
};
Box boxOf(const std::vector<float>& p) {
    Box b;
    for (std::size_t v = 0; v + 2 < p.size(); v += 3) {
        b.minX = std::min(b.minX, p[v]);
        b.maxX = std::max(b.maxX, p[v]);
        b.minY = std::min(b.minY, p[v + 1]);
        b.maxY = std::max(b.maxY, p[v + 1]);
        b.minZ = std::min(b.minZ, p[v + 2]);
        b.maxZ = std::max(b.maxZ, p[v + 2]);
    }
    return b;
}

render::Camera eyeAt(float x, float y, float yaw) {
    render::Camera eye;
    eye.x = x;
    eye.y = y;
    eye.yaw = yaw;
    return eye;
}

}  // namespace

TEST_CASE("gearLookOf is a pure function of the worn rows") {
    const sim::ItemRegistry& items = registry();
    REQUIRE(items.loaded());
    // Bare: nothing, and the only key a bare body has is zero.
    const sim::Kit bare(items.size());
    CHECK(gearLookOf(bare, items).key() == 0U);
    CHECK_FALSE(gearLookOf(bare, items).hasKit());
    // CARRIED IS NOT WORN: a sack full of gear and nothing on.
    sim::Kit carried(items.size());
    for (const char* id : {"wool_cap", "gambeson", "cutlass", "buckler", "gauntlets"}) {
        REQUIRE(items.indexOf(id) >= 0);
        carried.add(items.indexOf(id), 1);
    }
    CHECK(gearLookOf(carried, items).key() == 0U);
    // The same rows worn twice, in two Kits, in two orders: the same look.
    const sim::Kit a = wearing(items, {"wool_cap", "gambeson", "cutlass", "buckler", "gauntlets"});
    const sim::Kit b = wearing(items, {"gauntlets", "buckler", "cutlass", "gambeson", "wool_cap"});
    CHECK(gearLookOf(a, items) == gearLookOf(b, items));
    CHECK(gearLookOf(a, items).key() == gearLookOf(a, items).key());
    // And it reads, never writes: the Kit is what it was.
    CHECK(a.worn(sim::ItemSlot::Head) == items.indexOf("wool_cap"));
    // The trinket is never drawn: a purse at the belt adds nothing.
    if (items.indexOf("purse") >= 0) {
        CHECK(lookOf({"purse"}).key() == 0U);
    }
}

TEST_CASE("a cap changes the head gear, and a coat or a jack changes the coat") {
    const ActorLook base = playerFigureLook();
    CHECK(static_cast<HeadGear>(base.headGear) == HeadGear::None);
    // THE CAP. The wool cap is the knit cap on the look, the iron pot the
    // helmet, the hood (an items.json row, no model: by its id) the hood.
    const GearLook cap = lookOf({"wool_cap"});
    CHECK(cap.head == GearHead::WoolCap);
    CHECK(static_cast<HeadGear>(dressedLook(base, cap).headGear) == HeadGear::KnitCap);
    CHECK(dressedLook(base, cap).key() != base.key());
    CHECK_FALSE(cap.hasKit());  // a cap is the look's, not the kit's
    const GearLook pot = lookOf({"iron_pot"});
    CHECK(pot.head == GearHead::IronPot);
    CHECK(static_cast<HeadGear>(dressedLook(base, pot).headGear) == HeadGear::Helmet);
    CHECK(lookOf({"hood"}).head == GearHead::Hood);
    // Taking it off is the bare look again.
    CHECK(dressedLook(base, GearLook{}).key() == base.key());

    // THE COAT. The base raws' coat is the knee coat in the body's own
    // colour; the gambeson and the brigandine are jacks over the torso, in
    // their own cloth, weighted to the torso, standing clear of the chest.
    const GearLook coat = lookOf({"coat"});
    CHECK(coat.body == GearBody::Coat);
    CHECK(static_cast<CoatStyle>(dressedLook(base, coat).coatStyle) == CoatStyle::Coat);
    const GearLook gambeson = lookOf({"gambeson"});
    const GearLook brigandine = lookOf({"brigandine"});
    CHECK(gambeson.body == GearBody::Gambeson);
    CHECK(brigandine.body == GearBody::Brigandine);
    CHECK(gambeson.hasKit());
    const MeshData quilted = buildFigureKit(dressedLook(base, gambeson), gambeson);
    const MeshData riveted = buildFigureKit(dressedLook(base, brigandine), brigandine);
    REQUIRE(quilted.vertexCount() > 0U);
    // The shell over the chest rides the torso; its skirt to the top of the
    // thigh rides the hips (so the tunic's hem never hangs out under it);
    // its sleeves ride the arms (so the tunic's colour never shows there).
    CHECK(vertsOnBone(quilted, FigureBone::Torso) + vertsOnBone(quilted, FigureBone::Pelvis) +
              vertsOnBone(quilted, FigureBone::UpperArmL) + vertsOnBone(quilted, FigureBone::UpperArmR) +
              vertsOnBone(quilted, FigureBone::ForearmL) + vertsOnBone(quilted, FigureBone::ForearmR) ==
          quilted.vertexCount());
    CHECK(vertsOnBone(quilted, FigureBone::Pelvis) > 0U);
    CHECK(vertsOnBone(quilted, FigureBone::UpperArmL) > 0U);
    CHECK(vertsOnBone(quilted, FigureBone::ForearmR) > 0U);
    CHECK(quilted.colours != riveted.colours);
    CHECK(quilted.id != riveted.id);
    // Clear of the body: the jack's front at the chest stands proud of the
    // body's own front there by more than the depth buffer can lose.
    const MeshData body = buildFigure(dressedLook(base, gambeson));
    float bodyFront = 0.0F;
    float jackFront = 0.0F;
    for (std::size_t v = 0; v < body.vertexCount(); ++v) {
        const float y = body.positions[v * 3 + 1];
        if (body.bones[v] == static_cast<std::uint8_t>(FigureBone::Torso) && y > 1.35F && y < 1.43F) {
            bodyFront = std::min(bodyFront, body.positions[v * 3 + 2]);
        }
    }
    for (std::size_t v = 0; v < quilted.vertexCount(); ++v) {
        const float y = quilted.positions[v * 3 + 1];
        if (y > 1.35F && y < 1.43F) {
            jackFront = std::min(jackFront, quilted.positions[v * 3 + 2]);
        }
    }
    CHECK(bodyFront < -0.05F);
    CHECK(jackFront < bodyFront - 0.02F);
    // The skirt: down over the tunic's hem, and clear of the hips' own front
    // at the hip line the same way (down the middle: the belt pouch it
    // covers is hung again outside it).
    float hipFront = 0.0F;
    float skirtFront = 0.0F;
    float skirtLow = 10.0F;
    for (std::size_t v = 0; v < body.vertexCount(); ++v) {
        const float y = body.positions[v * 3 + 1];
        if (body.bones[v] == static_cast<std::uint8_t>(FigureBone::Pelvis) && y > 0.88F && y < 0.96F &&
            std::fabs(body.positions[v * 3]) < 0.05F) {
            hipFront = std::min(hipFront, body.positions[v * 3 + 2]);
        }
    }
    for (std::size_t v = 0; v < quilted.vertexCount(); ++v) {
        if (quilted.bones[v] != static_cast<std::uint8_t>(FigureBone::Pelvis)) {
            continue;
        }
        const float y = quilted.positions[v * 3 + 1];
        skirtLow = std::min(skirtLow, y);
        if (y > 0.88F && y < 0.96F && std::fabs(quilted.positions[v * 3]) < 0.05F) {
            skirtFront = std::min(skirtFront, quilted.positions[v * 3 + 2]);
        }
    }
    CHECK(skirtLow < 0.80F);
    CHECK(skirtFront < hipFront - 0.02F);
}

TEST_CASE("a cutlass puts a blade in the right hand, and a shield goes on the left arm") {
    const ActorLook base = playerFigureLook();
    // The base raws' cutlass carries no model: it is found by its id.
    const sim::ItemDef* cutlassRow = registry().find("cutlass");
    REQUIRE(cutlassRow != nullptr);
    CHECK(cutlassRow->model.empty());
    const GearLook cutlass = lookOf({"cutlass"});
    CHECK(cutlass.prop == GearProp::Cutlass);
    const MeshData blade = buildFigureKit(base, cutlass);
    REQUIRE(blade.vertexCount() > 0U);
    CHECK(vertsOnBone(blade, FigureBone::HandR) == blade.vertexCount());
    // In the idle it is held at a LOW READY: forward of the body and down
    // from the fist, the point well off the floor -- not plumb from a
    // straight arm.
    const Box held = boxOf(posedKit(base, cutlass));
    CHECK(held.minZ < -0.6F);
    CHECK(held.minY > 0.45F);
    CHECK(held.maxY < 1.15F);
    // The phase 9 rows by their model, the old ones by their id.
    CHECK(lookOf({"hatchet"}).prop == GearProp::Hatchet);
    CHECK(lookOf({"maul"}).prop == GearProp::Maul);
    CHECK(lookOf({"boarding_axe"}).prop == GearProp::BoardingAxe);
    CHECK(lookOf({"mace"}).prop == GearProp::Mace);
    CHECK(lookOf({"knife"}).prop == GearProp::Knife);
    CHECK(lookOf({"cudgel"}).prop == GearProp::Cudgel);
    CHECK(gearPropTwoHanded(GearProp::Maul));
    CHECK_FALSE(gearPropTwoHanded(GearProp::Cutlass));
    // A two-hander is held ACROSS THE BODY IN BOTH HANDS: nothing of it
    // near the floor, the head up by the left shoulder, and the left fist on
    // the haft -- for every build, whatever the shoulders' span.
    for (std::uint8_t build = 0; build < 4; ++build) {
        ActorLook body = base;
        body.build = build;
        INFO("build " << static_cast<int>(build));
        const GearLook maul = lookOf({"maul"});
        const Box carried = boxOf(posedKit(body, maul));
        CHECK(carried.minY > 0.7F);
        CHECK(carried.maxY > 1.45F);
        CHECK(carried.minX < -0.2F);
        CHECK(carried.minZ < -0.35F);
        // The haft's line runs from the right grip through the left fist.
        const FigurePose pose = stancePose(body, maul);
        const auto joints = figureRestJoints(body);
        const auto gripOf = [&](FigureBone hand) {
            const std::size_t h = static_cast<std::size_t>(hand);
            const Vec3 local{0.0F, 0.880F - joints[h].y, -0.006F};
            const auto& m = pose.rotation[h].m;
            return Vec3{pose.joint[h].x + m[0] * local.x + m[1] * local.y + m[2] * local.z,
                        pose.joint[h].y + m[3] * local.x + m[4] * local.y + m[5] * local.z,
                        pose.joint[h].z + m[6] * local.x + m[7] * local.y + m[8] * local.z};
        };
        const Vec3 right = gripOf(FigureBone::HandR);
        const Vec3 left = gripOf(FigureBone::HandL);
        CHECK(left.y > right.y + 0.25F);
        CHECK(left.x < right.x - 0.1F);
        // The maul is round its haft (the haft, the head and its faces all
        // centred on it), so its vertices' mean lies on the haft's line,
        // which runs through the right grip; the left grip is within a fist
        // of that line.
        const std::vector<float> posed = posedKit(body, maul);
        Vec3 tip{0.0F, 0.0F, 0.0F};
        const float n = static_cast<float>(posed.size() / 3U);
        for (std::size_t v = 0; v + 2 < posed.size(); v += 3) {
            tip.x += posed[v] / n;
            tip.y += posed[v + 1] / n;
            tip.z += posed[v + 2] / n;
        }
        const float ax = tip.x - right.x;
        const float ay = tip.y - right.y;
        const float az = tip.z - right.z;
        const float al = std::sqrt(ax * ax + ay * ay + az * az);
        const float lx = left.x - right.x;
        const float ly = left.y - right.y;
        const float lz = left.z - right.z;
        const float along = (lx * ax + ly * ay + lz * az) / al;
        const float miss2 = lx * lx + ly * ly + lz * lz - along * along;
        CHECK(std::sqrt(std::max(0.0F, miss2)) < 0.06F);
    }

    // THE SHIELD. A buckler in the left fist, a round shield strapped to
    // the left forearm, both on the left of the body, face out.
    const GearLook buckler = lookOf({"buckler"});
    const GearLook round = lookOf({"round_shield"});
    CHECK(buckler.shield == GearShield::Buckler);
    CHECK(round.shield == GearShield::RoundShield);
    const MeshData small = buildFigureKit(base, buckler);
    const MeshData big = buildFigureKit(base, round);
    CHECK(vertsOnBone(small, FigureBone::HandL) == small.vertexCount());
    CHECK(vertsOnBone(big, FigureBone::ForearmL) == big.vertexCount());
    // As it is CARRIED, its face turned FORWARD (seen from the front, not
    // edge-on): in front of the belly and the left hip, at the waist, wider
    // across than it is deep, and clear of the body behind it.
    const Box carried = boxOf(posedKit(base, round));
    CHECK(carried.maxZ < -0.03F);
    CHECK(carried.minZ < -0.3F);
    CHECK(carried.maxX - carried.minX > 0.4F);
    CHECK(carried.maxX - carried.minX > carried.maxZ - carried.minZ);
    CHECK((carried.minX + carried.maxX) * 0.5F < -0.05F);
    CHECK(carried.minY > 0.8F);
    CHECK(carried.maxY < 1.5F);
    // The buckler: in front of the left fist, by the hip.
    const Box fist = boxOf(posedKit(base, buckler));
    CHECK(fist.maxZ < -0.15F);
    CHECK(fist.maxX < 0.0F);
    CHECK(fist.minY > 0.8F);
    CHECK(fist.maxY < 1.25F);
    // A shield and a blade together: both, one mesh.
    const GearLook both = lookOf({"cutlass", "round_shield"});
    CHECK(both.prop == GearProp::Cutlass);
    CHECK(both.shield == GearShield::RoundShield);
    // The two-hand rule is the sim's, and the look follows it: a maul put
    // in the hand bares the shield.
    const GearLook maulAfterShield = lookOf({"round_shield", "maul"});
    CHECK(maulAfterShield.prop == GearProp::Maul);
    CHECK(maulAfterShield.shield == GearShield::None);
    // Gloves and boots.
    CHECK(lookOf({"work_gloves"}).hands == GearHands::WorkGloves);
    CHECK(lookOf({"gauntlets"}).hands == GearHands::Gauntlets);
    CHECK(lookOf({"boots"}).feet == GearFeet::Boots);
    const MeshData gloves = buildFigureKit(base, lookOf({"gauntlets"}));
    CHECK(vertsOnBone(gloves, FigureBone::HandL) > 0U);
    CHECK(vertsOnBone(gloves, FigureBone::HandR) > 0U);
    const MeshData boots = buildFigureKit(base, lookOf({"boots"}));
    CHECK(vertsOnBone(boots, FigureBone::FootL) > 0U);
    CHECK(vertsOnBone(boots, FigureBone::ShinR) > 0U);
}

TEST_CASE("the table falls back by class and by slot, and the Gull's own hold their weapon's prop") {
    // A row the table has never heard of is still drawn as a thing of its
    // kind: a blunt hand row is a cudgel, an off-hand row a round shield, a
    // head row a cap, a back row a coat.
    sim::ItemDef stranger;
    stranger.id = "belaying_pin";
    stranger.slot = sim::ItemSlot::Hand;
    stranger.weaponClass = sim::Weapon::Blunt;
    CHECK(gearLookOfItem(&stranger).prop == GearProp::Cudgel);
    stranger.weaponClass = sim::Weapon::Edged;
    CHECK(gearLookOfItem(&stranger).prop == GearProp::Knife);
    // A model on the wrong slot is not obeyed: a "cutlass" worn on the head
    // is a cap, not a blade through somebody's skull.
    sim::ItemDef odd;
    odd.id = "odd";
    odd.model = "cutlass";
    odd.slot = sim::ItemSlot::Head;
    CHECK(gearLookOfItem(&odd).head == GearHead::Cap);
    CHECK(gearLookOfItem(&odd).prop == GearProp::None);
    odd.slot = sim::ItemSlot::OffHand;
    CHECK(gearLookOfItem(&odd).shield == GearShield::RoundShield);
    odd.slot = sim::ItemSlot::Body;
    CHECK(gearLookOfItem(&odd).body == GearBody::Coat);
    odd.slot = sim::ItemSlot::Trinket;
    CHECK(gearLookOfItem(&odd).key() == 0U);
    CHECK(gearLookOfItem(nullptr).key() == 0U);
    CHECK(gearPropOfModel("maul") == GearProp::Maul);
    CHECK(gearPropOfModel("buckler") == GearProp::None);
    // The room's Weapon byte: the bouncer's Blunt is a cudgel.
    CHECK(gearPropOfWeapon(sim::Weapon::Fists) == GearProp::None);
    CHECK(gearPropOfWeapon(sim::Weapon::Blunt) == GearProp::Cudgel);
    CHECK(gearPropOfWeapon(sim::Weapon::Evictor) == GearProp::Evictor);
    CHECK(gearPropOfWeapon(sim::Weapon::Improvised) == GearProp::Bottle);
    CHECK(gearPropOfWeapon(sim::Weapon::Edged) == GearProp::Knife);
    for (std::size_t p = 0; p < kGearPropCount; ++p) {
        CHECK_FALSE(gearPropName(static_cast<GearProp>(p)).empty());
    }
}

TEST_CASE("the key is lossless over the fields, and unique over the authored set") {
    // Every combination of every field packs and unpacks to itself, and no
    // two pack to one key.
    std::set<std::uint32_t> keys;
    std::size_t combos = 0;
    for (std::uint32_t prop = 0; prop < kGearPropCount; ++prop) {
        for (std::uint32_t shield = 0; shield < 3; ++shield) {
            for (std::uint32_t head = 0; head < 5; ++head) {
                for (std::uint32_t body = 0; body < 4; ++body) {
                    for (std::uint32_t hands = 0; hands < 3; ++hands) {
                        for (std::uint32_t feet = 0; feet < 3; ++feet) {
                            GearLook g;
                            g.prop = static_cast<GearProp>(prop);
                            g.shield = static_cast<GearShield>(shield);
                            g.head = static_cast<GearHead>(head);
                            g.body = static_cast<GearBody>(body);
                            g.hands = static_cast<GearHands>(hands);
                            g.feet = static_cast<GearFeet>(feet);
                            const GearLook back = GearLook::fromKey(g.key());
                            CHECK(back.prop == g.prop);
                            CHECK(back.shield == g.shield);
                            CHECK(back.head == g.head);
                            CHECK(back.body == g.body);
                            CHECK(back.hands == g.hands);
                            CHECK(back.feet == g.feet);
                            CHECK(g.key() < (1U << kGearKeyBits));
                            keys.insert(g.key());
                            ++combos;
                        }
                    }
                }
            }
        }
    }
    CHECK(keys.size() == combos);
    CHECK(GearLook{}.key() == 0U);
    // THE AUTHORED SET: every row the raws let a body wear somewhere that is
    // seen is drawn as something, and no two rows are drawn as one thing.
    std::set<std::uint32_t> drawn;
    std::size_t worn = 0;
    for (const sim::ItemDef& item : registry().items()) {
        if (item.slot == sim::ItemSlot::None || item.slot == sim::ItemSlot::Trinket || item.fixed) {
            continue;
        }
        INFO(item.id);
        const GearLook g = gearLookOfItem(&item);
        CHECK(g.key() != 0U);
        CHECK(drawn.insert(g.key()).second);
        ++worn;
    }
    CHECK(worn >= 15U);  // items.json's worn rows and items_gear.json's eleven
}

TEST_CASE("the kit mesh is rigged to the body's skeleton, in its own id range, unique per shape and gear") {
    const ActorLook base = playerFigureLook();
    const GearLook heavy = lookOf({"iron_pot", "brigandine", "gauntlets", "boots", "boarding_axe"});
    const ActorLook dressed = dressedLook(base, heavy);
    const MeshData kit = buildFigureKit(dressed, heavy);
    CHECK(kit.id == figureKitMeshId(dressed, heavy));
    CHECK(isFigureKitMeshId(kit.id));
    CHECK_FALSE(isFigureMeshId(kit.id));
    CHECK(kit.id >= kFigureKitMeshIdBase);
    CHECK(kit.id < kFigureMeshIdBase);
    CHECK(kit.id > kViewmodelShieldMeshIdBase + kViewmodelShieldMeshIdCount);
    CHECK(kit.version == 1U);
    REQUIRE(kit.vertexCount() > 0U);
    CHECK(kit.vertexCount() < 65535U);
    CHECK(kit.triangleCount() <= kFigureKitTriangleBudget);
    CHECK(kit.bones.size() == kit.vertexCount());
    CHECK(kit.normals.size() == kit.positions.size());
    CHECK(kit.colours.size() == kit.vertexCount() * 4U);
    REQUIRE(kit.boneRest.size() == (kFigureBoneCount + 1U) * 3U);
    for (const std::uint8_t bone : kit.bones) {
        CHECK(bone < kFigureBoneCount);
    }
    for (const std::uint16_t index : kit.indices) {
        CHECK(index < kit.vertexCount());
    }
    // The body's own rest joints: it skins with the body's pose.
    const auto joints = figureRestJoints(dressed);
    for (std::size_t j = 0; j < joints.size(); ++j) {
        CHECK(kit.boneRest[j * 3] == joints[j].x);
        CHECK(kit.boneRest[j * 3 + 1] == joints[j].y);
    }
    // The rest pose skins to the rest mesh.
    std::vector<float> posed;
    std::vector<float> normals;
    skinFigure(kit, figureRestPose(joints.data()), posed, normals);
    REQUIRE(posed.size() == kit.positions.size());
    for (std::size_t i = 0; i < posed.size(); ++i) {
        CHECK(std::fabs(posed[i] - kit.positions[i]) < 1e-4F);
    }
    // The far kit: fewer triangles, no rig, its own id.
    const MeshData far = buildFigureKit(dressed, heavy, true);
    CHECK(far.id == figureKitMeshId(dressed, heavy, true));
    CHECK(far.id != kit.id);
    CHECK(far.bones.empty());
    CHECK(far.triangleCount() < kit.triangleCount());
    // Deterministic to the byte.
    const MeshData again = buildFigureKit(dressed, heavy);
    CHECK(again.positions == kit.positions);
    CHECK(again.colours == kit.colours);
    CHECK(again.indices == kit.indices);
    // Another shape is another mesh; a bare gear is no mesh at all.
    ActorLook slight = dressed;
    slight.build = 0;
    CHECK(figureKitMeshId(slight, heavy) != kit.id);
    CHECK(buildFigureKit(slight, heavy).positions != kit.positions);
    CHECK(buildFigureKit(dressed, GearLook{}).vertexCount() == 0U);
    SceneDescription scene;
    putFigureKit(scene, dressed, GearLook{});
    CHECK(scene.meshes.empty());
    putFigureKit(scene, dressed, heavy);
    putFigureKit(scene, dressed, heavy);  // idempotent
    CHECK(scene.meshes.size() == 1U);
}

TEST_CASE("THE APPEARANCE HASH: the player's figure hashes by what he wears, and no gear adds no byte") {
    const render::Camera eye = eyeAt(150.5F, 60.5F, 0.0F);
    const auto described = [&eye](const GearLook& gear) {
        SceneDescription scene;
        scene.actors.push_back(playerFigureInstance(eye, 150.5F, 57.5F, 0.0F, gear));
        putActorFigures(scene, scene.actors);
        return scene;
    };
    const GearLook light = lookOf({"wool_cap", "gambeson", "cutlass"});
    const GearLook heavy = lookOf({"iron_pot", "brigandine", "gauntlets", "maul"});
    // LOADOUT A IS NOT LOADOUT B.
    const SceneDescription a = described(light);
    const SceneDescription b = described(heavy);
    CHECK(sceneHash(a) != sceneHash(b));
    // THE SAME LOADOUT TWICE IS THE SAME DIGEST, off two Kits built apart.
    CHECK(sceneHash(described(lookOf({"cutlass", "gambeson", "wool_cap"}))) == sceneHash(a));
    // One piece more is a different picture, and so is one piece less.
    CHECK(sceneHash(described(lookOf({"wool_cap", "gambeson", "cutlass", "buckler"}))) != sceneHash(a));
    CHECK(sceneHash(described(lookOf({"wool_cap", "gambeson"}))) != sceneHash(a));
    // The figure stands in front of the eye and faces it, in the idle.
    const ActorInstance& figure = a.actors[0];
    CHECK(figure.instance.position.z == doctest::Approx(57.5F));
    CHECK(figure.instance.position.x == doctest::Approx(150.5F));
    // Three tiles north of the eye and facing back at it: a half turn, and the
    // three-quarter turn to its own right so the shield arm comes forward.
    CHECK(figure.instance.yaw == doctest::Approx(3.14159265F + kPlayerFigureThreeQuarter));
    CHECK(figure.clip == ActorClip::Idle);
    CHECK(figure.skinned);
    CHECK(figure.rig == kActorRigProcedural);
    CHECK(actorRigFile(figure.rig).empty());
    CHECK(figure.gearKey == light.key());
    CHECK(figure.lookKey == dressedLook(playerFigureLook(), light).key());
    // Its meshes: the dressed body and the kit, both in the description.
    CHECK(a.findMesh(figure.instance.meshId) != nullptr);
    CHECK(a.findMesh(figureKitMeshId(ActorLook::fromKey(figure.lookKey), light)) != nullptr);
    CHECK(a.meshes.size() == 2U);

    // NO GEAR, NO BYTE. A bare figure carries a zero key and no kit mesh, so
    // the description is the body's alone -- the bytes a phase 6 body was.
    const SceneDescription bare = described(GearLook{});
    CHECK(bare.actors[0].gearKey == 0U);
    // ...and stands in the plain idle frame, no stance in its top bits; the
    // armed figure's frame carries its stance and the same frame under it.
    CHECK(bare.actors[0].clipFrame == 30U);
    CHECK((figure.clipFrame & kFigureFrameMask) == 30U);
    CHECK(figureStanceOfFrame(figure.clipFrame).grip == FigureGrip::OneHand);
    CHECK(figureStanceOfFrame(figure.clipFrame).guard == FigureGuard::None);
    CHECK(figureStanceOf(heavy).grip == FigureGrip::TwoHand);
    CHECK(figureStanceOf(lookOf({"mace", "round_shield"})).guard == FigureGuard::Shield);
    CHECK(figureStanceFrame(1234U, FigureStance{}) == 1234U);
    CHECK(bare.actors[0].lookKey == playerFigureLook().key());
    CHECK(bare.meshes.size() == 1U);
    // The key is mixed only when it is there: set it and the digest moves,
    // clear it and the digest is the bare one again to the byte.
    SceneDescription toggled = bare;
    toggled.actors[0].gearKey = light.key();
    CHECK(sceneHash(toggled) != sceneHash(bare));
    toggled.actors[0].gearKey = 0U;
    CHECK(sceneHash(toggled) == sceneHash(bare));
    // A cap alone is the look's: no kit mesh, but a different body.
    const SceneDescription capped = described(lookOf({"wool_cap"}));
    CHECK(capped.meshes.size() == 1U);
    CHECK(sceneHash(capped) != sceneHash(bare));
}

TEST_CASE("the ward wears nothing of the Kit's, and the Gull's own hold what the sim says they hold") {
    render::SessionConfig config;
    config.width = 160;
    config.height = 90;
    config.timeOfDay = 20 * 3600;
    config.timeOfDayGiven = true;
    render::Session session(config);
    const render::Camera eye = session.camera();
    std::vector<ActorInstance> actors = actorInstances(session, eye);
    // Every geared body is one of the Gull's own, holding its Weapon's prop.
    std::size_t armed = 0;
    for (const sim::Actor& actor : session.tavern().actors()) {
        if (!actor.present() || gearPropOfWeapon(actor.weapon()) == GearProp::None) {
            continue;
        }
        const float dx = static_cast<float>(actor.x()) / 256.0F - eye.x;
        const float dy = static_cast<float>(actor.y()) / 256.0F - eye.y;
        if (std::sqrt(dx * dx + dy * dy) <= 64.0F) {
            ++armed;
        }
    }
    std::size_t geared = 0;
    for (const ActorInstance& body : actors) {
        if (body.gearKey == 0U) {
            continue;
        }
        ++geared;
        const GearLook gear = GearLook::fromKey(body.gearKey);
        CHECK(gear.prop != GearProp::None);
        CHECK(gear.shield == GearShield::None);
        CHECK(gear.head == GearHead::None);
        CHECK(gear.body == GearBody::None);
    }
    CHECK(geared == armed);
    MESSAGE("armed bodies of the Gull in range: " << armed);
    // The description puts a kit per geared body and nothing for the rest.
    SceneDescription scene;
    putActorFigures(scene, actors);
    std::size_t kits = 0;
    for (const MeshData& mesh : scene.meshes) {
        kits += isFigureKitMeshId(mesh.id) ? 1U : 0U;
    }
    CHECK((kits > 0U) == (geared > 0U));
    CHECK(kits <= geared);
    // The same session described twice: the same bytes.
    SceneDescription twice;
    twice.actors = actorInstances(session, eye);
    putActorFigures(twice, twice.actors);
    scene.actors = actors;
    CHECK(sceneHash(scene) == sceneHash(twice));
}

TEST_CASE("the --sheet=gear figure stands on a floor in sight, framed head to boots in the view") {
    // THE 2026-11 DIRECTOR: in the Gull the figure stood in the counter and
    // only a mace head showed. Now it stands on the first standable tile along
    // the look in sight of the eye, and projected through the eye's own view
    // it lands inside the frame from its boots to the crown of its head.
    render::SessionConfig config;
    config.width = 320;
    config.height = 180;
    config.timeOfDay = 9 * 3600;
    config.timeOfDayGiven = true;
    render::Session session(config);
    const render::Camera base = session.camera();
    const std::int32_t band = session.body().band();
    const float aspect = 320.0F / 180.0F;
    std::size_t placed = 0;
    for (int turn = 0; turn < 8; ++turn) {
        render::Camera eye = base;
        eye.yaw = base.yaw + static_cast<float>(turn) * 0.78539816F;
        eye.pitch = 0.0F;
        float px = 0.0F;
        float py = 0.0F;
        if (!playerFigureSpot(session.tiles(), eye, band, px, py)) {
            continue;
        }
        ++placed;
        INFO("turn ", turn, " at ", px, ",", py);
        const std::int32_t tx = static_cast<std::int32_t>(std::floor(px));
        const std::int32_t ty = static_cast<std::int32_t>(std::floor(py));
        CHECK(session.tiles().standable(tx, ty, band));
        const ActorInstance body =
            playerFigureInstance(eye, px, py, render::bandSurface(band), GearLook{});
        // Into the eye's frame: depth along the look, across it, and up.
        const float dx = px - eye.x;
        const float dy = py - eye.y;
        const float depth = dx * std::sin(eye.yaw) - dy * std::cos(eye.yaw);
        const float across = dx * std::cos(eye.yaw) + dy * std::sin(eye.yaw);
        REQUIRE(depth > 1.5F);
        const float tall = 1.875F * body.instance.scale;
        const float feet = render::bandSurface(band) - eye.z;
        const float crown = feet + tall;
        const float vTan = eye.hfovTan / aspect;
        CHECK(std::fabs(across) / depth < eye.hfovTan);
        CHECK(feet / depth > -vTan);
        CHECK(crown / depth < vTan);
        // And it faces the eye at the three-quarter: turned off straight-on
        // by exactly kPlayerFigureThreeQuarter, whatever way the eye looks.
        const float fx = std::sin(body.instance.yaw);
        const float fy = -std::cos(body.instance.yaw);
        const float dist = std::sqrt(dx * dx + dy * dy);
        CHECK((fx * -dx + fy * -dy) / dist == doctest::Approx(std::cos(kPlayerFigureThreeQuarter)).epsilon(0.001));
        // Its own right turned away: the facing is the to-the-eye direction
        // turned clockwise, so the cross product says which side.
        CHECK(-dx * fy - -dy * fx > 0.0F);
    }
    CHECK(placed > 0U);
}

TEST_CASE("the --sheet=gear stage is cleared of the crowd round the figure, round the eye and between them") {
    const render::Camera eye = eyeAt(100.5F, 100.5F, 0.0F);  // looking north (-y)
    const float px = 100.5F;
    const float py = 96.9F;  // 3.6 tiles ahead
    const auto at = [](float x, float y) {
        ActorInstance body;
        body.instance.position = toScene(x, y, 0.0F);
        return body;
    };
    std::vector<ActorInstance> crowd = {
        at(100.5F, 99.2F),   // at the eye's shoulder: out
        at(101.5F, 97.5F),   // at the figure's elbow: out
        at(100.7F, 98.6F),   // in the lane between: out
        at(104.5F, 98.5F),   // off to the side, clear of all three: stays
        at(100.5F, 92.0F),   // behind the figure, past both clearances: stays
        at(100.5F, 104.0F),  // behind the eye: stays
    };
    clearSheetStage(crowd, eye, px, py);
    REQUIRE(crowd.size() == 3U);
    CHECK(crowd[0].instance.position.x == doctest::Approx(104.5F));
    CHECK(crowd[1].instance.position.z == doctest::Approx(92.0F));
    CHECK(crowd[2].instance.position.z == doctest::Approx(104.0F));
    // A real crowd from a session, cleared: nobody left inside a clearance.
    render::SessionConfig config;
    config.width = 160;
    config.height = 90;
    config.timeOfDay = 9 * 3600;
    config.timeOfDayGiven = true;
    render::Session session(config);
    const render::Camera look = session.camera();
    float fx = 0.0F;
    float fy = 0.0F;
    if (playerFigureSpot(session.tiles(), look, session.body().band(), fx, fy)) {
        std::vector<ActorInstance> people = actorInstances(session, look);
        clearSheetStage(people, look, fx, fy);
        for (const ActorInstance& body : people) {
            const float ex = body.instance.position.x - look.x;
            const float ey = body.instance.position.z - look.y;
            const float gx = body.instance.position.x - fx;
            const float gy = body.instance.position.z - fy;
            CHECK(ex * ex + ey * ey >= kStageEyeClear * kStageEyeClear);
            CHECK(gx * gx + gy * gy >= kStageFigureClear * kStageFigureClear);
        }
    }
}


TEST_CASE("an armed man's blow is drawn where the sim's swing is: the tell winds the club back, never across his face") {
    // The tell's first step is the cock; half through it the club is drawn
    // back; its last stretch comes over the top; the landing is the strike;
    // the follow-through runs back to the cock, which holds between blows.
    CHECK(figureArmedBlowFrame(18, 18, 0) == 0U);
    const std::uint32_t mid = figureArmedBlowFrame(9, 18, 0);
    CHECK(mid > 4U);
    CHECK(mid <= 12U);
    CHECK(figureArmedBlowFrame(1, 18, 0) >= 12U);
    CHECK(figureArmedBlowFrame(1, 30, 0) >= 12U);
    CHECK(figureArmedBlowFrame(0, 18, 0) == 17U);
    CHECK(figureArmedBlowFrame(0, 18, 200) == 0U);
    // Posed: Ox's build in a cudgel's stance, through the whole tell the
    // club hand is up and OUT by the right shoulder -- not in front of the
    // face, not hanging at the hip.
    const ActorLook ox = actorLookFor(sim::WardType::MilitiaWatch, 7, false);
    GearLook club;
    club.prop = GearProp::Cudgel;
    const auto joints = figureRestJoints(ox);
    for (std::int32_t left = 18; left >= 1; --left) {
        INFO("tell left " << left);
        const FigurePose pose = evaluateFigurePose(
            joints.data(), ActorClip::PunchRight,
            figureStanceFrame(figureArmedBlowFrame(left, 18, 0), figureStanceOf(club)));
        const Vec3 wrist = pose.joint[static_cast<std::size_t>(FigureBone::HandR)];
        CHECK(wrist.y > 1.40F);
        CHECK(wrist.x > 0.12F);
    }
}

TEST_CASE("the armour on a table: every worn row lies on the boards, unrigged, as the thing it is") {
    for (const char* model : {"iron_pot", "wool_cap", "flat_cap", "hood", "gambeson", "brigandine", "work_gloves",
                              "gauntlets", "boots", "hobnail_boots"}) {
        INFO(model);
        const MeshData mesh = buildGearGroundMesh(model, 0x00123456U);
        REQUIRE(mesh.vertexCount() > 0U);
        CHECK(mesh.id == 0x00123456U);
        CHECK(mesh.bones.empty());
        CHECK(mesh.normals.size() == mesh.positions.size());
        CHECK(mesh.triangleCount() < 1500U);
        float lowY = 1e9F;
        float highY = -1e9F;
        float minX = 1e9F;
        float maxX = -1e9F;
        for (std::size_t v = 0; v < mesh.vertexCount(); ++v) {
            lowY = std::min(lowY, mesh.positions[v * 3 + 1]);
            highY = std::max(highY, mesh.positions[v * 3 + 1]);
            minX = std::min(minX, mesh.positions[v * 3]);
            maxX = std::max(maxX, mesh.positions[v * 3]);
        }
        // On the boards, not under them nor floating over them; low things.
        CHECK(lowY > -0.005F);
        CHECK(lowY < 0.02F);
        CHECK(highY < 0.42F);
        // Centred across.
        CHECK(std::fabs(minX + maxX) < 0.03F);
    }
    CHECK(buildGearGroundMesh("purse", 1U).vertexCount() == 0U);
}
