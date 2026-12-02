// THE CHARACTER SHEET: the five Legend tracks, the skills this build actually
// levels, and what the ward and the purse currently say.
//
// THE GAP THIS CLOSES. legend.hpp was built to answer "who am I in this city
// yet" on five tracks at once, and it has been derived fresh every frame since
// -- see its own header. Before this file, the only place any of it reached
// the screen was one HUD row (the track the player happens to be highest on)
// and Session::legendLine(), a summary sentence with exactly two callers and
// both of them tests. The other four tracks, and every rung of all five, were
// computed and thrown away every single frame with nowhere on screen to read
// them.
//
// WHAT THIS IS NOT. Still no paper doll and no armour rating. KIT BUILD
// (D10): there IS an item and an equipment-slot model now (sim/items.hpp),
// and the sheet carries it in words -- the worn block, the LOAD line, and
// every carried row with its weight and worth -- after the five derived
// standings and the four skills a verb in this build actually levels, which
// are unchanged. PHASE 9 (OBLIVION-PLAN 8.3): the worn block is all seven
// slots, always, in the screen's order -- HAND, OFF-HAND, HEAD, BODY, HANDS,
// FEET, TRINKET -- "-" on a bare one and FISTS on a bare hand. The bare sheet
// is thirty rows: the twenty-one standings rows, the seven worn rows, LOAD,
// and the five picks every body starts with.
//
// WHAT IS AND IS NOT TESTED HERE. Session owns toggleCharacter/characterRows,
// and dialogueView()'s characterOpen_ branch, and none of it touches SDL, so
// all of it is driven directly -- the same shape test_pause.cpp and
// test_casebook.cpp already use for the pages either side of this one. The
// keyboard-to-Session wiring in main.cpp's route_menu_key (C opens it, the
// arrows walk it) is not covered here for the same reason it never is on the
// other pages: that needs a real SDL harness.

#include <doctest/doctest.h>

#include <iterator>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/controls.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/menu_view.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/faction.hpp"
#include "granadad/sim/brawl.hpp"
#include "granadad/sim/legend.hpp"
#include "granadad/sim/social.hpp"

using namespace granadad::sim;
namespace content = granadad::content;
namespace render = granadad::render;

namespace {

[[nodiscard]] render::SessionConfig fresh() {
    render::SessionConfig config;
    config.contentDir = content::contentDir();
    config.timeOfDay = 8 * 3600;
    config.openingPage = true;
    return config;
}

/// A session with the opening casebook page already put down, nothing else
/// open -- the state every case below wants to start from.
[[nodiscard]] render::Session standing() {
    render::Session session(fresh());
    MoveInput walk;
    walk.forward = 1;
    session.step(walk);  // closes the opening page, same as test_firstrun.cpp
    REQUIRE_FALSE(session.casebookOpen());
    REQUIRE_FALSE(session.characterOpen());
    return session;
}

}  // namespace

TEST_CASE("C opens the character sheet, and C closes it") {
    render::Session session = standing();

    session.toggleCharacter();
    CHECK(session.characterOpen());

    const render::DialogueViewState view = session.dialogueView();
    CHECK(view.open);
    CHECK(view.speaker == "CHARACTER");
    CHECK_FALSE(view.epithet.empty());
    CHECK_FALSE(view.line.empty());
    CHECK_FALSE(view.topics.empty());

    session.toggleCharacter();
    CHECK_FALSE(session.characterOpen());
    CHECK_FALSE(session.dialogueView().open);
}

TEST_CASE("a man who arrived this morning reads NOBODY IN PARTICULAR, not a blank epithet") {
    // legendLine() is empty at rung zero across the board -- see
    // test_casebook.cpp's "the ward has no opinion of a man who arrived this
    // morning" -- and the HUD's own rule is that absence costs nothing there.
    // A SHEET THE PLAYER OPENED ON PURPOSE is the opposite case: showing
    // nothing where the identity line goes would read as a rendering defect,
    // not as "you have not done anything yet". kReputationUnremarkable is the
    // exact phrase the rest of this build already uses for that thought.
    render::Session session = standing();
    REQUIRE(session.legend().totalRungs() == 0);
    REQUIRE(session.legendLine().empty());

    session.toggleCharacter();
    const render::DialogueViewState view = session.dialogueView();
    CHECK(view.epithet == std::string(kReputationUnremarkable));
}

TEST_CASE("the character sheet lists all five Legend tracks, the skills the track has moved, and the four attributes") {
    render::Session session = standing();
    session.toggleCharacter();
    REQUIRE(session.characterOpen());

    const std::vector<std::string> rows = session.characterRows();
    // Five tracks, the four always-shown skills (a fresh arrival has moved
    // none), the four attributes, five faction ladders, and
    // REPUTATION/COIN/HEAT -- twenty-one rows, because the simulation has
    // exactly this much to say about a fresh player and no item system to
    // pad it with. THE HONEST SHEET (PULL PACK): the skill rows come off
    // the SkillTrack itself now -- any skill with a level above zero or uses
    // banked toward one prints, and the sixteen a verb has never touched
    // stay off, so a wall of LV 0 still cannot claim the game is watching a
    // skill it is not. KIT BUILD, re-counted by PHASE 9: the seven worn
    // rows, LOAD, the starting picks.
    REQUIRE(rows.size() ==
            kLegendTracks + 4 + kAttributeCount + 5 + 3 + std::size(kSlotScreenOrder) + 2);

    // THE FIVE TRACKS, IN legend.hpp's OWN ORDER -- Wire, Roofs, Flame, Trade,
    // Law -- each a short name and a rung title, "THE " dropped off the front
    // of the name (legendTrackName() still returns the full form everywhere
    // else; this is a display choice made once, here).
    CHECK(rows[0].rfind("WIRE", 0) == 0);
    CHECK(rows[1].rfind("ROOFS", 0) == 0);
    CHECK(rows[2].rfind("FLAME", 0) == 0);
    CHECK(rows[3].rfind("TRADE", 0) == 0);
    CHECK(rows[4].rfind("LAW", 0) == 0);
    // A fresh arrival is NOBODY on every track, and the row says so -- the
    // same title legend.hpp's own table gives rung zero. SHEETS BUILD: and
    // every track now prints what the next rung wants, in the score/threshold
    // notation every counted stage already uses -- legend.hpp's own header
    // promised exactly this line since S8 and no panel ever drew it. A fresh
    // arrival reads 0 over the first threshold on all five.
    const std::string firstRung = "0/" + std::to_string(kLegendThresholds[0]);
    for (std::size_t i = 0; i < kLegendTracks; ++i) {
        CHECK(rows[i].find("NOBODY") != std::string::npos);
        CHECK(rows[i].find(firstRung) != std::string::npos);
    }

    // THE FOUR SKILLS THE SHEET ALWAYS SHOWS, each at LV 0 for a fresh
    // arrival, in the track's own id order (ascending, the raws' discipline)
    // -- and BARE: what the next level costs prints once a skill has moved
    // (see the case below), so a fresh sheet's rows stay whole in the
    // narrowest tile the game draws.
    CHECK(rows[5] == "CRACKSMANSHIP LV 0");
    CHECK(rows[6] == "LINKCRAFT LV 0");
    CHECK(rows[7] == "SKYRUNNING LV 0");
    CHECK(rows[8] == "STREETWISE LV 0");

    // THE FOUR ATTRIBUTES, with no held delta on a fresh sheet: the chargen
    // base and the effective read agree, so the row is the bare number.
    CHECK(rows[9].rfind("MGT ", 0) == 0);
    CHECK(rows[10].rfind("AGI ", 0) == 0);
    CHECK(rows[11].rfind("VIG ", 0) == 0);
    CHECK(rows[12].rfind("WIT ", 0) == 0);
    for (std::size_t i = 9; i < 13; ++i) {
        CHECK(rows[i].find("(") == std::string::npos);
    }

    // THE FIVE LADDERS, WITH THE NUMBERS ON -- the owner's ruling for this
    // build: the player's OWN sheet shows rank title, standing number and
    // next-rung cost (the word-only ruling still governs how NPCs talk). In
    // the registry's own sorted order, factions.json's authoritative note:
    // dockhands=0, merchants=1, skyrunners=2, temple=3, watch=4. A fresh
    // arrival is on no roll, so every row reads its JOIN cost -- the first
    // rung is earned exactly like every later one, and ranks.json prices
    // them at 8/10/8/10/10 standing.
    CHECK(rows[13].rfind("DOCKHANDS", 0) == 0);
    CHECK(rows[14].rfind("MERCHANTS", 0) == 0);
    CHECK(rows[15].rfind("SKYRUNNERS", 0) == 0);
    CHECK(rows[16].rfind("TEMPLE", 0) == 0);
    CHECK(rows[17].rfind("WATCH", 0) == 0);
    for (std::size_t i = 13; i < 18; ++i) {
        CHECK(rows[i].find(" 0  JOIN ") != std::string::npos);
    }
    CHECK(rows[15].find("JOIN 8") != std::string::npos);
    CHECK(rows[17].find("JOIN 10") != std::string::npos);

    // AND WHAT THE WARD AND THE PURSE SAY, always present -- see
    // characterRows' own comment on why a sheet opened on purpose prints a
    // zero rather than dropping the row the way the ambient HUD would.
    CHECK(rows[18].rfind("REPUTATION", 0) == 0);
    CHECK(rows[18].find("NOBODY IN PARTICULAR") != std::string::npos);
    CHECK(rows[19].rfind("COIN", 0) == 0);
    CHECK(rows[20].rfind("HEAT", 0) == 0);
    CHECK(rows[20].find("HEAT  0") != std::string::npos);
}

TEST_CASE("a skill the world has moved appears on the sheet, and a held tuning shows beside the attribute") {
    // THE HONEST SHEET (PULL PACK). The old sheet was a hand-typed table of
    // four while the combat build trained shieldwall on every softened blow
    // and the scalp skill on a take -- two lived skills that never printed.
    // Now the rows come off the track: one use of shieldwall banks toward
    // its first level and the row appears, NEXT counting down what is still
    // owed; a level reads LV n.
    render::Session session = standing();
    SkillTrack& skills = session.tavern().dialogue().skills();
    REQUIRE(skills.find(kBlockSkill) != nullptr);
    const auto rowFor = [&](std::string_view name) -> std::string {
        for (const std::string& row : session.characterRows()) {
            if (row.rfind(name, 0) == 0) {
                return row;
            }
        }
        return {};
    };
    CHECK(rowFor("SHIELDWALL").empty());
    (void)skills.use(kBlockSkill);
    const std::string banked = rowFor("SHIELDWALL");
    INFO("row: ", banked);
    REQUIRE_FALSE(banked.empty());
    // "SHIELDWALL LV 0  4 TO NEXT": uses, not standing, so it cannot be read
    // as the ladders' own NEXT price -- off scaledUsesForLevel (NEGLECTED, 4
    // x 320 / 256 = 5) less the one banked.
    CHECK(banked == "SHIELDWALL LV 0  " +
                        std::to_string(skills.scaledUsesForLevel(kBlockSkill, 0) - 1) + " TO NEXT");
    while (!skills.use(kBlockSkill)) {
    }
    CHECK(rowFor("SHIELDWALL").rfind("SHIELDWALL LV 1  ", 0) == 0);
    CHECK(rowFor("SHIELDWALL").find(" TO NEXT") != std::string::npos);
    // The always-shown four stay bare until they move.
    CHECK(rowFor("SKYRUNNING") == "SKYRUNNING LV 0");
    // Every skill row still reads as a sentence the font can draw.
    for (const std::string& row : session.characterRows()) {
        for (const char c : row) {
            CHECK(render::isDrawableGlyph(c));
        }
    }
}

TEST_CASE("a joined ladder's sheet row carries the rank title, the standing number and the next rung's price") {
    // SHEETS BUILD. The row must read the same rung join()/advance() will
    // actually measure -- FactionLedger::nextRung answers with checkRung's
    // own rung -- so the sheet can never promise a price the ladder does not
    // charge. Skyrunners rung 2 (ranks.json): 22 standing and SKYRUNNING 5,
    // so a fresh Tenant's row reads NEXT 22/LV5.
    render::Session session = standing();
    DialogueDirector& talk = session.tavern().dialogue();
    const std::int32_t roofs = talk.factions().indexOf("skyrunners");
    REQUIRE(roofs >= 0);
    talk.standings().addStanding(roofs, 40);
    REQUIRE(talk.standings().join(roofs, talk.skills()) == LadderResult::Granted);

    session.toggleCharacter();
    const std::vector<std::string> rows = session.characterRows();
    const std::string& row = rows[15];
    INFO("row: ", row);
    CHECK(row.rfind("SKYRUNNERS TENANT", 0) == 0);
    // The standing number itself: 40 granted, minus whatever the join and the
    // mirror ledger moved -- read it back from the ledger rather than typing
    // a copy of the arithmetic here.
    CHECK(row.find(std::to_string(talk.standings().standing(roofs))) != std::string::npos);
    CHECK(row.find("NEXT 22/LV5") != std::string::npos);
}

TEST_CASE("the worn block is seven rows always: FISTS in a bare hand, a dash on a bare slot, THE EVICTOR when the world arms you") {
    // EVICTOR BUILD, re-ruled by D10 (KIT BUILD): the reference sheet's w
    // slot ("cane 1-6 Impact", UI-REFERENCE-TERMINAL.md) is ALWAYS here,
    // because fists are a real state once an equipment model exists. PHASE 9
    // (OBLIVION-PLAN 8.3) makes every slot a row, always, in the screen's
    // order -- HAND, OFF-HAND, HEAD, BODY, HANDS, FEET, TRINKET -- the words
    // padded to one column, "-" on a bare one. The grant puts THE EVICTOR in
    // the Kit as a THING, so the sheet gains a carried row for it too. Base
    // is the honest sheet's twenty-one (five tracks, four skills, four
    // attributes, five ladders, REPUTATION/COIN/HEAT) plus the Kit's own
    // nine (seven worn rows, LOAD, the starting picks): thirty bare,
    // thirty-one armed, the HAND row itself in the same seat both times.
    render::Session session = standing();
    const std::vector<std::string> bare = session.characterRows();
    REQUIRE(bare.size() == 30);
    CHECK(bare[21] == "HAND      FISTS 3-5 IMPACT");
    CHECK(bare[22] == "OFF-HAND  -");
    CHECK(bare[23] == "HEAD      -");
    CHECK(bare[24] == "BODY      -");
    CHECK(bare[25] == "HANDS     -");
    CHECK(bare[26] == "FEET      -");
    CHECK(bare[27] == "TRINKET   -");
    CHECK(bare[28].rfind("LOAD  ", 0) == 0);
    CHECK(bare[28].find(" / 240 DRAMS") != std::string::npos);
    CHECK(bare[29].rfind("5 PICKS", 0) == 0);
    // Every slot's word starts its row, in kSlotScreenOrder, and every thing
    // worn starts in one column.
    for (std::size_t i = 0; i < std::size(kSlotScreenOrder); ++i) {
        const std::string word(itemSlotShortWord(kSlotScreenOrder[i]));
        INFO("row: ", bare[21 + i]);
        CHECK(bare[21 + i].rfind(word + " ", 0) == 0);
        CHECK(bare[21 + i].find_first_not_of(' ', word.size()) == 10);
    }

    // The same grant seam the eviction case's close beat calls, by the same
    // authored id -- see Tavern::grantPlayerWeapon.
    REQUIRE(session.tavern().grantPlayerWeapon(kEvictorWeaponId));
    const std::vector<std::string> armed = session.characterRows();
    REQUIRE(armed.size() == 31);
    CHECK(armed[21] == "HAND      THE EVICTOR 7-9 IMPACT");
    bool carried = false;
    for (const std::string& row : armed) {
        if (row.rfind("THE EVICTOR  44D  30C  HELD", 0) == 0) {
            carried = true;
        }
    }
    CHECK(carried);
    // And the load moved by the cudgel's own drams.
    CHECK(armed[28].rfind("LOAD  49 / 240 DRAMS", 0) == 0);
}

TEST_CASE("thirty rows is more than three pages, and the character sheet turns like every other list here") {
    // PHASE 9 ROUND 5: read-only rows on the character sheet (0..20 and LOAD
    // at 28) carry no printed digit (unkeyedRows), so digit paging runs over
    // the actionable rows only: the seven worn slots (21..27) and the carried
    // rows after LOAD (29+).
    render::Session session = standing();
    session.toggleCharacter();
    REQUIRE(session.characterOpen());
    REQUIRE(session.characterRows().size() == 30);

    render::DialogueViewState view = session.dialogueView();
    CHECK(view.page == 0);
    CHECK(view.cursor == 0);
    CHECK(view.unkeyedRows.size() == 22);

    // The cursor wraps from row 0 to the last of the thirty rows, and walks
    // freely across unkeyed read-only rows while staying on digit page 0.
    session.moveTopicCursor(-1);
    CHECK(session.dialogueView().cursor == 29);
    session.moveTopicCursor(1);
    CHECK(session.dialogueView().cursor == 0);
    for (int i = 0; i < 9; ++i) {
        session.moveTopicCursor(1);
    }
    view = session.dialogueView();
    CHECK(view.cursor == 9);
    CHECK(view.page == 0);

    // With 8 keyed rows (7 worn + NOTHING CARRIED), 0 (nextTopicPage) stays
    // on page 0 and lands on the first keyed row (HAND, row 21).
    session.nextTopicPage();
    view = session.dialogueView();
    CHECK(view.page == 0);
    CHECK(view.cursor == 21);

    // Give three carried items so the sheet has 10 keyed rows (7 worn + 3
    // carried -> 2 digit pages) and verify 0 turns between them cleanly.
    REQUIRE(session.tavern().giveItem("coat"));
    REQUIRE(session.tavern().giveItem("cudgel"));
    REQUIRE(session.tavern().giveItem("rope"));
    session.nextTopicPage();
    view = session.dialogueView();
    CHECK(view.page == 1);
    CHECK(view.cursor == 31);  // 10th keyed row (rope)
    session.nextTopicPage();
    view = session.dialogueView();
    CHECK(view.page == 0);
    CHECK(view.cursor == 21);
}

// ---------------------------------------------------------------------------
// KIT BUILD: the Kit on the tile
// ---------------------------------------------------------------------------

TEST_CASE("a carried row prints its weight, its worth and its marks; a worn slot names what is on it") {
    render::Session session = standing();
    Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("coat"));
    REQUIRE(tavern.giveItem("cudgel"));
    REQUIRE(tavern.giveItem("rope"));
    REQUIRE(tavern.giveItem("dust", 2));
    const std::int32_t coat = tavern.items().indexOf("coat");
    const std::int32_t cudgel = tavern.items().indexOf("cudgel");
    REQUIRE(tavern.wearItem(coat).result == ServiceResult::Served);
    REQUIRE(tavern.wearItem(cudgel).result == ServiceResult::Served);
    REQUIRE(tavern.bindItemToSlot(2, cudgel));

    const std::vector<std::string> rows = session.characterRows();
    // Thirty bare, plus four carried rows (the picks were already one).
    REQUIRE(rows.size() == 34);
    CHECK(rows[21] == "HAND      CUDGEL 7-9 IMPACT");
    CHECK(rows[22] == "OFF-HAND  -");
    CHECK(rows[24] == "BODY      COAT  DR 2");
    CHECK(rows[28] == "LOAD  " + std::to_string(tavern.loadDrams()) + " / 240 DRAMS");
    // Registry order: the cudgel, the coat, the rope, the picks, the dust.
    // KITFIX LANE: the name column is padded to "5 PICKS", the widest name
    // this list holds (seven cells), and D (drams)/C are each right-justified into
    // this list's own widest digit count -- rightAlignedDigits()'s contract,
    // proved here row by row rather than just by the alignment case below.
    CHECK(rows[29] == "CUDGEL   40D   6C  HELD  SLOT 3");
    CHECK(rows[30] == "COAT     60D  12C  WORN");
    CHECK(rows[31] == "ROPE     48D   6C");
    CHECK(rows[32] == "5 PICKS   5D  10C");
    CHECK(rows[33] == "2 DUST    6D  32C  HOT");
    CHECK(session.loadLine() == rows[28]);
    // The carried rows start where the sheet actually put them, the row
    // after LOAD -- read off the rows themselves, never re-added.
    CHECK(session.characterKitOffset() == 29);
    // The composed list behind the rows: the Kit's own rows are the only
    // ones a verb can act on.
    const std::vector<render::Session::KitRow> kit = session.kitRows();
    REQUIRE(kit.size() == 5);
    CHECK(kit[0].inKit);
    CHECK(kit[2].inKit);
    CHECK_FALSE(kit[3].inKit);  // the picks
    CHECK_FALSE(kit[4].inKit);  // the sack
}

TEST_CASE("the drams (D) and C columns share an end column across carried rows however their names run") {
    // KITFIX LANE. B06's own finding (docs/frames/kit/): "the DR values
    // start at four different x, the C values at four more." COAT and ROPE
    // are both four glyphs, LANTERN is seven -- three names of two different
    // lengths used to leave each row's number wherever its own name happened
    // to end. rightAlignedDigits() (session.cpp, characterRows()) fixes it
    // in the row-composition code; this reads the fix off the finished
    // strings rather than off a screenshot.
    render::Session session = standing();
    Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("coat"));
    REQUIRE(tavern.giveItem("lantern"));
    REQUIRE(tavern.giveItem("rope"));

    const std::vector<std::string> rows = session.characterRows();
    std::size_t drColumn = std::string::npos;
    std::size_t cColumn = std::string::npos;
    int found = 0;
    for (const std::string& row : rows) {
        if (row.rfind("COAT", 0) != 0 && row.rfind("LANTERN", 0) != 0 &&
            row.rfind("ROPE", 0) != 0) {
            continue;
        }
        ++found;
        const std::size_t dr = row.find("D  ");  // the drams column: "60D"
        REQUIRE(dr != std::string::npos);
        if (drColumn == std::string::npos) {
            drColumn = dr;
        } else {
            CHECK(dr == drColumn);
        }
        const std::size_t c = row.find('C', dr + 1);
        REQUIRE(c != std::string::npos);
        if (cColumn == std::string::npos) {
            cColumn = c;
        } else {
            CHECK(c == cColumn);
        }
    }
    REQUIRE(found == 3);
}

TEST_CASE("ENTER on a carried row wears it or bares it; on a sheet row it does nothing") {
    render::Session session = standing();
    Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("coat"));
    REQUIRE(tavern.giveItem("rope"));
    session.toggleCharacter();
    REQUIRE(session.characterOpen());
    // Walk the cursor onto the coat: offset 29, the coat is the first
    // carried row (registry order puts it before the rope and the picks).
    const int coatRow = static_cast<int>(session.characterKitOffset());
    for (int i = 0; i < coatRow; ++i) {
        session.moveTopicCursor(1);
    }
    REQUIRE(session.highlightedKitRow().has_value());
    CHECK(session.highlightedKitRow()->item == tavern.items().indexOf("coat"));
    // The tile says what the press does, in the keyboard's own words.
    const std::string enter(render::promptConfirmKey(render::InputDevice::KeyboardMouse));
    const std::string arrows{render::kMotifLeft, render::kMotifRight};
    CHECK(session.dialogueView().epithet == enter + " WEAR  " + arrows + " SLOT  X DROP");
    // ENTER, the way main.cpp presses it: chooseTopic() handed the cursor
    // that FOLLOWS THE FOCUS. menuCursor() is the character tile's own
    // characterCursor_ here, the same number the drawn panel highlights;
    // topicCursor() is the conversation's cursor and would answer 0 on this
    // tile whatever row is lit. (This press happens to ignore its index and
    // read the tile's own cursor anyway -- see chooseTopic's KIT BUILD
    // branch -- which is exactly why the old topicCursor() call here passed
    // without proving anything.)
    CHECK(session.menuCursor() == session.dialogueView().cursor);
    CHECK(session.menuCursor() == coatRow);
    session.chooseTopic(static_cast<std::size_t>(session.menuCursor()));
    CHECK(tavern.kit().isWorn(tavern.items().indexOf("coat")));
    CHECK(session.lastMessage() == "COAT - ON.");
    CHECK(session.dialogueView().epithet == enter + " BARE  " + arrows + " SLOT  X DROP");
    session.chooseTopic(0);
    CHECK_FALSE(tavern.kit().isWorn(tavern.items().indexOf("coat")));
    CHECK(session.lastMessage() == "COAT - OFF.");
    // The rope: not worn, said so, and its epithet offers only the drop.
    session.moveTopicCursor(1);
    CHECK(session.highlightedKitRow()->item == tavern.items().indexOf("rope"));
    CHECK(session.dialogueView().epithet == "X DROP");
    session.chooseTopic(0);
    CHECK(session.lastMessage() == "THE ROPE IS NOT WORN.");
    // A sheet row is something to read. Back to row zero exactly, by the
    // cursor's own count rather than a magic constant that would drift
    // every time the sheet's own row count does. menuCursor(), not
    // topicCursor() -- the character tile keeps its own cursor
    // (characterCursor_), and topicCursor_ is a different field entirely.
    session.moveTopicCursor(-session.menuCursor());
    CHECK_FALSE(session.highlightedKitRow().has_value());
    const std::string before = session.lastMessage();
    session.chooseTopic(0);
    CHECK(session.lastMessage() == before);
}

TEST_CASE("LEFT and RIGHT on a carried row walk its quick slot, and X drops it at the feet") {
    render::Session session = standing();
    Tavern& tavern = session.tavern();
    REQUIRE(tavern.giveItem("cudgel"));
    session.toggleCharacter();
    const int row = static_cast<int>(session.characterKitOffset());
    for (int i = 0; i < row; ++i) {
        session.moveTopicCursor(1);
    }
    REQUIRE(session.highlightedKitRow().has_value());
    const std::int32_t cudgel = tavern.items().indexOf("cudgel");
    session.adjustKitSlot(1);
    CHECK(tavern.slotItemIndex(0) == cudgel);
    CHECK(session.lastMessage() == "CUDGEL -- SLOT 1.");
    session.adjustKitSlot(1);
    CHECK(tavern.slotItemIndex(0) == -1);
    CHECK(tavern.slotItemIndex(1) == cudgel);
    session.adjustKitSlot(-2);
    CHECK(tavern.slotItemIndex(1) == -1);
    CHECK(session.lastMessage() == "CUDGEL -- NO SLOT.");
    // The strip and the number key read the item slot: bind to 3, press 3.
    session.adjustKitSlot(3);
    CHECK(tavern.slotItemIndex(2) == cudgel);
    session.selectQuickSlot(2);
    // THE CELLS PASS: a loaded slot's press is quiet on the alert row -- the
    // strip names it -- so the last message is still the binding's own.
    CHECK(session.lastMessage() == "CUDGEL -- SLOT 3.");
    CHECK(session.quickBarWanted());
    // ONE MARK FOR "IN YOUR HAND", CAST OR THING: the cudgel's slot is the
    // strip's inverted cell, read off Session rather than a screenshot.
    CHECK(session.equippedQuickSlot() == 2);
    CHECK(tavern.playerWeapon() == Weapon::Blunt);
    CHECK(session.characterRows()[21] == "HAND      CUDGEL 7-9 IMPACT");
    // X: dropped at the feet, the row gone, the hand bare, the slot stale.
    // The tile is still up with its cursor on the cudgel's row (the number
    // key never puts the Menu down).
    REQUIRE(session.characterOpen());
    REQUIRE(session.highlightedKitRow().has_value());
    const std::size_t rowsBefore = session.characterRows().size();
    session.dropHighlightedKitRow();
    CHECK(session.lastMessage() == "DROPPED - CUDGEL.");
    CHECK(session.characterRows().size() == rowsBefore - 1);
    CHECK(tavern.playerWeapon() == Weapon::Fists);
    CHECK(tavern.groundItemInReach() >= 0);
    session.selectQuickSlot(2);
    CHECK(session.lastMessage() == "SLOT 3 - CUDGEL. NOT ON YOU.");
}

TEST_CASE("a printed number moves the cursor on the character sheet and does nothing else") {
    // A CHARACTER SHEET ROW IS SOMETHING TO READ, NOT A CHOICE -- the same
    // no-op the keys page gives a number press, and for the identical reason:
    // there is nothing behind row six to choose.
    render::Session session = standing();
    session.toggleCharacter();
    REQUIRE(session.characterOpen());

    session.chooseVisibleTopic(3);
    CHECK(session.characterOpen());
    // PHASE 9 ROUND 5: slot 3 (digit 4) addresses the fourth keyed row on the
    // sheet -- row 21 (HAND) + 3 = row 24 (BODY) -- and does nothing else.
    CHECK(session.dialogueView().cursor == 24);

    // And past the end of the list, nothing moves at all.
    session.chooseVisibleTopic(8);
    session.chooseVisibleTopic(3);  // back onto the grid first
    const int before = session.dialogueView().cursor;
    session.chooseTopic(static_cast<std::size_t>(before));
    CHECK(session.characterOpen());
    CHECK(session.dialogueView().cursor == before);
}

TEST_CASE("the character tile stays open alongside the map, letters and journal tiles, and is exclusive with keys, options and pause -- both ways") {
    // MORROWIND ROUND. Character is one of the tiled Menu's four SIMULTANEOUS
    // panels now (Session::casebookOpen()'s own header): opening any one of
    // the four opens all four together, so "exclusive with the casebook" is
    // no longer a claim this page can make about itself -- see
    // test_vertical_menu.cpp's own "Menu opens all four tiles at once" case
    // for that proof. What is still true, unchanged, is that the tiled Menu
    // as a WHOLE remains exclusive with Keys, Options and Pause, which is
    // this case's own remaining claim.
    render::Session session = standing();

    session.toggleCharacter();
    REQUIRE(session.characterOpen());
    CHECK(session.casebookOpen());
    CHECK(session.mapOpen());
    CHECK(session.lettersOpen());

    session.toggleKeys();
    CHECK(session.keysOpen());
    CHECK_FALSE(session.characterOpen());

    session.toggleCharacter();
    CHECK(session.characterOpen());
    CHECK_FALSE(session.keysOpen());

    session.toggleOptions();
    CHECK(session.optionsOpen());
    CHECK_FALSE(session.characterOpen());

    session.toggleCharacter();
    CHECK(session.characterOpen());
    CHECK_FALSE(session.optionsOpen());

    session.togglePause();
    CHECK(session.pauseOpen());
    CHECK_FALSE(session.characterOpen());

    session.toggleCharacter();
    CHECK(session.characterOpen());
    CHECK_FALSE(session.pauseOpen());
}

TEST_CASE("PagePrev/PageNext move focus onto the character tile without closing it") {
    // The Morrowind-round replacement for the old "toggleCasebook() steals
    // the page back" case above: switching focus to another tile no longer
    // closes this one, because there is no longer a "this one" to close --
    // all four are always open together.
    render::Session session = standing();

    session.toggleCharacter();
    REQUIRE(session.characterOpen());
    REQUIRE(session.menuFocus() == render::kMenuFocusCharacter);

    session.menuPageNext();  // Character -> Map
    CHECK(session.menuFocus() == render::kMenuFocusMap);
    CHECK(session.characterOpen());  // still open, just not focused

    session.menuPagePrev();  // back to Character
    CHECK(session.menuFocus() == render::kMenuFocusCharacter);
}

TEST_CASE("the character sheet never opens over a conversation or a pick in progress") {
    render::SessionConfig config = fresh();
    config.timeOfDay = 21 * 3600;
    config.spawnX = gull::kBartenderX;
    config.spawnY = gull::kBarY + 2;
    config.spawnBand = gull::kGroundBand;
    render::Session session(config);
    session.stepMany(MoveInput{}, 2);
    session.toggleCasebook();  // put the opening page down
    session.interact();
    REQUIRE(session.talking());

    session.toggleCharacter();
    CHECK_FALSE(session.characterOpen());
    CHECK(session.talking());
}

TEST_CASE("the tiled Menu covers the middle of the screen on purpose, unlike a live conversation") {
    // MORROWIND ROUND: THE CLAIM THIS CASE PROVES IS INVERTED FROM WHAT IT
    // USED TO BE. Character was one of #85's six single-panel pages and
    // shared drawDialogue's own centre-clear guarantee with every other one
    // of them; it is now one tile of a Morrowind-style tiled OVERVIEW
    // (menu_view.hpp), and that overview is deliberately exempt from the
    // centre-clear rule -- see that file's own header for why ("there is
    // nobody TO look at while it is up"). A live conversation (still
    // drawDialogue, still exempt from nothing) is the control: it MUST still
    // leave the centre alone, so this proves both halves of the claim at
    // once rather than only the new one.
    render::SessionConfig config = fresh();
    render::Session session(config);
    session.stepMany(MoveInput{}, 4);
    session.toggleCasebook();
    REQUIRE_FALSE(session.casebookOpen());

    render::Framebuffer plain(config.width, config.height);
    session.drawFrame(plain);

    session.toggleCharacter();
    REQUIRE(session.characterOpen());
    render::Framebuffer withMenu(config.width, config.height);
    session.drawFrame(withMenu);

    const render::CentreRect centre = render::hudCentreRect(config.width, config.height);
    bool anyDiffer = false;
    for (int y = centre.y0; y < centre.y1 && !anyDiffer; ++y) {
        for (int x = centre.x0; x < centre.x1; ++x) {
            if (withMenu.pixels()[withMenu.index(x, y)] != plain.pixels()[plain.index(x, y)]) {
                anyDiffer = true;
                break;
            }
        }
    }
    CHECK(anyDiffer);
}

TEST_CASE("every word the character sheet can show is a sentence, not a diagnostic") {
    render::Session session = standing();
    session.toggleCharacter();
    REQUIRE(session.characterOpen());

    const auto mustRead = [](const std::string& text) {
        INFO("text: ", text);
        for (const char c : text) {
            CHECK(render::isDrawableGlyph(c));
        }
        CHECK(text.find('_') == std::string::npos);
    };

    for (const std::string& row : session.characterRows()) {
        mustRead(row);
    }
    const render::DialogueViewState view = session.dialogueView();
    mustRead(view.speaker);
    mustRead(view.epithet);
    mustRead(view.line);

    // AND EVERY RUNG A TRACK CAN NAME, not just the fresh-arrival ones --
    // legend.hpp's kTitles table is authored prose and this is the copy bar
    // applied to all twenty of its entries, the same way test_casebook.cpp's
    // "the five tracks are five different people" case walks the whole table
    // for collisions.
    for (std::int32_t track = 0; track < static_cast<std::int32_t>(kLegendTracks); ++track) {
        for (std::int32_t rung = 0; rung <= kLegendRungs; ++rung) {
            mustRead(std::string(legendTitle(static_cast<LegendTrack>(track), rung)));
        }
    }
}
