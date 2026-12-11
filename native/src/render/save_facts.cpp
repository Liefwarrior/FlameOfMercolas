#include "granadad/render/save_facts.hpp"

#include "granadad/render/save_slots.hpp"
#include "granadad/sim/difficulty.hpp"
#include "granadad/sim/save_bytes.hpp"

namespace granadad::render {

using namespace sim::savebytes;

namespace {

constexpr std::uint8_t kFactsVersion = 1;
constexpr std::uint8_t kThumbVersion = 1;
/// Nobody's name or calling is longer than this; a longer one is a broken
/// file, read as no facts at all.
constexpr std::size_t kLongestFact = 64;
constexpr int kLargestThumbSide = 512;

}  // namespace

std::vector<std::uint8_t> encodeSaveFacts(const SaveFacts& facts) {
    std::vector<std::uint8_t> out;
    putHead(out, 'F', 'R', kFactsVersion);
    putStr(out, facts.name);
    putStr(out, facts.calling);
    putStr(out, facts.rank);
    putU64(out, facts.playSeconds);
    putI32(out, sim::clampDifficulty(facts.difficulty));
    return out;
}

std::optional<SaveFacts> decodeSaveFacts(std::span<const std::uint8_t> bytes) {
    Reader in(bytes);
    if (!in.head('F', 'R', kFactsVersion)) {
        return std::nullopt;
    }
    SaveFacts facts;
    facts.name = in.str();
    facts.calling = in.str();
    facts.rank = in.str();
    facts.playSeconds = in.u64();
    facts.difficulty = in.i32();
    if (!in.done() || facts.name.size() > kLongestFact || facts.calling.size() > kLongestFact ||
        facts.rank.size() > kLongestFact || facts.difficulty < sim::kDifficultyMin ||
        facts.difficulty > sim::kDifficultyMax) {
        return std::nullopt;
    }
    return facts;
}

std::vector<std::uint8_t> encodeSaveThumb(const SaveThumb& thumb) {
    std::vector<std::uint8_t> out;
    if (thumb.empty()) {
        return out;
    }
    putHead(out, 'T', 'H', kThumbVersion);
    putU16(out, static_cast<std::uint32_t>(thumb.width));
    putU16(out, static_cast<std::uint32_t>(thumb.height));
    putBlob(out, thumb.rgb);
    return out;
}

std::optional<SaveThumb> decodeSaveThumb(std::span<const std::uint8_t> bytes) {
    Reader in(bytes);
    if (!in.head('T', 'H', kThumbVersion)) {
        return std::nullopt;
    }
    SaveThumb thumb;
    thumb.width = in.u16();
    thumb.height = in.u16();
    const std::span<const std::uint8_t> rgb = in.blob();
    if (!in.done() || thumb.width <= 0 || thumb.height <= 0 || thumb.width > kLargestThumbSide ||
        thumb.height > kLargestThumbSide ||
        rgb.size() != static_cast<std::size_t>(thumb.width) *
                          static_cast<std::size_t>(thumb.height) * 3U) {
        return std::nullopt;
    }
    thumb.rgb = toVector(rgb);
    return thumb;
}

std::optional<SaveFacts> saveFactsOf(const sim::SaveDecodeResult& file) {
    const sim::SaveSection* one = file.find(kFrontFactsTag);
    if (one == nullptr || one->version != 1) {
        return std::nullopt;
    }
    return decodeSaveFacts(one->bytes);
}

std::optional<SaveThumb> saveThumbOf(const sim::SaveDecodeResult& file) {
    const sim::SaveSection* one = file.find(kThumbTag);
    if (one == nullptr || one->version != 1) {
        return std::nullopt;
    }
    return decodeSaveThumb(one->bytes);
}

std::string playTimeWords(std::uint64_t seconds) {
    const std::uint64_t minutes = seconds / 60U;
    if (minutes == 0) {
        return "UNDER A MINUTE";
    }
    const std::uint64_t hours = minutes / 60U;
    if (hours == 0) {
        return std::to_string(minutes) + "M";
    }
    return std::to_string(hours) + "H " + std::to_string(minutes % 60U) + "M";
}

std::string playTimeShort(std::uint64_t seconds) {
    const std::uint64_t minutes = seconds / 60U;
    const std::uint64_t hours = minutes / 60U;
    if (hours == 0) {
        return std::to_string(minutes) + "M";
    }
    return std::to_string(hours) + "H " + std::to_string(minutes % 60U) + "M";
}

std::string realDateShort(std::uint64_t secondsSince1970) {
    if (secondsSince1970 == 0) {
        return "--";
    }
    // "1 JAN 2026, 12:00" -> "1 JAN 12:00": the year is the one word a row
    // can spare, and a save from another year is rare enough to read in the
    // band above, which keeps it.
    const std::string words = realDateWords(secondsSince1970);
    const std::size_t comma = words.find(", ");
    const std::size_t yearAt = words.rfind(' ', comma == std::string::npos ? 0 : comma);
    if (comma == std::string::npos || yearAt == std::string::npos) {
        return words;
    }
    return words.substr(0, yearAt) + " " + words.substr(comma + 2);
}

}  // namespace granadad::render
