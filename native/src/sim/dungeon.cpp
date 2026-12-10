// PHASE 15 (Lane D) -- the nine-room Outfall Dungeon state and codec.

#include "granadad/sim/dungeon.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

#include "granadad/sim/save_bytes.hpp"

namespace granadad::sim {

using namespace savebytes;

namespace {

constexpr std::uint8_t kDungeonVersion = 1;
constexpr std::uint32_t kDungeonHashMarker = 0x4F443135U;  // "OD15"

[[nodiscard]] std::string stringOr(const nlohmann::json& node, const char* key) {
    const auto found = node.find(key);
    if (found == node.end() || !found->is_string()) {
        return {};
    }
    return found->get<std::string>();
}

[[nodiscard]] std::int32_t intOr(const nlohmann::json& node, const char* key,
                                 std::int32_t fallback = 0) {
    const auto found = node.find(key);
    if (found == node.end() || !found->is_number_integer()) {
        return fallback;
    }
    return found->get<std::int32_t>();
}

[[nodiscard]] bool inReach(std::int32_t ax, std::int32_t ay, std::int32_t ab, std::int32_t bx,
                           std::int32_t by, std::int32_t bb, std::int32_t radius) noexcept {
    if (ab != bb) {
        return false;
    }
    const std::int32_t dx = ax >= bx ? ax - bx : bx - ax;
    const std::int32_t dy = ay >= by ? ay - by : by - ay;
    return std::max(dx, dy) <= radius;
}

}  // namespace

std::filesystem::path outfallDungeonRawsPath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "quests" / "dungeon_outfall.json";
}

OutfallDungeonRaws OutfallDungeonRaws::load(const std::filesystem::path& contentDir) {
    std::ifstream file(outfallDungeonRawsPath(contentDir), std::ios::binary);
    if (!file) {
        return OutfallDungeonRaws{};
    }
    std::ostringstream ss;
    ss << file.rdbuf();
    return fromJson(ss.str());
}

OutfallDungeonRaws OutfallDungeonRaws::fromJson(std::string_view json) {
    OutfallDungeonRaws out;
    const nlohmann::json doc = nlohmann::json::parse(json, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        return out;
    }
    out.entryLine_ = stringOr(doc, "entryLine");
    out.smugglersLine_ = stringOr(doc, "smugglersLine");
    out.holdoutLine_ = stringOr(doc, "holdoutLine");
    out.thinFellowOpen_ = stringOr(doc, "thinFellowOpen");
    out.thinFellowEscape_ = stringOr(doc, "thinFellowEscape");
    out.tamSkinLine_ = stringOr(doc, "tamSkinLine");
    out.merleOpen_ = stringOr(doc, "merleOpen");
    out.merleDefeated_ = stringOr(doc, "merleDefeated");
    out.exitLockedLine_ = stringOr(doc, "exitLockedLine");
    out.exitLine_ = stringOr(doc, "exitLine");
    if (const auto rooms = doc.find("rooms"); rooms != doc.end() && rooms->is_array()) {
        for (const nlohmann::json& node : *rooms) {
            if (!node.is_object()) {
                continue;
            }
            DungeonRoomDef r;
            r.id = intOr(node, "id");
            r.name = stringOr(node, "name");
            r.x0 = intOr(node, "x0");
            r.y0 = intOr(node, "y0");
            r.x1 = intOr(node, "x1");
            r.y1 = intOr(node, "y1");
            r.band = intOr(node, "band");
            if (r.id >= 1 && r.id <= 9 && !r.name.empty()) {
                out.rooms_.push_back(std::move(r));
            }
        }
    }
    if (const auto clues = doc.find("clues"); clues != doc.end() && clues->is_array()) {
        for (const nlohmann::json& node : *clues) {
            if (!node.is_object()) {
                continue;
            }
            DungeonClueDef c;
            c.id = stringOr(node, "id");
            c.x = intOr(node, "x");
            c.y = intOr(node, "y");
            c.band = intOr(node, "band");
            c.line = stringOr(node, "line");
            if (!c.id.empty() && !c.line.empty()) {
                out.clues_.push_back(std::move(c));
            }
        }
    }
    return out;
}

std::string OutfallDungeon::enter() {
    entered_ = true;
    roomsSeenMask_ |= 1U;
    if (raws_ != nullptr && !raws_->entryLine().empty()) {
        return raws_->entryLine();
    }
    return "THE BARS ARE SAWN THROUGH AND SET BACK IN RUST-PASTE. NOT A GRATE. A DOOR.";
}

std::string_view OutfallDungeon::roomNameAt(std::int32_t x, std::int32_t y,
                                            std::int32_t band) const noexcept {
    if (raws_ == nullptr) {
        return {};
    }
    for (const DungeonRoomDef& r : raws_->rooms()) {
        if (band == r.band && x >= r.x0 && x <= r.x1 && y >= r.y0 && y <= r.y1) {
            return r.name;
        }
    }
    return {};
}

std::string_view OutfallDungeon::visit(std::int32_t x, std::int32_t y, std::int32_t band) noexcept {
    if (raws_ == nullptr) {
        return {};
    }
    for (const DungeonRoomDef& r : raws_->rooms()) {
        if (band == r.band && x >= r.x0 && x <= r.x1 && y >= r.y0 && y <= r.y1) {
            if (r.id >= 1 && r.id <= 9) {
                roomsSeenMask_ |= (1U << static_cast<std::uint32_t>(r.id - 1));
            }
            return r.name;
        }
    }
    return {};
}

DungeonActionResult OutfallDungeon::examineAt(std::int32_t x, std::int32_t y, std::int32_t band) {
    DungeonActionResult out;
    if (raws_ == nullptr) {
        return out;
    }
    // After the Thin Fellow sheds its skin in the Parlour, looking there reads Tam Sedge's skin.
    if (thinFellow_ == DungeonBossState::Settled &&
        inReach(x, y, band, outfall::kThinFellowX, outfall::kThinFellowY, outfall::kLevel2Band,
                outfall::kReachTiles)) {
        out.handled = true;
        out.line = raws_->tamSkinLine();
        return out;
    }
    for (std::size_t i = 0; i < raws_->clues().size(); ++i) {
        const DungeonClueDef& c = raws_->clues()[i];
        if (inReach(x, y, band, c.x, c.y, c.band, outfall::kReachTiles)) {
            cluesReadMask_ |= (1U << static_cast<std::uint32_t>(i));
            out.handled = true;
            out.line = c.line;
            return out;
        }
    }
    return out;
}

DungeonActionResult OutfallDungeon::interactAt(std::int32_t x, std::int32_t y, std::int32_t band) {
    DungeonActionResult out;
    if (raws_ == nullptr) {
        return out;
    }
    // Room 3: Smugglers in the Cut.
    if (inReach(x, y, band, outfall::kSmugglersX, outfall::kSmugglersY, outfall::kLevel1Band,
                outfall::kReachTiles)) {
        smugglersSpoken_ = true;
        out.handled = true;
        out.line = raws_->smugglersLine();
        return out;
    }
    // Room 5: Holdout crewman surrenders to the Flame and talks.
    if (inReach(x, y, band, outfall::kHoldoutX, outfall::kHoldoutY, outfall::kLevel1Band,
                outfall::kReachTiles)) {
        holdoutSpoken_ = true;
        out.handled = true;
        out.line = raws_->holdoutLine();
        return out;
    }
    // Room 8: The Thin Fellow talks first, then the fight is on.
    if (thinFellow_ != DungeonBossState::Settled &&
        inReach(x, y, band, outfall::kThinFellowX, outfall::kThinFellowY, outfall::kLevel2Band,
                outfall::kReachTiles)) {
        thinFellow_ = DungeonBossState::Fighting;
        out.handled = true;
        out.line = raws_->thinFellowOpen();
        return out;
    }
    // Room 9: Merle's lift-floor exit (locked until Merle is beaten).
    if (inReach(x, y, band, outfall::kExitTileX, outfall::kExitTileY, outfall::kLevel2Band, 2)) {
        out.handled = true;
        if (merle_ != DungeonBossState::Settled) {
            merle_ = DungeonBossState::Fighting;
            out.line = raws_->exitLockedLine();
            return out;
        }
        exitedThroughMerle_ = true;
        out.exitedDungeon = true;
        out.line = raws_->exitLine();
        return out;
    }
    // Room 9: Merle confronts the MC at his floor.
    if (merle_ != DungeonBossState::Settled &&
        inReach(x, y, band, outfall::kMerleX, outfall::kMerleY, outfall::kLevel2Band,
                outfall::kReachTiles)) {
        merle_ = DungeonBossState::Fighting;
        out.handled = true;
        out.line = raws_->merleOpen();
        return out;
    }
    return out;
}

DungeonActionResult OutfallDungeon::strikeAt(std::int32_t x, std::int32_t y, std::int32_t band,
                                             std::int32_t damage) {
    DungeonActionResult out;
    if (raws_ == nullptr || damage <= 0) {
        return out;
    }
    // Room 8: Fighting the Thin Fellow -> Flame marks it, it sheds Tam Sedge's skin,
    // escapes south through the gap, drops sleeve_knife, closes the case.
    if (thinFellow_ != DungeonBossState::Settled &&
        inReach(x, y, band, outfall::kThinFellowX, outfall::kThinFellowY, outfall::kLevel2Band,
                outfall::kReachTiles)) {
        thinFellow_ = DungeonBossState::Fighting;
        thinFellowHp_ = std::max(0, thinFellowHp_ - damage);
        out.handled = true;
        if (thinFellowHp_ <= 0) {
            thinFellow_ = DungeonBossState::Settled;
            sleeveKnifeDropped_ = true;
            out.grantItemId = "sleeve_knife";
            out.closedCase = true;
            out.line = raws_->thinFellowEscape();
        } else {
            out.line = "YOU CATCH THE THIN FELLOW FOR " + std::to_string(damage) + ".";
        }
        return out;
    }
    // Room 9: Fighting Merle -> drops the Ring of Illusion and frees the lift-floor exit.
    if (merle_ != DungeonBossState::Settled &&
        inReach(x, y, band, outfall::kMerleX, outfall::kMerleY, outfall::kLevel2Band,
                outfall::kReachTiles)) {
        merle_ = DungeonBossState::Fighting;
        merleHp_ = std::max(0, merleHp_ - damage);
        out.handled = true;
        if (merleHp_ <= 0) {
            merle_ = DungeonBossState::Settled;
            ringDropped_ = true;
            out.grantItemId = "ring_of_illusion";
            out.line = raws_->merleDefeated();
        } else {
            out.line = "YOU CATCH MERLE FOR " + std::to_string(damage) + ".";
        }
        return out;
    }
    return out;
}

bool OutfallDungeon::active() const noexcept {
    return entered_ || roomsSeenMask_ != 0 || cluesReadMask_ != 0 || smugglersSpoken_ ||
           holdoutSpoken_ || thinFellow_ != DungeonBossState::Waiting ||
           thinFellowHp_ != outfall::kThinFellowMaxHp || merle_ != DungeonBossState::Waiting ||
           merleHp_ != outfall::kMerleMaxHp || sleeveKnifeDropped_ || ringDropped_ ||
           exitedThroughMerle_;
}

void OutfallDungeon::hashInto(HashSink& sink) const {
    if (!active()) {
        return;
    }
    sink.put_int(kDungeonHashMarker);
    sink.put_byte(entered_ ? 1U : 0U);
    sink.put_int(roomsSeenMask_);
    sink.put_int(cluesReadMask_);
    sink.put_byte(smugglersSpoken_ ? 1U : 0U);
    sink.put_byte(holdoutSpoken_ ? 1U : 0U);
    sink.put_byte(static_cast<std::uint32_t>(thinFellow_));
    sink.put_int(static_cast<std::uint32_t>(thinFellowHp_));
    sink.put_byte(static_cast<std::uint32_t>(merle_));
    sink.put_int(static_cast<std::uint32_t>(merleHp_));
    sink.put_byte(sleeveKnifeDropped_ ? 1U : 0U);
    sink.put_byte(ringDropped_ ? 1U : 0U);
    sink.put_byte(exitedThroughMerle_ ? 1U : 0U);
}

void OutfallDungeon::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'O', 'D', kDungeonVersion);
    putBool(out, entered_);
    putU32(out, roomsSeenMask_);
    putU32(out, cluesReadMask_);
    putBool(out, smugglersSpoken_);
    putBool(out, holdoutSpoken_);
    putU8(out, static_cast<std::uint32_t>(thinFellow_));
    putI32(out, thinFellowHp_);
    putU8(out, static_cast<std::uint32_t>(merle_));
    putI32(out, merleHp_);
    putBool(out, sleeveKnifeDropped_);
    putBool(out, ringDropped_);
    putBool(out, exitedThroughMerle_);
}

bool OutfallDungeon::decodeSave(std::span<const std::uint8_t> in) {
    Reader r(in);
    if (!r.head('O', 'D', kDungeonVersion)) {
        return false;
    }
    const bool entered = r.boolean();
    const std::uint32_t rooms = r.u32();
    const std::uint32_t clues = r.u32();
    const bool smugglers = r.boolean();
    const bool holdout = r.boolean();
    const std::uint8_t tfState = r.u8();
    const std::int32_t tfHp = r.i32();
    const std::uint8_t merleState = r.u8();
    const std::int32_t merleHp = r.i32();
    const bool knife = r.boolean();
    const bool ring = r.boolean();
    const bool exited = r.boolean();
    if (!r.done() || tfState > 2U || merleState > 2U || tfHp < 0 ||
        tfHp > outfall::kThinFellowMaxHp || merleHp < 0 || merleHp > outfall::kMerleMaxHp) {
        return false;
    }
    entered_ = entered;
    roomsSeenMask_ = rooms;
    cluesReadMask_ = clues;
    smugglersSpoken_ = smugglers;
    holdoutSpoken_ = holdout;
    thinFellow_ = static_cast<DungeonBossState>(tfState);
    thinFellowHp_ = tfHp;
    merle_ = static_cast<DungeonBossState>(merleState);
    merleHp_ = merleHp;
    sleeveKnifeDropped_ = knife;
    ringDropped_ = ring;
    exitedThroughMerle_ = exited;
    return true;
}

}  // namespace granadad::sim
