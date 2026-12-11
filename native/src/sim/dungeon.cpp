// PHASE 15 (Lane D) -- the nine-room Outfall Dungeon state and codec.

#include "granadad/sim/dungeon.hpp"

#include "granadad/sim/difficulty.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

#include "granadad/sim/save_bytes.hpp"

namespace granadad::sim {

using namespace savebytes;

namespace {

constexpr std::uint8_t kDungeonVersion = 5;  // P15+ FEEL: + the answer's open window
// Version 4 (the stagger and rally clocks, no open window) still loads: nobody
// open.
constexpr std::uint8_t kDungeonVersionNoOpen = 4;  // G3: + the stagger and rally clocks
// Version 3 (the roster and the ember, no clocks) still loads: nobody reeling,
// nobody coming.
constexpr std::uint8_t kDungeonVersionNoClocks = 3;  // F2: the fight roster, then Gabri's ember
// Version 2 (the roster, no ember) still loads: the ember's held if the Thin
// Fellow's still down there, spent if he's gone.
constexpr std::uint8_t kDungeonVersionNoEmber = 2;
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

/// R3-PLAY (D5): the talk is over and the fight is on. Up, and his beat to
/// turn and draw before the first step or swing -- the same beat a knife
/// who's just seen you takes.
void wakeForDuel(DungeonFoe& foe, std::int32_t dial) noexcept {
    if (foe.down || foe.awake) {
        return;
    }
    foe.awake = true;
    foe.rallyIn = 0;
    foe.swingIn = std::max(foe.swingIn, foeWindUpSteps(dial));
    foe.stepIn = std::max(foe.stepIn, outfall::kFoeNoticeSteps);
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
    out.exitUnfinishedLine_ = stringOr(doc, "exitUnfinishedLine");
    out.grateSealedLine_ = stringOr(doc, "grateSealedLine");
    out.grateUpLine_ = stringOr(doc, "grateUpLine");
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
    std::string line = raws_ != nullptr && !raws_->entryLine().empty()
                           ? raws_->entryLine()
                           : std::string(
                                 "THE BARS ARE SAWN THROUGH AND SET BACK IN RUST-PASTE. NOT A "
                                 "GRATE. A DOOR.");
    // G1: the owner's ruled line, ALONE -- it's the first thing read down
    // here and it has to land at full size. Gabri's beat is its own moment
    // (handOverEmber, said after it).
    return line;
}

bool OutfallDungeon::handOverEmber() noexcept {
    // F2: nobody goes under without Gabri's ember. The first time down it's
    // put in your hand at the bars; it can't be missed and it isn't handed
    // twice (a save or the hop back down carries it as it is).
    if (emberHeld_ || emberSpent_) {
        return false;
    }
    emberHeld_ = true;
    return true;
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

DungeonSpotAt OutfallDungeon::examineSpotAt(std::int32_t x, std::int32_t y,
                                            std::int32_t band) const noexcept {
    DungeonSpotAt at;
    if (raws_ == nullptr) {
        return at;
    }
    // After the Thin Fellow sheds its skin in the Parlour, looking there reads Tam Sedge's skin.
    if (thinFellow_ == DungeonBossState::Settled &&
        inReach(x, y, band, outfall::kThinFellowX, outfall::kThinFellowY, outfall::kLevel2Band,
                outfall::kReachTiles)) {
        at.spot = DungeonSpot::TamSkin;
        return at;
    }
    for (std::size_t i = 0; i < raws_->clues().size(); ++i) {
        const DungeonClueDef& c = raws_->clues()[i];
        if (inReach(x, y, band, c.x, c.y, c.band, outfall::kReachTiles)) {
            at.spot = DungeonSpot::Clue;
            at.clue = static_cast<std::int32_t>(i);
            return at;
        }
    }
    return at;
}

DungeonActionResult OutfallDungeon::examineAt(std::int32_t x, std::int32_t y, std::int32_t band) {
    DungeonActionResult out;
    const DungeonSpotAt at = examineSpotAt(x, y, band);
    if (at.spot == DungeonSpot::TamSkin) {
        out.handled = true;
        out.line = raws_->tamSkinLine();
    } else if (at.spot == DungeonSpot::Clue) {
        const auto i = static_cast<std::size_t>(at.clue);
        cluesReadMask_ |= (1U << static_cast<std::uint32_t>(i));
        out.handled = true;
        out.line = raws_->clues()[i].line;
    }
    return out;
}

DungeonSpotAt OutfallDungeon::interactSpotAt(std::int32_t x, std::int32_t y,
                                             std::int32_t band) const noexcept {
    DungeonSpotAt at;
    if (raws_ == nullptr) {
        return at;
    }
    // Room 3: Smugglers in the Cut. Room 5: the holdout crewman.
    if (inReach(x, y, band, outfall::kSmugglersX, outfall::kSmugglersY, outfall::kLevel1Band,
                outfall::kReachTiles)) {
        at.spot = DungeonSpot::Smugglers;
    } else if (inReach(x, y, band, outfall::kHoldoutX, outfall::kHoldoutY,
                       outfall::kLevel1Band, outfall::kReachTiles)) {
        at.spot = DungeonSpot::Holdout;
    } else if (thinFellow_ == DungeonBossState::Waiting &&
               inReach(x, y, band, outfall::kThinFellowX, outfall::kThinFellowY,
                       outfall::kLevel2Band, outfall::kReachTiles)) {
        // Room 8: he talks first, then the fight is on -- only while he waits.
        at.spot = DungeonSpot::ThinFellow;
    } else if (inReach(x, y, band, outfall::kExitTileX, outfall::kExitTileY,
                       outfall::kLevel2Band, 2)) {
        at.spot = DungeonSpot::LiftFloor;
    } else if (merle_ == DungeonBossState::Waiting &&
               inReach(x, y, band, outfall::kMerleX, outfall::kMerleY, outfall::kLevel2Band,
                       outfall::kReachTiles)) {
        at.spot = DungeonSpot::Merle;
    }
    return at;
}

DungeonActionResult OutfallDungeon::interactAt(std::int32_t x, std::int32_t y, std::int32_t band) {
    DungeonActionResult out;
    switch (interactSpotAt(x, y, band).spot) {
        case DungeonSpot::Smugglers:
            smugglersSpoken_ = true;
            out.handled = true;
            out.line = raws_->smugglersLine();
            return out;
        case DungeonSpot::Holdout:
            // Room 5: Holdout crewman surrenders to the Flame and talks.
            holdoutSpoken_ = true;
            out.handled = true;
            out.line = raws_->holdoutLine();
            return out;
        case DungeonSpot::ThinFellow:
            // R3-PLAY (D5): ONCE. CONFRONT used to be answered on every press
            // while the fight was on -- his opening line again, and nothing
            // else -- and a confront he couldn't see you from (round the
            // table) never woke him. Now the line is said the once, and it
            // starts the fight: he's up, and takes his beat to draw before he
            // comes. Mid-fight the key is the ember's (Session::openEmber) or
            // nothing.
            thinFellow_ = DungeonBossState::Fighting;
            wakeForDuel(foes_[outfall::kThinFellowFoe], difficulty_);
            out.handled = true;
            out.line = raws_->thinFellowOpen();
            return out;
        case DungeonSpot::LiftFloor:
            // Room 9: Merle's lift-floor exit. Locked until the Thin Fellow has
            // had Gabri's ember in his face and got away (the case closes in
            // the Parlour, not here), and until Merle is beaten.
            out.handled = true;
            if (!emberSpent_) {
                out.line = raws_->exitUnfinishedLine();
                return out;
            }
            if (merle_ != DungeonBossState::Settled) {
                merle_ = DungeonBossState::Fighting;
                out.line = raws_->exitLockedLine();
                return out;
            }
            exitedThroughMerle_ = true;
            out.exitedDungeon = true;
            out.line = raws_->exitLine();
            return out;
        case DungeonSpot::Merle:
            // Room 9: Merle confronts the MC at his floor -- once, and it
            // starts it (R3-PLAY, the Thin Fellow's rule above).
            merle_ = DungeonBossState::Fighting;
            wakeForDuel(foes_[outfall::kMerleFoe], difficulty_);
            out.handled = true;
            out.line = raws_->merleOpen();
            return out;
        case DungeonSpot::None:
        case DungeonSpot::TamSkin:
        case DungeonSpot::Clue:
            break;
    }
    return out;
}

// --- F2: the fight ----------------------------------------------------------
//
// THE BOSSES WERE HP COUNTERS: a strike anywhere within four tiles, facing a
// wall, came off their total and neither ever hit back. Now everybody down
// here who means the MC harm is a body on a tile that wakes, closes, faces
// him and swings on its own clock, and takes the player's real blow only when
// it's on his look-ray at his grip's reach.

namespace {

constexpr std::uint64_t kFoeRollSalt = 0x4F44463253574E47ULL;  // "ODF2SWNG"

[[nodiscard]] DungeonFoe makeFoe(DungeonFoeKind kind, std::string name, std::int32_t x,
                                 std::int32_t y, std::int32_t band, Angle facing,
                                 std::int32_t hp, Weapon weapon, Intent intent) {
    DungeonFoe foe;
    foe.kind = kind;
    foe.name = std::move(name);
    foe.postX = x;
    foe.postY = y;
    foe.band = band;
    foe.x = x;
    foe.y = y;
    foe.facing = facing;
    foe.hp = hp;
    foe.hpMax = hp;
    foe.weapon = weapon;
    foe.intent = intent;
    return foe;
}

[[nodiscard]] std::int32_t chebyshevTiles(std::int32_t ax, std::int32_t ay, std::int32_t bx,
                                          std::int32_t by) noexcept {
    const std::int32_t dx = ax >= bx ? ax - bx : bx - ax;
    const std::int32_t dy = ay >= by ? ay - by : by - ay;
    return std::max(dx, dy);
}

[[nodiscard]] std::int32_t signOf(std::int32_t v) noexcept { return v > 0 ? 1 : (v < 0 ? -1 : 0); }

/// The eight-way facing toward a whole-tile delta -- the compass angle.hpp
/// fixes (0 north, -Y), the eighth of a turn the body is ever drawn at.
[[nodiscard]] Angle facingToward(std::int32_t dx, std::int32_t dy, Angle keep) noexcept {
    if (dx == 0 && dy == 0) {
        return keep;
    }
    const std::int32_t sx = signOf(dx);
    const std::int32_t sy = signOf(dy);
    // Octant index clockwise from north.
    static constexpr std::int32_t kOctant[3][3] = {
        // sy = -1      0      +1   (rows: sx -1, 0, +1)
        {7, 6, 5},
        {0, 0, 4},
        {1, 2, 3},
    };
    return static_cast<Angle>(kOctant[sx + 1][sy + 1] * (kTurnFull / 8));
}

/// R3-PLAY (D5): one step of the shortest way, inside the leash's box, to a
/// tile next to the MC (chasing) or onto his post (walking home). Eight-way,
/// never cutting a corner (both sides of a diagonal enterable), never onto
/// another body or the MC's own tile, never off his band. Breadth-first over
/// a fixed 17 x 17 box on the stack -- no allocation, ties broken by the
/// fixed neighbour order, so it's the same step every run. False when he's
/// already there or there's no way.
[[nodiscard]] bool pathStepToward(const TileQuery& tiles, const std::vector<DungeonFoe>& foes,
                                  std::size_t self, bool chasing, std::int32_t goalX,
                                  std::int32_t goalY, bool sameBand, std::int32_t px,
                                  std::int32_t py, std::int32_t& outX,
                                  std::int32_t& outY) noexcept {
    constexpr std::int32_t kSide = 2 * outfall::kLeashTiles + 1;
    constexpr std::int32_t kCells = kSide * kSide;
    const DungeonFoe& f = foes[self];
    const std::int32_t ox = f.postX - outfall::kLeashTiles;
    const std::int32_t oy = f.postY - outfall::kLeashTiles;
    const auto inBox = [&](std::int32_t x, std::int32_t y) {
        return x >= ox && y >= oy && x < ox + kSide && y < oy + kSide;
    };
    const auto at = [&](std::int32_t x, std::int32_t y) { return (y - oy) * kSide + (x - ox); };
    const auto isGoal = [&](std::int32_t x, std::int32_t y) {
        return chasing ? chebyshevTiles(x, y, goalX, goalY) == 1 : (x == goalX && y == goalY);
    };
    const auto blocked = [&](std::int32_t x, std::int32_t y) {
        if (!inBox(x, y) || (sameBand && x == px && y == py)) {
            return true;
        }
        for (std::size_t j = 0; j < foes.size(); ++j) {
            if (j != self && !foes[j].down && foes[j].band == f.band && foes[j].x == x &&
                foes[j].y == y) {
                return true;
            }
        }
        return false;
    };
    if (!inBox(f.x, f.y) || isGoal(f.x, f.y)) {
        return false;
    }
    std::array<std::int16_t, kCells> from{};
    from.fill(-1);
    std::array<std::int16_t, kCells> queue{};
    std::int32_t head = 0;
    std::int32_t tail = 0;
    const std::int32_t start = at(f.x, f.y);
    from[static_cast<std::size_t>(start)] = static_cast<std::int16_t>(start);
    queue[static_cast<std::size_t>(tail++)] = static_cast<std::int16_t>(start);
    static constexpr std::int32_t kDirs[8][2] = {{0, -1}, {1, 0},  {0, 1},  {-1, 0},
                                                 {1, -1}, {1, 1}, {-1, 1}, {-1, -1}};
    std::int32_t found = -1;
    while (head < tail && found < 0) {
        const std::int32_t cell = queue[static_cast<std::size_t>(head++)];
        const std::int32_t cx = ox + cell % kSide;
        const std::int32_t cy = oy + cell / kSide;
        for (const auto& d : kDirs) {
            const std::int32_t nx = cx + d[0];
            const std::int32_t ny = cy + d[1];
            if (blocked(nx, ny) || from[static_cast<std::size_t>(at(nx, ny))] >= 0) {
                continue;
            }
            if (tiles.stepBand(cx, cy, f.band, nx, ny) != f.band) {
                continue;
            }
            if (d[0] != 0 && d[1] != 0 &&
                (tiles.stepBand(cx, cy, f.band, cx + d[0], cy) != f.band ||
                 tiles.stepBand(cx, cy, f.band, cx, cy + d[1]) != f.band)) {
                continue;  // no cutting the table's corner
            }
            const std::int32_t next = at(nx, ny);
            from[static_cast<std::size_t>(next)] = static_cast<std::int16_t>(cell);
            if (isGoal(nx, ny)) {
                found = next;
                break;
            }
            queue[static_cast<std::size_t>(tail++)] = static_cast<std::int16_t>(next);
        }
    }
    if (found < 0) {
        return false;
    }
    // Walk the parents back to the cell one step out of his own.
    std::int32_t step = found;
    while (from[static_cast<std::size_t>(step)] != start) {
        step = from[static_cast<std::size_t>(step)];
    }
    outX = ox + step % kSide;
    outY = oy + step / kSide;
    return true;
}

}  // namespace

std::vector<DungeonFoe> OutfallDungeon::castFoes() {
    using outfall::kLevel1Band;
    using outfall::kLevel2Band;
    std::vector<DungeonFoe> out;
    // The two the case is about. Both talk first (interactAt) and only then
    // fight; a blow thrown at either before that starts it all the same.
    out.push_back(makeFoe(DungeonFoeKind::ThinFellow, "THE THIN FELLOW", outfall::kThinFellowX,
                          outfall::kThinFellowY, kLevel2Band, kFacingEast,
                          outfall::kThinFellowMaxHp, Weapon::Edged, Intent::Kill));
    out.push_back(makeFoe(DungeonFoeKind::Merle, "MERLE", outfall::kMerleX, outfall::kMerleY,
                          kLevel2Band, kFacingSouth, outfall::kMerleMaxHp, Weapon::Blunt,
                          Intent::Harm));
    // The Old Stone: the agent's people. One scar, two. None has five.
    // G3: POSTED IN THE FAR HALF, NOT AT THE STAIR'S FOOT. They used to stand
    // three to six tiles from the last tread, all of them waking the moment
    // you landed. Now one keeps the west door, eight tiles off, watching the
    // stair -- you see him before he sees you, and he comes alone if you
    // take him at the stair end. The other two are warming their hands at
    // the cracked glowstone with their backs to the room: walk wide and
    // they never turn, creep up and take one from behind, or fight near
    // them and they come in one after the other.
    out.push_back(makeFoe(DungeonFoeKind::SleeveKnife, "A ONE-SCAR KNIFE", 96, 60, kLevel2Band,
                          kFacingEast, 16, Weapon::Edged, Intent::Kill));
    out.push_back(makeFoe(DungeonFoeKind::SleeveKnife, "A TWO-SCAR KNIFE", 97, 55, kLevel2Band,
                          kFacingNorth, 20, Weapon::Edged, Intent::Kill));
    out.push_back(makeFoe(DungeonFoeKind::SleeveKnife, "A ONE-SCAR KNIFE", 99, 55, kLevel2Band,
                          kFacingNorth, 16, Weapon::Edged, Intent::Kill));
    // Rats: the Junction's nest, and one in the Old Stone's far corner.
    out.push_back(makeFoe(DungeonFoeKind::Rat, "A RAT", 44, 62, kLevel1Band, kFacingNorth, 4,
                          Weapon::Fists, Intent::Subdue));
    out.push_back(makeFoe(DungeonFoeKind::Rat, "A RAT", 47, 60, kLevel1Band, kFacingWest, 4,
                          Weapon::Fists, Intent::Subdue));
    out.push_back(makeFoe(DungeonFoeKind::Rat, "A RAT", 107, 53, kLevel2Band, kFacingWest, 4,
                          Weapon::Fists, Intent::Subdue));
    return out;
}

bool OutfallDungeon::foesStirred() const noexcept {
    const std::vector<DungeonFoe> fresh = castFoes();
    if (fresh.size() != foes_.size()) {
        return true;
    }
    for (std::size_t i = 0; i < foes_.size(); ++i) {
        const DungeonFoe& a = foes_[i];
        const DungeonFoe& b = fresh[i];
        if (a.x != b.x || a.y != b.y || a.facing != b.facing || a.hp != b.hp || a.awake ||
            a.down || a.swingIn != 0 || a.stepIn != 0 || a.swingSeq != 0 ||
            a.staggerIn != 0 || a.rallyIn != 0) {
            return true;
        }
    }
    return false;
}

std::int32_t OutfallDungeon::foeOnLine(std::int32_t xQ8, std::int32_t yQ8, std::int32_t band,
                                       Angle yaw, std::int32_t reachQ8,
                                       std::int64_t* alongOut) const noexcept {
    const std::int64_t reach = static_cast<std::int64_t>(reachQ8);
    const std::int64_t fx = forward_x_q16(yaw);
    const std::int64_t fy = forward_y_q16(yaw);
    std::int32_t best = -1;
    std::int64_t bestAlong = reach + 1;
    for (std::size_t i = 0; i < foes_.size(); ++i) {
        const DungeonFoe& foe = foes_[i];
        if (foe.down || foe.band != band) {
            continue;
        }
        const std::int64_t dx = static_cast<std::int64_t>(q8_tile_centre(foe.x)) - xQ8;
        const std::int64_t dy = static_cast<std::int64_t>(q8_tile_centre(foe.y)) - yQ8;
        const std::int64_t along = (fx * dx + fy * dy) >> 16;
        if (along <= 0 || along > reach) {
            continue;
        }
        const std::int64_t perp = (-fy * dx + fx * dy) >> 16;
        if (perp > kBodyHalfWidth || perp < -kBodyHalfWidth) {
            continue;
        }
        if (along < bestAlong) {
            bestAlong = along;
            best = static_cast<std::int32_t>(i);
        }
    }
    if (alongOut != nullptr) {
        *alongOut = best >= 0 ? bestAlong : -1;
    }
    return best;
}

std::int32_t OutfallDungeon::foeInSwing(std::int32_t xQ8, std::int32_t yQ8, std::int32_t band,
                                        Angle yaw, std::int32_t reachQ8) const noexcept {
    // The ray first: a foe the crosshair is on is the one the blow goes to.
    const std::int32_t onLine = foeOnLine(xQ8, yQ8, band, yaw, reachQ8);
    if (onLine >= 0) {
        return onLine;
    }
    // Then the foes' own square: anybody whose tile centre is within reach on
    // both axes, ahead of you, inside the cone. The one nearest the
    // crosshair (the smallest perp per unit along) wins; nearer at a tie.
    const std::int64_t reach = static_cast<std::int64_t>(reachQ8);
    const std::int64_t fx = forward_x_q16(yaw);
    const std::int64_t fy = forward_y_q16(yaw);
    std::int32_t best = -1;
    std::int64_t bestPerp = 0;
    std::int64_t bestAlong = 1;
    for (std::size_t i = 0; i < foes_.size(); ++i) {
        const DungeonFoe& foe = foes_[i];
        if (foe.down || foe.band != band) {
            continue;
        }
        const std::int64_t dx = static_cast<std::int64_t>(q8_tile_centre(foe.x)) - xQ8;
        const std::int64_t dy = static_cast<std::int64_t>(q8_tile_centre(foe.y)) - yQ8;
        if ((dx < 0 ? -dx : dx) > reach || (dy < 0 ? -dy : dy) > reach) {
            continue;
        }
        std::int64_t along = (fx * dx + fy * dy) >> 16;
        std::int64_t perp = (-fy * dx + fx * dy) >> 16;
        perp = perp < 0 ? -perp : perp;
        // P15+ FEEL (c23): AT YOUR FEET. A rat under the frame, a hand's
        // breadth off, is in reach whatever the cone says -- the swing goes
        // down to it -- so long as it isn't behind you. It ranks after
        // anything the cone holds.
        const std::int64_t near = std::max(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
        if (near <= kAtFeetQ8 && along > -kAtFeetBehindQ8 &&
            (along <= 0 || perp * kSwingConeDen > along * kSwingConeNum)) {
            along = 1;
            perp = kAtFeetQ8 + near;
        } else {
            if (along <= 0) {
                continue;
            }
            if (perp * kSwingConeDen > along * kSwingConeNum) {
                continue;
            }
        }
        // perp / along < bestPerp / bestAlong, cross-multiplied.
        if (best < 0 || perp * bestAlong < bestPerp * along ||
            (perp * bestAlong == bestPerp * along && along < bestAlong)) {
            best = static_cast<std::int32_t>(i);
            bestPerp = perp;
            bestAlong = along;
        }
    }
    return best;
}

Fighter OutfallDungeon::foeSheet(std::size_t foe) const noexcept {
    Fighter sheet;
    if (foe >= foes_.size()) {
        return sheet;
    }
    const DungeonFoe& f = foes_[foe];
    sheet.actorId = 9100 + static_cast<std::int32_t>(foe);
    sheet.weapon = f.weapon;
    sheet.intent = f.intent;
    sheet.hp = f.hp;
    sheet.hpMax = f.hpMax;
    return sheet;
}

DungeonActionResult OutfallDungeon::landOnFoe(std::size_t foe, std::int32_t hpAfter,
                                              DungeonHit hit, bool hard) {
    DungeonActionResult out;
    lastBlowAnswered_ = false;
    if (foe >= foes_.size() || foes_[foe].down) {
        return out;
    }
    DungeonFoe& f = foes_[foe];
    out.handled = true;
    const bool wasAwake = f.awake || f.rallyIn > 0;
    const bool boss = f.kind == DungeonFoeKind::ThinFellow || f.kind == DungeonFoeKind::Merle;
    hpAfter = std::clamp(hpAfter, 0, f.hpMax);
    // P15+ FEEL: THE ANSWER. His blow turned on your guard and he's open: a
    // hand that lands now lands double, and it rocks him. A whiff in the open
    // is still a whiff (the window stays, if there's time for another).
    const bool answered = f.openIn > 0 && hit == DungeonHit::Hand && hpAfter < f.hp;
    if (answered) {
        const std::int64_t dealt =
            (static_cast<std::int64_t>(f.hp - hpAfter) * answerScaleQ8_ + 128) >> 8;
        hpAfter = static_cast<std::int32_t>(std::max<std::int64_t>(0, f.hp - dealt));
        f.openIn = 0;
        lastBlowAnswered_ = true;
    }
    // G3: A BLOW HE NEVER SAW COMING. Steel or fists on a knife or a rat
    // still on his post, back turned -- the creep-up the posts are laid out
    // for -- lands twice over. Not on the two the case is about: both of
    // them are talking to you when it starts.
    bool fromBehind = false;
    if (hit == DungeonHit::Hand && !wasAwake && !boss && hpAfter < f.hp) {
        hpAfter = std::max(0, f.hp - 2 * (f.hp - hpAfter));
        fromBehind = true;
    }
    // Whoever's hit is up now, and takes his beat to turn before he answers.
    if (!f.awake) {
        f.awake = true;
        f.rallyIn = 0;
        f.swingIn = std::max(f.swingIn, foeWindUpSteps(difficulty_));
        f.stepIn = std::max(f.stepIn, outfall::kFoeNoticeSteps);
    }
    // G3: a HARD blow that lands rocks him back: no swing, no step.
    // P15+ FEEL: and so does an answer, hard or not.
    bool staggers = (hard || answered) && hit == DungeonHit::Hand && hpAfter < f.hp;
    // R3-PLAY (D5): not the Thin Fellow while he's still got his blood -- he
    // takes it on the blade (it still cuts) and his guard holds, so the
    // ember's window isn't one hard swing away at the top of the fight.
    // P15+ FEEL: ANY blow on him while he's SET -- not open, not reeling --
    // above half his blood: mashing at a guard that's up is the blade's
    // business, not yours. Catch his swing first, then answer.
    bool guardHeld = false;
    if (f.kind == DungeonFoeKind::ThinFellow && !answered && f.staggerIn == 0 &&
        hit == DungeonHit::Hand && hpAfter < f.hp && !thinFellowGuardBreaks(f.hp, f.hpMax)) {
        staggers = false;
        guardHeld = true;
        // On the blade, so it only half lands: a duel of several exchanges,
        // never two big swings and the use key.
        hpAfter = f.hp - (f.hp - hpAfter + 1) / 2;
    }
    if (staggers) {
        if (f.kind == DungeonFoeKind::ThinFellow) {
            // A hard blow at half his blood or under breaks his guard (the
            // ember's window); an answer does too once it takes him there.
            // Above half an answer only rocks him.
            const bool breaks = answered ? thinFellowGuardBreaks(hpAfter, f.hpMax)
                                         : thinFellowGuardBreaks(f.hp, f.hpMax);
            f.staggerIn = breaks ? outfall::kGuardBrokenSteps : outfall::kAnswerReelSteps;
        } else {
            f.staggerIn = hard ? outfall::kStaggerSteps : outfall::kAnswerReelSteps;
        }
        f.swingIn = std::max(f.swingIn, foeWindUpSteps(difficulty_));
    }
    // A link is the Source, and the Source never kills (MAGIC-CANON, the
    // vitality floor every link already holds to on the surface).
    if (hit != DungeonHit::Hand) {
        hpAfter = std::max(hpAfter, 1);
    }
    switch (f.kind) {
        case DungeonFoeKind::ThinFellow: {
            thinFellow_ = DungeonBossState::Fighting;
            if (hit == DungeonHit::Flame) {
                if (!emberHeld_) {
                    out.handled = false;
                    return out;
                }
                // THE FLAME CATCHES HIM: Gabri's ember, opened in his face.
                // He sheds Tam Sedge and goes through the gap south, marked.
                // The only way this fight ends.
                emberHeld_ = false;
                emberSpent_ = true;
                f.hp = std::max(1, f.hp);
                f.down = true;
                f.awake = false;
                f.staggerIn = 0;
                thinFellow_ = DungeonBossState::Settled;
                sleeveKnifeDropped_ = true;
                out.grantItemId = "sleeve_knife";
                out.closedCase = true;
                if (raws_ != nullptr) {
                    out.line = raws_->thinFellowEscape();
                }
                return out;
            }
            const bool wornBefore = thinFellowWorn(f.hp, f.hpMax);
            if (hit == DungeonHit::Link) {
                f.hp = hpAfter;
                if (f.hp == 1) {
                    out.line = "HE TAKES THE LINK ACROSS THE CHEEK AND LAUGHS. IT ISN'T THE FLAME.";
                }
                return out;
            }
            // Steel and fists wear him down and no further.
            if (hpAfter < 1) {
                hpAfter = 1;
            }
            const bool floored = hpAfter == 1;
            f.hp = hpAfter;
            if (floored) {
                out.line = "STEEL AND FISTS WON'T FINISH IT. IT JUST GRINS.";
            } else if (!wornBefore && thinFellowWorn(f.hp, f.hpMax)) {
                // G3: the cue. He's worn down: the ember will take him now.
                out.line = "HE STAGGERS, BLEEDING BLACK. NOW THE EMBER.";
            } else if (staggers && emberHeld_ && f.staggerIn == outfall::kGuardBrokenSteps) {
                // G3: or a hard blow broke his guard, and for a breath he's open.
                out.line = "HIS GUARD BREAKS. THE EMBER -- NOW.";
            } else if (answered) {
                // P15+ FEEL: the answer, in under the blade he'd just thrown.
                out.line = "IN UNDER HIS BLADE. HE REELS.";
            } else if (guardHeld) {
                // R3-PLAY (D5): the readable half of the rule -- the held blow
                // was right, he just isn't bled enough for it yet.
                out.line = "HE TAKES IT ON THE BLADE. HIS GUARD HOLDS.";
            }
            return out;
        }
        case DungeonFoeKind::Merle:
            merle_ = DungeonBossState::Fighting;
            f.hp = hpAfter;
            if (f.hp <= 0) {
                f.down = true;
                f.awake = false;
                f.staggerIn = 0;
                merle_ = DungeonBossState::Settled;
                ringDropped_ = true;
                out.grantItemId = "ring_of_illusion";
                if (raws_ != nullptr) {
                    out.line = raws_->merleDefeated();
                }
            }
            return out;
        case DungeonFoeKind::SleeveKnife:
        case DungeonFoeKind::Rat:
            f.hp = hpAfter;
            if (f.hp <= 0) {
                f.down = true;
                f.awake = false;
                f.staggerIn = 0;
                out.line = f.name + " GOES DOWN.";
            } else if (fromBehind) {
                out.line = "FROM BEHIND. HE NEVER SAW IT.";
            }
            return out;
    }
    return out;
}

static_assert(outfall::kFoeTellSteps < outfall::kFoeWindUpSteps,
              "a foe still closing must never show the tell");
// And at either end of the dial (difficulty.hpp's two Q8 factors).
static_assert((outfall::kFoeTellSteps * kTellAtGentleQ8 + 128) / 256 <
                  (outfall::kFoeWindUpSteps * kTellAtGentleQ8) / 256,
              "the gentle tell must stay under the gentle wind-up");
static_assert((outfall::kFoeTellSteps * kTellAtBrutalQ8 + 128) / 256 <
                  (outfall::kFoeWindUpSteps * kTellAtBrutalQ8) / 256,
              "the brutal tell must stay under the brutal wind-up");

std::int32_t foeTellSteps(std::int32_t dial) noexcept {
    const std::int32_t d = clampDifficulty(dial);
    if (d <= 0) {
        return scaleTellSteps(outfall::kFoeTellSteps, d);
    }
    // PHASE 15+ FEEL R2: THE HARD SIDE OF THE TELL. A4's three-quarters at
    // the top left a 250 ms hand with a quarter-second to spare at Hard, and
    // it won ten in ten; R2 cut it to 19 steps at +50 and 15 at +100.
    // PLAY2: and that was the bot's 250 ms, which sees the tell the step it
    // turns. A hand at a real window sees a frame of it a frame or two late,
    // and at 19 (317 ms) it lost every duel. So Hard has a floor: 22 steps
    // at +50 (367 ms of visible wind-up), easing to 18 at +100 (300 ms).
    // Fair and the gentle side are A4's, untouched.
    const std::int32_t q = 256 - (68 * std::min(d, 50)) / 50 - (34 * std::max(d - 50, 0)) / 50;
    return std::max(1, (outfall::kFoeTellSteps * q + 128) / 256);
}

std::int32_t foeWindUpSteps(std::int32_t dial) noexcept {
    return scaleTellSteps(outfall::kFoeWindUpSteps, dial);
}

void OutfallDungeon::setDifficulty(std::int32_t dial) noexcept {
    difficulty_ = clampDifficulty(dial);
}

FoeTell foeTellOf(const DungeonFoe& foe, std::int32_t dial) noexcept {
    if (foe.down) {
        return FoeTell::Down;
    }
    if (!foe.awake) {
        return FoeTell::Posted;
    }
    if (foe.staggerIn > 0) {
        return FoeTell::Reeling;
    }
    // P15+ FEEL: his blow turned on your guard -- open, for the answer.
    if (foe.openIn > 0) {
        return FoeTell::Open;
    }
    // In reach his clock counts down to the blow; out of it stepFoes holds it
    // at kFoeWindUpSteps or more, so this only ever lights up a foe who's
    // about to swing at you.
    if (foe.swingIn > 0 && foe.swingIn <= foeTellSteps(dial)) {
        return FoeTell::WindUp;
    }
    return FoeTell::Ready;
}

bool OutfallDungeon::emberWouldCatch() const noexcept {
    const DungeonFoe& f = foes_[outfall::kThinFellowFoe];
    // P15+ FEEL: a reel is the ember's window only once he's bled to half --
    // an answer above half rocks him and nothing more.
    return emberHeld_ && !f.down && thinFellow_ == DungeonBossState::Fighting &&
           (thinFellowWorn(f.hp, f.hpMax) ||
            (f.staggerIn > 0 && thinFellowGuardBreaks(f.hp, f.hpMax)));
}

bool OutfallDungeon::openFoe(std::size_t foe, std::int32_t steps) noexcept {
    if (foe >= foes_.size() || steps <= 0) {
        return false;
    }
    DungeonFoe& f = foes_[foe];
    if (f.down || !f.awake || f.kind == DungeonFoeKind::Rat || f.staggerIn > 0) {
        return false;
    }
    f.openIn = std::min(steps, 2 * outfall::kAnswerOpenSteps);
    return true;
}

DungeonActionResult OutfallDungeon::openEmberOn(std::size_t foe) {
    if (!emberHeld_ || foe != outfall::kThinFellowFoe || foe >= foes_.size() ||
        foes_[foe].down || thinFellow_ != DungeonBossState::Fighting) {
        return {};
    }
    if (!emberWouldCatch()) {
        // G3: TOO SOON. Fresh, he sees the shutter coming and knocks it to:
        // the ember's still held, still lit, and the moment's his -- his next
        // swing comes now.
        DungeonFoe& f = foes_[foe];
        f.awake = true;
        f.swingIn = 0;
        DungeonActionResult out;
        out.handled = true;
        out.line = "HE SLAPS THE SHUTTER SHUT. \"TOO SOON, APPRENTICE.\"";
        return out;
    }
    return landOnFoe(foe, foes_[foe].hp, DungeonHit::Flame);
}

std::vector<DungeonFoeSwing> OutfallDungeon::stepFoes(const TileQuery& tiles,
                                                      std::int32_t playerXQ8,
                                                      std::int32_t playerYQ8, std::int32_t band,
                                                      bool sneaking) {
    std::vector<DungeonFoeSwing> swings;
    const std::int32_t px = q8_tile(playerXQ8);
    const std::int32_t py = q8_tile(playerYQ8);
    // G3: IS A FIGHT ON, AND WHO'S ALREADY IN IT. A fight is anybody awake
    // and after the MC on his band; the ones coming are counted so the pack
    // arrives one at a time, not all at once.
    bool fightOn = false;
    std::int32_t coming = 0;
    for (const DungeonFoe& f : foes_) {
        if (f.down || f.band != band) {
            continue;
        }
        if (f.awake) {
            fightOn = fightOn ||
                      chebyshevTiles(f.postX, f.postY, px, py) <= outfall::kLeashTiles + 1;
        }
        if ((f.awake || f.rallyIn > 0) && f.kind == DungeonFoeKind::SleeveKnife) {
            ++coming;
        }
    }
    const std::vector<DungeonFoe> posted = castFoes();
    for (std::size_t i = 0; i < foes_.size(); ++i) {
        DungeonFoe& f = foes_[i];
        if (f.down) {
            continue;
        }
        const bool sameBand = f.band == band;
        const std::int32_t gap = chebyshevTiles(f.x, f.y, px, py);
        // WAKING. The bosses talk first: they're up once interactAt or a
        // blow has started their fight, and not before.
        bool provoked = true;
        const bool boss =
            f.kind == DungeonFoeKind::ThinFellow || f.kind == DungeonFoeKind::Merle;
        if (f.kind == DungeonFoeKind::ThinFellow) {
            provoked = thinFellow_ == DungeonBossState::Fighting;
        } else if (f.kind == DungeonFoeKind::Merle) {
            provoked = merle_ == DungeonBossState::Fighting;
        }
        if (!f.awake) {
            if (f.rallyIn > 0) {
                // He heard it, and he's on his way.
                if (--f.rallyIn > 0) {
                    continue;
                }
                f.awake = true;
                f.swingIn = foeWindUpSteps(difficulty_);
                f.stepIn = outfall::kFoeStepEvery;
            } else {
                if (!provoked || !sameBand) {
                    continue;
                }
                // G3: SEEN -- in the half of the room he's facing (a boss in
                // the middle of a talk sees all of it) -- or HEARD, close,
                // whichever way he faces. A crouched step makes no sound.
                const std::int64_t ahead =
                    static_cast<std::int64_t>(forward_x_q16(f.facing)) * (px - f.x) +
                    static_cast<std::int64_t>(forward_y_q16(f.facing)) * (py - f.y);
                const bool seen = gap <= outfall::kWakeTiles && (boss || ahead > 0);
                const bool heard = gap <= (sneaking ? 0 : outfall::kHearTiles);
                const bool rallied = !boss && f.kind != DungeonFoeKind::Rat && fightOn &&
                                     gap <= outfall::kRallyTiles;
                if (!seen && !heard && !rallied) {
                    continue;
                }
                if (!tiles.lineOfSight(f.x, f.y, px, py, f.band)) {
                    continue;
                }
                if (!seen && !heard) {
                    // The fight's a few tiles off: he comes, a beat behind
                    // whoever's already in it.
                    ++coming;
                    f.rallyIn = outfall::kRallyDelaySteps * coming;
                    continue;
                }
                f.awake = true;
                f.swingIn = foeWindUpSteps(difficulty_);
                f.stepIn = outfall::kFoeNoticeSteps;
                if (f.kind == DungeonFoeKind::SleeveKnife) {
                    ++coming;
                }
            }
        }
        // G3: REELING. A hard blow rocked him: he stands there and takes it.
        if (f.staggerIn > 0) {
            --f.staggerIn;
            continue;
        }
        // P15+ FEEL: OPEN. His blow turned on your guard; he's off balance for
        // the answer's window -- no step, and his next swing can't start
        // winding till it's shut (his clock runs on, short of the tell).
        if (f.openIn > 0) {
            --f.openIn;
            if (f.swingIn > foeTellSteps(difficulty_) + 1) {
                --f.swingIn;
            }
            continue;
        }
        // Off his band, or beyond the leash's reach: he loses the MC and
        // walks back to his post.
        const bool chasing =
            sameBand && chebyshevTiles(f.postX, f.postY, px, py) <= outfall::kLeashTiles + 1;
        const std::int32_t goalX = chasing ? px : f.postX;
        const std::int32_t goalY = chasing ? py : f.postY;
        f.facing = facingToward(goalX - f.x, goalY - f.y, f.facing);
        if (!chasing && f.x == f.postX && f.y == f.postY) {
            // Back on his post, and back to the way he was looking.
            f.awake = false;
            f.swingIn = 0;
            f.stepIn = 0;
            f.openIn = 0;
            f.facing = posted[i].facing;
            // G3: a boss you ran from gets his breath back and waits for you
            // to come and talk again -- a duel isn't won by wounding him,
            // running off to mend and coming back for another go.
            if (f.kind == DungeonFoeKind::ThinFellow &&
                thinFellow_ == DungeonBossState::Fighting) {
                thinFellow_ = DungeonBossState::Waiting;
                f.hp = f.hpMax;
            } else if (f.kind == DungeonFoeKind::Merle && merle_ == DungeonBossState::Fighting) {
                merle_ = DungeonBossState::Waiting;
                f.hp = f.hpMax;
            }
            continue;
        }
        // IN REACH: the street's own check (Q8 Chebyshev from his tile centre
        // to the MC against kMeleeReach), and the swing on his own clock.
        const std::int32_t rx = q8_tile_centre(f.x) - playerXQ8;
        const std::int32_t ry = q8_tile_centre(f.y) - playerYQ8;
        const bool inReach =
            chasing && std::max(rx < 0 ? -rx : rx, ry < 0 ? -ry : ry) <= kMeleeReach;
        if (inReach) {
            if (f.swingIn > 0) {
                --f.swingIn;
            }
            if (f.swingIn <= 0) {
                const std::uint64_t key =
                    kFoeRollSalt ^ (static_cast<std::uint64_t>(i) << 40) ^ f.swingSeq;
                swings.push_back(DungeonFoeSwing{i, mix64(key)});
                f.swingSeq += 1U;
                f.swingIn = foeSwingEvery(f.kind);
            }
            continue;
        }
        // CLOSING: one tile at a time on his clock, the long axis first,
        // never off his band, onto a body, or past the leash.
        f.swingIn = std::max(f.swingIn, foeWindUpSteps(difficulty_));
        if (--f.stepIn > 0) {
            continue;
        }
        f.stepIn = outfall::kFoeStepEvery;
        // R3-PLAY (D5): ROUND THE FURNITURE. The straight-line step below
        // left the Thin Fellow jammed behind his own table on his row,
        // forever a tile out of reach. A short search inside his leash
        // finds the way round a table, a crate or a knife in the doorway;
        // the straight step is only the fallback when there's no way at all.
        {
            std::int32_t nx = f.x;
            std::int32_t ny = f.y;
            if (pathStepToward(tiles, foes_, i, chasing, goalX, goalY, sameBand, px, py, nx, ny)) {
                f.x = nx;
                f.y = ny;
                continue;
            }
        }
        const std::int32_t sx = signOf(goalX - f.x);
        const std::int32_t sy = signOf(goalY - f.y);
        const std::int32_t tries[3][2] = {{sx, sy}, {sx, 0}, {0, sy}};
        for (const auto& t : tries) {
            if (t[0] == 0 && t[1] == 0) {
                continue;
            }
            const std::int32_t nx = f.x + t[0];
            const std::int32_t ny = f.y + t[1];
            if ((nx == px && ny == py && sameBand) ||
                chebyshevTiles(nx, ny, f.postX, f.postY) > outfall::kLeashTiles) {
                continue;
            }
            if (tiles.stepBand(f.x, f.y, f.band, nx, ny) != f.band) {
                continue;
            }
            bool taken = false;
            for (std::size_t j = 0; j < foes_.size(); ++j) {
                if (j != i && !foes_[j].down && foes_[j].band == f.band && foes_[j].x == nx &&
                    foes_[j].y == ny) {
                    taken = true;
                    break;
                }
            }
            if (taken) {
                continue;
            }
            f.x = nx;
            f.y = ny;
            break;
        }
    }
    return swings;
}

void OutfallDungeon::foesStandDown() noexcept {
    const std::vector<DungeonFoe> posted = castFoes();
    for (std::size_t i = 0; i < foes_.size(); ++i) {
        DungeonFoe& f = foes_[i];
        if (f.down) {
            continue;
        }
        f.x = f.postX;
        f.y = f.postY;
        f.facing = posted[i].facing;
        f.awake = false;
        f.swingIn = 0;
        f.stepIn = 0;
        f.staggerIn = 0;
        f.rallyIn = 0;
        f.openIn = 0;
    }
    // G3: the duels start again from the top -- full blood, and they talk
    // first. A death at either of them buys nothing.
    if (thinFellow_ == DungeonBossState::Fighting) {
        thinFellow_ = DungeonBossState::Waiting;
        foes_[outfall::kThinFellowFoe].hp = foes_[outfall::kThinFellowFoe].hpMax;
    }
    if (merle_ == DungeonBossState::Fighting) {
        merle_ = DungeonBossState::Waiting;
        foes_[outfall::kMerleFoe].hp = foes_[outfall::kMerleFoe].hpMax;
    }
}

bool OutfallDungeon::foeAwakeNear(std::int32_t x, std::int32_t y, std::int32_t band,
                                  std::int32_t tiles) const noexcept {
    for (const DungeonFoe& f : foes_) {
        if (!f.down && f.band == band && (f.awake || f.rallyIn > 0) &&
            chebyshevTiles(f.x, f.y, x, y) <= tiles) {
            return true;
        }
    }
    return false;
}

bool OutfallDungeon::atBedroll(std::int32_t x, std::int32_t y, std::int32_t band) noexcept {
    return band == outfall::kLevel1Band &&
           chebyshevTiles(x, y, outfall::kBedrollX, outfall::kBedrollY) <=
               outfall::kRestReachTiles;
}

bool OutfallDungeon::atSacking(std::int32_t x, std::int32_t y, std::int32_t band) noexcept {
    return band == outfall::kLevel1Band &&
           chebyshevTiles(x, y, outfall::kSackingX, outfall::kSackingY) <=
               outfall::kRestReachTiles;
}

bool OutfallDungeon::atBasin(std::int32_t x, std::int32_t y, std::int32_t band) noexcept {
    return band == outfall::kLevel2Band &&
           chebyshevTiles(x, y, outfall::kBasinX, outfall::kBasinY) <= outfall::kRestReachTiles;
}

bool OutfallDungeon::active() const noexcept {
    return entered_ || roomsSeenMask_ != 0 || cluesReadMask_ != 0 || smugglersSpoken_ ||
           holdoutSpoken_ || thinFellow_ != DungeonBossState::Waiting ||
           merle_ != DungeonBossState::Waiting || sleeveKnifeDropped_ || ringDropped_ ||
           exitedThroughMerle_ || emberHeld_ || emberSpent_ || foesStirred();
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
    sink.put_byte(static_cast<std::uint32_t>(merle_));
    sink.put_byte(sleeveKnifeDropped_ ? 1U : 0U);
    sink.put_byte(ringDropped_ ? 1U : 0U);
    sink.put_byte(exitedThroughMerle_ ? 1U : 0U);
    // F2: every body in the fight, in roster order.
    sink.put_int(static_cast<std::uint32_t>(foes_.size()));
    for (const DungeonFoe& f : foes_) {
        sink.put_int(static_cast<std::uint32_t>(f.x));
        sink.put_int(static_cast<std::uint32_t>(f.y));
        sink.put_int(static_cast<std::uint32_t>(f.facing));
        sink.put_int(static_cast<std::uint32_t>(f.hp));
        sink.put_byte(f.awake ? 1U : 0U);
        sink.put_byte(f.down ? 1U : 0U);
        sink.put_int(static_cast<std::uint32_t>(f.swingIn));
        sink.put_int(static_cast<std::uint32_t>(f.stepIn));
        sink.put_int(f.swingSeq);
    }
    // F2: Gabri's ember.
    sink.put_byte(emberHeld_ ? 1U : 0U);
    sink.put_byte(emberSpent_ ? 1U : 0U);
    // G3: who's reeling and who's coming, in roster order.
    for (const DungeonFoe& f : foes_) {
        sink.put_int(static_cast<std::uint32_t>(f.staggerIn));
        sink.put_int(static_cast<std::uint32_t>(f.rallyIn));
    }
    // P15+ FEEL: who's open, only while somebody is -- a duel nobody has
    // opened hashes exactly as it did before the answer existed.
    bool anyOpen = false;
    for (const DungeonFoe& f : foes_) {
        anyOpen = anyOpen || f.openIn != 0;
    }
    if (anyOpen) {
        for (const DungeonFoe& f : foes_) {
            sink.put_int(static_cast<std::uint32_t>(f.openIn));
        }
    }
}

void OutfallDungeon::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'O', 'D', kDungeonVersion);
    putBool(out, entered_);
    putU32(out, roomsSeenMask_);
    putU32(out, cluesReadMask_);
    putBool(out, smugglersSpoken_);
    putBool(out, holdoutSpoken_);
    putU8(out, static_cast<std::uint32_t>(thinFellow_));
    putU8(out, static_cast<std::uint32_t>(merle_));
    putBool(out, sleeveKnifeDropped_);
    putBool(out, ringDropped_);
    putBool(out, exitedThroughMerle_);
    // F2: the fight's roster, fixed order and size (castFoes).
    putU32(out, static_cast<std::uint32_t>(foes_.size()));
    for (const DungeonFoe& f : foes_) {
        putI32(out, f.x);
        putI32(out, f.y);
        putI32(out, static_cast<std::int32_t>(f.facing));
        putI32(out, f.hp);
        putBool(out, f.awake);
        putBool(out, f.down);
        putI32(out, f.swingIn);
        putI32(out, f.stepIn);
        putU32(out, f.swingSeq);
    }
    // F2: Gabri's ember (version 3).
    putBool(out, emberHeld_);
    putBool(out, emberSpent_);
    // G3: the stagger and the rally clocks, roster order (version 4).
    for (const DungeonFoe& f : foes_) {
        putI32(out, f.staggerIn);
        putI32(out, f.rallyIn);
    }
    // P15+ FEEL: the answer's open window, roster order (version 5).
    for (const DungeonFoe& f : foes_) {
        putI32(out, f.openIn);
    }
}

bool OutfallDungeon::decodeSave(std::span<const std::uint8_t> in) {
    // Version 4; or 3 from before the stagger and rally clocks; or 2 from
    // before the ember (no ember fields either).
    bool withEmber = true;
    bool withClocks = true;
    bool withOpen = true;
    Reader r(in);
    if (!r.head('O', 'D', kDungeonVersion)) {
        withOpen = false;
        r = Reader(in);
    }
    if (!withOpen && !r.head('O', 'D', kDungeonVersionNoOpen)) {
        withClocks = false;
        r = Reader(in);
        if (!r.head('O', 'D', kDungeonVersionNoClocks)) {
            r = Reader(in);
            if (!r.head('O', 'D', kDungeonVersionNoEmber)) {
                return false;
            }
            withEmber = false;
        }
    }
    const bool entered = r.boolean();
    const std::uint32_t rooms = r.u32();
    const std::uint32_t clues = r.u32();
    const bool smugglers = r.boolean();
    const bool holdout = r.boolean();
    const std::uint8_t tfState = r.u8();
    const std::uint8_t merleState = r.u8();
    const bool knife = r.boolean();
    const bool ring = r.boolean();
    const bool exited = r.boolean();
    std::vector<DungeonFoe> foes = castFoes();
    const std::vector<DungeonFoe> posted = foes;
    const std::uint32_t count = r.u32();
    if (!r.ok() || count != foes.size()) {
        return false;
    }
    for (DungeonFoe& f : foes) {
        f.x = r.i32();
        f.y = r.i32();
        const std::int32_t facing = r.i32();
        f.hp = r.i32();
        f.awake = r.boolean();
        f.down = r.boolean();
        f.swingIn = r.i32();
        f.stepIn = r.i32();
        f.swingSeq = r.u32();
        if (!r.ok() || f.hp < 0 || f.hp > f.hpMax || facing < 0 || facing >= kTurnFull ||
            f.swingIn < 0 || f.stepIn < 0) {
            return false;
        }
        f.facing = static_cast<Angle>(facing);
        // G3 moved the Old Stone's posts. A body from an older section that
        // stands past his new post's leash goes back to it and settles,
        // rather than refusing the whole save.
        if (chebyshevTiles(f.x, f.y, f.postX, f.postY) > outfall::kLeashTiles) {
            f.x = f.postX;
            f.y = f.postY;
            f.facing = posted[static_cast<std::size_t>(&f - foes.data())].facing;
            f.awake = false;
            f.swingIn = 0;
            f.stepIn = 0;
        }
    }
    bool emberHeld = tfState != static_cast<std::uint8_t>(DungeonBossState::Settled);
    bool emberSpent = !emberHeld;
    if (withEmber) {
        emberHeld = r.boolean();
        emberSpent = r.boolean();
    }
    if (withClocks) {
        for (DungeonFoe& f : foes) {
            f.staggerIn = r.i32();
            f.rallyIn = r.i32();
            if (!r.ok() || f.staggerIn < 0 || f.staggerIn > outfall::kGuardBrokenSteps ||
                f.rallyIn < 0 ||
                f.rallyIn > outfall::kRallyDelaySteps * static_cast<std::int32_t>(foes.size())) {
                return false;
            }
        }
    }
    if (withOpen) {
        for (DungeonFoe& f : foes) {
            f.openIn = r.i32();
            if (!r.ok() || f.openIn < 0 || f.openIn > 2 * outfall::kAnswerOpenSteps) {
                return false;
            }
        }
    }
    if (!r.done() || tfState > 2U || merleState > 2U || (emberHeld && emberSpent)) {
        return false;
    }
    entered_ = entered;
    roomsSeenMask_ = rooms;
    cluesReadMask_ = clues;
    smugglersSpoken_ = smugglers;
    holdoutSpoken_ = holdout;
    thinFellow_ = static_cast<DungeonBossState>(tfState);
    merle_ = static_cast<DungeonBossState>(merleState);
    sleeveKnifeDropped_ = knife;
    ringDropped_ = ring;
    exitedThroughMerle_ = exited;
    emberHeld_ = emberHeld;
    emberSpent_ = emberSpent;
    foes_ = std::move(foes);
    return true;
}

}  // namespace granadad::sim
