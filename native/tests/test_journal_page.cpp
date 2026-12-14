// Phase 13 (OBLIVION-PLAN section 8.6): the journal index page. The link back
// goes through the real talk path when the speaker is in reach and through
// the ward map when they are not; the page answers the keyboard and the pad
// on the same router the window calls (Session::routeJournalKey), and every
// row it draws has a key on both.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/controls.hpp"
#include "granadad/render/dialogue_view.hpp"
#include "granadad/render/hud.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/human_scale.hpp"
#include "granadad/sim/journal_index.hpp"

namespace {

using namespace granadad::render;
using namespace granadad::sim;

SessionConfig gullConfig() {
    SessionConfig cfg;
    cfg.contentDir = granadad::content::contentDir();
    cfg.world = "docks_surface";
    cfg.width = 1280;
    cfg.height = 720;
    cfg.timeOfDay = 20 * 3600;
    cfg.hud = true;
    return cfg;
}

int keywordTopic(const Session& session, std::string_view topicId) {
    const std::vector<Topic>& topics = session.tavern().dialogue().topics();
    for (std::size_t i = 0; i < topics.size(); ++i) {
        if (topics[i].kind == TopicKind::Keyword && topics[i].arg == topicId) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

Speaker makeSpeaker(std::string notableId, JobFamily family, std::string factionId,
                    std::int32_t actorId, std::string name) {
    Speaker s;
    s.actorId = actorId;
    s.name = std::move(name);
    s.notableId = std::move(notableId);
    s.family = family;
    s.factionId = std::move(factionId);
    return s;
}

/// Maell and Venn asked off the director, no site: enough to fill the index.
void fillTheIndex(Session& session) {
    DialogueDirector& talk = session.tavern().dialogue();
    (void)talk.learnFromLead("mission-backroom", 1);
    (void)talk.learnFromLead("mission-flagstones", 1);
    REQUIRE(talk.open(makeSpeaker("maell", JobFamily::Clergy, "temple", 10, "Father Maell"),
                      20 * 3600));
    (void)talk.askTopic("the-bloodletter", 5);
    talk.close();
    REQUIRE(talk.open(makeSpeaker("", JobFamily::Trade, "merchants", 11, "Master Venn"),
                      20 * 3600));
    (void)talk.askTopic("the-bloodletter", 7);
    (void)talk.askTopic("black-ichor", 8);
    talk.close();
}

std::string visibleKey(const Session& session, std::size_t at) {
    const JournalIndex index = session.journalIndex();
    const std::vector<int> shown = session.journalVisible();
    REQUIRE(at < shown.size());
    return index.entries()[static_cast<std::size_t>(shown[at])].key;
}

}  // namespace

TEST_CASE("phase 13: link back -- in reach opens their page, out of reach shows the map") {
    Session world(gullConfig());
    const Actor* target = nullptr;
    for (const Actor& a : world.tavern().actors()) {
        if (a.present() && a.role() == ActorRole::Patron) {
            target = &a;
            break;
        }
    }
    REQUIRE(target != nullptr);

    SessionConfig talkCfg = gullConfig();
    talkCfg.spawnX = target->tileX();
    talkCfg.spawnY = target->tileY() + 1;
    talkCfg.spawnBand = target->band();  // on their floor: E answers the band you stand on
    Session session(talkCfg);
    session.body().setYaw(kFacingNorth);  // a tile north: look at them
    session.stepMany(MoveInput{}, 2);
    REQUIRE_FALSE(session.tavern().dialogue().learnFromLead("mission-backroom", 1).empty());

    // The scripted conversation, through the real verbs: E, a row, close.
    session.interact();
    REQUIRE(session.talking());
    const std::int32_t speakerId = session.tavern().dialogue().speaker().actorId;
    const std::string speakerName = session.tavern().dialogue().speaker().name;
    const int blood = keywordTopic(session, "the-bloodletter");
    REQUIRE(blood >= 0);
    session.chooseTopic(static_cast<std::size_t>(blood));
    session.closeConversation();
    REQUIRE_FALSE(session.talking());
    const JournalLog& log = session.tavern().dialogue().journalLog();
    REQUIRE(log.size() == 1U);
    CHECK(log.rows()[0].actorId == speakerId);
    CHECK(log.rows()[0].siteX >= 0);
    CHECK(log.rows()[0].siteY >= 0);
    const std::string personKey = "@" + std::to_string(speakerId);

    // IN REACH: J, I, their entry, and the first row is TALK TO them.
    session.toggleCasebook();
    REQUIRE(session.casebookPageOpen());
    REQUIRE(session.routeJournalKey(Key::I));
    REQUIRE(session.journalIndexOpen());
    REQUIRE(session.openJournalEntry(JournalEntryKind::Person, personKey));
    REQUIRE(session.journalSpeakerInReach(speakerId));
    const std::vector<JournalEntryRow> near = session.journalEntryRows();
    REQUIRE_FALSE(near.empty());
    CHECK(near.front().kind == JournalRowKind::Talk);
    CHECK(near.front().label.find("TALK TO ") == 0U);
    bool talkVerb = false;
    for (const PanelOption& key : session.journalIndexView().footKeys) {
        talkVerb = talkVerb || key.label == "TALK";
    }
    CHECK(talkVerb);  // the verb is the row's
    REQUIRE(session.routeJournalKey(Key::Enter));
    CHECK(session.talking());
    CHECK(session.tavern().dialogue().speaker().actorId == speakerId);
    CHECK_FALSE(session.journalIndexOpen());
    CHECK_FALSE(session.casebookOpen());
    session.closeConversation();

    // OUT OF REACH: the same log, somewhere else. The row says where they
    // were met and takes you to it on the ward map; nobody is talked to.
    Session away(gullConfig());
    const std::vector<std::uint8_t> bytes = session.tavern().encodeJournalLog();
    REQUIRE(away.tavern().decodeJournalLog(bytes.data(), bytes.size()));
    REQUIRE_FALSE(away.journalSpeakerInReach(speakerId));
    away.toggleCasebook();
    REQUIRE(away.routeJournalKey(Key::I));
    REQUIRE(away.openJournalEntry(JournalEntryKind::Person, personKey));
    const std::vector<JournalEntryRow> far = away.journalEntryRows();
    REQUIRE_FALSE(far.empty());
    CHECK(far.front().kind == JournalRowKind::Map);
    CHECK(far.front().label.find(" WAS AT ") != std::string::npos);
    CHECK(away.journalIndexView().footKeys.size() >= 2U);
    bool showVerb = false;
    for (const PanelOption& key : away.journalIndexView().footKeys) {
        showVerb = showVerb || key.label == "SHOW ON MAP";
    }
    CHECK(showVerb);  // the verb is the row's
    REQUIRE(away.routeJournalKey(Key::Enter));
    CHECK_FALSE(away.talking());
    CHECK(away.districtMapOpen());
    CHECK(away.districtMapSelected() >= 0);
    CHECK_FALSE(away.journalIndexOpen());
    // THE BANNER: whose place this is, while the map still shows it.
    const std::string banner = away.journalMapBanner();
    CHECK(banner.find(" -- LAST MET: ") != std::string::npos);
    CHECK(banner.find(granadad::sim::journalFold(speakerName)) == 0U);
    CHECK(away.districtMapState().alert == banner);
    away.toggleDistrictMap();
    REQUIRE_FALSE(away.districtMapOpen());
    away.stepMany(MoveInput{}, 1);
    CHECK(away.journalMapBanner().empty());
}

TEST_CASE("phase 13: the index answers the keyboard") {
    Session session(gullConfig());
    fillTheIndex(session);
    session.noteInputDevice(InputDevice::KeyboardMouse);

    // Not from the world: I only opens over the book.
    CHECK_FALSE(session.routeJournalKey(Key::I));
    CHECK_FALSE(session.journalIndexOpen());
    session.toggleCasebook();
    REQUIRE(session.casebookPageOpen());
    REQUIRE(session.routeJournalKey(Key::I));
    REQUIRE(session.journalIndexOpen());
    CHECK(session.journalFilter() == JournalFilter::All);

    // TAB and the arrows walk the filter tabs.
    CHECK(session.routeJournalKey(Key::Tab));
    CHECK(session.journalFilter() == JournalFilter::Topics);
    CHECK(session.routeJournalKey(Key::Right));
    CHECK(session.journalFilter() == JournalFilter::People);
    CHECK(session.routeJournalKey(Key::Left));
    CHECK(session.routeJournalKey(Key::Left));
    CHECK(session.journalFilter() == JournalFilter::All);
    CHECK(session.routeJournalKey(Key::Left));
    CHECK(session.journalFilter() == JournalFilter::Leads);
    CHECK(session.routeJournalKey(Key::Tab));
    CHECK(session.journalFilter() == JournalFilter::All);

    // Up and down, Enter in, Escape out a step at a time.
    REQUIRE(session.journalVisible().size() >= 3U);
    CHECK(session.routeJournalKey(Key::Down));
    CHECK(session.journalCursor() == 1);
    CHECK(session.routeJournalKey(Key::Up));
    CHECK(session.journalCursor() == 0);
    const std::string firstKey = visibleKey(session, 0);
    CHECK(session.routeJournalKey(Key::Enter));
    REQUIRE(session.journalEntryOpen());
    CHECK(session.journalEntryKey() == firstKey);
    CHECK(session.routeJournalKey(Key::Escape));
    CHECK_FALSE(session.journalEntryOpen());
    CHECK(session.journalIndexOpen());

    // Every row on the page has its digit, and the digit opens that row.
    const std::size_t onPage =
        std::min<std::size_t>(session.journalVisible().size(), static_cast<std::size_t>(kTopicPageSize));
    for (std::size_t i = 0; i < onPage; ++i) {
        CAPTURE(i);
        const std::string want = visibleKey(session, i);
        CHECK(session.routeJournalKey(
            static_cast<Key>(static_cast<int>(Key::Num1) + static_cast<int>(i))));
        REQUIRE(session.journalEntryOpen());
        CHECK(session.journalEntryKey() == want);
        // And every row on the entry has its digit too.
        const std::size_t rows = session.journalEntryRows().size();
        const DialogueViewState entryView = session.journalIndexView();
        CHECK(entryView.topics.size() == rows);
        CHECK(entryView.showDigits);
        CHECK(session.routeJournalKey(Key::Escape));
    }

    // A link row follows the link; Escape walks back along the trail.
    REQUIRE(session.openJournalEntry(JournalEntryKind::Person, "@10"));
    const std::vector<JournalEntryRow> maellRows = session.journalEntryRows();
    int linkAt = -1;
    for (std::size_t i = 0; i < maellRows.size(); ++i) {
        if (maellRows[i].kind == JournalRowKind::Link && maellRows[i].key == "the-bloodletter") {
            linkAt = static_cast<int>(i);
        }
    }
    REQUIRE(linkAt >= 0);
    for (int i = 0; i < linkAt; ++i) {
        CHECK(session.routeJournalKey(Key::Down));
    }
    CHECK(session.routeJournalKey(Key::Enter));
    CHECK(session.journalEntryKey() == "the-bloodletter");
    CHECK(session.routeJournalKey(Key::Escape));
    CHECK(session.journalEntryKey() == "@10");
    CHECK(session.routeJournalKey(Key::Escape));
    CHECK_FALSE(session.journalEntryOpen());

    // `/` and type: letters are letters, Backspace takes one back, Enter
    // keeps the line, Escape on a kept line closes the index.
    CHECK(session.routeJournalKey(Key::Slash));
    CHECK(session.journalTyping());
    for (const Key k : {Key::M, Key::A, Key::E, Key::L, Key::L}) {
        CHECK(session.routeJournalKey(k));
    }
    CHECK(session.journalSearch() == "MAELL");
    CHECK(session.journalVisible().size() == 1U);
    CHECK(session.routeJournalKey(Key::Backspace));
    CHECK(session.journalSearch() == "MAEL");
    CHECK(session.routeJournalKey(Key::Enter));
    CHECK_FALSE(session.journalTyping());
    CHECK(session.journalSearch() == "MAEL");
    CHECK(session.journalIndexOpen());
    // Escape while typing clears the line and stays.
    CHECK(session.routeJournalKey(Key::Slash));
    CHECK(session.routeJournalKey(Key::Z));
    CHECK(session.journalVisible().empty());
    CHECK(session.routeJournalKey(Key::Escape));
    CHECK_FALSE(session.journalTyping());
    CHECK(session.journalSearch().empty());
    CHECK(session.journalIndexOpen());
    CHECK(session.routeJournalKey(Key::Escape));
    CHECK_FALSE(session.journalIndexOpen());
    CHECK(session.casebookPageOpen());

    // `/` from the book goes straight into a search.
    CHECK(session.routeJournalKey(Key::Slash));
    CHECK(session.journalIndexOpen());
    CHECK(session.journalTyping());

    // The key line names the keyboard's keys.
    const DialogueViewState view = session.journalIndexView();
    bool escShown = false;
    for (const PanelOption& key : view.footKeys) {
        escShown = escShown || key.key == "ESC";
    }
    CHECK(escShown);

    // Closing the book puts the index down with it.
    session.toggleCasebook();
    CHECK_FALSE(session.journalIndexOpen());
    session.toggleCasebook();
    CHECK(session.casebookPageOpen());
    CHECK_FALSE(session.journalIndexOpen());
}

TEST_CASE("phase 13: the index answers the pad, no typing") {
    Session session(gullConfig());
    fillTheIndex(session);
    session.noteInputDevice(InputDevice::Pad);
    session.toggleCasebook();
    REQUIRE(session.casebookPageOpen());

    // Y opens it.
    REQUIRE(session.routeJournalKey(Key::PadNorth));
    REQUIRE(session.journalIndexOpen());

    // The triggers and the D-pad's sides are the filter tabs.
    CHECK(session.routeJournalKey(Key::PadRightTrigger));
    CHECK(session.journalFilter() == JournalFilter::Topics);
    CHECK(session.routeJournalKey(Key::PadLeftTrigger));
    CHECK(session.journalFilter() == JournalFilter::All);
    CHECK(session.routeJournalKey(Key::PadRight));
    CHECK(session.journalFilter() == JournalFilter::Topics);
    CHECK(session.routeJournalKey(Key::PadLeft));
    CHECK(session.journalFilter() == JournalFilter::All);

    // The D-pad walks, A opens, B (the edge's Escape) backs out.
    CHECK(session.routeJournalKey(Key::PadDown));
    CHECK(session.journalCursor() == 1);
    const std::string want = visibleKey(session, 1);
    CHECK(session.routeJournalKey(Key::PadSouth));
    REQUIRE(session.journalEntryOpen());
    CHECK(session.journalEntryKey() == want);
    CHECK(session.routeJournalKey(Key::Escape));
    CHECK_FALSE(session.journalEntryOpen());

    // The bumpers are the page's either way; with one page there is nowhere
    // to go and the cursor stays put.
    CHECK(session.routeJournalKey(Key::PadRightBumper));
    CHECK(session.routeJournalKey(Key::PadLeftBumper));
    if (session.journalVisible().size() <= static_cast<std::size_t>(kTopicPageSize)) {
        CHECK(session.journalCursor() == 1);
    }

    // The pad's key line has no digits and no `/`, and names its own keys.
    const DialogueViewState view = session.journalIndexView();
    CHECK_FALSE(view.showDigits);
    // The foot names the pad's own keys and no keyboard-only one: no
    // search hint a pad can't press. Y names the letter it goes to.
    std::string verbs;
    bool yNamesItsLetter = false;
    const char next = session.journalNextLetter();
    for (const PanelOption& key : view.footKeys) {
        CHECK_FALSE(key.key.empty());
        CHECK(key.key != "/");
        verbs += key.label + "|";
        if (key.key == "Y") {
            yNamesItsLetter = next != 0 && key.label == std::string("TO ") + next;
        }
    }
    CHECK(verbs.find("FILTER") != std::string::npos);
    CHECK(verbs.find("SEARCH") == std::string::npos);
    CHECK(yNamesItsLetter);

    CHECK(session.routeJournalKey(Key::Escape));
    CHECK_FALSE(session.journalIndexOpen());
}

TEST_CASE("phase 13: the bumpers page a long index and every row on every page is reachable") {
    Session session(gullConfig());
    DialogueDirector& talk = session.tavern().dialogue();
    // Every topic in the catalog, learned: more than one page of rows.
    for (const DialogueTopicDef& def : talk.topicCatalog().topics()) {
        (void)talk.learnedTopics().learn(def.id, 1, -1, "", LearnedSource::Notes);
    }
    session.noteInputDevice(InputDevice::Pad);
    session.toggleCasebook();
    REQUIRE(session.routeJournalKey(Key::PadNorth));
    const std::size_t total = session.journalVisible().size();
    REQUIRE(total > static_cast<std::size_t>(kTopicPageSize));

    // RB turns the page and lands on its first row; LB turns it back.
    CHECK(session.routeJournalKey(Key::PadRightBumper));
    CHECK(session.journalPage() == 1);
    CHECK(session.journalCursor() == kTopicPageSize);
    CHECK(session.routeJournalKey(Key::PadLeftBumper));
    CHECK(session.journalPage() == 0);
    CHECK(session.journalCursor() == 0);

    // The D-pad reaches every row, page breaks and all, and wraps.
    for (std::size_t i = 1; i < total; ++i) {
        CHECK(session.routeJournalKey(Key::PadDown));
        CHECK(session.journalCursor() == static_cast<int>(i));
        CHECK(session.journalPage() == static_cast<int>(i) / kTopicPageSize);
    }
    CHECK(session.routeJournalKey(Key::PadDown));
    CHECK(session.journalCursor() == 0);
}

TEST_CASE("phase 13: the casebook says how to get in, once there is something to index") {
    Session quiet(gullConfig());
    quiet.toggleCasebook();
    REQUIRE(quiet.casebookPageOpen());
    CHECK(quiet.casebookPageState().indexKey.empty());

    Session session(gullConfig());
    fillTheIndex(session);
    session.noteInputDevice(InputDevice::KeyboardMouse);
    session.toggleCasebook();
    REQUIRE(session.casebookPageOpen());
    CHECK(session.casebookPageState().indexKey == "I");
    session.noteInputDevice(InputDevice::Pad);
    CHECK(session.casebookPageState().indexKey == "Y");
}

TEST_CASE("phase 13: master and detail -- the pane above shows the row under the cursor") {
    Session session(gullConfig());
    fillTheIndex(session);
    session.noteInputDevice(InputDevice::KeyboardMouse);

    session.toggleCasebook();
    REQUIRE(session.routeJournalKey(Key::I));
    const JournalIndex index = session.journalIndex();

    SUBCASE("a highlighted row and its preview") {
        const DialogueViewState view = session.journalIndexView();
        CHECK(view.keywordCursor == -1);  // the list owns the highlight
        CHECK(view.cursor == 0);
        const std::vector<int> shown = session.journalVisible();
        REQUIRE_FALSE(shown.empty());
        CHECK(view.speaker == index.entries()[static_cast<std::size_t>(shown[0])].title);
        CHECK_FALSE(view.replyHistory.empty());
        CHECK(view.replyAnchorTop);
        CHECK(view.bandSubject.find("INDEX: ALL") == 0U);
        for (const PanelOption& key : view.footKeys) {
            CHECK_FALSE(key.key.empty());
            CHECK_FALSE(key.label.empty());
        }
        REQUIRE(session.routeJournalKey(Key::Down));
        CHECK(session.journalIndexView().speaker ==
              index.entries()[static_cast<std::size_t>(shown[1])].title);
    }
    SUBCASE("the filter and the search are on screen") {
        REQUIRE(session.routeJournalKey(Key::Tab));
        REQUIRE(session.routeJournalKey(Key::Tab));
        CHECK(session.journalIndexView().bandSubject.find("INDEX: PEOPLE") == 0U);
        REQUIRE(session.routeJournalKey(Key::Slash));
        REQUIRE(session.routeJournalKey(Key::V));
        CHECK(session.journalIndexView().bandSubject.find("SEARCH: V_") != std::string::npos);
    }
    SUBCASE("a person who turned you down says so on their row") {
        REQUIRE(session.routeJournalKey(Key::Tab));
        REQUIRE(session.routeJournalKey(Key::Tab));  // PEOPLE
        const DialogueViewState view = session.journalIndexView();
        bool vennMarked = false;
        bool maellMarked = false;
        for (const std::string& row : view.topics) {
            if (row.find("MASTER VENN") == 0U) {
                vennMarked = row.find("TURNED DOWN") != std::string::npos;
            }
            if (row.find("FATHER MAELL") == 0U) {
                maellMarked = row.find("TURNED DOWN") != std::string::npos;
            }
        }
        CHECK(vennMarked);
        CHECK_FALSE(maellMarked);
    }
    SUBCASE("a person's entry: told you, then turned you down, every ask dated") {
        REQUIRE(session.openJournalEntry(JournalEntryKind::Person, "@11"));
        const DialogueViewState view = session.journalIndexView();
        int told = -1;
        int refused = -1;
        for (std::size_t i = 0; i < view.sideColumn.size(); ++i) {
            const std::string& line = view.sideColumn[i].text;
            if (line.find("TOLD YOU -- DAY ") == 0U) {
                told = static_cast<int>(i);
            }
            if (line.find("TURNED YOU DOWN -- DAY ") == 0U) {
                refused = static_cast<int>(i);
            }
        }
        CHECK(told >= 0);
        CHECK(refused > told);
        // Links carry their kind, refusals marked, grouped by kind.
        const std::vector<JournalEntryRow> rows = session.journalEntryRows();
        bool ichorRefused = false;
        int lastRank = -1;
        for (const JournalEntryRow& row : rows) {
            if (row.kind != JournalRowKind::Link) {
                continue;
            }
            CHECK(row.label.find(" (") != std::string::npos);
            if (row.key == "black-ichor") {
                ichorRefused = row.label.find("(TOPIC, TURNED DOWN)") != std::string::npos;
            }
            const int rank = row.target == JournalEntryKind::Person  ? 0
                             : row.target == JournalEntryKind::Topic ? 1
                             : row.target == JournalEntryKind::Place ? 2
                                                                     : 3;
            CHECK(rank >= lastRank);
            lastRank = rank;
        }
        CHECK(ichorRefused);
    }
    SUBCASE("a topic's entry: the source once on top, every ask down the column, pages turn") {
        // Enough asks that the column has to turn a page at any size.
        DialogueDirector& talk = session.tavern().dialogue();
        REQUIRE(talk.open(makeSpeaker("", JobFamily::Trade, "merchants", 11, "Master Venn"),
                          20 * 3600));
        for (std::int32_t t = 0; t < 6; ++t) {
            (void)talk.askTopic("the-bloodletter", 20 + t);
        }
        talk.close();
        REQUIRE(session.openJournalEntry(JournalEntryKind::Topic, "the-bloodletter"));
        const DialogueViewState view = session.journalIndexView();
        std::string top;
        for (const DialogueHistoryEntry& line : view.replyHistory) {
            top += line.text + "\n";
        }
        std::string column;
        for (const DialogueHistoryEntry& line : view.sideColumn) {
            column += line.text + "\n";
        }
        // Where it came from, said once and as a first, up top...
        CHECK(top.find("FIRST CAME UP IN YOUR NOTES, DAY ") == 0U);
        CHECK(top.find("HEARD FROM") == std::string::npos);
        CHECK(top.find(" TOLD YOU") == std::string::npos);
        // ...and who said what, down the column.
        CHECK(column.find(" -- FATHER MAELL TOLD YOU: ") != std::string::npos);
        CHECK(column.find(" -- MASTER VENN TOLD YOU: ") != std::string::npos);
        CHECK(column.find("FIRST CAME UP") == std::string::npos);
        const int most = session.journalDetailMaxScroll();
        REQUIRE(most > 0);
        CHECK(most + 1 == dialogueSideColumnPages(view.sideColumn, 1280, 720));
        bool turnKey = false;
        for (const PanelOption& key : view.footKeys) {
            turnKey = turnKey || key.label == "TURN PAGE";
        }
        CHECK(turnKey);
        CHECK(session.journalDetailScroll() == 0);
        REQUIRE(session.routeJournalKey(Key::RightBracket));
        CHECK(session.journalDetailScroll() == 1);  // a page, not a row
        CHECK(session.journalIndexView().sidePage == session.journalDetailScroll());
        for (int i = 0; i < 20; ++i) {
            (void)session.routeJournalKey(Key::PageDown);
        }
        CHECK(session.journalDetailScroll() == most);
        for (int i = 0; i < 20; ++i) {
            (void)session.routeJournalKey(Key::LeftBracket);
        }
        CHECK(session.journalDetailScroll() == 0);
    }
    SUBCASE("the pad's Y jumps to the next letter") {
        session.noteInputDevice(InputDevice::Pad);
        const std::vector<int> shown = session.journalVisible();
        REQUIRE(shown.size() >= 3U);
        const auto initial = [&](int at) {
            return index.entries()[static_cast<std::size_t>(shown[static_cast<std::size_t>(at)])]
                .sortKey.front();
        };
        const char before = initial(0);
        REQUIRE(session.routeJournalKey(Key::PadNorth));
        const int now = session.journalCursor();
        CHECK(now > 0);
        CHECK(initial(now) != before);
        CHECK(initial(now - 1) != initial(now));  // the FIRST under its letter
    }
    SUBCASE("the pad's Y does nothing on an entry, and the foot doesn't offer it") {
        session.noteInputDevice(InputDevice::Pad);
        REQUIRE(session.openJournalEntry(JournalEntryKind::Topic, "the-bloodletter"));
        const int rowCursor = session.journalIndexView().cursor;
        CHECK(session.routeJournalKey(Key::PadNorth));  // eaten, not passed to the book
        CHECK(session.journalEntryOpen());
        CHECK(session.journalEntryKey() == "the-bloodletter");
        CHECK(session.journalIndexView().cursor == rowCursor);
        CHECK(session.journalDetailScroll() == 0);
        CHECK(session.journalNextLetter() == 0);
        for (const PanelOption& key : session.journalIndexView().footKeys) {
            CHECK(key.key != "Y");
        }
    }
    SUBCASE("a topic says who turned you down, by name") {
        REQUIRE(session.openJournalEntry(JournalEntryKind::Topic, "black-ichor"));
        std::string top;
        for (const DialogueHistoryEntry& line : session.journalIndexView().replyHistory) {
            top += line.text + "\n";
        }
        CHECK(top.find("MASTER VENN TURNED YOU DOWN.") != std::string::npos);
        CHECK(top.find(" TIME") == std::string::npos);  // no nameless count
    }
}

TEST_CASE("phase 13: the journal's clock is the casebook's -- 20:00 reads 20:00") {
    // The asks were stamped with the seconds since the session started, so a
    // run that began at 20:00 dated everything DAY 1 00:00. They carry the
    // case clock now, the same one the casebook's datelines read.
    Session world(gullConfig());
    const Actor* target = nullptr;
    for (const Actor& a : world.tavern().actors()) {
        if (a.present() && a.role() == ActorRole::Patron) {
            target = &a;
            break;
        }
    }
    REQUIRE(target != nullptr);
    SessionConfig talkCfg = gullConfig();
    talkCfg.spawnX = target->tileX();
    talkCfg.spawnY = target->tileY() + 1;
    talkCfg.spawnBand = target->band();  // on their floor: E answers the band you stand on
    Session session(talkCfg);
    session.body().setYaw(kFacingNorth);  // a tile north: look at them
    session.stepMany(MoveInput{}, 2);
    CHECK(session.talkTurn() >= 20 * 3600);
    REQUIRE_FALSE(
        session.tavern().dialogue().learnFromLead("mission-backroom", session.talkTurn()).empty());

    session.interact();
    REQUIRE(session.talking());
    const int blood = keywordTopic(session, "the-bloodletter");
    REQUIRE(blood >= 0);
    session.chooseTopic(static_cast<std::size_t>(blood));
    const JournalLog& log = session.tavern().dialogue().journalLog();
    REQUIRE(log.size() == 1U);
    const std::int32_t first = log.rows()[0].turn;
    CHECK(first >= 20 * 3600);
    CHECK(first < 20 * 3600 + 60);  // still 20:00

    // A minute on, the same ask again: a later stamp, a later time.
    session.stepMany(MoveInput{}, granadad::sim::kStepsPerSecond * 61);
    if (!session.talking()) {
        session.interact();
    }
    REQUIRE(session.talking());
    const int again = keywordTopic(session, "the-bloodletter");
    REQUIRE(again >= 0);
    session.chooseTopic(static_cast<std::size_t>(again));
    session.closeConversation();
    REQUIRE(log.size() == 2U);
    const std::int32_t second = log.rows()[1].turn;
    CHECK(second >= first + 60);

    // The page says so, top and column.
    session.toggleCasebook();
    REQUIRE(session.routeJournalKey(Key::I));
    REQUIRE(session.openJournalEntry(JournalEntryKind::Topic, "the-bloodletter"));
    const DialogueViewState view = session.journalIndexView();
    REQUIRE_FALSE(view.replyHistory.empty());
    CHECK(view.replyHistory.front().text.find("DAY 1 20:00.") != std::string::npos);
    REQUIRE(view.sideColumn.size() >= 2U);
    CHECK(view.sideColumn[0].text.find("DAY 1 20:00 -- ") == 0U);
    CHECK(view.sideColumn[1].text.find("DAY 1 20:0") == 0U);
    CHECK(view.sideColumn[1].text.find("DAY 1 20:00 -- ") != 0U);  // a later minute
}

TEST_CASE("phase 13: the side column sits in the left gutter and turns on whole thoughts") {
    for (const auto& [w, h] : {std::pair{640, 360}, std::pair{1280, 720}, std::pair{1920, 1080}}) {
        const SideColumnGeometry side = dialogueSideColumn(w, h);
        const CentreRect centre = hudCentreRect(w, h);
        CAPTURE(w);
        CHECK(side.usable);
        CHECK(side.bounds.x + side.bounds.w < centre.x0);
        CHECK(side.bounds.y >= centre.y0);
        CHECK(side.bounds.y + side.bounds.h <= centre.y1);
        CHECK(side.textRows >= 6);  // five or six asks' worth of lines, at least
    }
    // A page never opens on a blank and never strands a paragraph's first
    // line at its foot.
    std::vector<WrappedDialogueLine> lines;
    const auto para = [&lines](int entry, int count) {
        if (!lines.empty()) {
            WrappedDialogueLine gap;
            gap.entryIndex = entry;
            gap.blank = true;
            lines.push_back(gap);
        }
        for (int i = 0; i < count; ++i) {
            WrappedDialogueLine line;
            line.entryIndex = entry;
            line.text = "X";
            lines.push_back(line);
        }
    };
    para(0, 3);  // rows 0-2
    para(1, 3);  // gap 3, rows 4-6
    para(2, 2);  // gap 7, rows 8-9
    // Five rows: 0-4 would leave paragraph 1's first line alone at the foot.
    const std::vector<int> starts = sideColumnPageStarts(lines, 5);
    REQUIRE(starts.size() >= 2U);
    CHECK(starts[0] == 0);
    CHECK(starts[1] == 4);
    for (const int at : starts) {
        CHECK_FALSE(lines[static_cast<std::size_t>(at)].blank);
    }
}
