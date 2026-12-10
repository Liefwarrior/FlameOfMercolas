// .granasav -- the container. See savefile.hpp for the layout and the rules.

#include "granadad/sim/savefile.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "granadad/content/crc32c.hpp"
#include "granadad/sim/save_bytes.hpp"

namespace granadad::sim {

namespace {

using savebytes::Reader;

/// The smallest a section can be: tag, version, length, crc, no bytes.
constexpr std::size_t kMinSectionBytes = 4U + 1U + 4U + 4U;

SaveDecodeResult refused(SaveError error) {
    SaveDecodeResult out;
    out.error = error;
    out.message = std::string(saveErrorMessage(error));
    return out;
}

}  // namespace

std::string_view saveErrorMessage(SaveError error) noexcept {
    switch (error) {
        case SaveError::None:
            return "OK";
        case SaveError::BadMagic:
            return "NOT A SAVE FILE";
        case SaveError::NewerFormat:
            return "SAVED BY A NEWER BUILD";
        case SaveError::BadCrc:
            return "SAVE IS DAMAGED";
        case SaveError::Truncated:
            return "SAVE IS CUT SHORT";
        case SaveError::DuplicateTag:
            return "SAVE IS MALFORMED";
        case SaveError::TrailingBytes:
            return "SAVE HAS JUNK AT THE END";
    }
    return "SAVE IS MALFORMED";
}

const SaveSection* SaveDecodeResult::find(std::string_view tag) const noexcept {
    const std::array<char, 4> want = saveTag(tag);
    for (const SaveSection& section : sections) {
        if (section.tag == want) {
            return &section;
        }
    }
    return nullptr;
}

std::array<char, 4> saveTag(std::string_view tag) noexcept {
    std::array<char, 4> out{' ', ' ', ' ', ' '};
    for (std::size_t i = 0; i < out.size() && i < tag.size(); ++i) {
        out[i] = tag[i];
    }
    return out;
}

std::vector<std::uint8_t> encodeSaveFile(const SaveHeader& header,
                                         const std::vector<SaveSection>& sections) {
    using namespace savebytes;
    std::vector<std::uint8_t> out;
    for (const char c : kSaveMagic) {
        putU8(out, static_cast<std::uint32_t>(static_cast<unsigned char>(c)));
    }
    putU16(out, kSaveFormatVersion);
    putStr(out, header.revision);
    putI32(out, header.day);
    putI32(out, header.secondOfDay);
    putStr(out, header.place);
    putU64(out, header.realTimeSeconds);
    putU32(out, static_cast<std::uint32_t>(sections.size()));
    putU32(out, content::crc32c(std::span<const std::uint8_t>(out.data(), out.size())));

    for (const SaveSection& section : sections) {
        const std::size_t start = out.size();
        for (const char c : section.tag) {
            putU8(out, static_cast<std::uint32_t>(static_cast<unsigned char>(c)));
        }
        putU8(out, section.version);
        putU32(out, static_cast<std::uint32_t>(section.bytes.size()));
        out.insert(out.end(), section.bytes.begin(), section.bytes.end());
        putU32(out, content::crc32c(
                        std::span<const std::uint8_t>(out.data() + start, out.size() - start)));
    }
    return out;
}

SaveDecodeResult decodeSaveFile(std::span<const std::uint8_t> bytes) {
    // The magic first, and a short file that is still a prefix of it is a
    // save that got cut off rather than something else entirely.
    const std::size_t magicSeen = std::min(bytes.size(), kSaveMagic.size());
    for (std::size_t i = 0; i < magicSeen; ++i) {
        if (bytes[i] != static_cast<std::uint8_t>(kSaveMagic[i])) {
            return refused(SaveError::BadMagic);
        }
    }
    if (bytes.size() < kSaveMagic.size() + 2U) {
        return refused(SaveError::Truncated);
    }

    Reader reader(bytes);
    for (std::size_t i = 0; i < kSaveMagic.size(); ++i) {
        (void)reader.u8();
    }
    // The version BEFORE anything else: a newer build may have moved
    // everything after it, so nothing past here can be read in its terms.
    SaveHeader header;
    header.formatVersion = reader.u16();
    if (header.formatVersion == 0) {
        return refused(SaveError::BadMagic);
    }
    if (header.formatVersion > kSaveFormatVersion) {
        return refused(SaveError::NewerFormat);
    }
    header.revision = reader.str();
    header.day = reader.i32();
    header.secondOfDay = reader.i32();
    header.place = reader.str();
    header.realTimeSeconds = reader.u64();
    const std::uint32_t count = reader.u32();
    const std::size_t headerEnd = reader.position();
    const std::uint32_t headerCrc = reader.u32();
    if (!reader.ok()) {
        return refused(SaveError::Truncated);
    }
    if (headerCrc != content::crc32c(bytes.first(headerEnd))) {
        return refused(SaveError::BadCrc);
    }
    if (static_cast<std::size_t>(count) > reader.remaining() / kMinSectionBytes) {
        return refused(SaveError::Truncated);
    }

    std::vector<SaveSection> sections;
    sections.reserve(count);
    for (std::uint32_t s = 0; s < count; ++s) {
        const std::size_t start = reader.position();
        SaveSection section;
        for (char& c : section.tag) {
            c = static_cast<char>(reader.u8());
        }
        section.version = reader.u8();
        const std::span<const std::uint8_t> body = reader.blob();
        const std::size_t end = reader.position();
        const std::uint32_t crc = reader.u32();
        if (!reader.ok()) {
            return refused(SaveError::Truncated);
        }
        if (crc != content::crc32c(bytes.subspan(start, end - start))) {
            return refused(SaveError::BadCrc);
        }
        for (const SaveSection& seen : sections) {
            if (seen.tag == section.tag) {
                return refused(SaveError::DuplicateTag);
            }
        }
        section.bytes.assign(body.begin(), body.end());
        sections.push_back(std::move(section));
    }
    if (!reader.done()) {
        return refused(SaveError::TrailingBytes);
    }

    SaveDecodeResult out;
    out.message = std::string(saveErrorMessage(SaveError::None));
    out.header = std::move(header);
    out.sections = std::move(sections);
    return out;
}

}  // namespace granadad::sim
