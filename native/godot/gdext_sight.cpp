// Creeping and who can see who (godot/game/street.gd): the noise and light
// rules, the notice rule, a hand in a coat, and the street's eyes worked out
// here and not off the cell's physics. The cell says which square everybody's
// stood on (the map's own squares, sim_map.gd's near()) and which way they
// face, and gets back who can see you, how far off they are and whether
// you're in front of them. Line of sight is sight.hpp's, over the map
// load_map was given. With no map there's nothing known to be in the way,
// and the line is open.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

// stealth_rules() -> [walking, running, crouch walking, crouch speed %, fade steps,
//                     witness range tiles, witness reach tiles, noon light, indoor sky %,
//                     a pick's probe]
// The noise a body makes moving each way, what crouching does to the walk, and
// how far off a witness can be (stealth.hpp, tavern.hpp).
void stealthRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {sim::kNoiseWalking, sim::kNoiseRunning, sim::kNoiseCrouchWalking,
                  sim::kCrouchSpeedPercent, sim::kNoiseFadeSteps, sim::Tavern::kWitnessRangeTiles,
                  sim::Tavern::kWitnessReachTiles, sim::ambientLight(43200), sim::kIndoorSkyPercent, sim::kProbeNoise});
}

// sky_light(second_of_day, indoors) -> 0..100, the sky alone on a body at that
// second, a quarter of it under a roof. The lamps are the caller's.
void skyLight(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    std::int32_t sky = sim::ambientLight(smallArg(args, 0));
    if (intArg(args, 1) != 0) {
        sky = (sky * sim::kIndoorSkyPercent) / 100;
    }
    intRet(ret, sky);
}

// notice(distance_q8, sight_line, ahead, light, noise, sneak, crouched, alert)
//   -> [read, cover, noise, seen]
// The sim's one rule for whether somebody made you out (noticeOf). `ahead` is
// whether you're in front of them; the rest are its own inputs, as it takes them.
// No room noise yet -- the street has no din to give it -- and eight is as many
// as a call takes.
void notice(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::NoticeInput in;
    in.distanceQ8 = smallArg(args, 0);
    in.lineOfSight = intArg(args, 1) != 0;
    in.observerFacing = 0;
    in.bearingToBody = intArg(args, 2) != 0 ? 0 : sim::kTurnHalf;
    in.light = smallArg(args, 3);
    in.noise = smallArg(args, 4);
    in.sneakLevel = smallArg(args, 5);
    in.stance = intArg(args, 6) != 0 ? sim::Stance::Crouched : sim::Stance::Upright;
    in.alert = intArg(args, 7) != 0;
    const sim::Notice n = sim::noticeOf(in);
    intsRet(ret, {n.read, n.cover, n.noise, n.seen ? 1 : 0});
}

// lift(craft, wits, read, cover, purse) -> [caught, lifted, pieces]
// A hand in somebody's coat, by the room's own rule (tavern.hpp's liftOutcome): your
// CRACKSMANSHIP against their STREETWISE, moved a bounded way by whether they had you
// (notice()'s read and cover, for them). Not caught, and you come away with `lifted`
// of their purse and what a purse has in it that isn't coin.
void lift(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::LiftOutcome out = sim::liftOutcome(smallArg(args, 0), smallArg(args, 1), smallArg(args, 2),
                                                  smallArg(args, 3), std::max(0, smallArg(args, 4)));
    intsRet(ret, {out.caught ? 1 : 0, out.lifted, out.caught ? 0 : sim::kLiftPieces});
}

// map_at(x, y, z) -> 1
// The cell's square that the map's first one is (SimMap.origin). Squares given
// below are the cell's own, and this lines them up with the map's.
void mapAt(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.originX = smallArg(args, 0);
    s.originY = smallArg(args, 1);
    s.originZ = smallArg(args, 2);
    intRet(ret, 1);
}

constexpr std::int64_t kMostBodies = 4096;

// bodies_clear() -> 0. Nobody's anywhere till they're put.
void bodiesClear(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    for (Sim::Body& b : s.bodies) {
        b.here = false;
    }
    intRet(ret, 0);
}

Sim::Body bodyOf(const GDExtensionConstTypePtr* args, int first) {
    Sim::Body b;
    b.x = smallArg(args, first);
    b.y = smallArg(args, first + 1);
    b.z = smallArg(args, first + 2);
    b.here = true;
    return b;
}

bool onMap(const Sim& s, const Sim::Body& b) {
    const std::int64_t x = static_cast<std::int64_t>(b.x) - s.originX;
    const std::int64_t y = static_cast<std::int64_t>(b.y) - s.originY;
    const std::int64_t z = static_cast<std::int64_t>(b.z) - s.originZ;
    return s.inside(x, y, z) && s.tiles->standable(static_cast<std::int32_t>(x) + kPad,
                                                   static_cast<std::int32_t>(y) + kPad,
                                                   static_cast<std::int32_t>(z) + kPad);
}

// body_put(i, x, y, z, facing) -> 1 if that square is a floor of the map, else 0
// Somebody of the cell's, by their place in its list, stood on a square and
// facing a binary angle (angle.hpp: 0 north, which is -y, rising clockwise).
// Put either way: off the map they're still somewhere.
void bodyPut(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t i = intArg(args, 0);
    if (i < 0 || i >= kMostBodies) {
        intRet(ret, 0);
        return;
    }
    if (static_cast<std::size_t>(i) >= s.bodies.size()) {
        s.bodies.resize(static_cast<std::size_t>(i) + 1);
    }
    Sim::Body b = bodyOf(args, 1);
    b.facing = static_cast<sim::Angle>(intArg(args, 4) & (sim::kTurnFull - 1));
    s.bodies[static_cast<std::size_t>(i)] = b;
    intRet(ret, onMap(s, b) ? 1 : 0);
}

// player_put(x, y, z) -> 1 if that square is a floor of the map, else 0
void playerPut(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.player = bodyOf(args, 0);
    intRet(ret, onMap(s, s.player) ? 1 : 0);
}

// The line between two of the cell's squares, over the map. Open with no map,
// or with either end off it.
bool lineBetween(const Sim& s, const Sim::Body& a, const Sim::Body& b) {
    if (s.tiles == nullptr) {
        return true;
    }
    const auto at = [&](const Sim::Body& o, std::int32_t& x, std::int32_t& y, std::int32_t& z) {
        const std::int64_t lx = static_cast<std::int64_t>(o.x) - s.originX;
        const std::int64_t ly = static_cast<std::int64_t>(o.y) - s.originY;
        const std::int64_t lz = static_cast<std::int64_t>(o.z) - s.originZ;
        if (!s.inside(lx, ly, lz)) {
            return false;
        }
        x = static_cast<std::int32_t>(lx) + kPad;
        y = static_cast<std::int32_t>(ly) + kPad;
        z = static_cast<std::int32_t>(lz) + kPad;
        return true;
    };
    std::int32_t ax = 0, ay = 0, az = 0, bx = 0, by = 0, bz = 0;
    if (!at(a, ax, ay, az) || !at(b, bx, by, bz)) {
        return true;
    }
    return sim::sightOverGround(*s.tiles, ax, ay, az, bx, by, bz);
}

struct Sighting {
    bool line = false;
    bool ahead = false;
    std::int32_t distanceQ8 = 0;
    sim::Angle bearing = 0;
};

// What somebody stood at `who` makes of the player: the line, whether the
// player's in the half they face (stealth.hpp's own arc), and how far.
Sighting sightingOf(const Sim& s, const Sim::Body& who) {
    Sighting out;
    const std::int32_t dx = s.player.x - who.x;
    const std::int32_t dy = s.player.y - who.y;
    out.line = lineBetween(s, who, s.player);
    out.bearing = sim::bearingTo(who.x, who.y, s.player.x, s.player.y);
    out.ahead = (dx == 0 && dy == 0) || sim::withinArc(who.facing, out.bearing, sim::kNoticeArc);
    out.distanceQ8 = sim::squaresApartQ8(dx, dy);
    return out;
}

// look(squares) -> [i, distance_q8, ahead, i, distance_q8, ahead, ...]
// Everybody put who's within `squares` of the player, straight across, and has
// a line to them: nearest first, the cell's order between two as near.
void look(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t reach = smallArg(args, 0);
    struct Seen {
        std::int32_t i;
        std::int32_t distanceQ8;
        bool ahead;
    };
    std::vector<Seen> seen;
    for (std::size_t i = 0; i < s.bodies.size(); ++i) {
        const Sim::Body& b = s.bodies[i];
        if (!b.here || !s.player.here ||
            !sim::withinSquares(s.player.x - b.x, s.player.y - b.y, reach)) {
            continue;
        }
        const Sighting v = sightingOf(s, b);
        if (v.line) {
            seen.push_back({static_cast<std::int32_t>(i), v.distanceQ8, v.ahead});
        }
    }
    std::stable_sort(seen.begin(), seen.end(), [](const Seen& a, const Seen& b) {
        return a.distanceQ8 < b.distanceQ8;
    });
    std::vector<std::int64_t> out;
    out.reserve(seen.size() * 3);
    for (const Seen& e : seen) {
        out.push_back(e.i);
        out.push_back(e.distanceQ8);
        out.push_back(e.ahead ? 1 : 0);
    }
    intsRet(ret, out);
}

// sighting(i) -> [line, ahead, distance_q8], or empty if nobody's put at i
// One of them, however far off.
void sighting(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t i = intArg(args, 0);
    if (i < 0 || static_cast<std::size_t>(i) >= s.bodies.size() ||
        !s.bodies[static_cast<std::size_t>(i)].here || !s.player.here) {
        intsRet(ret, std::vector<std::int64_t>{});
        return;
    }
    const Sighting v = sightingOf(s, s.bodies[static_cast<std::size_t>(i)]);
    intsRet(ret, {v.line ? 1 : 0, v.ahead ? 1 : 0, v.distanceQ8});
}

// notice_by(i, light, noise, sneak, crouched, alert)
//   -> [read, cover, noise, seen, line, ahead, distance_q8], or empty
// notice(), with the distance, the line and which way they face out of who's
// where here rather than handed in.
void noticeBy(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t i = intArg(args, 0);
    if (i < 0 || static_cast<std::size_t>(i) >= s.bodies.size() ||
        !s.bodies[static_cast<std::size_t>(i)].here || !s.player.here) {
        intsRet(ret, std::vector<std::int64_t>{});
        return;
    }
    const Sim::Body& who = s.bodies[static_cast<std::size_t>(i)];
    const Sighting v = sightingOf(s, who);
    sim::NoticeInput in;
    in.distanceQ8 = v.distanceQ8;
    in.lineOfSight = v.line;
    in.observerFacing = who.facing;
    in.bearingToBody = (s.player.x == who.x && s.player.y == who.y) ? who.facing : v.bearing;
    in.light = smallArg(args, 1);
    in.noise = smallArg(args, 2);
    in.sneakLevel = smallArg(args, 3);
    in.stance = intArg(args, 4) != 0 ? sim::Stance::Crouched : sim::Stance::Upright;
    in.alert = intArg(args, 5) != 0;
    const sim::Notice n = sim::noticeOf(in);
    intsRet(ret, {n.read, n.cover, n.noise, n.seen ? 1 : 0, v.line ? 1 : 0, v.ahead ? 1 : 0,
                  v.distanceQ8});
}

// sight_line(x, y, z, to_x, to_y, to_z) -> 1 / 0
// Whether a body stood on one of the cell's squares can see one stood on the
// other, over the map. For whoever isn't one of the street's people (a foe).
void sightLine(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, lineBetween(s, bodyOf(args, 0), bodyOf(args, 3)) ? 1 : 0);
}

[[maybe_unused]] const bool added = addMethods({
    {"stealth_rules", stealthRules, Type::Ints, {}, {}},
    {"sky_light", skyLight, Type::Int, {Type::Int, Type::Int}, {"second", "indoors"}},
    {"notice", notice, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"distance_q8", "sight_line", "ahead", "light", "noise", "sneak", "crouched", "alert"}},
    {"lift", lift, Type::Ints, {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"craft", "wits", "read", "cover", "purse"}},
    {"map_at", mapAt, Type::Int, {Type::Int, Type::Int, Type::Int}, {"x", "y", "z"}},
    {"bodies_clear", bodiesClear, Type::Int, {}, {}},
    {"body_put", bodyPut, Type::Int,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"i", "x", "y", "z", "facing"}},
    {"player_put", playerPut, Type::Int, {Type::Int, Type::Int, Type::Int}, {"x", "y", "z"}},
    {"look", look, Type::Ints, {Type::Int}, {"squares"}},
    {"sighting", sighting, Type::Ints, {Type::Int}, {"i"}},
    {"notice_by", noticeBy, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"i", "light", "noise", "sneak", "crouched", "alert"}},
    {"sight_line", sightLine, Type::Int,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"x", "y", "z", "to_x", "to_y", "to_z"}},
});

}  // namespace
}  // namespace granadad::gdext
