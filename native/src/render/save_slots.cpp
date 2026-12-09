// The save folder. See save_slots.hpp.

#include "granadad/render/save_slots.hpp"

#include <fstream>
#include <iterator>
#include <system_error>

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

std::filesystem::path defaultSaveDir() { return std::filesystem::path("saves"); }

std::filesystem::path saveSlotPath(const std::filesystem::path& dir, int slot) {
    if (slot == kAutosaveSlot) {
        return dir / "autosave.granasav";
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
    return info;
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

bool writeSaveAtomically(const std::filesystem::path& file, std::span<const std::uint8_t> bytes,
                         std::string* error) {
    std::error_code ec;
    const std::filesystem::path parent = file.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, ec);
    }
    std::filesystem::path temp = file;
    temp += ".tmp";
    {
        std::ofstream output(temp, std::ios::binary | std::ios::trunc);
        if (!output) {
            if (error != nullptr) {
                *error = "can't write " + temp.string();
            }
            return false;
        }
        output.write(reinterpret_cast<const char*>(bytes.data()),
                     static_cast<std::streamsize>(bytes.size()));
        output.flush();
        if (!output) {
            output.close();
            std::filesystem::remove(temp, ec);
            if (error != nullptr) {
                *error = "can't write " + temp.string();
            }
            return false;
        }
    }
    // The rename is the commit. Most libraries replace the target in one
    // move; an older mingw one refuses when the target exists, so on a
    // refusal the old file goes first and the rename is tried once more.
    // The window between the two is a missing save, never a torn one -- the
    // full new copy is sitting in .tmp the whole time.
    std::filesystem::rename(temp, file, ec);
    if (ec) {
        std::error_code removed;
        std::filesystem::remove(file, removed);
        ec.clear();
        std::filesystem::rename(temp, file, ec);
    }
    if (ec) {
        if (error != nullptr) {
            *error = "can't move " + temp.string() + " into place";
        }
        return false;
    }
    return true;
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
    return "SLOT " + std::to_string(slot);
}

std::string slotRowLabel(const SaveSlotInfo& info) {
    std::string out = slotName(info.slot);
    if (!info.present) {
        return out + "  EMPTY";
    }
    if (!info.readable) {
        return out + "  " + info.problem;
    }
    out += "  " + gameTimeLabel(info.header.day, info.header.secondOfDay);
    if (!info.header.place.empty()) {
        out += "  " + info.header.place;
    }
    out += "  " + realDateLabel(info.header.realTimeSeconds);
    return out;
}

}  // namespace granadad::render
