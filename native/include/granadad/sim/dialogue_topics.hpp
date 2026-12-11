#pragma once

// PHASE 12a (OBLIVION-PLAN section 8.6): Morrowind-style keyword dialogue.
//
// Builds the keyword layer on top of the existing topic & bark engine without
// touching existing content/ files or moving the twin-gate baselines:
//
//   - TopicCatalog: loads content/raws/dialogue/{topics,answers_person,
//     answers_job,answers_faction,deflections}.json into sorted vectors.
//   - parseTopicMarkers(): extracts {topic-id} and {topic-id|surface} inline
//     keywords and builds clean plainText + byte-indexed KeywordSpan records.
//   - 5-tier deterministic answer precedence (zero RNG draws, zero persuasion
//     checks):
//       1. (topic, person)                  -- notables.json personal business
//       2. (topic, job)                     -- JobFamily trade knowledge
//       3. (topic, faction, minAttitude)    -- faction band vs toneAttitude()
//       4. topic.general                    -- iff rumor licence / publicRumor
//       5. deflection(ledgerAttitude, tone, [family])
//   - LearnedTopics: per-player hashed set recording learned topic ids,
//     learnedTurn, learnedFromId, learnedFromName, source, and seen flag,
//     with conditional hashInto() ("LT12", empty = 0 bytes) and TD v1 codec.
//   - lintDialogueCatalog(): content gate verifying markers, non-empty
//     answers, notables/jobs/factions/histories/casebook/letters cross-refs,
//     all 18 (attitude, tone) base deflection cells, non-empty canon +
//     provenance, 4x6 font drawability, and canon exclusions.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/sim/barks.hpp"
#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

struct Speaker;
class NotableRegistry;
class FactionRegistry;
class CasebookRaws;
class LetterRaws;
class TopicCatalog;

// ---------------------------------------------------------------------------
// Inline keyword markers
// ---------------------------------------------------------------------------

struct KeywordSpan {
    /// Byte offset and length inside `ParsedTopicText::plainText`.
    std::size_t start = 0;
    std::size_t length = 0;
    std::string topicId;
};

struct ParsedTopicText {
    bool valid = true;
    std::string plainText;
    std::vector<KeywordSpan> spans;
    std::string error;
};

/// Parses `{topic-id}` (displayed as catalog title or space-separated id) and
/// `{topic-id|surface}` (displayed as `surface`) into plainText + spans.
[[nodiscard]] ParsedTopicText parseTopicMarkers(std::string_view raw,
                                                const TopicCatalog* catalog = nullptr);

/// True iff `c` is drawable by hud.cpp's 4x6 pixel font (`kGlyphs`), excluding
/// brackets, underscores, braces, and non-ASCII bytes.
[[nodiscard]] bool isDialogueDrawableChar(char c) noexcept;

// ---------------------------------------------------------------------------
// 5-tier answer resolution & catalog data
// ---------------------------------------------------------------------------

enum class TopicAnswerTier : std::uint8_t {
    None = 0,
    Person = 1,
    Job = 2,
    Faction = 3,
    General = 4,
    Deflection = 5,
};

[[nodiscard]] std::string_view topicAnswerTierName(TopicAnswerTier tier) noexcept;

enum class LearnedSource : std::uint8_t {
    Reply = 0,
    Letter = 1,
    Notes = 2,
};

struct DialogueTopicDef {
    std::string id;
    std::string title;
    std::string category;
    std::string rumorHistory;
    bool publicRumor = false;
    std::string linkedLead;
    std::string linkedLetter;
    std::vector<std::string> teaches;
    std::string general;
    std::string canon;
    std::string provenance;
};

struct PersonAnswerRow {
    std::string topic;
    std::string person;
    std::string text;
    std::string canon;
    std::string provenance;
};

struct JobAnswerRow {
    std::string topic;
    std::string job;
    std::string text;
    std::string canon;
    std::string provenance;
};

struct FactionAnswerRow {
    std::string topic;
    std::string faction;
    std::string minAttitudeRaw;
    Attitude minAttitude = Attitude::Neutral;
    std::string text;
    std::string canon;
    std::string provenance;
};

struct DeflectionRow {
    std::string attitudeRaw;
    Attitude attitude = Attitude::Neutral;
    std::string toneRaw;
    Tone tone = Tone::Normal;
    std::string family;
    std::string text;
    std::string canon;
    std::string provenance;
};

struct ResolvedTopicAnswer {
    TopicAnswerTier tier = TopicAnswerTier::None;
    std::string rawText;
    ParsedTopicText parsed;
    std::vector<std::string> teaches;
};

class TopicCatalog {
public:
    /// Loads content/raws/dialogue/*.json. Never throws; missing files leave
    /// the corresponding table empty.
    [[nodiscard]] static TopicCatalog load(const std::filesystem::path& contentDir);

    /// In-memory loader for unit testing and negative linter cases.
    [[nodiscard]] static TopicCatalog loadFromStrings(std::string_view topicsJson,
                                                      std::string_view personJson,
                                                      std::string_view jobJson,
                                                      std::string_view factionJson,
                                                      std::string_view deflectionsJson);

    [[nodiscard]] bool loaded() const noexcept { return !topics_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return topics_.size(); }
    [[nodiscard]] const std::vector<DialogueTopicDef>& topics() const noexcept { return topics_; }
    [[nodiscard]] const std::vector<PersonAnswerRow>& personAnswers() const noexcept {
        return personAnswers_;
    }
    [[nodiscard]] const std::vector<JobAnswerRow>& jobAnswers() const noexcept {
        return jobAnswers_;
    }
    [[nodiscard]] const std::vector<FactionAnswerRow>& factionAnswers() const noexcept {
        return factionAnswers_;
    }
    [[nodiscard]] const std::vector<DeflectionRow>& deflections() const noexcept {
        return deflections_;
    }
    [[nodiscard]] const std::vector<std::string>& parseErrors() const noexcept {
        return parseErrors_;
    }

    [[nodiscard]] const DialogueTopicDef* find(std::string_view id) const noexcept;
    [[nodiscard]] std::vector<const DialogueTopicDef*> topicsForLead(
        std::string_view leadId) const;
    [[nodiscard]] std::vector<const DialogueTopicDef*> topicsForLetter(
        std::string_view letterId) const;

    /// Deterministic 5-tier answer lookup. `ledgerAttitude` governs voiced
    /// deflections; `toneAttitude` governs faction disposition gating and
    /// public-rumour willingness.
    [[nodiscard]] ResolvedTopicAnswer resolveAnswer(const Speaker& speaker,
                                                      Attitude ledgerAttitude,
                                                      Attitude toneAttitude,
                                                      Tone tone,
                                                      std::string_view topicId,
                                                      const NotableRegistry& notables) const;

private:
    std::vector<DialogueTopicDef> topics_;
    std::vector<PersonAnswerRow> personAnswers_;
    std::vector<JobAnswerRow> jobAnswers_;
    std::vector<FactionAnswerRow> factionAnswers_;
    std::vector<DeflectionRow> deflections_;
    std::vector<std::string> parseErrors_;
};

[[nodiscard]] std::filesystem::path dialogueTopicsRawsDir(
    const std::filesystem::path& contentDir);

// ---------------------------------------------------------------------------
// Per-player learned topic set + TD v1 codec
// ---------------------------------------------------------------------------

struct LearnedTopicRecord {
    std::string topicId;
    std::int32_t learnedTurn = 0;
    std::int32_t learnedFromId = -1;
    std::string learnedFromName;
    LearnedSource source = LearnedSource::Reply;
    bool seen = false;
};

class LearnedTopics {
public:
    /// Records `topicId` if not already known (never overwrites original turn /
    /// speaker / source on repeat). Returns true iff newly added.
    bool learn(std::string_view topicId, std::int32_t turn, std::int32_t fromActorId,
               std::string_view fromName, LearnedSource source);

    [[nodiscard]] bool knows(std::string_view topicId) const noexcept;
    [[nodiscard]] bool isNew(std::string_view topicId) const noexcept;
    void markSeen(std::string_view topicId) noexcept;

    [[nodiscard]] const LearnedTopicRecord* find(std::string_view topicId) const noexcept;
    [[nodiscard]] const std::vector<LearnedTopicRecord>& entries() const noexcept {
        return entries_;
    }
    [[nodiscard]] bool empty() const noexcept { return entries_.empty(); }
    [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }

    void clear() noexcept { entries_.clear(); }

    /// Conditional hash fold (Phase 8 / Phase 11 R4 pattern): writes ZERO bytes
    /// when empty so uncast / untalked twin-gate baselines stay unmoved.
    void hashInto(HashSink& sink) const;

    /// TD v1 little-endian binary codec (`'T','D',1,0`).
    [[nodiscard]] std::vector<std::uint8_t> encode() const;
    [[nodiscard]] static bool decode(const std::uint8_t* data, std::size_t size,
                                     LearnedTopics& out,
                                     const TopicCatalog* catalog = nullptr);

private:
    /// Sorted ascending by topicId.
    std::vector<LearnedTopicRecord> entries_;
};

// ---------------------------------------------------------------------------
// Content linter (build/test gate)
// ---------------------------------------------------------------------------

struct DialogueLintIssue {
    std::string file;
    std::string subject;
    std::string message;
};

[[nodiscard]] std::vector<DialogueLintIssue> lintDialogueCatalog(
    const TopicCatalog& catalog, const NotableRegistry& notables,
    const FactionRegistry& factions, const CasebookRaws& casebook,
    const LetterRaws& letters);

/// THE LORE NOBODY IN THE WARD SAYS: the first forbidden canon term in
/// `text` (case folded), or empty when it's clean. The lint's own list,
/// public so the copy test can hold every other in-world string to it too
/// (barks, letters, notables, the casebook, items).
///
/// `dialogue` keeps the rule's old scope for the bare word "seventh": in a
/// conversation it can only be the lore's number, so a dialogue row may not
/// say it at all. Everywhere else it's an ordinary ordinal -- THE SEVENTH
/// SLOT, the seventh night -- and only the phrases ("seven powers", "seven
/// systems") and the names count.
[[nodiscard]] std::string_view forbiddenCanonTerm(std::string_view text, bool dialogue);

}  // namespace granadad::sim
