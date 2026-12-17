#include "granadad/sim/dialogue_topics.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <utility>

#include <nlohmann/json.hpp>

#include "granadad/sim/casebook.hpp"
#include "granadad/sim/dialogue.hpp"
#include "granadad/sim/faction.hpp"
#include "granadad/sim/letters.hpp"
#include "granadad/sim/notables.hpp"

namespace granadad::sim {

namespace {

[[nodiscard]] std::string readTextFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return {};
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// content/ only ever gets new files, so what's been rewritten since a raw shipped sits in pages
// beside it: <name>_more.json, then <name>_short.json (the 2026-12-13 pass on how much people
// say), then <name>_said.json (the 2026-12-17 pass on how they say it, so no two mouths share a
// shape). Each page is laid over what came before it in that order: a row whose key fields match a
// row already there is laid over it field by field, anything else is added on the end. A key field
// that neither row has counts as matching, so a deflection with no family meets its own kind. No
// page, the raw as it is. A page that won't parse is skipped -- test_dialogue_topics checks they
// all parse and all land.
[[nodiscard]] std::string withPages(const std::filesystem::path& dir, const char* file,
                                    std::initializer_list<const char*> pages, const char* listKey,
                                    std::initializer_list<const char*> keyFields) {
    std::string base = readTextFile(dir / file);
    nlohmann::ordered_json doc = nlohmann::ordered_json::parse(base, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return base;
    }
    const auto docList = doc.find(listKey);
    if (docList == doc.end() || !docList->is_array()) {
        return base;
    }
    bool changed = false;
    for (const char* page : pages) {
        const std::string extra = readTextFile(dir / page);
        if (extra.empty()) {
            continue;
        }
        const nlohmann::ordered_json add = nlohmann::ordered_json::parse(extra, nullptr, false);
        if (add.is_discarded() || !add.is_object()) {
            continue;
        }
        const auto addList = add.find(listKey);
        if (addList == add.end() || !addList->is_array()) {
            continue;
        }
        for (const nlohmann::ordered_json& row : *addList) {
            if (!row.is_object()) {
                continue;
            }
            bool laid = false;
            for (nlohmann::ordered_json& old : *docList) {
                if (!old.is_object()) {
                    continue;
                }
                bool same = true;
                for (const char* k : keyFields) {
                    const auto a = old.find(k);
                    const auto b = row.find(k);
                    const bool hasA = a != old.end();
                    const bool hasB = b != row.end();
                    if (hasA != hasB || (hasA && *a != *b)) {
                        same = false;
                        break;
                    }
                }
                if (same) {
                    for (auto it = row.begin(); it != row.end(); ++it) {
                        old[it.key()] = it.value();
                    }
                    laid = true;
                    break;
                }
            }
            if (!laid) {
                docList->push_back(row);
            }
            changed = true;
        }
    }
    return changed ? doc.dump() : base;
}

[[nodiscard]] std::string stringField(const nlohmann::json& obj, const char* key) {
    const auto it = obj.find(key);
    if (it == obj.end() || !it->is_string()) {
        return {};
    }
    return it->get<std::string>();
}

[[nodiscard]] bool boolField(const nlohmann::json& obj, const char* key, bool fallback = false) {
    const auto it = obj.find(key);
    if (it == obj.end() || !it->is_boolean()) {
        return fallback;
    }
    return it->get<bool>();
}

[[nodiscard]] std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

[[nodiscard]] std::string fallbackTopicSurface(std::string_view id) {
    std::string out(id);
    for (char& c : out) {
        if (c == '-') {
            c = ' ';
        }
    }
    return out;
}

[[nodiscard]] std::optional<Attitude> parseAttitudeRaw(std::string_view raw) noexcept {
    if (raw == "hostile") {
        return Attitude::Hostile;
    }
    if (raw == "cold") {
        return Attitude::Cold;
    }
    if (raw == "neutral") {
        return Attitude::Neutral;
    }
    if (raw == "warm") {
        return Attitude::Warm;
    }
    if (raw == "friend") {
        return Attitude::Friend;
    }
    if (raw == "kin") {
        return Attitude::Kin;
    }
    return std::nullopt;
}

[[nodiscard]] std::optional<Tone> parseToneRaw(std::string_view raw) noexcept {
    if (raw == "polite") {
        return Tone::Polite;
    }
    if (raw == "normal") {
        return Tone::Normal;
    }
    if (raw == "blunt") {
        return Tone::Blunt;
    }
    return std::nullopt;
}

[[nodiscard]] bool isSpeakingJobKey(std::string_view key) noexcept {
    for (std::size_t i = 0; i < kJobFamilyCount; ++i) {
        const auto fam = static_cast<JobFamily>(i);
        if (fam == JobFamily::Beast || fam == JobFamily::FlameOfMerc) {
            continue;
        }
        if (jobFamilyKey(fam) == key) {
            return true;
        }
    }
    return false;
}

void writeU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((v >> 24U) & 0xFFU));
}

void writeString(std::vector<std::uint8_t>& out, std::string_view s) {
    writeU32(out, static_cast<std::uint32_t>(s.size()));
    out.insert(out.end(), s.begin(), s.end());
}

}  // namespace

// ---------------------------------------------------------------------------
// Marker parsing & drawable check
// ---------------------------------------------------------------------------

ParsedTopicText parseTopicMarkers(std::string_view raw, const TopicCatalog* catalog) {
    ParsedTopicText out;
    out.plainText.reserve(raw.size());
    std::size_t pos = 0;
    while (pos < raw.size()) {
        const char ch = raw[pos];
        if (ch == '}') {
            out.valid = false;
            out.error = "stray closing '}'";
            return out;
        }
        if (ch != '{') {
            out.plainText.push_back(ch);
            ++pos;
            continue;
        }
        const std::size_t close = raw.find('}', pos + 1);
        if (close == std::string_view::npos) {
            out.valid = false;
            out.error = "unclosed '{' marker";
            return out;
        }
        const std::string_view inner = raw.substr(pos + 1, close - (pos + 1));
        if (inner.empty()) {
            out.valid = false;
            out.error = "empty '{}' marker";
            return out;
        }
        if (inner.find('{') != std::string_view::npos) {
            out.valid = false;
            out.error = "nested '{' in marker";
            return out;
        }
        const std::size_t pipe = inner.find('|');
        std::string_view topicId = inner;
        std::string surface;
        if (pipe != std::string_view::npos) {
            topicId = inner.substr(0, pipe);
            const std::string_view custom = inner.substr(pipe + 1);
            if (custom.find('|') != std::string_view::npos) {
                out.valid = false;
                out.error = "multiple '|' in marker";
                return out;
            }
            if (topicId.empty() || custom.empty()) {
                out.valid = false;
                out.error = "malformed '{id|surface}' marker";
                return out;
            }
            surface = std::string(custom);
        } else if (catalog != nullptr) {
            if (const DialogueTopicDef* def = catalog->find(topicId);
                def != nullptr && !def->title.empty()) {
                surface = def->title;
            } else {
                surface = fallbackTopicSurface(topicId);
            }
        } else {
            surface = fallbackTopicSurface(topicId);
        }

        KeywordSpan span;
        span.start = out.plainText.size();
        span.length = surface.size();
        span.topicId = std::string(topicId);
        out.plainText.append(surface);
        out.spans.push_back(std::move(span));
        pos = close + 1;
    }
    return out;
}

bool isDialogueDrawableChar(char c) noexcept {
    const unsigned char uc = static_cast<unsigned char>(c);
    if (uc < 32U || uc > 126U) {
        return false;
    }
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
        return true;
    }
    switch (c) {
        case ' ':
        case '-':
        case '.':
        case ':':
        case '/':
        case '%':
        case ',':
        case '\'':
        case '!':
        case '?':
        case '(':
        case ')':
        case ';':
        case '"':
        case '+':
        case '>':
        case '<':
        case '*':
            return true;
        default:
            return false;
    }
}

std::string_view topicAnswerTierName(TopicAnswerTier tier) noexcept {
    switch (tier) {
        case TopicAnswerTier::Person:
            return "person";
        case TopicAnswerTier::Job:
            return "job";
        case TopicAnswerTier::Faction:
            return "faction";
        case TopicAnswerTier::General:
            return "general";
        case TopicAnswerTier::Deflection:
            return "deflection";
        case TopicAnswerTier::None:
        default:
            return "none";
    }
}

std::filesystem::path dialogueTopicsRawsDir(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "dialogue";
}

// ---------------------------------------------------------------------------
// TopicCatalog
// ---------------------------------------------------------------------------

TopicCatalog TopicCatalog::load(const std::filesystem::path& contentDir) {
    const std::filesystem::path dir = dialogueTopicsRawsDir(contentDir);
    return loadFromStrings(
        withPages(dir, "topics.json", {"topics_more.json", "topics_short.json", "topics_said.json"}, "topics",
                  {"id"}),
        withPages(dir, "answers_person.json",
                  {"answers_person_more.json", "answers_person_short.json", "answers_person_said.json"},
                  "answers", {"topic", "person"}),
        withPages(dir, "answers_job.json",
                  {"answers_job_more.json", "answers_job_short.json", "answers_job_said.json"}, "answers",
                  {"topic", "job"}),
        withPages(dir, "answers_faction.json",
                  {"answers_faction_more.json", "answers_faction_short.json", "answers_faction_said.json"},
                  "answers", {"topic", "faction", "minAttitude"}),
        withPages(dir, "deflections.json",
                  {"deflections_more.json", "deflections_short.json", "deflections_said.json"}, "deflections",
                  {"attitude", "tone", "family"}));
}

TopicCatalog TopicCatalog::loadFromStrings(std::string_view topicsJson,
                                           std::string_view personJson,
                                           std::string_view jobJson,
                                           std::string_view factionJson,
                                           std::string_view deflectionsJson) {
    TopicCatalog cat;

    // 1. topics.json
    if (!topicsJson.empty()) {
        const nlohmann::json doc = nlohmann::json::parse(topicsJson, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) {
            cat.parseErrors_.push_back("topics.json: invalid JSON object");
        } else if (const auto arr = doc.find("topics"); arr != doc.end() && arr->is_array()) {
            for (const nlohmann::json& item : *arr) {
                if (!item.is_object()) {
                    cat.parseErrors_.push_back("topics.json: entry is not an object");
                    continue;
                }
                DialogueTopicDef def;
                def.id = stringField(item, "id");
                def.title = stringField(item, "title");
                def.category = stringField(item, "category");
                def.rumorHistory = stringField(item, "rumorHistory");
                def.publicRumor = boolField(item, "publicRumor", false);
                def.linkedLead = stringField(item, "linkedLead");
                def.linkedLetter = stringField(item, "linkedLetter");
                def.general = stringField(item, "general");
                def.canon = stringField(item, "canon");
                def.provenance = stringField(item, "provenance");
                if (const auto t = item.find("teaches"); t != item.end() && t->is_array()) {
                    for (const nlohmann::json& entry : *t) {
                        if (entry.is_string()) {
                            def.teaches.push_back(entry.get<std::string>());
                        }
                    }
                }
                cat.topics_.push_back(std::move(def));
            }
        }
    }

    // 2. answers_person.json
    if (!personJson.empty()) {
        const nlohmann::json doc = nlohmann::json::parse(personJson, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) {
            cat.parseErrors_.push_back("answers_person.json: invalid JSON object");
        } else if (const auto arr = doc.find("answers"); arr != doc.end() && arr->is_array()) {
            for (const nlohmann::json& item : *arr) {
                if (!item.is_object()) {
                    cat.parseErrors_.push_back("answers_person.json: entry is not an object");
                    continue;
                }
                PersonAnswerRow row;
                row.topic = stringField(item, "topic");
                row.person = stringField(item, "person");
                row.text = stringField(item, "text");
                row.canon = stringField(item, "canon");
                row.provenance = stringField(item, "provenance");
                cat.personAnswers_.push_back(std::move(row));
            }
        }
    }

    // 3. answers_job.json
    if (!jobJson.empty()) {
        const nlohmann::json doc = nlohmann::json::parse(jobJson, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) {
            cat.parseErrors_.push_back("answers_job.json: invalid JSON object");
        } else if (const auto arr = doc.find("answers"); arr != doc.end() && arr->is_array()) {
            for (const nlohmann::json& item : *arr) {
                if (!item.is_object()) {
                    cat.parseErrors_.push_back("answers_job.json: entry is not an object");
                    continue;
                }
                JobAnswerRow row;
                row.topic = stringField(item, "topic");
                row.job = stringField(item, "job");
                row.text = stringField(item, "text");
                row.canon = stringField(item, "canon");
                row.provenance = stringField(item, "provenance");
                cat.jobAnswers_.push_back(std::move(row));
            }
        }
    }

    // 4. answers_faction.json
    if (!factionJson.empty()) {
        const nlohmann::json doc = nlohmann::json::parse(factionJson, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) {
            cat.parseErrors_.push_back("answers_faction.json: invalid JSON object");
        } else if (const auto arr = doc.find("answers"); arr != doc.end() && arr->is_array()) {
            for (const nlohmann::json& item : *arr) {
                if (!item.is_object()) {
                    cat.parseErrors_.push_back("answers_faction.json: entry is not an object");
                    continue;
                }
                FactionAnswerRow row;
                row.topic = stringField(item, "topic");
                row.faction = stringField(item, "faction");
                row.minAttitudeRaw = stringField(item, "minAttitude");
                if (const auto att = parseAttitudeRaw(row.minAttitudeRaw); att.has_value()) {
                    row.minAttitude = *att;
                }
                row.text = stringField(item, "text");
                row.canon = stringField(item, "canon");
                row.provenance = stringField(item, "provenance");
                cat.factionAnswers_.push_back(std::move(row));
            }
        }
    }

    // 5. deflections.json
    if (!deflectionsJson.empty()) {
        const nlohmann::json doc = nlohmann::json::parse(deflectionsJson, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) {
            cat.parseErrors_.push_back("deflections.json: invalid JSON object");
        } else if (const auto arr = doc.find("deflections");
                   arr != doc.end() && arr->is_array()) {
            for (const nlohmann::json& item : *arr) {
                if (!item.is_object()) {
                    cat.parseErrors_.push_back("deflections.json: entry is not an object");
                    continue;
                }
                DeflectionRow row;
                row.attitudeRaw = stringField(item, "attitude");
                if (const auto att = parseAttitudeRaw(row.attitudeRaw); att.has_value()) {
                    row.attitude = *att;
                }
                row.toneRaw = stringField(item, "tone");
                if (const auto tn = parseToneRaw(row.toneRaw); tn.has_value()) {
                    row.tone = *tn;
                }
                row.family = stringField(item, "family");
                row.text = stringField(item, "text");
                row.canon = stringField(item, "canon");
                row.provenance = stringField(item, "provenance");
                cat.deflections_.push_back(std::move(row));
            }
        }
    }

    // Keep sorted for deterministic lookup without std::unordered_*.
    // Preserve duplicate detection for lintDialogueCatalog() by sorting stably.
    std::stable_sort(cat.topics_.begin(), cat.topics_.end(),
                     [](const DialogueTopicDef& a, const DialogueTopicDef& b) {
                         return a.id < b.id;
                     });
    std::stable_sort(cat.personAnswers_.begin(), cat.personAnswers_.end(),
                     [](const PersonAnswerRow& a, const PersonAnswerRow& b) {
                         return a.topic != b.topic ? a.topic < b.topic : a.person < b.person;
                     });
    std::stable_sort(cat.jobAnswers_.begin(), cat.jobAnswers_.end(),
                     [](const JobAnswerRow& a, const JobAnswerRow& b) {
                         return a.topic != b.topic ? a.topic < b.topic : a.job < b.job;
                     });
    std::stable_sort(cat.factionAnswers_.begin(), cat.factionAnswers_.end(),
                     [](const FactionAnswerRow& a, const FactionAnswerRow& b) {
                         if (a.topic != b.topic) {
                             return a.topic < b.topic;
                         }
                         if (a.faction != b.faction) {
                             return a.faction < b.faction;
                         }
                         return a.minAttitude < b.minAttitude;
                     });
    std::stable_sort(cat.deflections_.begin(), cat.deflections_.end(),
                     [](const DeflectionRow& a, const DeflectionRow& b) {
                         if (a.attitude != b.attitude) {
                             return a.attitude < b.attitude;
                         }
                         if (a.tone != b.tone) {
                             return a.tone < b.tone;
                         }
                         return a.family < b.family;
                     });
    return cat;
}

const DialogueTopicDef* TopicCatalog::find(std::string_view id) const noexcept {
    const auto it = std::lower_bound(
        topics_.begin(), topics_.end(), id,
        [](const DialogueTopicDef& a, std::string_view target) { return a.id < target; });
    if (it != topics_.end() && it->id == id) {
        return &(*it);
    }
    return nullptr;
}

std::vector<const DialogueTopicDef*> TopicCatalog::topicsForLead(
    std::string_view leadId) const {
    std::vector<const DialogueTopicDef*> out;
    if (leadId.empty()) {
        return out;
    }
    for (const DialogueTopicDef& def : topics_) {
        if (def.linkedLead == leadId) {
            out.push_back(&def);
        }
    }
    return out;
}

std::vector<const DialogueTopicDef*> TopicCatalog::topicsForLetter(
    std::string_view letterId) const {
    std::vector<const DialogueTopicDef*> out;
    if (letterId.empty()) {
        return out;
    }
    for (const DialogueTopicDef& def : topics_) {
        if (def.linkedLetter == letterId) {
            out.push_back(&def);
        }
    }
    return out;
}

ResolvedTopicAnswer TopicCatalog::resolveAnswer(const Speaker& speaker,
                                                Attitude ledgerAttitude,
                                                Attitude toneAttitude,
                                                Tone tone,
                                                std::string_view topicId,
                                                const NotableRegistry& notables) const {
    ResolvedTopicAnswer out;
    const DialogueTopicDef* topic = find(topicId);
    if (topic == nullptr) {
        return out;
    }

    auto finish = [&](TopicAnswerTier tier, std::string_view raw, bool includeTeaches) {
        out.tier = tier;
        out.rawText = std::string(raw);
        out.parsed = parseTopicMarkers(raw, this);
        if (includeTeaches) {
            out.teaches = topic->teaches;
        }
        for (const KeywordSpan& span : out.parsed.spans) {
            if (span.topicId != topicId &&
                std::find(out.teaches.begin(), out.teaches.end(), span.topicId) ==
                    out.teaches.end()) {
                out.teaches.push_back(span.topicId);
            }
        }
        return out;
    };

    // Tier 1: (topic, person)
    if (!speaker.notableId.empty()) {
        for (const PersonAnswerRow& row : personAnswers_) {
            if (row.topic == topicId && row.person == speaker.notableId) {
                return finish(TopicAnswerTier::Person, row.text, true);
            }
        }
    }

    // Tier 2: (topic, job)
    const std::string_view famKey = jobFamilyKey(speaker.family);
    for (const JobAnswerRow& row : jobAnswers_) {
        if (row.topic == topicId && row.job == famKey) {
            return finish(TopicAnswerTier::Job, row.text, true);
        }
    }

    // Tier 3: (topic, faction, minAttitude <= toneAttitude), highest matching band wins
    if (!speaker.factionId.empty()) {
        const FactionAnswerRow* bestFaction = nullptr;
        for (const FactionAnswerRow& row : factionAnswers_) {
            if (row.topic == topicId && row.faction == speaker.factionId &&
                row.minAttitude <= toneAttitude) {
                if (bestFaction == nullptr || row.minAttitude > bestFaction->minAttitude) {
                    bestFaction = &row;
                }
            }
        }
        if (bestFaction != nullptr) {
            return finish(TopicAnswerTier::Faction, bestFaction->text, true);
        }
    }

    // Tier 4: general row if rumor licence (or publicRumor) covers it
    if (!topic->general.empty()) {
        bool licensed = false;
        if (!topic->rumorHistory.empty()) {
            if (!speaker.notableId.empty()) {
                for (const History* h : notables.tellableBy(speaker.notableId)) {
                    if (h != nullptr && h->id == topic->rumorHistory) {
                        licensed = true;
                        break;
                    }
                }
            }
        } else if (topic->publicRumor) {
            licensed = !speaker.beast && toneAttitude >= Attitude::Neutral;
        }
        if (licensed) {
            return finish(TopicAnswerTier::General, topic->general, true);
        }
    }

    // Tier 5: deflection keyed by (ledgerAttitude, tone, [family])
    const DeflectionRow* famDeflect = nullptr;
    const DeflectionRow* baseDeflect = nullptr;
    for (const DeflectionRow& row : deflections_) {
        if (row.attitude != ledgerAttitude || row.tone != tone) {
            continue;
        }
        if (row.family == famKey) {
            famDeflect = &row;
            break;
        }
        if (row.family.empty()) {
            baseDeflect = &row;
        }
    }
    if (famDeflect != nullptr) {
        return finish(TopicAnswerTier::Deflection, famDeflect->text, false);
    }
    if (baseDeflect != nullptr) {
        return finish(TopicAnswerTier::Deflection, baseDeflect->text, false);
    }
    return finish(TopicAnswerTier::Deflection, "Nothing to tell you.", false);
}

// ---------------------------------------------------------------------------
// LearnedTopics + TD v1 codec
// ---------------------------------------------------------------------------

bool LearnedTopics::learn(std::string_view topicId, std::int32_t turn, std::int32_t fromActorId,
                          std::string_view fromName, LearnedSource source) {
    if (topicId.empty()) {
        return false;
    }
    const auto it = std::lower_bound(
        entries_.begin(), entries_.end(), topicId,
        [](const LearnedTopicRecord& a, std::string_view target) { return a.topicId < target; });
    if (it != entries_.end() && it->topicId == topicId) {
        return false;
    }
    LearnedTopicRecord rec;
    rec.topicId = std::string(topicId);
    rec.learnedTurn = turn;
    rec.learnedFromId = fromActorId;
    rec.learnedFromName = std::string(fromName);
    rec.source = source;
    rec.seen = false;
    entries_.insert(it, std::move(rec));
    return true;
}

bool LearnedTopics::knows(std::string_view topicId) const noexcept {
    return find(topicId) != nullptr;
}

bool LearnedTopics::isNew(std::string_view topicId) const noexcept {
    const LearnedTopicRecord* rec = find(topicId);
    return rec != nullptr && !rec->seen;
}

void LearnedTopics::markSeen(std::string_view topicId) noexcept {
    const auto it = std::lower_bound(
        entries_.begin(), entries_.end(), topicId,
        [](const LearnedTopicRecord& a, std::string_view target) { return a.topicId < target; });
    if (it != entries_.end() && it->topicId == topicId) {
        it->seen = true;
    }
}

const LearnedTopicRecord* LearnedTopics::find(std::string_view topicId) const noexcept {
    const auto it = std::lower_bound(
        entries_.begin(), entries_.end(), topicId,
        [](const LearnedTopicRecord& a, std::string_view target) { return a.topicId < target; });
    if (it != entries_.end() && it->topicId == topicId) {
        return &(*it);
    }
    return nullptr;
}

void LearnedTopics::hashInto(HashSink& sink) const {
    if (entries_.empty()) {
        return;
    }
    auto putString = [&](std::string_view s) {
        sink.put_int(static_cast<std::uint32_t>(s.size()));
        for (const char ch : s) {
            sink.put_byte(static_cast<std::uint8_t>(ch));
        }
    };
    sink.put_int(0x4C543132U);  // "LT12"
    sink.put_int(static_cast<std::uint32_t>(entries_.size()));
    for (const LearnedTopicRecord& rec : entries_) {
        putString(rec.topicId);
        sink.put_int(static_cast<std::uint32_t>(rec.learnedTurn));
        sink.put_int(static_cast<std::uint32_t>(rec.learnedFromId));
        putString(rec.learnedFromName);
        sink.put_byte(static_cast<std::uint8_t>(rec.source));
        sink.put_byte(rec.seen ? 1U : 0U);
    }
}

std::vector<std::uint8_t> LearnedTopics::encode() const {
    std::vector<std::uint8_t> out;
    out.reserve(8U + entries_.size() * 32U);
    out.push_back('T');
    out.push_back('D');
    out.push_back(1U);
    out.push_back(0U);  // flags (must be 0)
    writeU32(out, static_cast<std::uint32_t>(entries_.size()));
    for (const LearnedTopicRecord& rec : entries_) {
        writeString(out, rec.topicId);
        writeU32(out, static_cast<std::uint32_t>(rec.learnedTurn));
        writeU32(out, static_cast<std::uint32_t>(rec.learnedFromId));
        writeString(out, rec.learnedFromName);
        out.push_back(static_cast<std::uint8_t>(rec.source));
        out.push_back(rec.seen ? 1U : 0U);
    }
    return out;
}

bool LearnedTopics::decode(const std::uint8_t* data, std::size_t size, LearnedTopics& out,
                           const TopicCatalog* catalog) {
    if (data == nullptr || size < 8U || data[0] != 'T' || data[1] != 'D' || data[2] != 1U ||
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
    auto readStr = [&](std::string& s, std::size_t maxLen) -> bool {
        std::uint32_t len = 0;
        if (!readU32(len) || len > maxLen || pos + len > size) {
            return false;
        }
        s.assign(reinterpret_cast<const char*>(data + pos), len);
        pos += len;
        return true;
    };

    std::uint32_t count = 0;
    if (!readU32(count) || count > 1024U) {
        return false;
    }
    std::vector<LearnedTopicRecord> parsed;
    parsed.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        LearnedTopicRecord rec;
        std::uint32_t turn = 0;
        std::uint32_t fromId = 0;
        std::uint8_t src = 0;
        std::uint8_t seenByte = 0;
        if (!readStr(rec.topicId, 128U) || rec.topicId.empty() || !readU32(turn) ||
            !readU32(fromId) || !readStr(rec.learnedFromName, 128U) || !readU8(src) ||
            !readU8(seenByte)) {
            return false;
        }
        if (src > static_cast<std::uint8_t>(LearnedSource::Notes) || seenByte > 1U) {
            return false;
        }
        const std::int32_t signedTurn = static_cast<std::int32_t>(turn);
        const std::int32_t signedFromId = static_cast<std::int32_t>(fromId);
        if (signedTurn < 0 || signedFromId < -1) {
            return false;
        }
        for (const char ch : rec.topicId) {
            if (!isDialogueDrawableChar(ch)) {
                return false;
            }
        }
        for (const char ch : rec.learnedFromName) {
            if (!isDialogueDrawableChar(ch)) {
                return false;
            }
        }
        if (catalog != nullptr && catalog->find(rec.topicId) == nullptr) {
            return false;
        }
        rec.learnedTurn = signedTurn;
        rec.learnedFromId = signedFromId;
        rec.source = static_cast<LearnedSource>(src);
        rec.seen = seenByte != 0U;
        parsed.push_back(std::move(rec));
    }
    if (pos != size) {
        return false;
    }
    std::sort(parsed.begin(), parsed.end(),
              [](const LearnedTopicRecord& a, const LearnedTopicRecord& b) {
                  return a.topicId < b.topicId;
              });
    for (std::size_t i = 1; i < parsed.size(); ++i) {
        if (parsed[i].topicId == parsed[i - 1].topicId) {
            return false;
        }
    }
    out.entries_ = std::move(parsed);
    return true;
}

// ---------------------------------------------------------------------------
// Content linter
// ---------------------------------------------------------------------------

std::string_view forbiddenCanonTerm(std::string_view text, bool dialogue) {
    // asmodeus: the hidden eighth (Eli, 2026-12-11, docs/lore/MAGIC-CANON.md §5.0). Nobody in
    // the ward knows the name, so no in-world line may say it.
    // "seventh" first and dialogue-only: see the header.
    constexpr std::array<std::string_view, 7> kForbiddenTerms = {
        "seventh", "seven powers", "seven systems", "y'marr", "zradist", "bledhreft", "asmodeus"};
    const std::string low = toLowerAscii(text);
    for (std::size_t i = dialogue ? 0 : 1; i < kForbiddenTerms.size(); ++i) {
        if (low.find(kForbiddenTerms[i]) != std::string::npos) {
            return kForbiddenTerms[i];
        }
    }
    return {};
}

std::vector<DialogueLintIssue> lintDialogueCatalog(const TopicCatalog& catalog,
                                                   const NotableRegistry& notables,
                                                   const FactionRegistry& factions,
                                                   const CasebookRaws& casebook,
                                                   const LetterRaws& letters) {
    std::vector<DialogueLintIssue> issues;
    auto push = [&](std::string file, std::string subject, std::string msg) {
        issues.push_back(DialogueLintIssue{std::move(file), std::move(subject), std::move(msg)});
    };

    for (const std::string& err : catalog.parseErrors()) {
        push("dialogue", "json", err);
    }
    if (catalog.topics().empty()) {
        push("topics.json", "topics", "topics catalog is empty");
        return issues;
    }
    if (catalog.deflections().empty()) {
        push("deflections.json", "deflections", "deflections catalog is empty");
    }

    auto hasLead = [&](std::string_view id) {
        for (const Lead& l : casebook.leads()) {
            if (l.id == id) {
                return true;
            }
        }
        return false;
    };
    auto hasLetter = [&](std::string_view id) {
        for (const Letter& l : letters.letters()) {
            if (l.id == id) {
                return true;
            }
        }
        return false;
    };

    auto checkProse = [&](std::string_view file, std::string_view subject,
                          std::string_view rawText, bool allowMarkers,
                          std::string_view ownTopicId = {}) {
        std::string plain;
        if (allowMarkers) {
            const ParsedTopicText parsed = parseTopicMarkers(rawText, &catalog);
            if (!parsed.valid) {
                push(std::string(file), std::string(subject), parsed.error);
                return;
            }
            for (const KeywordSpan& span : parsed.spans) {
                if (catalog.find(span.topicId) == nullptr) {
                    push(std::string(file), std::string(subject),
                         "marker '{" + span.topicId + "}' references unknown topic");
                }
                if (!ownTopicId.empty() && span.topicId == ownTopicId) {
                    push(std::string(file), std::string(subject),
                         "self-link marker '{" + span.topicId + "}' inside its own topic");
                }
            }
            plain = parsed.plainText;
        } else {
            plain = std::string(rawText);
        }
        for (const char ch : plain) {
            if (!isDialogueDrawableChar(ch)) {
                push(std::string(file), std::string(subject),
                     std::string("undrawable character '") + ch + "' in: " + plain);
                break;
            }
        }
        if (const std::string_view fb = forbiddenCanonTerm(plain, true); !fb.empty()) {
            push(std::string(file), std::string(subject),
                 "forbidden canon term '" + std::string(fb) + "' in text");
        }
    };

    // Check topics
    for (std::size_t i = 0; i < catalog.topics().size(); ++i) {
        const DialogueTopicDef& t = catalog.topics()[i];
        if (t.id.empty()) {
            push("topics.json", "topic", "topic has empty id");
            continue;
        }
        if (i > 0 && catalog.topics()[i - 1].id == t.id) {
            push("topics.json", t.id, "duplicate topic id");
        }
        if (t.title.empty()) {
            push("topics.json", t.id, "missing title");
        } else {
            checkProse("topics.json", t.id + ".title", t.title, false);
        }
        if (t.canon.empty()) {
            push("topics.json", t.id, "missing canon anchor");
        }
        if (t.provenance.empty()) {
            push("topics.json", t.id, "missing provenance");
        }
        if (!t.rumorHistory.empty() && notables.history(t.rumorHistory) == nullptr) {
            push("topics.json", t.id, "unknown rumorHistory '" + t.rumorHistory + "'");
        }
        if (!t.linkedLead.empty() && !hasLead(t.linkedLead)) {
            push("topics.json", t.id, "unknown linkedLead '" + t.linkedLead + "'");
        }
        if (!t.linkedLetter.empty() && !hasLetter(t.linkedLetter)) {
            push("topics.json", t.id, "unknown linkedLetter '" + t.linkedLetter + "'");
        }
        for (const std::string& taught : t.teaches) {
            if (taught == t.id) {
                push("topics.json", t.id, "topic teaches itself");
            }
            if (catalog.find(taught) == nullptr) {
                push("topics.json", t.id, "teaches unknown topic '" + taught + "'");
            }
        }
        if (!t.general.empty()) {
            checkProse("topics.json", t.id + ".general", t.general, true, t.id);
            if (t.rumorHistory.empty() && !t.publicRumor) {
                push("topics.json", t.id,
                     "general answer is unreachable (set rumorHistory or publicRumor: true)");
            }
        }
        if (!t.rumorHistory.empty() && t.publicRumor) {
            push("topics.json", t.id,
                 "contradictory Tier 4 gate (rumorHistory and publicRumor cannot both be set)");
        }
        if (!t.rumorHistory.empty() && t.general.empty()) {
            push("topics.json", t.id, "rumorHistory set without a general answer");
        }
        if (t.publicRumor && t.general.empty()) {
            push("topics.json", t.id, "publicRumor set without a general answer");
        }

        // Verify at least one non-deflection answer exists for every topic.
        bool hasAnswer = !t.general.empty();
        if (!hasAnswer) {
            for (const PersonAnswerRow& row : catalog.personAnswers()) {
                if (row.topic == t.id) {
                    hasAnswer = true;
                    break;
                }
            }
        }
        if (!hasAnswer) {
            for (const JobAnswerRow& row : catalog.jobAnswers()) {
                if (row.topic == t.id) {
                    hasAnswer = true;
                    break;
                }
            }
        }
        if (!hasAnswer) {
            for (const FactionAnswerRow& row : catalog.factionAnswers()) {
                if (row.topic == t.id) {
                    hasAnswer = true;
                    break;
                }
            }
        }
        if (!hasAnswer) {
            push("topics.json", t.id, "topic has no non-deflection answer");
        }
    }

    // Check answers_person.json
    for (std::size_t i = 0; i < catalog.personAnswers().size(); ++i) {
        const PersonAnswerRow& r = catalog.personAnswers()[i];
        const std::string subj = r.topic + "/" + r.person;
        if (i > 0 && catalog.personAnswers()[i - 1].topic == r.topic &&
            catalog.personAnswers()[i - 1].person == r.person) {
            push("answers_person.json", subj, "duplicate (topic, person) row");
        }
        if (catalog.find(r.topic) == nullptr) {
            push("answers_person.json", subj, "unknown topic '" + r.topic + "'");
        }
        if (notables.find(r.person) == nullptr) {
            push("answers_person.json", subj, "unknown notable person '" + r.person + "'");
        }
        if (r.text.empty()) {
            push("answers_person.json", subj, "empty text");
        } else {
            checkProse("answers_person.json", subj, r.text, true, r.topic);
        }
        if (r.canon.empty()) {
            push("answers_person.json", subj, "missing canon");
        }
        if (r.provenance.empty()) {
            push("answers_person.json", subj, "missing provenance");
        }
    }

    // Check answers_job.json
    for (std::size_t i = 0; i < catalog.jobAnswers().size(); ++i) {
        const JobAnswerRow& r = catalog.jobAnswers()[i];
        const std::string subj = r.topic + "/" + r.job;
        if (i > 0 && catalog.jobAnswers()[i - 1].topic == r.topic &&
            catalog.jobAnswers()[i - 1].job == r.job) {
            push("answers_job.json", subj, "duplicate (topic, job) row");
        }
        if (catalog.find(r.topic) == nullptr) {
            push("answers_job.json", subj, "unknown topic '" + r.topic + "'");
        }
        if (!isSpeakingJobKey(r.job)) {
            push("answers_job.json", subj, "unknown speaking job family '" + r.job + "'");
        }
        if (r.text.empty()) {
            push("answers_job.json", subj, "empty text");
        } else {
            checkProse("answers_job.json", subj, r.text, true, r.topic);
        }
        if (r.canon.empty()) {
            push("answers_job.json", subj, "missing canon");
        }
        if (r.provenance.empty()) {
            push("answers_job.json", subj, "missing provenance");
        }
    }

    auto jobPrefixToFamilyKey = [](std::string_view jobId) -> std::string_view {
        if (jobId.rfind("watch.", 0) == 0) {
            return "watch";
        }
        if (jobId.rfind("villain.", 0) == 0) {
            return "wastrel";
        }
        if (jobId.rfind("clergy.", 0) == 0) {
            return "clergy";
        }
        if (jobId.rfind("trade.", 0) == 0) {
            return "trade";
        }
        if (jobId.rfind("serf.", 0) == 0) {
            return "serf";
        }
        if (jobId.rfind("maritime.", 0) == 0) {
            return "maritime";
        }
        if (jobId.rfind("husbandry.", 0) == 0) {
            return "husbandry";
        }
        return {};
    };
    auto hasJobRow = [&](std::string_view topic, std::string_view familyKey) -> bool {
        for (const JobAnswerRow& jr : catalog.jobAnswers()) {
            if (jr.topic == topic && jr.job == familyKey) {
                return true;
            }
        }
        return false;
    };

    // Check answers_faction.json
    for (std::size_t i = 0; i < catalog.factionAnswers().size(); ++i) {
        const FactionAnswerRow& r = catalog.factionAnswers()[i];
        const std::string subj = r.topic + "/" + r.faction + "/" + r.minAttitudeRaw;
        if (i > 0 && catalog.factionAnswers()[i - 1].topic == r.topic &&
            catalog.factionAnswers()[i - 1].faction == r.faction &&
            catalog.factionAnswers()[i - 1].minAttitudeRaw == r.minAttitudeRaw) {
            push("answers_faction.json", subj, "duplicate (topic, faction, minAttitude) row");
        }
        if (catalog.find(r.topic) == nullptr) {
            push("answers_faction.json", subj, "unknown topic '" + r.topic + "'");
        }
        const Faction* factionDef = factions.find(r.faction);
        if (factionDef == nullptr) {
            push("answers_faction.json", subj, "unknown faction '" + r.faction + "'");
        } else if (!factionDef->memberJobs.empty()) {
            std::vector<std::string_view> memberFamilies;
            for (const std::string& jobId : factionDef->memberJobs) {
                const std::string_view fk = jobPrefixToFamilyKey(jobId);
                if (!fk.empty() &&
                    std::find(memberFamilies.begin(), memberFamilies.end(), fk) ==
                        memberFamilies.end()) {
                    memberFamilies.push_back(fk);
                }
            }
            if (!memberFamilies.empty()) {
                bool allShadowed = true;
                for (const std::string_view fk : memberFamilies) {
                    if (!hasJobRow(r.topic, fk)) {
                        allShadowed = false;
                        break;
                    }
                }
                if (allShadowed) {
                    push("answers_faction.json", subj,
                         "faction row is completely shadowed by answers_job.json");
                }
            }
        }
        if (!parseAttitudeRaw(r.minAttitudeRaw).has_value()) {
            push("answers_faction.json", subj,
                 "invalid minAttitude '" + r.minAttitudeRaw + "'");
        }
        if (r.text.empty()) {
            push("answers_faction.json", subj, "empty text");
        } else {
            checkProse("answers_faction.json", subj, r.text, true, r.topic);
        }
        if (r.canon.empty()) {
            push("answers_faction.json", subj, "missing canon");
        }
        if (r.provenance.empty()) {
            push("answers_faction.json", subj, "missing provenance");
        }
    }

    // Check deflections.json + verify full 6 x 3 base coverage
    std::array<std::array<bool, 3>, 6> baseCovered{};
    for (std::size_t i = 0; i < catalog.deflections().size(); ++i) {
        const DeflectionRow& r = catalog.deflections()[i];
        const std::string subj = r.attitudeRaw + "/" + r.toneRaw +
                                 (r.family.empty() ? std::string() : "/" + r.family);
        if (i > 0 && catalog.deflections()[i - 1].attitudeRaw == r.attitudeRaw &&
            catalog.deflections()[i - 1].toneRaw == r.toneRaw &&
            catalog.deflections()[i - 1].family == r.family) {
            push("deflections.json", subj, "duplicate deflection key");
        }
        const auto att = parseAttitudeRaw(r.attitudeRaw);
        const auto tn = parseToneRaw(r.toneRaw);
        if (!att.has_value()) {
            push("deflections.json", subj, "invalid attitude '" + r.attitudeRaw + "'");
        }
        if (!tn.has_value()) {
            push("deflections.json", subj, "invalid tone '" + r.toneRaw + "'");
        }
        if (!r.family.empty() && !isSpeakingJobKey(r.family)) {
            push("deflections.json", subj, "unknown speaking family '" + r.family + "'");
        }
        if (att.has_value() && tn.has_value() && r.family.empty()) {
            baseCovered[static_cast<std::size_t>(*att)][static_cast<std::size_t>(*tn)] = true;
        }
        if (r.text.empty()) {
            push("deflections.json", subj, "empty text");
        } else {
            checkProse("deflections.json", subj, r.text, true);
        }
        if (r.canon.empty()) {
            push("deflections.json", subj, "missing canon");
        }
        if (r.provenance.empty()) {
            push("deflections.json", subj, "missing provenance");
        }
    }

    for (std::size_t a = 0; a < 6; ++a) {
        for (std::size_t t = 0; t < 3; ++t) {
            if (!baseCovered[a][t]) {
                const auto att = static_cast<Attitude>(a);
                const auto tn = static_cast<Tone>(t);
                const std::string_view tnStr =
                    tn == Tone::Polite ? "polite" : (tn == Tone::Normal ? "normal" : "blunt");
                push("deflections.json",
                     std::string(attitudeKey(att)) + "/" + std::string(tnStr),
                     "missing base deflection coverage");
            }
        }
    }

    return issues;
}

}  // namespace granadad::sim
