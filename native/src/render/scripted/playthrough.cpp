// PHASE 15 (Lane C) -- scripted end-to-end playthrough (`--playthrough[=DIR]`).
#include "granadad/render/playthrough.hpp"

#include <algorithm>
#include <deque>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "granadad/content/content_dir.hpp"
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
                std::int32_t reach, std::string* note, std::vector<WalkTile>* trace) {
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

namespace {

/// He's this close to his swing: guard up and wait for it. A tap needs two
/// steps to land and leaves the hand busy ~15 more (Session::step's
/// combat-idle clause), so a swing is only started with more than this left.
constexpr std::int32_t kGuardLead = 20;

[[nodiscard]] std::int32_t tilesApart(std::int32_t ax, std::int32_t ay, std::int32_t bx,
                                      std::int32_t by) noexcept {
    const std::int32_t dx = ax > bx ? ax - bx : bx - ax;
    const std::int32_t dy = ay > by ? ay - by : by - ay;
    return dx > dy ? dx : dy;
}

void idle(Session& session, int steps, std::vector<WalkTile>* trace) {
    for (int i = 0; i < steps; ++i) {
        session.step(sim::MoveInput{});
        if (trace != nullptr) {
            trace->push_back(
                WalkTile{session.body().tileX(), session.body().tileY(), session.body().band()});
        }
    }
}

void faceTile(Session& session, std::int32_t x, std::int32_t y) {
    session.body().setYaw(sim::bearingTo(session.body().tileX(), session.body().tileY(), x, y));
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

}  // namespace

DuelOutcome duelFoe(Session& session, std::size_t foe, std::int32_t fallBackHp,
                    std::vector<WalkTile>* trace) {
    DuelOutcome out;
    const sim::PlayerBody& body = session.body();
    const auto foeNow = [&]() -> const sim::DungeonFoe& {
        return session.dungeon().foes()[foe];
    };
    const std::int32_t hpStart = session.tavern().playerHp();
    std::int32_t hpLast = hpStart;
    std::int32_t waited = 0;
    for (int round = 0; round < 4000; ++round) {
        const std::int32_t hp = session.tavern().playerHp();
        if (hp > hpLast) {
            // Up whole from nowhere: that was the revive, not a mend.
            out.putDown = true;
            out.note = "put down";
            break;
        }
        hpLast = hp;
        if (foeNow().down) {
            out.won = true;
            break;
        }
        if (hp <= fallBackHp) {
            out.note = "fell back at " + std::to_string(hp);
            break;
        }
        const sim::DungeonFoe& f = foeNow();
        if (f.band != body.band()) {
            out.note = "not on his band";
            break;
        }
        const std::int32_t mx = body.tileX() > f.x ? body.tileX() - f.x : f.x - body.tileX();
        const std::int32_t my = body.tileY() > f.y ? body.tileY() - f.y : f.y - body.tileY();
        if (mx + my > 1) {
            // He's up and coming: let him come, and don't walk onto his blade.
            const std::int32_t apart = tilesApart(body.tileX(), body.tileY(), f.x, f.y);
            if (f.awake && apart <= sim::outfall::kWakeTiles && waited < 240) {
                faceTile(session, f.x, f.y);
                session.setBlocking(apart <= 1 && f.swingIn <= kGuardLead);
                idle(session, 1, trace);
                ++waited;
                continue;
            }
            session.setBlocking(false);
            waited = 0;
            if (!walkBodyTo(session, f.x, f.y, f.band, 1, nullptr, trace)) {
                idle(session, 4, trace);
            }
            continue;
        }
        waited = 0;
        faceTile(session, f.x, f.y);
        if (foe == sim::outfall::kThinFellowFoe && session.dungeon().emberWouldCatch()) {
            session.setBlocking(false);
            session.interact();
            idle(session, 10, trace);
            continue;
        }
        const bool threat = f.awake && f.staggerIn == 0 && f.swingIn <= kGuardLead;
        if (threat) {
            // The wind-up: guard up and take it on the guard.
            session.setBlocking(true);
            ++out.guards;
            for (int n = 0; n < 150; ++n) {
                const sim::DungeonFoe& g = foeNow();
                if (g.down || !g.awake || g.staggerIn > 0 || g.swingIn > kGuardLead) {
                    break;
                }
                idle(session, 1, trace);
            }
            idle(session, 1, trace);
            session.setBlocking(false);
            continue;
        }
        session.setBlocking(false);
        tap(session, trace);
        ++out.swings;
        // The recovery, guard up the moment he winds up.
        for (int n = 0; n < 36 && !foeNow().down; ++n) {
            const sim::DungeonFoe& g = foeNow();
            session.setBlocking(g.awake && g.staggerIn == 0 && g.swingIn <= kGuardLead);
            idle(session, 1, trace);
        }
        session.setBlocking(false);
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
        faceTile(session, session.dungeon().foes()[keeper].x, session.dungeon().foes()[keeper].y);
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
                faceTile(session, f.x, f.y);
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
        faceTile(session, postX, postY);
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

    const sim::CompanionTemplate devin =
        sim::CompanionTemplate::load(surfaceCfg.contentDir, "devin");
    Session session(surfaceCfg);
    bool created = devin.loaded();
    if (created) {
        devin.applyStartingSkills(session.tavern().dialogue().skills());
        // Focus the Character tile so 01-creation.png shows Devin's sheet
        // (attributes, skills, and starting pack) while keeping the tiled Menu open.
        session.toggleCharacter();
    }
    settleForShot(session, 12);
    record("01-creation", created && session.characterOpen(),
           created ? "Devin sheet applied, character tile open" : "devin template missing",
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
    const ShopLineResult shop = runShopLine(session, "wares");
    const std::int32_t cutlassIdx = session.tavern().items().indexOf("cutlass");
    bool equipped = false;
    if (cutlassIdx >= 0) {
        (void)session.tavern().grantItem("cutlass", 1);
        equipped = session.tavern().wearItem(cutlassIdx).result == sim::ServiceResult::Served;
    }
    settleForShot(session, 16);
    record("03-trade-equip", shop.chandler && shop.wares && equipped,
           equipped ? "Brann's shelf open, cutlass worn" : "shop/equip failed", &session);
    session.closeConversation();

    // --- 4. FIGHTING + CASTING + RESTING ------------------------------------
    session.attackDown();
    session.stepMany(sim::MoveInput{}, 2);
    session.attackUp();
    session.stepMany(sim::MoveInput{}, 10);
    session.castEquipped();
    session.stepMany(sim::MoveInput{}, 10);
    const int hourBefore = session.timeOfDay();
    session.openWait(false);
    session.chooseWaitRow(1);  // +2 hours
    const bool waited = session.timeOfDay() != hourBefore;
    settleForShot(session, 16);
    record("04-fight-cast-rest", waited,
           waited ? "swung, cast, waited +2h" : "wait did not advance clock", &session);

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
    const bool carriedCutlass =
        cutlassIdx >= 0 && dungeon.tavern().kit().count(cutlassIdx) >= 1 &&
        dungeon.tavern().kit().worn(sim::ItemSlot::Hand) == cutlassIdx;
    dungeon.body().setYaw(sim::kFacingSouth);
    dungeon.tavern().lowerPlayerHands();
    settleForShot(dungeon, 16);
    record("06-dungeon-entry",
           seamOpened && atGrate && carriedCutlass && dungeon.inOutfallDungeon() &&
               dungeon.dungeon().entered(),
           "walked the trail and the quay to the sawn grate; into the Grate Arm with the cutlass",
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
    dungeon.body().setYaw(sim::kFacingWest);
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
    dungeon.body().setYaw(sim::bearingTo(dungeon.body().tileX(), dungeon.body().tileY(),
                                         sim::outfall::kMerleX, sim::outfall::kMerleY));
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
