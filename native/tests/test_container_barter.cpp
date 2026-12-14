// PHASE 15+ (A3) -- THE CONTAINER AND BARTER PAGES, DRIVEN THROUGH THE SESSION.
//
// The auditor's round-4 finding: nothing in the suite pressed the container
// page's verbs (take one, how many, take all) or checked that an owned box
// goes red and that emptying it is a crime, and barter's Session path was
// only ever touched by the capture helper. These drive both pages the way
// the keys do -- containerTake / containerQuantity* / containerTakeAll /
// tradeSetSlider / tradeCommit / tradeConfirmAnswer -- and read the sim
// after each press:
//   - a body: TAKE one, TAKE HOW MANY of a stack, TAKE ALL (the page closes
//     over an empty body), and the other way, PUT IN -- back into the row it
//     came out of, or onto the body as itself, a stack asking how many. A
//     THEIRS thing stays THEIRS through a body. None of it is a crime. What's
//     on him rides a save.
//   - a lodger's box: red, the burglary line, nothing goes in, and emptying it
//     is a Burgle the sim records, with the coin in your purse.
//   - barter: a slid buy across Brann's counter and a slid sale across
//     Fenner's, at the page's own price, both purses and the shelf moving by
//     exactly that and the Streetwise practice the deed earns; a push past
//     the keeper's reach moves nothing; and the SELL SHORT? box, NO keeping
//     the thing and YES paying only what the keeper has.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/container_view.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/actor.hpp"
#include "granadad/sim/barter.hpp"
#include "granadad/sim/crime.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/social.hpp"
#include "granadad/sim/stealth.hpp"
#include "granadad/sim/tavern.hpp"

using namespace granadad::render;
namespace sim = granadad::sim;
namespace content = granadad::content;

namespace {

SessionConfig gullAt(int hour, std::int32_t x, std::int32_t y, std::int32_t band) {
    SessionConfig config;
    config.contentDir = content::contentDir();
    config.world = sim::docks::kWorldName;
    config.timeOfDay = hour * 3600;
    config.spawnX = x;
    config.spawnY = y;
    config.spawnBand = band;
    config.spawnYaw = sim::angle_from_degrees(180);
    config.spawnYawGiven = true;
    config.width = 320;
    config.height = 180;
    return config;
}

/// Kills the first present patron through the real verbs (test_kit_page's
/// own walk): steel, beside him, hard swings until one kills. His id, or -1.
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
        session.attackDown();
        session.stepMany(sim::MoveInput{}, sim::kHardSwingHoldSteps + 1);
        session.attackUp();
        session.stepMany(sim::MoveInput{}, sim::kHardSwingRecoverySteps + 2);
        const sim::Actor* struck = session.tavern().actorById(id);
        if (struck != nullptr && struck->activity() == sim::Activity::Dead) {
            return id;
        }
        if (struck != nullptr) {
            session.body().placeAt(session.body().tileX(), session.body().tileY(),
                                   session.body().band());
        }
    }
    return -1;
}

/// A dead patron at the Gull with the container page open over him.
[[nodiscard]] std::int32_t openABody(Session& session) {
    session.stepMany(sim::MoveInput{}, 2 * sim::kStepsPerSecond);
    const std::int32_t victim = killAPatron(session);
    REQUIRE(victim >= 0);
    const sim::Actor* corpse = session.tavern().actorById(victim);
    REQUIRE(corpse != nullptr);
    session.body().placeAt(corpse->tileX(), corpse->tileY(), corpse->band());
    session.tavern().setPlayer(session.body().x(), session.body().y(), session.body().band());
    REQUIRE(session.searchNearestCorpse());
    REQUIRE(session.containerOpen());
    REQUIRE(session.searchActorId() == victim);
    return victim;
}

[[nodiscard]] int rowOf(const std::vector<ContainerRow>& rows, const std::string& id) {
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].itemId == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

[[nodiscard]] int tradeRowOf(const std::vector<TradeRow>& rows, const std::string& id) {
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].itemId == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

/// Pixels in the frame that read as the owned page's red (the alert ink and
/// the owned rule: red well over green and blue).
[[nodiscard]] int redPixels(const Framebuffer& frame) {
    int n = 0;
    for (const std::uint32_t pixel : frame.pixels()) {
        const Rgb c = unpackRgb(pixel);
        if (c.r > 0.6F && c.r - c.g > 0.35F && c.r - c.b > 0.35F) {
            ++n;
        }
    }
    return n;
}

[[nodiscard]] std::int32_t haggleUses(const Session& session) {
    const auto* track = session.tavern().dialogue().skills().find(sim::kHaggleSkill);
    return track != nullptr ? track->uses : -1;
}

[[nodiscard]] SessionConfig streetAt(int hour) {
    SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.timeOfDay = hour * 3600;
    return cfg;
}

}  // namespace

TEST_CASE("A3: a body on the container page -- take one, take how many, take all, and put back in") {
    Session session(gullAt(19, sim::gull::kBartenderX, sim::gull::kBarY - 1, sim::gull::kGroundBand));
    const std::int32_t victim = openABody(session);
    sim::Tavern& gull = session.tavern();
    const std::int32_t liftsBefore = gull.dialogue().crimes().tally(sim::Crime::Lift);
    const std::int32_t heatBefore = gull.dialogue().crimes().heat();

    ContainerViewState view = session.containerView();
    CHECK(view.open);
    CHECK(view.kind == "THE DEAD");
    CHECK_FALSE(view.owned);
    CHECK(view.warning.empty());
    CHECK(view.packCanPut);
    CHECK(view.packNote.empty());
    REQUIRE(view.theirRows.size() == gull.corpseRows(victim).size());
    const std::size_t carried = view.theirRows.size();
    REQUIRE(carried >= 2);

    // TAKE ONE: the first row, a single thing. It's in the pack, off him.
    const std::string first = view.theirRows[0].itemId;
    const std::int32_t firstIndex = gull.items().indexOf(first);
    REQUIRE(view.theirRows[0].count == 1);
    const std::int32_t had = gull.kit().count(firstIndex);
    session.containerPickRow(0, 0);
    session.containerTake();
    CHECK_FALSE(session.containerQuantityOpen());
    CHECK(gull.kit().count(firstIndex) == had + 1);
    view = session.containerView();
    CHECK(view.theirRows.size() == carried - 1);
    CHECK(rowOf(view.theirRows, first) < 0);
    CHECK(view.statusLine.rfind("TAKEN - ", 0) == 0);
    CHECK_FALSE(view.statusError);

    // AND BACK IN: the pack side, the same thing, ENTER. It goes back into
    // the row it came out of -- his kit's own place, the taken bit clear.
    session.containerSetColumn(1);
    const int packRow = rowOf(session.containerView().packRows, first);
    REQUIRE(packRow >= 0);
    session.containerPickRow(1, packRow);
    session.containerTake();
    CHECK(gull.kit().count(firstIndex) == had);
    view = session.containerView();
    REQUIRE(view.theirRows.size() == carried);
    CHECK(view.theirRows[0].itemId == first);
    CHECK(view.statusLine.rfind("PUT BACK - ", 0) == 0);
    CHECK(gull.corpseStash().empty());

    // A STACK OF HIS OWN: three letters put on him (PUT IN HOW MANY?,
    // starting at one, walked up past the top and clamped to three).
    REQUIRE(gull.giveItem("letter", 3));
    const std::int32_t letter = gull.items().indexOf("letter");
    const int letterRow = rowOf(session.containerView().packRows, "letter");
    REQUIRE(letterRow >= 0);
    session.containerPickRow(1, letterRow);
    session.containerTake();
    REQUIRE(session.containerQuantityOpen());
    view = session.containerView();
    CHECK(view.quantityTitle == "PUT IN HOW MANY?");
    CHECK(view.quantity == 1);
    CHECK(view.quantityMax == 3);
    session.containerQuantityStep(5);
    CHECK(session.containerView().quantity == 3);
    session.containerQuantityAnswer(true);
    CHECK_FALSE(session.containerQuantityOpen());
    CHECK(gull.kit().count(letter) == 0);
    view = session.containerView();
    const int letterOnHim = rowOf(view.theirRows, "letter");
    REQUIRE(letterOnHim >= 0);
    CHECK(view.theirRows[static_cast<std::size_t>(letterOnHim)].count == 3);
    CHECK(view.statusLine == "PUT BACK - 3 OF THEM.");

    // TAKE HOW MANY: the letter row asks, starting at all of it. A NO leaves
    // everything where it was; then one less than all is two.
    session.containerPickRow(0, letterOnHim);
    session.containerTake();
    REQUIRE(session.containerQuantityOpen());
    session.containerQuantityAnswer(false);
    CHECK_FALSE(session.containerQuantityOpen());
    CHECK(gull.kit().count(letter) == 0);
    session.containerTake();
    REQUIRE(session.containerQuantityOpen());
    view = session.containerView();
    CHECK(view.quantityTitle == "TAKE HOW MANY?");
    CHECK(view.quantityItem == view.theirRows[static_cast<std::size_t>(letterOnHim)].name);
    CHECK(view.quantity == 3);
    session.containerQuantityStep(-1);
    session.containerQuantityAnswer(true);
    CHECK(gull.kit().count(letter) == 2);
    view = session.containerView();
    REQUIRE(rowOf(view.theirRows, "letter") >= 0);
    CHECK(view.theirRows[static_cast<std::size_t>(rowOf(view.theirRows, "letter"))].count == 1);
    CHECK(view.statusLine == "TAKEN - 2 OF THEM.");
    // The last one is a single: no question, taken at once.
    const std::size_t before = view.theirRows.size();
    session.containerPickRow(0, rowOf(view.theirRows, "letter"));
    session.containerTake();
    CHECK_FALSE(session.containerQuantityOpen());
    CHECK(gull.kit().count(letter) == 3);
    CHECK(session.containerView().theirRows.size() == before - 1);

    // What's on him rides a save, and comes back to the same hash.
    REQUIRE(gull.giveItem("letter", 1));
    session.containerSetColumn(1);
    session.containerPickRow(1, rowOf(session.containerView().packRows, "letter"));
    session.containerTake();
    REQUIRE(session.containerQuantityOpen());
    session.containerQuantityAnswer(true);  // one of four
    REQUIRE_FALSE(gull.corpseStash().empty());
    std::string why;
    const std::vector<std::uint8_t> bytes = session.encodeSave(1767268800, &why);
    REQUIRE_MESSAGE(!bytes.empty(), why);
    const std::unique_ptr<Session> back = Session::loadSave(
        gullAt(19, sim::gull::kBartenderX, sim::gull::kBarY - 1, sim::gull::kGroundBand), bytes,
        &why);
    REQUIRE_MESSAGE(back != nullptr, why);
    CHECK(back->simHash() == session.simHash());
    CHECK(back->tavern().corpseRows(victim).size() == gull.corpseRows(victim).size());
    CHECK(back->tavern().corpseStash().size() == gull.corpseStash().size());

    // TAKE ALL: everything on him, and the page closes over an empty body.
    session.containerSetColumn(0);
    session.containerTakeAll();
    CHECK(gull.corpseRows(victim).empty());
    CHECK_FALSE(session.containerOpen());
    CHECK(gull.kit().count(letter) == 4);
    CHECK(session.lastMessage().rfind("TAKEN - ALL OF IT.", 0) == 0);

    // None of it was a crime: the dead don't witness.
    CHECK(gull.dialogue().crimes().tally(sim::Crime::Lift) == liftsBefore);
    CHECK(gull.dialogue().crimes().heat() == heatBefore);
}

TEST_CASE("A3: a THEIRS thing stays THEIRS through a body, and what you wear stays on you") {
    Session session(gullAt(19, sim::gull::kBartenderX, sim::gull::kBarY - 1, sim::gull::kGroundBand));
    const std::int32_t victim = openABody(session);
    sim::Tavern& gull = session.tavern();
    REQUIRE(gull.giveItem("letter", 1));
    const std::int32_t letter = gull.items().indexOf("letter");
    gull.markKitStolen(letter, 1);
    REQUIRE(gull.kit().stolen(letter) == 1);

    // In it goes as itself -- not into a row of his, it was never his.
    session.containerSetColumn(1);
    session.containerPickRow(1, rowOf(session.containerView().packRows, "letter"));
    session.containerTake();
    CHECK(gull.kit().count(letter) == 0);
    REQUIRE(gull.corpseStash().size() == 1);
    CHECK(gull.corpseStash()[0].actorId == victim);
    CHECK(gull.corpseStash()[0].stolen == 1);
    // And back out, still somebody else's: a body is not a fence.
    session.containerSetColumn(0);
    session.containerPickRow(0, rowOf(session.containerView().theirRows, "letter"));
    session.containerTake();
    CHECK(gull.kit().count(letter) == 1);
    CHECK(gull.kit().stolen(letter) == 1);
    const ContainerViewState after = session.containerView();
    REQUIRE(rowOf(after.packRows, "letter") >= 0);
    CHECK(after.packRows[static_cast<std::size_t>(rowOf(after.packRows, "letter"))].stolen);

    // The last of a worn thing won't go: take it off first.
    REQUIRE(gull.giveItem("coat", 1));
    const std::int32_t coat = gull.items().indexOf("coat");
    REQUIRE(gull.wearItem(coat).result == sim::ServiceResult::Served);
    session.containerSetColumn(1);
    session.containerPickRow(1, rowOf(session.containerView().packRows, "coat"));
    session.containerTake();
    CHECK(gull.kit().count(coat) == 1);
    CHECK(gull.kit().isWorn(coat));
    CHECK(session.containerView().statusError);
    CHECK(session.containerView().statusLine == "YOU'RE WEARING IT. TAKE IT OFF FIRST.");
}

TEST_CASE("A3: an owned box goes red, says BURGLARY, takes nothing in, and emptying it is a crime") {
    Session session(gullAt(4, sim::gull::kRooms[2].standX, sim::gull::kRooms[2].standY,
                           sim::gull::kUpperBand));
    session.stepMany(sim::MoveInput{}, 2);
    sim::Tavern& gull = session.tavern();
    // Shut, it isn't a container yet: the lock comes first.
    CHECK_FALSE(session.openStrongboxContainer());
    session.forceLock();
    REQUIRE((gull.openedLocks() & (1 << 2)) != 0);
    REQUIRE(session.openStrongboxContainer());
    REQUIRE(session.containerOpen());

    const ContainerViewState view = session.containerView();
    CHECK(view.owned);
    CHECK(view.allAtOnce);
    CHECK(view.title == "A LODGER'S STRONGBOX");
    CHECK(view.warning.find("BURGLARY") != std::string::npos);
    CHECK(view.warning.find("CRIME") != std::string::npos);
    CHECK(view.coin > 0);
    CHECK_FALSE(view.packCanPut);
    CHECK_FALSE(view.packNote.empty());

    // RED: the same page drawn owned and not -- the owned one wears the
    // alert ink and the red rule, the other none of it.
    Framebuffer owned(1280, 720);
    drawContainer(owned, view);
    ContainerViewState plain = view;
    plain.owned = false;
    plain.warning.clear();
    Framebuffer unowned(1280, 720);
    drawContainer(unowned, plain);
    MESSAGE("red pixels: owned " << redPixels(owned) << ", unowned " << redPixels(unowned));
    CHECK(redPixels(owned) > 2000);
    CHECK(redPixels(unowned) < redPixels(owned) / 10);

    // Nothing goes in.
    const std::int32_t burglesBefore = gull.dialogue().crimes().tally(sim::Crime::Burgle);
    session.containerSetColumn(1);
    session.containerTake();
    CHECK(session.containerView().statusError);
    CHECK(session.containerView().statusLine.find("NOTHING GOES IN") != std::string::npos);
    CHECK(gull.dialogue().crimes().tally(sim::Crime::Burgle) == burglesBefore);

    // TAKE on the box side empties it -- and that is a burglary, in the sim.
    const std::int32_t coinBefore = gull.playerCoin();
    session.containerSetColumn(0);
    session.containerTake();
    CHECK(gull.dialogue().crimes().tally(sim::Crime::Burgle) == burglesBefore + 1);
    CHECK(gull.playerCoin() > coinBefore);
    CHECK((gull.crackedBoxes() & (1 << 2)) != 0);
    CHECK_FALSE(session.containerOpen());
    // And it's shut for good: an emptied box isn't a container any more.
    CHECK_FALSE(session.openStrongboxContainer());
}

TEST_CASE("A3: barter through the Session -- a slid buy at Brann's, a push past his reach") {
    Session session(streetAt(9));
    const ShopLineResult opened = runShopLine(session, "wares");
    REQUIRE(opened.chandler);
    REQUIRE(opened.wares);
    REQUIRE(session.tradeOpen());
    sim::Tavern& gull = session.tavern();
    const std::int32_t brannId = session.wardTalkingTo();
    const std::int32_t lantern = gull.items().indexOf("lantern");
    REQUIRE(lantern >= 0);
    gull.setPlayerCoin(500);

    TradeViewState view = session.tradeView();
    const int row = tradeRowOf(view.shopRows, "lantern");
    REQUIRE(row >= 0);
    session.tradePickRow(0, row);
    const std::int32_t asking = session.tradeView().shopRows[static_cast<std::size_t>(row)].price;
    const int reach = view.reach;
    MESSAGE("Brann: asking " << asking << ", reach " << reach);
    REQUIRE(reach > 0);
    REQUIRE(reach < sim::kHaggleSlideMax);

    // PAST HIS REACH: he names where he stops, and nothing moves.
    const std::int32_t coin0 = gull.playerCoin();
    const std::int32_t brann0 = session.people().byId(brannId)->coin;
    const std::int32_t stock0 = gull.shopStock().stockOf("branns", "lantern");
    const std::int32_t uses0 = haggleUses(session);
    session.tradeSetSlider(reach + 1);
    CHECK_FALSE(session.tradeCommit());
    view = session.tradeView();
    CHECK(view.statusError);
    CHECK(view.statusLine.find("NOT THAT FAR") != std::string::npos);
    CHECK(gull.playerCoin() == coin0);
    CHECK(session.people().byId(brannId)->coin == brann0);
    CHECK(gull.shopStock().stockOf("branns", "lantern") == stock0);
    CHECK(haggleUses(session) == uses0);

    // RIGHT AT IT (a hard haggle): struck at the page's own price. All the
    // way to his reach because a ten-royal lantern's ground is two coins --
    // halfway rounds to no move at all, which proves nothing.
    const int hard = reach;
    session.tradeSetSlider(hard);
    const std::int32_t slid =
        session.tradeView().shopRows[static_cast<std::size_t>(row)].price;
    CHECK(slid < asking);
    CHECK(slid == sim::slidPrice(gull.dialogue().itemHaggleTerms(
                                     true, gull.items().at(lantern)->royals),
                                 hard));
    const std::int32_t carried = gull.kit().count(lantern);
    CHECK(session.tradeCommit());
    CHECK(gull.playerCoin() == coin0 - slid);
    CHECK(session.people().byId(brannId)->coin == brann0 + slid);
    CHECK(gull.kit().count(lantern) == carried + 1);
    CHECK(gull.shopStock().stockOf("branns", "lantern") == stock0 - 1);
    // The deed is the haggle's: a hard one is two goes of Streetwise practice.
    CHECK(haggleUses(session) == uses0 + 2);
}

TEST_CASE("A3: a slid sale across Fenner's counter, and SELL SHORT? pays only what he has") {
    // THE SALE, slid to his reach. A cutlass, not the lantern: on a nine-royal
    // lantern his ground is a coin wide and no slider short of half moves it.
    {
        Session session(streetAt(9));
        // In the pack before the counter opens: his list is what you carried in.
        REQUIRE(session.tavern().grantItem("cutlass"));
        const ShopLineResult pawn = runShopLine(session, "pawn");
        REQUIRE(pawn.bought);
        REQUIRE(pawn.pawnList);
        REQUIRE(session.tradeOpen());
        sim::Tavern& gull = session.tavern();
        const std::int32_t fennerId = session.wardTalkingTo();
        const std::int32_t cutlass = gull.items().indexOf("cutlass");
        session.tradeSetColumn(1);
        const int row = tradeRowOf(session.tradeView().packRows, "cutlass");
        REQUIRE(row >= 0);
        session.tradePickRow(1, row);
        const TradeViewState view = session.tradeView();
        const std::int32_t offer = view.packRows[static_cast<std::size_t>(row)].price;
        REQUIRE(view.reach > 0);
        session.tradeSetSlider(view.reach);
        const std::int32_t slid =
            session.tradeView().packRows[static_cast<std::size_t>(row)].price;
        MESSAGE("Fenner: offer " << offer << ", slid " << slid << ", reach " << view.reach);
        CHECK(slid > offer);
        const std::int32_t coin0 = gull.playerCoin();
        // His till topped up past the price, so this is the plain sale; the
        // short one is the next half.
        session.people().payCoinTo(fennerId, 50);
        const std::int32_t fenner0 = session.people().byId(fennerId)->coin;
        REQUIRE(fenner0 >= slid);
        const std::int32_t held = gull.kit().count(cutlass);
        CHECK(session.tradeCommit());
        CHECK_FALSE(session.tradeConfirmOpen());
        CHECK(gull.playerCoin() == coin0 + slid);
        CHECK(session.people().byId(fennerId)->coin == fenner0 - slid);
        CHECK(gull.kit().count(cutlass) == held - 1);
    }

    // SELL SHORT? Fenner's till run down under the offer: ENTER asks rather
    // than refuses. NO keeps the lantern; YES pays only what he has.
    Session session(streetAt(9));
    const ShopLineResult pawn = runShopLine(session, "pawn");
    REQUIRE(pawn.pawnList);
    REQUIRE(session.tradeOpen());
    sim::Tavern& gull = session.tavern();
    const std::int32_t fennerId = session.wardTalkingTo();
    const std::int32_t lantern = gull.items().indexOf("lantern");
    session.tradeSetColumn(1);
    const int row = tradeRowOf(session.tradeView().packRows, "lantern");
    REQUIRE(row >= 0);
    session.tradePickRow(1, row);
    const std::int32_t offer = session.tradeView().packRows[static_cast<std::size_t>(row)].price;
    const std::int32_t till = session.people().byId(fennerId)->coin;
    const std::int32_t leave = std::max(1, offer / 2);
    REQUIRE(till > leave);
    (void)session.people().takeCoinFrom(fennerId, till - leave);
    REQUIRE(session.people().byId(fennerId)->coin == leave);
    const std::int32_t coin0 = gull.playerCoin();
    const std::int32_t held = gull.kit().count(lantern);

    CHECK_FALSE(session.tradeCommit());
    REQUIRE(session.tradeConfirmOpen());
    CHECK(session.tradeView().confirmOpen);
    session.tradeConfirmAnswer(false);
    CHECK_FALSE(session.tradeConfirmOpen());
    CHECK(gull.kit().count(lantern) == held);
    CHECK(gull.playerCoin() == coin0);
    CHECK(session.people().byId(fennerId)->coin == leave);
    CHECK(session.tradeView().statusLine == "YOU KEEP IT.");

    CHECK_FALSE(session.tradeCommit());
    REQUIRE(session.tradeConfirmOpen());
    session.tradeConfirmAnswer(true);
    CHECK(gull.kit().count(lantern) == held - 1);
    CHECK(gull.playerCoin() == coin0 + leave);
    CHECK(session.people().byId(fennerId)->coin == 0);
}
