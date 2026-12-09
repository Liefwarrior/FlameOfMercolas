// Phase 13 (OBLIVION-PLAN section 8.6): the journal log and the topic index.
// The log keeps what was said, word for word, and every refusal; the cap
// drops repeats before firsts; the EL v1 codec round-trips and refuses a bad
// payload without touching what it was handed; the EL13 fold writes nothing
// while the log is empty (so no baseline moves); and the index built from one
// scripted conversation files every entry under the right kind, links both
// ways to entries that exist, sorts the same way twice and narrows by filter
// and by search.

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/session.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/dialogue_topics.hpp"
#include "granadad/sim/journal_index.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/world_hash.hpp"

namespace content = granadad::content;
namespace render = granadad::render;
using namespace granadad::sim;

namespace {

JournalLogRow makeRow(std::int32_t turn, std::int32_t actorId, std::string topic,
                      TopicAnswerTier tier = TopicAnswerTier::Person,
                      std::string text = "Nothing on that.", std::string name = "Test Speaker") {
    JournalLogRow row;
    row.turn = turn;
    row.actorId = actorId;
    row.speakerName = std::move(name);
    row.topicId = std::move(topic);
    row.tier = tier;
    row.text = std::move(text);
    row.siteX = 10;
    row.siteY = 12;
    row.siteBand = 0;
    return row;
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

/// The bytes one EL v1 row takes, so a test can find the row after it.
std::size_t rowBytes(const JournalLogRow& row) {
    return 4U + 4U + (4U + row.speakerName.size()) + (4U + row.topicId.size()) + 1U +
           (4U + row.text.size()) + 4U + 4U + 4U;
}

void putU32At(std::vector<std::uint8_t>& b, std::size_t at, std::uint32_t v) {
    b[at] = static_cast<std::uint8_t>(v & 0xFFU);
    b[at + 1] = static_cast<std::uint8_t>((v >> 8U) & 0xFFU);
    b[at + 2] = static_cast<std::uint8_t>((v >> 16U) & 0xFFU);
    b[at + 3] = static_cast<std::uint8_t>((v >> 24U) & 0xFFU);
}

/// The scripted conversation: two leads learned, Father Maell asked about the
/// Bloodletter, Master Venn asked about it and about black ichor, which he
/// turns down.
void playTheConversation(DialogueDirector& talk) {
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

render::SessionConfig plainConfig() {
    render::SessionConfig cfg;
    cfg.contentDir = content::contentDir();
    cfg.timeOfDay = 20 * 3600;
    return cfg;
}

bool hasLink(const std::vector<JournalLink>& links, JournalEntryKind kind, std::string_view key) {
    for (const JournalLink& link : links) {
        if (link.kind == kind && link.key == key) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST_CASE("phase 13: the journal log keeps answers and refusals, cleans what it is given") {
    JournalLog log;
    CHECK(log.empty());
    CHECK(log.record(makeRow(4, 10, "the-bloodletter")));
    CHECK(log.record(makeRow(5, 11, "black-ichor", TopicAnswerTier::Deflection)));
    REQUIRE(log.size() == 2U);
    CHECK_FALSE(log.rows()[0].deflected());
    CHECK(log.rows()[1].deflected());

    // Nothing to keep: no answer tier, a broken marker, an empty topic.
    CHECK_FALSE(log.record(makeRow(6, 10, "the-bloodletter", TopicAnswerTier::None)));
    CHECK_FALSE(log.record(makeRow(6, 10, "the-bloodletter", TopicAnswerTier::Person,
                                   "Look at {the-outfall")));
    CHECK_FALSE(log.record(makeRow(6, 10, "")));
    CHECK_FALSE(log.record(makeRow(6, 10, "the-bloodletter", TopicAnswerTier::Person,
                                   std::string(kJournalTextMax + 1, 'a'))));
    CHECK(log.size() == 2U);

    // A name that cannot be drawn is drawn as spaces; turns never run back.
    CHECK(log.record(makeRow(2, 12, "the-outfall", TopicAnswerTier::General,
                             "By the {the-outfall|grate}.", std::string("Ma\x01" "ell"))));
    REQUIRE(log.size() == 3U);
    CHECK(log.rows()[2].speakerName == "Ma ell");
    CHECK(log.rows()[2].turn == 5);

    CHECK(log.isFirst(0));
    CHECK(log.record(makeRow(9, 10, "the-bloodletter")));
    CHECK_FALSE(log.isFirst(3));
}

TEST_CASE("phase 13: at the cap the log drops repeats before firsts") {
    JournalLog log;
    for (std::size_t i = 0; i < kJournalLogMaxRows; ++i) {
        REQUIRE(log.record(makeRow(static_cast<std::int32_t>(i), 1, "a")));
    }
    REQUIRE(log.size() == kJournalLogMaxRows);
    CHECK(log.record(makeRow(1000, 2, "b")));
    CHECK(log.size() == kJournalLogMaxRows);
    CHECK(log.rows().front().actorId == 1);
    CHECK(log.rows().front().turn == 0);
    CHECK(log.rows().back().actorId == 2);

    // Every row a first: a repeat is the row to lose, a new first pushes the
    // oldest first out.
    JournalLog firsts;
    for (std::size_t i = 0; i < kJournalLogMaxRows; ++i) {
        REQUIRE(firsts.record(makeRow(static_cast<std::int32_t>(i), static_cast<std::int32_t>(i), "t")));
    }
    CHECK_FALSE(firsts.record(makeRow(5000, 5, "t")));
    CHECK(firsts.size() == kJournalLogMaxRows);
    CHECK(firsts.record(makeRow(5000, 999, "t")));
    CHECK(firsts.size() == kJournalLogMaxRows);
    CHECK(firsts.rows().front().actorId == 1);
    CHECK(firsts.rows().back().actorId == 999);
}

TEST_CASE("phase 13: EL v1 round-trips and refuses a bad payload without touching the log") {
    JournalLog log;
    REQUIRE(log.record(makeRow(4, 10, "the-bloodletter", TopicAnswerTier::Person,
                               "Look at the {black-ichor|flagstones}.", "Father Maell")));
    REQUIRE(log.record(makeRow(7, 11, "black-ichor", TopicAnswerTier::Deflection,
                               "Nothing on that.", "Master Venn")));
    const std::vector<std::uint8_t> bytes = log.encode();
    REQUIRE(bytes.size() > 8U);
    CHECK(bytes[0] == 'E');
    CHECK(bytes[1] == 'L');
    CHECK(bytes[2] == 1U);
    CHECK(bytes[3] == 0U);

    JournalLog back;
    REQUIRE(JournalLog::decode(bytes.data(), bytes.size(), back));
    REQUIRE(back.size() == log.size());
    for (std::size_t i = 0; i < log.size(); ++i) {
        const JournalLogRow& a = log.rows()[i];
        const JournalLogRow& b = back.rows()[i];
        CHECK(a.turn == b.turn);
        CHECK(a.actorId == b.actorId);
        CHECK(a.speakerName == b.speakerName);
        CHECK(a.topicId == b.topicId);
        CHECK(a.tier == b.tier);
        CHECK(a.text == b.text);
        CHECK(a.siteX == b.siteX);
        CHECK(a.siteY == b.siteY);
        CHECK(a.siteBand == b.siteBand);
    }
    CHECK(back.encode() == bytes);

    // The empty log is a valid payload too.
    JournalLog none;
    const std::vector<std::uint8_t> emptyBytes = none.encode();
    JournalLog emptyBack;
    CHECK(JournalLog::decode(emptyBytes.data(), emptyBytes.size(), emptyBack));
    CHECK(emptyBack.empty());

    // Every refusal leaves the target exactly as it was.
    JournalLog target;
    REQUIRE(target.record(makeRow(1, 3, "the-outfall")));
    const std::vector<std::uint8_t> before = target.encode();
    const auto refuses = [&](std::vector<std::uint8_t> bad, const TopicCatalog* cat = nullptr) {
        const bool took = JournalLog::decode(bad.data(), bad.size(), target, cat);
        CHECK_FALSE(took);
        CHECK(target.encode() == before);
    };

    for (std::size_t cut = 0; cut < bytes.size(); ++cut) {
        CAPTURE(cut);
        refuses(std::vector<std::uint8_t>(bytes.begin(),
                                          bytes.begin() + static_cast<std::ptrdiff_t>(cut)));
    }
    {
        std::vector<std::uint8_t> b = bytes;
        b[0] = 'X';
        refuses(b);
    }
    {
        std::vector<std::uint8_t> b = bytes;
        b[2] = 2U;
        refuses(b);
    }
    {
        std::vector<std::uint8_t> b = bytes;
        b[3] = 1U;
        refuses(b);
    }
    {
        std::vector<std::uint8_t> b = bytes;
        putU32At(b, 4, static_cast<std::uint32_t>(kJournalLogMaxRows + 1));
        refuses(b);
    }
    {
        std::vector<std::uint8_t> b = bytes;
        b.push_back(0U);
        refuses(b);
    }
    const std::size_t row0 = 8U;
    const std::size_t nameAt = row0 + 4U + 4U + 4U;
    {
        std::vector<std::uint8_t> b = bytes;
        b[nameAt] = 0x01U;  // a control byte in the speaker's name
        refuses(b);
    }
    const JournalLogRow& first = log.rows()[0];
    const std::size_t tierAt = nameAt + first.speakerName.size() + 4U + first.topicId.size();
    for (const std::uint8_t tier : {std::uint8_t{0}, std::uint8_t{6}, std::uint8_t{200}}) {
        std::vector<std::uint8_t> b = bytes;
        b[tierAt] = tier;
        refuses(b);
    }
    {
        // The second row's turn running back behind the first's.
        std::vector<std::uint8_t> b = bytes;
        putU32At(b, row0 + rowBytes(first), 2U);
        refuses(b);
    }
    {
        // A topic the catalog has never heard of, when there is a catalog.
        JournalLog odd;
        REQUIRE(odd.record(makeRow(1, 3, "no-such-topic")));
        const std::vector<std::uint8_t> oddBytes = odd.encode();
        render::Session session(plainConfig());
        refuses(oddBytes, &session.tavern().dialogue().topicCatalog());
        JournalLog loose;
        CHECK(JournalLog::decode(oddBytes.data(), oddBytes.size(), loose));
    }
}

TEST_CASE("phase 13: the EL13 fold writes nothing empty, and a scripted talk folds the same twice") {
    HashSink emptySink(0x13ULL);
    const JournalLog empty;
    empty.hashInto(emptySink);
    CHECK(emptySink.total_bytes() == 0U);

    // A Tavern that has heard nothing hashes exactly as it did before the
    // log existed: the fold is the log's alone and the log is empty.
    render::Session quiet(plainConfig());
    CHECK(quiet.tavern().dialogue().journalLog().empty());

    const auto runScript = [] {
        render::Session s(plainConfig());
        playTheConversation(s.tavern().dialogue());
        HashSink hs(0xCAFEULL);
        s.tavern().hash_into(hs);
        return std::pair<std::uint64_t, std::vector<std::uint8_t>>{hs.finished(),
                                                                  s.tavern().encodeJournalLog()};
    };
    const auto [h1, log1] = runScript();
    const auto [h2, log2] = runScript();
    CHECK(h1 == h2);
    CHECK(log1 == log2);

    // The log is part of what the hash sees: learn the same topics without
    // the asks and the hash is not the same.
    render::Session learnedOnly(plainConfig());
    (void)learnedOnly.tavern().dialogue().learnFromLead("mission-backroom", 1);
    (void)learnedOnly.tavern().dialogue().learnFromLead("mission-flagstones", 1);
    HashSink hl(0xCAFEULL);
    learnedOnly.tavern().hash_into(hl);
    CHECK(hl.finished() != h1);

    // And the Tavern's own wrapper carries the log across whole.
    render::Session loaded(plainConfig());
    REQUIRE(loaded.tavern().decodeJournalLog(log1.data(), log1.size()));
    CHECK(loaded.tavern().encodeJournalLog() == log1);
    const std::vector<std::uint8_t> junk{'E', 'L', 9, 0};
    CHECK_FALSE(loaded.tavern().decodeJournalLog(junk.data(), junk.size()));
    CHECK(loaded.tavern().encodeJournalLog() == log1);
}

TEST_CASE("phase 13: the index built from a scripted conversation, and every link back") {
    render::Session session(plainConfig());
    DialogueDirector& talk = session.tavern().dialogue();
    playTheConversation(talk);
    REQUIRE(talk.journalLog().size() == 3U);
    CHECK_FALSE(talk.journalLog().rows()[0].deflected());
    CHECK(talk.journalLog().rows()[2].deflected());

    const JournalIndex index =
        buildJournalIndex(talk.learnedTopics(), talk.journalLog(), talk.topicCatalog(), nullptr,
                          nullptr);
    REQUIRE_FALSE(index.empty());

    // The people, from the log.
    const JournalEntry* maell = index.find(JournalEntryKind::Person, "@FATHER MAELL");
    const JournalEntry* venn = index.find(JournalEntryKind::Person, "@MASTER VENN");
    REQUIRE(maell != nullptr);
    REQUIRE(venn != nullptr);
    CHECK(maell->title == "FATHER MAELL");
    REQUIRE(maell->said.size() == 1U);
    CHECK_FALSE(maell->said[0].deflected);
    CHECK(maell->said[0].parsed.valid);
    CHECK(maell->talkActorId == 10);
    CHECK(hasLink(maell->links, JournalEntryKind::Topic, "the-bloodletter"));
    REQUIRE(venn->refused.size() == 1U);
    CHECK(venn->refused[0] == "BLACK ICHOR");
    CHECK(venn->talkActorId == 11);

    // The topics, filed by what they are.
    const JournalEntry* blood = index.find(JournalEntryKind::Topic, "the-bloodletter");
    const JournalEntry* ichor = index.find(JournalEntryKind::Topic, "black-ichor");
    const JournalEntry* outfall = index.find(JournalEntryKind::Place, "the-outfall");
    REQUIRE(blood != nullptr);
    REQUIRE(ichor != nullptr);
    REQUIRE(outfall != nullptr);
    CHECK(index.find(JournalEntryKind::Topic, "the-outfall") == nullptr);
    CHECK_FALSE(blood->said.empty());
    CHECK(hasLink(blood->links, JournalEntryKind::Person, "@FATHER MAELL"));
    CHECK(hasLink(blood->links, JournalEntryKind::Place, "the-outfall"));
    CHECK(hasLink(outfall->backlinks, JournalEntryKind::Topic, "the-bloodletter"));
    // Venn turned black ichor down: the link from him says so.
    bool vennRefusedLink = false;
    for (const JournalLink& link : ichor->links) {
        if (link.kind == JournalEntryKind::Person && link.key == "@MASTER VENN") {
            vennRefusedLink = link.refused;
        }
    }
    CHECK(vennRefusedLink);
    // Asked topics are no longer NEW; a topic only heard about still is.
    CHECK_FALSE(blood->isNew);
    CHECK_FALSE(ichor->isNew);
    CHECK(outfall->isNew);

    // Every link lands on an entry, none on itself, and each has its echo.
    for (const JournalEntry& entry : index.entries()) {
        CAPTURE(entry.key);
        for (const JournalLink& link : entry.links) {
            const JournalEntry* target = index.find(link.kind, link.key);
            REQUIRE(target != nullptr);
            CHECK_FALSE((link.kind == entry.kind && link.key == entry.key));
            CHECK(hasLink(target->backlinks, entry.kind, entry.key));
        }
        for (const JournalLink& link : entry.backlinks) {
            CHECK(index.find(link.kind, link.key) != nullptr);
        }
    }

    // Alphabetical, the same order twice, and THE does not count.
    for (std::size_t i = 1; i < index.size(); ++i) {
        CHECK(index.entries()[i - 1].sortKey <= index.entries()[i].sortKey);
    }
    CHECK(journalSortKey("THE OUTFALL") == "OUTFALL");
    const JournalIndex again =
        buildJournalIndex(talk.learnedTopics(), talk.journalLog(), talk.topicCatalog(), nullptr,
                          nullptr);
    REQUIRE(again.size() == index.size());
    for (std::size_t i = 0; i < index.size(); ++i) {
        CHECK(again.entries()[i].key == index.entries()[i].key);
        CHECK(again.entries()[i].links.size() == index.entries()[i].links.size());
    }

    // The filters partition ALL.
    const std::vector<int> all = index.visible(JournalFilter::All, "");
    CHECK(all.size() == index.size());
    std::size_t partitioned = 0;
    for (const JournalFilter f : {JournalFilter::Topics, JournalFilter::People,
                                  JournalFilter::Places, JournalFilter::Leads}) {
        const std::vector<int> shown = index.visible(f, "");
        partitioned += shown.size();
        for (const int at : shown) {
            CHECK(journalFilterAdmits(f, index.entries()[static_cast<std::size_t>(at)].kind));
        }
    }
    CHECK(partitioned == index.size());
    const std::vector<int> people = index.visible(JournalFilter::People, "");
    CHECK(people.size() == 2U);
    CHECK(index.visible(JournalFilter::Leads, "").empty());  // no book handed in

    // Search narrows, folds case, and an empty line gives everything back.
    const std::vector<int> found = index.visible(JournalFilter::All, "maEll");
    REQUIRE(found.size() == 1U);
    CHECK(index.entries()[static_cast<std::size_t>(found[0])].key == "@FATHER MAELL");
    CHECK(index.visible(JournalFilter::All, "zzzz").empty());
    CHECK(index.visible(JournalFilter::All, "") == all);
    CHECK(index.visible(JournalFilter::People, "ICHOR").empty());
    CHECK(index.visible(JournalFilter::Topics, "ichor").size() == 1U);
}
