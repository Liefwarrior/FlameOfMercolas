#pragma once

// The save folder -- PHASE 14.
//
// Four files and nothing else: an autosave and three manual slots, in a
// `saves/` folder beside the exe. Same precedent as the controls file
// (granadad-controls.cfg sits next to the exe too): no installer, no profile
// folder, and a file the player can see and delete beats one they can't find.
// `--save-dir=` moves it, which is how a capture or a test keeps its hands
// off the real ones.
//
//   saves/autosave.granasav    slot 0 -- sleep and quitting write it
//   saves/slot1.granasav       slots 1..3 -- the pause menu's SAVE writes them
//   saves/slot2.granasav
//   saves/slot3.granasav
//
// A write goes to `<name>.tmp` first and is renamed over the real file, so a
// crash mid-write leaves the old save standing rather than half a new one.
//
// Nothing here knows what is IN a save. It reads the header (savefile.hpp's
// display block -- day, second, place, real time) for the list, and moves
// bytes on and off the disk. The wall clock only ever arrives as a number
// somebody hands in; nothing in this file asks the machine what time it is.

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "granadad/sim/savefile.hpp"

namespace granadad::render {

/// Slot 0 is the autosave; 1..kManualSaveSlots are the manual ones.
inline constexpr int kAutosaveSlot = 0;
inline constexpr int kManualSaveSlots = 3;
inline constexpr int kSaveSlotCount = kManualSaveSlots + 1;

/// "saves", relative -- beside the exe when the game is started from its own
/// folder, which is how it ships. The controls file's own rule.
[[nodiscard]] std::filesystem::path defaultSaveDir();

/// dir/autosave.granasav, dir/slot1.granasav, ...
[[nodiscard]] std::filesystem::path saveSlotPath(const std::filesystem::path& dir, int slot);

/// What one slot holds, read off its header. `present` false is an empty
/// slot; `present` true with `readable` false is a file that is there and
/// refuses to open (`problem` says why, in the container's own words).
struct SaveSlotInfo {
    int slot = 0;
    bool present = false;
    bool readable = false;
    std::string problem;
    sim::SaveHeader header;
    std::filesystem::path file;
};

[[nodiscard]] SaveSlotInfo readSaveSlot(const std::filesystem::path& dir, int slot);
/// The autosave first, then 1..3.
[[nodiscard]] std::vector<SaveSlotInfo> listSaveSlots(const std::filesystem::path& dir);
/// The readable slot with the latest real-time stamp, or -1 when there is
/// none. A tie goes to the lower slot, so the answer never depends on the
/// order the disk lists things in.
[[nodiscard]] int newestSaveSlot(const std::vector<SaveSlotInfo>& slots) noexcept;

/// The whole file, or false with `error` filled.
bool readSaveBytes(const std::filesystem::path& file, std::vector<std::uint8_t>& out,
                   std::string* error);
/// `<file>.tmp`, flushed, then renamed over `file`. Makes the folder if it
/// has to. False with `error` filled on any failure, and the old file (if
/// there was one) is still there.
bool writeSaveAtomically(const std::filesystem::path& file, std::span<const std::uint8_t> bytes,
                         std::string* error);

/// "2026-12-09 14:05" -- UTC, from seconds since 1970. Integer calendar
/// arithmetic, no locale, no libc time zone: the same stamp prints the same
/// on both toolchains. 0 prints "--".
[[nodiscard]] std::string realDateLabel(std::uint64_t secondsSince1970);
/// "DAY 3 21:40" -- the header's day (already 1-based) and second of day.
[[nodiscard]] std::string gameTimeLabel(std::int32_t day, std::int32_t secondOfDay);
/// "AUTOSAVE" or "SLOT 2".
[[nodiscard]] std::string slotName(int slot);
/// One row of the list: "SLOT 1  DAY 3 21:40  THE TARWALK  2026-12-09 14:05",
/// "SLOT 2  EMPTY", or "SLOT 3  SAVE IS DAMAGED".
[[nodiscard]] std::string slotRowLabel(const SaveSlotInfo& info);

}  // namespace granadad::render
