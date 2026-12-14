// THE SCRIPTED LINES, ACCEPTED. One case per `--flag` the demo advertises.
//
// WHY THIS FILE EXISTS. S9 changed what a locked box does to the `G` key -- its
// own documented change, "a LOCKED box puts the wire in rather than opening
// itself" -- and left `--skyrun`'s box beat as a single `steal()`, which from
// that day forward put a wire in a lock and walked away. The stage counts a
// CRACKED box, so the line landed 2 of 9 and exited 1 for a whole sprint. The
// S9 review re-ran `--burgle`, `--nemesis` and `--ward` and did not re-run this
// one; nothing in the suite asserted it either. It was verified against the S9
// tip before S10 touched it -- identical output, `stages=2 cracks=0` -- so it is
// S9's regression and not S10's, and it is fixed here because a flag in
// `--help` that exits 1 is a broken promise a player finds before a reviewer
// does.
//
// So: every scripted line gets a case that asserts it lands ALL its beats.
// `--burgle` and `--trail` already had one; these are the ones that did not.

#include <doctest/doctest.h>

#include "scratch_dir.hpp"

#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/anim.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render3d/actor_instances.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/tavern.hpp"

namespace content = granadad::content;
namespace render = granadad::render;

namespace {

[[nodiscard]] render::SmokeRunResult play(render::SmokeRunConfig run) {
    run.session.contentDir = content::contentDir();
    // Every line sets its own clock when nobody named one -- see
    // scriptedStartHour, which exists because S5 shipped `--skyrun` documented
    // at an hour its own cast is not in the building at.
    run.session.timeOfDay = render::scriptedStartHour(run) * 3600;
    run.steps = 0;
    run.stamp = false;
    return render::runSmoke(run);
}

}  // namespace

TEST_CASE("the Skyrunner line lands all nine of its stages") {
    render::SmokeRunConfig run;
    run.skyrun = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.skyrunStages == 9);
    // AND THE BOX WAS ACTUALLY CRACKED. This is the number that went to zero in
    // S9 and stayed there: the beat is a cracked strongbox, and a wire left in
    // a lock is not one.
    CHECK(played.summary.find("cracks=1") != std::string::npos);
    // The rest of the line, in the units native/README.md documents it in.
    CHECK(played.summary.find("rank=2 Cutpurse") != std::string::npos);
    CHECK(played.summary.find("lifts=2") != std::string::npos);
    CHECK(played.summary.find("fences=1") != std::string::npos);
    CHECK(played.summary.find("runs=1") != std::string::npos);
}

TEST_CASE("the Priest of the Flame line lands all six of its stages") {
    render::SmokeRunConfig run;
    run.flame = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.flameStages == 6);
    CHECK(played.summary.find("forged=1") != std::string::npos);
}

TEST_CASE("the ward's bounty line lands all six of its beats") {
    render::SmokeRunConfig run;
    run.contract = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.contractBeats == 6);
    CHECK(played.summary.find("paid=1") != std::string::npos);
}

TEST_CASE("--contract=held stops with the job still live, and owes only its two beats") {
    // SHEETS BUILD. The full line ends PAID, which is exactly the one state
    // the Journal tile's live-contract rows have nothing to show for -- see
    // the ending's own note in runContractLine. Two beats wanted, two landed:
    // a held run that did what was asked must not read as fallen short.
    render::SmokeRunConfig run;
    run.contract = true;
    run.contractEnd = "held";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.contractBeats == 2);
    CHECK(played.summary.find("taken=1") != std::string::npos);
    CHECK(played.summary.find("paid=0") != std::string::npos);
}

TEST_CASE("the nemesis arc lands all seven of its beats") {
    render::SmokeRunConfig run;
    run.nemesis = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.nemesisBeats == 7);
    // He is somebody by the end of it: three wins, a house with members in it,
    // and a permanent toll on what the ward charges.
    CHECK(played.summary.find(" x3 ") != std::string::npos);
    CHECK(played.summary.find("members, toll") != std::string::npos);
}

TEST_CASE("the Watch line lands all five of its beats: seen, steel, the halt on the row, the arrest, the street") {
    // BARKS LANE (feel/build). --watch-halt, the whole arc.
    render::SmokeRunConfig run;
    run.watchHalt = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.watchHaltBeats == 5);
    // The report names the cause; the stance itself is back to idle once the
    // impound has turned you loose, which is the shipped reset.
    CHECK(played.summary.find("arrest=violence") != std::string::npos);
    CHECK(played.summary.find("row=\"Watchman Cull: ") != std::string::npos);
}

TEST_CASE("--court lands its three beats: WANTED off real lifts, taken with paper and the arrest's own beat, the bench up at the Mission") {
    // JUSTICE BUILD (HEARING PAGE LANE). The court, through the real verbs.
    render::SmokeRunConfig run;
    run.court = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 3);
    CHECK(played.summary.find("page=up") != std::string::npos);
    CHECK(played.summary.find("hearing=pending") != std::string::npos);
    CHECK(played.summary.find("ask=held") != std::string::npos);
    CHECK(played.summary.find("row=\"TAKEN TO THE MISSION. ") != std::string::npos);
}

TEST_CASE("--court=cull stops on the arrest's first beat: Cull's own line on the row, his hand on you, the page not yet up") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "cull";
    run.settleSteps = 0;  // the beat is timed: the rest steps would walk it through to the page
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 2);
    CHECK(played.summary.find("page=down") != std::string::npos);
    CHECK(played.summary.find("hearing=pending") != std::string::npos);
    CHECK(played.summary.find("row=\"Watchman Cull: ") != std::string::npos);
}

TEST_CASE("--court=taken stops on the plate: TAKEN TO THE MISSION over black, before the page") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "taken";
    run.settleSteps = 0;  // the plate is timed: the rest steps would open the page over it
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 3);
    CHECK(played.summary.find("page=down") != std::string::npos);
    CHECK(played.summary.find("plate=up") != std::string::npos);
    CHECK(played.summary.find("row=\"TAKEN TO THE MISSION. ") != std::string::npos);
}

TEST_CASE("--court=armed presses I DID IT once: the row armed with SURE on its tail, the priest pressing for the answer") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "armed";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 4);
    CHECK(played.summary.find("page=up") != std::string::npos);
    CHECK(played.summary.find("armed=yes") != std::string::npos);
}

TEST_CASE("--court=hand takes the Skyrunners' oath first, so the paper asks for the hand and I DID IT lands THE HAND") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "hand";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 4);
    CHECK(played.summary.find("oath=sworn") != std::string::npos);
    CHECK(played.summary.find("ask=maimed") != std::string::npos);
    CHECK(played.summary.find("judgment=the hand") != std::string::npos);
}

TEST_CASE("--court=bloodtag stops on the corpse: WANTED FOR BLOOD on the row, nobody's hand on you yet") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "bloodtag";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 1);
    CHECK(played.summary.find("slew=") != std::string::npos);
    CHECK(played.summary.find("page=down") != std::string::npos);
    CHECK(played.summary.find("tag=none") == std::string::npos);
}

TEST_CASE("--court=ropepage holds on the rope hearing page: THE ROPE passed, THE DROP offered and not taken") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "ropepage";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 4);
    CHECK(played.summary.find("page=up") != std::string::npos);
    CHECK(played.summary.find("judgment=the rope") != std::string::npos);
    CHECK(played.summary.find("executed=no") != std::string::npos);
}

TEST_CASE("--court=plea pleads I DID IT and holds on the check block with the sentence row offered") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "plea";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 4);
    CHECK(played.summary.find("page=up") != std::string::npos);
    CHECK(played.summary.find("judgment=") != std::string::npos);
    CHECK(played.summary.find("judgment=none") == std::string::npos);
}

TEST_CASE("--court=rope: a killing before the Watch drinks, taken to a rope hearing, THE ROPE, the plate with the end rows under it") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "rope";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 5);
    CHECK(played.summary.find("executed=yes") != std::string::npos);
    CHECK(played.summary.find("rows=up") != std::string::npos);
    CHECK(played.summary.find("judgment=the rope") != std::string::npos);
}

TEST_CASE("--court=wanted stops on the tag: paper out off real lifts, nobody's hand on you yet") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "wanted";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 1);
    CHECK(played.summary.find("page=down") != std::string::npos);
    CHECK(played.summary.find("hearing=none") != std::string::npos);
    CHECK(played.summary.find("heat=6") != std::string::npos);  // past kWarrantAt
}

TEST_CASE("--court=deny pleads I DID NOT and the block carries the priest's doubt") {
    // BARKS & GATE LANE. The other plea, through the same row grammar.
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "deny";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 4);
    CHECK(played.summary.find("plea=not guilty") != std::string::npos);
    CHECK(played.summary.find("judgment=none") == std::string::npos);
}

TEST_CASE("--court=serve takes the sentence row: the record closed, the paper off, turned loose with the day on the row") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "serve";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 5);
    CHECK(played.summary.find("served=yes") != std::string::npos);
    CHECK(played.summary.find("page=down") != std::string::npos);
    CHECK(played.summary.find("hearing=none") != std::string::npos);
    CHECK(played.summary.find("heat=12") != std::string::npos);  // kHeatAfterSentence, live
    CHECK(played.summary.find("row=\"TURNED LOOSE ") != std::string::npos);
}

TEST_CASE("--flame --court=serve: what you gave at the Mission's door is weighed, and the court waits for Cull") {
    // The flame line ends at eight with the temple standing earned through
    // the questline; the court then waits to eleven through the wait page's
    // own jump and THE DOOR sits in the block. The judgment is whatever the
    // sheet earns -- the point is that the giving is read.
    render::SmokeRunConfig run;
    run.flame = true;
    run.court = true;
    run.courtEnd = "serve";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 5);
    CHECK(played.summary.find("waited=23") != std::string::npos);
    CHECK(played.summary.find("served=yes") != std::string::npos);
}

TEST_CASE("--court=newman: hanged, A NEW MAN armed by its row and taken -- the answer main() loops on, not a quit") {
    render::SmokeRunConfig run;
    run.court = true;
    run.courtEnd = "newman";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.courtBeats == 7);
    CHECK(played.summary.find("executed=yes") != std::string::npos);
    CHECK(played.summary.find("armed=new-man") != std::string::npos);
    CHECK(played.summary.find("end=new-man") != std::string::npos);
}

TEST_CASE("--watch-halt=halt stops on the halt itself, with Cull's own row on the alert row") {
    render::SmokeRunConfig run;
    run.watchHalt = true;
    run.watchHaltEnd = "halt";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.watchHaltBeats == 3);
    CHECK(played.summary.find("stance=closing") != std::string::npos);
    CHECK(played.summary.find("cause=violence") != std::string::npos);
    CHECK(played.summary.find("row=\"Watchman Cull: ") != std::string::npos);
    CHECK(played.summary.find("arrest=no") != std::string::npos);
}

TEST_CASE("the nemesis arc lands all seven beats from the README's own spawn, whatever walk comes before it") {
    // STANCE & ROOM BUILD. `granadad.exe --smoke=N --nemesis` is the README's
    // shape of this line: the authored Tarwalk spawn, N steps of the smoke
    // walk, then the arc -- and N picks the timeline every roll in the fights
    // falls on. With the room's own blows now delivering every loss in the
    // line (nothing is conceded to a seam any more), the line has to land on
    // ANY of those timelines, and the first draft of this build did not: walks
    // of 40, 50 and 120 steps fell to 4/7 because the drive re-engaged with
    // connected taps and killed its own nemesis, and the fix's own first cut
    // fell to 1/7 after 80 and 100 because its walk back into the house
    // stalled at the threshold. Those five, and the spawn.
    for (const int steps : {0, 40, 50, 80, 100, 120}) {
        render::SmokeRunConfig run;
        run.nemesis = true;
        run.session.contentDir = content::contentDir();
        run.session.timeOfDay = render::scriptedStartHour(run) * 3600;
        run.steps = steps;
        run.walk = true;
        run.stamp = false;
        const render::SmokeRunResult played = render::runSmoke(run);
        INFO("after a smoke walk of ", steps, " steps: ", played.summary);
        CHECK(played.ok);
        CHECK_FALSE(played.scriptFellShort());
        CHECK(played.nemesisBeats == 7);
        CHECK(played.summary.find(" x3 ") != std::string::npos);
    }
}

TEST_CASE("the eviction line lands both of its paths in full") {
    // EVICTION (lane: eviction). The advertised flag must land ALL its beats
    // on the path it names -- the participate path's nine, and the disrupt
    // path's eight -- the same broken-promise bar every other line here is
    // held to. The detailed state (served/weapon/twin-run) lives in
    // test_eviction_line.cpp; this is the acceptance gate.
    {
        render::SmokeRunConfig run;
        run.evictionRun = true;
        const render::SmokeRunResult played = play(run);
        INFO("participate: " << played.summary);
        CHECK(played.ok);
        CHECK_FALSE(played.scriptFellShort());
        CHECK(played.evictBeats == 9);
    }
    {
        render::SmokeRunConfig run;
        run.evictionRun = true;
        run.evictionEnd = "refused";
        const render::SmokeRunResult played = play(run);
        INFO("disrupt: " << played.summary);
        CHECK(played.ok);
        CHECK_FALSE(played.scriptFellShort());
        CHECK(played.evictBeats == 8);
    }
}

TEST_CASE("the roof line gets onto the lead and back down again, all three ways") {
    for (const char* where : {"roof", "leap", "street"}) {
        render::SmokeRunConfig run;
        run.roofs = true;
        run.roofsEnd = where;
        const render::SmokeRunResult played = play(run);
        INFO(where << ": " << played.summary);
        CHECK(played.ok);
        CHECK_FALSE(played.scriptFellShort());
    }
}

TEST_CASE("--radiant takes a real errand off its own giver, and the journal shows it") {
    // RADIANT BUILD. TASK #81's acceptance in one flag: the board the session
    // posted off the live ward is reachable across a real conversation, and
    // the taken errand reads back off the Journal tile's own rows.
    render::SmokeRunConfig run;
    run.radiant = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.radiantResult.found);
    CHECK(played.radiantResult.opened);
    CHECK(played.radiantResult.offered);
    CHECK(played.radiantResult.taken);
    CHECK(played.radiantResult.journal);
    // The brief is real prose bound to real nouns -- never an unsubstituted
    // token, the generator's own bar.
    CHECK_FALSE(played.radiantResult.brief.empty());
    CHECK(played.radiantResult.brief.find('{') == std::string::npos);
    CHECK_FALSE(played.radiantResult.giver.empty());
}

TEST_CASE("--radiant=offer stops with the giver's row on the open list, one beat owed") {
    render::SmokeRunConfig run;
    run.radiant = true;
    run.radiantEnd = "offer";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.radiantResult.offered);
    // Stopped before the press, honestly: nothing taken, conversation still
    // up for the shutter.
    CHECK_FALSE(played.radiantResult.taken);
    CHECK(played.talking);
}

TEST_CASE("--radiant=shelf puts the taken errand on the CASES shelf with who, where and the pay") {
    // ERRANDS A HUMAN CAN FINISH (2026-10-09). The brief used to be spoken
    // once on the alert row and gone; the shelf is where it stays.
    render::SmokeRunConfig run;
    run.radiant = true;
    run.radiantEnd = "shelf";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.radiantResult.taken);
    CHECK(played.radiantResult.shelf);
    // And the brief reads as a sentence: no HUD label shouted into it.
    CHECK(played.radiantResult.brief.find(" - ") == std::string::npos);
    CHECK(played.radiantResult.brief.find("THE DOCKS") == std::string::npos);
}

TEST_CASE("--radiant=ask: a stranger asked WHO NEEDS A HAND? names a live giver") {
    // ERRANDS A HUMAN CAN FINISH (2026-10-09). How a player finds the board's
    // four givers among six hundred: by asking, through the tree's own doors.
    render::SmokeRunConfig run;
    run.radiant = true;
    run.radiantEnd = "ask";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.radiantResult.opened);
    CHECK(played.radiantResult.asked);
    CHECK(played.radiantResult.answer.find(" - ") == std::string::npos);
    CHECK(played.talking);
}

TEST_CASE("--radiant=settled finishes a word errand: found in a crowd, passed, and paid") {
    // ERRANDS A HUMAN CAN FINISH (2026-10-09). The whole loop a player walks:
    // take it, read where on the shelf, find the body, pass the word, be
    // paid. The target this world draws is Onna at the Mission's night pot,
    // with three of the sick nearer than she is to every tile a body can
    // stand on -- the case the talk key's old nearest-only rule could never
    // finish. `walked` is printed and not owed: the line does not climb.
    render::SmokeRunConfig run;
    run.radiant = true;
    run.radiantEnd = "settled";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.radiantResult.shelf);
    CHECK(played.radiantResult.reached);
    CHECK(played.radiantResult.passed);
    CHECK(played.radiantResult.settled);
    CHECK(played.radiantResult.pay > 0);
    CHECK_FALSE(played.radiantResult.target.empty());
}

TEST_CASE("--tone=blunt presses a street conversation's TONE row until it reads BLUNT") {
    // THE TONE DIAL (2026-10-09): the row a player presses, from the street.
    render::SmokeRunConfig run;
    run.street = true;
    run.streetWho = "hand";
    run.tone = "blunt";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.summary.find("| tone=BLUNT") != std::string::npos);
    CHECK(played.talking);
}

TEST_CASE("--shop buys a lantern across Brann's counter and sells it back across Fenner's") {
    // SHOPS (2026-10-09). The round trip a player makes with a coin in their
    // purse: the Kit and both keepers' purses read before and after each
    // press, exact.
    render::SmokeRunConfig run;
    run.shop = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    const render::ShopLineResult& shop = played.shopResult;
    CHECK(shop.chandler);
    CHECK(shop.wares);
    CHECK(shop.bought);
    CHECK(shop.pawnbroker);
    CHECK(shop.pawnList);
    CHECK(shop.sold);
    CHECK(shop.price > 0);
    CHECK(shop.offer > 0);
    CHECK(shop.offer < shop.price);
    CHECK(shop.coinEnd == shop.coinStart + shop.granted - shop.price + shop.offer);
    CHECK(shop.boughtLine == "PAID " + std::to_string(shop.price) + "C FOR THE LANTERN.");
}

TEST_CASE("--shop=wares stops on Brann's shelf, the talk still open") {
    render::SmokeRunConfig run;
    run.shop = true;
    run.shopEnd = "wares";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.shopResult.wares);
    CHECK_FALSE(played.shopResult.bought);
    CHECK(played.talking);
}

TEST_CASE("--shop=refused refuses a stolen lantern at Fenner's counter under warrant heat") {
    render::SmokeRunConfig run;
    run.shop = true;
    run.shopEnd = "refused";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.shopResult.bought);
    CHECK(played.shopResult.pawnbroker);
    CHECK(played.shopResult.refused);
    CHECK(played.summary.find(" refused=yes") != std::string::npos);
    CHECK(played.talking);
}

TEST_CASE("--shop=haggle opens the haggle sub-mode on Brann's lantern inside the trade screen") {
    render::SmokeRunConfig run;
    run.shop = true;
    run.shopEnd = "haggle";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.shopResult.wares);
    CHECK(played.shopResult.haggled);
    CHECK(played.shopResult.haggleOffer < played.shopResult.haggleAsk);
    CHECK(played.summary.find(" haggled=yes") != std::string::npos);
    CHECK(played.talking);
}

TEST_CASE("--kit lands all ten of its beats: named, taken, dropped, THEIRS, the sheet, worn, slotted, the coat's turn, the search, the load") {
    // KIT BUILD. The whole line, through the real verbs -- see runKitLine.
    render::SmokeRunConfig run;
    run.kit = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.kitBeats == 10);
    CHECK(played.summary.find("take=TAKE:ROPE/48 DRAMS") != std::string::npos);
    CHECK(played.summary.find("theirs=TAKE:LANTERN/THEIRS") != std::string::npos);
    CHECK(played.summary.find("search=SEARCH:Ox Gullbane") != std::string::npos);
    CHECK(played.summary.find(" legs=") != std::string::npos);
}

TEST_CASE("--pack lands all six of its beats: the free goods taken, the house's lifted, the pack listed, a loaf's use, its press, the load") {
    // OBLIVION-PLAN phase 8. The whole line, through the real verbs -- see
    // runPackLine.
    render::SmokeRunConfig run;
    run.pack = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.packBeats == 6);
    CHECK(played.summary.find("bandage=2 bread=2") != std::string::npos);
    CHECK(played.summary.find("ale=1/1 bread-theirs=1") != std::string::npos);
    CHECK(played.summary.find(" legs=") != std::string::npos);
}

TEST_CASE("--pack=list, --pack=use and --pack=ate each stop on their own beat") {
    render::SmokeRunConfig run;
    run.pack = true;
    run.packEnd = "list";
    render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.packBeats == 3);
    run.packEnd = "use";
    played = play(run);
    INFO(played.summary);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.packBeats == 4);
    run.packEnd = "ate";
    played = play(run);
    INFO(played.summary);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.packBeats == 5);
    CHECK(played.summary.find(" ate=") != std::string::npos);
}

TEST_CASE("--gear lands all seven of its beats: taken, worn, compared, a shield, the two-hander, Ox past a one-hander's reach, his blow on the iron") {
    // OBLIVION-PLAN phase 9. The whole line, through the real verbs -- see
    // runGearLine.
    render::SmokeRunConfig run;
    run.gear = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.gearBeats == 7);
    // The prompt the first take read, before its press.
    CHECK(played.summary.find(" take=TAKE:") != std::string::npos);
    // The maul's comparison block, read off the pane before it was worn:
    // only what changes (the body's DR does not), the cutlass named first.
    CHECK(played.summary.find(" compare=DMG 11-13 -> ") != std::string::npos);
    CHECK(played.summary.find("|REACH LONGER|SPEED SLOWER|PUTS DOWN THE CUTLASS") !=
          std::string::npos);
    CHECK(played.summary.find(" compare=DR ") == std::string::npos);
    // The swing across the gap started the fight, and the hand is named as
    // the thing in it.
    CHECK(played.summary.find(" fight=yes") != std::string::npos);
    CHECK(played.summary.find(" hand=maul:") != std::string::npos);
    // The swing found Ox down a ray longer than a one-hander reaches.
    CHECK(played.summary.find(" helm=on") != std::string::npos);
    CHECK(played.summary.find(" along=-1") == std::string::npos);
    CHECK(played.summary.find(" turned=0") == std::string::npos);
    // And what the body had on at the end, in the screen's slot order: the
    // maul in both hands, the iron on the head, the gambeson.
    CHECK(played.summary.find(" worn=maul,iron_pot,gambeson") != std::string::npos);
}

TEST_CASE("--gear=take, wear, compare, shield, twohand and reach each stop on their own beat") {
    struct Stop {
        const char* end;
        std::int32_t beats;
        const char* worn;
    };
    // What is worn at each stop, in the screen's slot order: nothing before
    // the first press; the light set; the same while the maul is only read;
    // the buckler beside the cutlass; the maul with the buckler off it; and
    // the iron on before the swing.
    const Stop stops[] = {
        {"take", 1, " worn=-"},
        {"wear", 2, " worn=cutlass,wool_cap,gambeson"},
        {"compare", 3, " worn=cutlass,wool_cap,gambeson"},
        {"shield", 4, " worn=cutlass,buckler,wool_cap,gambeson"},
        {"twohand", 5, " worn=maul,wool_cap,gambeson"},
        {"reach", 6, " worn=maul,iron_pot,gambeson"},
    };
    // `reach` stops ON the swing thrown across the gap: the fight is on and
    // the blow found him, before his own comes back.
    for (const Stop& stop : stops) {
        render::SmokeRunConfig run;
        run.gear = true;
        run.gearEnd = stop.end;
        const render::SmokeRunResult played = play(run);
        INFO("--gear=", stop.end, ": ", played.summary);
        CHECK(played.ok);
        CHECK_FALSE(played.scriptFellShort());
        CHECK(played.gearBeats == stop.beats);
        CHECK(played.summary.find(stop.worn) != std::string::npos);
        if (std::string(stop.end) == "reach") {
            CHECK(played.summary.find(" swing=found") != std::string::npos);
            CHECK(played.summary.find(" fight=yes") != std::string::npos);
            CHECK(played.summary.find(" turned=") == std::string::npos);
            // Out past a fist's reach (320), inside the maul's (416), in the
            // gap's far half.
            const std::size_t at = played.summary.find(" along=");
            REQUIRE(at != std::string::npos);
            int along = 0;
            REQUIRE(std::sscanf(played.summary.c_str() + at, " along=%d", &along) == 1);
            CHECK(along > 368);
            CHECK(along <= 416);
            CHECK(played.summary.find(" fist=320 ox-reach=320 maul=416") != std::string::npos);
        }
    }
}

TEST_CASE("--gear=heavy --punch swings the maul the loadout put in the hand") {
    // The verification verbs run AFTER the gear line, on the body it dressed
    // -- and, a loadout ending at the street spot with nobody of the Gull's
    // in reach, in front of Ox at the door (stageGearFight): the maul's blow
    // lands on a man, not on air.
    render::SmokeRunConfig run;
    run.gear = true;
    run.gearEnd = "heavy";
    run.punch = true;
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.gearBeats == 3);
    CHECK(played.summary.find(" hand=maul:") != std::string::npos);
    CHECK(played.summary.find(" foe=ox at=") != std::string::npos);
    CHECK(played.summary.find(" foe-stand=no") == std::string::npos);
    CHECK(played.summary.find(" punch=hit") != std::string::npos);
    CHECK(played.summary.find(" hour=14 ") != std::string::npos);
}

TEST_CASE("--gear=guard --block and --gear=heavy --charge=3 face Ox inside the held grip's reach") {
    struct Fight {
        const char* end;
        bool block;
        int charge;
        const char* says;
    };
    const Fight fights[] = {
        {"guard", true, 0, " block=1"},
        {"heavy", true, 0, " block=1"},
        {"heavy", false, 3, " charge=3"},
    };
    for (const Fight& fight : fights) {
        render::SmokeRunConfig run;
        run.gear = true;
        run.gearEnd = fight.end;
        run.block = fight.block;
        run.chargeSteps = fight.charge;
        const render::SmokeRunResult played = play(run);
        INFO("--gear=", fight.end, ": ", played.summary);
        CHECK(played.ok);
        CHECK_FALSE(played.scriptFellShort());
        CHECK(played.summary.find(" foe=ox at=") != std::string::npos);
        CHECK(played.summary.find(fight.says) != std::string::npos);
    }
}

TEST_CASE("EVERY gear end stages the fight: take, compare, twohand, reach and dr throw at Ox and say so") {
    // PHASE 9 ROUND 3: not only the loadouts. A fight verb after any end is
    // thrown at Ox, inside the held grip's reach -- never at whoever stands
    // nearest the stands at dawn -- and the summary names him and the verb.
    struct Fight {
        const char* end;
        bool punch;
        bool block;
        int charge;
        const char* says;
    };
    const Fight fights[] = {
        {"take", true, false, 0, " punch=hit"},
        {"compare", true, false, 0, " punch=hit"},
        {"twohand", true, false, 0, " punch=hit"},
        {"reach", true, false, 0, " punch=hit"},
        {"reach", false, true, 0, " block=1"},
        {"dr", false, false, 3, " charge="},
        {"", true, false, 0, " punch=hit"},
    };
    for (const Fight& fight : fights) {
        render::SmokeRunConfig run;
        run.gear = true;
        run.gearEnd = fight.end;
        run.punch = fight.punch;
        run.block = fight.block;
        run.chargeSteps = fight.charge;
        const render::SmokeRunResult played = play(run);
        INFO("--gear=", fight.end, ": ", played.summary);
        CHECK(played.ok);
        CHECK_FALSE(played.scriptFellShort());
        CHECK(played.summary.find(" foe=ox at=") != std::string::npos);
        CHECK(played.summary.find(fight.says) != std::string::npos);
        CHECK(played.summary.find(" short=") == std::string::npos);
        CHECK(played.summary.find(" hour=14 ") != std::string::npos);
    }
}

TEST_CASE("--gear=light, guard and heavy are worn through the pack and stood on the spawn's own tile at nine, the Menu down") {
    // The three loadouts' frames compare with each other AND with a plain
    // held run's at --time=9 (the before frames): the spawn's tile, band and
    // yaw, at nine. Beat three only lands when all of it holds -- the yaw to
    // the unit and the Menu down included (see standForFrame).
    struct Loadout {
        const char* end;
        const char* worn;
    };
    const Loadout loadouts[] = {
        {"light", " worn=cutlass,wool_cap,gambeson"},
        {"guard", " worn=mace,round_shield,iron_pot,brigandine,gauntlets,boots"},
        {"heavy", " worn=maul,iron_pot,brigandine,gauntlets"},
    };
    for (const Loadout& loadout : loadouts) {
        render::SmokeRunConfig run;
        run.gear = true;
        run.gearEnd = loadout.end;
        const render::SmokeRunResult played = play(run);
        INFO("--gear=", loadout.end, ": ", played.summary);
        CHECK(played.ok);
        CHECK_FALSE(played.scriptFellShort());
        CHECK(played.gearBeats == 3);
        CHECK(played.summary.find(loadout.worn) != std::string::npos);
        CHECK(played.summary.find(" hour=9 ") != std::string::npos);
        CHECK(played.endTileX == granadad::sim::docks::kSpawnTileX);
        CHECK(played.endTileY == granadad::sim::docks::kSpawnTileY);
        CHECK(played.endBand == granadad::sim::docks::kSpawnBand);
    }
}

TEST_CASE("--gear=gull is the guard loadout stood inside the Gull's taproom at eight in the evening") {
    render::SmokeRunConfig run;
    run.gear = true;
    run.gearEnd = "gull";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.gearBeats == 3);
    CHECK(played.summary.find(" worn=mace,round_shield,iron_pot,brigandine,gauntlets,boots") !=
          std::string::npos);
    CHECK(played.summary.find(" hour=20 ") != std::string::npos);
    CHECK(played.summary.find(" taproom=") != std::string::npos);
    CHECK(granadad::sim::gull::insideFootprint(played.endTileX, played.endTileY));
    CHECK(played.endBand == granadad::sim::gull::kGroundBand);
    // AND --sheet=gear HAS FLOOR TO STAND THE FIGURE ON: the stand looks down
    // open floor, so render3d's own placement finds a spot on the look ray.
    // The stand and facing the line chose, read back off its summary, put
    // a body there at eight in the evening, and the placement asked.
    const std::size_t at = played.summary.find(" taproom=");
    REQUIRE(at != std::string::npos);
    int x = 0;
    int y = 0;
    int yaw = 0;
    REQUIRE(std::sscanf(played.summary.c_str() + at, " taproom=%d,%d,%d", &x, &y, &yaw) == 3);
    CHECK(x == played.endTileX);
    CHECK(y == played.endTileY);
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 20 * 3600;
    config.spawnX = x;
    config.spawnY = y;
    config.spawnBand = granadad::sim::gull::kGroundBand;
    config.spawnYaw = yaw;
    config.spawnYawGiven = true;
    const render::Session session(config);
    float px = 0.0F;
    float py = 0.0F;
    REQUIRE(granadad::render3d::playerFigureSpot(session.tiles(), session.camera(),
                                                 granadad::sim::gull::kGroundBand, px, py));
    // In front of the eye, three tiles and more down the ray.
    const float dx = px - (static_cast<float>(x) + 0.5F);
    const float dy = py - (static_cast<float>(y) + 0.5F);
    CHECK(dx * dx + dy * dy >= 9.0F);
}

TEST_CASE("--kit=pack is the equip beat's tile stepped from the sheet to the pack") {
    render::SmokeRunConfig run;
    run.kit = true;
    run.kitEnd = "pack";
    const render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.kitBeats == 5);
}

TEST_CASE("--kit=take stops on the prompt, --kit=search on the list, --kit=drop on the coil on the boards") {
    render::SmokeRunConfig run;
    run.kit = true;
    run.kitEnd = "take";
    render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.kitBeats == 1);
    // Stopped BEFORE the press: the coil is still on the quay.
    CHECK(played.summary.find("ground=") != std::string::npos);

    run.kitEnd = "search";
    played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.kitBeats == 7);

    run.kitEnd = "drop";
    played = play(run);
    INFO(played.summary);
    CHECK(played.ok);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.kitBeats == 9);
}

// ---------------------------------------------------------------------------
// PHASE 9 ROUND 3: the composed-shot flags, pinned
// ---------------------------------------------------------------------------

TEST_CASE("the composed-shot flags belong to a headless capture and never leak into the windowed game") {
    // A headless --gear run: the stage is cleared, the voice band is the
    // street's (no --sheet=gear), the crosshair keeps its verbs.
    render::SmokeRunConfig run;
    run.gear = true;
    render::applyCaptureStaging(run, false, true);
    CHECK(run.session.clearStage);
    CHECK_FALSE(run.session.holdVoiceBand);
    CHECK_FALSE(run.session.hideInteractPrompt);
    // --gear=X --case-watch is the windowed game replaying a drive: nothing.
    run = render::SmokeRunConfig{};
    run.gear = true;
    render::applyCaptureStaging(run, true, false);
    CHECK_FALSE(run.session.clearStage);
    CHECK_FALSE(run.session.holdVoiceBand);
    CHECK_FALSE(run.session.hideInteractPrompt);
    CHECK(run.session.figureOrbitDegrees == 0.0F);
    // A bare --sheet=gear typed with no script is windowed play: nothing.
    run = render::SmokeRunConfig{};
    render::applyCaptureStaging(run, true, false);
    CHECK_FALSE(run.session.holdVoiceBand);
    CHECK_FALSE(run.session.hideInteractPrompt);
    // --gear=guard --sheet=gear --yaw=180, captured: the look at yourself,
    // and the yaw is the orbit round the figure, not the body's facing.
    run = render::SmokeRunConfig{};
    run.gear = true;
    run.session.spawnYaw = granadad::sim::angle_from_degrees(180);
    run.session.spawnYawGiven = true;
    render::applyCaptureStaging(run, true, true);
    CHECK(run.session.clearStage);
    CHECK(run.session.holdVoiceBand);
    CHECK(run.session.hideInteractPrompt);
    CHECK(run.session.figureOrbitDegrees == doctest::Approx(180.0F));
    CHECK_FALSE(run.session.spawnYawGiven);
}

TEST_CASE("a gear frame that ends on a blow skips the at-rest settle; a loadout frame keeps it") {
    const std::filesystem::path dir = granadad::testing::scratchPath("granadad-settle");
    std::filesystem::create_directories(dir);
    render::SmokeRunConfig run;
    run.gear = true;
    run.gearEnd = "reach";
    run.screenshot = dir / "reach.png";
    render::SmokeRunResult played = play(run);
    INFO(played.summary);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.settleStepsRun == 0);
    run.gearEnd = "light";
    run.screenshot = dir / "light.png";
    played = play(run);
    INFO(played.summary);
    CHECK_FALSE(played.scriptFellShort());
    CHECK(played.settleStepsRun == render::kCaptureRestSteps);
    // And a run that took no picture settles nothing at all.
    run.screenshot.clear();
    played = play(run);
    CHECK(played.settleStepsRun == 0);
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
}

TEST_CASE("clearStage holds the crowd off the lens: nobody of the ward within three tiles of the eye") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 9 * 3600;
    config.timeOfDayGiven = true;
    render::Session open(config);
    config.clearStage = true;
    render::Session staged(config);
    for (int i = 0; i < 120; ++i) {
        open.step(granadad::sim::MoveInput{});
        staged.step(granadad::sim::MoveInput{});
    }
    const auto near = [](const render::Session& session) {
        const std::vector<granadad::render3d::ActorInstance> bodies =
            granadad::render3d::actorInstances(session, session.camera(), {});
        const render::Camera eye = session.camera();
        int count = 0;
        for (const granadad::render3d::ActorInstance& body : bodies) {
            const float dx = body.instance.position.x - eye.x;
            const float dy = body.instance.position.z - eye.y;
            if (dx * dx + dy * dy < 9.0F) {
                ++count;
            }
        }
        return count;
    };
    // The same sim either way (render-only): the staged session's people
    // stand where the open one's do; only the drawing differs.
    CHECK(near(staged) == 0);
    CHECK(near(open) >= near(staged));
    CHECK(open.people().actors().size() == staged.people().actors().size());
}

TEST_CASE("E does not talk to a man trading blows with you, and the crosshair offers no verb over him") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 14 * 3600;
    config.timeOfDayGiven = true;
    render::Session session(config);
    session.stepMany(granadad::sim::MoveInput{}, 60);
    const granadad::sim::Actor* ox = nullptr;
    for (const granadad::sim::Actor& actor : session.tavern().actors()) {
        if (actor.present() && actor.name() == "Ox Gullbane") {
            ox = &actor;
        }
    }
    REQUIRE(ox != nullptr);
    const std::int32_t oxId = ox->id();
    // A tile south of him, facing north onto him.
    session.placeBodyAt(ox->tileX(), ox->tileY() + 1, ox->band());
    session.body().setYaw(granadad::sim::kFacingNorth);
    session.body().setPitch(0);
    session.step(granadad::sim::MoveInput{});
    // Before a blow: he is somebody to talk to.
    CHECK(session.interactTarget().verb == "TALK");
    session.punch();
    bool fighting = false;
    for (const granadad::sim::Fighter& fighter : session.tavern().currentFight()) {
        fighting = fighting || fighter.actorId == oxId;
    }
    REQUIRE(fighting);
    // In the fight: no verb over him, and E refuses out loud.
    CHECK(session.interactTarget().verb.empty());
    session.interact();
    CHECK_FALSE(session.talking());
    CHECK(session.lastMessage() == "NOT WHILE THEY ARE SWINGING AT YOU.");
}

TEST_CASE("Phase 11 --spell scripted lines land every showcase beat and reject unknown modes") {
    for (const char* mode : {"light-before", "light", "heal", "bolt", "calm", "frenzy", "all"}) {
        CAPTURE(mode);
        render::SmokeRunConfig run;
        run.spell = true;
        run.spellMode = mode;
        const render::SmokeRunResult played = play(run);
        INFO(played.summary);
        CHECK(played.ok);
        CHECK_FALSE(played.scriptFellShort());
    }
    // S2: an unknown --spell=<unknown> mode must fail loudly rather than running "all".
    render::SmokeRunConfig bogus;
    bogus.spell = true;
    bogus.spellMode = "not-a-real-mode";
    const render::SmokeRunResult rejected = play(bogus);
    CHECK_FALSE(rejected.spellResult.modeValid);
    CHECK(rejected.scriptFellShort());
}
