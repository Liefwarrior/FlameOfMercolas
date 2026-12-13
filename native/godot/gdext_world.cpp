// What the map remembers of where you've been: the old build's fog of war
// (map_fog.hpp), one layer a cell, on the cell's own squares. Nothing reads
// it but the map page (godot/game/map_page.gd) and nothing here is hashed;
// it's integers and a fixed scan order all the same, so a save taken twice
// is the same bytes twice.
//
// A cell's layer is named by the cell (the scene's key), key 0: a cell is
// one plan however many levels its streets climb, the way the old ward was.
// The layer covers the map load_map was handed, so a square here is a
// square there.

#include "gdext_common.hpp"

#include "granadad/sim/map_fog.hpp"

namespace granadad::gdext {
namespace {

struct FogPart : Part {
    sim::MapFog fog;
};

// The layer for this cell over the map that's loaded, made the first time.
sim::MapFogLayer* layerHere(Sim& s, std::string_view world) {
    if (s.tiles == nullptr || world.empty()) {
        return nullptr;
    }
    return &s.part<FogPart>().fog.ensure(world, 0, kPad, kPad, s.sizeX, s.sizeY);
}

// fog_look(world, x, y, z) -> [fresh, seen, w, h]
// You're stood on (x, y) at level z: everything within sixteen squares a
// straight line gets to without going through a wall is seen, the wall that
// stops it included. `fresh` is how many squares that was new to.
void fogLook(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view world = textArg(args, 0);
    const std::int64_t x = intArg(args, 1), y = intArg(args, 2), z = intArg(args, 3);
    sim::MapFogLayer* layer = layerHere(s, world);
    if (layer == nullptr || !s.inside(x, y, z)) {
        intsRet(ret, {0, layer != nullptr ? layer->seen : 0, 0, 0});
        return;
    }
    const std::int32_t fresh = s.part<FogPart>().fog.look(
        *layer, *s.tiles, static_cast<std::int32_t>(x) + kPad, static_cast<std::int32_t>(y) + kPad,
        static_cast<std::int32_t>(z) + kPad);
    intsRet(ret, {fresh, layer->seen, layer->w, layer->h});
}

// fog_seen(world) -> [w, h, seen, then w * h of 0 or 1, x fastest]
// What of this cell's map has been seen. Just [0, 0, 0] for a cell that's
// never been looked at.
void fogSeen(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::MapFogLayer* layer = s.part<FogPart>().fog.layer(textArg(args, 0), 0);
    if (layer == nullptr) {
        intsRet(ret, {0, 0, 0});
        return;
    }
    std::vector<std::int64_t> out;
    out.reserve(3 + static_cast<std::size_t>(layer->w) * static_cast<std::size_t>(layer->h));
    out.push_back(layer->w);
    out.push_back(layer->h);
    out.push_back(layer->seen);
    for (std::int32_t y = 0; y < layer->h; ++y) {
        for (std::int32_t x = 0; x < layer->w; ++x) {
            out.push_back(layer->revealed(layer->x0 + x, layer->y0 + y) ? 1 : 0);
        }
    }
    intsOut(ret, out);
}

// fog_keep() -> the whole fog, every cell's layer, as its save bytes (one
// byte an int): map_fog.hpp's encodeSave, 'F' 'G' 1 and on.
void fogKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::uint8_t> bytes;
    s.part<FogPart>().fog.encodeSave(bytes);
    intsOut(ret, std::vector<std::int64_t>(bytes.begin(), bytes.end()));
}

// fog_take(bytes) -> 1, or 0 and nothing changed if they don't read.
void fogTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view text = textArg(args, 0);
    const std::vector<std::uint8_t> bytes(text.begin(), text.end());
    intRet(ret, s.part<FogPart>().fog.decodeSave(bytes) ? 1 : 0);
}

// fog_clear() -> 0. A new game's map: nothing seen anywhere.
void fogClear(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    s.part<FogPart>().fog = sim::MapFog{};
    intRet(ret, 0);
}

[[maybe_unused]] const bool added = addMethods({
    {"fog_look", fogLook, Type::Ints,
     {Type::Bytes, Type::Int, Type::Int, Type::Int},
     {"world", "x", "y", "z"}},
    {"fog_seen", fogSeen, Type::Ints, {Type::Bytes}, {"world"}},
    {"fog_keep", fogKeep, Type::Ints, {}, {}},
    {"fog_take", fogTake, Type::Int, {Type::Bytes}, {"bytes"}},
    {"fog_clear", fogClear, Type::Int, {}, {}},
});

}  // namespace
}  // namespace granadad::gdext
