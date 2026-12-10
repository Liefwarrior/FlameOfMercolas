#pragma once

// PHASE 15 (Lane D) -- THE OUTFALL DUNGEON (docs/design/DUNGEON-DRAFT.md).
//
// Nine rooms on two dry, lit levels baked into content/maps/baked/outfall_dungeon.trojsav
// via the Java TiledWorldImporter (`tools/scripts/gen_outfall_dungeon.py`), entered through
// `dungeon_seam_outfall` once the Drowned Hold reopens `the-outfall` and exited up through
// Merle's lift floor (`dungeon_seam_merles_floor`) after beating Merle for the Ring of Illusion.
//
// PURE INTEGER STATE. Zero bytes hashed or saved while !active(), so every surface run and
// both twin baselines stay byte-identical.

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/sim/world_hash.hpp"

namespace granadad::sim {

namespace outfall {

inline constexpr std::int32_t kLevel1Band = 9;
inline constexpr std::int32_t kLevel2Band = 8;

inline constexpr std::int32_t kEntryTileX = 47;
inline constexpr std::int32_t kEntryTileY = 42;

inline constexpr std::int32_t kStairTileX = 104;
inline constexpr std::int32_t kStairTileY = 60;

inline constexpr std::int32_t kSmugglersX = 66;
inline constexpr std::int32_t kSmugglersY = 58;

inline constexpr std::int32_t kHoldoutX = 94;
inline constexpr std::int32_t kHoldoutY = 58;

inline constexpr std::int32_t kThinFellowX = 60;
inline constexpr std::int32_t kThinFellowY = 58;

inline constexpr std::int32_t kMerleX = 46;
inline constexpr std::int32_t kMerleY = 47;

inline constexpr std::int32_t kExitTileX = 46;
inline constexpr std::int32_t kExitTileY = 44;

// Surface coordinates in docks_surface.trojsav (global = local + 32, 32, 8).
inline constexpr std::int32_t kSurfaceOutfallX = 203;
inline constexpr std::int32_t kSurfaceOutfallY = 59;
// Open harbour quay apron along Tarwalk (unobstructed piers, sunset horizon, and lantern view).
inline constexpr std::int32_t kSurfaceMerleExitX = 152;
inline constexpr std::int32_t kSurfaceMerleExitY = 59;
inline constexpr std::int32_t kSurfaceMerleExitBand = 19;

inline constexpr std::int32_t kThinFellowMaxHp = 36;
inline constexpr std::int32_t kMerleMaxHp = 30;
inline constexpr std::int32_t kReachTiles = 4;

}  // namespace outfall

struct DungeonRoomDef {
    std::int32_t id = 0;
    std::string name;
    std::int32_t x0 = 0;
    std::int32_t y0 = 0;
    std::int32_t x1 = 0;
    std::int32_t y1 = 0;
    std::int32_t band = 0;
};

struct DungeonClueDef {
    std::string id;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t band = 0;
    std::string line;
};

class OutfallDungeonRaws {
public:
    [[nodiscard]] static OutfallDungeonRaws load(const std::filesystem::path& contentDir);
    [[nodiscard]] static OutfallDungeonRaws fromJson(std::string_view json);

    [[nodiscard]] bool loaded() const noexcept { return !rooms_.empty(); }
    [[nodiscard]] const std::string& entryLine() const noexcept { return entryLine_; }
    [[nodiscard]] const std::string& smugglersLine() const noexcept { return smugglersLine_; }
    [[nodiscard]] const std::string& holdoutLine() const noexcept { return holdoutLine_; }
    [[nodiscard]] const std::string& thinFellowOpen() const noexcept { return thinFellowOpen_; }
    [[nodiscard]] const std::string& thinFellowEscape() const noexcept { return thinFellowEscape_; }
    [[nodiscard]] const std::string& tamSkinLine() const noexcept { return tamSkinLine_; }
    [[nodiscard]] const std::string& merleOpen() const noexcept { return merleOpen_; }
    [[nodiscard]] const std::string& merleDefeated() const noexcept { return merleDefeated_; }
    [[nodiscard]] const std::string& exitLockedLine() const noexcept { return exitLockedLine_; }
    [[nodiscard]] const std::string& exitLine() const noexcept { return exitLine_; }
    [[nodiscard]] const std::vector<DungeonRoomDef>& rooms() const noexcept { return rooms_; }
    [[nodiscard]] const std::vector<DungeonClueDef>& clues() const noexcept { return clues_; }

private:
    std::string entryLine_;
    std::string smugglersLine_;
    std::string holdoutLine_;
    std::string thinFellowOpen_;
    std::string thinFellowEscape_;
    std::string tamSkinLine_;
    std::string merleOpen_;
    std::string merleDefeated_;
    std::string exitLockedLine_;
    std::string exitLine_;
    std::vector<DungeonRoomDef> rooms_;
    std::vector<DungeonClueDef> clues_;
};

[[nodiscard]] std::filesystem::path outfallDungeonRawsPath(const std::filesystem::path& contentDir);

enum class DungeonBossState : std::uint8_t {
    Waiting = 0,
    Fighting = 1,
    Settled = 2,
};

struct DungeonActionResult {
    bool handled = false;
    std::string line;
    std::string grantItemId;
    bool closedCase = false;
    bool exitedDungeon = false;
};

class OutfallDungeon {
public:
    void bind(const OutfallDungeonRaws& raws) noexcept { raws_ = &raws; }

    /// Enters through the cut grate; returns the ruled entry line.
    [[nodiscard]] std::string enter();
    /// Updates visited-room mask for (x, y, band) and returns room name (empty if outside).
    [[nodiscard]] std::string_view visit(std::int32_t x, std::int32_t y, std::int32_t band) noexcept;
    [[nodiscard]] std::string_view roomNameAt(std::int32_t x, std::int32_t y,
                                              std::int32_t band) const noexcept;

    /// Examine nearby clue (d1..d6) or Tam Sedge's shed skin after the Thin Fellow escapes.
    [[nodiscard]] DungeonActionResult examineAt(std::int32_t x, std::int32_t y, std::int32_t band);
    /// Interact with smugglers, holdout, Thin Fellow, Merle, or Merle's lift-floor exit.
    [[nodiscard]] DungeonActionResult interactAt(std::int32_t x, std::int32_t y, std::int32_t band);
    /// Strike the Thin Fellow or Merle when within melee/spell reach.
    [[nodiscard]] DungeonActionResult strikeAt(std::int32_t x, std::int32_t y, std::int32_t band,
                                               std::int32_t damage);

    [[nodiscard]] bool entered() const noexcept { return entered_; }
    [[nodiscard]] std::uint32_t roomsSeenMask() const noexcept { return roomsSeenMask_; }
    [[nodiscard]] std::uint32_t cluesReadMask() const noexcept { return cluesReadMask_; }
    [[nodiscard]] DungeonBossState thinFellowState() const noexcept { return thinFellow_; }
    [[nodiscard]] std::int32_t thinFellowHp() const noexcept { return thinFellowHp_; }
    [[nodiscard]] DungeonBossState merleState() const noexcept { return merle_; }
    [[nodiscard]] std::int32_t merleHp() const noexcept { return merleHp_; }
    [[nodiscard]] bool sleeveKnifeDropped() const noexcept { return sleeveKnifeDropped_; }
    [[nodiscard]] bool ringDropped() const noexcept { return ringDropped_; }
    [[nodiscard]] bool exitedThroughMerle() const noexcept { return exitedThroughMerle_; }
    [[nodiscard]] bool active() const noexcept;

    void hashInto(HashSink& sink) const;
    void encodeSave(std::vector<std::uint8_t>& out) const;
    [[nodiscard]] bool decodeSave(std::span<const std::uint8_t> in);

private:
    const OutfallDungeonRaws* raws_ = nullptr;
    bool entered_ = false;
    std::uint32_t roomsSeenMask_ = 0;
    std::uint32_t cluesReadMask_ = 0;
    bool smugglersSpoken_ = false;
    bool holdoutSpoken_ = false;
    DungeonBossState thinFellow_ = DungeonBossState::Waiting;
    std::int32_t thinFellowHp_ = outfall::kThinFellowMaxHp;
    DungeonBossState merle_ = DungeonBossState::Waiting;
    std::int32_t merleHp_ = outfall::kMerleMaxHp;
    bool sleeveKnifeDropped_ = false;
    bool ringDropped_ = false;
    bool exitedThroughMerle_ = false;
};

}  // namespace granadad::sim
