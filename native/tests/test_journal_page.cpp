// Phase 13 (OBLIVION-PLAN section 8.6): the journal index page. The link back
// goes through the real talk path when the speaker is in reach and through
// the ward map when they are not; the page answers the keyboard and the pad
// on the same router the window calls (Session::routeJournalKey), and every
// row it draws has a key on both.

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/controls.hpp"
#include "granadad/render/dialogue_view.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/dialogue.hpp"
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
    talkCfg.spawnBand = 0;
    Session session(talkCfg);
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
    const std::string personKey = "@" + journalFold(speakerName);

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
    REQUIRE(away.routeJournalKey(Key::Enter));
    CHECK_FALSE(away.talking());
    CHECK(away.districtMapOpen());
    CHECK(away.districtMapSelected() >= 0);
    CHECK_FALSE(away.journalIndexOpen());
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
    REQUIRE(session.openJournalEntry(JournalEntryKind::Person, "@FATHER MAELL"));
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
    CHECK(session.journalEntryKey() == "@FATHER MAELL");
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
    CHECK(view.caseRef.find("ESC") != std::string::npos);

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
    CHECK(view.caseRef.find('/') == std::string::npos);
    CHECK(view.caseRef.find("FILTER") != std::string::npos);
    CHECK(view.caseRef.find("PAGE") != std::string::npos);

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
