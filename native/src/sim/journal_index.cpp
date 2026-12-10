#include "granadad/sim/journal_index.hpp"

#include <algorithm>
#include <utility>

#include "granadad/sim/casebook.hpp"

namespace granadad::sim {

namespace {

constexpr std::uint32_t kJournalHashTag = 0x454C3133U;  // "EL13"

void putU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

void putString(std::vector<std::uint8_t>& out, std::string_view s) {
    putU32(out, static_cast<std::uint32_t>(s.size()));
    out.insert(out.end(), s.begin(), s.end());
}

[[nodiscard]] bool allDrawable(std::string_view s) noexcept {
    return std::all_of(s.begin(), s.end(), [](char ch) { return isDialogueDrawableChar(ch); });
}

/// The text a row may carry: something said, short enough, every marker
/// well formed and every glyph left once the markers are gone drawable.
[[nodiscard]] bool textSurvives(std::string_view text) {
    if (text.empty() || text.size() > kJournalTextMax) {
        return false;
    }
    const ParsedTopicText parsed = parseTopicMarkers(text);
    return parsed.valid && allDrawable(parsed.plainText);
}

[[nodiscard]] bool topicIdSurvives(std::string_view id) noexcept {
    return !id.empty() && id.size() <= kJournalNameMax && allDrawable(id);
}

[[nodiscard]] bool sameAsk(const JournalLogRow& a, const JournalLogRow& b) noexcept {
    return a.actorId == b.actorId && a.topicId == b.topicId && a.deflected() == b.deflected();
}

}  // namespace

// ---------------------------------------------------------------------------
// JournalLog
// ---------------------------------------------------------------------------

bool JournalLog::isFirst(std::size_t index) const noexcept {
    if (index >= rows_.size()) {
        return false;
    }
    for (std::size_t i = 0; i < index; ++i) {
        if (sameAsk(rows_[i], rows_[index])) {
            return false;
        }
    }
    return true;
}

bool JournalLog::record(JournalLogRow row) {
    if (row.tier == TopicAnswerTier::None ||
        static_cast<std::uint8_t>(row.tier) > static_cast<std::uint8_t>(TopicAnswerTier::Deflection)) {
        return false;
    }
    if (!topicIdSurvives(row.topicId) || !textSurvives(row.text)) {
        return false;
    }
    if (row.speakerName.size() > kJournalNameMax) {
        row.speakerName.resize(kJournalNameMax);
    }
    for (char& ch : row.speakerName) {
        if (!isDialogueDrawableChar(ch)) {
            ch = ' ';
        }
    }
    row.actorId = std::max(row.actorId, -1);
    row.siteX = std::max(row.siteX, -1);
    row.siteY = std::max(row.siteY, -1);
    row.siteBand = std::max(row.siteBand, -1);
    row.turn = std::max(row.turn, 0);
    if (!rows_.empty()) {
        row.turn = std::max(row.turn, rows_.back().turn);
    }
    if (rows_.size() >= kJournalLogMaxRows) {
        // THE CAP. The oldest repeat goes first, so the first answer and the
        // first refusal a person gave on a topic are the last things to go.
        std::size_t drop = rows_.size();
        for (std::size_t i = 0; i < rows_.size(); ++i) {
            if (!isFirst(i)) {
                drop = i;
                break;
            }
        }
        if (drop == rows_.size()) {
            // Every row kept is a first. A repeat of one of them is the row
            // to lose; a new first pushes the oldest first out.
            for (const JournalLogRow& kept : rows_) {
                if (sameAsk(kept, row)) {
                    return false;
                }
            }
            drop = 0;
        }
        rows_.erase(rows_.begin() + static_cast<std::ptrdiff_t>(drop));
    }
    rows_.push_back(std::move(row));
    return true;
}

void JournalLog::hashInto(HashSink& sink) const {
    if (rows_.empty()) {
        return;
    }
    auto hashString = [&sink](std::string_view s) {
        sink.put_int(static_cast<std::uint32_t>(s.size()));
        for (const char ch : s) {
            sink.put_byte(static_cast<std::uint8_t>(ch));
        }
    };
    sink.put_int(kJournalHashTag);
    sink.put_int(static_cast<std::uint32_t>(rows_.size()));
    for (const JournalLogRow& row : rows_) {
        sink.put_int(static_cast<std::uint32_t>(row.turn));
        sink.put_int(static_cast<std::uint32_t>(row.actorId));
        hashString(row.speakerName);
        hashString(row.topicId);
        sink.put_byte(static_cast<std::uint8_t>(row.tier));
        hashString(row.text);
        sink.put_int(static_cast<std::uint32_t>(row.siteX));
        sink.put_int(static_cast<std::uint32_t>(row.siteY));
        sink.put_int(static_cast<std::uint32_t>(row.siteBand));
    }
}

std::vector<std::uint8_t> JournalLog::encode() const {
    std::vector<std::uint8_t> out;
    out.reserve(8U + rows_.size() * 96U);
    out.push_back('E');
    out.push_back('L');
    out.push_back(1U);
    out.push_back(0U);  // flags, must be 0
    putU32(out, static_cast<std::uint32_t>(rows_.size()));
    for (const JournalLogRow& row : rows_) {
        putU32(out, static_cast<std::uint32_t>(row.turn));
        putU32(out, static_cast<std::uint32_t>(row.actorId));
        putString(out, row.speakerName);
        putString(out, row.topicId);
        out.push_back(static_cast<std::uint8_t>(row.tier));
        putString(out, row.text);
        putU32(out, static_cast<std::uint32_t>(row.siteX));
        putU32(out, static_cast<std::uint32_t>(row.siteY));
        putU32(out, static_cast<std::uint32_t>(row.siteBand));
    }
    return out;
}

bool JournalLog::decode(const std::uint8_t* data, std::size_t size, JournalLog& out,
                        const TopicCatalog* catalog) {
    if (data == nullptr || size < 8U || data[0] != 'E' || data[1] != 'L' || data[2] != 1U ||
        data[3] != 0U) {
        return false;
    }
    std::size_t pos = 4U;
    auto readU8 = [&](std::uint8_t& v) -> bool {
        if (pos + 1U > size) {
            return false;
        }
        v = data[pos++];
        return true;
    };
    auto readU32 = [&](std::uint32_t& v) -> bool {
        if (pos + 4U > size) {
            return false;
        }
        v = static_cast<std::uint32_t>(data[pos]) |
            (static_cast<std::uint32_t>(data[pos + 1U]) << 8U) |
            (static_cast<std::uint32_t>(data[pos + 2U]) << 16U) |
            (static_cast<std::uint32_t>(data[pos + 3U]) << 24U);
        pos += 4U;
        return true;
    };
    auto readI32 = [&](std::int32_t& v) -> bool {
        std::uint32_t raw = 0;
        if (!readU32(raw)) {
            return false;
        }
        v = static_cast<std::int32_t>(raw);
        return true;
    };
    auto readStr = [&](std::string& s, std::size_t maxLen) -> bool {
        std::uint32_t len = 0;
        if (!readU32(len) || len > maxLen || len > size - pos) {
            return false;
        }
        s.assign(reinterpret_cast<const char*>(data + pos), len);
        pos += len;
        return true;
    };

    std::uint32_t count = 0;
    if (!readU32(count) || count > kJournalLogMaxRows) {
        return false;
    }
    std::vector<JournalLogRow> parsed;
    parsed.reserve(count);
    std::int32_t lastTurn = 0;
    for (std::uint32_t i = 0; i < count; ++i) {
        JournalLogRow row;
        std::uint8_t tier = 0;
        if (!readI32(row.turn) || !readI32(row.actorId) ||
            !readStr(row.speakerName, kJournalNameMax) ||
            !readStr(row.topicId, kJournalNameMax) || !readU8(tier) ||
            !readStr(row.text, kJournalTextMax) || !readI32(row.siteX) || !readI32(row.siteY) ||
            !readI32(row.siteBand)) {
            return false;
        }
        if (tier < static_cast<std::uint8_t>(TopicAnswerTier::Person) ||
            tier > static_cast<std::uint8_t>(TopicAnswerTier::Deflection)) {
            return false;
        }
        row.tier = static_cast<TopicAnswerTier>(tier);
        if (row.turn < lastTurn || row.actorId < -1 || row.siteX < -1 || row.siteY < -1 ||
            row.siteBand < -1) {
            return false;
        }
        if (!allDrawable(row.speakerName) || !topicIdSurvives(row.topicId) ||
            !textSurvives(row.text)) {
            return false;
        }
        if (catalog != nullptr && catalog->find(row.topicId) == nullptr) {
            return false;
        }
        lastTurn = row.turn;
        parsed.push_back(std::move(row));
    }
    if (pos != size) {
        return false;
    }
    out.rows_ = std::move(parsed);
    return true;
}

// ---------------------------------------------------------------------------
// Names, folds, filters
// ---------------------------------------------------------------------------

std::string_view journalKindName(JournalEntryKind kind) noexcept {
    switch (kind) {
        case JournalEntryKind::Topic:
            return "TOPIC";
        case JournalEntryKind::Person:
            return "PERSON";
        case JournalEntryKind::Place:
            return "PLACE";
        case JournalEntryKind::Lead:
            return "LEAD";
    }
    return "TOPIC";
}

std::string_view journalFilterName(JournalFilter filter) noexcept {
    switch (filter) {
        case JournalFilter::All:
            return "ALL";
        case JournalFilter::Topics:
            return "TOPICS";
        case JournalFilter::People:
            return "PEOPLE";
        case JournalFilter::Places:
            return "PLACES";
        case JournalFilter::Leads:
            return "LEADS";
    }
    return "ALL";
}

bool journalFilterAdmits(JournalFilter filter, JournalEntryKind kind) noexcept {
    switch (filter) {
        case JournalFilter::All:
            return true;
        case JournalFilter::Topics:
            return kind == JournalEntryKind::Topic;
        case JournalFilter::People:
            return kind == JournalEntryKind::Person;
        case JournalFilter::Places:
            return kind == JournalEntryKind::Place;
        case JournalFilter::Leads:
            return kind == JournalEntryKind::Lead;
    }
    return true;
}

std::string journalFold(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (const char ch : text) {
        const unsigned char uc = static_cast<unsigned char>(ch);
        if (uc < 32U || uc > 126U) {
            out.push_back('?');
        } else if (ch >= 'a' && ch <= 'z') {
            out.push_back(static_cast<char>(ch - 'a' + 'A'));
        } else {
            out.push_back(ch);
        }
    }
    return out;
}

std::string journalSortKey(std::string_view title) {
    std::string folded = journalFold(title);
    if (folded.size() > 4U && folded.compare(0, 4, "THE ") == 0) {
        folded.erase(0, 4);
    }
    return folded;
}

bool journalSearchMatches(const JournalEntry& entry, std::string_view needle) {
    if (needle.empty()) {
        return true;
    }
    return journalFold(entry.title).find(journalFold(needle)) != std::string::npos;
}

// ---------------------------------------------------------------------------
// JournalIndex
// ---------------------------------------------------------------------------

const JournalEntry* JournalIndex::find(JournalEntryKind kind, std::string_view key) const noexcept {
    const int at = indexOf(kind, key);
    return at < 0 ? nullptr : &entries_[static_cast<std::size_t>(at)];
}

int JournalIndex::indexOf(JournalEntryKind kind, std::string_view key) const noexcept {
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (entries_[i].kind == kind && entries_[i].key == key) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::vector<int> JournalIndex::visible(JournalFilter filter, std::string_view search) const {
    std::vector<int> out;
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (journalFilterAdmits(filter, entries_[i].kind) &&
            journalSearchMatches(entries_[i], search)) {
            out.push_back(static_cast<int>(i));
        }
    }
    return out;
}

JournalIndex buildJournalIndex(const LearnedTopics& learned, const JournalLog& log,
                               const TopicCatalog& catalog, const CasebookRaws* raws,
                               const Casebook* book) {
    JournalIndex out;
    std::vector<JournalEntry>& all = out.entries_;

    const auto topicEntry = [&all](std::string_view topicId) -> int {
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (!all[i].topicId.empty() && all[i].topicId == topicId) {
                return static_cast<int>(i);
            }
        }
        return -1;
    };
    // PEOPLE ARE WHO THEY ARE, NOT WHAT THEY ARE CALLED: an entry is found
    // by actor id. The name only matters once, to let a person topic with
    // that name become the speaker's own entry.
    const auto personEntry = [&all](std::int32_t actorId) -> int {
        if (actorId < 0) {
            return -1;
        }
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (all[i].kind == JournalEntryKind::Person && all[i].personActorId == actorId) {
                return static_cast<int>(i);
            }
        }
        return -1;
    };
    const auto ensurePerson = [&all, &personEntry](std::int32_t actorId,
                                                   std::string_view name) -> int {
        const int found = personEntry(actorId);
        if (found >= 0) {
            return found;
        }
        const std::string folded = journalFold(name);
        for (std::size_t i = 0; i < all.size(); ++i) {
            JournalEntry& topic = all[i];
            if (topic.kind == JournalEntryKind::Person && !topic.topicId.empty() &&
                topic.personActorId < 0 && journalFold(topic.title) == folded) {
                topic.personActorId = actorId;
                return static_cast<int>(i);
            }
        }
        JournalEntry person;
        person.kind = JournalEntryKind::Person;
        person.title = folded;
        person.key = "@" + std::to_string(actorId);
        person.personActorId = actorId;
        all.push_back(std::move(person));
        return static_cast<int>(all.size()) - 1;
    };

    // 1. EVERY LEARNED TOPIC. A place-category topic files as a PLACE and a
    // person-category one as a PERSON; the rest are TOPICs.
    for (const LearnedTopicRecord& rec : learned.entries()) {
        const DialogueTopicDef* def = catalog.find(rec.topicId);
        if (def == nullptr) {
            continue;
        }
        JournalEntry entry;
        entry.kind = def->category == "place"    ? JournalEntryKind::Place
                     : def->category == "person" ? JournalEntryKind::Person
                                                 : JournalEntryKind::Topic;
        entry.key = def->id;
        entry.title = journalFold(def->title);
        entry.topicId = def->id;
        entry.isNew = !rec.seen;
        entry.learnedTurn = rec.learnedTurn;
        entry.learnedFrom = rec.learnedFromName;
        entry.learnedFromId = rec.learnedFromId;
        entry.source = rec.source;
        // A topic goes back to whoever taught it until somebody answers it;
        // a person goes back to the person or to nobody.
        if (entry.kind != JournalEntryKind::Person && rec.source == LearnedSource::Reply &&
            rec.learnedFromId >= 0) {
            entry.talkActorId = rec.learnedFromId;
            entry.talkName = rec.learnedFromName;
        }
        all.push_back(std::move(entry));
    }

    // 2. EVERYBODY WHO SAID SOMETHING, and what they said, on both ends: the
    // person's entry and the topic's. A person topic whose title is their
    // name is the same entry (TARRY JEK the topic is Tarry Jek the man).
    for (const JournalLogRow& row : log.rows()) {
        if (row.speakerName.empty() || row.actorId < 0) {
            continue;
        }
        const DialogueTopicDef* def = catalog.find(row.topicId);
        JournalSaid said;
        said.turn = row.turn;
        said.actorId = row.actorId;
        said.speakerName = row.speakerName;
        said.topicId = row.topicId;
        said.topicTitle = def != nullptr ? journalFold(def->title) : journalFold(row.topicId);
        said.deflected = row.deflected();
        said.parsed = parseTopicMarkers(row.text, &catalog);

        const int person = ensurePerson(row.actorId, row.speakerName);
        JournalEntry& who = all[static_cast<std::size_t>(person)];
        who.said.push_back(said);
        who.talkActorId = row.actorId;
        who.talkName = row.speakerName;
        who.talkSiteX = row.siteX;
        who.talkSiteY = row.siteY;
        who.talkSiteBand = row.siteBand;

        const int topic = topicEntry(row.topicId);
        if (topic >= 0 && topic != person) {
            JournalEntry& about = all[static_cast<std::size_t>(topic)];
            about.said.push_back(said);
            if (!said.deflected && about.kind != JournalEntryKind::Person) {
                about.talkActorId = row.actorId;
                about.talkName = row.speakerName;
                about.talkSiteX = row.siteX;
                about.talkSiteY = row.siteY;
                about.talkSiteBand = row.siteBand;
            }
        }
    }
    // Whoever taught a topic is in the book even with no logged ask (topics
    // learned before the log existed have only LearnedTopics to go on).
    for (const LearnedTopicRecord& rec : learned.entries()) {
        if (rec.source == LearnedSource::Reply && rec.learnedFromId >= 0 &&
            !rec.learnedFromName.empty() && catalog.find(rec.topicId) != nullptr) {
            const int person = ensurePerson(rec.learnedFromId, rec.learnedFromName);
            JournalEntry& who = all[static_cast<std::size_t>(person)];
            if (who.talkActorId < 0) {
                who.talkActorId = rec.learnedFromId;
                who.talkName = rec.learnedFromName;
            }
        }
    }

    // 3. THE CASEBOOK'S LEADS, every one the player has heard.
    if (raws != nullptr && book != nullptr) {
        for (const std::int32_t index : book->known()) {
            if (index < 0 || static_cast<std::size_t>(index) >= raws->leads().size()) {
                continue;
            }
            const Lead& lead = raws->leads()[static_cast<std::size_t>(index)];
            JournalEntry entry;
            entry.kind = JournalEntryKind::Lead;
            entry.key = lead.id;
            entry.title = journalFold(lead.brief.empty() ? lead.place : lead.brief);
            entry.leadIndex = index;
            entry.leadText = book->state(index) == LeadState::Open
                                 ? lead.place + ". " + lead.what + "."
                                 : book->foundText(index) + " " + book->detailText(index);
            all.push_back(std::move(entry));
        }
    }

    // 4. THE LINKS, out of what already exists.
    const auto addLink = [&all](std::size_t from, int to, bool refused) {
        if (to < 0 || static_cast<std::size_t>(to) == from) {
            return;
        }
        const JournalEntry& target = all[static_cast<std::size_t>(to)];
        std::vector<JournalLink>& links = all[from].links;
        for (JournalLink& link : links) {
            if (link.kind == target.kind && link.key == target.key) {
                link.refused = link.refused && refused;
                return;
            }
        }
        links.push_back(JournalLink{target.kind, target.key, target.title, refused});
    };
    // Did everything `actorId` said about `topicId` amount to a refusal?
    const auto onlyRefused = [&log](std::int32_t actorId, std::string_view topicId) {
        bool any = false;
        for (const JournalLogRow& row : log.rows()) {
            if (row.topicId == topicId && row.actorId == actorId) {
                if (!row.deflected()) {
                    return false;
                }
                any = true;
            }
        }
        return any;
    };

    for (std::size_t i = 0; i < all.size(); ++i) {
        const JournalEntry snapshot = all[i];
        if (!snapshot.topicId.empty()) {
            const DialogueTopicDef* def = catalog.find(snapshot.topicId);
            if (def != nullptr) {
                for (const std::string& taught : def->teaches) {
                    addLink(i, topicEntry(taught), false);
                }
                if (!def->linkedLead.empty()) {
                    for (std::size_t j = 0; j < all.size(); ++j) {
                        if (all[j].kind == JournalEntryKind::Lead && all[j].key == def->linkedLead) {
                            addLink(i, static_cast<int>(j), false);
                        }
                    }
                }
            }
            for (const JournalSaid& said : snapshot.said) {
                if (said.topicId == snapshot.topicId) {
                    if (!said.deflected) {
                        for (const KeywordSpan& span : said.parsed.spans) {
                            addLink(i, topicEntry(span.topicId), false);
                        }
                    }
                    addLink(i, personEntry(said.actorId),
                            onlyRefused(said.actorId, snapshot.topicId));
                }
            }
            if (snapshot.source == LearnedSource::Reply) {
                addLink(i, personEntry(snapshot.learnedFromId), false);
            }
        }
        if (snapshot.kind == JournalEntryKind::Person) {
            std::vector<std::string> refused;
            for (const JournalSaid& said : snapshot.said) {
                if (said.topicId == snapshot.topicId) {
                    continue;  // a person topic asked of somebody else
                }
                if (said.actorId != snapshot.personActorId) {
                    continue;
                }
                const bool no = onlyRefused(said.actorId, said.topicId);
                addLink(i, topicEntry(said.topicId), no);
                if (no && std::find(refused.begin(), refused.end(), said.topicTitle) ==
                              refused.end()) {
                    refused.push_back(said.topicTitle);
                }
            }
            for (const LearnedTopicRecord& rec : learned.entries()) {
                if (rec.source == LearnedSource::Reply && snapshot.personActorId >= 0 &&
                    rec.learnedFromId == snapshot.personActorId) {
                    addLink(i, topicEntry(rec.topicId), false);
                }
            }
            std::sort(refused.begin(), refused.end());
            all[i].refused = std::move(refused);
        }
        if (snapshot.kind == JournalEntryKind::Lead) {
            for (const DialogueTopicDef& def : catalog.topics()) {
                if (def.linkedLead == snapshot.key) {
                    addLink(i, topicEntry(def.id), false);
                }
            }
        }
    }

    // 5. ALPHABETICAL, AND STABLE: the sort key, then the kind, then the key.
    for (JournalEntry& entry : all) {
        entry.sortKey = journalSortKey(entry.title);
    }
    std::sort(all.begin(), all.end(), [](const JournalEntry& a, const JournalEntry& b) {
        if (a.sortKey != b.sortKey) {
            return a.sortKey < b.sortKey;
        }
        if (a.kind != b.kind) {
            return static_cast<std::uint8_t>(a.kind) < static_cast<std::uint8_t>(b.kind);
        }
        return a.key < b.key;
    });
    const auto linkOrder = [](const JournalLink& a, const JournalLink& b) {
        const std::string ka = journalSortKey(a.title);
        const std::string kb = journalSortKey(b.title);
        if (ka != kb) {
            return ka < kb;
        }
        if (a.kind != b.kind) {
            return static_cast<std::uint8_t>(a.kind) < static_cast<std::uint8_t>(b.kind);
        }
        return a.key < b.key;
    };

    // 6. THE WAY BACK: every link, reversed.
    for (const JournalEntry& source : all) {
        for (const JournalLink& link : source.links) {
            const int target = out.indexOf(link.kind, link.key);
            if (target < 0) {
                continue;
            }
            std::vector<JournalLink>& back = all[static_cast<std::size_t>(target)].backlinks;
            const bool have = std::any_of(back.begin(), back.end(), [&source](const JournalLink& l) {
                return l.kind == source.kind && l.key == source.key;
            });
            if (!have) {
                back.push_back(JournalLink{source.kind, source.key, source.title, link.refused});
            }
        }
    }
    for (JournalEntry& entry : all) {
        std::sort(entry.links.begin(), entry.links.end(), linkOrder);
        std::sort(entry.backlinks.begin(), entry.backlinks.end(), linkOrder);
    }
    return out;
}

}  // namespace granadad::sim
