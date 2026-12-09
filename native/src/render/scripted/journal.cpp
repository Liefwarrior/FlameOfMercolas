// Scripted capture driver: Phase 13 journal index (--journal-index,
// --journal-entry=KEY, --journal-search=TEXT, --journal-talk=KEY,
// --journal-away=KEY).
//
// The index is built from a scripted conversation, played through the real
// verbs: Father Maell and Master Venn are each walked up to and asked about
// THE BLOODLETTER off the keyword list (one answers from his own business,
// one from the street's rumour), and Venn is asked about BLACK ICHOR, which
// he turns down. Then J opens the book and I opens the index over it, and
// every step after that is a key through Session::routeJournalKey -- the
// same router the window calls:
//
//   index  -- the list, ALL tab, alphabetical, NEW marks on the unasked.
//   entry  -- Down until the cursor is on KEY, then Enter.
//   search -- `/` then KEY's letters, one key each, the line left open.
//   talk   -- the entry, then Enter on its TALK / WAS AT row: in reach it
//             opens the speaker's page through interact(); out of reach it
//             opens the ward map on where they were met.
//   away   -- walk out of the Gull onto the street first (real steps, the
//             capture router's own walk), then as talk: nobody is in reach,
//             so the row is WAS AT and the map opens on the Gull with the
//             LAST MET banner over it.
#include "scripted.hpp"

#include <cctype>
#include <string>
#include <string_view>
#include <vector>

namespace granadad::render {

namespace {

[[nodiscard]] std::string journalNorm(std::string_view text) {
    std::string out;
    for (const char c : text) {
        if (c == '@' || c == '\'') {
            continue;
        }
        if (c == ' ' || c == '_') {
            out.push_back('-');
            continue;
        }
        out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
    }
    return out;
}

[[nodiscard]] int keywordTopicIndex(const Session& session, std::string_view topicId) {
    const std::vector<sim::Topic>& topics = session.tavern().dialogue().topics();
    for (std::size_t i = 0; i < topics.size(); ++i) {
        if (topics[i].kind == sim::TopicKind::Keyword && topics[i].arg == topicId) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

/// Asks the open conversation about a learned keyword topic off the list,
/// the way a row press does, and lets the reply finish arriving.
bool askOffTheList(Session& session, std::string_view topicId) {
    const int at = keywordTopicIndex(session, topicId);
    if (at < 0) {
        return false;
    }
    session.chooseTopic(static_cast<std::size_t>(at));
    session.stepMany(sim::MoveInput{}, 25);
    return true;
}

/// The scripted conversation the index is built from. True when every ask
/// landed.
bool playTheConversation(Session& session, JournalLineResult& out) {
    // The two leads' topics, the 12b capture line's own way in.
    (void)session.tavern().dialogue().learnFromLead("mission-backroom", session.talkTurn());
    (void)session.tavern().dialogue().learnFromLead("mission-flagstones", session.talkTurn());
    bool landed = true;
    if (!scripted::speakTo(session, "Father Maell")) {
        out.note += " maell-talk";
        landed = false;
    } else {
        session.stepMany(sim::MoveInput{}, 30);
        if (!askOffTheList(session, "the-bloodletter")) {
            out.note += " maell-ask";
            landed = false;
        }
        session.closeConversation();
    }
    if (!scripted::speakTo(session, "Master Venn")) {
        out.note += " venn-talk";
        landed = false;
    } else {
        session.stepMany(sim::MoveInput{}, 30);
        if (!askOffTheList(session, "the-bloodletter")) {
            out.note += " venn-ask";
            landed = false;
        }
        if (!askOffTheList(session, "black-ichor")) {
            out.note += " venn-refusal";
            landed = false;
        }
        session.closeConversation();
    }
    return landed;
}

[[nodiscard]] bool cursorOn(const Session& session, std::string_view want) {
    const sim::JournalIndex index = session.journalIndex();
    const std::vector<int> shown = session.journalVisible();
    const int cursor = session.journalCursor();
    if (cursor < 0 || static_cast<std::size_t>(cursor) >= shown.size()) {
        return false;
    }
    const sim::JournalEntry& entry =
        index.entries()[static_cast<std::size_t>(shown[static_cast<std::size_t>(cursor)])];
    const std::string norm = journalNorm(want);
    return journalNorm(entry.key) == norm || journalNorm(entry.title) == norm;
}

/// Down until the cursor is on `want`, then Enter. False when a whole lap
/// of the list never found it.
bool openByKeys(Session& session, std::string_view want) {
    const std::size_t lap = session.journalVisible().size();
    for (std::size_t i = 0; i <= lap; ++i) {
        if (cursorOn(session, want)) {
            return session.routeJournalKey(Key::Enter) && session.journalEntryOpen();
        }
        (void)session.routeJournalKey(Key::Down);
    }
    return false;
}

void fillResult(const Session& session, JournalLineResult& out) {
    const sim::JournalIndex index = session.journalIndex();
    out.entries = static_cast<int>(index.size());
    out.visible = static_cast<int>(session.journalVisible().size());
    out.filter = std::string(sim::journalFilterName(session.journalFilter()));
    out.search = session.journalSearch();
    out.asks = static_cast<int>(session.tavern().dialogue().journalLog().size());
    if (session.journalEntryOpen()) {
        if (const sim::JournalEntry* entry =
                index.find(session.journalEntryKind(), session.journalEntryKey());
            entry != nullptr) {
            out.entryTitle = entry->title;
            out.refused = static_cast<int>(entry->refused.size());
            out.links = static_cast<int>(entry->links.size());
        }
        const std::vector<JournalEntryRow> rows = session.journalEntryRows();
        out.rows = static_cast<int>(rows.size());
        if (!rows.empty()) {
            out.firstRow = rows.front().label;
        }
    }
}

}  // namespace

JournalLineResult runJournalLine(Session& session, const std::string& mode,
                                 const std::string& arg) {
    JournalLineResult out;
    out.mode = mode.empty() ? "index" : mode;
    out.arg = arg;
    if (out.mode != "index" && out.mode != "entry" && out.mode != "search" &&
        out.mode != "talk" && out.mode != "away" && out.mode != "book") {
        out.modeValid = false;
        return out;
    }
    const bool talked = playTheConversation(session, out);

    // Venn was the last one talked to, so he is still in reach of the body;
    // Maell, wherever the walk to Venn left him, most likely is not. Those
    // are the two halves of the link back (--journal-talk=master-venn and
    // --journal-talk=father-maell), and the summary line says which one ran.

    if (out.mode == "away") {
        scripted::walkToTile(session, sim::docks::kSpawnTileX, sim::docks::kSpawnTileY);
        session.stepMany(sim::MoveInput{}, 10);
    }

    // J, then I: the book, then the index over it.
    session.toggleCasebook();
    session.stepMany(sim::MoveInput{}, 30);
    if (out.mode == "book") {
        // THE DOOR IN: the book itself, its foot showing the INDEX key now
        // that somebody has told you something.
        fillResult(session, out);
        out.indexKey = session.casebookPageOpen() ? session.casebookPageState().indexKey
                                                  : std::string();
        out.ok = talked && session.casebookPageOpen() && !out.indexKey.empty();
        return out;
    }
    if (!session.routeJournalKey(Key::I) || !session.journalIndexOpen()) {
        out.note += " no-index";
        fillResult(session, out);
        return out;
    }

    if (out.mode == "index") {
        fillResult(session, out);
        out.ok = talked && out.entries >= 5 && session.journalIndexOpen();
        return out;
    }
    if (out.mode == "search") {
        (void)session.routeJournalKey(Key::Slash);
        for (const char c : arg) {
            Key key = Key::None;
            if (c >= 'a' && c <= 'z') {
                key = static_cast<Key>(static_cast<int>(Key::A) + (c - 'a'));
            } else if (c >= 'A' && c <= 'Z') {
                key = static_cast<Key>(static_cast<int>(Key::A) + (c - 'A'));
            } else if (c >= '0' && c <= '9') {
                key = static_cast<Key>(static_cast<int>(Key::Num0) + (c - '0'));
            } else if (c == ' ') {
                key = Key::Space;
            } else if (c == '-') {
                key = Key::Minus;
            }
            (void)session.routeJournalKey(key);
        }
        fillResult(session, out);
        out.ok = talked && session.journalTyping() && out.visible >= 1 &&
                 out.visible < out.entries;
        return out;
    }

    if (!openByKeys(session, arg)) {
        out.note += " no-entry";
        fillResult(session, out);
        return out;
    }
    if (out.mode == "entry") {
        fillResult(session, out);
        out.ok = talked && session.journalEntryOpen();
        return out;
    }

    // talk / away: the first row is the way back, when there is one.
    fillResult(session, out);
    (void)session.routeJournalKey(Key::Enter);
    session.stepMany(sim::MoveInput{}, 30);
    if (session.talking()) {
        out.talk = "talking";
        out.speaker = session.tavern().dialogue().speaker().name;
    } else if (session.districtMapOpen()) {
        out.talk = "map";
        out.banner = session.journalMapBanner();
    } else {
        out.talk = "none";
    }
    out.ok = talked && (out.mode == "away" ? out.talk == "map" && !out.banner.empty()
                                           : out.talk != "none");
    return out;
}

}  // namespace granadad::render
