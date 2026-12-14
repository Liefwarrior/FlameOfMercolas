// The bloodletter trail: the leads, the dead ends, and the ward's nerve.
//
//   RAWS   the owner's casebook.json on its own -- that it loads, that the
//          trail is connected, and that the dead ends are dead on purpose.
//   WORLD  every lead's site checked against the BAKED DOCKS. A coordinate
//          lifted out of a generator script is a claim, and a claim about
//          where a building is belongs in the build gate, not in a comment.
//   PLAY   the whole trail walked through the key a player presses.

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/barks.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/contract.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/legend.hpp"
#include "granadad/sim/questline.hpp"
#include "granadad/sim/tile_query.hpp"

using namespace granadad::sim;
namespace content = granadad::content;
namespace render = granadad::render;

namespace {

[[nodiscard]] const CasebookRaws& raws() {
    static const CasebookRaws loaded = CasebookRaws::load(content::contentDir());
    return loaded;
}

}  // namespace

// ===========================================================================
// RAWS
// ===========================================================================

TEST_CASE("the casebook loads the owner's own trail, and every lead is reachable from the hook") {
    const CasebookRaws& file = raws();
    REQUIRE(file.loaded());
    CHECK(file.leads().size() >= 10);
    CHECK_FALSE(file.title().empty());
    CHECK_FALSE(file.hook().empty());

    // EXACTLY ONE LEAD STARTS OPEN. Two would be two games; none would be a
    // game with no way into it, which is the failure mode a data-driven trail
    // has and a hard-coded one does not.
    std::int32_t starts = 0;
    for (const Lead& lead : file.leads()) {
        starts += lead.start ? 1 : 0;
    }
    CHECK(starts == 1);

    // EVERY `opens` NAMES A LEAD THAT EXISTS. A typo here is a branch of the
    // trail that silently never appears, and nothing on screen would say so.
    for (const Lead& lead : file.leads()) {
        for (const std::string& id : lead.opens) {
            INFO("lead " << lead.id << " opens " << id);
            CHECK(file.indexOf(id) >= 0);
        }
        // And no lead opens itself, which would be a loop with no exit.
        CHECK(std::find(lead.opens.begin(), lead.opens.end(), lead.id) == lead.opens.end());
    }

    // AND EVERY LEAD IS REACHABLE FROM THE ONE THAT STARTS OPEN. Walked as a
    // graph rather than eyeballed: an unreachable lead is authored content the
    // player can never see, and the file is exactly the shape where that
    // happens by accident.
    std::vector<bool> reached(file.leads().size(), false);
    std::vector<std::int32_t> frontier;
    for (std::size_t i = 0; i < file.leads().size(); ++i) {
        if (file.leads()[i].start) {
            reached[i] = true;
            frontier.push_back(static_cast<std::int32_t>(i));
        }
    }
    while (!frontier.empty()) {
        const std::int32_t at = frontier.back();
        frontier.pop_back();
        for (const std::string& id : file.leads()[static_cast<std::size_t>(at)].opens) {
            const std::int32_t next = file.indexOf(id);
            if (next >= 0 && !reached[static_cast<std::size_t>(next)]) {
                reached[static_cast<std::size_t>(next)] = true;
                frontier.push_back(next);
            }
        }
    }
    for (std::size_t i = 0; i < reached.size(); ++i) {
        INFO("unreachable lead: " << file.leads()[i].id);
        CHECK(reached[i]);
    }

    // THE DEAD ENDS ARE DEAD ON PURPOSE, and the flag agrees with the fact. A
    // lead marked deadEnd that opens something is a mislabelled clue; a lead
    // that opens nothing without the flag is a trail that stops with no notice.
    std::int32_t deadEnds = 0;
    for (const Lead& lead : file.leads()) {
        INFO("lead " << lead.id);
        if (lead.deadEnd) {
            CHECK(lead.opens.empty());
            ++deadEnds;
        } else if (lead.opens.empty()) {
            // The only lead allowed to open nothing without being a dead end is
            // the one that ends the surface trail. PHASE 15 F1: it ENDS the
            // trail and turns the outfall round; the case closes in the Parlour.
            CHECK(lead.endsTrail);
        }
    }
    // At least two, because "clues, witnesses, dead ends" is the brief and one
    // dead end is an accident rather than a design.
    CHECK(deadEnds >= 2);

    // EXACTLY ONE ENDS IT, and none closes it: the case closes under the ward
    // (PHASE 15 F1), not on a lead.
    std::int32_t enders = 0;
    std::int32_t closers = 0;
    for (const Lead& lead : file.leads()) {
        enders += lead.endsTrail ? 1 : 0;
        closers += lead.close ? 1 : 0;
    }
    CHECK(enders == 1);
    CHECK(closers == 0);

    // Every lead has words. A blank clue is a walk across the district for
    // nothing, and it would look exactly like a lead that had not been found.
    for (const Lead& lead : file.leads()) {
        INFO("lead " << lead.id);
        CHECK_FALSE(lead.place.empty());
        CHECK_FALSE(lead.what.empty());
        CHECK_FALSE(lead.found.empty());
        CHECK_FALSE(lead.detail.empty());
        // The clue is one HUD line's worth. The message row clips, and a clue
        // that arrives clipped is a clue the player did not get.
        CHECK(lead.found.size() < 96);
        CHECK(lead.dread > 0);
    }
}

TEST_CASE("casebook_more.json lands: what it says of a lead is what the sim reads, and a null drops a field") {
    // content/ only gets new files, so casebook.json is as it shipped and the
    // Phase 15 rewrites (the Outfall turning around, the Hold ending the trail
    // instead of closing the case) sit in casebook_more.json, laid over it by
    // lead id. If that page stopped parsing or stopped landing the old trail
    // would come back with nothing saying so.
    const std::filesystem::path page = content::contentDir() / "raws" / "quests" / "casebook_more.json";
    std::ifstream in(page, std::ios::binary);
    REQUIRE(in);
    const nlohmann::json more = nlohmann::json::parse(in, nullptr, false);
    REQUIRE(more.is_object());
    const CasebookRaws& file = raws();
    std::int32_t fields = 0;
    for (const nlohmann::json& later : more["leads"]) {
        const std::int32_t at = file.indexOf(later["id"].get<std::string>());
        REQUIRE(at >= 0);
        const Lead& lead = file.leads()[static_cast<std::size_t>(at)];
        INFO("lead: ", lead.id);
        const auto text = [&later](const char* key) { return foldToAscii(later[key].get<std::string>()); };
        const auto flag = [&later](const char* key) { return later[key].is_boolean() && later[key].get<bool>(); };
        for (const auto& [key, value] : later.items()) {
            INFO("field: ", key);
            if (key == "detail") {
                CHECK(lead.detail == text("detail"));
            } else if (key == "found") {
                CHECK(lead.found == text("found"));
            } else if (key == "reopenedBy") {
                CHECK(lead.reopenedBy == text("reopenedBy"));
            } else if (key == "reopenFound") {
                CHECK(lead.reopenFound == text("reopenFound"));
            } else if (key == "reopenDetail") {
                CHECK(lead.reopenDetail == text("reopenDetail"));
            } else if (key == "seam") {
                CHECK(lead.seam == text("seam"));
            } else if (key == "endsTrail") {
                CHECK(lead.endsTrail == flag("endsTrail"));
            } else if (key == "close") {
                CHECK(lead.close == flag("close"));  // a null is false: the field's gone
            } else {
                continue;  // `book` and the like are the Godot page's, not the sim's
            }
            ++fields;
        }
    }
    CHECK(fields > 0);
    // the Hold, by name: it ends the surface trail and no longer closes the case
    const std::int32_t hold = file.indexOf("drowned-hold");
    REQUIRE(hold >= 0);
    CHECK(file.leads()[static_cast<std::size_t>(hold)].endsTrail);
    CHECK_FALSE(file.leads()[static_cast<std::size_t>(hold)].close);
    CHECK(file.leads()[static_cast<std::size_t>(file.indexOf("the-outfall"))].reopenedBy == "drowned-hold");
}

TEST_CASE("the dread bands rise, and name the ward's nerve at every score") {
    const CasebookRaws& file = raws();
    REQUIRE(file.dreadBands().size() >= 3);
    // Ascending, and the first one covers zero -- so there is never a score
    // with no label, which would put a blank in the middle of a HUD row.
    CHECK(file.dreadBands().front().at == 0);
    for (std::size_t i = 1; i < file.dreadBands().size(); ++i) {
        CHECK(file.dreadBands()[i].at > file.dreadBands()[i - 1].at);
    }
    CHECK_FALSE(file.dreadLabel(0).empty());
    CHECK_FALSE(file.dreadLabel(100).empty());
    CHECK(file.dreadLabel(0) != file.dreadLabel(100));

    // AND THE TRAIL CAN ACTUALLY REACH THE TOP BAND. A band nobody can get to
    // is a string in a file. Every lead's dread added up has to clear it.
    std::int32_t total = 0;
    for (const Lead& lead : file.leads()) {
        total += lead.dread;
    }
    CHECK(total >= file.dreadBands().back().at);
}

// ===========================================================================
// WORLD
// ===========================================================================

TEST_CASE("every lead stands somewhere a body can stand in the baked Docks") {
    // THE COORDINATES ARE A CLAIM AND THIS IS WHERE IT IS CHECKED.
    //
    // casebook.json's sites are the tile coordinates of the map's own authored
    // `script_anchor` markers -- clue_c1_mission_backroom and its neighbours in
    // tools/scripts/gen_docks_surface.py -- converted by the one documented
    // rule (local + 32, local z + 8). Markers are not carried in the baked
    // TROJSAV, so nothing at run time can re-derive them; what CAN be checked,
    // and is checked here, is that each one lands on a cell of the real world
    // that a body could be standing on when it looks.
    //
    // docks.hpp's own kPlaces table was lifted from the same generator and is
    // pinned the same way. This is that precedent, applied.
    const content::World world = content::loadWorldFile(content::bakedMap(docks::kWorldName));
    const TileQuery tiles(world);
    const CasebookRaws& file = raws();
    REQUIRE(file.loaded());

    for (const Lead& lead : file.leads()) {
        INFO("lead " << lead.id << " at (" << lead.site.x << ',' << lead.site.y << ",z"
                     << lead.site.band << ')');
        CHECK(tiles.inBounds(lead.site.x, lead.site.y, lead.site.band));
        // STANDABLE WITHIN THE LOOK RANGE. The anchor itself is sometimes the
        // counter, the flagstone or the sagging floor -- a solid cell by
        // design. What has to be true is that a body can get within
        // kLookRangeTiles of it, which is the rule Casebook::look applies.
        bool standable = false;
        for (std::int32_t dy = -kLookRangeTiles; dy <= kLookRangeTiles && !standable; ++dy) {
            for (std::int32_t dx = -kLookRangeTiles; dx <= kLookRangeTiles; ++dx) {
                if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) > kLookRangeTiles) {
                    continue;
                }
                if (tiles.standable(lead.site.x + dx, lead.site.y + dy, lead.site.band)) {
                    standable = true;
                    break;
                }
            }
        }
        CHECK(standable);
    }

    // AND NO TWO LEADS SHARE A SPOT. Two clues within one look of each other
    // means the second is unreachable: look() takes the nearest and the nearer
    // one would answer every time.
    const std::vector<Lead>& leads = file.leads();
    for (std::size_t i = 0; i < leads.size(); ++i) {
        for (std::size_t j = i + 1; j < leads.size(); ++j) {
            if (leads[i].site.band != leads[j].site.band) {
                continue;
            }
            const std::int32_t dx = leads[i].site.x - leads[j].site.x;
            const std::int32_t dy = leads[i].site.y - leads[j].site.y;
            const std::int32_t distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
            INFO(leads[i].id << " and " << leads[j].id << " are " << distance << " apart");
            CHECK(distance > kLookRangeTiles);
        }
    }
}

// ===========================================================================
// THE TRAIL
// ===========================================================================

TEST_CASE("you cannot read a clue nobody has pointed you at") {
    // THE DESIGN LAW, TESTED. Gazetteer section 5.3: the gate is knowing WHERE
    // to ask. So a player who walks the whole district on day one collects
    // nothing -- every site but the first reads as an ordinary corner of the
    // ward until somebody has named it.
    Casebook notes;
    notes.begin(raws());
    const std::vector<Lead>& leads = raws().leads();

    std::int32_t start = -1;
    for (std::size_t i = 0; i < leads.size(); ++i) {
        if (leads[i].start) {
            start = static_cast<std::int32_t>(i);
        }
    }
    REQUIRE(start >= 0);

    for (std::size_t i = 0; i < leads.size(); ++i) {
        if (static_cast<std::int32_t>(i) == start) {
            continue;
        }
        const Lead& lead = leads[i];
        const LookResult saw = notes.look(lead.site.x, lead.site.y, lead.site.band);
        INFO("standing on " << lead.id);
        CHECK_FALSE(saw.found);
        // And the ward's nerve did not move, because nothing was learned.
        CHECK(notes.dread() == 0);
    }
    CHECK(notes.readCount() == 0);
}

TEST_CASE("the trail is walked end to end, and the dead ends cost a walk and pay a clue") {
    Casebook notes;
    notes.begin(raws());
    const std::vector<Lead>& leads = raws().leads();

    // WALK IT. Repeatedly: look at every lead the book currently holds open,
    // which is exactly what a player does -- go where the last clue pointed.
    // Bounded by the lead count, so a trail with a cycle in it fails rather
    // than hanging the suite.
    std::int32_t rounds = 0;
    // What the walk itself has read so far -- the test's own count, so the line
    // a look gives is checked against the AUTHORED raws, never the book's own
    // foundText().
    std::vector<bool> readSoFar(leads.size(), false);
    std::int32_t reopenReads = 0;
    // PHASE 15: a dead end that reopens once `drowned-hold` is read (`the-outfall`)
    // takes one extra look to turn Followed and open its seam.
    while (notes.nextOpen() >= 0 && rounds <= static_cast<std::int32_t>(leads.size()) + 2) {
        const std::int32_t at = notes.nextOpen();
        const Lead& lead = leads[static_cast<std::size_t>(at)];
        const bool wasDeadEnd = notes.deadEndNow(at);
        const std::int32_t by = lead.reopenedBy.empty() ? -1 : raws().indexOf(lead.reopenedBy);
        const bool turned = by >= 0 && readSoFar[static_cast<std::size_t>(by)];
        const std::string& authored =
            turned && !lead.reopenFound.empty() ? lead.reopenFound : lead.found;
        const LookResult saw = notes.look(lead.site.x, lead.site.y, lead.site.band);
        INFO("looking at " << lead.id);
        CHECK(saw.found);
        CHECK(saw.lead == at);
        CHECK(!authored.empty());
        CHECK(saw.line == authored);
        if (turned) {
            ++reopenReads;
        }
        if (wasDeadEnd) {
            CHECK(saw.opened == 0);
        }
        readSoFar[static_cast<std::size_t>(at)] = true;
        ++rounds;
    }
    // The Outfall was read twice: cold, then again in its reopened words.
    CHECK(reopenReads == 1);
    CHECK(notes.nextOpen() == -1);

    // EVERY LEAD READ, and the surface trail's over -- but the case ISN'T
    // closed. PHASE 15 F1: that happens in the Parlour, under the ward.
    CHECK(notes.readCount() == static_cast<std::int32_t>(leads.size()));
    CHECK_FALSE(notes.closed());
    // PHASE 15: `the-outfall` turns Followed once `drowned-hold` reopens it,
    // leaving the remaining cold dead end(s) plus the closing lead.
    CHECK(notes.coldCount() >= 2);
    CHECK(notes.seamOpen("dungeon_seam_outfall"));
    // The ward is frightened by the end of it, and the label says so.
    CHECK(notes.dread() >= raws().dreadBands().back().at);
    CHECK(raws().dreadLabel(notes.dread()) == raws().dreadBands().back().label);

    // AND A SECOND LOOK CHANGES NOTHING. A player who comes back to a site to
    // re-read what they found gets it, and the ward's nerve does not move
    // again -- which is what stops a trail being farmable.
    const std::int32_t dread = notes.dread();
    const Lead& first = leads.front();
    const LookResult again = notes.look(first.site.x, first.site.y, first.site.band);
    CHECK_FALSE(again.found);
    CHECK(again.line == first.found);
    CHECK(notes.dread() == dread);
}

TEST_CASE("a dead end goes in the book struck through, and a followed lead does not") {
    Casebook notes;
    notes.begin(raws());
    const std::vector<Lead>& leads = raws().leads();

    std::int32_t rounds = 0;
    while (notes.nextOpen() >= 0 && rounds <= static_cast<std::int32_t>(leads.size()) + 2) {
        const std::int32_t at = notes.nextOpen();
        const Lead& lead = leads[static_cast<std::size_t>(at)];
        const bool turned = notes.reopened(at);
        (void)notes.look(lead.site.x, lead.site.y, lead.site.band);
        CHECK(notes.state(at) ==
              (notes.deadEndNow(at)
                   ? LeadState::Cold
                   : ((lead.opens.empty() && !turned) ? LeadState::Cold : LeadState::Followed)));
        ++rounds;
    }
    // The lead that ends the trail opens nothing, so it too reads Cold -- which
    // is correct and is why `closed()` is a separate fact from a lead's state.
    // (And closed() waits for the Parlour now, PHASE 15 F1.)
    CHECK_FALSE(notes.closed());
}

// ===========================================================================
// PLAY
// ===========================================================================

TEST_CASE("the look key finds the body, and the district's other corners stay quiet") {
    const CasebookRaws& file = raws();
    const std::int32_t mission = file.indexOf("mission-backroom");
    REQUIRE(mission >= 0);
    const LeadSite site = file.leads()[static_cast<std::size_t>(mission)].site;

    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    config.spawnX = site.x;
    config.spawnY = site.y;
    config.spawnBand = site.band;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);

    // The case is live from the first frame -- see the first-run card.
    REQUIRE(session.casebook().active());
    CHECK(session.casebook().readCount() == 0);
    CHECK(session.casebook().nextOpen() == mission);

    // Q, and the body is in the book.
    session.examine();
    CHECK(session.casebook().readCount() == 1);
    CHECK(session.casebook().state(mission) == LeadState::Followed);
    CHECK(session.casebook().dread() > 0);
    // The clue itself is the message, whole.
    INFO(session.lastMessage());
    CHECK(session.lastMessage() ==
          raws().leads()[static_cast<std::size_t>(mission)].found);

    // AND THE HUD SAYS SO, ON ONE ROW, ON AN EDGE.
    // And the CASE row is where the count went: one read, and the denominator
    // has jumped because three new leads went in the book.
    const std::string row = session.caseLine();
    REQUIRE_FALSE(row.empty());
    CHECK(row.substr(0, 6) == "CASE 1");
    CHECK(row.find("/4") != std::string::npos);
    CHECK(row.find(" > ") != std::string::npos);
    CHECK(row.find('\n') == std::string::npos);
    CHECK(row.size() <= 40);

    // Pressing it again on the same spot re-reads the note and moves nothing.
    const std::int32_t dread = session.casebook().dread();
    session.examine();
    CHECK(session.casebook().dread() == dread);
}

TEST_CASE("the casebook opens as the Journal tile of the tiled Menu, which covers the middle of the screen on purpose") {
    // MORROWIND ROUND: THIS CASE'S OWN CLAIM IS INVERTED FROM WHAT IT USED TO
    // BE, AND THAT IS DELIBERATE -- read menu_view.hpp's own header before
    // touching this case again. The casebook used to be one of #85's six
    // single-panel pages and shared drawDialogue's centre-clear guarantee
    // with a live conversation; it is now the Journal tile of a
    // Morrowind-style tiled OVERVIEW (Character/Map/Letters/Journal, all
    // drawn at once), and that overview is EXEMPT from the centre-clear rule
    // on purpose -- "there is nobody TO look at while it is up", the same
    // reason Oblivion's and Skyrim's own full-screen inventory covers it too.
    // A live conversation is NOT exempt and never will be; see
    // test_render.cpp's/test_tavern_render.cpp's own "leaves the centre of
    // the screen alone" cases for that half of the claim, still true,
    // still unchanged.
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);

    // A Session built without SessionConfig::openingPage starts with the notes
    // down; Menu is what a player presses.
    CHECK_FALSE(session.casebookOpen());
    session.toggleCasebook();
    REQUIRE(session.casebookOpen());
    const render::DialogueViewState view = session.dialogueView();
    CHECK(view.open);
    CHECK(view.speaker == "THE CASEBOOK");
    CHECK_FALSE(view.topics.empty());
    // The one lead you start with, and the hook above it.
    CHECK(view.topics.size() == 1);
    CHECK_FALSE(view.line.empty());

    // THE CENTRE OF THE SCREEN NO LONGER STAYS EMPTY WITH IT OPEN -- draw the
    // frame with the tiled Menu up and with it down, and require that the
    // exclusion rectangle ACTUALLY DIFFERS: proof the tiled overview is
    // really drawing over the middle of the screen and not merely permitted
    // to.
    render::Framebuffer withBook(config.width, config.height);
    session.drawFrame(withBook);
    session.toggleCasebook();
    REQUIRE_FALSE(session.casebookOpen());
    render::Framebuffer without(config.width, config.height);
    session.drawFrame(without);
    const render::CentreRect centre = render::hudCentreRect(config.width, config.height);
    bool anyDiffer = false;
    for (int y = centre.y0; y < centre.y1 && !anyDiffer; ++y) {
        for (int x = centre.x0; x < centre.x1; ++x) {
            if (withBook.pixels()[withBook.index(x, y)] != without.pixels()[without.index(x, y)]) {
                anyDiffer = true;
                break;
            }
        }
    }
    CHECK(anyDiffer);
}

// ===========================================================================
// THE LONG GAME
// ===========================================================================

TEST_CASE("the ward has no opinion of a man who arrived this morning") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);

    const Legend fresh = session.legend();
    CHECK(fresh.totalRungs() == 0);
    CHECK(fresh.title() == "NOBODY");
    // And the row is empty rather than saying NOBODY on the HUD, because a
    // corner of the screen telling you that you are nobody every frame is not
    // information.
    CHECK(session.legendLine().empty());
    // No rung, no boon.
    CHECK(fresh.picksPerSetBonus() == 0);
    CHECK(fresh.lookRangeBonus() == 0);
    CHECK(fresh.pricePercent() == 0);
}

TEST_CASE("working the trail is what the Flame's track is made of, and it pays a rung") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);

    const std::int32_t before = session.legend().row(LegendTrack::Flame).score;
    // Walk the whole trail through the simulation, standing at each site the
    // book has open -- the same call Session::examine makes.
    const std::vector<Lead>& leads = raws().leads();
    std::int32_t rounds = 0;
    while (session.casebook().nextOpen() >= 0 &&
           rounds <= static_cast<std::int32_t>(leads.size()) + 2) {
        const std::int32_t at = session.casebook().nextOpen();
        const Lead& lead = leads[static_cast<std::size_t>(at)];
        (void)session.casebook().look(lead.site.x, lead.site.y, lead.site.band);
        ++rounds;
    }
    // The surface trail's walked to its end (PHASE 15 F1: that's the grate
    // opening, not the case closing -- the Parlour closes it).
    REQUIRE(session.casebook().nextOpen() == -1);
    REQUIRE(session.casebook().seamOpen("dungeon_seam_outfall"));

    const Legend after = session.legend();
    CHECK(after.row(LegendTrack::Flame).score > before);
    CHECK(after.row(LegendTrack::Flame).rung > 0);
    CHECK(after.totalRungs() > 0);
    CHECK(after.title() != "NOBODY");
    CHECK_FALSE(session.legendLine().empty());

    // A DEAD END PAYS TOO, AND THAT IS THE DESIGN. Walking to the King's Bond
    // to find the struck line never came there is the Flame's own work; a
    // system that paid nothing for it would be a system telling the player not
    // to look. Four against six -- less than a lead that opened something, and
    // never nothing.
    CHECK(session.casebook().coldCount() >= 2);
}

TEST_CASE("the five tracks are five different people, and the titles never collide") {
    // Every rung of every track has a name, none of them is blank, and no two
    // tracks share one -- otherwise the HUD could tell two different players
    // the ward calls them the same thing for opposite lives.
    std::set<std::string> seen;
    for (std::int32_t t = 0; t < static_cast<std::int32_t>(kLegendTracks); ++t) {
        const LegendTrack track = static_cast<LegendTrack>(t);
        CHECK_FALSE(legendTrackName(track).empty());
        for (std::int32_t rung = 1; rung <= kLegendRungs; ++rung) {
            const std::string title(legendTitle(track, rung));
            INFO(legendTrackName(track) << " rung " << rung << " = " << title);
            CHECK_FALSE(title.empty());
            CHECK(title != "NOBODY");
            CHECK(seen.insert(title).second);
        }
        // Rung zero is the same for all five: the ward has not noticed you.
        CHECK(legendTitle(track, 0) == "NOBODY");
    }
    // And the thresholds climb, so a rung is always harder than the last.
    for (std::int32_t i = 1; i < kLegendRungs; ++i) {
        CHECK(kLegendThresholds[i] > kLegendThresholds[i - 1]);
    }
}

TEST_CASE("the trail is walked across the real district, on foot, by the router") {
    // THE CLAIM THIS FILE'S `WORLD` CASE CANNOT MAKE. That one proves a body
    // could stand near every site; this one proves a body can WALK to them from
    // the authored spawn, through the district's own breadth-first router, with
    // no teleport anywhere in the path. A coordinate that is standable and
    // walled off from the quay is a lead nobody can reach.
    render::SmokeRunConfig run;
    run.session.contentDir = content::contentDir();
    run.trail = true;
    run.session.timeOfDay = 9 * 3600;
    run.steps = 0;
    run.stamp = false;

    const render::SmokeRunResult played = render::runSmoke(run);
    INFO(played.summary);
    // EVERY SITE IT WALKED TO, IT READ. The two differing means the walk got
    // near a lead and could not get near enough, which is the failure a drifted
    // coordinate produces and the one this run exists to catch.
    CHECK(played.trailRead == played.trailWalked);
    CHECK(played.trailWalked >= 6);
    CHECK(played.ok);
    CHECK(played.summary.find("unreached=0") != std::string::npos);
    // AND IT GETS TO THE END OF THE SURFACE TRAIL ON FOOT -- which, PHASE 15
    // F1, leaves the case open: it closes in the Parlour, under the ward.
    CHECK(played.summary.find("closed=no") != std::string::npos);
    // The ward is frightened by then, and the Flame's track has paid a rung.
    CHECK(played.summary.find("dread=0 ") == std::string::npos);
    CHECK(played.summary.find("called=NOBODY") == std::string::npos);
}

TEST_CASE("a casebook row fits the column it is drawn in") {
    // THE ROW IS THREE COLUMNS WIDE AND THAT IS A MEASUREMENT, not a taste:
    // dialogue_view.hpp sized the grid on Master Venn's twelve topics. The
    // first S10 capture shipped "1 ? MISSION OF." because the casebook handed
    // it the full place name. Every lead carries an authored short name and
    // this is where the length of it is enforced.
    //
    // Fourteen: the two-character state marker plus twelve of name, which is
    // what a column holds at 640x360 before clipToWidth starts cutting.
    for (const Lead& lead : raws().leads()) {
        INFO("lead " << lead.id << " short '" << lead.brief << "'");
        CHECK_FALSE(lead.brief.empty());
        CHECK(lead.brief.size() <= 12);
        // And it is a NAME, not a truncation: no trailing full stop, which is
        // what an automatic cut leaves behind.
        CHECK(lead.brief.back() != '.');
    }
}

// ===========================================================================
// TASK #82: THE JOURNAL -- DATED, AND CROSS-REFERENCED
// ===========================================================================

TEST_CASE("openedBy answers the reverse of opens, and the trail's own convergence shows in it") {
    const CasebookRaws& file = raws();
    const std::int32_t start = file.indexOf("mission-backroom");
    REQUIRE(start >= 0);
    // THE LEAD THAT STARTS THE CASE HAS NO OPENER.
    CHECK(file.openedBy(start).empty());

    // EVERY OTHER LEAD'S OPENERS ARE EXACTLY THE LEADS WHOSE OWN `opens`
    // NAME IT -- walked the other direction off the identical arrays the
    // RAWS test above already proves are internally consistent.
    for (std::size_t i = 0; i < file.leads().size(); ++i) {
        for (const std::int32_t opener : file.openedBy(static_cast<std::int32_t>(i))) {
            const Lead& parent = file.leads()[static_cast<std::size_t>(opener)];
            INFO("lead " << file.leads()[i].id << " claims opener " << parent.id);
            CHECK(std::find(parent.opens.begin(), parent.opens.end(), file.leads()[i].id) !=
                  parent.opens.end());
        }
    }

    // THE CONVERGENCE ITSELF: four separate leads all point at the Drowned
    // Hold -- the file header's own claim, made checkable -- and openedBy is
    // the one place in this build that can say so back.
    const std::int32_t hold = file.indexOf("drowned-hold");
    REQUIRE(hold >= 0);
    CHECK(file.openedBy(hold).size() == 4);
}

TEST_CASE("a lead's dateline is stamped once, when it goes in the book, and never moves again") {
    Casebook notes;
    notes.begin(raws(), 100);
    const std::int32_t start = notes.nextOpen();
    REQUIRE(start >= 0);
    // THE START LEAD IS DATED AT begin()'s OWN CLOCK.
    CHECK(notes.heardAt(start) == 100);
    // A LEAD NOT YET IN THE BOOK HAS NO DATE.
    const std::int32_t farAway = raws().indexOf("drowned-hold");
    REQUIRE(farAway >= 0);
    CHECK(notes.heardAt(farAway) == -1);

    const Lead& lead = raws().leads()[static_cast<std::size_t>(start)];
    const LookResult saw = notes.look(lead.site.x, lead.site.y, lead.site.band, 500);
    REQUIRE(saw.found);
    REQUIRE(saw.opened > 0);
    // EVERYTHING IT OPENED IS DATED AT THE MOMENT IT WAS OPENED -- 500, not
    // 100 and not 0.
    for (const std::string& id : lead.opens) {
        const std::int32_t opened = raws().indexOf(id);
        REQUIRE(opened >= 0);
        CHECK(notes.heardAt(opened) == 500);
    }

    // AND RE-READING THE START LEAD DOES NOT MOVE ITS OWN DATE. A detective's
    // log dates the day the note was written, not the day it is reread --
    // see heardAt()'s own comment.
    (void)notes.look(lead.site.x, lead.site.y, lead.site.band, 999);
    CHECK(notes.heardAt(start) == 100);
}

TEST_CASE("the casebook's own dateline names when a lead was heard, and what pointed to it") {
    // Q's look() only lands within kLookRangeTiles of the lead's own site --
    // see "the look key finds the body, and the district's other corners
    // stay quiet" above, which spawns the same way. Without this the player
    // starts at the general Docks spawn, tens of tiles from the Mission, Q
    // finds nothing, and the start lead never leaves LeadState::Open -- which
    // is exactly the bug this test caught: `first.caseRef.find("OPENED ")`
    // passed for the wrong reason (it is a substring of the unconditional
    // "THE CASE OPENED HERE"), and nothing below it was real.
    const CasebookRaws& file = raws();
    const std::int32_t mission = file.indexOf("mission-backroom");
    REQUIRE(mission >= 0);
    const LeadSite site = file.leads()[static_cast<std::size_t>(mission)].site;

    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    config.spawnX = site.x;
    config.spawnY = site.y;
    config.spawnBand = site.band;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);

    // Q reads the start lead, which opens three more.
    session.examine();
    session.toggleCasebook();
    REQUIRE(session.casebookOpen());
    session.chooseVisibleTopic(0);
    const render::DialogueViewState first = session.dialogueView();
    INFO(first.caseRef);
    // DATED, in the "DAY N HH:MM" shape -- 8AM on the first day.
    CHECK(first.caseRef.substr(0, 4) == "DAY ");
    CHECK(first.caseRef.find("DAY 1 08:") != std::string::npos);
    // THE START LEAD HAS NO OPENER, and says so rather than leaving a blank.
    CHECK(first.caseRef.find("THE CASE OPENED HERE") != std::string::npos);
    // AND IT SAYS WHAT IT OPENED, since reading it followed something.
    CHECK(first.caseRef.find("OPENED ") != std::string::npos);

    // A LEAD IT OPENED NAMES IT BACK AS ITS OWN "FROM".
    REQUIRE(session.dialogueView().topics.size() > 1);
    session.chooseVisibleTopic(1);
    const render::DialogueViewState second = session.dialogueView();
    INFO(second.caseRef);
    CHECK(second.caseRef.find("FROM ") != std::string::npos);
    CHECK(second.caseRef.find("THE BODY") != std::string::npos);
}

// ===========================================================================
// TASK #82: THE LETTERS -- READ, ONCE EARNED
// ===========================================================================

TEST_CASE("the letters wait on the lead that reveals them, and speak in the writer's own name once it is") {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);

    // NOTHING TO READ YET. The page opens to an honest empty list rather
    // than refusing, exactly the way the casebook itself does before
    // anything has been heard.
    session.toggleLetters();
    REQUIRE(session.lettersOpen());
    CHECK(session.dialogueView().topics.empty());
    session.toggleLetters();
    REQUIRE_FALSE(session.lettersOpen());

    // WALK THE MISSION CLUSTER, through the simulation directly, until
    // mission-flagstones has actually been READ -- the same pattern every
    // other PLAY case in this file uses.
    const std::vector<Lead>& leads = raws().leads();
    const std::int32_t flagstones = raws().indexOf("mission-flagstones");
    REQUIRE(flagstones >= 0);
    int rounds = 0;
    while (session.casebook().state(flagstones) == LeadState::Unheard &&
           session.casebook().nextOpen() >= 0 &&
           rounds <= static_cast<int>(leads.size())) {
        const std::int32_t at = session.casebook().nextOpen();
        const Lead& lead = leads[static_cast<std::size_t>(at)];
        (void)session.casebook().look(lead.site.x, lead.site.y, lead.site.band);
        ++rounds;
    }
    if (session.casebook().state(flagstones) == LeadState::Open) {
        const Lead& lead = leads[static_cast<std::size_t>(flagstones)];
        (void)session.casebook().look(lead.site.x, lead.site.y, lead.site.band);
    }
    REQUIRE(session.casebook().state(flagstones) != LeadState::Unheard);
    REQUIRE(session.casebook().state(flagstones) != LeadState::Open);

    // AND NOW THE CASEBOOK ITSELF POINTS AT THEM.
    session.toggleCasebook();
    session.chooseVisibleTopic(1);
    CHECK(session.dialogueView().caseRef.find("L READS HIS LETTERS") != std::string::npos);
    session.toggleCasebook();

    session.toggleLetters();
    REQUIRE(session.lettersOpen());
    const render::DialogueViewState list = session.dialogueView();
    // MAELL'S THREE, told apart -- see dialogueView()'s own ordinal-labelling
    // note on why a shared name is not enough on its own.
    REQUIRE(list.topics.size() >= 3);
    int numbered = 0;
    for (const std::string& title : list.topics) {
        if (title.find('/') != std::string::npos) {
            ++numbered;
        }
    }
    CHECK(numbered == static_cast<int>(list.topics.size()));

    session.chooseVisibleTopic(0);
    const render::DialogueViewState read = session.dialogueView();
    CHECK(read.letter);
    CHECK_FALSE(read.speaker.empty());
    CHECK_FALSE(read.letterLines.empty());
    // THE WHOLE LETTER IS THERE TO PAGE THROUGH, not clipped to one screen's
    // worth -- see dialogue_view.cpp's own wrapping and paging.
    CHECK(read.letterLines.size() > 1);

    // ESC STEPS BACK TO THE LIST FIRST, not out of the page outright.
    session.closeConversation();
    CHECK(session.lettersOpen());
    CHECK(session.dialogueView().topics.size() == list.topics.size());
    // AND A SECOND ESC ACTUALLY CLOSES IT.
    session.closeConversation();
    CHECK_FALSE(session.lettersOpen());
}

TEST_CASE("a letter opens in the tiled Menu's Letters tile, which covers the middle of the screen on purpose") {
    // MORROWIND ROUND: SEE THE JOURNAL TILE'S OWN IDENTICALLY-INVERTED CASE
    // ABOVE for the full explanation. The Letters tile is part of the same
    // tiled overview the Journal tile is, and is exempt from the
    // centre-clear rule for the identical reason.
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);

    const std::vector<Lead>& leads = raws().leads();
    int rounds = 0;
    while (session.casebook().nextOpen() >= 0 &&
           rounds <= static_cast<int>(leads.size()) && !session.casebook().closed()) {
        const std::int32_t at = session.casebook().nextOpen();
        const Lead& lead = leads[static_cast<std::size_t>(at)];
        (void)session.casebook().look(lead.site.x, lead.site.y, lead.site.band);
        ++rounds;
    }
    // BY NOW THE WHOLE TRAIL IS READ, so every letter in the file has its
    // lead investigated -- proof this frame is of an actual document, not
    // of the empty title list.
    session.toggleLetters();
    REQUIRE(session.lettersOpen());
    REQUIRE_FALSE(session.dialogueView().topics.empty());
    session.chooseVisibleTopic(0);
    REQUIRE(session.dialogueView().letter);

    // THE INVERSE OF THE CASEBOOK'S OWN PROOF: draw with the page up and
    // with it down, and require the exclusion rectangle to ACTUALLY DIFFER --
    // the parchment palette is a different colour, and covering the middle
    // of the screen is a different rule than the one this page used to
    // prove.
    render::Framebuffer withLetter(config.width, config.height);
    session.drawFrame(withLetter);
    session.toggleLetters();
    REQUIRE_FALSE(session.lettersOpen());
    render::Framebuffer without(config.width, config.height);
    session.drawFrame(without);
    const render::CentreRect centre = render::hudCentreRect(config.width, config.height);
    bool anyDiffer = false;
    for (int y = centre.y0; y < centre.y1 && !anyDiffer; ++y) {
        for (int x = centre.x0; x < centre.x1; ++x) {
            if (withLetter.pixels()[withLetter.index(x, y)] != without.pixels()[without.index(x, y)]) {
                anyDiffer = true;
                break;
            }
        }
    }
    CHECK(anyDiffer);
}

TEST_CASE("ENTER on the Letters tile opens the row under the cursor, by the cursor that follows the focus") {
    // KIT POLISH. main.cpp's ENTER on the tiled Menu handed chooseTopic()
    // topicCursor() -- the CONVERSATION's cursor, 0 in a fresh session and
    // the last topic picked otherwise -- so on this tile it opened the first
    // letter whatever row was lit, and nothing at all once a conversation
    // had left that number past the shelf. Session::menuCursor() is the
    // cursor the arrows actually moved, routed by focus exactly as
    // moveTopicCursor() routes them; this is the press, through it.
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);

    const std::vector<Lead>& leads = raws().leads();
    int rounds = 0;
    while (session.casebook().nextOpen() >= 0 &&
           rounds <= static_cast<int>(leads.size()) && !session.casebook().closed()) {
        const std::int32_t at = session.casebook().nextOpen();
        const Lead& lead = leads[static_cast<std::size_t>(at)];
        (void)session.casebook().look(lead.site.x, lead.site.y, lead.site.band);
        ++rounds;
    }
    session.toggleLetters();
    REQUIRE(session.lettersOpen());
    REQUIRE(session.dialogueView().topics.size() >= 2);

    // THE SECOND LETTER BY ITS PRINTED NUMBER: the reference. ESC steps back
    // to the list and leaves the cursor on that row.
    session.chooseVisibleTopic(1);
    REQUIRE(session.dialogueView().letter);
    const std::vector<std::string> second = session.dialogueView().letterLines;
    session.closeConversation();
    REQUIRE(session.lettersOpen());
    REQUIRE_FALSE(session.dialogueView().letter);
    CHECK(session.dialogueView().cursor == 1);

    // THE SAME ROW BY ENTER. The focus-following cursor names it; the
    // conversation's cursor never moved off zero.
    CHECK(session.menuCursor() == 1);
    CHECK(session.topicCursor() == 0);
    session.chooseTopic(static_cast<std::size_t>(session.menuCursor()));
    REQUIRE(session.dialogueView().letter);
    CHECK(session.dialogueView().letterLines == second);
    session.closeConversation();

    // AND WHAT THE OLD PRESS OPENED: the first letter, which is a different
    // document -- so the old call was not a harmless way of saying the same
    // thing.
    session.chooseTopic(static_cast<std::size_t>(session.topicCursor()));
    REQUIRE(session.dialogueView().letter);
    CHECK(session.dialogueView().letterLines != second);
    session.closeConversation();
}

// ===========================================================================
// SHEETS BUILD: THE WORK, UNDER THE TRAIL
// ===========================================================================

TEST_CASE("the journal tile lists every live contract and every finished stage's log line under the leads") {
    // Session::journalWorkRows(), read through the tile the way a player
    // reads it: the board the HUD's contractLine already watches (ALL live
    // jobs, where that corner row only ever shows the soonest) and the
    // QuestJournal's own earned log lines, appended AFTER the leads so every
    // existing index into the list still means the lead it always meant.
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);

    // A QUIET JOURNAL ADDS NOTHING: with no job taken and no stage finished,
    // the topics are exactly the leads -- absence costs nothing.
    session.toggleCasebook();
    REQUIRE(session.casebookOpen());
    const std::size_t leads = session.casebook().known().size();
    REQUIRE(session.dialogueView().topics.size() == leads);

    // TAKE A JOB, off the same board runContractLine takes one off -- pure
    // already-hashed sim state, driven directly the way test_contract.cpp
    // drives it.
    DialogueDirector& talk = session.tavern().dialogue();
    ContractBoard& board = talk.contracts();
    if (board.day() < 0) {
        board.refresh(0, 1234U, talk.standings());
    }
    std::int32_t job = -1;
    for (const Contract& row : board.contracts()) {
        if (row.state == ContractState::Offered) {
            job = row.id;
            break;
        }
    }
    REQUIRE(job >= 0);
    REQUIRE(board.take(job) == TakeResult::Taken);

    // AND FINISH A STAGE, so the journal has a line to its name.
    REQUIRE(talk.quests().loaded());
    const Questline& line = talk.quests().lines().front();
    talk.journal().start(line.id);
    REQUIRE(talk.journal().advance(line));
    REQUIRE_FALSE(talk.journal().log().empty());

    const render::DialogueViewState view = session.dialogueView();
    REQUIRE(view.topics.size() == leads + 2);
    const std::string& work = view.topics[leads];
    INFO("work row: ", work);
    // The live job: its label, the have/want fraction contractLine() prints,
    // and the deadline in nights rather than a raw day index.
    CHECK(work.rfind("- ", 0) == 0);
    CHECK(work.find(board.find(job)->label) != std::string::npos);
    CHECK(work.find("/" + std::to_string(board.find(job)->units)) != std::string::npos);
    CHECK((work.find("DUE TONIGHT") != std::string::npos ||
           work.find("NIGHT") != std::string::npos));
    // The earned line, marked with the journal's own "followed" glyph.
    const std::string& done = view.topics[leads + 1];
    INFO("log row: ", done);
    CHECK(done.rfind("* ", 0) == 0);
    CHECK(done.find(talk.journal().log().front()) != std::string::npos);

    // THE CURSOR REACHES THE WORK -- wrapping backwards from the top lands on
    // the last work row, not on the last lead.
    session.moveTopicCursor(-1);
    CHECK(session.dialogueView().cursor == static_cast<int>(leads) + 1);
    // AND PICKING A WORK ROW IS SOMETHING TO READ, NOT A CHOICE: the cursor
    // moves onto it, no entry opens (caseRef stays empty -- only an OPENED
    // lead writes one).
    session.chooseTopic(leads);
    CHECK(session.dialogueView().cursor == static_cast<int>(leads));
    CHECK(session.dialogueView().caseRef.empty());
}
