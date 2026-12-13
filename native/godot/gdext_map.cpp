// The map and the way across it. A cell hands over the map it baked off its own
// collision (godot/game/sim_map.gd) and gets the sim's answers back: can a
// body stand here, where does this step end up, what's the route. Same
// TileQuery and PathFinder the rest of the sim walks on -- nothing in here
// has an opinion about movement.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

// load_map(size_x, size_y, size_z, forms) -> standable squares, or -1.
// `forms` is one TileForm a square, x fastest then y then z, level 0 lowest.
void loadMap(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t sx = intArg(args, 0);
    const std::int64_t sy = intArg(args, 1);
    const std::int64_t sz = intArg(args, 2);
    const GDExtensionConstTypePtr forms = args[3];
    std::int64_t count = 0;
    marshal.bytesSize(const_cast<GDExtensionTypePtr>(forms), nullptr, &count, 0);

    s.finder.reset();
    s.tiles.reset();
    s.world.reset();
    s.sizeX = s.sizeY = s.sizeZ = 0;
    s.found = false;
    s.route.clear();

    const std::int64_t chunksX = (sx + 2 * kPad + content::kChunkSizeX - 1) / content::kChunkSizeX;
    const std::int64_t chunksY = (sy + 2 * kPad + content::kChunkSizeY - 1) / content::kChunkSizeY;
    const std::int64_t chunksZ = (sz + kPad + content::kChunkSizeZ - 1) / content::kChunkSizeZ;
    if (sx <= 0 || sy <= 0 || sz <= 0 || count != sx * sy * sz ||
        chunksX > content::kMaxChunksXY || chunksY > content::kMaxChunksXY ||
        chunksZ > content::kMaxChunksZ) {
        complain("load_map: the sizes don't match the forms, or the map is bigger than a world");
        intRet(ret, -1);
        return;
    }

    try {
        s.world = std::make_unique<content::World>(
            content::Coords(static_cast<std::int32_t>(chunksX), static_cast<std::int32_t>(chunksY),
                            static_cast<std::int32_t>(chunksZ)),
            content::LaneLayout::core());
        s.tiles = std::make_unique<sim::TileQuery>(*s.world);
        // Everything starts VOID (the lanes are zeroed); only the map's own
        // box is written, so its edge is the same wall a world's border is.
        const std::span<std::uint8_t> lane = s.world->byteLane(content::kFormLane);
        const std::uint8_t* in = api.bytesAt(forms, 0);
        std::int64_t standable = 0;
        for (std::int32_t z = 0; z < sz; ++z) {
            for (std::int32_t y = 0; y < sy; ++y) {
                for (std::int32_t x = 0; x < sx; ++x) {
                    const std::uint8_t form = in[x + y * sx + z * sx * sy];
                    if (form > static_cast<std::uint8_t>(content::TileForm::Stair)) {
                        complain("load_map: a form that isn't one");
                        s.tiles.reset();
                        s.world.reset();
                        intRet(ret, -1);
                        return;
                    }
                    lane[s.tiles->index(x + kPad, y + kPad, z + kPad)] = form;
                }
            }
        }
        s.sizeX = static_cast<std::int32_t>(sx);
        s.sizeY = static_cast<std::int32_t>(sy);
        s.sizeZ = static_cast<std::int32_t>(sz);
        for (std::int32_t z = 0; z < sz; ++z) {
            for (std::int32_t y = 0; y < sy; ++y) {
                for (std::int32_t x = 0; x < sx; ++x) {
                    standable += s.tiles->standable(x + kPad, y + kPad, z + kPad) ? 1 : 0;
                }
            }
        }
        s.finder = std::make_unique<sim::PathFinder>(*s.tiles);
        intRet(ret, standable);
    } catch (const std::exception& e) {
        complain(e.what());
        s.finder.reset();
        s.tiles.reset();
        s.world.reset();
        s.sizeX = s.sizeY = s.sizeZ = 0;
        intRet(ret, -1);
    }
}

// standable(x, y, z) -> 1 or 0
void standable(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t x = intArg(args, 0), y = intArg(args, 1), z = intArg(args, 2);
    if (!s.inside(x, y, z)) {
        intRet(ret, 0);
        return;
    }
    intRet(ret, s.tiles->standable(static_cast<std::int32_t>(x) + kPad,
                                   static_cast<std::int32_t>(y) + kPad,
                                   static_cast<std::int32_t>(z) + kPad)
                    ? 1
                    : 0);
}

// step_band(x, y, z, to_x, to_y) -> the level a body ends up on, or -9999
void stepBand(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t x = intArg(args, 0), y = intArg(args, 1), z = intArg(args, 2);
    const std::int64_t tx = intArg(args, 3), ty = intArg(args, 4);
    if (!s.inside(x, y, z) || !s.inside(tx, ty, z)) {
        intRet(ret, kNone);
        return;
    }
    const std::int32_t band = s.tiles->stepBand(
        static_cast<std::int32_t>(x) + kPad, static_cast<std::int32_t>(y) + kPad,
        static_cast<std::int32_t>(z) + kPad, static_cast<std::int32_t>(tx) + kPad,
        static_cast<std::int32_t>(ty) + kPad);
    intRet(ret, band == sim::TileQuery::kNoBand ? kNone : band - kPad);
}

// find(x, y, z, to_x, to_y, to_z, salt) -> [x, y, z, x, y, z, ...]
// The start left out, the end in. Empty for "you're there" and for "no way":
// found() tells them apart.
void find(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.route.clear();
    s.found = false;
    const std::int64_t x = intArg(args, 0), y = intArg(args, 1), z = intArg(args, 2);
    const std::int64_t tx = intArg(args, 3), ty = intArg(args, 4), tz = intArg(args, 5);
    const std::int64_t salt = intArg(args, 6);
    std::int64_t zero = 0;
    const GDExtensionConstTypePtr none[1] = {&zero};
    std::int64_t unused = 0;
    if (!s.inside(x, y, z) || !s.inside(tx, ty, tz) || s.finder == nullptr) {
        marshal.intsResize(ret, none, &unused, 1);
        return;
    }
    const sim::PathStep from{static_cast<std::int32_t>(x) + kPad,
                             static_cast<std::int32_t>(y) + kPad,
                             static_cast<std::int32_t>(z) + kPad};
    const sim::PathStep to{static_cast<std::int32_t>(tx) + kPad,
                           static_cast<std::int32_t>(ty) + kPad,
                           static_cast<std::int32_t>(tz) + kPad};
    s.found = s.finder->find(from, to, static_cast<std::uint32_t>(salt), s.route);
    std::int64_t length = s.found ? static_cast<std::int64_t>(s.route.size()) * 3 : 0;
    const GDExtensionConstTypePtr want[1] = {&length};
    marshal.intsResize(ret, want, &unused, 1);
    if (length == 0) {
        return;
    }
    std::int32_t* out = api.intsAt(ret, 0);
    for (const sim::PathStep& step : s.route) {
        *out++ = step.x - kPad;
        *out++ = step.y - kPad;
        *out++ = step.band - kPad;
    }
}

// found() -> 1 if the last find() got there
void found(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, s.found ? 1 : 0);
}

// expansions() -> how many squares the last find() opened
void expansions(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, s.finder != nullptr ? s.finder->lastExpansions() : 0);
}

[[maybe_unused]] const bool added = addMethods({
    {"load_map", loadMap, Type::Int,
     {Type::Int, Type::Int, Type::Int, Type::Bytes},
     {"size_x", "size_y", "size_z", "forms"}},
    {"standable", standable, Type::Int, {Type::Int, Type::Int, Type::Int}, {"x", "y", "z"}},
    {"step_band", stepBand, Type::Int,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"x", "y", "z", "to_x", "to_y"}},
    {"find", find, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"x", "y", "z", "to_x", "to_y", "to_z", "salt"}},
    {"found", found, Type::Int, {}, {}},
    {"expansions", expansions, Type::Int, {}, {}},
});

}  // namespace
}  // namespace granadad::gdext
