#pragma once

// .granasav -- the save container. PHASE 14.
//
// The plan's road (OBLIVION-PLAN 8.7): ENCODE ALL STATE, don't record inputs
// and replay them. A replayed save breaks the day any gameplay rule changes
// and costs a month of game time in ticks to load; an encoded one is more
// work once and then it just works.
//
// The container knows nothing about what is in it. It is a sealed envelope of
// tagged sections, one per subsystem, each owned and versioned by whoever
// writes it:
//
//   "GRANASAV"                 8 bytes of magic
//   u16  format version        kSaveFormatVersion; a newer one is refused
//   str  revision stamp        the build that wrote it (u32 len + bytes)
//   u32  day                   } the slot list's display block -- what the
//   u32  second of day         } LOAD page prints without opening a single
//   str  place name            } section. realTime is SUPPLIED BY THE CALLER
//   u64  real-time seconds     } (wall clock, seconds); the sim never reads it
//   u32  section count
//   u32  CRC32C over every header byte above
//   then per section:
//     4  tag                   "TVRN", "BODY", ... -- unique within a file
//     u8 section version       the owner's to interpret
//     u32 length
//     ...bytes
//     u32 CRC32C over tag, version, length and bytes
//
// Everything little-endian by hand, so a save is byte-identical on both
// toolchains. Decoding is ALL OR NOTHING: a bad magic, a newer format, a
// short file, a flipped bit anywhere or a tag that turns up twice gives back
// an error and no sections at all. There is no partial load -- a save that
// half-loads is a save that silently plays a different game.

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace granadad::sim {

inline constexpr std::array<char, 8> kSaveMagic{'G', 'R', 'A', 'N', 'A', 'S', 'A', 'V'};
/// Bumped when the CONTAINER changes shape. A section's own layout moving is
/// that section's version byte, not this.
inline constexpr std::uint16_t kSaveFormatVersion = 1;

/// The bit the slot list reads, and the build stamp.
struct SaveHeader {
    /// What decode read. encodeSaveFile ignores this and always writes
    /// kSaveFormatVersion -- you cannot write an old format by accident.
    std::uint16_t formatVersion = kSaveFormatVersion;
    /// The build that wrote it (build_info's revision). Shown, never trusted.
    std::string revision;
    /// In-game day and second of day, for "DAY 3, 21:40".
    std::int32_t day = 0;
    std::int32_t secondOfDay = 0;
    /// Where the body was standing, in the ward's own words.
    std::string place;
    /// Wall-clock seconds the caller stamped it with. Sorting the slot list
    /// is the only thing this is for -- the sim never reads wall time.
    std::uint64_t realTimeSeconds = 0;
};

struct SaveSection {
    std::array<char, 4> tag{};
    std::uint8_t version = 0;
    std::vector<std::uint8_t> bytes;
};

enum class SaveError : std::uint8_t {
    None = 0,
    /// Not a .granasav at all.
    BadMagic = 1,
    /// Written by a newer build than this one. Refused, never guessed at.
    NewerFormat = 2,
    /// A header or section checksum disagrees with its bytes.
    BadCrc = 3,
    /// The file stops before something it promised.
    Truncated = 4,
    /// Two sections share a tag -- which one would load?
    DuplicateTag = 5,
    /// Bytes after the last section. Nothing writes those.
    TrailingBytes = 6,
};

/// A short line for the LOAD page: "SAVE IS DAMAGED", etc.
[[nodiscard]] std::string_view saveErrorMessage(SaveError error) noexcept;

struct SaveDecodeResult {
    SaveError error = SaveError::None;
    /// saveErrorMessage(error), kept so the caller can print it as is.
    std::string message;
    SaveHeader header;
    /// Empty unless error == None. In file order.
    std::vector<SaveSection> sections;

    [[nodiscard]] bool ok() const noexcept { return error == SaveError::None; }
    /// nullptr when there is no section with that tag.
    [[nodiscard]] const SaveSection* find(std::string_view tag) const noexcept;
};

/// Seals a file. Writes the sections in the order given, duplicates and all
/// -- refusing a duplicate is decode's job, so the test that proves it can
/// build one.
[[nodiscard]] std::vector<std::uint8_t> encodeSaveFile(const SaveHeader& header,
                                                       const std::vector<SaveSection>& sections);

/// Opens one. See SaveError for every way it says no.
[[nodiscard]] SaveDecodeResult decodeSaveFile(std::span<const std::uint8_t> bytes);

/// "TVRN" -> {'T','V','R','N'}. A tag shorter than four is padded with
/// spaces, a longer one is cut.
[[nodiscard]] std::array<char, 4> saveTag(std::string_view tag) noexcept;

}  // namespace granadad::sim
