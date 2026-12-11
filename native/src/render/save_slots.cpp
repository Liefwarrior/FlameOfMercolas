// The save folder. See save_slots.hpp.

#include "granadad/render/save_slots.hpp"

#include <algorithm>
#include <ctime>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#endif

namespace granadad::render {

namespace {

[[nodiscard]] std::string twoDigits(std::int64_t v) {
    std::string out;
    if (v < 10) {
        out += '0';
    }
    out += std::to_string(v);
    return out;
}

}  // namespace

std::filesystem::path defaultSaveDir(const std::filesystem::path& exeDir) {
    return exeDir.empty() ? std::filesystem::path("saves") : exeDir / "saves";
}

std::filesystem::path saveSlotPath(const std::filesystem::path& dir, int slot) {
    if (slot == kAutosaveSlot) {
        return dir / "autosave.granasav";
    }
    if (slot == kOlderAutosaveSlot) {
        return dir / "autosave-older.granasav";
    }
    return dir / ("slot" + std::to_string(slot) + ".granasav");
}

SaveSlotInfo readSaveSlot(const std::filesystem::path& dir, int slot) {
    SaveSlotInfo info;
    info.slot = slot;
    info.file = saveSlotPath(dir, slot);
    std::error_code ec;
    if (!std::filesystem::is_regular_file(info.file, ec)) {
        return info;
    }
    info.present = true;
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!readSaveBytes(info.file, bytes, &error)) {
        info.problem = "SAVE CAN'T BE READ";
        return info;
    }
    const sim::SaveDecodeResult decoded = sim::decodeSaveFile(bytes);
    if (!decoded.ok()) {
        info.problem = decoded.message;
        return info;
    }
    info.readable = true;
    info.header = decoded.header;
    info.facts = saveFactsOf(decoded);
    info.thumb = saveThumbOf(decoded);
    return info;
}

std::vector<int> slotsNewestFirst(const std::vector<SaveSlotInfo>& slots) {
    std::vector<const SaveSlotInfo*> present;
    for (const SaveSlotInfo& info : slots) {
        if (info.present) {
            present.push_back(&info);
        }
    }
    std::stable_sort(present.begin(), present.end(),
                     [](const SaveSlotInfo* a, const SaveSlotInfo* b) {
                         if (a->readable != b->readable) {
                             return a->readable;
                         }
                         if (a->readable &&
                             a->header.realTimeSeconds != b->header.realTimeSeconds) {
                             return a->header.realTimeSeconds > b->header.realTimeSeconds;
                         }
                         return a->slot < b->slot;
                     });
    std::vector<int> out;
    out.reserve(present.size());
    for (const SaveSlotInfo* info : present) {
        out.push_back(info->slot);
    }
    return out;
}

bool deleteSaveSlot(const std::filesystem::path& dir, int slot, std::string* error) {
    if (slot < 0 || slot >= kSaveSlotCount) {
        if (error != nullptr) {
            *error = "no such slot";
        }
        return false;
    }
    std::error_code ec;
    const std::filesystem::path file = saveSlotPath(dir, slot);
    std::filesystem::remove(file, ec);
    if (ec) {
        if (error != nullptr) {
            *error = ec.message();
        }
        return false;
    }
    return true;
}

std::vector<SaveSlotInfo> listSaveSlots(const std::filesystem::path& dir) {
    std::vector<SaveSlotInfo> out;
    out.reserve(static_cast<std::size_t>(kSaveSlotCount));
    for (int slot = 0; slot < kSaveSlotCount; ++slot) {
        out.push_back(readSaveSlot(dir, slot));
    }
    return out;
}

int newestSaveSlot(const std::vector<SaveSlotInfo>& slots) noexcept {
    int best = -1;
    std::uint64_t bestTime = 0;
    for (const SaveSlotInfo& info : slots) {
        if (!info.readable) {
            continue;
        }
        if (best < 0 || info.header.realTimeSeconds > bestTime) {
            best = info.slot;
            bestTime = info.header.realTimeSeconds;
        }
    }
    return best;
}

bool readSaveBytes(const std::filesystem::path& file, std::vector<std::uint8_t>& out,
                   std::string* error) {
    std::ifstream input(file, std::ios::binary);
    if (!input) {
        if (error != nullptr) {
            *error = "can't open " + file.string();
        }
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    if (input.bad()) {
        if (error != nullptr) {
            *error = "can't read " + file.string();
        }
        return false;
    }
    return true;
}

namespace {

void setError(std::string* error, std::string text) {
    if (error != nullptr) {
        *error = std::move(text);
    }
}

#if defined(_WIN32)

/// The whole buffer into a fresh file, flushed past the OS cache.
[[nodiscard]] bool writeFlushed(const std::filesystem::path& file,
                                std::span<const std::uint8_t> bytes) {
    const HANDLE handle = CreateFileW(file.wstring().c_str(), GENERIC_WRITE, 0, nullptr,
                                      CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        return false;
    }
    bool ok = true;
    std::size_t at = 0;
    while (ok && at < bytes.size()) {
        const std::size_t chunk = std::min<std::size_t>(bytes.size() - at, 1U << 20U);
        DWORD wrote = 0;
        ok = WriteFile(handle, bytes.data() + at, static_cast<DWORD>(chunk), &wrote, nullptr) != 0 &&
             wrote == chunk;
        at += wrote;
    }
    ok = ok && FlushFileBuffers(handle) != 0;
    ok = CloseHandle(handle) != 0 && ok;
    return ok;
}

[[nodiscard]] bool replaceInOneMove(const std::filesystem::path& from,
                                    const std::filesystem::path& to) {
    // An antivirus scan or the search indexer can hold the target open for a
    // moment right after it was written. A refused move changes nothing --
    // both files are as they were -- so trying again is safe: three tries,
    // fifty milliseconds apart, every refusal logged with Windows' own code.
    constexpr int kTries = 3;
    for (int attempt = 1; attempt <= kTries; ++attempt) {
        if (MoveFileExW(from.wstring().c_str(), to.wstring().c_str(),
                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0) {
            return true;
        }
        const DWORD code = GetLastError();
        std::fprintf(stderr, "granadad: moving %s over %s refused (error %lu, try %d of %d)\n",
                     from.string().c_str(), to.string().c_str(), static_cast<unsigned long>(code),
                     attempt, kTries);
        if (attempt < kTries) {
            Sleep(50);
        }
    }
    return false;
}

#else

[[nodiscard]] bool writeFlushed(const std::filesystem::path& file,
                                std::span<const std::uint8_t> bytes) {
    const int fd = ::open(file.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) {
        return false;
    }
    bool ok = true;
    std::size_t at = 0;
    while (ok && at < bytes.size()) {
        const ssize_t wrote = ::write(fd, bytes.data() + at, bytes.size() - at);
        if (wrote < 0 && errno == EINTR) {
            continue;
        }
        ok = wrote > 0;
        if (ok) {
            at += static_cast<std::size_t>(wrote);
        }
    }
    ok = ok && ::fsync(fd) == 0;
    ok = ::close(fd) == 0 && ok;
    return ok;
}

[[nodiscard]] bool replaceInOneMove(const std::filesystem::path& from,
                                    const std::filesystem::path& to) {
    if (std::rename(from.c_str(), to.c_str()) != 0) {
        return false;
    }
    // And the folder's own entry, so the rename itself survives a power cut.
    // Best effort: a filesystem that won't sync a directory still renamed.
    const std::filesystem::path parent = to.parent_path().empty() ? std::filesystem::path(".")
                                                                  : to.parent_path();
    const int dir = ::open(parent.c_str(), O_RDONLY | O_CLOEXEC);
    if (dir >= 0) {
        (void)::fsync(dir);
        (void)::close(dir);
    }
    return true;
}

#endif

}  // namespace

std::filesystem::path stagedSavePath(const std::filesystem::path& file) {
    std::filesystem::path temp = file;
    temp += ".tmp";
    return temp;
}

bool stageSaveFile(const std::filesystem::path& file, std::span<const std::uint8_t> bytes,
                   std::string* error) {
    std::error_code ec;
    const std::filesystem::path parent = file.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
    }
    const std::filesystem::path temp = stagedSavePath(file);
    // THE NEW COPY, WHOLE AND ON THE DISK, before anything touches the live
    // save. A write that fails here stops here.
    if (!writeFlushed(temp, bytes)) {
        std::filesystem::remove(temp, ec);
        setError(error, "can't write " + temp.string());
        return false;
    }
    return true;
}

bool commitStagedSave(const std::filesystem::path& file, std::string* error) {
    // THE COMMIT: one move that replaces the target or doesn't happen. The
    // live save is never removed first -- if this refuses, it's untouched.
    const std::filesystem::path temp = stagedSavePath(file);
    if (!replaceInOneMove(temp, file)) {
        setError(error, "can't move " + temp.string() + " into place");
        return false;
    }
    return true;
}

void discardStagedSave(const std::filesystem::path& file) {
    std::error_code ec;
    std::filesystem::remove(stagedSavePath(file), ec);
}

bool writeSaveAtomically(const std::filesystem::path& file, std::span<const std::uint8_t> bytes,
                         std::string* error) {
    if (!stageSaveFile(file, bytes, error)) {
        return false;
    }
    if (!commitStagedSave(file, error)) {
        discardStagedSave(file);
        return false;
    }
    return true;
}

bool replaceSaveFile(const std::filesystem::path& from, const std::filesystem::path& to,
                     std::string* error) {
    if (!replaceInOneMove(from, to)) {
        setError(error, "can't move " + from.string() + " to " + to.string());
        return false;
    }
    return true;
}

namespace {

struct CivilTime {
    std::int64_t year = 0;
    std::int64_t month = 0;
    std::int64_t day = 0;
    std::int64_t secondOfDay = 0;
};

/// Howard Hinnant's civil_from_days, in integers -- UTC, no locale.
[[nodiscard]] CivilTime civilFrom(std::uint64_t secondsSince1970) {
    const std::int64_t secs = static_cast<std::int64_t>(secondsSince1970);
    const std::int64_t days = secs / 86400;
    const std::int64_t z = days + 719468;
    const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const std::int64_t doe = z - era * 146097;
    const std::int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const std::int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const std::int64_t mp = (5 * doy + 2) / 153;
    CivilTime out;
    out.day = doy - (153 * mp + 2) / 5 + 1;
    out.month = mp < 10 ? mp + 3 : mp - 9;
    out.year = yoe + era * 400 + (out.month <= 2 ? 1 : 0);
    out.secondOfDay = secs % 86400;
    return out;
}

}  // namespace

std::uint64_t localClockSeconds(std::uint64_t secondsSince1970) {
    // LAYOUT PASS (P15+, the round-4 player): the browser shows the time on
    // the wall, not UTC. Presentation only -- the save keeps UTC, and nothing
    // here is ever read by the sim. The offset is the zone's at that instant,
    // so a save from before a clock change reads in its own season's time.
    if (secondsSince1970 == 0) {
        return 0;
    }
    const std::time_t at = static_cast<std::time_t>(secondsSince1970);
    std::tm local{};
    std::tm utc{};
#if defined(_WIN32)
    if (localtime_s(&local, &at) != 0 || gmtime_s(&utc, &at) != 0) {
        return secondsSince1970;
    }
#else
    if (localtime_r(&at, &local) == nullptr || gmtime_r(&at, &utc) == nullptr) {
        return secondsSince1970;
    }
#endif
    // mktime reads both as local; their difference is the zone's offset.
    local.tm_isdst = 0;
    utc.tm_isdst = 0;
    const std::time_t asLocal = std::mktime(&local);
    const std::time_t asUtc = std::mktime(&utc);
    if (asLocal == static_cast<std::time_t>(-1) || asUtc == static_cast<std::time_t>(-1)) {
        return secondsSince1970;
    }
    const std::int64_t offset = static_cast<std::int64_t>(asLocal - asUtc);
    const std::int64_t shifted = static_cast<std::int64_t>(secondsSince1970) + offset;
    return shifted > 0 ? static_cast<std::uint64_t>(shifted) : secondsSince1970;
}

std::string realDateWords(std::uint64_t secondsSince1970) {
    if (secondsSince1970 == 0) {
        return "--";
    }
    static constexpr const char* kMonths[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                              "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    const CivilTime t = civilFrom(secondsSince1970);
    return std::to_string(t.day) + " " + kMonths[static_cast<std::size_t>(t.month - 1)] + " " +
           std::to_string(t.year) + ", " + twoDigits(t.secondOfDay / 3600) + ":" +
           twoDigits((t.secondOfDay / 60) % 60);
}

std::string realDateLabel(std::uint64_t secondsSince1970) {
    if (secondsSince1970 == 0) {
        return "--";
    }
    // Howard Hinnant's civil_from_days, in integers.
    const std::int64_t secs = static_cast<std::int64_t>(secondsSince1970);
    const std::int64_t days = secs / 86400;
    const std::int64_t rem = secs % 86400;
    const std::int64_t z = days + 719468;
    const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const std::int64_t doe = z - era * 146097;
    const std::int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const std::int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const std::int64_t mp = (5 * doy + 2) / 153;
    const std::int64_t d = doy - (153 * mp + 2) / 5 + 1;
    const std::int64_t m = mp < 10 ? mp + 3 : mp - 9;
    const std::int64_t y = yoe + era * 400 + (m <= 2 ? 1 : 0);
    return std::to_string(y) + "-" + twoDigits(m) + "-" + twoDigits(d) + " " +
           twoDigits(rem / 3600) + ":" + twoDigits((rem / 60) % 60);
}

std::string gameTimeLabel(std::int32_t day, std::int32_t secondOfDay) {
    const std::int64_t second = secondOfDay < 0 ? 0 : secondOfDay;
    return "DAY " + std::to_string(day) + " " + twoDigits((second / 3600) % 24) + ":" +
           twoDigits((second / 60) % 60);
}

std::string slotName(int slot) {
    if (slot == kAutosaveSlot) {
        return "AUTOSAVE";
    }
    if (slot == kOlderAutosaveSlot) {
        return "OLDER AUTOSAVE";
    }
    return "SLOT " + std::to_string(slot);
}

namespace {

/// The container's refusal cut to the word a list row has room for.
[[nodiscard]] std::string shortProblem(const std::string& problem) {
    if (problem == "SAVED BY A NEWER BUILD") {
        return "NEWER BUILD";
    }
    if (problem == "SAVE IS CUT SHORT") {
        return "CUT SHORT";
    }
    if (problem == "NOT A SAVE FILE") {
        return "NOT A SAVE";
    }
    if (problem == "SAVE CAN'T BE READ") {
        return "CAN'T BE READ";
    }
    return "DAMAGED";
}

}  // namespace

std::string slotRowLabel(const SaveSlotInfo& info) {
    const std::string out = slotName(info.slot);
    if (!info.present) {
        return out + "  EMPTY";
    }
    if (!info.readable) {
        return out + "  " + shortProblem(info.problem);
    }
    std::string row = out + "  " + gameTimeLabel(info.header.day, info.header.secondOfDay);
    if (!info.header.place.empty()) {
        row += "  " + info.header.place;
    }
    return row;
}

std::string slotProblemLine(const SaveSlotInfo& info) {
    const std::string name = slotName(info.slot);
    const std::string& problem = info.problem;
    if (problem.rfind("SAVE ", 0) == 0) {
        return name + problem.substr(4);  // "SAVE IS DAMAGED" -> "AUTOSAVE IS DAMAGED"
    }
    if (problem.rfind("SAVED ", 0) == 0) {
        return name + " WAS " + problem;
    }
    if (problem == "NOT A SAVE FILE") {
        return name + " ISN'T A SAVE FILE";
    }
    return name + ": " + problem;
}

}  // namespace granadad::render
