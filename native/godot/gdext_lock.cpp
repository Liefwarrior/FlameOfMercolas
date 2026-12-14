// One lock under the wire at a time (lockpick.hpp, godot/game/lock_panel.gd).
// Which locks are open or jammed is the caller's: a lock here is just the
// pins and the attempt.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

// lock_begin(seed, id, pins, wards, craft) -> [pins, strain_limit, feel]
// The wire goes in. The pins are lockpick.hpp's pure hash of the seed and the
// lock's id, so the same box is the same lock every time it's tried. `craft` is
// CRACKSMANSHIP: it buys the feel (which way you were wrong) and some slack.
void lockBegin(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::Lock lock;
    lock.id = static_cast<std::int32_t>(intArg(args, 1) & 0x7fffffff);
    lock.pins = std::clamp(smallArg(args, 2), 1, sim::kMaxPins);
    lock.wards = std::clamp(smallArg(args, 3), 0, 3);
    const std::int32_t craft = std::max(0, smallArg(args, 4));
    s.picking.begin(lock, static_cast<std::uint64_t>(intArg(args, 0)), craft);
    intsRet(ret, {s.picking.lock().pins, s.picking.strainLimit(), sim::hasFeel(craft) ? 1 : 0});
}

// lock_move(delta) -> the depth the pick's held at now, 0..8.
void lockMove(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.picking.moveDepth(std::clamp(smallArg(args, 0), -sim::kPinDepths, sim::kPinDepths));
    intRet(ret, s.picking.depth());
}

// lock_probe(picks) -> [feel, picks_left, pins_set, pins, depth, strain, strain_limit]
// One probe where the pick's held. `feel` is lockpick.hpp's Feel. The picks are
// the body's, passed in and handed back one fewer if one snapped.
void lockProbe(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    std::int32_t picks = std::max(0, smallArg(args, 0));
    const sim::Feel feel = s.picking.probe(picks);
    intsRet(ret, {static_cast<std::int64_t>(feel), picks, s.picking.pinsSet(), s.picking.lock().pins,
                  s.picking.depth(), s.picking.strain(), s.picking.strainLimit()});
}

// lock_abandon() -> 0. The wire comes out and the lock relocks itself.
void lockAbandon(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    s.picking.abandon();
    intRet(ret, 0);
}

[[maybe_unused]] const bool added = addMethods({
    {"lock_begin", lockBegin, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"seed", "id", "pins", "wards", "craft"}},
    {"lock_move", lockMove, Type::Int,
     {Type::Int},
     {"delta"}},
    {"lock_probe", lockProbe, Type::Ints,
     {Type::Int},
     {"picks"}},
    {"lock_abandon", lockAbandon, Type::Int,
     {},
     {}},
});

}  // namespace
}  // namespace granadad::gdext
