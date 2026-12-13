// PHASE 15 (Lane A) -- the ending (epilogue, credits, continue / new game)
// and the casebook's turned-around dead end (`the-outfall` / `drowned-hold`).

#include <doctest/doctest.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/epilogue.hpp"
#include "granadad/render/front_page.hpp"
#include "granadad/render/panel.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/casebook.hpp"
#include "granadad/sim/contract.hpp"
#include "granadad/sim/crime.hpp"
#include "granadad/sim/faction.hpp"
#include "granadad/sim/legend.hpp"
#include "granadad/sim/save_bytes.hpp"
#include "granadad/sim/savefile.hpp"
#include "granadad/sim/social.hpp"

using namespace granadad::render;
using namespace granadad::sim;

namespace {

[[nodiscard]] std::string upper(std::string text) {
    for (char& ch : text) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return text;
}

[[nodiscard]] SessionConfig makeConfig() {
    SessionConfig config;
    config.world = "docks_surface";
    config.width = 1280;
    config.height = 720;
    config.timeOfDay = 20 * 3600;
    config.timeOfDayGiven = true;
    config.openingPage = false;
    config.contentDir = granadad::content::contentDir();
    return config;
}

}  // namespace

TEST_CASE("casebook rewrite: no 'the trail goes down', drowned-hold reopens the-outfall") {
    const std::filesystem::path rawPath =
        granadad::content::contentDir() / "raws" / "quests" / "casebook.json";
    // casebook.json is as it shipped; the rewrite is casebook_more.json's,
    // laid over it at load, so it's the loaded Hold that has to say it.
    const CasebookRaws raws = CasebookRaws::loadFile(rawPath);
    REQUIRE(raws.loaded());
    const std::int32_t outfall = raws.indexOf("the-outfall");
    const std::int32_t hold = raws.indexOf("drowned-hold");
    REQUIRE(outfall >= 0);
    REQUIRE(hold >= 0);
    const std::string holdUpper = upper(raws.leads()[static_cast<std::size_t>(hold)].detail);
    CHECK(holdUpper.find("THE TRAIL GOES DOWN") == std::string::npos);
    CHECK(holdUpper.find("IT WAS CUT.") != std::string::npos);

    Casebook book;
    book.begin(raws);
    CHECK_FALSE(book.seamOpen("dungeon_seam_outfall"));
    CHECK(book.hear(outfall));
    CHECK(book.deadEndNow(outfall));

    // First look at the Outfall: cold dead end.
    const Lead& outfallLead = raws.leads()[static_cast<std::size_t>(outfall)];
    const LookResult first = book.look(outfallLead.site.x, outfallLead.site.y, outfallLead.site.band);
    CHECK(first.found);
    CHECK_FALSE(first.seam);
    CHECK(book.state(outfall) == LeadState::Cold);
    CHECK_FALSE(book.seamOpen("dungeon_seam_outfall"));

    // Reading the Drowned Hold reopens the Outfall back to Open.
    CHECK(book.hear(hold));
    const Lead& holdLead = raws.leads()[static_cast<std::size_t>(hold)];
    const LookResult atHold = book.look(holdLead.site.x, holdLead.site.y, holdLead.site.band);
    CHECK(atHold.found);
    // PHASE 15 F1: the Hold ends the surface trail; the case closes in the
    // Parlour, under the ward.
    CHECK_FALSE(book.closed());
    CHECK(book.reopened(outfall));
    CHECK_FALSE(book.deadEndNow(outfall));
    CHECK(book.state(outfall) == LeadState::Open);
    CHECK_FALSE(book.seamOpen("dungeon_seam_outfall"));

    // Second look at the Outfall: reads the rust-paste text, turns Followed, opens the seam.
    const LookResult second =
        book.look(outfallLead.site.x, outfallLead.site.y, outfallLead.site.band);
    CHECK(second.found);
    CHECK(second.seam);
    CHECK(second.line == outfallLead.reopenFound);
    CHECK(book.state(outfall) == LeadState::Followed);
    CHECK(book.seamOpen("dungeon_seam_outfall"));
}

TEST_CASE("epilogue variants obey canon rules and wrap cleanly to two rows at 1280x720") {
    const std::filesystem::path rawPath =
        granadad::content::contentDir() / "raws" / "quests" / "casebook.json";
    const CasebookRaws raws = CasebookRaws::loadFile(rawPath);
    REQUIRE(raws.loaded());

    const auto checkBook = [&](const Casebook& book, const Legend& legend) {
        const std::vector<std::string> lines = epilogueLines(book, legend);
        REQUIRE(lines.size() == 7U);
        for (const std::string& line : lines) {
            const std::string u = upper(line);
            // Canon rule: "Bloodletter" only ever comes out of a priest's mouth.
            CHECK(u.find("BLOODLETTER") == std::string::npos);
            CHECK(u.find("THE TRAIL GOES DOWN") == std::string::npos);

            FrontPageState view;
            view.open = true;
            view.title = true;
            view.wrapDetail = true;
            view.heading = "THE DOCKS";
            view.subheading = "AFTER THE OUTFALL  1/7";
            view.detail = {line};
            view.rows = {"NEXT", "SKIP TO CREDITS"};
            const FrontPageLayout layout = frontPageLayout(view, 1280, 720);
            int detailLines = 0;
            for (const FrontPageLine& drawn : layout.lines) {
                if (drawn.kind == FrontPageLine::Kind::Detail) {
                    ++detailLines;
                }
            }
            CAPTURE(line);
            CHECK(detailLines >= 1);
            CHECK(detailLines <= 2);
            CHECK(layout.topHeight <= hudCentreRect(1280, 720).y0);
            CHECK(layout.bottomY >= hudCentreRect(1280, 720).y1);
        }
        // PHASE 15 (F3): the case closes first -- crew, the burn refused,
        // the Mission, the Thin Fellow, the drain -- and the big case (the
        // crate up Saltgate Rise) comes after Merle.
        const std::string close = upper(lines[0]);
        CHECK(close.find("CREW") != std::string::npos);
        CHECK(close.find("BURN") != std::string::npos);
        CHECK(close.find("MISSION") != std::string::npos);
        CHECK(close.find("THIN FELLOW") != std::string::npos);
        CHECK(close.find("DRAIN") != std::string::npos);
        CHECK(upper(lines[1]).find("THIN FELLOW") != std::string::npos);
        CHECK(upper(lines[2]).find("TAM SEDGE") != std::string::npos);
        CHECK(upper(lines[3]).find("MERLE") != std::string::npos);
        CHECK(upper(lines[4]).find("SALTGATE RISE") != std::string::npos);
    };

    // Unread variant + empty legend.
    {
        Casebook emptyBook;
        emptyBook.begin(raws);
        Legend emptyLegend;
        checkBook(emptyBook, emptyLegend);
    }

    // All three tracked leads read + real derived Legend across tracks.
    Casebook fullBook;
    fullBook.begin(raws);
    for (const char* id : {"tarry-jek", "weighhouse-ledger", "mission-flagstones"}) {
        const std::int32_t idx = raws.indexOf(id);
        REQUIRE(idx >= 0);
        (void)fullBook.hear(idx);
        const Lead& l = raws.leads()[static_cast<std::size_t>(idx)];
        (void)fullBook.look(l.site.x, l.site.y, l.site.band);
    }
    {
        CrimeLedger crimes;
        SkillTrack skills;
        FactionLedger standings;
        ContractBoard work;
        const Legend flameLeg = legendOf(crimes, skills, standings, work, fullBook);
        checkBook(fullBook, flameLeg);

        // Also check the Wire, Roofs, Trade, and Law legend variants at top rung.
        const LegendTrack tracks[] = {LegendTrack::Wire, LegendTrack::Roofs, LegendTrack::Flame,
                                      LegendTrack::Trade, LegendTrack::Law};
        for (const LegendTrack track : tracks) {
            for (std::int32_t rung = 1; rung <= kLegendRungs; ++rung) {
                const std::string title(legendTitle(track, rung));
                std::string line = "THE QUAY CALLS YOU " + title + " NOW";
                switch (track) {
                    case LegendTrack::Wire:
                        line += ", AND KEEPS A HAND ON ITS PURSE WHEN YOU PASS.";
                        break;
                    case LegendTrack::Roofs:
                        line += ". NOBODY SEES YOU COME, AND NOBODY SEES YOU GO.";
                        break;
                    case LegendTrack::Flame:
                        line += ". GABRI SAYS DON'T LET IT GO TO YOUR HEAD. HE SAYS IT TWICE.";
                        break;
                    case LegendTrack::Trade:
                        line += ". HALF THE WARD OWES YOU COIN AND THE OTHER HALF OWES YOU A FAVOUR.";
                        break;
                    case LegendTrack::Law:
                        line += ", AND THE WATCH NODS WHEN YOU PASS. THE GULLET DOESN'T.";
                        break;
                }
                FrontPageState view;
                view.open = true;
                view.title = true;
                view.wrapDetail = true;
                view.heading = "THE DOCKS";
                view.subheading = "AFTER THE OUTFALL  7/7";
                view.detail = {line};
                view.rows = {"CREDITS"};
                const FrontPageLayout layout = frontPageLayout(view, 1280, 720);
                int detailLines = 0;
                for (const FrontPageLine& drawn : layout.lines) {
                    if (drawn.kind == FrontPageLine::Kind::Detail) {
                        ++detailLines;
                    }
                }
                CAPTURE(line);
                CHECK(detailLines <= 2);
                CHECK(layout.topHeight <= hudCentreRect(1280, 720).y0);
            }
        }
    }

    // Every credits card also fits cleanly above the centre rect, two rows.
    const std::vector<std::vector<std::string>> pages = creditPages();
    REQUIRE(pages.size() >= 3U);
    CHECK(creditLines() == pages.front());
    for (const std::vector<std::string>& page : pages) {
        FrontPageState credits;
        credits.open = true;
        credits.title = true;
        credits.wrapDetail = true;
        credits.heading = "GRANADAD";
        credits.subheading = "THE DARKSTREETS  1/4";
        credits.detail = page;
        credits.rows = {"CONTINUE IN THE DISTRICT", "NEW GAME"};
        credits.keys = {FrontPageKey{"< >", "MORE"}, FrontPageKey{"ENTER", "PICK"}, FrontPageKey{"ESC", "CONTINUE"}};
        const FrontPageLayout creditsLayout = frontPageLayout(credits, 1280, 720);
        int detailLines = 0;
        for (const FrontPageLine& drawn : creditsLayout.lines) {
            if (drawn.kind == FrontPageLine::Kind::Detail) {
                ++detailLines;
            }
        }
        CAPTURE(page.front());
        CHECK(detailLines <= 2);
        CHECK(creditsLayout.topHeight <= hudCentreRect(1280, 720).y0);
        CHECK(creditsLayout.bottomY >= hudCentreRect(1280, 720).y1);
        for (const std::string& line : page) {
            CHECK(upper(line).find("BLOODLETTER") == std::string::npos);
        }
    }
}

TEST_CASE("ending flow: epilogue -> credits -> continue or new game, and SESS v1 saves both ways") {
    const SessionConfig cfg = makeConfig();
    Session session(cfg);
    CHECK_FALSE(session.epilogueSeen());

    // finishOutfallCase closes the case and opens card 0 of the epilogue.
    session.finishOutfallCase();
    REQUIRE(session.epilogueOpen());
    CHECK(session.epilogueCard() == 0);
    CHECK(session.saveRefusal() == "FINISH THE ENDING FIRST.");

    // Step forward through all 7 cards to Credits.
    for (int i = 0; i < 6; ++i) {
        CHECK(session.epilogueCard() == i);
        session.choosePause();
    }
    CHECK(session.epilogueCard() == 6);
    // ESC backs up one card on Epilogue.
    session.closeConversation();
    CHECK(session.epilogueCard() == 5);
    // Digit 2 (slot 1) is SKIP TO CREDITS.
    session.chooseVisibleTopic(1);
    REQUIRE(session.creditsOpen());
    CHECK(session.pauseRows().size() == 2U);
    CHECK(session.pauseRows()[0] == "CONTINUE IN THE DISTRICT");
    CHECK(session.pauseRows()[1] == "NEW GAME");
    // The credits turn on the page keys, wrapping, and the rows stay put.
    CHECK(session.creditsPage() == 0);
    session.pageCredits(-1);
    CHECK(session.creditsPage() == static_cast<int>(creditPages().size()) - 1);
    session.pageCredits(1);
    session.pageCredits(1);
    CHECK(session.creditsPage() == 1);
    CHECK(session.frontPageView().detail == creditPages()[1]);
    CHECK(session.pauseRows().size() == 2U);

    // Pick CONTINUE IN THE DISTRICT: returns to district, epilogueSeen == true.
    session.choosePause();
    CHECK_FALSE(session.pauseOpen());
    CHECK(session.epilogueSeen());

    // Calling finishOutfallCase again doesn't re-open the epilogue once seen.
    session.finishOutfallCase();
    CHECK_FALSE(session.epilogueOpen());

    // Save and reload: epilogueSeen_ survives the round trip. PHASE 15 F1:
    // SESS stays version 1 with the flag APPENDED, not a v2.
    std::string why;
    const std::vector<std::uint8_t> savedNow = session.encodeSave(1767268800ULL, &why);
    CAPTURE(why);
    REQUIRE_FALSE(savedNow.empty());
    std::unique_ptr<Session> reloaded = Session::loadSave(cfg, savedNow, &why);
    CAPTURE(why);
    REQUIRE(reloaded != nullptr);
    CHECK(reloaded->epilogueSeen());
    CHECK(reloaded->simHash() == session.simHash());

    // Backward compatibility: cut SESS back to Phase 14's (still version 1,
    // just without the appended epilogueSeen). A real Phase 14 save loading is
    // test_outfall_walk.cpp's.
    const SaveDecodeResult decoded = decodeSaveFile(savedNow);
    REQUIRE(decoded.ok());
    std::vector<SaveSection> v1Sections = decoded.sections;
    bool patched = false;
    for (SaveSection& sec : v1Sections) {
        if (sec.tag == saveTag("SESS")) {
            REQUIRE(sec.bytes.size() > 4U);
            REQUIRE(sec.bytes[0] == 'S');
            REQUIRE(sec.bytes[1] == 'N');
            REQUIRE(sec.bytes[2] == 1U);
            sec.bytes.pop_back();  // strip trailing epilogueSeen bool
            patched = true;
            break;
        }
    }
    REQUIRE(patched);
    const std::vector<std::uint8_t> savedV1 = encodeSaveFile(decoded.header, v1Sections);
    std::unique_ptr<Session> fromV1 = Session::loadSave(cfg, savedV1, &why);
    CAPTURE(why);
    REQUIRE(fromV1 != nullptr);
    CHECK_FALSE(fromV1->epilogueSeen());

    // Credits -> NEW GAME sets newGameRequested cleanly.
    reloaded->openCredits();
    REQUIRE(reloaded->creditsOpen());
    reloaded->movePauseCursor(1);
    reloaded->choosePause();
    CHECK(reloaded->takeNewGameRequest());
}

// ROUND 5 (the director): the credits' licence line is a licence term. At
// 720 the CC-BY page lost its second line to the room the title band had;
// the subheading and the keys give way first now, at either text size.
TEST_CASE("credits: every page shows its whole detail at every size and both text sizes") {
    for (const int step : {0, 1}) {
        setPanelTextStep(step);
        for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{1600, 900},
                                   std::pair{1920, 1080}, std::pair{2560, 1440}}) {
            for (const std::vector<std::string>& page : creditPages()) {
                FrontPageState state;
                state.title = true;
                state.wrapDetail = true;
                state.holdDetail = true;
                state.heading = "GRANADAD";
                state.subheading = "THE DARKSTREETS  4/6";
                state.detail = page;
                state.keys = {FrontPageKey{"< >", "MORE"}, FrontPageKey{"ENTER", "PICK"},
                              FrontPageKey{"ESC", "CONTINUE"}};
                state.rows = {"CONTINUE IN THE DISTRICT", "NEW GAME"};
                const FrontPageLayout layout = frontPageLayout(state, w, h);
                std::string shown;
                for (const auto& line : layout.lines) {
                    shown += line.text + " ";
                }
                for (const std::string& text : page) {
                    INFO(w << "x" << h << " step " << step << ": " << text);
                    // Every word of the line, wherever it wrapped.
                    std::istringstream words(text);
                    std::string word;
                    while (words >> word) {
                        CHECK(shown.find(word) != std::string::npos);
                    }
                }
            }
        }
    }
    setPanelTextStep(0);
}
