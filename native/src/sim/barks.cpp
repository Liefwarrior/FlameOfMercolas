#include "granadad/sim/barks.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <system_error>

#include <nlohmann/json.hpp>

namespace granadad::sim {

namespace {

/// Thresholds for the three authored mastery bands. The band NAMES are canon
/// (mastery.<skill>.novice|adept|master); where the lines start is ours, and it
/// follows notables.json's own note -- "masters ~30-50, journeymen ~10-25".
constexpr std::int32_t kNoviceFrom = 5;
constexpr std::int32_t kAdeptFrom = 20;
constexpr std::int32_t kMasterFrom = 40;

}  // namespace

// ---------------------------------------------------------------------------
// vocabulary
// ---------------------------------------------------------------------------

std::string_view attitudeKey(Attitude attitude) noexcept {
    switch (attitude) {
        case Attitude::Hostile:
            return "hostile";
        case Attitude::Cold:
            return "cold";
        case Attitude::Neutral:
            return "neutral";
        case Attitude::Warm:
            return "warm";
        case Attitude::Friend:
            return "friend";
        case Attitude::Kin:
            return "kin";
    }
    return "neutral";
}

std::string_view attitudeName(Attitude attitude) noexcept {
    switch (attitude) {
        case Attitude::Hostile:
            return "HOSTILE";
        case Attitude::Cold:
            return "COLD";
        case Attitude::Neutral:
            return "NEUTRAL";
        case Attitude::Warm:
            return "WARM";
        case Attitude::Friend:
            return "FRIEND";
        case Attitude::Kin:
            return "KIN";
    }
    return "NEUTRAL";
}

std::string_view toneKey(Tone tone) noexcept {
    switch (tone) {
        case Tone::Polite:
            return "polite";
        case Tone::Blunt:
            return "blunt";
        case Tone::Normal:
            // No suffix was ever authored for the normal register -- it is
            // what an untagged line already is. See the header.
            return "";
    }
    return "";
}

std::string_view toneName(Tone tone) noexcept {
    switch (tone) {
        case Tone::Polite:
            return "POLITE";
        case Tone::Normal:
            return "NORMAL";
        case Tone::Blunt:
            return "BLUNT";
    }
    return "NORMAL";
}

std::string_view jobFamilyKey(JobFamily family) noexcept {
    switch (family) {
        case JobFamily::Serf:
            return "serf";
        case JobFamily::Wastrel:
            return "wastrel";
        case JobFamily::Watch:
            return "watch";
        case JobFamily::Clergy:
            return "clergy";
        case JobFamily::Trade:
            return "trade";
        case JobFamily::Maritime:
            return "maritime";
        case JobFamily::Husbandry:
            return "husbandry";
        case JobFamily::Beast:
            return "beast";
        case JobFamily::FlameOfMerc:
            return "flame_of_merc";
    }
    return "serf";
}

std::string_view timeBandKey(TimeBand band) noexcept {
    switch (band) {
        case TimeBand::Morning:
            return "morning";
        case TimeBand::Day:
            return "day";
        case TimeBand::Evening:
            return "evening";
        case TimeBand::Night:
            return "night";
    }
    return "day";
}

TimeBand timeBandOf(std::int32_t secondOfDay) noexcept {
    const std::int32_t wrapped = ((secondOfDay % 86400) + 86400) % 86400;
    const std::int32_t hour = wrapped / 3600;
    if (hour >= 5 && hour < 11) {
        return TimeBand::Morning;
    }
    if (hour >= 11 && hour < 17) {
        return TimeBand::Day;
    }
    if (hour >= 17 && hour < 22) {
        return TimeBand::Evening;
    }
    return TimeBand::Night;
}

// ---------------------------------------------------------------------------
// ascii folding
// ---------------------------------------------------------------------------

std::string foldToAscii(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    bool inHighRun = false;
    for (const char raw : text) {
        const unsigned char byte = static_cast<unsigned char>(raw);
        if (byte >= 0x80U) {
            if (!inHighRun) {
                out.push_back('-');
                inHighRun = true;
            }
            continue;
        }
        inHighRun = false;
        // Control characters would render as blanks and can only have come from
        // a hand edit; a tab is a space and everything else is dropped.
        if (byte == '\t') {
            out.push_back(' ');
        } else if (byte >= 0x20U) {
            out.push_back(raw);
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// the tables
// ---------------------------------------------------------------------------

std::filesystem::path barkRawsPath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "barks" / "barks.json";
}

std::filesystem::path barkRawsDir(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "barks";
}

namespace {
// A *_short.json page (barkPageFiles), never a table file of its own.
[[nodiscard]] bool isBarkPage(const std::filesystem::path& path) {
    const std::string name = path.filename().string();
    constexpr std::string_view suffix = "_short.json";
    return name.size() > suffix.size() &&
           name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
}
}  // namespace

std::vector<std::filesystem::path> barkPageFiles(const std::filesystem::path& contentDir) {
    std::vector<std::filesystem::path> pages;
    std::error_code error;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(barkRawsDir(contentDir), error)) {
        if (entry.is_regular_file(error) && isBarkPage(entry.path())) {
            pages.push_back(entry.path());
        }
    }
    std::sort(pages.begin(), pages.end());
    return pages;
}

std::vector<std::filesystem::path> barkRawsFiles(const std::filesystem::path& contentDir) {
    std::vector<std::filesystem::path> files;
    const std::filesystem::path owner = barkRawsPath(contentDir);
    std::error_code error;
    if (std::filesystem::is_regular_file(owner, error)) {
        // THE OWNER'S FILE IS ALWAYS FIRST, and that is the whole of the merge
        // rule: on a duplicate key the first file loaded wins, so nothing added
        // later can overwrite a line the owner wrote. Not left to alphabetical
        // luck -- "barks.json" happens to sort first today, and a file called
        // "a_barks.json" tomorrow would silently take the ward's voice over.
        files.push_back(owner);
    }
    std::vector<std::filesystem::path> extras;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(barkRawsDir(contentDir), error)) {
        if (!entry.is_regular_file(error) || entry.path().extension() != ".json") {
            continue;
        }
        if (entry.path().filename() == owner.filename() || isBarkPage(entry.path())) {
            continue;
        }
        extras.push_back(entry.path());
    }
    // Sorted before use: directory iteration order is a property of the
    // filesystem, and a table set that depended on it would differ between two
    // machines carrying identical content.
    std::sort(extras.begin(), extras.end());
    files.insert(files.end(), extras.begin(), extras.end());
    return files;
}

namespace {

/// One file's tables, in the file's order. Nothing here dedupes: that's load()'s.
std::vector<BarkTables::Table> readTables(const std::filesystem::path& path) {
    std::vector<BarkTables::Table> out;
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return out;
    }
    std::ostringstream text;
    text << file.rdbuf();

    const nlohmann::json document = nlohmann::json::parse(text.str(), nullptr, false);
    if (document.is_discarded() || !document.is_object()) {
        return out;
    }
    const auto tables = document.find("tables");
    if (tables == document.end() || !tables->is_array()) {
        return out;
    }

    for (const nlohmann::json& node : *tables) {
        if (!node.is_object()) {
            continue;
        }
        const auto key = node.find("key");
        const auto rows = node.find("rows");
        if (key == node.end() || !key->is_string() || rows == node.end() ||
            !rows->is_array()) {
            continue;
        }
        BarkTables::Table table;
        table.key = key->get<std::string>();
        if (table.key.empty()) {
            continue;
        }
        for (const nlohmann::json& row : *rows) {
            if (!row.is_string()) {
                continue;
            }
            std::string line = foldToAscii(row.get<std::string>());
            if (!line.empty()) {
                table.rows.push_back(std::move(line));
            }
        }
        if (table.rows.empty()) {
            continue;
        }
        out.push_back(std::move(table));
    }
    return out;
}

/// The page a bark file's later rewrites sit in: voice_barks.json ->
/// voice_barks_more.json, beside it. Empty for a file that's itself a _more page.
std::filesystem::path barkMorePage(const std::filesystem::path& file) {
    const std::string stem = file.stem().string();
    if (stem.size() > 5 && stem.compare(stem.size() - 5, 5, "_more") == 0) {
        return {};
    }
    return file.parent_path() / (stem + "_more.json");
}

}  // namespace

BarkTables BarkTables::load(const std::filesystem::path& contentDir) {
    BarkTables out;
    const std::vector<std::filesystem::path> files = barkRawsFiles(contentDir);
    const auto listed = [&files](const std::filesystem::path& p) {
        return !p.empty() && std::find(files.begin(), files.end(), p) != files.end();
    };
    for (const std::filesystem::path& path : files) {
        // content/ only ever gets new files, so what's been rewritten in a
        // bark file since it shipped sits in <name>_more.json beside it and is
        // read WITH it, at its place in the order, never on its own: a table
        // there whose key is already in <name>.json takes that table's place
        // whole (a row dropped or said another way is the table written out
        // again), and a new key goes on the end. A _more page with no file of
        // its own name beside it is just another bark file.
        if (const std::string stem = path.stem().string();
            barkMorePage(path).empty() &&
            listed(path.parent_path() / (stem.substr(0, stem.size() - 5) + ".json"))) {
            continue;  // read with its own file, below
        }
        std::vector<Table> tables = readTables(path);
        if (const std::filesystem::path more = barkMorePage(path); listed(more)) {
            for (Table& later : readTables(more)) {
                const auto same = std::find_if(tables.begin(), tables.end(),
                                               [&later](const Table& t) { return t.key == later.key; });
                if (same != tables.end()) {
                    same->rows = std::move(later.rows);
                } else {
                    tables.push_back(std::move(later));
                }
            }
        }
        for (Table& table : tables) {
            out.tables_.push_back(std::move(table));
        }
    }

    // Sorted by key so lookup is a binary search and iteration order is a
    // property of the CONTENT rather than of the standard library. STABLE,
    // because file order is now load-bearing: two tables with the same key must
    // stay in the order they were read in.
    std::stable_sort(out.tables_.begin(), out.tables_.end(),
                     [](const Table& a, const Table& b) { return a.key < b.key; });
    // std::unique keeps the FIRST of each run of equal keys, and a stable sort
    // makes the first the one from the earliest file. So the owner's barks.json
    // wins every collision, by construction rather than by convention.
    out.tables_.erase(std::unique(out.tables_.begin(), out.tables_.end(),
                                  [](const Table& a, const Table& b) { return a.key == b.key; }),
                      out.tables_.end());

    // The *_short.json pages last (2026-12-13, lines cut to fit
    // docs/design/DIALOGUE-VOICE.md): each table in one replaces the rows of the
    // table with the same key that's already here, and adds nothing, so a page
    // can never bring a key in or win a collision the way a table file could.
    // Row counts are the page author's to keep, so a caller's index into a
    // table still lands on a line.
    for (const std::filesystem::path& path : barkPageFiles(contentDir)) {
        for (Table& page : readTables(path)) {
            const auto found = std::lower_bound(
                out.tables_.begin(), out.tables_.end(), page.key,
                [](const Table& table, const std::string& probe) { return table.key < probe; });
            if (found != out.tables_.end() && found->key == page.key) {
                found->rows = std::move(page.rows);
            }
        }
    }
    return out;
}

std::size_t BarkTables::rowCount() const noexcept {
    std::size_t total = 0;
    for (const Table& table : tables_) {
        total += table.rows.size();
    }
    return total;
}

const std::vector<std::string>* BarkTables::rows(std::string_view key) const noexcept {
    const auto found = std::lower_bound(
        tables_.begin(), tables_.end(), key,
        [](const Table& table, std::string_view probe) { return table.key < probe; });
    if (found == tables_.end() || found->key != key) {
        return nullptr;
    }
    return &found->rows;
}

std::string_view BarkTables::line(std::string_view key, std::int32_t index) const noexcept {
    const std::vector<std::string>* found = rows(key);
    if (found == nullptr || found->empty()) {
        return {};
    }
    const std::int32_t count = static_cast<std::int32_t>(found->size());
    // Made non-negative BEFORE the modulo: C++ truncates toward zero, so
    // -1 % 4 is -1 and would index off the front of the table.
    const std::int32_t slot = ((index % count) + count) % count;
    return (*found)[static_cast<std::size_t>(slot)];
}

std::int32_t BarkTables::cellRowCount(std::string_view key) const noexcept {
    const std::vector<std::string>* own = rows(key);
    if (own == nullptr) {
        return 0;
    }
    std::int32_t count = static_cast<std::int32_t>(own->size());
    // Siblings are numbered from 2 and stop at the first gap: a `.4` with no
    // `.3` is a typo in a content file, and reading past a gap would make the
    // cell's width depend on which typo. Bounded, so a runaway is impossible.
    for (int sibling = 2; sibling < 10; ++sibling) {
        const std::vector<std::string>* more =
            rows(std::string(key) + "." + std::to_string(sibling));
        if (more == nullptr) {
            break;
        }
        count += static_cast<std::int32_t>(more->size());
    }
    return count;
}

std::string_view BarkTables::cellLine(std::string_view key, std::int32_t index) const noexcept {
    const std::int32_t count = cellRowCount(key);
    if (count == 0) {
        return {};
    }
    // The same non-negative modulo line() takes, over the union's width.
    std::int32_t slot = ((index % count) + count) % count;
    const std::vector<std::string>* own = rows(key);
    if (slot < static_cast<std::int32_t>(own->size())) {
        return (*own)[static_cast<std::size_t>(slot)];
    }
    slot -= static_cast<std::int32_t>(own->size());
    for (int sibling = 2; sibling < 10; ++sibling) {
        const std::vector<std::string>* more =
            rows(std::string(key) + "." + std::to_string(sibling));
        if (more == nullptr) {
            break;
        }
        if (slot < static_cast<std::int32_t>(more->size())) {
            return (*more)[static_cast<std::size_t>(slot)];
        }
        slot -= static_cast<std::int32_t>(more->size());
    }
    return (*own)[0];
}

std::string_view BarkTables::resolve(const std::vector<std::string>& candidates) const noexcept {
    for (const std::string& candidate : candidates) {
        if (has(candidate)) {
            return candidate;
        }
    }
    return {};
}

// ---------------------------------------------------------------------------
// key building
// ---------------------------------------------------------------------------

std::vector<std::string> greetChain(JobFamily family, Attitude attitude, TimeBand band) {
    const std::string base = "greet." + std::string(jobFamilyKey(family));
    const std::string tiered = base + "." + std::string(attitudeKey(attitude));
    return {tiered + "." + std::string(timeBandKey(band)), tiered, base};
}

std::vector<std::string> personalChain(std::string_view notableId) {
    std::vector<std::string> chain;
    if (!notableId.empty()) {
        chain.push_back("personal." + std::string(notableId));
    }
    chain.emplace_back("personal");
    return chain;
}

std::vector<std::string> gossipChain(std::string_view historyId) {
    std::vector<std::string> chain;
    if (!historyId.empty()) {
        chain.push_back("gossip." + std::string(historyId));
    }
    chain.emplace_back("gossip");
    return chain;
}

std::vector<std::string> masteryChain(std::string_view skillId, std::int32_t level) {
    if (skillId.empty() || level < kNoviceFrom) {
        return {};
    }
    const std::string base = "mastery." + std::string(skillId) + ".";
    // Most specific band FIRST, then down: a master who has no master table
    // authored for their skill still has something to say about it.
    if (level >= kMasterFrom) {
        return {base + "master", base + "adept", base + "novice"};
    }
    if (level >= kAdeptFrom) {
        return {base + "adept", base + "novice"};
    }
    return {base + "novice"};
}

std::vector<std::string> topicChain(std::string_view prefix, std::string_view id, JobFamily family,
                                    Attitude attitude, TimeBand band) {
    const std::string base = std::string(prefix) + "." + std::string(id);
    const std::string withFamily = base + "." + std::string(jobFamilyKey(family));
    const std::string withAttitude = withFamily + "." + std::string(attitudeKey(attitude));
    // Most specific first, exactly like greetChain: the band-and-attitude row,
    // then attitude alone, then the bare family, then the guaranteed generic
    // fallback -- the one rung every topic id authors, so the chain never
    // bottoms out into "...".
    return {withAttitude + "." + std::string(timeBandKey(band)), withAttitude, withFamily, base};
}

// ---------------------------------------------------------------------------
// VOICE LANE: the chains for what is said without the talk key
// ---------------------------------------------------------------------------

std::vector<std::string_view> attitudeFallbacks(Attitude attitude) {
    switch (attitude) {
        case Attitude::Kin:
            return {"kin", "friend", "warm"};
        case Attitude::Friend:
            return {"friend", "warm"};
        case Attitude::Warm:
            return {"warm"};
        case Attitude::Neutral:
            // The bare cell IS the neutral register, exactly as toneKey says
            // of Tone::Normal: nothing is authored under "neutral" for these
            // prefixes and the chain must not invent the rung.
            return {};
        case Attitude::Cold:
            return {"cold"};
        case Attitude::Hostile:
            return {"hostile", "cold"};
    }
    return {};
}

std::vector<std::string> voiceChain(std::string_view prefix, std::string_view typeKey,
                                    JobFamily family, Attitude attitude) {
    const std::string base(prefix);
    const std::string familyKey(jobFamilyKey(family));
    // A type that IS its family (serf, watch, wastrel) would only repeat the
    // family rung; the chain stays honest about how many keys it really has.
    const bool typed = !typeKey.empty() && typeKey != familyKey;
    const std::string withType = typed ? base + "." + std::string(typeKey) : std::string();
    const std::string withFamily = base + "." + familyKey;
    std::vector<std::string> chain;
    // EVERY ATTITUDE RUNG BEFORE ANY BARE ONE. A hostile keeper of beasts
    // with no hostile husbandry cell authored says the generic hostile row
    // ("Get gone.") and not the keeper's everyday goodbye: what they think
    // of you outranks the flavour of their trade, and the bare cells are the
    // neutral register by construction (attitudeFallbacks on Neutral).
    for (const std::string_view tier : attitudeFallbacks(attitude)) {
        if (typed) {
            chain.push_back(withType + "." + std::string(tier));
        }
        chain.push_back(withFamily + "." + std::string(tier));
    }
    for (const std::string_view tier : attitudeFallbacks(attitude)) {
        chain.push_back(base + "." + std::string(tier));
    }
    if (typed) {
        chain.push_back(withType);
    }
    chain.push_back(withFamily);
    chain.push_back(base);
    return chain;
}

std::vector<std::string> farewellChain(std::string_view typeKey, JobFamily family,
                                       Attitude attitude) {
    return voiceChain("farewell", typeKey, family, attitude);
}

std::vector<std::string> rumorChain(JobFamily family) {
    return {"rumor." + std::string(jobFamilyKey(family)), "gossip"};
}

}  // namespace granadad::sim
