// PHASE 15 (Lane C) -- scripted end-to-end playthrough (`--playthrough[=DIR]`).
#include "granadad/render/playthrough.hpp"

#include <algorithm>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
#include "granadad/render/creation.hpp"
#include "granadad/render/save_slots.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/companions.hpp"
#include "granadad/sim/docks.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/persona.hpp"
#include "granadad/sim/stealth.hpp"
#include "scripted.hpp"

namespace granadad::render {

namespace {

void settleForShot(Session& session, int steps = 16) {
    session.stepMany(sim::MoveInput{}, steps);
}

void swingUntilSettled(Session& session, auto pred) {
    for (int i = 0; i < 14 && !pred(); ++i) {
        session.attackDown();
        session.stepMany(sim::MoveInput{}, 2);
        session.attackUp();
        session.stepMany(sim::MoveInput{}, 35);
    }
}

struct WalkCell {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t band = 0;
};

[[nodiscard]] std::int64_t cellKey(std::int32_t x, std::int32_t y, std::int32_t band) noexcept {
    return (static_cast<std::int64_t>(band) << 40) | (static_cast<std::int64_t>(y) << 20) |
           static_cast<std::int64_t>(x);
}

/// The yaw that points the legs (dx, dy) Q8 away: one of the eight compass
/// points, a diagonal whenever the body's drifted more than a sixteenth of a
/// tile off the line -- so a long run down a corridor stays on its centre line
/// and doesn't snag a doorway's corner. Integer all the way, so the same walk
/// comes out the same on every toolchain.
[[nodiscard]] sim::Angle headingFor(std::int32_t dx, std::int32_t dy) noexcept {
    constexpr std::int32_t kDrift = sim::kSubOne / 16;
    const std::int32_t sx = dx > kDrift ? 1 : (dx < -kDrift ? -1 : 0);
    const std::int32_t sy = dy > kDrift ? 1 : (dy < -kDrift ? -1 : 0);
    constexpr sim::Angle kEighth = sim::kTurnFull / 8;
    if (sx == 0) {
        return sy < 0 ? sim::kFacingNorth : sim::kFacingSouth;
    }
    if (sy == 0) {
        return sx > 0 ? sim::kFacingEast : sim::kFacingWest;
    }
    if (sx > 0) {
        return sy < 0 ? kEighth : 3 * kEighth;
    }
    return sy > 0 ? 5 * kEighth : 7 * kEighth;
}

}  // namespace

bool walkBodyTo(Session& session, std::int32_t goalX, std::int32_t goalY, std::int32_t goalBand,
                std::int32_t reach, std::string* note, std::vector<WalkTile>* trace,
                const std::function<void()>& everyStep) {
    const auto fail = [note](std::string why) {
        if (note != nullptr) {
            *note = std::move(why);
        }
        return false;
    };
    const sim::TileQuery& tiles = session.tiles();
    sim::PlayerBody& body = session.body();
    const auto stepped = [&](const sim::MoveInput& move, int steps) {
        for (int i = 0; i < steps; ++i) {
            session.step(move);
            if (trace != nullptr) {
                trace->push_back(WalkTile{body.tileX(), body.tileY(), body.band()});
            }
            if (everyStep) {
                everyStep();
            }
        }
    };
    const auto nearGoal = [&](const WalkCell& c) {
        if (c.band != goalBand) {
            return false;
        }
        const std::int32_t dx = c.x - goalX;
        const std::int32_t dy = c.y - goalY;
        return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= reach;
    };

    // 1. THE ROUTE: breadth first over what the legs and the stairs allow.
    const WalkCell start{session.body().tileX(), session.body().tileY(), session.body().band()};
    std::map<std::int64_t, std::int64_t> parent;
    std::map<std::int64_t, WalkCell> cellOf;
    std::deque<WalkCell> open;
    parent[cellKey(start.x, start.y, start.band)] = -1;
    cellOf[cellKey(start.x, start.y, start.band)] = start;
    open.push_back(start);
    bool found = nearGoal(start);
    WalkCell end = start;
    constexpr std::size_t kSearchCap = 200000;
    while (!open.empty() && !found && parent.size() < kSearchCap) {
        const WalkCell cur = open.front();
        open.pop_front();
        const std::int64_t curKey = cellKey(cur.x, cur.y, cur.band);
        std::vector<WalkCell> next;
        constexpr std::int32_t kDx[4] = {1, -1, 0, 0};
        constexpr std::int32_t kDy[4] = {0, 0, 1, -1};
        for (int i = 0; i < 4; ++i) {
            const std::int32_t nx = cur.x + kDx[i];
            const std::int32_t ny = cur.y + kDy[i];
            const std::int32_t nb = tiles.stepBand(cur.x, cur.y, cur.band, nx, ny);
            if (nb != sim::TileQuery::kNoBand) {
                next.push_back(WalkCell{nx, ny, nb});
            }
        }
        if (tiles.climbable(cur.x, cur.y, cur.band)) {
            for (const std::int32_t nb : {cur.band - 1, cur.band + 1}) {
                if (tiles.standable(cur.x, cur.y, nb)) {
                    next.push_back(WalkCell{cur.x, cur.y, nb});
                }
            }
        }
        for (const WalkCell& n : next) {
            const std::int64_t key = cellKey(n.x, n.y, n.band);
            if (parent.find(key) != parent.end()) {
                continue;
            }
            parent[key] = curKey;
            cellOf[key] = n;
            if (nearGoal(n)) {
                end = n;
                found = true;
                break;
            }
            open.push_back(n);
        }
    }
    if (!found) {
        return fail("no route on foot from (" + std::to_string(start.x) + "," +
                    std::to_string(start.y) + ",z" + std::to_string(start.band) + ")");
    }
    std::vector<WalkCell> route;
    for (std::int64_t key = cellKey(end.x, end.y, end.band); key != -1; key = parent[key]) {
        route.push_back(cellOf[key]);
    }
    std::reverse(route.begin(), route.end());

    // 2. THE CORNERS. Straight runs are walked in one go; the legs only have to
    // stop dead where the route turns, takes a stair, or ends.
    std::vector<std::size_t> marks;
    for (std::size_t i = 1; i < route.size(); ++i) {
        const bool last = i + 1 == route.size();
        const bool stair = route[i].band != route[i - 1].band &&
                           route[i].x == route[i - 1].x && route[i].y == route[i - 1].y;
        const bool beforeStair = !last && route[i + 1].band != route[i].band &&
                                 route[i + 1].x == route[i].x && route[i + 1].y == route[i].y;
        bool turn = false;
        if (!last && !stair && !beforeStair) {
            const std::int32_t ax = route[i].x - route[i - 1].x;
            const std::int32_t ay = route[i].y - route[i - 1].y;
            const std::int32_t bx = route[i + 1].x - route[i].x;
            const std::int32_t by = route[i + 1].y - route[i].y;
            turn = ax != bx || ay != by;
        }
        if (last || stair || beforeStair || turn) {
            marks.push_back(i);
        }
    }

    // 3. THE WALK.
    for (const std::size_t at : marks) {
        const WalkCell& goal = route[at];
        const WalkCell& before = route[at - 1];
        if (goal.band != before.band && goal.x == before.x && goal.y == before.y) {
            // A flight: the use key, then the legs' own haul to the top.
            session.interact();
            if (body.band() != goal.band) {
                session.vertical();
            }
            if (trace != nullptr) {
                trace->push_back(WalkTile{body.tileX(), body.tileY(), body.band()});
            }
            stepped(sim::MoveInput{}, 2 * sim::kHaulSteps);
            if (body.band() != goal.band) {
                return fail("the stair at (" + std::to_string(goal.x) + "," +
                            std::to_string(goal.y) + ") didn't take");
            }
            continue;
        }
        const std::int32_t gx = sim::q8_tile_centre(goal.x);
        const std::int32_t gy = sim::q8_tile_centre(goal.y);
        constexpr std::int32_t kClose = sim::kSubOne / 4;
        bool arrived = false;
        std::int32_t stuck = 0;
        for (int guard = 0; guard < 4000 && !arrived; ++guard) {
            const std::int32_t dx = gx - body.x();
            const std::int32_t dy = gy - body.y();
            if (dx > -kClose && dx < kClose && dy > -kClose && dy < kClose &&
                body.band() == goal.band) {
                arrived = true;
                break;
            }
            const std::int32_t wasX = body.x();
            const std::int32_t wasY = body.y();
            sim::MoveInput move;
            move.forward = 1;
            move.yawDelta = (headingFor(dx, dy) - body.yaw()) & (sim::kTurnFull - 1);
            stepped(move, 1);
            stuck = (body.x() == wasX && body.y() == wasY) ? stuck + 1 : 0;
            if (stuck > 90) {
                break;
            }
        }
        if (!arrived) {
            return fail("stuck at (" + std::to_string(body.tileX()) + "," +
                        std::to_string(body.tileY()) + ",z" + std::to_string(body.band()) +
                        ") heading for (" + std::to_string(goal.x) + "," +
                        std::to_string(goal.y) + ",z" + std::to_string(goal.band) + ")");
        }
    }
    // Let the legs come to rest where they ended.
    stepped(sim::MoveInput{}, 20);
    return true;
}

// --- PHASE 15 G3: the fight, played --------------------------------------------
//
// R3: PLAYED OFF WHAT A PLAYER SEES. The auditor's finding: the old duel read
// the foe's private swing clock (DungeonFoe::swingIn) to raise the guard the
// exact step it paid, and snapped the body's yaw onto him -- an oracle no
// player has. Now the fight reads only what's on screen, a beat late:
//   - the foe's TELL (OutfallDungeon::tellOf -- the pose actor_instances
//     draws: guard up, drawn back for the blow, reeling, down), and where he
//     stands, and the crosshair's own note (NOW -- HE'S OPEN);
//   - seen kReactSteps late (a quarter of a second, a human's reaction);
//   - and the body turns at a human rate (kTurnPerStep), through MoveInput's
//     yawDelta the way the mouse turns it, never set.
// Its own hit points and whether its own hand is free (the HUD and the
// viewmodel) it reads as they are.

namespace {

/// A quarter of a second at 60 steps a second: what the eyes and the hand
/// take between the foe's pose changing and the key going down.
constexpr int kReactSteps = 15;
/// A full turn a second, the most the body is turned in one step.
constexpr sim::Angle kTurnPerStep = sim::kTurnFull / 60;

[[nodiscard]] std::int32_t tilesApart(std::int32_t ax, std::int32_t ay, std::int32_t bx,
                                      std::int32_t by) noexcept {
    const std::int32_t dx = ax > bx ? ax - bx : bx - ax;
    const std::int32_t dy = ay > by ? ay - by : by - ay;
    return dx > dy ? dx : dy;
}

void pushTrace(const Session& session, std::vector<WalkTile>* trace) {
    if (trace != nullptr) {
        trace->push_back(
            WalkTile{session.body().tileX(), session.body().tileY(), session.body().band()});
    }
}

void idle(Session& session, int steps, std::vector<WalkTile>* trace) {
    for (int i = 0; i < steps; ++i) {
        session.step(sim::MoveInput{});
        pushTrace(session, trace);
    }
}

/// Sets `move` to turn the body toward `want` by at most kTurnPerStep this
/// step; returns how far off it'll still be after it.
[[nodiscard]] std::int32_t turnToward(const Session& session, sim::Angle want,
                                      sim::MoveInput& move) noexcept {
    std::int32_t off = (want - session.body().yaw()) & (sim::kTurnFull - 1);
    if (off >= sim::kTurnHalf) {
        off -= sim::kTurnFull;
    }
    const std::int32_t turn = std::clamp(off, -kTurnPerStep, kTurnPerStep);
    move.yawDelta = turn & (sim::kTurnFull - 1);
    const std::int32_t left = off - turn;
    return left < 0 ? -left : left;
}

/// Turns the body in place, at the human rate, until it looks along `want`.
void turnTo(Session& session, sim::Angle want, std::vector<WalkTile>* trace) {
    for (int i = 0; i < 64; ++i) {
        sim::MoveInput move;
        const std::int32_t left = turnToward(session, want, move);
        if (move.yawDelta == 0) {
            return;
        }
        session.step(move);
        pushTrace(session, trace);
        if (left == 0) {
            return;
        }
    }
}

void faceTile(Session& session, std::int32_t x, std::int32_t y, std::vector<WalkTile>* trace) {
    turnTo(session, sim::bearingTo(session.body().tileX(), session.body().tileY(), x, y), trace);
}

void setCrouch(Session& session, bool crouched) {
    if ((session.stance() == sim::Stance::Crouched) != crouched) {
        session.toggleCrouch();
    }
}

/// A tap at whatever's on the look-ray: down, two steps, up.
void tap(Session& session, std::vector<WalkTile>* trace) {
    session.attackDown();
    idle(session, 2, trace);
    session.attackUp();
}

[[nodiscard]] bool bossSettled(const Session& session, bool tf) {
    return (tf ? session.dungeon().thinFellowState() : session.dungeon().merleState()) ==
           sim::DungeonBossState::Settled;
}

/// One look at one foe: where he stands, what pose he's in, and whether the
/// crosshair, on him, says the ember would take him.
struct Glimpse {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t band = 0;
    sim::FoeTell tell = sim::FoeTell::Posted;
    bool emberOpen = false;
};

/// THE PLAYER'S EYES, A BEAT BEHIND. Every step is looked at; seen() is the
/// look kReactSteps ago -- what the hand can act on now.
class Eyes {
public:
    Eyes(const Session& session, std::size_t foe) : session_(session), foe_(foe) { look(); }
    void look() {
        Glimpse g;
        const sim::DungeonFoe& f = session_.dungeon().foes()[foe_];
        g.x = f.x;
        g.y = f.y;
        g.band = f.band;
        g.tell = session_.dungeon().tellOf(foe_);
        const Session::InteractTarget aim = session_.interactTarget();
        g.emberOpen = aim.verb == "OPEN THE EMBER" && aim.note == "NOW -- HE'S OPEN";
        seen_.push_back(g);
        while (seen_.size() > static_cast<std::size_t>(kReactSteps) + 1) {
            seen_.pop_front();
        }
    }
    [[nodiscard]] const Glimpse& seen() const { return seen_.front(); }

private:
    const Session& session_;
    std::size_t foe_;
    std::deque<Glimpse> seen_;
};

}  // namespace

DuelOutcome duelFoe(Session& session, std::size_t foe, std::int32_t fallBackHp,
                    std::vector<WalkTile>* trace) {
    DuelOutcome out;
    const sim::PlayerBody& body = session.body();
    Eyes eyes(session, foe);
    const std::function<void()> looking = [&eyes] { eyes.look(); };
    const auto tick = [&](const sim::MoveInput& move) {
        session.step(move);
        pushTrace(session, trace);
        eyes.look();
    };
    const std::int32_t hpStart = session.tavern().playerHp();
    std::int32_t hpLast = hpStart;
    std::int32_t waited = 0;
    int pressHeld = 0;
    bool guarding = false;
    for (int n = 0; n < 40000; ++n) {
        const std::int32_t hp = session.tavern().playerHp();
        if (hp > hpLast) {
            // Up whole from nowhere: that was the revive, not a mend.
            out.putDown = true;
            out.note = "put down";
            break;
        }
        hpLast = hp;
        const Glimpse& g = eyes.seen();
        if (g.tell == sim::FoeTell::Down) {
            out.won = true;
            break;
        }
        if (hp <= fallBackHp) {
            out.note = "fell back at " + std::to_string(hp);
            break;
        }
        if (g.band != body.band()) {
            out.note = "not on his band";
            break;
        }
        sim::MoveInput move;
        const std::int32_t off =
            turnToward(session, sim::bearingTo(body.tileX(), body.tileY(), g.x, g.y), move);
        if (pressHeld > 0) {
            // A tap in flight: two steps down, then up.
            if (++pressHeld > 2) {
                session.attackUp();
                pressHeld = 0;
                ++out.swings;
            }
            tick(move);
            continue;
        }
        const std::int32_t mx = body.tileX() > g.x ? body.tileX() - g.x : g.x - body.tileX();
        const std::int32_t my = body.tileY() > g.y ? body.tileY() - g.y : g.y - body.tileY();
        const std::int32_t apart = tilesApart(body.tileX(), body.tileY(), g.x, g.y);
        // R3-PLAY (D1): the swing reaches the diagonal now (foeInSwing), so
        // the duel stands and trades from any of the eight, as the foe does.
        (void)mx;
        (void)my;
        if (apart > 1) {
            // He's up and coming: let him come, and don't walk onto his blade.
            if (g.tell != sim::FoeTell::Posted && apart <= sim::outfall::kWakeTiles &&
                waited < 240) {
                const bool drawn = apart <= 1 && g.tell == sim::FoeTell::WindUp;
                if (drawn && !guarding) {
                    ++out.guards;
                }
                guarding = drawn;
                session.setBlocking(guarding);
                tick(move);
                ++waited;
                continue;
            }
            guarding = false;
            session.setBlocking(false);
            waited = 0;
            if (!walkBodyTo(session, g.x, g.y, g.band, 1, nullptr, trace, looking)) {
                for (int i = 0; i < 4; ++i) {
                    tick(sim::MoveInput{});
                }
            }
            continue;
        }
        waited = 0;
        // THE EMBER: the crosshair on him says he's open. Use key.
        if (foe == sim::outfall::kThinFellowFoe && g.emberOpen) {
            guarding = false;
            session.setBlocking(false);
            session.interact();
            for (int i = 0; i < 10; ++i) {
                tick(sim::MoveInput{});
            }
            continue;
        }
        // HE'S DRAWN BACK: guard up, and hold it till you've seen the blow
        // come and go.
        if (g.tell == sim::FoeTell::WindUp) {
            if (!guarding) {
                ++out.guards;
            }
            guarding = true;
        } else {
            guarding = false;
        }
        session.setBlocking(guarding);
        // Otherwise, looking at him with the hand free: a tap.
        if (!guarding && off < kTurnPerStep && session.tavern().playerCombatIdle()) {
            session.attackDown();
            pressHeld = 1;
        }
        tick(move);
    }
    if (pressHeld > 0) {
        session.attackUp();
    }
    session.setBlocking(false);
    if (!out.putDown) {
        out.hpLost = hpStart - session.tavern().playerHp();
    }
    return out;
}

bool restBelowAt(Session& session, bool bedroll, std::string* note,
                 std::vector<WalkTile>* trace) {
    const std::int32_t x = bedroll ? sim::outfall::kBedrollX : sim::outfall::kBasinX;
    const std::int32_t y = bedroll ? sim::outfall::kBedrollY : sim::outfall::kBasinY;
    const std::int32_t band = bedroll ? sim::outfall::kLevel1Band : sim::outfall::kLevel2Band;
    setCrouch(session, false);
    if (!walkBodyTo(session, x, y, band, 1, note, trace)) {
        return false;
    }
    session.interact();
    idle(session, 2, trace);
    const bool whole = session.tavern().playerHp() == session.tavern().playerHpMax();
    if (!whole && note != nullptr) {
        *note = "didn't mend: " + session.lastMessage();
    }
    return whole;
}

bool clearOldStone(Session& session, std::string* note, std::vector<WalkTile>* trace) {
    namespace outfall = sim::outfall;
    const std::size_t keeper = 2;  // castFoes order: the door-keeper, then the pair
    const std::size_t pair[2] = {3, 4};
    const auto fail = [note](std::string why) {
        if (note != nullptr) {
            *note = std::move(why);
        }
        return false;
    };
    const auto knifeDown = [&](std::size_t i) { return session.dungeon().foes()[i].down; };
    const auto fallBack = [&] { return session.tavern().playerHpMax() * 3 / 10; };
    const auto mendIfHurt = [&](std::int32_t underPercent) {
        if (session.tavern().playerHp() * 100 < session.tavern().playerHpMax() * underPercent) {
            std::string why;
            (void)restBelowAt(session, true, &why, trace);
        }
    };
    // 1. THE DOOR-KEEPER. Step off the stair's foot into his sight and let him
    // come the length of the room: he's fought at the stair end, alone, far
    // from the two at the glowstone.
    for (int attempt = 0; attempt < 4 && !knifeDown(keeper); ++attempt) {
        mendIfHurt(100);
        if (!walkBodyTo(session, outfall::kStairTileX - 2, outfall::kStairTileY,
                        outfall::kLevel2Band, 0, note, trace)) {
            return false;
        }
        faceTile(session, session.dungeon().foes()[keeper].x, session.dungeon().foes()[keeper].y,
                 trace);
        idle(session, 30, trace);
        (void)duelFoe(session, keeper, fallBack(), trace);
    }
    if (!knifeDown(keeper)) {
        return fail("the door-keeper's still up");
    }
    mendIfHurt(70);
    // 2. THE PAIR AT THE GLOWSTONE, backs to the room: crouched, round behind
    // them, one blow each from behind -- and if it doesn't finish him, his
    // fight, then the other's.
    for (const std::size_t i : pair) {
        for (int attempt = 0; attempt < 4 && !knifeDown(i); ++attempt) {
            const sim::DungeonFoe& f = session.dungeon().foes()[i];
            if (!f.awake && f.x == f.postX && f.y == f.postY) {
                setCrouch(session, true);
                if (!walkBodyTo(session, f.x, f.y + 1, f.band, 0, note, trace)) {
                    setCrouch(session, false);
                    return false;
                }
                faceTile(session, f.x, f.y, trace);
                tap(session, trace);
                idle(session, 36, trace);
                setCrouch(session, false);
            }
            if (!knifeDown(i)) {
                const DuelOutcome duel = duelFoe(session, i, fallBack(), trace);
                if (!duel.won) {
                    mendIfHurt(100);
                }
            }
        }
        if (!knifeDown(i)) {
            return fail("a knife at the glowstone's still up");
        }
    }
    setCrouch(session, false);
    return true;
}

bool fightBoss(Session& session, bool tf, std::string* note, std::vector<WalkTile>* trace) {
    namespace outfall = sim::outfall;
    const std::size_t foe = tf ? outfall::kThinFellowFoe : outfall::kMerleFoe;
    const std::int32_t postX = tf ? outfall::kThinFellowX : outfall::kMerleX;
    const std::int32_t postY = tf ? outfall::kThinFellowY : outfall::kMerleY;
    for (int attempt = 0; attempt < 5 && !bossSettled(session, tf); ++attempt) {
        // Whole before he's met: the basin if he isn't in the middle of
        // killing you, the bedroll up the stair if he is.
        if (session.tavern().playerHp() < session.tavern().playerHpMax()) {
            std::string why;
            if (!restBelowAt(session, false, &why, trace)) {
                (void)restBelowAt(session, true, &why, trace);
            }
        }
        // Where he talks from: the Thin Fellow across his table from the
        // east, Merle from the south of his floor.
        const std::int32_t standX = tf ? postX + 2 : postX;
        const std::int32_t standY = tf ? postY : postY + 2;
        if (!walkBodyTo(session, standX, standY, outfall::kLevel2Band, 1, note, trace)) {
            return false;
        }
        faceTile(session, postX, postY, trace);
        idle(session, 4, trace);
        const sim::DungeonBossState state =
            tf ? session.dungeon().thinFellowState() : session.dungeon().merleState();
        if (state == sim::DungeonBossState::Waiting) {
            session.interact();
            idle(session, 2, trace);
        }
        const DuelOutcome duel =
            duelFoe(session, foe, session.tavern().playerHpMax() * 3 / 10, trace);
        if (duel.won || bossSettled(session, tf)) {
            break;
        }
        if (duel.putDown) {
            continue;  // up at the bedroll, whole, and he's back to talking
        }
        // FALL BACK out of his reach, let him go back to his post (he gets
        // his breath back there), mend, and come again.
        const std::int32_t awayX = tf ? 76 : 60;
        const std::int32_t awayY = tf ? 58 : 60;
        if (!walkBodyTo(session, awayX, awayY, outfall::kLevel2Band, 0, note, trace)) {
            return false;
        }
        idle(session, 400, trace);
    }
    if (!bossSettled(session, tf)) {
        if (note != nullptr) {
            *note = tf ? "the Thin Fellow's still standing" : "Merle's still standing";
        }
        return false;
    }
    return true;
}

// --- R3: the first hour, played through the paths a player uses ---------------

void applyCreationResult(Session& session, const CreationResult& chosen) {
    // client/main.cpp's run_client, its #84 block: the sheet...
    sim::SkillTrack& playerSkills = session.tavern().dialogue().skills();
    sim::AttributeBlock sheet;
    if (chosen.companion.loaded()) {
        (void)chosen.companion.applyStartingSkills(playerSkills);
        for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
            const auto attribute = static_cast<sim::AttributeId>(i);
            sheet.setValue(attribute, chosen.companion.derivedAttribute(attribute));
        }
    } else {
        sheet = chosen.chargen.apply(playerSkills);
    }
    session.applyPlayerAttributes(sheet);
    // ...and its #92 block: everything the biography did beyond it.
    const sim::ChargenEffects& fx = chosen.effects;
    sim::DialogueDirector& talk = session.tavern().dialogue();
    (void)sim::applySkillDeltas(playerSkills, fx);
    playerSkills.setAdvanceMultiplierQ8(sim::daggerMultiplierQ8ForPoints(fx.daggerPoints));
    if (fx.coinDelta != 0) {
        session.tavern().setPlayerCoin(std::max(0, session.tavern().playerCoin() + fx.coinDelta));
    }
    if (!fx.factionStandings.empty() && talk.standings().registry() != nullptr) {
        for (const auto& [factionId, delta] : fx.factionStandings) {
            const std::int32_t index = talk.standings().registry()->indexOf(factionId);
            if (index >= 0 && delta != 0) {
                talk.standings().seedStanding(index, delta);
            }
        }
    }
    for (const auto& [notableId, disposition] : fx.dispositionSeeds) {
        for (const sim::WardActor& actor : session.people().actors()) {
            if (session.people().identity(actor.id).notableId == notableId) {
                talk.ledger().seed(actor.id, disposition);
                break;
            }
        }
    }
    if (fx.heat != 0) {
        talk.crimes().addHeat(fx.heat);
    }
    if (fx.hpMaxDelta != 0) {
        const std::int32_t hpMax = std::max(1, session.tavern().playerHpMax() + fx.hpMaxDelta);
        session.tavern().setPlayerHealth(hpMax, hpMax);
    }
}

bool pressThroughCreation(const std::filesystem::path& contentDir, std::string_view origin,
                          CreationResult& out, std::string* note) {
    CreationFlow flow(contentDir);
    // DOWN through the origin cards until the quick start's under the cursor.
    const int cards = static_cast<int>(originTemplates().size());
    for (int i = 0; i < cards && flow.chosenOrigin().id != origin; ++i) {
        flow.moveOriginCursor(1);
    }
    if (flow.chosenOrigin().id != origin) {
        if (note != nullptr) {
            *note = "no origin card named " + std::string(origin);
        }
        return false;
    }
    // ENTER: a quick start goes straight to its fixed sheet.
    flow.chooseOrigin();
    if (flow.step() != CreationStep::Customize || flow.chosenCompanion() == nullptr) {
        if (note != nullptr) {
            *note = "the card didn't open its sheet";
        }
        return false;
    }
    // END onto BEGIN, the sheet's last row, and ENTER.
    flow.setCustomizeCursor(1 << 16);
    flow.chooseCustomizeRow();
    if (!flow.done()) {
        if (note != nullptr) {
            *note = "BEGIN didn't confirm";
        }
        return false;
    }
    out = flow.result();
    return true;
}

namespace {

/// The first topic of `kind` (and `arg`) on the open list, chosen the way a
/// number key chooses it.
bool chooseFirstTopic(Session& session, sim::TopicKind kind, std::string_view arg = {}) {
    const std::vector<sim::Topic>& topics = session.tavern().dialogue().topics();
    for (std::size_t i = 0; i < topics.size(); ++i) {
        if (topics[i].kind == kind && (arg.empty() || topics[i].arg == arg)) {
            session.chooseTopic(i);
            return true;
        }
    }
    return false;
}

}  // namespace

ShopLineResult buyAtCounter(Session& session, std::string_view keeperNotable,
                            std::string_view counterId, std::string_view itemId,
                            std::string* note, std::int32_t keepBack) {
    ShopLineResult out;
    const auto fail = [&](std::string why) {
        if (note != nullptr) {
            *note = std::move(why);
        }
        out.coinEnd = session.tavern().playerCoin();
        return out;
    };
    const std::int32_t item = session.tavern().items().indexOf(itemId);
    if (item < 0) {
        return fail("no item " + std::string(itemId));
    }
    out.coinStart = session.tavern().playerCoin();
    const sim::WardActor* keeper = nullptr;
    for (const sim::WardActor& actor : session.people().actors()) {
        if (actor.visible() && session.people().identity(actor.id).notableId == keeperNotable) {
            keeper = &actor;
            break;
        }
    }
    if (keeper == nullptr || !session.wardAtCounterNow(*keeper)) {
        return fail(std::string(keeperNotable) + " isn't at his counter");
    }
    const std::int32_t keeperId = keeper->id;
    const std::int32_t kx = keeper->x;
    const std::int32_t ky = keeper->y;
    const std::int32_t kband = keeper->band;
    // 1. THE WALK: to the nearest tile the talk key answers him from, on foot.
    bool there = false;
    sim::Angle look = 0;
    for (std::int32_t r = 1; r <= kStreetReachTiles && !there; ++r) {
        for (std::int32_t oy = -r; oy <= r && !there; ++oy) {
            for (std::int32_t ox = -r; ox <= r && !there; ++ox) {
                const std::int32_t sx = kx + ox;
                const std::int32_t sy = ky + oy;
                if ((ox == 0 && oy == 0) || !session.tiles().standable(sx, sy, kband)) {
                    continue;
                }
                look = cardinalToward(kx - sx, ky - sy);
                const sim::WardActor* addressed = addresseeFrom(session, sx, sy, kband, look);
                if (addressed == nullptr || addressed->id != keeperId) {
                    continue;
                }
                there = walkBodyTo(session, sx, sy, kband, 0, note);
            }
        }
    }
    if (!there) {
        return fail("couldn't walk to " + std::string(keeperNotable) + "'s counter");
    }
    turnTo(session, look, nullptr);
    session.stepMany(sim::MoveInput{}, 1);
    // 2. THE USE KEY, and SEE THE WARES.
    session.interact();
    out.chandler = session.talking() && session.wardTalkingTo() == keeperId;
    if (!out.chandler) {
        return fail("the use key didn't open a talk with " + std::string(keeperNotable));
    }
    out.wares = chooseFirstTopic(session, sim::TopicKind::Wares);
    for (const sim::Topic& topic : session.tavern().dialogue().topics()) {
        if (topic.kind == sim::TopicKind::BuyItem && topic.arg == itemId) {
            out.price = topic.payload;
        }
    }
    out.wares = out.wares && out.price > 0;
    if (!out.wares) {
        return fail("no " + std::string(itemId) + " on the shelf");
    }
    // The shelf row under the cursor (the left column), the way the arrows
    // put it there.
    const auto onShelfRow = [&] {
        if (!session.tradeOpen()) {
            return false;
        }
        if (session.tradeView().activeColumn != 0) {
            session.tradeSwapColumn();
        }
        const TradeViewState tv = session.tradeView();
        for (std::size_t i = 0; i < tv.shopRows.size(); ++i) {
            if (tv.shopRows[i].itemId == itemId) {
                const int want = static_cast<int>(i);
                for (int n = 0; n < 64 && session.tradeView().leftCursor != want; ++n) {
                    session.tradeMoveCursor(session.tradeView().leftCursor < want ? 1 : -1);
                }
                return session.tradeView().leftCursor == want;
            }
        }
        return false;
    };
    const std::int32_t carried = session.tavern().kit().count(item);
    const std::int32_t keeperCoin = session.people().byId(keeperId)->coin;
    const std::int32_t stockBefore =
        session.tavern().shopStock().stockOf(std::string(counterId), std::string(itemId));
    const auto boughtOne = [&] { return session.tavern().kit().count(item) == carried + 1; };
    // SHORT (with the night's bed held back)? 1. HAGGLE: H on the row and
    // name what the purse can spare; say it again while he's still talking;
    // on his last round of patience, the whole purse. Take his number the
    // moment it's one the purse can spare.
    if (out.coinStart - keepBack < out.price && onShelfRow() && session.tradeOpenHaggle()) {
        out.haggled = true;
        for (int round = 0; round < 8 && session.haggling() && !boughtOne(); ++round) {
            const std::int32_t purse = session.tavern().playerCoin();
            const std::int32_t spare = std::max(1, purse - keepBack);
            const std::int32_t asking = session.tradeView().asking;
            out.haggleAsk = asking;
            if (asking > 0 && asking <= spare) {
                session.takeAskingPrice();
                break;
            }
            const bool lastRound = session.tradeView().patience <= 1;  // the bar on the page
            const std::int32_t name = lastRound ? purse : spare;
            session.adjustOffer(name - session.haggleOffer());
            out.haggleOffer = session.haggleOffer();
            session.makeOffer();
        }
        out.boughtLine = session.lastMessage();
    }
    // SHORT STILL? 2. It's a pawnshop: across to the pack column and sell him
    // something carried and not worn -- the cheapest that covers the gap, or
    // the dearest if none does.
    for (int sale = 0; sale < 4 && !boughtOne() && session.tavern().playerCoin() < out.price &&
                       session.tradeOpen() && session.tradeView().counterBuys;
         ++sale) {
        const TradeViewState tv = session.tradeView();
        const std::int32_t gap = out.price - session.tavern().playerCoin();
        int best = -1;
        for (std::size_t i = 0; i < tv.packRows.size(); ++i) {
            const TradeRow& row = tv.packRows[i];
            const std::int32_t idx = session.tavern().items().indexOf(row.itemId);
            if (row.refused || row.price <= 0 || row.itemId == itemId ||
                (idx >= 0 && session.tavern().kit().isWorn(idx))) {
                continue;
            }
            if (best < 0) {
                best = static_cast<int>(i);
                continue;
            }
            const TradeRow& was = tv.packRows[static_cast<std::size_t>(best)];
            const bool covers = row.price >= gap;
            const bool wasCovers = was.price >= gap;
            if ((covers && (!wasCovers || row.price < was.price)) ||
                (!covers && !wasCovers && row.price > was.price)) {
                best = static_cast<int>(i);
            }
        }
        if (best < 0) {
            break;
        }
        if (tv.activeColumn != 1) {
            session.tradeSwapColumn();
        }
        for (int n = 0; n < 64 && session.tradeView().rightCursor != best; ++n) {
            session.tradeMoveCursor(session.tradeView().rightCursor < best ? 1 : -1);
        }
        const std::int32_t before = session.tavern().playerCoin();
        (void)session.tradeCommit();
        const std::int32_t got = session.tavern().playerCoin() - before;
        if (got <= 0) {
            break;
        }
        out.sold = true;
        out.offer += got;
        out.soldLine += (out.soldLine.empty() ? "" : "; ") +
                        tv.packRows[static_cast<std::size_t>(best)].name + " for " +
                        std::to_string(got) + "C";
    }
    // 3. ENTER on the row at his price, if the haggle didn't already close it.
    if (!boughtOne()) {
        if (session.tavern().playerCoin() < out.price) {
            return fail("the purse is " + std::to_string(session.tavern().playerCoin()) +
                        "C, the " + std::string(itemId) + " is " + std::to_string(out.price) +
                        "C" +
                        (out.haggled ? ", he wouldn't come down past " +
                                           std::to_string(out.haggleAsk) + "C"
                                     : std::string()) +
                        (out.sold ? ", after selling " + out.soldLine : ", nothing to sell"));
        }
        if (onShelfRow()) {
            (void)session.tradeCommit();
        } else {
            (void)chooseFirstTopic(session, sim::TopicKind::BuyItem, itemId);
        }
        out.boughtLine = session.lastMessage();
    }
    // What it cost, from the purse: the list price, or the haggled one.
    const std::int32_t paid = out.coinStart + out.offer - session.tavern().playerCoin();
    out.bought =
        boughtOne() && paid > 0 && paid <= out.price &&
        session.tavern().shopStock().stockOf(std::string(counterId), std::string(itemId)) ==
            stockBefore - 1 &&
        session.people().byId(keeperId)->coin == keeperCoin + paid - out.offer;
    out.price = paid;
    out.coinEnd = session.tavern().playerCoin();
    if (!out.bought) {
        return fail("the counter didn't sell it: " + out.boughtLine);
    }
    return out;
}

SurfaceHourResult playFightCastRest(Session& session) {
    SurfaceHourResult out;
    // 0. BACK TO THE GULL ON FOOT, in at the door to the stair's foot.
    {
        std::string why;
        if (!walkBodyTo(session, sim::gull::kStairX, sim::gull::kStairY, sim::gull::kGroundBand,
                        1, &why)) {
            out.note = "couldn't walk back to the Gull: " + why;
        }
    }
    // 1. A RAT ON THE GULL'S SKIRTING (vermin are out from 23:00 to 11:00),
    //    and the worn blade on it until a blow lands. The ward pays for these;
    //    no crime in it.
    for (int attempt = 0; attempt < 6 && !out.swingLanded; ++attempt) {
        const sim::Actor* rat = nullptr;
        for (const sim::Actor& actor : session.tavern().actors()) {
            if (actor.role() == sim::ActorRole::Vermin && actor.present() &&
                !sim::isFloored(actor.activity())) {
                rat = &actor;
                break;
            }
        }
        if (rat == nullptr) {
            out.note = "no rat on the skirting";
            break;
        }
        const std::int32_t ratId = rat->id();
        for (int swing = 0; swing < 10 && !out.swingLanded; ++swing) {
            const sim::Actor* still = session.tavern().actorById(ratId);
            if (still == nullptr || !still->present()) {
                break;
            }
            const std::int32_t hpBefore = still->hp();
            if (!closeOnAndFace(session, ratId)) {
                break;
            }
            tap(session, nullptr);
            ++out.swings;
            const sim::Actor* struck = session.tavern().actorById(ratId);
            out.swingLanded = struck != nullptr && (struck->hp() < hpBefore ||
                                                     sim::isFloored(struck->activity()));
            out.swingLine = session.lastMessage();
            idle(session, sim::kSwingRecoverySteps + 1, nullptr);
        }
    }
    // 2. THE LINK: Knit the Skin, the crafting every new game starts with,
    //    cast with the key. A slip is a real roll: wait out its cooldown and
    //    try again, the way a player would.
    for (int attempt = 0; attempt < 4 && !out.cast; ++attempt) {
        for (int n = 0; n < 7200 && session.tavern().castCooldownLeft() > 0; ++n) {
            idle(session, 1, nullptr);
        }
        const std::int32_t windBefore = session.tavern().playerFatigue().currentFine();
        session.castEquipped();
        ++out.casts;
        out.castLine = session.lastMessage();
        out.cast = session.tavern().castCooldownLeft() > 0 &&
                   session.tavern().playerFatigue().currentFine() < windBefore &&
                   out.castLine.find("SLIPS") == std::string::npos;
    }
    idle(session, 10, nullptr);
    // 3. A BED. Master Venn lets the first room; up the stair to its foot, the
    //    use key, and the waking hour on the sleep page.
    if (speakTo(session, "Master Venn")) {
        (void)pick(session, sim::TopicKind::Buy);
        out.rentLine = session.lastMessage();
    }
    session.closeConversation();
    out.rented = session.tavern().rentedRoom() >= 0;
    if (out.rented) {
        walkToTile(session, sim::gull::kStairX, sim::gull::kStairY);
        climbAndLand(session);
        const sim::gull::GuestRoom& room = sim::gull::kRooms[0];
        walkToTile(session, room.standX, room.standY);
        out.hpBeforeRest = session.tavern().playerHp();
        const std::int32_t before = session.timeOfDay();
        session.interact();
        const bool bedPage = session.waitOpen() && session.waitSleeping();
        if (bedPage) {
            session.chooseWaitRow(1);  // two hours
        }
        out.rested = bedPage && session.timeOfDay() != before &&
                     session.tavern().playerHp() == session.tavern().playerHpMax();
        out.restLine = session.lastMessage();
        // And back down the stair, on foot, to the taproom floor.
        comeDownstairs(session);
    }
    return out;
}

// --- the playthrough ------------------------------------------------------------

PlaythroughResult runPlaythroughLine(const SessionConfig& baseConfig,
                                     const PlaythroughShutter& onBeat) {
    PlaythroughResult out;
    constexpr std::uint64_t kFixedStamp = 1767268800;

    auto record = [&](std::string name, bool ok, std::string detail, const Session* snap) {
        bool shotOk = true;
        if (ok && snap != nullptr && onBeat) {
            shotOk = onBeat(*snap, name);
        }
        out.beats.push_back(PlaythroughBeat{std::move(name), ok && shotOk, std::move(detail)});
    };

    // --- 1. CREATION + OPENING ON THE CASE ----------------------------------
    SessionConfig surfaceCfg = baseConfig;
    if (surfaceCfg.contentDir.empty()) {
        surfaceCfg.contentDir = content::contentDir();
    }
    surfaceCfg.world = "docks_surface";
    surfaceCfg.timeOfDay = 8 * 3600;
    surfaceCfg.timeOfDayGiven = true;
    surfaceCfg.openingPage = true;
    surfaceCfg.grantStarterSpells = true;

    // R3: THE CREATION SCREEN, PRESSED THROUGH. The DEVIN quick start's card,
    // ENTER, BEGIN -- CreationFlow, the screen a new game opens on -- and its
    // confirmed result handed to the Session the way run_client hands it.
    CreationResult chosen;
    std::string createWhy;
    const bool created = pressThroughCreation(surfaceCfg.contentDir, "devin", chosen, &createWhy);
    Session session(surfaceCfg);
    if (created) {
        applyCreationResult(session, chosen);
        // The Character tile up, so 01-creation.png shows the sheet BEGIN made.
        session.toggleCharacter();
    }
    settleForShot(session, 12);
    record("01-creation", created && chosen.originId == "devin" && session.characterOpen(),
           created ? ("pressed through the DEVIN card and BEGIN; " + chosen.name +
                      "'s sheet applied, character tile open")
                   : ("creation: " + createWhy),
           &session);

    // --- 2. EXPLORING + TALKING ---------------------------------------------
    // Put the Character tile down, take a step forward, then talk to a street actor.
    session.toggleCharacter();
    sim::MoveInput stepForward;
    stepForward.forward = 1;
    session.stepMany(stepForward, 12);
    const bool closedOnWalk = !session.casebookOpen();
    const StreetLineResult spoke = runStreetLine(session, "hand", 0);
    settleForShot(session, 16);
    record("02-talk", closedOnWalk && spoke.opened && session.talking(),
           spoke.opened ? ("spoke to " + spoke.name) : "no street speaker found", &session);
    session.closeConversation();

    // --- 3. TRADING + EQUIPPING ---------------------------------------------
    // R3: BOUGHT, NOT GRANTED. A fresh DEVIN carries 40C. Fenner's cutlass
    // tickets at 43C (a haggle that holds the room's price back gets him to
    // 36C), and a night's room at the Gull is 12C -- a fresh MC can't have
    // both. So the
    // blade is Brann's knife off the chandlery shelf (shops.json), the same
    // one-handed edged swing as the cutlass (items.json: same class, same
    // damage, the same grip timing), bought with the purse's own coin and
    // the room's price held back. The body walks there, SEE THE WARES, the
    // row, ENTER, and it's worn.
    std::string shopWhy;
    const ShopLineResult shop = buyAtCounter(session, "brann", "branns", "knife", &shopWhy,
                                             session.tavern().roomPriceForPlayer());
    session.closeConversation();
    const std::int32_t bladeIdx = session.tavern().items().indexOf("knife");
    bool equipped = false;
    if (shop.bought && bladeIdx >= 0) {
        equipped = session.tavern().wearItem(bladeIdx).result == sim::ServiceResult::Served;
    }
    settleForShot(session, 16);
    record("03-trade-equip", shop.bought && equipped,
           shop.bought ? ("bought the knife off Brann's shelf for " +
                          std::to_string(shop.price) + "C" +
                          (shop.haggled ? " haggled" : "") + " (purse " +
                          std::to_string(shop.coinStart) + " -> " +
                          std::to_string(shop.coinEnd) + "), worn")
                       : ("shop: " + shopWhy),
           &session);

    // --- 4. FIGHTING + CASTING + RESTING ------------------------------------
    // R3: a blow that lands, a link that opens, and a night in a let bed --
    // not a wait.
    const SurfaceHourResult hour = playFightCastRest(session);
    settleForShot(session, 16);
    record("04-fight-cast-rest", hour.swingLanded && hour.cast && hour.rented && hour.rested,
           "swing " + std::string(hour.swingLanded ? "landed" : "MISSED") + " (" +
               hour.swingLine + "); link " + (hour.cast ? "opened" : "FAILED") + " (" +
               hour.castLine + "); bed " + (hour.rested ? "slept" : "NOT SLEPT") + " (" +
               hour.restLine + ")" + (hour.note.empty() ? "" : "; " + hour.note),
           &session);

    // --- 5. MID-RUN SAVE + RELOAD INTO FRESH SESSION ------------------------
    const std::filesystem::path saveDir =
        std::filesystem::temp_directory_path() / "granadad-playthrough-saves";
    std::error_code ec;
    std::filesystem::remove_all(saveDir, ec);
    std::filesystem::create_directories(saveDir, ec);
    session.setSaveContext(saveDir, [] { return kFixedStamp; });

    out.hashBeforeReload = session.simHash();
    std::string why;
    const std::vector<std::uint8_t> saveBytes = session.encodeSave(kFixedStamp, &why);
    out.saveBytes = saveBytes.size();
    const std::filesystem::path slotFile = saveSlotPath(saveDir, 1);
    std::unique_ptr<Session> reloaded;
    if (!saveBytes.empty() && writeSaveAtomically(slotFile, saveBytes, &why)) {
        reloaded = Session::loadSaveFile(surfaceCfg, slotFile, &why);
    }
    if (reloaded != nullptr) {
        out.hashAfterReload = reloaded->simHash();
    }
    const bool reloadOk = reloaded != nullptr && out.hashAfterReload == out.hashBeforeReload;
    if (reloadOk) {
        settleForShot(*reloaded, 12);
    }
    record("05-save-reload", reloadOk,
           reloadOk ? ("same-hash reload (" + std::to_string(out.saveBytes) + " B)")
                    : ("reload failed: " + why),
           reloaded.get());

    // Continue on the RELOADED session (or abort cleanly if reload failed).
    if (!reloadOk) {
        out.ok = false;
        out.summary = "playthrough failed at 05-save-reload";
        return out;
    }

    // THE TRAIL, WALKED. The bloodletter trail on foot, lead to lead, the
    // same walk-and-press-Q the --trail line makes (scripted::runTrailLine):
    // the Drowned Hold ends it and turns the-outfall back around, and the walk
    // goes on to the outfall to read it again. Nothing's set on the book here.
    (void)scripted::runTrailLine(*reloaded, "outfall");
    const bool seamOpened = reloaded->canEnterOutfall();

    // --- 6. ON FOOT TO THE SAWN GRATE, AND THROUGH IT -------------------------
    std::string walkWhy;
    const bool atGrate =
        seamOpened && walkBodyTo(*reloaded, sim::outfall::kSurfaceOutfallX,
                                 sim::outfall::kSurfaceOutfallY, sim::docks::kBandQuayside,
                                 2, &walkWhy);
    reloaded->interact();
    std::unique_ptr<Session> dungeonPtr = reloaded->executeWorldTransition(surfaceCfg);
    if (dungeonPtr == nullptr) {
        record("06-dungeon-entry", false,
               atGrate ? "the grate didn't open" : ("couldn't walk to the grate: " + walkWhy),
               nullptr);
        out.ok = false;
        out.summary = "playthrough failed at 06-dungeon-entry";
        return out;
    }
    Session& dungeon = *dungeonPtr;
    const bool carriedBlade =
        bladeIdx >= 0 && dungeon.tavern().kit().count(bladeIdx) >= 1 &&
        dungeon.tavern().kit().worn(sim::ItemSlot::Hand) == bladeIdx;
    turnTo(dungeon, sim::kFacingSouth, nullptr);
    dungeon.tavern().lowerPlayerHands();
    settleForShot(dungeon, 16);
    record("06-dungeon-entry",
           seamOpened && atGrate && carriedBlade && dungeon.inOutfallDungeon() &&
               dungeon.dungeon().entered(),
           "walked the trail and the quay to the sawn grate; into the Grate Arm with Brann's knife",
           &dungeon);

    // --- 7. THE HOLDOUT, DOWN THE STAIR, THE PARLOUR -------------------------
    // Every move from here to Merle's lift is the body's own legs (walkBodyTo):
    // no placement anywhere. The stair's taken with the use key.
    //
    // PHASE 15 G3: AND EVERY FIGHT IS FOUGHT ON DEVIN'S OWN SHEET. The top-up
    // before each leg is gone. The Old Stone is crossed the way it's laid out
    // (clearOldStone: the door-keeper drawn to the stair end, the two at the
    // glowstone taken from behind), hurt is mended where anybody can mend --
    // the crew's bedroll, the Parlour's basin -- and each boss is a duel
    // fought with the guard (fightBoss). test_outfall_fight.cpp proves the
    // same run survives on a fresh MC's hit points. The Flame is Gabri's
    // ember, put in his hand at the bars -- the use key opens it, once the
    // Thin Fellow's worn down.
    bool walked = walkBodyTo(dungeon, sim::outfall::kHoldoutX, sim::outfall::kHoldoutY,
                             sim::outfall::kLevel1Band, 2, &walkWhy);
    dungeon.interact();
    walked = walked && walkBodyTo(dungeon, sim::outfall::kStairTileX, sim::outfall::kStairTileY,
                                  sim::outfall::kLevel2Band, 0, &walkWhy);
    walked = walked && clearOldStone(dungeon, &walkWhy);
    if (walked && dungeon.tavern().playerHp() < dungeon.tavern().playerHpMax()) {
        walked = restBelowAt(dungeon, false, &walkWhy);
    }
    walked = walked && walkBodyTo(dungeon, sim::outfall::kThinFellowX + 2,
                                  sim::outfall::kThinFellowY, sim::outfall::kLevel2Band, 1,
                                  &walkWhy);
    turnTo(dungeon, sim::kFacingWest, nullptr);
    settleForShot(dungeon, 8);
    dungeon.interact();
    const bool parlourStarted =
        walked && dungeon.dungeon().thinFellowState() == sim::DungeonBossState::Fighting;
    settleForShot(dungeon, 16);
    record("07-dungeon-parlour", parlourStarted,
           walked ? "walked the Grate Arm, the Holdout and down the stair; the Old Stone's "
                    "knives fought on Devin's own blood; the Thin Fellow confronted in the "
                    "Parlour"
                  : ("the walk down stopped: " + walkWhy),
           &dungeon);

    // The duel: steel, which won't finish him, till he's worn; then Gabri's
    // ember in his face.
    std::string fightWhy;
    (void)fightBoss(dungeon, true, &fightWhy);
    dungeon.examine();  // Tam Sedge's skin.
    // The case closes HERE, in the Parlour.
    const bool thinSettled =
        dungeon.dungeon().thinFellowState() == sim::DungeonBossState::Settled &&
        dungeon.dungeon().sleeveKnifeDropped() && dungeon.casebook().closed();

    // --- 8. MERLE AT HIS LIFT FLOOR ------------------------------------------
    dungeon.tavern().lowerPlayerHands();
    walked = true;
    if (dungeon.tavern().playerHp() < dungeon.tavern().playerHpMax()) {
        walked = restBelowAt(dungeon, false, &walkWhy);
    }
    walked = walked && walkBodyTo(dungeon, sim::outfall::kMerleX + 1, sim::outfall::kMerleY + 3,
                                  sim::outfall::kLevel2Band, 0, &walkWhy);
    faceTile(dungeon, sim::outfall::kMerleX, sim::outfall::kMerleY, nullptr);
    dungeon.body().setPitch(-1200);
    settleForShot(dungeon, 8);
    dungeon.interact();
    const bool merleStarted =
        walked && dungeon.dungeon().merleState() == sim::DungeonBossState::Fighting;
    settleForShot(dungeon, 16);
    record("08-dungeon-merle", thinSettled && merleStarted,
           walked ? (thinSettled ? "Thin Fellow marked, sleeve_knife, case closed; walked to "
                                   "Merle's floor"
                                 : ("the Parlour's duel: " + fightWhy))
                  : ("the walk to Merle stopped: " + walkWhy),
           &dungeon);

    dungeon.body().setPitch(0);
    (void)fightBoss(dungeon, false, &fightWhy);    const std::int32_t ringIdx = dungeon.tavern().items().indexOf("ring_of_illusion");
    const std::int32_t knifeIdx = dungeon.tavern().items().indexOf("sleeve_knife");
    bool woreRingAndGuise = false;
    if (ringIdx >= 0 && dungeon.tavern().kit().count(ringIdx) >= 1) {
        (void)dungeon.tavern().wearItem(ringIdx);
        std::string guiseLine;
        woreRingAndGuise = dungeon.tavern().setGuise(sim::Guise::Watchman, &guiseLine);
    }

    // Onto the lift floor and up into Merle's boathouse, carrying the ring and
    // the sleeve-knife -> Epilogue -> Credits.
    walked = walkBodyTo(dungeon, sim::outfall::kExitTileX, sim::outfall::kExitTileY,
                        sim::outfall::kLevel2Band, 1, &walkWhy);
    dungeon.interact();
    std::unique_ptr<Session> surfaceEndPtr = dungeon.executeWorldTransition(surfaceCfg);
    if (surfaceEndPtr == nullptr) {
        record("09-epilogue", false,
               walked ? "the lift didn't open" : ("the walk to the lift stopped: " + walkWhy),
               nullptr);
        out.ok = false;
        out.summary = "playthrough failed at 09-epilogue";
        return out;
    }
    Session& surfaceEnd = *surfaceEndPtr;
    const bool carriedArtifactsBack =
        !surfaceEnd.inOutfallDungeon() &&
        surfaceEnd.body().tileX() == sim::outfall::kMerleFloorX &&
        surfaceEnd.body().tileY() == sim::outfall::kMerleFloorY &&
        ringIdx >= 0 && surfaceEnd.tavern().kit().count(ringIdx) >= 1 &&
        knifeIdx >= 0 && surfaceEnd.tavern().kit().count(knifeIdx) >= 1 &&
        surfaceEnd.tavern().presentedGuise() == sim::Guise::Watchman;
    const bool epilogueUp = surfaceEnd.epilogueOpen() && woreRingAndGuise && carriedArtifactsBack;
    settleForShot(surfaceEnd, 16);
    record("09-epilogue", epilogueUp,
           "returned to Docks carrying Ring & sleeve_knife as Watchman; Epilogue open",
           &surfaceEnd);

    for (int i = 0; i < 16 && surfaceEnd.epilogueOpen(); ++i) {
        surfaceEnd.choosePause();
    }
    const bool creditsUp = surfaceEnd.creditsOpen();
    settleForShot(surfaceEnd, 16);
    record("10-credits", creditsUp, "Credits open over Docks with Continue / New Game", &surfaceEnd);

    // Choose CONTINUE IN THE DISTRICT -> standing back on docks_surface!
    surfaceEnd.choosePause();
    const bool continued = !surfaceEnd.pauseOpen() && surfaceEnd.epilogueSeen() &&
                           !surfaceEnd.inOutfallDungeon() && carriedArtifactsBack;

    int landed = 0;
    for (const PlaythroughBeat& beat : out.beats) {
        if (beat.ok) {
            ++landed;
        }
    }
    out.ok = continued && landed == static_cast<int>(out.beats.size());
    out.summary = "playthrough " + std::to_string(landed) + "/" +
                  std::to_string(out.beats.size()) + " beats, save=" +
                  std::to_string(out.saveBytes) + "B, sameHash=" +
                  (reloadOk ? "yes" : "NO") + ", continued=" + (continued ? "yes" : "NO");
    std::filesystem::remove_all(saveDir, ec);
    return out;
}

}  // namespace granadad::render
