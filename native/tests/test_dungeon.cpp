// PHASE 15 (Lane D) -- THE OUTFALL DUNGEON.
//
// Proves the baked nine-room world (`outfall_dungeon.trojsav`) and its lamp
// sidecar (`outfall_dungeon.lamps.json`), BFS reachability across both dry lit
// levels via the stair, the Thin Fellow + Tam Sedge's skin + sleeve_knife,
// Merle + ring_of_illusion + ending epilogue close, save/load round-trip,
// canon text discipline, and the `--dungeon=` scripted capture beats.

#include <doctest/doctest.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <queue>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/render/lamps.hpp"
#include "granadad/render/playthrough.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render3d/static_pieces.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/savefile.hpp"
#include "granadad/sim/tile_query.hpp"

#include <nlohmann/json.hpp>

namespace {

using namespace granadad;

[[nodiscard]] std::string lowerAscii(std::string_view s) {
    std::string out(s);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

[[nodiscard]] std::string readFileText(const std::filesystem::path& path) {
    std::ifstream in(path);
    std::ostringstream buf;
    buf << in.rdbuf();
    return buf.str();
}

}  // namespace

TEST_CASE("OutfallDungeon baked world is dry, lit, and all nine rooms connect on foot") {
    const std::filesystem::path contentDir = content::contentDir();
    const content::World world = content::loadWorldFile(content::bakedMap("outfall_dungeon"));
    const sim::TileQuery tiles(world);

    // Zero water on both playable levels (bands 8 and 9).
    std::int32_t waterCells = 0;
    for (std::int32_t band : {sim::outfall::kLevel2Band, sim::outfall::kLevel1Band}) {
        for (std::int32_t y = 32; y < 96; ++y) {
            for (std::int32_t x = 32; x < 128; ++x) {
                if (tiles.inBounds(x, y, band) && tiles.fluidDepth(x, y, band) > 0) {
                    ++waterCells;
                }
            }
        }
    }
    CHECK(waterCells == 0);

    // 13 baked lantern lights across the nine rooms.
    const std::vector<render::Lamp> lamps = render::loadLamps(contentDir, "outfall_dungeon");
    CHECK(lamps.size() == 13);

    // Outfall Dungeon never gets the tavern's dining hall -- no benches, and the
    // one table, mug and shelf are the Parlour's front room (PHASE 15 F3: the
    // Thin Fellow's parody of a home, not a taproom) -- and DOES get bespoke
    // grate/lift posts and smuggler crates/barrels.
    const render3d::StaticCatalogue cat =
        render3d::StaticCatalogue::load(render3d::staticCataloguePath(contentDir));
    REQUIRE(!cat.empty());
    const render3d::StaticPlacements placed = render3d::placeStaticPieces(tiles, cat, lamps);
    const auto roleCount = [&](render3d::PieceRole r) {
        return placed.stats.byRole[static_cast<std::size_t>(r)];
    };
    CHECK(roleCount(render3d::PieceRole::Table) == 1);
    CHECK(roleCount(render3d::PieceRole::Bench) == 0);
    CHECK(roleCount(render3d::PieceRole::Mug) == 1);
    CHECK(roleCount(render3d::PieceRole::Shelf) == 1);
    // The jug by the basin and three on the Parlour's shelf. Exactly that: a
    // taproom's bottles leaking down here would read as more.
    CHECK(roleCount(render3d::PieceRole::Bottle) == 4);
    const std::size_t dungeonStores =
        roleCount(render3d::PieceRole::Post) + roleCount(render3d::PieceRole::GatePost) +
        roleCount(render3d::PieceRole::PropCrate) + roleCount(render3d::PieceRole::PropBarrel) +
        roleCount(render3d::PieceRole::BarrelRack);
    CHECK(dungeonStores >= 15);

    // 3D BFS from the entry tile across horizontal neighbors and the stair at (104, 60).
    const sim::OutfallDungeonRaws raws = sim::OutfallDungeonRaws::load(contentDir);
    REQUIRE(raws.loaded());
    CHECK(raws.rooms().size() == 9);
    CHECK(raws.clues().size() == 6);

    using Pos = std::tuple<std::int32_t, std::int32_t, std::int32_t>;
    const Pos start{sim::outfall::kEntryTileX, sim::outfall::kEntryTileY, sim::outfall::kLevel1Band};
    REQUIRE(tiles.standable(std::get<0>(start), std::get<1>(start), std::get<2>(start)));

    std::set<Pos> visited;
    std::queue<Pos> frontier;
    visited.insert(start);
    frontier.push(start);

    const std::int32_t dx[4] = {1, -1, 0, 0};
    const std::int32_t dy[4] = {0, 0, 1, -1};
    while (!frontier.empty()) {
        const auto [x, y, b] = frontier.front();
        frontier.pop();

        for (int i = 0; i < 4; ++i) {
            const std::int32_t nx = x + dx[i];
            const std::int32_t ny = y + dy[i];
            if (tiles.standable(nx, ny, b)) {
                const Pos next{nx, ny, b};
                if (visited.insert(next).second) {
                    frontier.push(next);
                }
            }
        }
        // Real stair tile connects Level 1 (band 9) and Level 2 (band 8).
        if (x == sim::outfall::kStairTileX && y == sim::outfall::kStairTileY) {
            const std::int32_t otherBand =
                (b == sim::outfall::kLevel1Band) ? sim::outfall::kLevel2Band : sim::outfall::kLevel1Band;
            if (tiles.standable(x, y, otherBand)) {
                const Pos next{x, y, otherBand};
                if (visited.insert(next).second) {
                    frontier.push(next);
                }
            }
        }
    }

    // Every one of the nine rooms is reached.
    for (const sim::DungeonRoomDef& room : raws.rooms()) {
        const std::int32_t cx = (room.x0 + room.x1) / 2;
        const std::int32_t cy = (room.y0 + room.y1) / 2;
        CAPTURE(room.name);
        CAPTURE(cx);
        CAPTURE(cy);
        CAPTURE(room.band);
        CHECK(visited.count(Pos{cx, cy, room.band}) == 1);
    }
    // Every key encounter/exit anchor is reached.
    CHECK(visited.count(Pos{sim::outfall::kSmugglersX, sim::outfall::kSmugglersY,
                            sim::outfall::kLevel1Band}) == 1);
    CHECK(visited.count(Pos{sim::outfall::kHoldoutX, sim::outfall::kHoldoutY,
                            sim::outfall::kLevel1Band}) == 1);
    CHECK(visited.count(Pos{sim::outfall::kThinFellowX, sim::outfall::kThinFellowY,
                            sim::outfall::kLevel2Band}) == 1);
    CHECK(visited.count(Pos{sim::outfall::kMerleX, sim::outfall::kMerleY,
                            sim::outfall::kLevel2Band}) == 1);
    CHECK(visited.count(Pos{sim::outfall::kExitTileX, sim::outfall::kExitTileY,
                            sim::outfall::kLevel2Band}) == 1);
}

TEST_CASE("OutfallDungeon canon wording and raws constraints") {
    const std::filesystem::path contentDir = content::contentDir();
    const sim::OutfallDungeonRaws raws = sim::OutfallDungeonRaws::load(contentDir);
    REQUIRE(raws.loaded());

    CHECK(raws.entryLine() ==
          "THE BARS ARE SAWN THROUGH AND SET BACK IN RUST-PASTE. NOT A GRATE. A DOOR.");
    CHECK(raws.thinFellowOpen().find("THIN FELLOW") != std::string::npos);
    CHECK(raws.thinFellowEscape().find("MARKED") != std::string::npos);
    CHECK(raws.tamSkinLine().find("TAM SEDGE") != std::string::npos);
    CHECK(raws.merleOpen().find("MERLE") != std::string::npos);
    CHECK(raws.merleDefeated().find("CHROMATIS RING") != std::string::npos);

    const std::string rawText = lowerAscii(readFileText(sim::outfallDungeonRawsPath(contentDir)));
    CHECK(rawText.find("bloodletter") == std::string::npos);
    CHECK(rawText.find("the trail goes down") == std::string::npos);
}

// R3: NAMED FOR WHAT IT IS. The body is PLACED at each encounter (this pins
// the state machine -- prompts, drops, the close, the save, the lift -- not
// the walk; test_outfall_walk and test_outfall_fight walk it), but every
// fight in it is FOUGHT: render::duelFoe on the MC's own blood, off the foes'
// visible tells, with no top-up and no re-placing between blows.
TEST_CASE("OutfallDungeon session state machine, placed per encounter, fights fought: Thin Fellow, Merle, drops, ending, save/load") {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.world = "outfall_dungeon";
    render::Session session(cfg);

    REQUIRE(session.inOutfallDungeon());
    CHECK(session.dungeon().entered());
    CHECK(session.placeLabel() == "THE GRATE ARM");
    // The ruled entry line lands alone, a sentence at a time, and Gabri's
    // ember comes after it as its own beat (G1) -- never squeezed onto it.
    CHECK(session.lastMessage() == "THE BARS ARE SAWN THROUGH AND SET BACK IN RUST-PASTE.");
    REQUIRE_FALSE(session.queuedLines().empty());
    CHECK(session.queuedLines().front() == "NOT A GRATE. A DOOR.");
    CHECK(session.lastMessage().find(sim::outfall::kGabriEmberLine) == std::string::npos);
    CHECK(session.dungeon().emberHeld());

    // Examine first clue d1 in Outfall Entry.
    session.placeBodyAt(47, 45, sim::outfall::kLevel1Band);
    session.examine();
    CHECK((session.dungeon().cluesReadMask() & 1u) != 0u);

    // Speak to smugglers (Room 3) and holdout (Room 5).
    session.placeBodyAt(sim::outfall::kSmugglersX - 1, sim::outfall::kSmugglersY,
                        sim::outfall::kLevel1Band);
    session.interact();
    CHECK(session.lastMessage().find("SMUGGLER") != std::string::npos);

    session.placeBodyAt(sim::outfall::kHoldoutX - 1, sim::outfall::kHoldoutY,
                        sim::outfall::kLevel1Band);
    session.interact();
    CHECK(session.lastMessage().find("HOLDOUT") != std::string::npos);

    // Move down to the Parlour (Room 7, Level 2) and fight the Thin Fellow.
    session.placeBodyAt(sim::outfall::kThinFellowX + 2, sim::outfall::kThinFellowY,
                        sim::outfall::kLevel2Band);
    session.body().setYaw(sim::kFacingWest);
    session.stepMany(sim::MoveInput{}, 4);
    CHECK(session.placeLabel() == "THE PARLOUR");

    session.interact();
    CHECK(session.dungeon().thinFellowState() == sim::DungeonBossState::Fighting);

    // F2: he hits back, and steel only wears him down -- Gabri's ember opened
    // in his face is what makes him shed the skin (the owner's ruling).
    // test_dungeon_fight.cpp pins each rule on its own. R3: fought, not held
    // up: no top-up, no re-placing, the ember opened when the crosshair says.
    const std::int32_t hpMax = session.tavern().playerHpMax();
    const render::DuelOutcome parlour =
        render::duelFoe(session, sim::outfall::kThinFellowFoe, 0);
    MESSAGE("Parlour duel: swings " << parlour.swings << ", guards " << parlour.guards
                                    << ", lost " << parlour.hpLost << "/" << hpMax);
    CHECK_FALSE(parlour.putDown);
    REQUIRE(session.dungeon().thinFellowState() == sim::DungeonBossState::Settled);
    CHECK(session.tavern().playerHpMax() == hpMax);
    CHECK(session.dungeon().emberSpent());
    session.placeBodyAt(sim::outfall::kThinFellowX + 2, sim::outfall::kThinFellowY,
                        sim::outfall::kLevel2Band);
    session.body().setYaw(sim::kFacingWest);
    session.stepMany(sim::MoveInput{}, 4);
    CHECK(session.dungeon().sleeveKnifeDropped());
    CHECK(session.casebook().closed());
    const std::int32_t knifeIdx = session.tavern().items().indexOf("sleeve_knife");
    REQUIRE(knifeIdx >= 0);
    CHECK(session.tavern().kit().count(knifeIdx) >= 1);

    // Examine Tam Sedge's shed skin left behind in the Parlour (reticle names it).
    const auto skinPrompt = session.interactTarget();
    CHECK(skinPrompt.verb == "EXAMINE");
    CHECK(skinPrompt.subject == "TAM SEDGE'S SKIN");
    session.examine();
    CHECK(session.lastMessage().find("TAM SEDGE") != std::string::npos);

    // Save/load mid-dungeon preserves simHash and dungeon progress.
    std::string why;
    const std::vector<std::uint8_t> bytes = session.encodeSave(1767268800, &why);
    REQUIRE(!bytes.empty());
    const sim::SaveDecodeResult decoded = sim::decodeSaveFile(bytes);
    REQUIRE(decoded.ok());
    CHECK(decoded.find("DUNG") != nullptr);

    auto reloaded = render::Session::loadSave(cfg, bytes, &why);
    REQUIRE(reloaded != nullptr);
    CHECK(reloaded->simHash() == session.simHash());
    CHECK(reloaded->dungeon().thinFellowState() == sim::DungeonBossState::Settled);
    CHECK(reloaded->dungeon().sleeveKnifeDropped());

    // Before Merle is provoked, facing him names CONFRONT MERLE, and the lift
    // floor names CHECK MERLE'S LIFT FLOOR (refused while Merle holds it).
    reloaded->placeBodyAt(sim::outfall::kMerleX, sim::outfall::kMerleY + 3,
                          sim::outfall::kLevel2Band);
    reloaded->body().setYaw(sim::kFacingNorth);
    reloaded->stepMany(sim::MoveInput{}, 4);
    const auto merlePrompt = reloaded->interactTarget();
    CHECK(merlePrompt.verb == "CONFRONT");
    CHECK(merlePrompt.subject == "MERLE");

    reloaded->placeBodyAt(sim::outfall::kExitTileX, sim::outfall::kExitTileY,
                          sim::outfall::kLevel2Band);
    const auto lockedLiftPrompt = reloaded->interactTarget();
    CHECK(lockedLiftPrompt.verb == "CHECK");
    CHECK(lockedLiftPrompt.subject == "MERLE'S LIFT FLOOR");
    reloaded->interact();
    CHECK(!reloaded->dungeon().exitedThroughMerle());
    CHECK(!reloaded->epilogueOpen());

    // R3: the Parlour cost what it cost (bare hands against the Thin Fellow);
    // the MC mends the way a player does, on foot up the stair to the bedroll
    // and the use key (the basin's no good with the Old Stone's knives still
    // up), before Merle -- not a health bar set by hand.
    std::string mendWhy;
    REQUIRE_MESSAGE(render::restBelowAt(*reloaded, true, &mendWhy), mendWhy);
    CHECK(reloaded->tavern().playerHp() == reloaded->tavern().playerHpMax());

    // Confront and defeat Merle at his lift floor -> drops ring_of_illusion.
    reloaded->placeBodyAt(sim::outfall::kMerleX, sim::outfall::kMerleY + 3,
                          sim::outfall::kLevel2Band);
    reloaded->body().setYaw(sim::kFacingNorth);
    reloaded->stepMany(sim::MoveInput{}, 4);
    reloaded->interact();
    CHECK(reloaded->dungeon().merleState() == sim::DungeonBossState::Fighting);
    CHECK(reloaded->interactTarget().verb.empty());

    // F2: he comes to you and swings back. R3: fought on what the MC has left
    // after the Parlour, no top-up and no re-placing between blows.
    const render::DuelOutcome floor = render::duelFoe(*reloaded, sim::outfall::kMerleFoe, 0);
    MESSAGE("Merle duel: swings " << floor.swings << ", guards " << floor.guards << ", lost "
                                  << floor.hpLost);
    CHECK_FALSE(floor.putDown);
    REQUIRE(reloaded->dungeon().merleState() == sim::DungeonBossState::Settled);
    CHECK(reloaded->dungeon().ringDropped());
    const std::int32_t ringIdx = reloaded->tavern().items().indexOf("ring_of_illusion");
    REQUIRE(ringIdx >= 0);
    CHECK(reloaded->tavern().kit().count(ringIdx) >= 1);

    // Seed surface ledgers (crime heat, learned topic, faction deed, and
    // per-guise persona heat) before climbing out to prove executeWorldTransition
    // carries full surface ledgers and persona history intact.
    (void)reloaded->tavern().wearItem(ringIdx);
    std::string guiseLine;
    REQUIRE(reloaded->tavern().setGuise(sim::Guise::Watchman, &guiseLine));
    reloaded->tavern().persona().addHeat(sim::Guise::Watchman, 17);
    reloaded->tavern().dialogue().noteCrime(sim::Crime::Lift, true);
    const std::int32_t heatBeforeExit = reloaded->tavern().dialogue().crimes().heat();
    CHECK(heatBeforeExit > 0);
    REQUIRE(reloaded->tavern().dialogue().standings().size() > 0);
    reloaded->tavern().dialogue().standings().addStanding(0, 25);
    const std::int32_t standingBeforeExit =
        reloaded->tavern().dialogue().standings().standing(0);
    (void)reloaded->tavern().dialogue().learnedTopics().learn(
        "black-ichor", 42, 0, "Merle", sim::LearnedSource::Notes);
    CHECK(reloaded->tavern().dialogue().learnedTopics().knows("black-ichor"));

    // Step up to the lift exit -> completes the dungeon and arms the live world
    // transition up through Merle's floor into his boathouse (PHASE 15 F1); the
    // epilogue opens on arrival up there, not down here.
    reloaded->placeBodyAt(sim::outfall::kExitTileX, sim::outfall::kExitTileY,
                          sim::outfall::kLevel2Band);
    const auto liftPrompt = reloaded->interactTarget();
    CHECK(liftPrompt.verb == "CLIMB");
    CHECK(liftPrompt.subject == "MERLE'S LIFT FLOOR");
    reloaded->interact();
    CHECK(reloaded->dungeon().exitedThroughMerle());
    CHECK_FALSE(reloaded->epilogueOpen());
    REQUIRE(reloaded->hasWorldTransition());

    // Live world transition puts the player on Merle's lift floor in K20
    // carrying sleeve_knife, ring_of_illusion, full dialogue/crime/
    // topic ledgers, and full per-guise persona heat, with Epilogue up.
    auto backOnDocks = reloaded->executeWorldTransition(cfg);
    REQUIRE(backOnDocks != nullptr);
    CHECK(!backOnDocks->inOutfallDungeon());
    CHECK(backOnDocks->tiles().standable(sim::outfall::kMerleFloorX,
                                         sim::outfall::kMerleFloorY,
                                         sim::outfall::kMerleFloorBand));
    CHECK(backOnDocks->body().tileX() == sim::outfall::kMerleFloorX);
    CHECK(backOnDocks->body().tileY() == sim::outfall::kMerleFloorY);
    CHECK(backOnDocks->body().band() == sim::outfall::kMerleFloorBand);
    CHECK_FALSE(backOnDocks->canEnterOutfall());
    CHECK(backOnDocks->epilogueOpen());
    CHECK(backOnDocks->casebook().closed());
    CHECK(backOnDocks->tavern().kit().count(knifeIdx) >= 1);
    CHECK(backOnDocks->tavern().kit().count(ringIdx) >= 1);
    CHECK(backOnDocks->tavern().presentedGuise() == sim::Guise::Watchman);
    CHECK(backOnDocks->tavern().persona().heat(sim::Guise::Watchman) == 17);
    CHECK(backOnDocks->tavern().dialogue().crimes().heat() == heatBeforeExit);
    REQUIRE(backOnDocks->tavern().dialogue().standings().size() > 0);
    CHECK(backOnDocks->tavern().dialogue().standings().standing(0) == standingBeforeExit);
    CHECK(backOnDocks->tavern().dialogue().learnedTopics().knows("black-ichor"));

    // R3 (auditor finding 8): AND OUT OF THE BOATHOUSE, ON FOOT. The pages
    // turned (LEFT/RIGHT -> the confirm key) to the credits, CONTINUE IN THE
    // DISTRICT, and the MC walks out of Merle's boathouse door onto the open
    // quay along the Tarwalk -- every step one tile from the last, no
    // placement, the ward running.
    for (int i = 0; i < 16 && backOnDocks->epilogueOpen(); ++i) {
        backOnDocks->choosePause();
    }
    REQUIRE(backOnDocks->creditsOpen());
    backOnDocks->choosePause();
    REQUIRE_FALSE(backOnDocks->pauseOpen());
    CHECK(backOnDocks->epilogueSeen());
    std::vector<render::WalkTile> walkedOut;
    std::string walkWhy;
    const bool outside = render::walkBodyTo(
        *backOnDocks, sim::outfall::kEndingVistaCameraX, sim::outfall::kEndingVistaCameraY,
        sim::outfall::kEndingVistaCameraBand, 0, &walkWhy, &walkedOut);
    REQUIRE_MESSAGE(outside, walkWhy);
    REQUIRE(walkedOut.size() > 10);
    std::int32_t px = sim::outfall::kMerleFloorX;
    std::int32_t py = sim::outfall::kMerleFloorY;
    for (const render::WalkTile& t : walkedOut) {
        CHECK(std::abs(t.x - px) <= 1);
        CHECK(std::abs(t.y - py) <= 1);
        px = t.x;
        py = t.y;
    }
    CHECK(backOnDocks->body().tileX() == sim::outfall::kEndingVistaCameraX);
    CHECK(backOnDocks->body().tileY() == sim::outfall::kEndingVistaCameraY);
    CHECK_FALSE(backOnDocks->pauseOpen());
    CHECK_FALSE(backOnDocks->inOutfallDungeon());
}

TEST_CASE("OutfallDungeon scripted capture beats land cleanly") {
    for (const char* beat : {"entry", "parlour", "merle"}) {
        CAPTURE(beat);
        render::SmokeRunConfig cfg;
        cfg.session.contentDir = content::contentDir();
        cfg.session.world = "outfall_dungeon";
        cfg.dungeonCapture = beat;
        const render::SmokeRunResult res = render::runSmoke(cfg);
        CHECK(res.ok);
        CHECK(res.scriptedWanted == 1);
        CHECK(res.scriptedLanded == 1);
    }
}

// R3 (auditor finding 8). THE RULING, PINNED ACROSS EVERY RAW: "Bloodletter"
// appears only in a priest's mouth, or the MC's (PHASE-15-HANDOFF, the owner's
// rulings 3). Commoners never say it. Every string in content/raws that holds
// the word is walked, and each must be one of:
//   - bookkeeping nobody hears: an id, a topic key, a canon or provenance
//     citation, a notes line;
//   - the MC's own words: the casebook's case title, and the topic the MC
//     asks about ("THE BLOODLETTER", a title the MC knows as Gabri's
//     apprentice);
//   - a priest's: the clergy's rumour bark, or an answer a priest of the
//     Flame gives in his own voice (answers_person.json rows whose person is
//     priest_of_the_flame in notables.json -- Maell, for one).
// The MC's case title is matched without regard to case: the Godot pages
// write it in sentence case.
// A new line in a commoner's mouth -- a bark, an answer, a letter's body --
// fails here, by file and path.
TEST_CASE("R3: commoners never say Bloodletter, in any raw") {
    namespace fs = std::filesystem;
    const fs::path raws = content::contentDir() / "raws";
    REQUIRE(fs::is_directory(raws));
    const auto said = [](const std::string& text) {
        return lowerAscii(text).find("bloodletter") != std::string::npos;
    };
    const auto bookkeeping = [](std::string_view key) {
        return key == "id" || key == "topic" || key == "canon" || key == "provenance" ||
               key == "notes" || key == "note";
    };
    // Who's a priest of the Flame, off the notables raw.
    std::vector<std::string> priests;
    {
        const nlohmann::json notables = nlohmann::json::parse(
            readFileText(raws / "names" / "notables.json"), nullptr, false);
        REQUIRE(!notables.is_discarded());
        for (const nlohmann::json& n : notables.at("notables")) {
            if (n.value("type", std::string{}) == "priest_of_the_flame") {
                priests.push_back(n.value("id", std::string{}));
            }
        }
    }
    REQUIRE(!priests.empty());
    const auto isPriest = [&](const std::string& id) {
        return std::find(priests.begin(), priests.end(), id) != priests.end();
    };
    std::vector<std::string> offenders;
    std::int32_t allowed = 0;
    std::int32_t files = 0;
    std::vector<fs::path> paths;
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator(raws)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            paths.push_back(entry.path());
        }
    }
    std::sort(paths.begin(), paths.end());
    for (const fs::path& path : paths) {
        const std::string text = readFileText(path);
        if (!said(text)) {
            continue;
        }
        ++files;
        const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
        REQUIRE_MESSAGE(!doc.is_discarded(), path.string());
        // A <name>_more.json, <name>_short.json or <name>_said.json is the same file's later pages,
        // so it answers to the same rules.
        std::string file = path.filename().string();
        for (const std::string page : {"_more.json", "_short.json", "_said.json"}) {
            if (const std::size_t at = file.rfind(page);
                at != std::string::npos && at + page.size() == file.size()) {
                file = file.substr(0, at) + ".json";
            }
        }
        // (node, the key it hangs off, the nearest enclosing "key" field)
        const std::function<void(const nlohmann::json&, const std::string&, const std::string&,
                                 const std::string&)>
            walk = [&](const nlohmann::json& node, const std::string& key,
                       const std::string& barkKey, const std::string& where) {
                if (node.is_object()) {
                    std::string inner = barkKey;
                    if (const auto k = node.find("key"); k != node.end() && k->is_string()) {
                        inner = k->get<std::string>();
                    }
                    // A priest's own answer counts the same as the clergy bark.
                    if (const auto who = node.find("person");
                        file == "answers_person.json" && who != node.end() && who->is_string() &&
                        isPriest(who->get<std::string>())) {
                        inner = "rumor.clergy";
                    }
                    for (const auto& [k, v] : node.items()) {
                        walk(v, k, inner, where + "/" + k);
                    }
                    return;
                }
                if (node.is_array()) {
                    for (std::size_t i = 0; i < node.size(); ++i) {
                        walk(node[i], key, barkKey, where + "/" + std::to_string(i));
                    }
                    return;
                }
                if (!node.is_string() || !said(node.get<std::string>())) {
                    return;
                }
                const std::string value = node.get<std::string>();
                const bool mcTitle =
                    key == "title" && lowerAscii(value) == "the bloodletter" &&
                    (file == "casebook.json" || file == "topics.json");
                const bool priest = barkKey == "rumor.clergy";
                if (bookkeeping(key) || mcTitle || priest) {
                    ++allowed;
                } else {
                    offenders.push_back(file + where + ": " + value);
                }
            };
        walk(doc, "", "", "");
    }
    MESSAGE(files << " raw files hold the word, " << allowed << " allowed uses");
    CHECK(files > 0);
    CHECK(allowed > 0);
    for (const std::string& o : offenders) {
        FAIL_CHECK(o);
    }
    CHECK(offenders.empty());
}
