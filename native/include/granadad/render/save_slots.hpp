#pragma once

// The save folder -- PHASE 14.
//
// Five files and nothing else: two autosaves and three manual slots, in a
// `saves/` folder beside the exe (resolved off the exe's own path, not the
// working directory, so a shortcut that starts it somewhere else still finds
// them). Same precedent as the controls file: no installer, no profile
// folder, and a file the player can see and delete beats one they can't find.
// `--save-dir=` moves it, which is how a capture or a test keeps its hands
// off the real ones.
//
//   saves/autosave.granasav         slot 0 -- sleep and quitting write it
//   saves/slot1.granasav            slots 1..3 -- the pause menu's SAVE
//   saves/slot2.granasav
//   saves/slot3.granasav
//   saves/autosave-older.granasav   slot 4 -- the autosave before this run's
//
// THE TWO AUTOSAVES ROTATE BY RUN, NOT BY WRITE. Every new game and every
// load is a new run (Session's branch id); the first autosave a run makes
// moves the autosave already there -- some OTHER run's -- into slot 4, and
// every later one overwrites slot 0 in place. So loading an older save and
// quitting can't eat a newer autosave, and NEW GAME never costs the last
// game its progress: it's one row down the LOAD list.
//
// A write goes to `<name>.tmp`, is flushed to the disk, and only then is
// renamed over the real file in one move the OS promises is atomic
// (MoveFileExW with REPLACE_EXISTING and WRITE_THROUGH on Windows, rename on
// POSIX). The live save is never deleted first: a write that fails leaves it
// exactly as it was.
//
// Nothing here knows what is IN a save. It reads the header (savefile.hpp's
// display block -- day, second, place, real time) for the list, and moves
// bytes on and off the disk. The wall clock only ever arrives as a number
// somebody hands in; nothing in this file asks the machine what time it is.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "granadad/render/save_facts.hpp"
#include "granadad/sim/savefile.hpp"

namespace granadad::render {

/// Slot 0 is the autosave; 1..kManualSaveSlots are the manual ones; the
/// last is the older autosave (see the rotation above).
inline constexpr int kAutosaveSlot = 0;
inline constexpr int kManualSaveSlots = 3;
inline constexpr int kOlderAutosaveSlot = kManualSaveSlots + 1;
inline constexpr int kSaveSlotCount = kOlderAutosaveSlot + 1;

/// `saves` in the folder `exeDir` names -- the exe's own folder, which the
/// client works out (SDL_GetBasePath) and hands in. Empty `exeDir` gives the
/// bare relative `saves`.
[[nodiscard]] std::filesystem::path defaultSaveDir(const std::filesystem::path& exeDir = {});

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
    /// PHASE 15+ (Lane F): the browser's facts and picture (save_facts.hpp),
    /// absent on a save from before them -- listed with a placeholder.
    std::optional<SaveFacts> facts;
    std::optional<SaveThumb> thumb;
};

/// PHASE 15+ (Lane F). The slots holding a file, newest first (a damaged one,
/// with no stamp to trust, sinks below every readable one, in slot order);
/// empty slots are left out. Slot numbers only -- an info carries its picture,
/// and the list is asked for every frame.
[[nodiscard]] std::vector<int> slotsNewestFirst(const std::vector<SaveSlotInfo>& slots);
/// Moves a save off the disk (the file is removed: the browser asks first).
bool deleteSaveSlot(const std::filesystem::path& dir, int slot, std::string* error);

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
/// `<file>.tmp`, flushed to the disk, then moved over `file` in one atomic
/// replace. Makes the folder if it has to. False with `error` filled on any
/// failure, and then the old file (if there was one) is untouched -- it is
/// never removed to make room.
bool writeSaveAtomically(const std::filesystem::path& file, std::span<const std::uint8_t> bytes,
                         std::string* error);
/// writeSaveAtomically in its two halves, for a write that has to land with
/// another move (the autosave rotation): STAGE puts `<file>.tmp` on the disk,
/// flushed, touching nothing else; COMMIT moves it over `file` in the one
/// atomic replace; DISCARD drops a staged copy that won't be committed.
[[nodiscard]] std::filesystem::path stagedSavePath(const std::filesystem::path& file);
bool stageSaveFile(const std::filesystem::path& file, std::span<const std::uint8_t> bytes,
                   std::string* error);
bool commitStagedSave(const std::filesystem::path& file, std::string* error);
void discardStagedSave(const std::filesystem::path& file);
/// `from` moved over `to` in the same one atomic replace. False with `error`
/// filled, both files as they were. On Windows a refused move is logged with
/// GetLastError and tried three times, fifty milliseconds apart (an antivirus
/// or indexer lock is usually gone by then).
bool replaceSaveFile(const std::filesystem::path& from, const std::filesystem::path& to,
                     std::string* error);

/// "2026-12-09 14:05" -- UTC, from seconds since 1970. Integer calendar
/// arithmetic, no locale, no libc time zone: the same stamp prints the same
/// on both toolchains. 0 prints "--".
[[nodiscard]] std::string realDateLabel(std::uint64_t secondsSince1970);
/// "1 JAN 2026, 12:00" -- the same stamp in words, for the page: a month
/// name can't be read as an in-game day the way "2026-01-01" next to
/// "DAY 1 20:00" could.
[[nodiscard]] std::string realDateWords(std::uint64_t secondsSince1970);
/// The same instant moved onto the player's own wall clock, for display only
/// (the formatters above read their argument as UTC). 0 stays 0.
[[nodiscard]] std::uint64_t localClockSeconds(std::uint64_t secondsSince1970);
/// "DAY 3 21:40" -- the header's day (already 1-based) and second of day.
[[nodiscard]] std::string gameTimeLabel(std::int32_t day, std::int32_t secondOfDay);
/// "AUTOSAVE", "SLOT 2" or "OLDER AUTOSAVE".
[[nodiscard]] std::string slotName(int slot);
/// One row of the list: "SLOT 1  DAY 3 21:40  TARWALK", "SLOT 2  EMPTY", or
/// "SLOT 3  DAMAGED". The real date is the header band's to say, once, for
/// the row under the cursor.
[[nodiscard]] std::string slotRowLabel(const SaveSlotInfo& info);
/// A slot's refusal as a sentence about that slot: "AUTOSAVE IS DAMAGED",
/// "SLOT 2 WAS SAVED BY A NEWER BUILD".
[[nodiscard]] std::string slotProblemLine(const SaveSlotInfo& info);

}  // namespace granadad::render
