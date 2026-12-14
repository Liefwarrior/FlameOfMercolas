#include "granadad/sim/path_finder.hpp"

#include <algorithm>
#include <utility>

namespace granadad::sim {

namespace {

/// The eight neighbours, IN THIS ORDER, and the order is load-bearing.
///
/// Four orthogonals first, then four diagonals. Two routes of equal cost are
/// separated by which neighbour was pushed first, so changing this list changes
/// which way every actor in the ward walks round every corner in the district.
constexpr std::int32_t kNeighbourDx[8] = {-1, 1, 0, 0, -1, 1, -1, 1};
constexpr std::int32_t kNeighbourDy[8] = {0, 0, -1, 1, -1, -1, 1, 1};

/// The octile distance between two cells, in the same 10/14 units the steps
/// cost. Admissible: it never over-estimates, because a diagonal is the
/// cheapest way to close both axes at once and 14 <= 2 * 10.
///
/// The band difference is charged at the orthogonal rate. A band is a storey
/// and reaching it costs at least one authored ramp step, so charging it
/// something is closer to the truth than charging it nothing -- and one step
/// per band is the floor, which keeps the estimate admissible.
[[nodiscard]] std::int32_t octile(std::int32_t ax, std::int32_t ay, std::int32_t az,
                                  std::int32_t bx, std::int32_t by, std::int32_t bz) noexcept {
    const std::int32_t dx = ax > bx ? ax - bx : bx - ax;
    const std::int32_t dy = ay > by ? ay - by : by - ay;
    const std::int32_t dz = az > bz ? az - bz : bz - az;
    const std::int32_t lo = std::min(dx, dy);
    const std::int32_t hi = std::max(dx, dy);
    return kStepCostDiagonal * lo + kStepCostOrthogonal * (hi - lo) +
           kStepCostOrthogonal * dz;
}

}  // namespace

PathFinder::Box PathFinder::boxFor(const PathStep& from, const PathStep& to) const noexcept {
    Box box;
    box.x0 = std::min(from.x, to.x) - kSearchPadding;
    box.x1 = std::max(from.x, to.x) + kSearchPadding;
    box.y0 = std::min(from.y, to.y) - kSearchPadding;
    box.y1 = std::max(from.y, to.y) + kSearchPadding;
    // One band of slack each way: a route between two bands can legitimately
    // touch a third when the only authored ramp climbs past its own landing.
    box.z0 = std::min(from.band, to.band) - 1;
    box.z1 = std::max(from.band, to.band) + 1;

    box.x0 = std::max(box.x0, 0);
    box.y0 = std::max(box.y0, 0);
    box.z0 = std::max(box.z0, 0);
    box.x1 = std::min(box.x1, tiles_->sizeX() - 1);
    box.y1 = std::min(box.y1, tiles_->sizeY() - 1);
    box.z1 = std::min(box.z1, tiles_->sizeZ() - 1);
    return box;
}

std::int32_t PathFinder::indexOf(const Box& box, std::int32_t x, std::int32_t y,
                                 std::int32_t z) const noexcept {
    return ((z - box.z0) * box.height() + (y - box.y0)) * box.width() + (x - box.x0);
}

void PathFinder::heapPush(std::int32_t f, std::int32_t node) {
    const auto at = static_cast<std::size_t>(f);
    if (at >= bucket_.size()) {
        bucket_.resize(std::max(at + 1, bucket_.size() * 2));
        bucketHead_.resize(bucket_.size(), 0);
    }
    std::vector<std::int32_t>& bucket = bucket_[at];
    if (bucket.empty()) {
        bucketsTouched_.push_back(f);
    }
    bucket.push_back(node);
    ++queued_;
    lowestF_ = std::min(lowestF_, at);
}

std::int32_t PathFinder::heapPop() {
    while (bucketHead_[lowestF_] == bucket_[lowestF_].size()) {
        ++lowestF_;
    }
    --queued_;
    return bucket_[lowestF_][bucketHead_[lowestF_]++];
}
namespace {

/// The vertical half of a neighbour resolution: which band a body ends up on
/// after moving onto column (nx, ny), and what that move costs on top of the
/// flat one.
///
/// THE ORDER IS THE WHOLE RULE, and it is the same order the player's own
/// contextual traversal uses: WALK if you can, and only if you cannot, CLIMB.
/// An ordinary step never becomes a haul because a wall happened to be beside
/// it, and a body never plans a drop off a ledge it could simply have walked
/// down (stepBand already permits a one-level step down).
struct Move {
    std::int32_t band = TileQuery::kNoBand;
    std::int32_t extraCost = 0;
};

[[nodiscard]] Move resolveMove(const TileQuery& tiles, std::int32_t cx, std::int32_t cy,
                               std::int32_t cz, std::int32_t nx, std::int32_t ny, Gait gait,
                               bool diagonal, std::int32_t stepped) noexcept {
    Move move;
    move.band = stepped;  // PHASE 15+ (LANE P): tiles.stepBand(cx, cy, cz, nx, ny), cached
    if (move.band != TileQuery::kNoBand || gait != Gait::Climb) {
        return move;
    }
    // NO DIAGONAL CLIMBS. A mantle onto the corner of a wall and a drop taken
    // cornerwise are both geometry nobody authored and nothing else in this
    // build permits -- the player's own mantle faces a wall square on. Refusing
    // them here also keeps the climb probes to four per cell instead of eight,
    // which is what makes the component flood affordable.
    if (diagonal) {
        return move;
    }
    const std::int32_t up = tiles.mantleBand(cx, cy, cz, nx, ny);
    if (up != TileQuery::kNoBand) {
        move.band = up;
        move.extraCost = kMantleCost - kStepCostOrthogonal;
        return move;
    }
    // A DROP, and it starts two levels down on purpose. stepBand has already
    // said no, which means neither (nx, ny, cz) nor (nx, ny, cz - 1) can be
    // stood on -- so the first band a fall could possibly land on is cz - 2.
    const std::int32_t down = tiles.landingBand(nx, ny, cz - 2, kMaxPathDrop - 2);
    if (down != TileQuery::kNoBand) {
        move.band = down;
        move.extraCost =
            kDropCostBase + kDropCostPerLevel * (cz - down) - kStepCostOrthogonal;
    }
    return move;
}

}  // namespace

namespace {

constexpr std::uint8_t kCellKnown = 1;
constexpr std::uint8_t kCellStandable = 2;
constexpr std::uint8_t kCellSolid = 4;
constexpr std::uint8_t kCellClimbable = 8;

[[nodiscard]] std::uint8_t askCell(const TileQuery& tiles, std::int32_t x, std::int32_t y,
                                   std::int32_t z) noexcept {
    const TileQuery::Traits traits = tiles.traits(x, y, z);
    std::uint8_t bits = kCellKnown;
    if (traits.standable) {
        bits |= kCellStandable;
    }
    if (traits.solid) {
        bits |= kCellSolid;
    }
    if (traits.climbable) {
        bits |= kCellClimbable;
    }
    return bits;
}

}  // namespace

std::uint8_t PathFinder::cellBits(std::int32_t x, std::int32_t y, std::int32_t z) {
    if (!cellBox_.contains(x, y, z)) {
        return askCell(*tiles_, x, y, z);
    }
    const auto at = static_cast<std::size_t>(
        ((z - cellBox_.z0) * cellBox_.height() + (y - cellBox_.y0)) * cellBox_.width() + (x - cellBox_.x0));
    CellInfo& info = cellInfo_[at];
    if (info.stamp != generation_) {
        info.stamp = generation_;
        info.bits = askCell(*tiles_, x, y, z);
    }
    return info.bits;
}

/// TileQuery::stepBand, clause for clause, over the cached answers.
std::int32_t PathFinder::stepBandOf(std::int32_t fromX, std::int32_t fromY, std::int32_t fromZ,
                                    std::int32_t x, std::int32_t y) {
    const std::uint8_t here = cellBits(x, y, fromZ);
    if ((here & kCellStandable) != 0) {
        return fromZ;
    }
    if ((here & kCellSolid) == 0 && (cellBits(x, y, fromZ - 1) & kCellStandable) != 0) {
        return fromZ - 1;
    }
    if ((cellBits(x, y, fromZ + 1) & kCellStandable) != 0 &&
        ((cellBits(fromX, fromY, fromZ) & kCellClimbable) != 0 ||
         (cellBits(x, y, fromZ + 1) & kCellClimbable) != 0)) {
        return fromZ + 1;
    }
    return TileQuery::kNoBand;
}
bool PathFinder::find(const PathStep& from, const PathStep& to, std::uint32_t salt,
                      std::vector<PathStep>& out, Gait gait) {
    out.clear();
    expansions_ = 0;
    if (from.x == to.x && from.y == to.y && from.band == to.band) {
        return true;
    }
    if (!tiles_->standable(to.x, to.y, to.band) || !tiles_->inBounds(from.x, from.y, from.band)) {
        return false;
    }

    const Box box = boxFor(from, to);
    if (box.width() > kSearchMaxSpan || box.height() > kSearchMaxSpan) {
        return false;
    }
    if (!box.contains(from.x, from.y, from.band) || !box.contains(to.x, to.y, to.band)) {
        return false;
    }

    const std::size_t cells = static_cast<std::size_t>(box.width()) *
                              static_cast<std::size_t>(box.height()) *
                              static_cast<std::size_t>(box.levels());
    if (cell_.size() < cells) {
        cell_.assign(cells, Cell{});
        generation_ = 0;
    }
    ++generation_;
    if (generation_ == 0) {
        // Wrapped: the only moment the scratch has to be cleared, and it
        // happens once every four billion searches.
        for (Cell& c : cell_) {
            c.stamp = 0;
        }
        generation_ = 1;
    }

    // PHASE 15+ (LANE P): the cell cache's box -- the search box, a band
    // below and two above (stepBand reads fromZ - 1 and fromZ + 1, and
    // standable reads the headroom over that).
    cellBox_ = box;
    cellBox_.z0 = box.z0 - 1;
    cellBox_.z1 = box.z1 + 2;
    const std::size_t cellCount = static_cast<std::size_t>(cellBox_.width()) *
                                  static_cast<std::size_t>(cellBox_.height()) *
                                  static_cast<std::size_t>(cellBox_.levels());
    if (cellInfo_.size() < cellCount) {
        cellInfo_.assign(cellCount, CellInfo{});
    }
    if (generation_ == 1) {
        for (CellInfo& info : cellInfo_) {
            info.stamp = 0;
        }
    }
    for (const std::int32_t f : bucketsTouched_) {
        bucket_[static_cast<std::size_t>(f)].clear();
        bucketHead_[static_cast<std::size_t>(f)] = 0;
    }
    bucketsTouched_.clear();
    queued_ = 0;
    lowestF_ = bucket_.size();

    const std::int32_t start = indexOf(box, from.x, from.y, from.band);
    const std::int32_t goal = indexOf(box, to.x, to.y, to.band);
    cell_[static_cast<std::size_t>(start)].stamp = generation_;
    cell_[static_cast<std::size_t>(start)].came = -2;
    cell_[static_cast<std::size_t>(start)].g = 0;
    cell_[static_cast<std::size_t>(start)].closed = 0;
    heapPush(octile(from.x, from.y, from.band, to.x, to.y, to.band), start);

    const std::int32_t width = box.width();
    const std::int32_t height = box.height();
    bool found = false;

    while (queued_ > 0) {
        const std::int32_t node = heapPop();
        const std::size_t at = static_cast<std::size_t>(node);
        if (cell_[at].closed != 0) {
            continue;  // lazy deletion: a stale copy of a cell already expanded
        }
        cell_[at].closed = 1;
        if (node == goal) {
            found = true;
            break;
        }
        if (++expansions_ > kSearchMaxNodes) {
            break;
        }

        const std::int32_t cz = box.z0 + node / (width * height);
        const std::int32_t rest = node % (width * height);
        const std::int32_t cy = box.y0 + rest / width;
        const std::int32_t cx = box.x0 + rest % width;
        const std::int32_t g = cell_[at].g;

        for (int n = 0; n < 8; ++n) {
            const std::int32_t nx = cx + kNeighbourDx[n];
            const std::int32_t ny = cy + kNeighbourDy[n];
            if (!box.contains(nx, ny, cz)) {
                continue;
            }
            const bool diagonal = n >= 4;
            const Move move =
                resolveMove(*tiles_, cx, cy, cz, nx, ny, gait, diagonal, stepBandOf(cx, cy, cz, nx, ny));
            const std::int32_t nz = move.band;
            if (nz == TileQuery::kNoBand || !box.contains(nx, ny, nz)) {
                continue;
            }
            if (diagonal) {
                // NEVER CUT A SOLID CORNER. A diagonal is legal only when both
                // of its orthogonal flanks can also be entered. Without this an
                // actor slips between two wall corners into a pocket whose
                // every exit needs the same cut -- and the route out is a cut
                // this search refuses to plan, so the actor is sealed in for
                // good. The same rule lives in Actor::tryStep and in
                // RegionPath; all three must agree.
                if (stepBandOf(cx, cy, cz, nx, cy) == TileQuery::kNoBand ||
                    stepBandOf(cx, cy, cz, cx, ny) == TileQuery::kNoBand) {
                    continue;
                }
            }
            const std::int32_t neighbour = indexOf(box, nx, ny, nz);
            const std::size_t nAt = static_cast<std::size_t>(neighbour);
            if (cell_[nAt].stamp == generation_ && cell_[nAt].closed != 0) {
                continue;
            }
            // The jitter. Non-negative and small, so the heuristic stays
            // admissible and routes stay near-optimal -- but two actors asking
            // the same question break their ties differently.
            const std::int32_t jitter =
                salt == 0 ? 0
                          : static_cast<std::int32_t>(
                                routeJitterHash(salt, static_cast<std::uint32_t>(neighbour)) & 3u);
            const std::int32_t step =
                (diagonal ? kStepCostDiagonal : kStepCostOrthogonal) + jitter + move.extraCost;
            const std::int32_t tentative = g + step;
            if (cell_[nAt].stamp == generation_ && cell_[nAt].g <= tentative) {
                continue;
            }
            cell_[nAt].stamp = generation_;
            cell_[nAt].closed = 0;
            cell_[nAt].g = tentative;
            cell_[nAt].came = node;
            heapPush(tentative + octile(nx, ny, nz, to.x, to.y, to.band), neighbour);
        }
    }

    if (!found) {
        return false;
    }

    // Walk the predecessors back and reverse. `from` itself is excluded, which
    // is what makes out.front() the first step an actor takes.
    std::int32_t node = goal;
    while (node != start) {
        const std::int32_t z = box.z0 + node / (width * height);
        const std::int32_t rest = node % (width * height);
        out.push_back(PathStep{box.x0 + rest % width, box.y0 + rest / width, z});
        node = cell_[static_cast<std::size_t>(node)].came;
    }
    std::reverse(out.begin(), out.end());
    return true;
}

}  // namespace granadad::sim
