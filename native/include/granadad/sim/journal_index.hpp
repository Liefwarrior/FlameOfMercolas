#pragma once

// PHASE 13 (OBLIVION-PLAN section 8.6, "Journal and topic index").
//
// Two halves, and only the first is state:
//
//   - JournalLog: an append-only log of keyword asks. One row per
//     DialogueDirector::askTopic that resolved: when, who (id and name),
//     which topic, which answer tier, whether they turned you down, the
//     authored line they said (markers and all), and the tile the talk was
//     opened on. Integers and short strings, like LearnedTopics. Capped at
//     kJournalLogMaxRows; past the cap the oldest REPEAT ask goes first, so
//     the first answer and the first refusal a person gave on a topic stay.
//     `EL v1` little-endian codec with atomic rejection, and a conditional
//     `EL13` hash fold that writes nothing while the log is empty (the Phase
//     8 / 11 / 12a pattern), so a run that never asks a keyword topic hashes
//     byte-identical to Phase 12.
//
//   - JournalIndex: DERIVED, never stored, never hashed. A pure function of
//     LearnedTopics, the JournalLog, the TopicCatalog and the casebook. Four
//     kinds of entry (topic, person, place, lead), cross-linked through what
//     already exists: a topic's `teaches`, its `linkedLead`, the {id|surface}
//     markers in what was said, and who said it. Backlinks are the same graph
//     reversed, so every link has a way back.
//
// Letters and notes stay where 12a put them: LearnedTopics carries their
// source and the index reads it from there. The log only holds things
// somebody said to your face.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/sim/dialogue_topics.hpp"
#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

class Casebook;
class CasebookRaws;

// ---------------------------------------------------------------------------
// The log (hashed, codec'd)
// ---------------------------------------------------------------------------

inline constexpr std::size_t kJournalLogMaxRows = 256;
inline constexpr std::size_t kJournalNameMax = 128;
inline constexpr std::size_t kJournalTextMax = 512;

struct JournalLogRow {
    /// Sim seconds, the same clock LearnedTopicRecord::learnedTurn uses.
    /// Never goes backwards inside one log.
    std::int32_t turn = 0;
    /// The Speaker's actorId: the Gull's own ids, or kWardSpeakerIdBase + a
    /// ward id for somebody in the street. -1 is nobody.
    std::int32_t actorId = -1;
    std::string speakerName;
    std::string topicId;
    /// Person..Deflection. Never None: an ask that resolved nothing is not
    /// logged.
    TopicAnswerTier tier = TopicAnswerTier::Deflection;
    /// The raw authored line, {id|surface} markers kept, so the page can
    /// highlight and link what was said.
    std::string text;
    /// Where the talk was opened from (the player's tile), or -1s when the
    /// caller never said. The journal's "last met" row reads it.
    std::int32_t siteX = -1;
    std::int32_t siteY = -1;
    std::int32_t siteBand = -1;

    [[nodiscard]] bool deflected() const noexcept { return tier == TopicAnswerTier::Deflection; }
};

class JournalLog {
public:
    /// Appends a row. The turn is clamped up to the last row's so the log
    /// never runs backwards; the name is cut to kJournalNameMax and any glyph
    /// the HUD font cannot draw becomes a space. A row whose text would not
    /// survive the codec (bad markers, undrawable text, too long) or whose
    /// tier is None is refused. Returns true when the row was kept.
    ///
    /// AT THE CAP (kJournalLogMaxRows) something has to go, in this order:
    ///   1. the oldest row that is a REPEAT (an ask the same person already
    ///      answered, or refused, on the same topic earlier in the log);
    ///   2. if every kept row is a first and the new row is itself a repeat
    ///      of one of them, the NEW row is dropped and record() returns
    ///      false -- the first answer is the one worth keeping;
    ///   3. if every kept row is a first and the new row is a first too, the
    ///      oldest row goes.
    bool record(JournalLogRow row);

    [[nodiscard]] const std::vector<JournalLogRow>& rows() const noexcept { return rows_; }
    [[nodiscard]] bool empty() const noexcept { return rows_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return rows_.size(); }
    void clear() noexcept { rows_.clear(); }

    /// True when no earlier row has the same speaker, topic and
    /// answered/refused flag -- the rows the cap never drops while a repeat
    /// is left to drop instead.
    [[nodiscard]] bool isFirst(std::size_t index) const noexcept;

    /// Conditional fold: ZERO bytes when empty, else "EL13", the count and
    /// every field of every row.
    void hashInto(HashSink& sink) const;

    /// EL v1: 'E','L',1,0, u32 count, then per row u32 turn, u32 actorId,
    /// str name, str topic, u8 tier, str text, u32 siteX, u32 siteY,
    /// u32 siteBand. Strings are u32 length + bytes. Little-endian.
    [[nodiscard]] std::vector<std::uint8_t> encode() const;
    /// All or nothing: `out` is only touched when every byte checks out.
    /// With a catalog, an unknown topic id is malformed too.
    [[nodiscard]] static bool decode(const std::uint8_t* data, std::size_t size, JournalLog& out,
                                     const TopicCatalog* catalog = nullptr);

private:
    std::vector<JournalLogRow> rows_;
};

// ---------------------------------------------------------------------------
// The index (derived, never stored)
// ---------------------------------------------------------------------------

/// Append-only, like every enum a save or a hash might one day see.
enum class JournalEntryKind : std::uint8_t {
    Topic = 0,
    Person = 1,
    Place = 2,
    Lead = 3,
};

/// The filter tabs, in tab-row order. Append-only.
enum class JournalFilter : std::uint8_t {
    All = 0,
    Topics = 1,
    People = 2,
    Places = 3,
    Leads = 4,
};
inline constexpr int kJournalFilterCount = 5;

[[nodiscard]] std::string_view journalKindName(JournalEntryKind kind) noexcept;
[[nodiscard]] std::string_view journalFilterName(JournalFilter filter) noexcept;
[[nodiscard]] bool journalFilterAdmits(JournalFilter filter, JournalEntryKind kind) noexcept;

struct JournalLink {
    JournalEntryKind kind = JournalEntryKind::Topic;
    std::string key;
    std::string title;
    /// A person link from a topic (or a topic link from a person) where every
    /// word they gave on it was a refusal.
    bool refused = false;
};

/// One thing somebody said that the entry shows -- a log row, resolved.
struct JournalSaid {
    std::int32_t turn = 0;
    std::int32_t actorId = -1;
    std::string speakerName;
    std::string topicId;
    std::string topicTitle;
    bool deflected = false;
    /// Markers resolved against the catalog: plain text plus byte spans.
    ParsedTopicText parsed;
};

struct JournalEntry {
    JournalEntryKind kind = JournalEntryKind::Topic;
    /// Topic and place entries: the topic id. Person entries: a person
    /// topic's id, or "@" + the speaker's actor id ("@1000042") for somebody
    /// who only ever spoke -- the id, never the name, so two people whose
    /// names fold alike stay two entries. Lead entries: the casebook.json
    /// lead id.
    std::string key;
    std::string title;
    /// The ASCII-folded, upper-cased title with a leading "THE " dropped --
    /// what the alphabetical order sorts on.
    std::string sortKey;
    /// A learned topic the player has not asked about yet (LearnedTopics'
    /// own NEW flag). Reading the journal never clears it.
    bool isNew = false;

    // --- topic, place and person-topic entries ----------------------------
    std::string topicId;
    std::int32_t learnedTurn = -1;
    std::string learnedFrom;
    std::int32_t learnedFromId = -1;
    LearnedSource source = LearnedSource::Reply;

    /// PERSON entries: the actor this person is (-1 for a person topic
    /// nobody has spoken as yet). A person topic whose title is a speaker's
    /// name takes that speaker's id the first time they speak -- TARRY JEK
    /// the topic is Tarry Jek the man -- and a second speaker with the same
    /// folded name gets an entry of their own.
    std::int32_t personActorId = -1;

    /// Topic/place: every logged ask about it. Person: every logged ask of
    /// them. In log order.
    std::vector<JournalSaid> said;
    /// Person: the topics they turned you down on, by title, sorted.
    std::vector<std::string> refused;

    /// Who to go back to. For a person, them; for a topic, the last person
    /// who actually answered it (else whoever taught it). -1 when nobody.
    std::int32_t talkActorId = -1;
    std::string talkName;
    std::int32_t talkSiteX = -1;
    std::int32_t talkSiteY = -1;
    std::int32_t talkSiteBand = -1;

    // --- lead entries -----------------------------------------------------
    std::int32_t leadIndex = -1;
    std::string leadText;

    std::vector<JournalLink> links;
    std::vector<JournalLink> backlinks;
};

class JournalIndex {
public:
    /// Sorted by (sortKey, kind, key): alphabetical, and stable.
    [[nodiscard]] const std::vector<JournalEntry>& entries() const noexcept { return entries_; }
    [[nodiscard]] bool empty() const noexcept { return entries_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
    [[nodiscard]] const JournalEntry* find(JournalEntryKind kind,
                                           std::string_view key) const noexcept;
    [[nodiscard]] int indexOf(JournalEntryKind kind, std::string_view key) const noexcept;
    /// Indices into entries(), in order, that the filter admits and whose
    /// title holds `search` (case-folded; empty matches everything).
    [[nodiscard]] std::vector<int> visible(JournalFilter filter, std::string_view search) const;

private:
    friend JournalIndex buildJournalIndex(const LearnedTopics& learned, const JournalLog& log,
                                          const TopicCatalog& catalog, const CasebookRaws* raws,
                                          const Casebook* book);
    std::vector<JournalEntry> entries_;
};

/// Upper-case ASCII fold. Anything outside ASCII becomes '?'.
[[nodiscard]] std::string journalFold(std::string_view text);
/// The sort key: journalFold, then a leading "THE " dropped.
[[nodiscard]] std::string journalSortKey(std::string_view title);
/// True when the folded title contains the folded needle.
[[nodiscard]] bool journalSearchMatches(const JournalEntry& entry, std::string_view needle);

/// Builds the whole index. `raws`/`book` may be null (no lead entries then).
[[nodiscard]] JournalIndex buildJournalIndex(const LearnedTopics& learned, const JournalLog& log,
                                             const TopicCatalog& catalog,
                                             const CasebookRaws* raws, const Casebook* book);

}  // namespace granadad::sim
