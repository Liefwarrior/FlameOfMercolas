// THE KIT, ON THE SCREEN -- the session side of the Kit build, driven the way
// test_interact_context and test_grimoire drive theirs: straight at Session,
// because Session owns the interact walk, the prompt, the Character tile's
// verbs and the Grimoire widget the search list wears, and none of it
// touches SDL.
//
//   THE PROMPT     TAKE names the thing on the ground; TAKE QUIETLY crouched;
//                  THEIRS with the Owned accent before the press when taking
//                  it is theft; a weight note when it is nobody's; a named
//                  lead in reach outranks it; the press does what the prompt
//                  said.
//   THE SEARCH     SEARCH <NAME>  DEAD over a corpse; the press opens the
//                  list on the Grimoire widget; the rows are his kit; ENTER
//                  and the number take; TAKE ALL is the last row; an emptied
//                  body closes the list; the wheel's tap never reopens it.
//   THE LEGS       the load slows the body at the one movement seam.
//   THE ROW        a blow the coat turned says so once; the hands row names
//                  the item in the hand.
//
// The keyboard-to-Session wiring in main.cpp (X to drop, LEFT/RIGHT to slot)
// is NOT covered here, for the reason every other page gives: closing that
// hole needs a real SDL harness.

#include <doctest/doctest.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/actor.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/stealth.hpp"
#include "granadad/sim/tavern.hpp"

using namespace granadad::render;
namespace sim = granadad::sim;
namespace content = granadad::content;

namespace {

SessionConfig gullAt(int hour, std::int32_t x, std::int32_t y, std::int32_t band,
                     int yawDegrees = 180) {
    SessionConfig config;
    config.contentDir = content::contentDir();
    config.world = sim::docks::kWorldName;
    config.timeOfDay = hour * 3600;
    config.spawnX = x;
    config.spawnY = y;
    config.spawnBand = band;
    config.spawnYaw = sim::angle_from_degrees(yawDegrees);
    config.spawnYawGiven = true;
    config.width = 320;
    config.height = 180;
    return config;
}

/// Kills the first present patron through the real verbs: steel, walk up,
/// face, hard swings until one kills. The corpse id, or -1.
[[nodiscard]] std::int32_t killAPatron(Session& session) {
    const sim::Actor* mark = nullptr;
    for (const sim::Actor& actor : session.tavern().actors()) {
        if (actor.present() && !sim::isFloored(actor.activity()) &&
            actor.role() == sim::ActorRole::Patron) {
            mark = &actor;
            break;
        }
    }
    if (mark == nullptr) {
        return -1;
    }
    const std::int32_t id = mark->id();
    const std::int32_t sides[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    const int yaws[4] = {180, 0, 90, 270};
    for (int side = 0; side < 4; ++side) {
        const std::int32_t px = mark->tileX() + sides[side][0];
        const std::int32_t py = mark->tileY() + sides[side][1];
        if (!session.tiles().standable(px, py, mark->band())) {
            continue;
        }
        session.body().placeAt(px, py, mark->band());
        session.body().setYaw(sim::angle_from_degrees(yaws[side]));
        break;
    }
    session.tavern().setPlayerCombat(sim::Weapon::Edged, sim::Intent::Subdue);
    for (int swings = 0; swings < 20; ++swings) {
        // A whole hard swing through the session's own edges, the recovery
        // stepped through.
        session.attackDown();
        session.stepMany(sim::MoveInput{}, sim::kHardSwingHoldSteps + 1);
        session.attackUp();
        session.stepMany(sim::MoveInput{}, sim::kHardSwingRecoverySteps + 2);
        const sim::Actor* struck = session.tavern().actorById(id);
        if (struck != nullptr && struck->activity() == sim::Activity::Dead) {
            return id;
        }
        // He shifts his feet; face him again.
        if (struck != nullptr) {
            session.body().placeAt(session.body().tileX(), session.body().tileY(),
                                   session.body().band());
        }
    }
    return -1;
}

}  // namespace

TEST_CASE("the crosshair names the thing on the ground, its weight when it is nobody's, THEIRS when it is not") {
    // The rope on the Tarwalk at (151, 63), nobody's: TAKE ROPE  48DR, a
    // Thing's accent. Four in the morning so no body outranks it.
    Session session(gullAt(4, 151, 63, sim::gull::kGroundBand));
    REQUIRE(session.tavern().items().loaded());
    // Standing on it with a level eye, the coil is under the frame: not
    // named (Session::groundItemUnderReticle). The eye goes down onto it.
    CHECK(session.interactTarget().subject != "ROPE");
    session.body().setPitch(sim::angle_from_degrees(-85));
    Session::InteractTarget aim = session.interactTarget();
    CHECK(aim.verb == "TAKE");
    CHECK(aim.subject == "ROPE");
    CHECK(aim.note == "48 DRAMS");
    CHECK(aim.kind == AimKind::Thing);
    // Crouched, the verb says how.
    session.setCrouched(true);
    REQUIRE(session.stance() == sim::Stance::Crouched);
    aim = session.interactTarget();
    CHECK(aim.verb == "TAKE QUIETLY");
    CHECK(aim.subject == "ROPE");
    session.setCrouched(false);

    // THE PRESS does what the prompt said: the rope is on the body, the
    // row says so, and the crosshair falls back to whatever is left.
    session.interact();
    CHECK(session.lastMessage() ==
          "TAKEN - ROPE. 48 DRAMS. " + std::to_string(session.tavern().loadDrams()) + "/240.");
    CHECK(session.tavern().kit().count(session.tavern().items().indexOf("rope")) == 1);
    CHECK(session.interactTarget().verb != "TAKE");

    // THE OWNERSHIP CUE. The cudgel under the bar at (152, 72) is the
    // house's: behind the bar a tile south of it, with Gerta at her post,
    // the crosshair says THEIRS in the Owned accent BEFORE the press --
    // but she outranks it while she is the nearer thing, so stand where the
    // cudgel is in reach and she is not the body the walk finds first.
    Session night(gullAt(4, sim::gull::kBartenderX, sim::gull::kBartenderY + 1,
                         sim::gull::kGroundBand, 0));
    REQUIRE(night.tavern().presentCount() == 0);
    // On the boards a tile ahead: under a level frame, so the eye goes down.
    CHECK(night.interactTarget().subject != "CUDGEL");
    night.body().setPitch(sim::angle_from_degrees(-50));
    const Session::InteractTarget theirs = night.interactTarget();
    CHECK(theirs.verb == "TAKE");
    CHECK(theirs.subject == "CUDGEL");
    CHECK(theirs.note == "THEIRS");
    CHECK(theirs.kind == AimKind::Owned);
    night.interact();
    CHECK(night.lastMessage().rfind("TAKEN - CUDGEL. THEIRS", 0) == 0);
    CHECK(night.tavern().kit().count(night.tavern().items().indexOf("cudgel")) == 1);
}

TEST_CASE("the crosshair names a thing on the ground only when the reticle is on it, and E takes only what it named") {
    // THE 2026-10-06 DIRECTOR'S FRAME (20-tarwalk-at-coil-west): at the
    // Tarwalk coil facing west, the reticle on a stall block eleven tiles
    // off and the coil under the frame's bottom edge, the prompt read ROPE
    // 48DR / E - TAKE. The read was the nearest thing in the take's reach,
    // wherever the eye was. Two tiles east of the coil, a level eye: the
    // coil is in reach and 34.6 degrees under the reticle, off the frame.
    // Four in the morning, so nobody on the quay outranks either read.
    Session session(gullAt(4, 153, 63, sim::gull::kGroundBand, 270));
    REQUIRE(session.tavern().items().loaded());
    const std::int32_t ropeRow = session.tavern().items().indexOf("rope");
    std::int32_t coil = -1;
    for (std::size_t i = 0; i < session.tavern().groundItems().size(); ++i) {
        const sim::GroundItem& entry = session.tavern().groundItems()[i];
        if (entry.item == ropeRow && entry.x == 151 && entry.y == 63) {
            coil = static_cast<std::int32_t>(i);
        }
    }
    REQUIRE(coil >= 0);
    // In the take's reach, by the take's own shape (Manhattan Q8 from the
    // tile centre, inside kReachQ8). The old read named the NEAREST thing in
    // that reach wherever the eye was, and since phase 8 that is no longer
    // the coil: the quay's bandage stand (154,63) is a tile east, behind the
    // eye, and nearer. So the premise is pinned as two facts instead of one
    // index -- the old read names something here, and the coil is inside
    // the reach -- and the level eye below must still name neither.
    CHECK(session.tavern().groundItemInReachOf(session.body().x(), session.body().y(),
                                               session.body().band()) >= 0);
    {
        const sim::GroundItem& entry =
            session.tavern().groundItems()[static_cast<std::size_t>(coil)];
        const std::int32_t dx = sim::q8_tile_centre(entry.x) - session.body().x();
        const std::int32_t dy = sim::q8_tile_centre(entry.y) - session.body().y();
        CHECK((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= sim::kReachQ8);
    }
    // A level eye is not on it: not named, and the press does not take it.
    CHECK(session.groundItemUnderReticle() == -1);
    const Session::InteractTarget level = session.interactTarget();
    CHECK(level.subject != "ROPE");
    CHECK(level.verb != "TAKE");
    session.interact();
    if (session.talking()) {
        session.closeConversation();
    }
    CHECK(session.tavern().kit().count(ropeRow) == 0);
    // The eye down onto the coil: named, and the press takes what it named.
    session.body().setPitch(sim::angle_from_degrees(-35));
    CHECK(session.groundItemUnderReticle() == coil);
    const Session::InteractTarget down = session.interactTarget();
    CHECK(down.verb == "TAKE");
    CHECK(down.subject == "ROPE");
    session.interact();
    CHECK(session.tavern().kit().count(ropeRow) == 1);
    // And the eye past it, at the feet: the coil is behind the reticle now.
    Session past(gullAt(4, 153, 63, sim::gull::kGroundBand, 270));
    past.body().setPitch(sim::angle_from_degrees(-85));
    CHECK(past.groundItemUnderReticle() == -1);
}

TEST_CASE("a named lead in reach outranks a thing on the ground, and the strongbox is never a TAKE") {
    // The Mission back room's lead at (126,110), Open from the first minute
    // -- drop a rope on it and the crosshair still names the lead.
    Session session(gullAt(11, 126, 110, sim::gull::kGroundBand));
    REQUIRE(session.casebook().active());
    REQUIRE(session.leadInLookReach() >= 0);
    REQUIRE(session.tavern().giveItem("rope"));
    REQUIRE(session.tavern().dropItem(session.tavern().items().indexOf("rope")).result ==
            sim::ServiceResult::Served);
    REQUIRE(session.tavern().groundItemInReach() >= 0);
    const Session::InteractTarget aim = session.interactTarget();
    CHECK(aim.verb == "LOOK");
    CHECK(aim.kind == AimKind::Clue);
    session.interact();
    CHECK(session.casebook().readCount() > 0);
    CHECK(session.tavern().groundItemInReach() >= 0);  // still on the ground

    // The box's stand keeps its own prompt: PICK LOCK, never TAKE STRONGBOX.
    Session stair(gullAt(5, sim::gull::kRooms[0].standX, sim::gull::kRooms[0].standY,
                         sim::gull::kUpperBand));
    const Session::InteractTarget box = stair.interactTarget();
    CHECK(box.verb == "PICK LOCK");
    CHECK(box.subject == "THE STRONGBOX");
}

TEST_CASE("a corpse in reach is SEARCH <NAME>  DEAD, and the press opens his kit on the list widget") {
    Session session(gullAt(19, sim::gull::kBartenderX, sim::gull::kBarY - 1, sim::gull::kGroundBand));
    session.stepMany(sim::MoveInput{}, 2 * sim::kStepsPerSecond);
    const std::int32_t victim = killAPatron(session);
    REQUIRE(victim >= 0);
    const sim::Actor* corpse = session.tavern().actorById(victim);
    REQUIRE(corpse != nullptr);
    REQUIRE(corpse->activity() == sim::Activity::Dead);
    // Over him.
    session.body().placeAt(corpse->tileX(), corpse->tileY(), corpse->band());
    session.tavern().setPlayer(session.body().x(), session.body().y(), session.body().band());
    // The fight's own lull: hands down, so the prompt is the search and not
    // LOWER HANDS (a corpse outranks both regardless -- asserted below).
    const Session::InteractTarget aim = session.interactTarget();
    CHECK(aim.verb == "SEARCH");
    CHECK(aim.subject == corpse->name());
    CHECK(aim.note == "DEAD");
    CHECK(aim.kind == AimKind::Person);

    session.interact();
    REQUIRE(session.searchOpen());
    CHECK(session.grimoireOpen());
    CHECK(session.searchActorId() == victim);
    const std::vector<std::string> rows = session.grimoireRows();
    const std::vector<sim::Tavern::CorpseRow> carried = session.tavern().corpseRows(victim);
    REQUIRE_FALSE(carried.empty());
    REQUIRE(rows.size() == carried.size() + 1);
    CHECK(rows.back() == "TAKE ALL");
    for (std::size_t i = 0; i < carried.size(); ++i) {
        const sim::ItemDef* thing = session.tavern().items().at(carried[i].item);
        REQUIRE(thing != nullptr);
        CHECK(rows[i].rfind(thing->name + "  " + std::to_string(thing->drams) + "D", 0) == 0);
    }
    // The widget wears his name.
    const DialogueViewState view = session.dialogueView();
    CHECK(view.open);
    std::string shouted = corpse->name();
    for (char& c : shouted) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    CHECK(view.speaker == shouted);
    CHECK(view.topics.size() == rows.size());
    // The number takes the first row; the list is one shorter.
    session.chooseGrimoireRow(0);
    CHECK(session.lastMessage().rfind("TAKEN - ", 0) == 0);
    CHECK(session.grimoireRows().size() == rows.size() - 1);
    CHECK(session.searchOpen());
    // TAKE ALL takes the rest and the list closes over an empty body.
    const int last = static_cast<int>(session.grimoireRows().size()) - 1;
    session.chooseGrimoireRow(last);
    CHECK(session.lastMessage().rfind("TAKEN - ALL OF IT.", 0) == 0);
    CHECK_FALSE(session.searchOpen());
    CHECK_FALSE(session.grimoireOpen());
    CHECK(session.tavern().corpseRows(victim).empty());
    // Nothing on him now: the prompt still names him, the press says so
    // and closes at once.
    session.interact();
    CHECK(session.searchOpen());
    CHECK(session.grimoireRows().empty());
    session.chooseGrimoireRow(0);
    CHECK_FALSE(session.searchOpen());
    // The wheel's tap is the Grimoire, never the search list left behind.
    session.toggleGrimoire();
    CHECK(session.grimoireOpen());
    CHECK_FALSE(session.searchOpen());
    session.toggleGrimoire();
}

TEST_CASE("the load slows the legs at the movement seam, and nothing else on the body does") {
    Session light(gullAt(4, 151, 63, sim::gull::kGroundBand, 90));
    Session heavy(gullAt(4, 151, 63, sim::gull::kGroundBand, 90));
    // Four coils of rope: 192 drams of a 240 budget.
    for (int i = 0; i < 4; ++i) {
        REQUIRE(heavy.tavern().giveItem("rope"));
    }
    CHECK(heavy.tavern().loadSpeedQ8() < 256);
    CHECK(light.tavern().loadSpeedQ8() == 256);
    sim::MoveInput walk;
    walk.forward = 1;
    const auto walked = [](Session& s, std::int32_t x0, std::int32_t y0) {
        const std::int32_t dx = s.body().x() - x0;
        const std::int32_t dy = s.body().y() - y0;
        return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    };
    const std::int32_t lightX = light.body().x();
    const std::int32_t lightY = light.body().y();
    const std::int32_t heavyX = heavy.body().x();
    const std::int32_t heavyY = heavy.body().y();
    light.stepMany(walk, sim::kStepsPerSecond);
    heavy.stepMany(walk, sim::kStepsPerSecond);
    const std::int32_t lightWalked = walked(light, lightX, lightY);
    const std::int32_t heavyWalked = walked(heavy, heavyX, heavyY);
    INFO("light ", lightWalked, " heavy ", heavyWalked);
    CHECK(lightWalked > 0);
    CHECK(heavyWalked > 0);
    CHECK(heavyWalked < lightWalked);
    // Coin weighs nothing: a rich body walks like a poor one.
    Session rich(gullAt(4, 151, 63, sim::gull::kGroundBand, 90));
    rich.tavern().setPlayerCoin(9999);
    const std::int32_t richX = rich.body().x();
    const std::int32_t richY = rich.body().y();
    rich.stepMany(walk, sim::kStepsPerSecond);
    CHECK(walked(rich, richX, richY) == lightWalked);
}

TEST_CASE("the hands row names the thing in the hand, and the turn row sleeps until a blow is softened") {
    Session session(gullAt(19, sim::gull::kBartenderX, sim::gull::kBarY - 1, sim::gull::kGroundBand));
    sim::Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("knife"));
    REQUIRE(tavern.giveItem("coat"));
    REQUIRE(tavern.wearItem(tavern.items().indexOf("knife")).result == sim::ServiceResult::Served);
    REQUIRE(tavern.wearItem(tavern.items().indexOf("coat")).result == sim::ServiceResult::Served);
    CHECK(session.handsLine().empty());
    session.setBlocking(true);
    session.stepMany(sim::MoveInput{}, 2);
    CHECK(tavern.playerHandsUp());
    CHECK(session.handsLine() == "KNIFE UP");
    session.setBlocking(false);
    // The turn row is an event: asleep until the room's own counter moves.
    CHECK(session.turnLine().empty());
}

// ---------------------------------------------------------------------------
// KIT BUILD: the things on the tiles, in 3D
// ---------------------------------------------------------------------------

#include "granadad/render3d/ground_items.hpp"
#include "granadad/render3d/static_pieces.hpp"

TEST_CASE("a thing on a tile is an Item piece off the catalogue, and the placeholder rule holds") {
    namespace render3d = granadad::render3d;
    const render3d::StaticCatalogue catalogue =
        render3d::StaticCatalogue::load(render3d::staticCataloguePath(content::contentDir()));
    REQUIRE_FALSE(catalogue.empty());
    // The table dresses every item the raws put on a stand, the box and
    // the bale; the sack's own five rows are never on a tile and need no
    // row here.
    REQUIRE_FALSE(catalogue.itemIds().empty());
    CHECK(catalogue.itemPiece("knife") != nullptr);
    CHECK(catalogue.itemPiece("strongbox") != nullptr);
    CHECK(catalogue.itemPiece("bale") != nullptr);
    CHECK(catalogue.itemPiece("dust") == nullptr);
    // Every Item row indexes into the piece table where the description
    // expects it, in variant order.
    for (std::size_t v = 0; v < catalogue.itemIds().size(); ++v) {
        const render3d::PieceSpec* spec = catalogue.itemPiece(catalogue.itemIds()[v]);
        REQUIRE(spec != nullptr);
        CHECK(spec->role == render3d::PieceRole::Item);
        CHECK(spec->variant == static_cast<std::uint8_t>(v));
        CHECK(catalogue.pieceIndex(render3d::PieceRole::Item, spec->variant) >= 0);
        CHECK_FALSE(spec->file.empty());
    }
    // A weapon lies flat: pitched a quarter turn; a sack stands.
    CHECK(catalogue.itemPiece("cutlass")->pitch > 1.0F);
    CHECK(catalogue.itemPiece("bale")->pitch == 0.0F);

    // The Tarwalk at four in the morning: the rope and the boots stand on
    // the quay, the snug's bale and the four boxes are in the house. Drop a
    // lantern and the frame has one thing more; take the rope and one fewer.
    // (PHASE 9 ROUND 5: a knife, like every weapon, shield and piece of kit,
    // lies as the shared procedural mesh -- putGroundGear -- so the licensed
    // Item path is proved on a thing that has a licensed piece.)
    Session session(gullAt(4, 151, 63, sim::gull::kGroundBand, 90));
    const std::vector<render3d::StaticInstance> before =
        render3d::groundItemInstances(session, catalogue, session.camera());
    REQUIRE_FALSE(before.empty());
    for (const render3d::StaticInstance& piece : before) {
        CHECK(piece.role == static_cast<std::uint8_t>(render3d::PieceRole::Item));
        CHECK(piece.piece < catalogue.pieces().size());
        CHECK(catalogue.pieces()[piece.piece].role == render3d::PieceRole::Item);
    }
    REQUIRE(session.tavern().giveItem("lantern"));
    REQUIRE(session.tavern().dropItem(session.tavern().items().indexOf("lantern")).result ==
            sim::ServiceResult::Served);
    const std::vector<render3d::StaticInstance> dropped =
        render3d::groundItemInstances(session, catalogue, session.camera());
    CHECK(dropped.size() == before.size() + 1);
    // Position from the tile, never from anything the renderer keeps: the
    // lantern stands on the body's own tile at the band's surface plus its
    // lift. (The house has an authored lantern on Hobbin's table too; the one
    // that is new is the one on the body's own tile.)
    bool found = false;
    for (const render3d::StaticInstance& piece : dropped) {
        if (catalogue.itemIds()[catalogue.pieces()[piece.piece].variant] != "lantern") {
            continue;
        }
        const bool here =
            std::abs(piece.position.x - (static_cast<float>(session.body().tileX()) + 0.5F)) < 0.6F &&
            std::abs(piece.position.z - (static_cast<float>(session.body().tileY()) + 0.5F)) < 0.6F;
        found = found || here;
    }
    CHECK(found);
    // TAKE (the rope or the lantern, both underfoot: either is one fewer),
    // the eye down on them -- the reticle has to be on a thing to take it.
    session.body().setPitch(sim::angle_from_degrees(-85));
    session.interact();
    CHECK(session.lastMessage().rfind("TAKEN - ", 0) == 0);
    const std::vector<render3d::StaticInstance> taken =
        render3d::groundItemInstances(session, catalogue, session.camera());
    CHECK(taken.size() == before.size());
    // The same session described twice is the same bytes: pure over state.
    const std::vector<render3d::StaticInstance> again =
        render3d::groundItemInstances(session, catalogue, session.camera());
    REQUIRE(again.size() == taken.size());
    for (std::size_t i = 0; i < again.size(); ++i) {
        CHECK(again[i].piece == taken[i].piece);
        CHECK(again[i].position.x == taken[i].position.x);
        CHECK(again[i].yaw == taken[i].yaw);
        CHECK(again[i].tint.r == taken[i].tint.r);
    }
    // No catalogue table: no instance, nothing in the sim moved.
    const render3d::StaticCatalogue bare = render3d::StaticCatalogue::fromJson("{}");
    CHECK(render3d::groundItemInstances(session, bare, session.camera()).empty());
    CHECK(session.tavern().groundItems().size() >= 1);
}

// ---------------------------------------------------------------------------
// KIT BUILD: a thing on a tile is the size of a thing on a tile
// ---------------------------------------------------------------------------

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>

#include <nlohmann/json.hpp>

#include "granadad/render/vertical.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/render/voxel_classify.hpp"
#include "granadad/render3d/world_scene.hpp"

namespace {

/// A glTF node's matrix, column-major as the file stores one: its own
/// `matrix`, or translation * rotation * scale.
using GltfMatrix = std::array<float, 16>;

constexpr GltfMatrix kGltfIdentity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F,
                                   0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};

GltfMatrix gltfLocal(const nlohmann::json& node) {
    GltfMatrix m = kGltfIdentity;
    if (node.contains("matrix") && node["matrix"].is_array() && node["matrix"].size() == 16) {
        for (std::size_t i = 0; i < 16; ++i) {
            m[i] = node["matrix"][i].get<float>();
        }
        return m;
    }
    float t[3] = {0.0F, 0.0F, 0.0F};
    float q[4] = {0.0F, 0.0F, 0.0F, 1.0F};
    float k[3] = {1.0F, 1.0F, 1.0F};
    for (std::size_t i = 0; i < 3; ++i) {
        if (node.contains("translation")) {
            t[i] = node["translation"][i].get<float>();
        }
        if (node.contains("scale")) {
            k[i] = node["scale"][i].get<float>();
        }
    }
    if (node.contains("rotation")) {
        for (std::size_t i = 0; i < 4; ++i) {
            q[i] = node["rotation"][i].get<float>();
        }
    }
    const float x = q[0];
    const float y = q[1];
    const float z = q[2];
    const float w = q[3];
    const float r[3][3] = {{1.0F - 2.0F * (y * y + z * z), 2.0F * (x * y - z * w), 2.0F * (x * z + y * w)},
                           {2.0F * (x * y + z * w), 1.0F - 2.0F * (x * x + z * z), 2.0F * (y * z - x * w)},
                           {2.0F * (x * z - y * w), 2.0F * (y * z + x * w), 1.0F - 2.0F * (x * x + y * y)}};
    for (std::size_t col = 0; col < 3; ++col) {
        for (std::size_t row = 0; row < 3; ++row) {
            m[col * 4 + row] = r[row][col] * k[col];
        }
    }
    m[12] = t[0];
    m[13] = t[1];
    m[14] = t[2];
    return m;
}

GltfMatrix gltfMul(const GltfMatrix& a, const GltfMatrix& b) {
    GltfMatrix out{};
    for (std::size_t col = 0; col < 4; ++col) {
        for (std::size_t row = 0; row < 4; ++row) {
            float sum = 0.0F;
            for (std::size_t i = 0; i < 4; ++i) {
                sum += a[i * 4 + row] * b[col * 4 + i];
            }
            out[col * 4 + row] = sum;
        }
    }
    return out;
}

std::array<float, 3> gltfApply(const GltfMatrix& m, float x, float y, float z) {
    return {m[0] * x + m[4] * y + m[8] * z + m[12], m[1] * x + m[5] * y + m[9] * z + m[13],
            m[2] * x + m[6] * y + m[10] * z + m[14]};
}

/// Every mesh the file draws, with the world matrix of the node that draws
/// it -- the adapter's own load: raylib bakes each node's world transform
/// into the vertices, so the strongbox's lid sits on its body and its latch
/// on its lid, not all three at the chest's feet (the 2026-10-07 auditor
/// read the latch's own local -21 cm as the box sunk through the floor).
std::vector<std::pair<std::size_t, GltfMatrix>> gltfMeshes(const nlohmann::json& gltf) {
    std::vector<std::pair<std::size_t, GltfMatrix>> out;
    if (!gltf.contains("nodes") || !gltf["nodes"].is_array()) {
        return out;
    }
    const nlohmann::json& nodes = gltf["nodes"];
    std::vector<bool> isChild(nodes.size(), false);
    for (const nlohmann::json& node : nodes) {
        if (node.contains("children")) {
            for (const nlohmann::json& child : node["children"]) {
                const std::size_t i = child.get<std::size_t>();
                if (i < isChild.size()) {
                    isChild[i] = true;
                }
            }
        }
    }
    std::vector<std::pair<std::size_t, GltfMatrix>> stack;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
        if (!isChild[i]) {
            stack.emplace_back(i, kGltfIdentity);
        }
    }
    while (!stack.empty()) {
        const std::pair<std::size_t, GltfMatrix> top = stack.back();
        stack.pop_back();
        const nlohmann::json& node = nodes[top.first];
        const GltfMatrix world = gltfMul(top.second, gltfLocal(node));
        if (node.contains("mesh")) {
            out.emplace_back(node["mesh"].get<std::size_t>(), world);
        }
        if (node.contains("children")) {
            for (const nlohmann::json& child : node["children"]) {
                const std::size_t i = child.get<std::size_t>();
                if (i < nodes.size()) {
                    stack.emplace_back(i, world);
                }
            }
        }
    }
    return out;
}

/// A piece file's bounds as the adapter draws it (Y up, metres -- the export
/// pipeline's convention, the one static_pieces.cpp's extents are quoted
/// in): every primitive's POSITION accessor box, its eight corners through
/// the world matrix of the node that draws it. False when the file is not
/// here to be measured.
bool gltfBounds(const std::filesystem::path& file, float (&lo)[3], float (&hi)[3]) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return false;
    }
    const nlohmann::json gltf = nlohmann::json::parse(in, nullptr, false);
    if (gltf.is_discarded() || !gltf.contains("meshes") || !gltf.contains("accessors")) {
        return false;
    }
    constexpr float kInf = std::numeric_limits<float>::infinity();
    for (int i = 0; i < 3; ++i) {
        lo[i] = kInf;
        hi[i] = -kInf;
    }
    bool any = false;
    for (const std::pair<std::size_t, GltfMatrix>& drawn : gltfMeshes(gltf)) {
        if (drawn.first >= gltf["meshes"].size() || !gltf["meshes"][drawn.first].contains("primitives")) {
            continue;
        }
        for (const nlohmann::json& prim : gltf["meshes"][drawn.first]["primitives"]) {
            if (!prim.contains("attributes") || !prim["attributes"].contains("POSITION")) {
                continue;
            }
            const nlohmann::json& acc = gltf["accessors"][prim["attributes"]["POSITION"].get<std::size_t>()];
            if (!acc.contains("min") || !acc.contains("max")) {
                continue;
            }
            float mn[3];
            float mx[3];
            for (std::size_t i = 0; i < 3; ++i) {
                mn[i] = acc["min"][i].get<float>();
                mx[i] = acc["max"][i].get<float>();
            }
            for (int corner = 0; corner < 8; ++corner) {
                const std::array<float, 3> p =
                    gltfApply(drawn.second, (corner & 1) != 0 ? mx[0] : mn[0], (corner & 2) != 0 ? mx[1] : mn[1],
                              (corner & 4) != 0 ? mx[2] : mn[2]);
                for (std::size_t i = 0; i < 3; ++i) {
                    lo[i] = std::min(lo[i], p[i]);
                    hi[i] = std::max(hi[i], p[i]);
                }
            }
            any = true;
        }
    }
    return any;
}

/// How a piece file stands at an items row's own scale and pitch: the
/// bounds' eight corners turned by the row's pitch about X the way the
/// adapter turns them (MatrixRotateX, before the yaw). `tall` is the
/// vertical span; `extent` the longest of the three spans, which is what
/// says a thing is a thing and not a speck -- a letter lies flat, 2.7 cm
/// of plank, and is still half a metre of sheet on the boards. False when
/// the file is not here. `foot` and `head` are the turned span's ends at
/// the row's scale, under and over the origin.
bool itemStanding(const std::filesystem::path& file, float pitch, float scale, float& tall, float& extent,
                  float& foot, float& head) {
    float lo[3];
    float hi[3];
    if (!gltfBounds(file, lo, hi)) {
        return false;
    }
    const float c = std::cos(pitch);
    const float s = std::sin(pitch);
    constexpr float kInf = std::numeric_limits<float>::infinity();
    float top = -kInf;
    float bottom = kInf;
    float zHi = -kInf;
    float zLo = kInf;
    for (int corner = 0; corner < 8; ++corner) {
        const float y = (corner & 2) != 0 ? hi[1] : lo[1];
        const float z = (corner & 4) != 0 ? hi[2] : lo[2];
        const float turnedY = y * c - z * s;
        const float turnedZ = y * s + z * c;
        top = std::max(top, turnedY);
        bottom = std::min(bottom, turnedY);
        zHi = std::max(zHi, turnedZ);
        zLo = std::min(zLo, turnedZ);
    }
    tall = (top - bottom) * scale;
    extent = std::max({tall, (hi[0] - lo[0]) * scale, (zHi - zLo) * scale});
    foot = bottom * scale;
    head = top * scale;
    return true;
}

/// One glTF primitive's triangles, de-indexed: three positions and three
/// UVs per triangle, read off the file's own binary buffer.
struct GltfTriangles {
    std::vector<float> y;   // 3 per triangle
    std::vector<float> uv;  // 6 per triangle
    [[nodiscard]] std::size_t count() const noexcept { return y.size() / 3; }
};

bool gltfTriangles(const std::filesystem::path& file, GltfTriangles& out) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return false;
    }
    const nlohmann::json gltf = nlohmann::json::parse(in, nullptr, false);
    if (gltf.is_discarded() || !gltf.contains("buffers") || gltf["buffers"].empty()) {
        return false;
    }
    std::ifstream binIn(file.parent_path() / gltf["buffers"][0]["uri"].get<std::string>(), std::ios::binary);
    if (!binIn) {
        return false;
    }
    const std::vector<char> bin((std::istreambuf_iterator<char>(binIn)), std::istreambuf_iterator<char>());
    // An accessor's element `i`, component `k`, as a float or an index.
    const auto where = [&gltf](std::size_t accessor, std::size_t i, std::size_t width, std::size_t size) {
        const nlohmann::json& acc = gltf["accessors"][accessor];
        const nlohmann::json& view = gltf["bufferViews"][acc["bufferView"].get<std::size_t>()];
        const std::size_t stride = view.value("byteStride", width * size);
        return view.value("byteOffset", std::size_t{0}) + acc.value("byteOffset", std::size_t{0}) + i * stride;
    };
    const auto floatAt = [&bin](std::size_t at) {
        float f = 0.0F;
        if (at + sizeof(float) <= bin.size()) {
            std::memcpy(&f, bin.data() + at, sizeof(float));
        }
        return f;
    };
    for (const std::pair<std::size_t, GltfMatrix>& drawn : gltfMeshes(gltf)) {
        for (const nlohmann::json& prim : gltf["meshes"][drawn.first]["primitives"]) {
            const std::size_t pos = prim["attributes"]["POSITION"].get<std::size_t>();
            const std::size_t tex = prim["attributes"]["TEXCOORD_0"].get<std::size_t>();
            const std::size_t ind = prim["indices"].get<std::size_t>();
            const int type = gltf["accessors"][ind]["componentType"].get<int>();
            const std::size_t isize = type == 5125 ? 4U : (type == 5123 ? 2U : 1U);
            const std::size_t n = gltf["accessors"][ind]["count"].get<std::size_t>();
            for (std::size_t k = 0; k < n; ++k) {
                const std::size_t at = where(ind, k, 1, isize);
                std::uint32_t v = 0;
                if (at + isize <= bin.size()) {
                    std::memcpy(&v, bin.data() + at, isize);  // little-endian, both toolchains
                }
                const std::size_t corner = where(pos, v, 3, 4);
                const std::array<float, 3> p =
                    gltfApply(drawn.second, floatAt(corner), floatAt(corner + 4), floatAt(corner + 8));
                out.y.push_back(p[1]);
                out.uv.push_back(floatAt(where(tex, v, 2, 4)));
                out.uv.push_back(floatAt(where(tex, v, 2, 4) + 4));
            }
        }
    }
    return out.count() > 0;
}

/// The adapter's own trim and glass test (rl_backend.cpp trimModel,
/// applyGlass): EVERY vertex of the triangle in the band and on the patch.
bool inAdapterCut(const GltfTriangles& t, std::size_t tri, float bandLo, float bandHi, float u0, float u1, float v0,
           float v1) {
    for (std::size_t k = 0; k < 3; ++k) {
        const float y = t.y[tri * 3 + k];
        const float u = t.uv[(tri * 3 + k) * 2];
        const float v = t.uv[(tri * 3 + k) * 2 + 1];
        if (y < bandLo || y > bandHi || u < u0 || u > u1 || v < v0 || v > v1) {
            return false;
        }
    }
    return true;
}

}  // namespace

TEST_CASE("every thing the items table puts on a tile is the size of a thing: a hand's thing under 0.6 m, a fixture under 0.75, nothing a speck") {
    // THE 2026-09-25 CRITIC read a door-sized plank standing on the Tarwalk
    // as the ROPE stand's coil. It was not -- the coil is 0.32 m at its 3.4x
    // (the knot is exported nine centimetres across) and the plank is one of
    // the map's own 2x2 timber stall blocks, the one at (140,62) -- but
    // nothing pinned the table against exactly that mistake: a row's scale
    // is a bare number in the catalogue, and one written for a hand-sized
    // export against a metre-tall one would stand a wardrobe on the quay
    // with nobody the wiser. So the table is measured here, file by file,
    // at its own scale and pitch.
    //
    // Two upper bounds, because two kinds of thing: what a hand carries
    // lies or stands at the feet, under 0.6 m; the two fixtures (the
    // strongbox at a bed's foot, the snug's bale) are furniture, knee to
    // thigh, under 0.75. And one lower bound for every row, on the LONGEST
    // span, not the height (the 2026-10-06 auditor: a 3 cm floor on the
    // height failed the letter, which lies flat by design): a row scaled
    // down to nothing would pass the upper bound and draw a speck.
    //
    // WHERE THE ART IS, EVERY ROW IS MEASURED. The licensed export tree is
    // not in the docker build context (.dockerignore is an allowlist), so
    // the Linux half finds no content/art/lot-3d/static and says so; the
    // host half (scripts/verify-windows.ps1 runs dist\granadad-tests.exe
    // with GRANADAD_CONTENT_DIR at the repo's own content/, where the tree
    // is mirrored) measures every row or fails. A case that measured zero
    // rows where the art is cannot pass.
    namespace render3d = granadad::render3d;
    const render3d::StaticCatalogue catalogue =
        render3d::StaticCatalogue::load(render3d::staticCataloguePath(content::contentDir()));
    REQUIRE_FALSE(catalogue.empty());
    REQUIRE_FALSE(catalogue.itemIds().empty());
    const std::filesystem::path statics = content::contentDir() / "art" / "lot-3d" / "static";
    const bool artHere = std::filesystem::is_directory(statics);
    const sim::ItemRegistry registry = sim::ItemRegistry::load(content::contentDir());
    REQUIRE(registry.loaded());

    constexpr float kInHand = 0.6F;
    constexpr float kFixture = 0.75F;
    constexpr float kNotASpeck = 0.08F;
    std::size_t measured = 0;
    std::string unmeasured;
    std::size_t dressed = 0;
    for (const std::string& id : catalogue.itemIds()) {
        const render3d::PieceSpec* spec = catalogue.itemPiece(id);
        REQUIRE(spec != nullptr);
        // PHASE 9 ROUND 3: the armourer's pitch's set dressing rides the
        // Item table under "dress:" -- a trestle, crates, an awning: not a
        // thing a hand picks up, never a registry row, measured by its frame.
        if (id.rfind("dress:", 0) == 0) {
            CHECK(registry.find(id) == nullptr);
            ++dressed;
            continue;
        }
        float tall = 0.0F;
        float extent = 0.0F;
        float foot = 0.0F;
        float head = 0.0F;
        if (!itemStanding(statics / spec->file, spec->pitch, spec->scale, tall, extent, foot, head)) {
            unmeasured += " " + id;
            continue;
        }
        INFO(id, " -> ", spec->file, " at ", spec->scale, "x, pitch ", spec->pitch, ": ", tall, " m tall, ",
             extent, " m across");
        const bool fixture = id == "bale" || id == "strongbox";
        CHECK(tall <= (fixture ? kFixture : kInHand));
        CHECK(extent >= kNotASpeck);
        // THE SPAN THE CROSSHAIR AIMS AT IS THE SPAN DRAWN (the items raws'
        // drawnCm, Session::groundItemUnderReticle): the row's lift plus
        // the turned mesh at its scale -- and a trimmed row's head where
        // the trim leaves it (the table lantern's ring, not its cord).
        if (spec->trimBandHi > spec->trimBandLo) {
            CHECK(spec->pitch == 0.0F);
            GltfTriangles mesh;
            REQUIRE(gltfTriangles(statics / spec->file, mesh));
            float kept = -std::numeric_limits<float>::infinity();
            for (std::size_t tri = 0; tri < mesh.count(); ++tri) {
                if (inAdapterCut(mesh, tri, spec->trimBandLo, spec->trimBandHi, spec->trimU0, spec->trimU1,
                                 spec->trimV0, spec->trimV1)) {
                    continue;
                }
                for (std::size_t k = 0; k < 3; ++k) {
                    kept = std::max(kept, mesh.y[tri * 3 + k]);
                }
            }
            head = kept * spec->scale;
        }
        const sim::ItemDef* def = registry.find(id);
        REQUIRE(def != nullptr);
        INFO("drawn ", spec->lift + foot, " .. ", spec->lift + head, " m; drawnCm ", def->drawnLoCm, " .. ",
             def->drawnHiCm);
        CHECK(std::abs(spec->lift + foot - static_cast<float>(def->drawnLoCm) * 0.01F) <= 0.03F);
        // AND NOTHING RESTS UNDER ITS FLOOR (the 2026-10-07 auditor: the
        // pins above recorded a knife 4 cm into the boards, a cutlass 6, as
        // correct). Every row's lowest point on or over the boards it lies
        // on, to a centimetre; a lift is how far the origin stands off them.
        CHECK(spec->lift + foot >= -0.01F);
        CHECK(std::abs(spec->lift + head - static_cast<float>(def->drawnHiCm) * 0.01F) <= 0.03F);
        ++measured;
    }
    // The rope in particular, since it is the one the frame was read against.
    if (const render3d::PieceSpec* rope = catalogue.itemPiece("rope"); rope != nullptr) {
        float coil = 0.0F;
        float across = 0.0F;
        float under = 0.0F;
        float over = 0.0F;
        if (itemStanding(statics / rope->file, rope->pitch, rope->scale, coil, across, under, over)) {
            CHECK(coil < 0.4F);
        }
    }
    if (!artHere) {
        MESSAGE("skipped: no licensed static tree at " << statics.string()
                                                       << " (the docker half); the host half measures every row");
        CHECK(measured == 0U);
        return;
    }
    INFO("rows the art tree could not measure:", unmeasured);
    CHECK(unmeasured.empty());
    REQUIRE(measured + dressed == catalogue.itemIds().size());
    MESSAGE(measured << " item rows measured against " << statics.string());
}

TEST_CASE("the Gull's table lantern stands on the barrel under it, sheds its cord, and burns at night like the hung ones") {
    // THE 2026-10-06 CRITICS. The director: its bail cord stuck straight up
    // into empty air, and at 22:00 it was dark -- no flame, no glow -- while
    // the same model on the street wall burned. The auditor: "foot on the
    // barrel's head" was a claim nothing pinned, and the prop under the
    // stand is the placer's hash pick, not a fact anybody wrote down.
    namespace render3d = granadad::render3d;
    const render3d::StaticCatalogue catalogue =
        render3d::StaticCatalogue::load(render3d::staticCataloguePath(content::contentDir()));
    REQUIRE_FALSE(catalogue.empty());
    const render3d::PieceSpec* lantern = catalogue.itemPiece("lantern");
    REQUIRE(lantern != nullptr);
    const std::filesystem::path statics = content::contentDir() / "art" / "lot-3d" / "static";
    const bool artHere = std::filesystem::is_directory(statics);
    constexpr std::int32_t kStandX = 150;
    constexpr std::int32_t kStandY = 74;
    constexpr std::int32_t kStandBand = 19;
    // The stand itself is where the raws say.
    bool stood = false;
    {
        const Session probe(gullAt(14, kStandX, kStandY + 2, kStandBand, 0));
        for (const sim::GroundItem& entry : probe.tavern().groundItems()) {
            const sim::ItemDef* thing = probe.tavern().items().at(entry.item);
            stood = stood || (thing != nullptr && thing->id == "lantern" && entry.x == kStandX &&
                              entry.y == kStandY && entry.band == kStandBand);
        }
    }
    REQUIRE(stood);

    SUBCASE("its foot on the head of the prop the placer stood on its tile") {
        Session session(gullAt(14, kStandX, kStandY + 2, kStandBand, 0));
        const render3d::StaticPlacements placed =
            render3d::placeStaticPieces(session.tiles(), catalogue, session.lamps());
        const render3d::StaticPlacement* prop = nullptr;
        std::size_t props = 0;
        for (const render3d::StaticPlacement& p : placed.placements) {
            const bool hashPicked = p.role == render3d::PieceRole::PropBarrel ||
                                    p.role == render3d::PieceRole::PropCrate ||
                                    p.role == render3d::PieceRole::PropSack;
            if (hashPicked && p.lightX == kStandX && p.lightY == kStandY && p.lightZ == kStandBand) {
                prop = &p;
                ++props;
            }
        }
        // ONE prop under it, and it is the one the frames show: a barrel.
        REQUIRE(props == 1U);
        REQUIRE(prop != nullptr);
        CHECK(prop->role == render3d::PieceRole::PropBarrel);
        const render3d::PieceSpec& under = catalogue.pieces()[prop->instance.piece];
        // Under it in plan: the lantern's origin (the tile's centre, the
        // first thing on its tile) inside the barrel's own radius.
        const float dx = prop->instance.position.x - (static_cast<float>(kStandX) + 0.5F);
        const float dz = prop->instance.position.z - (static_cast<float>(kStandY) + 0.5F);
        CHECK(std::sqrt(dx * dx + dz * dz) <= under.thickness);
        float propLo[3];
        float propHi[3];
        float lampLo[3];
        float lampHi[3];
        if (!artHere) {
            MESSAGE("foot height unmeasured: no licensed static tree at " << statics.string());
            return;
        }
        REQUIRE(gltfBounds(statics / under.file, propLo, propHi));
        REQUIRE(gltfBounds(statics / lantern->file, lampLo, lampHi));
        const float head = prop->instance.position.y + propHi[1] * prop->instance.scale.y;
        const float foot = granadad::render::bandSurface(kStandBand) + lantern->lift + lampLo[1] * lantern->scale;
        INFO("barrel head ", head, " m, lantern foot ", foot, " m");
        CHECK(std::abs(foot - head) <= 0.02F);
    }

    SUBCASE("the cord the hung lantern hangs by is trimmed off the one on the table, and nothing else is") {
        // The trim is the table lantern's; the hung lantern keeps its cord.
        REQUIRE(lantern->trimBandHi > lantern->trimBandLo);
        const render3d::PieceSpec* hung = catalogue.piece(render3d::PieceRole::LampWall);
        REQUIRE(hung != nullptr);
        CHECK(hung->file == lantern->file);
        CHECK_FALSE(hung->trimBandHi > hung->trimBandLo);
        const std::vector<render3d::StaticPieceRef> refs = catalogue.pieceRefs();
        const int item = catalogue.pieceIndex(render3d::PieceRole::Item, lantern->variant);
        const int wall = catalogue.pieceIndex(render3d::PieceRole::LampWall, hung->variant);
        REQUIRE(item >= 0);
        REQUIRE(wall >= 0);
        CHECK(refs[static_cast<std::size_t>(item)].cutsTrim());
        CHECK(refs[static_cast<std::size_t>(item)].cutsGlass());
        CHECK_FALSE(refs[static_cast<std::size_t>(wall)].cutsTrim());
        if (!artHere) {
            MESSAGE("cord unmeasured: no licensed static tree at " << statics.string());
            return;
        }
        GltfTriangles mesh;
        REQUIRE(gltfTriangles(statics / lantern->file, mesh));
        float keptTop = -std::numeric_limits<float>::infinity();
        float fileTop = -std::numeric_limits<float>::infinity();
        float foot = std::numeric_limits<float>::infinity();
        float droppedLow = std::numeric_limits<float>::infinity();
        std::size_t dropped = 0;
        std::size_t glassDropped = 0;
        for (std::size_t tri = 0; tri < mesh.count(); ++tri) {
            const bool trim = inAdapterCut(mesh, tri, lantern->trimBandLo, lantern->trimBandHi, lantern->trimU0,
                                    lantern->trimU1, lantern->trimV0, lantern->trimV1);
            const bool glass = inAdapterCut(mesh, tri, lantern->glassBandLo, lantern->glassBandHi, lantern->glassU0,
                                     lantern->glassU1, lantern->glassV0, lantern->glassV1);
            for (std::size_t k = 0; k < 3; ++k) {
                const float y = mesh.y[tri * 3 + k];
                fileTop = std::max(fileTop, y);
                foot = std::min(foot, y);
                if (trim) {
                    droppedLow = std::min(droppedLow, y);
                } else {
                    keptTop = std::max(keptTop, y);
                }
            }
            dropped += trim ? 1U : 0U;
            glassDropped += trim && glass ? 1U : 0U;
        }
        const float scale = lantern->scale;
        INFO("dropped ", dropped, " of ", mesh.count(), "; kept top ", (keptTop - foot) * scale,
             " m over the foot, the file's ", (fileTop - foot) * scale);
        // The cord goes: something is dropped, all of it above the glass,
        // none of it glass, and the lamp loses the better part of two
        // hands of height (the cord stood ~0.19 m over the ring at 0.45x).
        CHECK(dropped > 0U);
        CHECK(glassDropped == 0U);
        CHECK(droppedLow > lantern->glassBandHi);
        CHECK((fileTop - keptTop) * scale >= 0.15F);
        // What is left is a lantern: base, glass, cap and its ring.
        CHECK((keptTop - foot) * scale <= 0.36F);
        CHECK((keptTop - foot) * scale >= 0.3F);
    }

    SUBCASE("after dark it burns: a halo of its own, its glass hot, its metal under the glass") {
        // The eye across the room, seven tiles south of the stand, so the
        // halo's up-close fade (faceHaloToEye) is spent and what is left is
        // the hour's own rule. Pinned weather: clear (SessionConfig's
        // default), so no fog takes a share.
        const auto viewFrom = [](const Session& s) {
            granadad::render::Camera view = s.camera();
            view.x = static_cast<float>(kStandX) + 0.5F;
            view.y = static_cast<float>(kStandY) + 7.5F;
            view.z = granadad::render::bandSurface(kStandBand) + 1.6F;
            return view;
        };
        const auto lanternOf = [&catalogue, lantern](const std::vector<render3d::StaticInstance>& things) {
            const render3d::StaticInstance* found = nullptr;
            const int index = catalogue.pieceIndex(render3d::PieceRole::Item, lantern->variant);
            for (const render3d::StaticInstance& t : things) {
                if (static_cast<int>(t.piece) == index &&
                    std::abs(t.position.x - (static_cast<float>(kStandX) + 0.5F)) < 0.3F &&
                    std::abs(t.position.z - (static_cast<float>(kStandY) + 0.5F)) < 0.3F) {
                    found = &t;
                }
            }
            return found;
        };
        const int flameIndex = catalogue.pieceIndex(render3d::PieceRole::Flame);
        REQUIRE(flameIndex >= 0);

        Session night(gullAt(22, kStandX, kStandY + 2, kStandBand, 0));
        const granadad::render::Camera nightView = viewFrom(night);
        const std::vector<render3d::StaticInstance> halos =
            render3d::groundItemHalos(night, catalogue, nightView);
        REQUIRE(halos.size() == 1U);
        const render3d::StaticInstance& halo = halos.front();
        CHECK(halo.role == static_cast<std::uint8_t>(render3d::PieceRole::Flame));
        CHECK(static_cast<int>(halo.piece) == flameIndex);
        CHECK(halo.mode == render3d::kDrawHalo);
        // The hung lanterns' own night alpha: the knob's 210, near whole.
        INFO("halo alpha at 22:00 ", static_cast<int>(halo.tint.a));
        CHECK(halo.tint.a >= 150);
        // Its centre on the flame in the glass, not on the ring over it:
        // the quad's corner is half a width and half a height off.
        const render3d::PieceSpec* flame = catalogue.piece(render3d::PieceRole::Flame);
        REQUIRE(flame != nullptr);
        const float glassMid = granadad::render::bandSurface(kStandBand) + lantern->lift +
                               0.5F * (lantern->glassBandLo + lantern->glassBandHi) * lantern->scale;
        const float h = flame->height * halo.scale.y;
        CHECK(std::abs(halo.position.y + 0.5F * h * std::cos(halo.pitch) - flame->lift - glassMid) <= 0.05F);
        // The body: glass hot, metal capped under it.
        const std::vector<render3d::StaticInstance> things =
            render3d::groundItemInstances(night, catalogue, nightView);
        const render3d::StaticInstance* lit = lanternOf(things);
        REQUIRE(lit != nullptr);
        CHECK(lit->pane.r == 255);
        CHECK(lit->pane.g >= 230);
        CHECK(static_cast<int>(lit->tint.r) <= static_cast<int>(lantern->tint.r) / 2 + 1);
        CHECK(static_cast<int>(lit->tint.r) < static_cast<int>(lit->pane.r));

        // By day: a trace of a halo (the hour's own share), dark glass, and
        // the metal at its full catalogue tint, as the hung ones by day.
        Session day(gullAt(14, kStandX, kStandY + 2, kStandBand, 0));
        const granadad::render::Camera dayView = viewFrom(day);
        const std::vector<render3d::StaticInstance> dayHalos = render3d::groundItemHalos(day, catalogue, dayView);
        REQUIRE(dayHalos.size() == 1U);
        INFO("halo alpha at 14:00 ", static_cast<int>(dayHalos.front().tint.a), " against ",
             static_cast<int>(halo.tint.a), " at 22:00");
        CHECK(static_cast<int>(dayHalos.front().tint.a) * 3 <= static_cast<int>(halo.tint.a));
        const std::vector<render3d::StaticInstance> dayThings =
            render3d::groundItemInstances(day, catalogue, dayView);
        const render3d::StaticInstance* cold = lanternOf(dayThings);
        REQUIRE(cold != nullptr);
        CHECK(cold->pane.r < 100);
        CHECK(cold->tint.r == lantern->tint.r);

        // No catalogue, no halo.
        const render3d::StaticCatalogue bare = render3d::StaticCatalogue::fromJson("{}");
        CHECK(render3d::groundItemHalos(night, bare, nightView).empty());
    }
}

TEST_CASE("the four strongboxes stand on open boards against their beds, never inside them") {
    // THE 2026-10-07 AUDITOR asked where the four boxes actually stand. The
    // sim's box IS the bed cell -- a solid CLOTH block the room reaches
    // across from the stand tile (gull::roomAtStand) -- and the chunk mesh
    // draws that cell a storey tall, so a box stood on it was inside it.
    // Each stands on its stand tile's boards now, its back against the
    // bed's face, its front short of the tile's centre, where a body stands
    // to pick it.
    namespace render3d = granadad::render3d;
    const render3d::StaticCatalogue catalogue =
        render3d::StaticCatalogue::load(render3d::staticCataloguePath(content::contentDir()));
    REQUIRE_FALSE(catalogue.empty());
    const render3d::PieceSpec* box = catalogue.itemPiece("strongbox");
    REQUIRE(box != nullptr);
    const int boxIndex = catalogue.pieceIndex(render3d::PieceRole::Item, box->variant);
    REQUIRE(boxIndex >= 0);
    const std::filesystem::path statics = content::contentDir() / "art" / "lot-3d" / "static";
    float lo[3] = {0.0F, 0.0F, 0.0F};
    float hi[3] = {0.0F, 0.0F, 0.0F};
    const bool measured = gltfBounds(statics / box->file, lo, hi);
    if (std::filesystem::is_directory(statics)) {
        REQUIRE(measured);
    } else {
        MESSAGE("box faces unmeasured: no licensed static tree at " << statics.string());
    }

    Session session(gullAt(5, sim::gull::kRooms[0].standX, sim::gull::kRooms[0].standY, sim::gull::kUpperBand));
    // The eye in the middle of the upper floor, every box well inside reach.
    granadad::render::Camera view = session.camera();
    view.x = 152.5F;
    view.y = 72.5F;
    const std::vector<render3d::StaticInstance> things = render3d::groundItemInstances(session, catalogue, view);
    const float boards = granadad::render::bandSurface(sim::gull::kUpperBand);
    for (std::int32_t room = 0; room < sim::gull::kRoomCount; ++room) {
        CAPTURE(room);
        const sim::gull::GuestRoom& guest = sim::gull::kRooms[room];
        const std::int32_t ax = guest.bedX - guest.standX;
        REQUIRE(guest.bedY == guest.standY);
        REQUIRE((ax == 1 || ax == -1));
        // The bed is the solid block; the stand tile is open boards.
        CHECK_FALSE(session.tiles().standable(guest.bedX, guest.bedY, sim::gull::kUpperBand));
        REQUIRE(session.tiles().standable(guest.standX, guest.standY, sim::gull::kUpperBand));
        const render3d::StaticInstance* at = nullptr;
        for (const render3d::StaticInstance& thing : things) {
            if (static_cast<int>(thing.piece) == boxIndex &&
                static_cast<std::int32_t>(std::floor(thing.position.x)) == guest.standX &&
                static_cast<std::int32_t>(std::floor(thing.position.z)) == guest.standY) {
                at = &thing;
            }
        }
        REQUIRE(at != nullptr);
        CHECK(std::abs(at->position.y - (boards + box->lift)) < 1.0e-4F);
        if (!measured) {
            continue;
        }
        // The box as drawn: the mesh's bounds through the instance's scale
        // and turn (a clockwise yaw takes local +X to (cos, sin) and +Z to
        // (-sin, cos) in scene XZ), at its position.
        const float c = std::cos(at->yaw);
        const float s = std::sin(at->yaw);
        float minX = std::numeric_limits<float>::infinity();
        float maxX = -minX;
        for (int corner = 0; corner < 4; ++corner) {
            const float x = ((corner & 1) != 0 ? hi[0] : lo[0]) * at->scale.x;
            const float z = ((corner & 2) != 0 ? hi[2] : lo[2]) * at->scale.z;
            const float wx = at->position.x + x * c - z * s;
            minX = std::min(minX, wx);
            maxX = std::max(maxX, wx);
        }
        // The bed's face is the line between the two cells; the stand
        // tile's centre is where a body stands to pick the box.
        const float face = static_cast<float>(ax < 0 ? guest.standX : guest.standX + 1);
        const float centre = static_cast<float>(guest.standX) + 0.5F;
        const float gap = ax < 0 ? minX - face : face - maxX;
        const float clear = ax < 0 ? centre - maxX : minX - centre;
        INFO("box x ", minX, " .. ", maxX, ", the bed's face at ", face, ": ", gap, " m off it, ", clear,
             " m short of the stand's centre");
        CHECK(gap >= -0.005F);
        CHECK(gap <= 0.02F);
        CHECK(clear >= 0.0F);
        // Its foot on the boards, to a centimetre.
        CHECK(std::abs(at->position.y + lo[1] * at->scale.y - boards) <= 0.01F);
    }
}

// ---------------------------------------------------------------------------
// PHASE 8 -- THE PACK: the Character tile's inventory view and its detail pane
// ---------------------------------------------------------------------------

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/menu_view.hpp"

namespace {

/// A session at the Gull's bar with a known kit: a worn knife and coat, two
/// ropes, three loaves and an ale, the hand and the back filled.
Session packSession() {
    Session session(gullAt(14, sim::gull::kBartenderX, sim::gull::kBarY - 1, sim::gull::kGroundBand));
    sim::Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("knife"));
    REQUIRE(tavern.giveItem("coat"));
    REQUIRE(tavern.giveItem("rope", 2));
    REQUIRE(tavern.giveItem("bread", 3));
    REQUIRE(tavern.giveItem("ale"));
    REQUIRE(tavern.wearItem(tavern.items().indexOf("knife")).result == sim::ServiceResult::Served);
    REQUIRE(tavern.wearItem(tavern.items().indexOf("coat")).result == sim::ServiceResult::Served);
    session.toggleCharacter();
    return session;
}

[[nodiscard]] int rowIndexOf(const std::vector<std::string>& rows, const std::string& prefix) {
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].rfind(prefix, 0) == 0) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

}  // namespace

TEST_CASE("the pack is WORN then CARRIED, grouped by what a thing is, the worn unit not counted twice") {
    Session session = packSession();
    CHECK_FALSE(session.characterPack());
    session.toggleCharacterPack();
    REQUIRE(session.characterPack());
    const std::vector<Session::PackRow> rows = session.packRows();
    const std::vector<std::string> labels = session.characterRows();
    REQUIRE(rows.size() == labels.size());
    // The first row is the WORN header, the cursor starts on the first thing.
    CHECK(rows.front().kind == Session::PackRow::Kind::Header);
    CHECK(labels.front() == "WORN");
    CHECK(session.dialogueView().cursor == 1);
    // PHASE 9: the seven slots, always, in the screen's order -- the hand,
    // the other hand, head, body, the hands, feet, the belt -- the worn
    // thing by name and a bare slot as "-".
    const int hand = rowIndexOf(labels, "HAND ");
    const int head = rowIndexOf(labels, "HEAD");
    const int back = rowIndexOf(labels, "BODY");
    REQUIRE(hand == 1);
    REQUIRE(head > hand);
    REQUIRE(back > head);
    CHECK(labels[static_cast<std::size_t>(hand)].find("KNIFE 11-13 EDGE") != std::string::npos);
    CHECK(labels[static_cast<std::size_t>(back)].find("COAT  DR 2") != std::string::npos);
    // The headings are not rows to choose: the view says which they are.
    const DialogueViewState view = session.characterPanelView();
    // WORN, the row of air, CARRIED, CONSUMABLES, GEAR.
    CHECK(view.headerRows.size() == 5);
    CHECK(std::find(view.headerRows.begin(), view.headerRows.end(), 0) != view.headerRows.end());
    CHECK(labels[static_cast<std::size_t>(head)] == "HEAD      -");
    // CARRIED, then each group that has something, in the enum's order. The
    // knife and the coat are worn, so neither is listed again.
    const int carried = rowIndexOf(labels, "CARRIED");
    const int consumables = rowIndexOf(labels, "CONSUMABLES");
    const int gear = rowIndexOf(labels, "GEAR");
    // PHASE 9 ROUND 3: a blank heading between the sections -- air, never a
    // row the cursor rests on -- so CARRIED is one further down.
    REQUIRE(carried == 2 + static_cast<int>(std::size(sim::kSlotScreenOrder)));
    CHECK(labels[static_cast<std::size_t>(carried - 1)].empty());
    CHECK(rows[static_cast<std::size_t>(carried - 1)].kind == Session::PackRow::Kind::Header);
    REQUIRE(consumables > carried);
    REQUIRE(gear > consumables);
    CHECK(rowIndexOf(labels, "WEAPONS") < 0);
    CHECK(rowIndexOf(labels, "ARMOUR") < 0);
    CHECK(rowIndexOf(labels, "KNIFE ") < 0);
    CHECK(rowIndexOf(labels, "COAT ") < 0);
    // Registry order inside a group: bread, then ale, as the raws list them.
    const int bread = rowIndexOf(labels, "BREAD x3");
    const int ale = rowIndexOf(labels, "ALE");
    CHECK(bread > consumables);
    CHECK(ale > bread);
    CHECK(rowIndexOf(labels, "ROPE x2") > gear);
    // A stack is one row with its count and its total weight.
    CHECK(labels[static_cast<std::size_t>(bread)].find(" 30D") != std::string::npos);
    // The sheet is untouched by all this.
    session.toggleCharacterPack();
    CHECK_FALSE(session.characterPack());
    CHECK(rowIndexOf(session.characterRows(), "BREAD x3") < 0);
    CHECK(rowIndexOf(session.characterRows(), "3 BREAD") > 0);
}

TEST_CASE("the pack's cursor steps over a header and never rests on one") {
    Session session = packSession();
    session.toggleCharacterPack();
    const std::vector<Session::PackRow> rows = session.packRows();
    const auto onHeader = [&]() {
        const int at = session.dialogueView().cursor;
        return rows[static_cast<std::size_t>(at)].kind == Session::PackRow::Kind::Header;
    };
    for (int step = 0; step < 40; ++step) {
        session.moveTopicCursor(1);
        CHECK_FALSE(onHeader());
    }
    for (int step = 0; step < 40; ++step) {
        session.moveTopicCursor(-1);
        CHECK_FALSE(onHeader());
    }
    // A page turn lands off a header too.
    for (int step = 0; step < 6; ++step) {
        session.nextTopicPage();
        CHECK_FALSE(onHeader());
    }
}

TEST_CASE("the detail pane is the sim's inspect record: the numbers, THEIRS, and the keys on the foot") {
    Session session = packSession();
    // Closed on the sheet.
    CHECK_FALSE(session.inspectPaneView().open);
    session.toggleCharacterPack();
    // On the hand's row: the knife, worn.
    InspectPane pane = session.inspectPaneView();
    REQUIRE(pane.open);
    CHECK(pane.title == "KNIFE");
    CHECK(pane.kind.find("WEAPONS") == 0);
    CHECK(pane.kind.find("IN HAND") != std::string::npos);
    CHECK(pane.alert.empty());
    const auto fact = [&pane](const std::string& label) -> std::string {
        for (const InspectFact& f : pane.facts) {
            if (f.label == label) {
                return f.value;
            }
        }
        return "";
    };
    CHECK(fact("WEIGHT") == "8 DRAMS");
    CHECK(fact("WORTH") == "4 C");
    CHECK(fact("DAMAGE") == "11-13 EDGE");
    REQUIRE(pane.verbs.size() == 3);
    CHECK(pane.verbs.front().label == "BARE");
    CHECK(pane.verbs.back().label == "DROP");
    // A worn row compares with nothing: it IS what is worn.
    CHECK(pane.compare.empty());
    // A bare slot says what it is for and has no verbs: the other hand,
    // then the head (PHASE 9's screen order).
    session.moveTopicCursor(1);
    pane = session.inspectPaneView();
    CHECK(pane.title == "IN THE OTHER HAND");
    CHECK(pane.verbs.empty());
    CHECK(pane.prose.find("NOTHING WORN") == 0);
    session.moveTopicCursor(1);
    pane = session.inspectPaneView();
    CHECK(pane.title == "ON THE HEAD");
    CHECK(pane.verbs.empty());
    CHECK(pane.prose.find("NOTHING WORN") == 0);
    // Down to the coat: DR, no damage.
    session.moveTopicCursor(1);
    pane = session.inspectPaneView();
    CHECK(pane.title == "COAT");
    CHECK(fact("ARMOUR") == "TURNS 2 A BLOW");
    CHECK(fact("DAMAGE").empty());
    // A stack: the count, the weight of one and of all, the use and its verb.
    int guard = 0;
    while (session.inspectPaneView().title != "BREAD" && guard++ < 40) {
        session.moveTopicCursor(1);
    }
    pane = session.inspectPaneView();
    REQUIRE(pane.title == "BREAD");
    CHECK(pane.kind == "CONSUMABLES");
    CHECK(fact("CARRIED") == "x3");
    CHECK(fact("WEIGHT") == "10 DRAMS  (30 FOR 3)");
    CHECK(fact("EFFECT") == "MENDS 12");
    CHECK(pane.prose.find("DOCK LOAF") != std::string::npos);
    REQUIRE(pane.verbs.size() == 2);
    CHECK(pane.verbs.front().label == "EAT");
}

TEST_CASE("ENTER on a consumable uses it, ENTER on a coat bares it, X drops one, and the cursor stays on a row") {
    Session session = packSession();
    session.toggleCharacterPack();
    sim::Tavern& tavern = session.tavern();
    const std::int32_t bread = tavern.items().indexOf("bread");
    int guard = 0;
    while (session.inspectPaneView().title != "BREAD" && guard++ < 40) {
        session.moveTopicCursor(1);
    }
    REQUIRE(session.inspectPaneView().title == "BREAD");
    tavern.setPlayerHealth(40, 100);
    session.chooseTopic(0);
    CHECK(tavern.playerHp() == 52);
    CHECK(tavern.kit().count(bread) == 2);
    CHECK(session.lastMessage() == "ATE - BREAD. MENDS 12.");
    // On a whole body the loaf is kept and the line says why.
    tavern.setPlayerHealth(100, 100);
    session.chooseTopic(0);
    CHECK(tavern.kit().count(bread) == 2);
    CHECK(session.lastMessage() == "YOU ARE WELL ALREADY.");
    // X drops one of the stack at the feet.
    const std::size_t ground = tavern.groundItems().size();
    session.dropHighlightedKitRow();
    CHECK(tavern.kit().count(bread) == 1);
    CHECK(tavern.groundItems().size() >= ground);
    // The last loaf: used, the row is gone, the cursor is on a row that exists.
    tavern.setPlayerHealth(10, 100);
    session.chooseTopic(0);
    CHECK(tavern.kit().count(bread) == 0);
    const std::vector<Session::PackRow> rows = session.packRows();
    const int at = session.dialogueView().cursor;
    REQUIRE(at >= 0);
    REQUIRE(static_cast<std::size_t>(at) < rows.size());
    CHECK(rows[static_cast<std::size_t>(at)].kind != Session::PackRow::Kind::Header);
    // The coat: the BODY row, three under the hand (PHASE 9: HAND, OFF-HAND,
    // HEAD, BODY), ENTER bares it.
    session.toggleCharacterPack();
    session.toggleCharacterPack();
    session.moveTopicCursor(3);
    REQUIRE(session.inspectPaneView().title == "COAT");
    session.chooseTopic(0);
    CHECK_FALSE(tavern.kit().isWorn(tavern.items().indexOf("coat")));
    // It is carried now, under ARMOUR, and no longer a worn row.
    CHECK(rowIndexOf(session.characterRows(), "ARMOUR") > 0);
    CHECK(rowIndexOf(session.characterRows(), "BODY      -") >= 0);
}

TEST_CASE("a lifted thing is THEIRS in the list and on the detail pane, and a dropped one is not") {
    // The Gull's own ale on the table at (153,70), taken from the tile north of it.
    Session session(gullAt(14, 153, 69, sim::gull::kGroundBand, 180));
    sim::Tavern& tavern = session.tavern();
    session.stepMany(sim::MoveInput{}, sim::kStepsPerSecond);
    const std::int32_t ale = tavern.items().indexOf("ale");
    std::int32_t at = -1;
    for (std::size_t i = 0; i < tavern.groundItems().size(); ++i) {
        if (tavern.groundItems()[i].item == ale) {
            at = static_cast<std::int32_t>(i);
        }
    }
    REQUIRE(at >= 0);
    REQUIRE(tavern.takeGroundItem(at).result == sim::ServiceResult::Served);
    REQUIRE(tavern.kit().stolen(ale) == 1);
    session.toggleCharacter();
    session.toggleCharacterPack();
    const std::vector<std::string> labels = session.characterRows();
    const int row = rowIndexOf(labels, "ALE");
    REQUIRE(row > 0);
    CHECK(labels[static_cast<std::size_t>(row)].find("THEIRS") != std::string::npos);
    int guard = 0;
    while (session.inspectPaneView().title != "ALE" && guard++ < 40) {
        session.moveTopicCursor(1);
    }
    InspectPane pane = session.inspectPaneView();
    REQUIRE(pane.title == "ALE");
    CHECK(pane.alert == "THEIRS - LIFTED OFF SOMEBODY");
    // Put down, it is on the floor and out of the pack.
    session.dropHighlightedKitRow();
    CHECK(tavern.kit().count(ale) == 0);
    CHECK(rowIndexOf(session.characterRows(), "ALE") < 0);
}

TEST_CASE("the detail pane takes the chart's and the letters' room, and only while the pack is read") {
    const MenuTileLayout layout = menuTileLayout(960, 540);
    REQUIRE(layout.usable);
    // One pane from the chart's left edge to the letters' right edge.
    CHECK(layout.inspect.x == layout.map.x);
    CHECK(layout.inspect.right() == layout.letters.right());
    CHECK(layout.inspect.y == layout.map.y);
    CHECK(layout.inspect.h == layout.map.h);
    auto shot = [&](bool inspecting) {
        Session session = packSession();
        session.toggleCharacterPack();
        MenuTileState tiles;
        tiles.open = true;
        tiles.character = session.characterPanelView();
        tiles.inspect = session.inspectPaneView();
        tiles.inspect.open = inspecting;
        tiles.map = session.mapPanelView();
        tiles.letters = session.lettersPanelView();
        tiles.journal = session.journalPanelView();
        tiles.focus = kMenuFocusCharacter;
        Framebuffer frame(960, 540);
        drawMenuTiles(frame, tiles);
        std::uint64_t paneSum = 0;
        for (int y = layout.inspect.y; y < layout.inspect.bottom(); ++y) {
            for (int x = layout.inspect.x; x < layout.inspect.right(); ++x) {
                paneSum = paneSum * 1099511628211ULL + frame.pixels()[frame.index(x, y)];
            }
        }
        // A click in the pane is on neither the chart nor the letters.
        const MenuTileHit hit = menuTileHitAtPixel(tiles, 960, 540, layout.map.x + 4, layout.map.y + 40);
        return std::pair<std::uint64_t, int>{paneSum, hit.tile};
    };
    const auto withPane = shot(true);
    const auto without = shot(false);
    CHECK(withPane.first != without.first);
    CHECK(withPane.second == -1);
    CHECK(without.second == kMenuFocusMap);
}

TEST_CASE("the catalogue's _more page is laid over it: what it names is what the pieces and materials read") {
    // content/ only gets new files, so docks-pieces.json is as it shipped and
    // the retunes since (the setts, the fill, the oarlocks, the plaster) sit in
    // docks-pieces_more.json, laid over it as a merge patch at load.
    namespace render3d = granadad::render3d;
    const std::filesystem::path page =
        content::contentDir() / "raws" / "world3d" / "docks-pieces_more.json";
    std::ifstream in(page, std::ios::binary);
    REQUIRE(in);
    const nlohmann::json more = nlohmann::json::parse(in, nullptr, false);
    REQUIRE(more.is_object());
    const render3d::StaticCatalogue shipped =
        render3d::StaticCatalogue::load(render3d::staticCataloguePath(content::contentDir()));
    REQUIRE(shipped.error().empty());
    const auto tint = [](const nlohmann::json& rgb, render3d::Rgba8 got) {
        return got.r == rgb[0].get<int>() && got.g == rgb[1].get<int>() && got.b == rgb[2].get<int>();
    };
    std::int32_t checked = 0;
    for (const auto& [name, row] : more["pieces"].items()) {
        INFO("piece: ", name);
        const render3d::PieceSpec* spec = shipped.piece(render3d::pieceRoleFromName(name));
        REQUIRE(spec != nullptr);
        if (row.contains("minBlock")) {
            CHECK(spec->minBlock == row["minBlock"].get<int>());
        }
        if (row.contains("maxBlock")) {
            CHECK(spec->maxBlock == row["maxBlock"].get<int>());
        }
        if (row.contains("lift")) {
            CHECK(spec->lift == row["lift"].get<float>());
        }
        if (row.contains("trimBand")) {
            CHECK(spec->trimBandLo == row["trimBand"][0].get<float>());
            CHECK(spec->trimBandHi == row["trimBand"][1].get<float>());
            CHECK(spec->trimV1 == row["trimUv"][3].get<float>());
        }
        ++checked;
    }
    for (const auto& [name, row] : more["materials"].items()) {
        INFO("material: ", name);
        const render3d::MaterialRule* rule = shipped.materialByName(name);
        REQUIRE(rule != nullptr);
        if (row.contains("insideTint")) {
            CHECK(tint(row["insideTint"], rule->insideTint));
        }
        if (row.contains("fillTint")) {
            CHECK(tint(row["fillTint"], rule->fillTint));
        }
        ++checked;
    }
    CHECK(checked > 0);
    // and what it doesn't name is as the catalogue had it
    REQUIRE(shipped.materialByName("brick") != nullptr);
    CHECK(shipped.materialByName("brick")->topTint.r == 132);
}

TEST_CASE("an item table's extra file adds rows AFTER the first table's, so no existing variant moves") {
    namespace render3d = granadad::render3d;
    const std::string main = R"({"items": {
        "knife": {"pack": "P", "file": "knife.gltf"},
        "rope":  {"pack": "P", "file": "rope.gltf"}}})";
    const std::string extra = R"({"items": {
        "ale":   {"pack": "P", "file": "ale.gltf"},
        "rope":  {"pack": "P", "file": "again.gltf"},
        "bread": {"pack": "P", "file": "bread.gltf"}}})";
    const render3d::StaticCatalogue alone = render3d::StaticCatalogue::fromJson(main);
    const render3d::StaticCatalogue both = render3d::StaticCatalogue::fromJson(main, extra);
    REQUIRE(alone.itemPiece("knife") != nullptr);
    REQUIRE(both.itemPiece("knife") != nullptr);
    // The first table's rows keep their variants, whatever the extra file's
    // ids sort to (ale would sort first).
    CHECK(both.itemPiece("knife")->variant == alone.itemPiece("knife")->variant);
    CHECK(both.itemPiece("rope")->variant == alone.itemPiece("rope")->variant);
    // A repeated id is refused, not overwritten.
    CHECK(both.itemPiece("rope")->file == "P/rope.gltf");
    REQUIRE(both.itemPiece("ale") != nullptr);
    REQUIRE(both.itemPiece("bread") != nullptr);
    CHECK(both.itemPiece("ale")->variant > both.itemPiece("rope")->variant);
    CHECK(both.itemPiece("bread")->variant > both.itemPiece("ale")->variant);
    CHECK(both.itemIds().size() == 4);
    // And the shipped catalogue dresses every consumable the raws add.
    const render3d::StaticCatalogue shipped =
        render3d::StaticCatalogue::load(render3d::staticCataloguePath(content::contentDir()));
    for (const char* id : {"bread", "ale", "bandage"}) {
        INFO("consumable: ", id);
        CHECK(shipped.itemPiece(id) != nullptr);
    }
}

// ---------------------------------------------------------------------------
// PHASE 9 -- WEAPONS AND EQUIPMENT: the seven slot rows and the comparison
// ---------------------------------------------------------------------------

namespace {

/// A session at the Gull's bar with an empty Kit, the pack open.
Session gearSession() {
    Session session(gullAt(14, sim::gull::kBartenderX, sim::gull::kBarY - 1, sim::gull::kGroundBand));
    session.toggleCharacter();
    session.toggleCharacterPack();
    return session;
}

/// Walks the pack's cursor down (with the arrows' own wrap) onto the first
/// row whose label starts with `prefix`.
[[nodiscard]] bool cursorOnPackRow(Session& session, const std::string& prefix) {
    for (int guard = 0; guard < 64; ++guard) {
        const std::vector<std::string> rows = session.characterRows();
        const int at = session.dialogueView().cursor;
        if (at >= 0 && static_cast<std::size_t>(at) < rows.size() &&
            rows[static_cast<std::size_t>(at)].rfind(prefix, 0) == 0) {
            return true;
        }
        session.moveTopicCursor(1);
    }
    return false;
}

/// The first row the raws hold for a slot (a two-hander when asked, for the
/// hand), skipping `notId`. Read off the registry so the case holds whatever
/// numbers the gear file authors.
[[nodiscard]] const sim::ItemDef* firstRowFor(const sim::ItemRegistry& items, sim::ItemSlot slot,
                                              bool twoHanded = false,
                                              std::string_view notId = {}) {
    for (const sim::ItemDef& def : items.items()) {
        if (def.slot != slot || def.fixed || def.id == notId) {
            continue;
        }
        if (slot == sim::ItemSlot::Hand && (def.grip == sim::WeaponGrip::TwoHanded) != twoHanded) {
            continue;
        }
        return &def;
    }
    return nullptr;
}

[[nodiscard]] std::string spanText(std::int32_t lo, std::int32_t hi) {
    return std::to_string(lo) + "-" + std::to_string(hi);
}


}  // namespace

TEST_CASE("PHASE 9: the pack's WORN block is the seven slots in the screen's order, a dash on a bare one, fists in a bare hand") {
    Session session = gearSession();
    const std::vector<Session::PackRow> rows = session.packRows();
    const std::vector<std::string> labels = session.characterRows();
    REQUIRE(rows.size() == labels.size());
    REQUIRE(rows.size() > std::size(sim::kSlotScreenOrder) + 1);
    CHECK(labels[0] == "WORN");
    // Row 1 onward: HAND, OFF-HAND, HEAD, BODY, HANDS, FEET, TRINKET, every
    // one a slot row even with nothing on it, then CARRIED.
    for (std::size_t i = 0; i < std::size(sim::kSlotScreenOrder); ++i) {
        const Session::PackRow& row = rows[1 + i];
        INFO("row ", 1 + i, ": ", labels[1 + i]);
        CHECK(row.kind == Session::PackRow::Kind::Slot);
        CHECK(row.slot == sim::kSlotScreenOrder[i]);
        CHECK(labels[1 + i].rfind(std::string(sim::itemSlotShortWord(row.slot)) + " ", 0) == 0);
    }
    CHECK(labels[1] == "HAND      FISTS 3-5 IMPACT");
    CHECK(labels[2] == "OFF-HAND  -");
    CHECK(labels[3] == "HEAD      -");
    CHECK(labels[4] == "BODY      -");
    CHECK(labels[5] == "HANDS     -");
    CHECK(labels[6] == "FEET      -");
    CHECK(labels[7] == "TRINKET   -");
    CHECK(labels[8].empty());
    CHECK(labels[9] == "CARRIED");
    // The sheet prints the same seven strings, in the same order.
    session.toggleCharacterPack();
    const std::vector<std::string> sheet = session.characterRows();
    const int hand = rowIndexOf(sheet, "HAND ");
    REQUIRE(hand > 0);
    const std::size_t first = static_cast<std::size_t>(hand);
    for (std::size_t i = 0; i < std::size(sim::kSlotScreenOrder); ++i) {
        CHECK(sheet[first + i] == labels[1 + i]);
    }
    // And the row after the block is LOAD, the carried rows after that:
    // the tile's verbs count from there (characterKitOffset), off the rows.
    CHECK(sheet[first + std::size(sim::kSlotScreenOrder)].rfind("LOAD  ", 0) == 0);
    CHECK(session.characterKitOffset() == first + std::size(sim::kSlotScreenOrder) + 1);
}

TEST_CASE("PHASE 9: a shield and gloves are worn rows of their own, and every bare slot's pane says what it is for") {
    Session session = gearSession();
    sim::Tavern& tavern = session.tavern();
    const sim::ItemDef* shield = firstRowFor(tavern.items(), sim::ItemSlot::OffHand);
    const sim::ItemDef* gloves = firstRowFor(tavern.items(), sim::ItemSlot::Hands);
    REQUIRE(shield != nullptr);
    REQUIRE(gloves != nullptr);
    CHECK(shield->grip == sim::WeaponGrip::Shield);
    // Bare: the other hand's pane, with no verbs (nothing to press).
    REQUIRE(cursorOnPackRow(session, "OFF-HAND"));
    InspectPane pane = session.inspectPaneView();
    CHECK(pane.title == "IN THE OTHER HAND");
    CHECK(pane.kind == "NOTHING WORN");
    CHECK(pane.verbs.empty());
    REQUIRE(cursorOnPackRow(session, "HANDS "));
    CHECK(session.inspectPaneView().title == "ON THE HANDS");
    // Worn, each sits in its own row with its DR, and a shield is HELD.
    REQUIRE(tavern.giveItem(shield->id));
    REQUIRE(tavern.giveItem(gloves->id));
    REQUIRE(tavern.wearItem(tavern.items().indexOf(shield->id)).result == sim::ServiceResult::Served);
    REQUIRE(tavern.wearItem(tavern.items().indexOf(gloves->id)).result == sim::ServiceResult::Served);
    const auto wornLine = [](const std::string& word, const sim::ItemDef& def) {
        std::string line = word;
        line.append(10 - line.size(), ' ');
        line += def.name;
        if (def.dr > 0) {
            line += "  DR " + std::to_string(def.dr);
        }
        return line;
    };
    const std::vector<std::string> labels = session.characterRows();
    CHECK(labels[2] == wornLine("OFF-HAND", *shield));
    CHECK(labels[5] == wornLine("HANDS", *gloves));
    REQUIRE(cursorOnPackRow(session, "OFF-HAND"));
    pane = session.inspectPaneView();
    CHECK(pane.title == shield->name);
    CHECK(pane.kind == "ARMOUR  IN THE OTHER HAND");
    REQUIRE_FALSE(pane.verbs.empty());
    CHECK(pane.verbs.front().label == "BARE");
    // Both count toward what is worn: every slot but the hand turns a blow.
    CHECK(tavern.wornDr() == shield->dr + gloves->dr);
    // The sheet marks the shield HELD and the gloves WORN.
    session.toggleCharacterPack();
    bool held = false;
    bool gloved = false;
    for (const std::string& row : session.characterRows()) {
        if (row.rfind(shield->name + " ", 0) == 0 && row.find("  HELD") != std::string::npos) {
            held = true;
        }
        if (row.rfind(gloves->name + " ", 0) == 0 && row.find("  WORN") != std::string::npos) {
            gloved = true;
        }
    }
    CHECK(held);
    CHECK(gloved);
}

TEST_CASE("PHASE 9: the comparison block is the sim's numbers, only what changes, the thing named before what happens to it") {
    // The items.json rows: their numbers are pinned elsewhere (the coat's DR
    // 2, the hood's 1, the cudgel's 7-9, the knife's 11-13).
    Session session = gearSession();
    sim::Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("coat"));
    REQUIRE(tavern.giveItem("hood"));
    REQUIRE(tavern.giveItem("cudgel"));
    REQUIRE(tavern.giveItem("knife"));
    REQUIRE(tavern.wearItem(tavern.items().indexOf("coat")).result == sim::ServiceResult::Served);
    REQUIRE(tavern.wearItem(tavern.items().indexOf("cudgel")).result == sim::ServiceResult::Served);
    // A piece for a bare slot: the DR it adds, nothing taken off.
    REQUIRE(cursorOnPackRow(session, "HOOD "));
    InspectPane pane = session.inspectPaneView();
    REQUIRE(pane.title == "HOOD");
    // PHASE 9 ROUND 5: no weight line -- worn and carried weigh the same.
    CHECK(pane.compare == std::vector<std::string>{"DR 2 -> 3"});
    CHECK(pane.compareTone == std::vector<InspectPane::Tone>{InspectPane::Tone::Better});
    // A one-hander for a one-hander: no DR line (a blade turns nothing, so
    // the body's DR does not move), the span, then the cudgel named leaving
    // the hand. Reach and speed say nothing -- both are one-handed.
    REQUIRE(cursorOnPackRow(session, "KNIFE "));
    pane = session.inspectPaneView();
    REQUIRE(pane.title == "KNIFE");
    CHECK(pane.compare ==
          std::vector<std::string>{"DMG 7-9 -> 11-13", "PUTS DOWN THE CUDGEL"});
    CHECK(pane.compareTone == std::vector<InspectPane::Tone>{InspectPane::Tone::Better,
                                                             InspectPane::Tone::Worse});
    // A row already worn compares with nothing; a thing with no slot neither.
    REQUIRE(cursorOnPackRow(session, "HAND "));
    CHECK(session.inspectPaneView().compare.empty());
    REQUIRE(cursorOnPackRow(session, "PICKS "));
    CHECK(session.inspectPaneView().compare.empty());
    // A second head piece over the hood: the hood comes off, by name.
    const sim::ItemDef* cap = firstRowFor(tavern.items(), sim::ItemSlot::Head, false, "hood");
    REQUIRE(cap != nullptr);
    REQUIRE(tavern.wearItem(tavern.items().indexOf("hood")).result == sim::ServiceResult::Served);
    REQUIRE(tavern.giveItem(cap->id));
    REQUIRE(cursorOnPackRow(session, cap->name + " "));
    pane = session.inspectPaneView();
    REQUIRE(pane.title == cap->name);
    std::vector<std::string> capLines;
    if (cap->dr != 1) {
        capLines.push_back("DR 3 -> " + std::to_string(2 + cap->dr));
    }
    capLines.emplace_back("TAKES OFF THE HOOD");
    CHECK(pane.compare == capLines);
    CHECK(pane.compareTone.back() == InspectPane::Tone::Worse);
    // The press does what the line said.
    session.chooseTopic(0);
    CHECK(tavern.kit().isWorn(tavern.items().indexOf(cap->id)));
    CHECK_FALSE(tavern.kit().isWorn(tavern.items().indexOf("hood")));
    CHECK(tavern.wornDr() == 2 + cap->dr);
}

TEST_CASE("PHASE 9: a two-hander warns it takes the shield off, does, and a shield warns it takes the two-hander out of the hands") {
    Session session = gearSession();
    sim::Tavern& tavern = session.tavern();
    const sim::ItemDef* shield = firstRowFor(tavern.items(), sim::ItemSlot::OffHand);
    const sim::ItemDef* twoHander = firstRowFor(tavern.items(), sim::ItemSlot::Hand, true);
    REQUIRE(shield != nullptr);
    REQUIRE(twoHander != nullptr);
    REQUIRE(tavern.giveItem("knife"));
    REQUIRE(tavern.giveItem(shield->id));
    REQUIRE(tavern.giveItem(twoHander->id));
    REQUIRE(tavern.wearItem(tavern.items().indexOf("knife")).result == sim::ServiceResult::Served);
    REQUIRE(tavern.wearItem(tavern.items().indexOf(shield->id)).result == sim::ServiceResult::Served);
    // THE TWO-HANDER'S ROW, before the press: the shield's DR lost, the span,
    // a longer reach and a slower swing (gripTiming's own table), and both
    // hands' things named coming off.
    REQUIRE(sim::gripTiming(sim::WeaponGrip::TwoHanded).reachQ8 >
            sim::gripTiming(sim::WeaponGrip::OneHanded).reachQ8);
    REQUIRE(sim::gripTiming(sim::WeaponGrip::TwoHanded).recoverySteps >
            sim::gripTiming(sim::WeaponGrip::OneHanded).recoverySteps);
    REQUIRE(cursorOnPackRow(session, twoHander->name + " "));
    InspectPane pane = session.inspectPaneView();
    REQUIRE(pane.title == twoHander->name);
    REQUIRE(shield->dr > 0);
    // PHASE 9 ROUND 5: the guard loses the shield's share, said in the
    // guard's own kept percent at this body's level (sim::blockKeptPercent):
    // a raw arm keeps sixty, the shield's points come off it.
    const std::string keptWith =
        std::to_string(sim::blockKeptPercent(0, sim::shieldBlockPoints(*shield)));
    CHECK(pane.compare ==
          std::vector<std::string>{"DR " + std::to_string(shield->dr) + " -> 0",
                                   "DMG 11-13 -> " + spanText(twoHander->damageLo, twoHander->damageHi),
                                   "REACH LONGER", "SPEED SLOWER", "GUARD KEEPS " + keptWith + "% -> 60%",
                                   "PUTS DOWN THE KNIFE", "TAKES OFF THE " + shield->name});
    // The colour is the verdict: DR lost, the slower swing, the weaker guard
    // and both things coming off are worse; the longer reach is better.
    REQUIRE(pane.compareTone.size() == pane.compare.size());
    CHECK(pane.compareTone[0] == InspectPane::Tone::Worse);
    CHECK(pane.compareTone[2] == InspectPane::Tone::Better);
    CHECK(pane.compareTone[3] == InspectPane::Tone::Worse);
    CHECK(pane.compareTone[4] == InspectPane::Tone::Worse);
    CHECK(pane.compareTone[5] == InspectPane::Tone::Worse);
    CHECK(pane.compareTone[6] == InspectPane::Tone::Worse);
    bool twoHands = false;
    for (const InspectFact& fact : pane.facts) {
        twoHands = twoHands || (fact.label == "GRIP" && fact.value == "TWO-HANDED");
    }
    CHECK(twoHands);
    // ENTER: what it said. The shield is carried again, the other hand bare,
    // and the room's line names the shield coming off.
    session.chooseTopic(0);
    CHECK(tavern.kit().isWorn(tavern.items().indexOf(twoHander->id)));
    CHECK(tavern.kit().worn(sim::ItemSlot::OffHand) < 0);
    CHECK(tavern.kit().count(tavern.items().indexOf(shield->id)) == 1);
    CHECK(session.lastMessage().find(shield->name + " - OFF.") != std::string::npos);
    // The bare other hand says why it is bare.
    REQUIRE(cursorOnPackRow(session, "OFF-HAND"));
    CHECK(session.characterRows()[2] == "OFF-HAND  -");
    pane = session.inspectPaneView();
    CHECK(pane.prose == "BOTH HANDS ARE ON THE " + twoHander->name + ". A SHIELD TAKES IT OFF.");
    // THE SHIELD'S ROW now: its DR back, the two-hander out of the hands
    // (fists' 3-5), the reach shorter and the swing faster, and the
    // two-hander named coming off.
    REQUIRE(cursorOnPackRow(session, shield->name + " "));
    pane = session.inspectPaneView();
    REQUIRE(pane.title == shield->name);
    CHECK(pane.compare ==
          std::vector<std::string>{"DR 0 -> " + std::to_string(shield->dr),
                                   "DMG " + spanText(twoHander->damageLo, twoHander->damageHi) +
                                       " -> 3-5",
                                   "REACH SHORTER", "SPEED FASTER",
                                   "GUARD KEEPS 60% -> " + keptWith + "%",
                                   "PUTS DOWN THE " + twoHander->name});
    CHECK(pane.compareTone[0] == InspectPane::Tone::Better);
    CHECK(pane.compareTone[3] == InspectPane::Tone::Better);
    session.chooseTopic(0);
    CHECK(tavern.kit().isWorn(tavern.items().indexOf(shield->id)));
    CHECK(tavern.kit().worn(sim::ItemSlot::Hand) < 0);
    CHECK(tavern.playerWeapon() == sim::Weapon::Fists);
}

TEST_CASE("PHASE 9: the comparison block is drawn on the pane, over the foot") {
    Session session = gearSession();
    sim::Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("coat"));
    REQUIRE(tavern.giveItem("hood"));
    REQUIRE(tavern.wearItem(tavern.items().indexOf("coat")).result == sim::ServiceResult::Served);
    REQUIRE(cursorOnPackRow(session, "HOOD "));
    REQUIRE_FALSE(session.inspectPaneView().compare.empty());
    const MenuTileLayout layout = menuTileLayout(960, 540);
    REQUIRE(layout.usable);
    auto shot = [&](bool compare) {
        MenuTileState tiles;
        tiles.open = true;
        tiles.character = session.characterPanelView();
        tiles.inspect = session.inspectPaneView();
        if (!compare) {
            tiles.inspect.compare.clear();
        }
        tiles.map = session.mapPanelView();
        tiles.letters = session.lettersPanelView();
        tiles.journal = session.journalPanelView();
        tiles.focus = kMenuFocusCharacter;
        Framebuffer frame(960, 540);
        drawMenuTiles(frame, tiles);
        std::uint64_t paneSum = 0;
        for (int y = layout.inspect.y; y < layout.inspect.bottom(); ++y) {
            for (int x = layout.inspect.x; x < layout.inspect.right(); ++x) {
                paneSum = paneSum * 1099511628211ULL + frame.pixels()[frame.index(x, y)];
            }
        }
        return paneSum;
    };
    CHECK(shot(true) != shot(false));
}

TEST_CASE("PHASE 9: the pack's digits count only the rows a digit reaches -- HAND is 1, a heading takes none") {
    // A knife and a coat worn, the bread, the ale, the rope and the picks
    // carried: WORN, the seven slots, the row of air, CARRIED, CONSUMABLES,
    // BREAD, ALE, GEAR, ROPE, PICKS.
    Session session = packSession();
    session.toggleCharacterPack();
    const DialogueViewState view = session.characterPanelView();
    REQUIRE(view.topics.size() == 16);
    const MenuTilePage page =
        menuTilePageFor(view.topics, view.page, view.cursor, 40, view.headerRows);
    REQUIRE(page.rows.size() == view.topics.size());
    CHECK(page.rows[0].key.empty());   // WORN
    CHECK(page.rows[1].key == "1");    // HAND
    CHECK(page.rows[7].key == "7");    // TRINKET
    CHECK(page.rows[8].key.empty());   // the row of air
    CHECK(page.rows[8].label.empty());
    CHECK(page.rows[9].key.empty());   // CARRIED
    CHECK(page.rows[10].key.empty());  // CONSUMABLES
    CHECK(page.rows[11].key == "8");   // BREAD
    CHECK(page.rows[12].key == "9");   // ALE
    CHECK(page.rows[13].key.empty());  // GEAR
    CHECK(page.rows[14].key.empty());  // ROPE: the next nine
    // The key lands where its digit is printed.
    session.chooseVisibleTopic(8);
    CHECK(session.dialogueView().cursor == 12);
    CHECK(session.inspectPaneView().title == "ALE");
    session.chooseVisibleTopic(0);
    CHECK(session.dialogueView().cursor == 1);
    // The page key steps to the next nine reachable rows, which start at
    // the rope, and their digits start at 1 again.
    session.nextTopicPage();
    CHECK(session.dialogueView().cursor == 14);
    const DialogueViewState next = session.characterPanelView();
    const MenuTilePage second =
        menuTilePageFor(next.topics, next.page, next.cursor, 40, next.headerRows);
    CHECK(second.rows[14].key == "1");  // ROPE
    CHECK(second.rows[15].key == "2");  // PICKS
    CHECK(second.rows[1].key.empty());
}

TEST_CASE("PHASE 9 ROUND 4: the armourer's pitch's dressing stands clear of the piers crossing's lane") {
    // --threshold=piers walks (156,60) north to (156,57) and photographs the
    // finger piers from there (threshold_petition.cpp, kThresholds). Round 4
    // stood a crate stack on (156,57): the camera was inside it and the
    // frame lost the boats and the cranes to an untextured box. Nothing of
    // the set dressing comes within a tile and a fifth of that lane.
    namespace render3d = granadad::render3d;
    const render3d::StaticCatalogue catalogue =
        render3d::StaticCatalogue::load(render3d::staticCataloguePath(content::contentDir()));
    REQUIRE_FALSE(catalogue.dressing().empty());
    constexpr float kLaneX = 156.5F;
    constexpr float kLaneY0 = 56.5F;
    constexpr float kLaneY1 = 60.5F;
    for (const render3d::DressingPlacement& at : catalogue.dressing()) {
        INFO("dressing ", at.piece);
        CHECK(catalogue.itemPiece(at.piece) != nullptr);
        const float ny = std::clamp(at.y, kLaneY0, kLaneY1);
        const float dx = at.x - kLaneX;
        const float dy = at.y - ny;
        const float clear = std::sqrt(dx * dx + dy * dy);
        CHECK(clear >= 1.2F);
    }
}

TEST_CASE("PHASE 9 ROUND 5: the gear drawn procedurally on the ground is the span the crosshair aims at") {
    // Every weapon, shield, armour and clothing row on the ground draws the
    // shared procedural mesh (render3d's putGroundGear), not a catalogue
    // piece; its raws' drawnCm -- what Session::groundItemUnderReticle
    // measures -- is that mesh's own laid height, foot on the boards (or on
    // the pitch's trestle top, which both add: stand_surfaces.hpp).
    namespace render3d = granadad::render3d;
    const sim::ItemRegistry registry = sim::ItemRegistry::load(content::contentDir());
    REQUIRE(registry.loaded());
    std::size_t pinned = 0;
    for (const char* id : {"hatchet", "maul", "boarding_axe", "buckler", "round_shield", "wool_cap",
                           "iron_pot", "gambeson", "brigandine", "work_gloves", "gauntlets"}) {
        const sim::ItemDef* def = registry.find(id);
        REQUIRE(def != nullptr);
        REQUIRE(render3d::isProceduralGroundGear(*def));
        const render3d::MeshData mesh = render3d::groundGearMesh(*def, 1U);
        REQUIRE(mesh.positions.size() >= 3U);
        float lo = mesh.positions[1];
        float hi = lo;
        for (std::size_t i = 1; i < mesh.positions.size(); i += 3) {
            lo = std::min(lo, mesh.positions[i]);
            hi = std::max(hi, mesh.positions[i]);
        }
        INFO(id, ": laid ", lo, " .. ", hi, " m; drawnCm ", def->drawnLoCm, " .. ", def->drawnHiCm);
        CHECK(std::abs(lo) <= 0.001F);
        CHECK(def->drawnLoCm == 0);
        CHECK(std::abs(hi - static_cast<float>(def->drawnHiCm) * 0.01F) <= 0.03F);
        ++pinned;
    }
    CHECK(pinned == 11U);
    // And a thing with none of the three keeps its licensed piece.
    const sim::ItemDef* rope = registry.find("rope");
    REQUIRE(rope != nullptr);
    CHECK_FALSE(render3d::isProceduralGroundGear(*rope));
}
