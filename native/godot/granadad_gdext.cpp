// The sim, loadable in Godot.
//
// One class, GranadadSim. A cell hands it the map it baked off its own
// collision (godot/game/sim_map.gd) and gets the sim's answers back: can a
// body stand here, where does this step end up, what's the route. Same
// TileQuery and PathFinder the rest of the sim walks on -- nothing in here
// has an opinion about movement.
//
// And the fight's rules (godot/game/steel.gd): what a blow does, what a guard
// keeps of it, what an NPC's swing roll says about that swing, the wind pool,
// and the step counts the rhythm runs on. Same strike(), blockedDamage() and
// PlayerFatigue the tavern fights on -- nothing in here has an opinion about
// a fight either. WHEN things happen is the script's (it has the bodies and
// the clock); WHAT happens is asked here.
//
// And the cast's (godot/game/craft.gd): the shelf out of content/raws/spells,
// the order the priest hands it over in, what a crafting costs and whether it
// opens. Tavern::playerCastEquipped's clauses, off the sim's own Spellbook.
//
// Written straight against Godot's C interface (gdextension_interface.h, which
// `godot --dump-gdextension-interface` writes out), with no binding library in
// between. That's why the marshalling is by hand and why every method takes
// and returns only ints and packed arrays: those are the types this file knows
// how to carry across. The three method hashes below come from the same
// Godot's `--dump-extension-api`.
//
// Built by godot/tools/build_sim.ps1. Off by default in CMake.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "gdextension_interface.h"

#include "granadad/content/coords.hpp"
#include "granadad/content/lanes.hpp"
#include "granadad/content/world.hpp"
#include "granadad/sim/actor.hpp"
#include "granadad/sim/attributes.hpp"
#include "granadad/sim/brawl.hpp"
#include "granadad/sim/crime.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/fatigue.hpp"
#include "granadad/sim/human_scale.hpp"
#include "granadad/sim/path_finder.hpp"
#include "granadad/sim/persona.hpp"
#include "granadad/sim/region_path.hpp"
#include "granadad/sim/rng.hpp"
#include "granadad/sim/spellbook.hpp"
#include "granadad/sim/spellforge.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/tile_query.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/watch.hpp"

namespace {

using namespace granadad;

// Bumped when a method's meaning changes, so the scripts can tell an old DLL.
constexpr std::int64_t kAbi = 6;
// What step_band answers for "can't". SimMap.NONE on the script side.
constexpr std::int64_t kNone = -9999;
// One square of VOID all round and one level under: the baked map sits inside
// the world the way a loaded one sits inside its border ring.
constexpr std::int32_t kPad = 1;

// --- Godot's side -----------------------------------------------------------

struct Api {
    GDExtensionInterfaceClassdbRegisterExtensionClass6 registerClass = nullptr;
    GDExtensionInterfaceClassdbRegisterExtensionClassMethod registerMethod = nullptr;
    GDExtensionInterfaceClassdbUnregisterExtensionClass unregisterClass = nullptr;
    GDExtensionInterfaceClassdbConstructObject3 construct = nullptr;
    GDExtensionInterfaceClassdbGetMethodBind methodBind = nullptr;
    GDExtensionInterfaceObjectMethodBindPtrcall bindPtrcall = nullptr;
    GDExtensionInterfaceObjectSetInstance setInstance = nullptr;
    GDExtensionInterfaceStringNameNewWithLatin1Chars stringName = nullptr;
    GDExtensionInterfaceStringNewWithLatin1Chars string = nullptr;
    GDExtensionInterfaceVariantGetType variantType = nullptr;
    GDExtensionInterfaceGetVariantFromTypeConstructor toVariant = nullptr;
    GDExtensionInterfaceGetVariantToTypeConstructor fromVariant = nullptr;
    GDExtensionInterfaceVariantGetPtrConstructor ptrConstructor = nullptr;
    GDExtensionInterfaceVariantGetPtrDestructor ptrDestructor = nullptr;
    GDExtensionInterfaceVariantGetPtrBuiltinMethod builtinMethod = nullptr;
    GDExtensionInterfacePackedByteArrayOperatorIndexConst bytesAt = nullptr;
    GDExtensionInterfacePackedInt32ArrayOperatorIndex intsAt = nullptr;
    GDExtensionInterfacePrintError printError = nullptr;
};

Api api;
GDExtensionClassLibraryPtr library = nullptr;

// Godot's own value types, held as the bytes they are. Sizes are the 64-bit
// ones from extension_api.json (StringName 8, String 8, Packed*Array 16).
struct StringName {
    alignas(8) std::uint8_t bytes[8];
};
struct GdString {
    alignas(8) std::uint8_t bytes[8];
};
struct Packed {
    alignas(8) std::uint8_t bytes[16];
};

StringName nameOf(const char* latin1) {
    StringName n{};
    api.stringName(&n, latin1, 1);
    return n;
}

struct Names {
    StringName klass, parent, object, notification, none;
    StringName size, resize;
    GdString empty;
};
Names names;

struct Marshal {
    GDExtensionVariantFromTypeConstructorFunc intToVariant = nullptr;
    GDExtensionVariantFromTypeConstructorFunc intsToVariant = nullptr;
    GDExtensionTypeFromVariantConstructorFunc variantToInt = nullptr;
    GDExtensionTypeFromVariantConstructorFunc variantToBytes = nullptr;
    GDExtensionPtrConstructor newInts = nullptr;
    GDExtensionPtrDestructor freeInts = nullptr;
    GDExtensionPtrDestructor freeBytes = nullptr;
    GDExtensionPtrBuiltInMethod bytesSize = nullptr;
    GDExtensionPtrBuiltInMethod intsResize = nullptr;
    GDExtensionMethodBindPtr notification = nullptr;
};
Marshal marshal;

void complain(const char* what) {
    if (api.printError != nullptr) {
        api.printError(what, "granadad_sim", __FILE__, __LINE__, 0);
    }
}

// --- the sim's side ---------------------------------------------------------

struct Sim {
    std::unique_ptr<content::World> world;
    std::unique_ptr<sim::TileQuery> tiles;
    std::unique_ptr<sim::PathFinder> finder;
    std::int32_t sizeX = 0, sizeY = 0, sizeZ = 0;
    std::vector<sim::PathStep> route;
    bool found = false;
    // The player's sheet and wind. NPCs carry no pool (fatigue.hpp).
    // `rolled` is the sheet with nothing laid on it; `attributes` is that and
    // whatever tuning is held, which is the one everything reads.
    sim::AttributeBlock rolled;
    sim::AttributeBlock attributes;
    sim::PlayerFatigue wind;
    // Every crafting the raws author, in the order they were handed in.
    sim::Spellbook crafts;
    // The Ring of Illusion: the faces it has to give, and the one that's up
    // with what the Watch has heard of each (persona.hpp).
    sim::GuiseTable faces;
    sim::Persona persona;

    [[nodiscard]] bool inside(std::int64_t x, std::int64_t y, std::int64_t z) const noexcept {
        return tiles != nullptr && x >= 0 && y >= 0 && z >= 0 && x < sizeX && y < sizeY &&
               z < sizeZ;
    }
};

enum class Type : std::uint8_t { Int, Bytes, Ints };

std::int64_t intArg(const GDExtensionConstTypePtr* args, int i) {
    return *static_cast<const std::int64_t*>(args[i]);
}

void intRet(GDExtensionTypePtr ret, std::int64_t value) {
    *static_cast<std::int64_t*>(ret) = value;
}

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

// --- the fight's rules ------------------------------------------------------

void intsRet(GDExtensionTypePtr ret, std::initializer_list<std::int64_t> values) {
    std::int64_t length = static_cast<std::int64_t>(values.size());
    std::int64_t unused = 0;
    const GDExtensionConstTypePtr want[1] = {&length};
    marshal.intsResize(ret, want, &unused, 1);
    std::int32_t* out = api.intsAt(ret, 0);
    for (const std::int64_t v : values) {
        *out++ = static_cast<std::int32_t>(v);
    }
}

std::int32_t smallArg(const GDExtensionConstTypePtr* args, int i) {
    return static_cast<std::int32_t>(
        std::clamp<std::int64_t>(intArg(args, i), -1000000, 1000000));
}

// strike(weapon, hp, hp_max, roll, bonus, term_q8, charge_q8, guard)
//   -> [landed, damage, hp, bloodied, downed, crowned, blocked]
// One blow on a body with `hp` of `hp_max`. `weapon` is brawl.hpp's Weapon,
// `roll` one draw(), `bonus` melee_bonus(), `term_q8` what wind_spend() gave
// back (rule 5 for somebody with no pool), `charge_q8` rule 3 or 4.
// `guard`: -1 nothing in the way; 0 and up, a guard caught it and that's its
// SHIELDWALL level -- the guard argues what a landed blow is worth, never
// whether it landed (Tavern::landPlayerBlow's own clause, to the line).
void strike(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t weaponArg = std::clamp<std::int64_t>(
        intArg(args, 0), 0, static_cast<std::int64_t>(sim::Weapon::Edged));
    const sim::Weapon weapon = static_cast<sim::Weapon>(weaponArg);
    sim::Fighter target;
    target.hpMax = std::max(1, smallArg(args, 2));
    target.hp = std::clamp(smallArg(args, 1), 0, target.hpMax);
    const sim::Fighter before = target;
    const std::uint64_t roll = static_cast<std::uint64_t>(intArg(args, 3));
    const std::int32_t guard = smallArg(args, 7);
    sim::Blow blow = sim::strike(weapon, target, roll, smallArg(args, 4), smallArg(args, 5),
                                 smallArg(args, 6));
    if (blow.landed && guard >= 0) {
        const std::int32_t kept = sim::blockedDamage(blow.damage, guard);
        target.hp = blow.crowned ? 0 : std::max(0, before.hp - kept);
        blow.damage = kept;
        blow.blocked = true;
        blow.bloodied = !sim::isBloodied(before) && sim::isBloodied(target);
        blow.downed = sim::isDowned(target.hp);
    }
    intsRet(ret, {blow.landed ? 1 : 0, blow.damage, target.hp, blow.bloodied ? 1 : 0,
                  blow.downed ? 1 : 0, blow.crowned ? 1 : 0, blow.blocked ? 1 : 0});
}

// draw(seed, tick, key, index) -> one draw off the sim's counter RNG, under
// this file's own salt. Same four numbers, same draw, every time.
void draw(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    constexpr std::uint64_t salt = sim::system_salt("godot.steel");
    intRet(ret, static_cast<std::int64_t>(sim::derive_draw(
                    static_cast<std::uint64_t>(intArg(args, 0)),
                    static_cast<std::uint64_t>(intArg(args, 1)), salt,
                    static_cast<std::uint64_t>(intArg(args, 2)), smallArg(args, 3))));
}

// npc_swing(roll, professional) -> [hard, guard, windup_steps]
// What an NPC's own swing roll says about the swing it was drawn for: thrown
// hard, hands left up till his next one, and how long the tell runs. The bands
// the tavern roster reads, off the same bits.
void npcSwing(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::uint64_t roll = static_cast<std::uint64_t>(intArg(args, 0));
    const bool hard = ((roll >> sim::kNpcHardRollShift) & 0xFFU) < sim::kNpcHardBand256;
    const std::uint64_t band = intArg(args, 1) != 0 ? sim::kNpcProfessionalGuardBand256
                                                    : sim::kNpcGuardBand256;
    const bool guard = ((roll >> sim::kNpcGuardRollShift) & 0xFFU) < band;
    intsRet(ret, {hard ? 1 : 0, guard ? 1 : 0,
                  hard ? sim::kNpcHardWindupSteps : sim::kNpcWindupSteps});
}

void windRet(const Sim& s, GDExtensionTypePtr ret) {
    intsRet(ret, {s.wind.currentPoints(), s.wind.maxPoints(), s.wind.winded() ? 1 : 0,
                  s.wind.termQ8()});
}

// wind_reset(might, agility, vigor) -> [points, max, winded, term_q8]
// The player's sheet, and a full pool for it.
void windReset(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.rolled.setValue(sim::AttributeId::Might, smallArg(args, 0));
    s.rolled.setValue(sim::AttributeId::Agility, smallArg(args, 1));
    s.rolled.setValue(sim::AttributeId::Vigor, smallArg(args, 2));
    s.attributes = s.rolled;
    s.wind.resetFor(s.attributes);
    windRet(s, ret);
}

// wind_step(moving, sprinting) -> [points, max, winded, term_q8]
// One step of the pool, the tavern's own: a sprinting step pays its drain and
// earns nothing back, any other step earns (half as much on the move).
void windStep(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const bool moving = intArg(args, 0) != 0;
    if (moving && intArg(args, 1) != 0) {
        s.wind.drain(sim::kSprintDrainFinePerStep);
    } else {
        s.wind.regen(sim::fatigueRegenFinePerStep(
            s.attributes.value(sim::AttributeId::Vigor), 0, moving));
    }
    windRet(s, ret);
}

// wind_spend(points) -> the term the act was powered by: read BEFORE the cost
// is paid, which is strike()'s contract.
void windSpend(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t term = s.wind.termQ8();
    s.wind.drain(std::max(0, smallArg(args, 0)) * sim::kFatiguePointFine);
    intRet(ret, term);
}

// melee_bonus() -> what MIGHT adds to a blow that connected
void meleeBonus(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, sim::meleeDamageBonus(s.attributes.value(sim::AttributeId::Might)));
}

// rules() -> the step counts and sizes the fight runs on, in the order
// godot/game/steel.gd's Rule enum names them. Add at the END.
void rules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::kStepsPerSecond,           // 0
                     sim::kHardSwingHoldSteps,       // 1
                     sim::kSwingRecoverySteps,       // 2
                     sim::kSwingChargeQ8,            // 3
                     sim::kHardSwingChargeQ8,        // 4
                     sim::kFatigueTermFullQ8,        // 5
                     sim::kHardSwingRecoverySteps,   // 6
                     sim::kPunchFatiguePoints,       // 7
                     sim::kHardSwingFatiguePoints,   // 8
                     sim::kBlockCatchFatiguePoints,  // 9
                     sim::kMeleeReach,               // 10, Q8 of a tile
                     sim::kBodyHalfWidth,            // 11, Q8 of a tile
                     sim::kNpcSwingIntervalSteps,    // 12
                     sim::kNpcSwingStaggerSteps,     // 13
                     sim::kNpcSwingRetrySteps,       // 14
                     sim::kStaggerSteps,             // 15
                     sim::kRecoilSteps,              // 16
                     sim::kBlockStaggerSteps,        // 17
                     sim::kDeathHoldSteps,           // 18
                     sim::kActorHealth,              // 19
                     sim::kBouncerHealth,            // 20
                     sim::kBloodiedNumerator,        // 21
                     sim::kBloodiedDenominator,      // 22
                     sim::kMillimetresPerTile,       // 23
                 });
}

// under_rules() -> the clock the Outfall's people fight on (dungeon.hpp), in
// the order godot/game/steel.gd's Under enum names them. Add at the END.
// Tiles are the sim's; steps are steps.
void underRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::outfall::kWakeTiles,                          // 0, sees you, in front of him
                     sim::outfall::kHearTiles,                          // 1, hears you, any side
                     sim::outfall::kRallyTiles,                         // 2, a fight this near brings him
                     sim::outfall::kRallyDelaySteps,                    // 3, this much later
                     sim::outfall::kLeashTiles,                         // 4, from his post
                     sim::outfall::kFoeStepEvery,                       // 5, steps a tile, closing
                     sim::outfall::kFoeNoticeSteps,                     // 6, to turn and draw
                     sim::outfall::kFoeWindUpSteps,                     // 7, in reach to first swing
                     sim::outfall::kFoeTellSteps,                       // 8, drawn back, before it
                     sim::outfall::kStaggerSteps,                       // 9, off a hard blow
                     sim::foeSwingEvery(sim::DungeonFoeKind::SleeveKnife),  // 10
                     sim::foeSwingEvery(sim::DungeonFoeKind::Rat),          // 11
                     sim::foeSwingEvery(sim::DungeonFoeKind::Merle),        // 12
                     sim::foeSwingEvery(sim::DungeonFoeKind::ThinFellow),   // 13
                     sim::outfall::kGuardBrokenSteps,                   // 14, his guard broken
                     sim::outfall::kWornNumerator,                      // 15, worn at this
                     sim::outfall::kWornDenominator,                    // 16, over this, of his blood
                     sim::outfall::kGuardBreaksNumerator,               // 17, a guard breaks at this
                     sim::outfall::kGuardBreaksDenominator,             // 18, over this
                     sim::outfall::kThinFellowMaxHp,                    // 19
                     sim::outfall::kMerleMaxHp,                         // 20
                     sim::outfall::kAnswerOpenSteps,                    // 21, open, off your guard
                     sim::outfall::kAnswerReelSteps,                    // 22, rocked by the answer
                     sim::outfall::kAnswerDamageQ8,                     // 23, how many times over, Q8
                     sim::outfall::kReachTiles,                         // 24, near enough to be spoken to
                 });
}

// --- the cast's rules -------------------------------------------------------

void intsOut(GDExtensionTypePtr ret, const std::vector<std::int64_t>& values) {
    std::int64_t length = static_cast<std::int64_t>(values.size());
    std::int64_t unused = 0;
    const GDExtensionConstTypePtr want[1] = {&length};
    marshal.intsResize(ret, want, &unused, 1);
    if (length == 0) {
        return;
    }
    std::int32_t* out = api.intsAt(ret, 0);
    for (const std::int64_t v : values) {
        *out++ = static_cast<std::int32_t>(v);
    }
}

// A packed byte array, read as the text it is. Good till the call returns.
std::string_view textArg(const GDExtensionConstTypePtr* args, int i) {
    std::int64_t count = 0;
    marshal.bytesSize(const_cast<GDExtensionTypePtr>(args[i]), nullptr, &count, 0);
    if (count <= 0) {
        return {};
    }
    return {reinterpret_cast<const char*>(api.bytesAt(args[i], 0)),
            static_cast<std::size_t>(count)};
}

const sim::Spell* craftAt(const Sim& s, std::int64_t index) {
    const std::vector<sim::Spell>& shelf = s.crafts.spells();
    return index >= 0 && static_cast<std::size_t>(index) < shelf.size()
               ? &shelf[static_cast<std::size_t>(index)]
               : nullptr;
}

// Why a crafting can't be opened at all, said before anything is spent: the
// cast's own ladder, in its own order. 0 is "it can". The numbers are
// godot/game/craft.gd's NO table. Add at the END.
std::int64_t craftRefusal(const sim::Spell& spell) {
    const sim::TargetShape shape = sim::targetShapeOf(spell.target);
    for (const sim::SpellComponent& part : spell.components) {
        const sim::EffectMode mode = sim::effectModeOf(part.mode);
        switch (sim::effectKindOf(part.effect)) {
            case sim::EffectKind::Vitality:
                if (mode != sim::EffectMode::Instant && mode != sim::EffectMode::OverTime) {
                    return 1;
                }
                break;
            case sim::EffectKind::Temperature:
                return 2;
            case sim::EffectKind::Attribute:
                if (shape != sim::TargetShape::Self) {
                    return 3;
                }
                if (!sim::attributeFromRaw(part.param).has_value()) {
                    return 4;
                }
                break;
            case sim::EffectKind::Light:
                if (shape != sim::TargetShape::Self || mode != sim::EffectMode::WhileActive ||
                    part.magnitude < 1 || part.magnitude > sim::kLightMagnitudeMax) {
                    return 5;
                }
                break;
            case sim::EffectKind::Morale:
                if ((shape != sim::TargetShape::Touch && shape != sim::TargetShape::Bolt) ||
                    mode != sim::EffectMode::WhileActive || part.magnitude == 0) {
                    return 6;
                }
                break;
            case sim::EffectKind::Unknown:
                return 7;
        }
    }
    if (shape == sim::TargetShape::Ranged || shape == sim::TargetShape::Unknown) {
        return 8;
    }
    return 0;
}

// craft_load(json) -> how many craftings are on the shelf now
// `json` is one of content/raws/spells' files, whole. A second call adds to
// the first and never replaces a row that's already there.
void craftLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.crafts.appendJson(textArg(args, 0));
    intRet(ret, static_cast<std::int64_t>(s.crafts.size()));
}

// craft_find(id) -> where it sits on the shelf, or -1
void craftFind(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view id = textArg(args, 0);
    const std::vector<sim::Spell>& shelf = s.crafts.spells();
    for (std::size_t i = 0; i < shelf.size(); ++i) {
        if (shelf[i].id == id) {
            intRet(ret, static_cast<std::int64_t>(i));
            return;
        }
    }
    intRet(ret, -1);
}

// craft(index) -> [min_level, cooldown_ticks, shape, range, difficulty, wind,
//                  refusal, parts, then kind, mode, magnitude, duration_ticks,
//                  param for each part]
// One crafting as the sim prices it. shape, kind and mode are spellforge.hpp's
// enums. `param` is the string an ATTRIBUTE part tunes (AttributeId, -1 for
// none named) and how bright a LIGHT part burns (SimLight's 0..31).
void craft(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::Spell* spell = craftAt(s, intArg(args, 0));
    if (spell == nullptr) {
        intsOut(ret, {});
        return;
    }
    std::vector<std::int64_t> out = {
        spell->minLevel,
        spell->cooldownTicks,
        static_cast<std::int64_t>(sim::targetShapeOf(spell->target)),
        spell->range,
        sim::spellDifficulty(*spell),
        sim::spellWindCost(*spell),
        craftRefusal(*spell),
        static_cast<std::int64_t>(spell->components.size()),
    };
    for (const sim::SpellComponent& part : spell->components) {
        const sim::EffectKind kind = sim::effectKindOf(part.effect);
        std::int64_t param = 0;
        if (kind == sim::EffectKind::Attribute) {
            const auto tuned = sim::attributeFromRaw(part.param);
            param = tuned.has_value() ? static_cast<std::int64_t>(*tuned) : -1;
        } else if (kind == sim::EffectKind::Light) {
            param = sim::lightLuminanceOf(part.magnitude);
        }
        out.push_back(static_cast<std::int64_t>(kind));
        out.push_back(static_cast<std::int64_t>(sim::effectModeOf(part.mode)));
        out.push_back(part.magnitude);
        out.push_back(part.durationTicks);
        out.push_back(param);
    }
    intsOut(ret, out);
}

// craft_offer(level) -> the shelf places a student at this LINKCRAFT is taught
// from, in the order the priest hands them over (Spellbook::teachableAt).
void craftOffer(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::vector<sim::Spell>& shelf = s.crafts.spells();
    std::vector<std::int64_t> out;
    for (const sim::Spell* spell : s.crafts.teachableAt(sim::kCraftingSkill, smallArg(args, 0))) {
        out.push_back(static_cast<std::int64_t>(spell - shelf.data()));
    }
    intsOut(ret, out);
}

// cast(index, level, roll) -> [outcome, chance, cooldown_ticks, points, max,
//                              winded, term_q8]
// One try at opening a crafting, at this LINKCRAFT, on one draw(). outcome:
//   0  it opened: the wind is paid and the crafting's own cooldown is owed
//   1  the link slipped: the wind is paid all the same, the short cooldown owed
//   2  no wind to hold it: nothing paid, nothing owed
//   3  it can't be opened at all (craft()'s refusal says why): nothing paid
// The wind is paid before the roll and the roll is weighed by the wind it was
// thrown on, which is the tavern's order. WHO it lands on, and whether
// anybody's in reach, is the script's to settle before it asks.
void cast(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const auto answer = [&](std::int64_t outcome, std::int64_t chance, std::int64_t cooldown) {
        intsRet(ret, {outcome, chance, cooldown, s.wind.currentPoints(), s.wind.maxPoints(),
                      s.wind.winded() ? 1 : 0, s.wind.termQ8()});
    };
    const sim::Spell* spell = craftAt(s, intArg(args, 0));
    if (spell == nullptr || craftRefusal(*spell) != 0) {
        answer(3, 0, 0);
        return;
    }
    const std::int32_t windFine = sim::spellWindCost(*spell) * sim::kFatiguePointFine;
    if (s.wind.winded() || s.wind.currentFine() < windFine) {
        answer(2, 0, 0);
        return;
    }
    const std::int32_t wit = s.attributes.value(sim::AttributeId::Wit);
    const std::int32_t term = s.wind.termQ8();
    s.wind.drain(windFine);
    const std::int32_t raw = sim::kCastBasePercent + sim::kCastPercentPerLevel * smallArg(args, 1) -
                             sim::kCastPercentPerDifficulty * sim::spellDifficulty(*spell) +
                             sim::castWitBonusPercent(wit);
    const std::int32_t chance = std::clamp(
        static_cast<std::int32_t>((static_cast<std::int64_t>(raw) * term) / sim::kFatigueTermFullQ8),
        sim::kCastFloorPercent, sim::kCastCeilPercent);
    const std::uint64_t roll = static_cast<std::uint64_t>(intArg(args, 2));
    const bool opened = static_cast<std::int32_t>(roll % 100U) < chance;
    answer(opened ? 0 : 1, chance,
           sim::witScaledCooldown(opened ? spell->cooldownTicks : sim::kFizzleCooldownTicks, wit));
}

// tune(might, agility, vigor, wit) -> [points, max, winded, term_q8]
// What the held tunings add up to on each string, all of them at once. Clamped
// the way the tavern clamps it, laid over the sheet as rolled, and the pool
// re-cut to fit without a drop of free wind (Tavern::effectiveAttributes and
// applyHeldEffects). All noughts takes everything off again.
void tune(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.attributes = s.rolled;
    for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
        const sim::AttributeId id = static_cast<sim::AttributeId>(i);
        const std::int32_t held = std::clamp(smallArg(args, static_cast<int>(i)),
                                             -sim::kAttributeModifierLimit,
                                             sim::kAttributeModifierLimit);
        if (held != 0) {
            s.attributes.setValue(id, s.rolled.value(id) + held);
        }
    }
    s.wind.resizeFor(s.attributes);
    windRet(s, ret);
}

// cast_rules() -> the clock a crafting runs on, in the order
// godot/game/craft.gd's Rule enum names them. Add at the END.
void castRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::kOverTimePeriodTicks,  // 0, ticks between a trickle's doses
                     sim::kVitalityFloor,        // 1, a dose never takes a body under this
                     sim::kFizzleCooldownTicks,  // 2, what a slipped link costs, before WIT
                     sim::kStepsPerSecond,       // 3, steps to one tick: a tick is a second
                 });
}

// --- the ring ---------------------------------------------------------------

// faces_load(json) -> how many faces the ring has to give
// `json` is content/raws/persona/guises.json, whole. A second call replaces
// the first.
void facesLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.faces = sim::GuiseTable::fromJson(textArg(args, 0));
    intRet(ret, static_cast<std::int64_t>(s.faces.rows().size()));
}

// face_row(index) -> [face, fits, frisked, watch_kin, posture], or [] past the
// end. Rows come in the raws' order. `face` is persona.hpp's Guise, `fits` a
// bit for each GuiseAct the face carries, `posture` its StreetPosture.
void faceRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::vector<sim::GuiseRow>& rows = s.faces.rows();
    const std::int64_t at = intArg(args, 0);
    if (at < 0 || static_cast<std::size_t>(at) >= rows.size()) {
        intsOut(ret, {});
        return;
    }
    const sim::GuiseRow& row = rows[static_cast<std::size_t>(at)];
    intsRet(ret, {static_cast<std::int64_t>(row.guise), static_cast<std::int64_t>(row.fits),
                  row.frisked ? 1 : 0, row.watchKin ? 1 : 0,
                  static_cast<std::int64_t>(row.posture)});
}

// face() -> the face that's up, 0 for your own
void face(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, static_cast<std::int64_t>(s.persona.presented()));
}

// put_face(face) -> the face that's up after. 0 takes it down. A face the
// table doesn't hold is refused and nothing changes.
void putFace(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t want = intArg(args, 0);
    if (want >= 0 && want < static_cast<std::int64_t>(sim::kGuiseCount)) {
        const sim::Guise guise = static_cast<sim::Guise>(want);
        if (guise == sim::Guise::None || s.faces.row(guise) != nullptr) {
            s.persona.put(guise);
        }
    }
    intRet(ret, static_cast<std::int64_t>(s.persona.presented()));
}

// street_act(act, heat, witnessed, seer) -> [report, breaks, face, face_heat]
// Tavern::noteStreetAct on the persona kept here: persona.hpp's one rule
// (judgeAct), then what the room does with the answer. Reported against the
// face, `heat` goes on the face. Reported against the man with a break, the
// face is DOWN when this returns and the break is on record. Heat on the
// man's own name is the caller's to keep: there's no ledger on this side.
// `act` is a GuiseAct, `seer` a Seer, `report` an ActReport, `breaks` a
// GuiseBreak. `face` is the one that was up when it was done and `face_heat`
// what the Watch has heard of that face after.
void streetAct(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t act = intArg(args, 0);
    const std::int64_t heat = intArg(args, 1);
    const bool witnessed = intArg(args, 2) != 0;
    const std::int64_t eyes = intArg(args, 3);
    if (act < 0 || act >= static_cast<std::int64_t>(sim::kGuiseActCount)) {
        intsOut(ret, {});
        return;
    }
    const sim::Seer seer = eyes == 1   ? sim::Seer::Priest
                           : eyes == 2 ? sim::Seer::Wielder
                                       : sim::Seer::Stranger;
    const sim::Guise was = s.persona.presented();
    const sim::ActVerdict verdict =
        sim::judgeAct(was, s.faces, static_cast<sim::GuiseAct>(act), witnessed, seer);
    if (verdict.report == sim::ActReport::Guise) {
        if (heat > 0) {
            s.persona.addHeat(was, static_cast<std::int32_t>(std::min<std::int64_t>(
                                       heat, sim::kHeatMax)));
        }
    } else if (verdict.report == sim::ActReport::True &&
               verdict.breaks != sim::GuiseBreak::None) {
        s.persona.breakIllusion();
    }
    intsRet(ret, {static_cast<std::int64_t>(verdict.report),
                  static_cast<std::int64_t>(verdict.breaks), static_cast<std::int64_t>(was),
                  s.persona.heat(was)});
}

// face_heat(face) -> [heat, wanted, breaks]
// What the Watch has heard about a face, whether there's paper out on it,
// and how many times the illusion has been broken (one count, not per face).
void faceHeat(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t want = intArg(args, 0);
    const sim::Guise guise = want >= 0 && want < static_cast<std::int64_t>(sim::kGuiseCount)
                                 ? static_cast<sim::Guise>(want)
                                 : sim::Guise::None;
    intsRet(ret, {s.persona.heat(guise), s.persona.wanted(guise) ? 1 : 0, s.persona.breaks()});
}

// faces_cool(second) -> 0
// The ledger's own forgetting, on the run's clock in seconds: a point off
// every face each kHeatCoolSeconds.
void facesCool(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.persona.cool(intArg(args, 0));
    intRet(ret, 0);
}

// faces_keep() -> the persona's own save image, a byte to a number. [] while
// no face has ever been up, the same nothing the sim hashes.
void facesKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::uint8_t> image;
    if (s.persona.active()) {
        s.persona.encodeSave(image);
    }
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// faces_take(image) -> 1 if it took
// The image faces_keep() gave, as bytes. Atomic, the sim's own decode: a bad
// one changes nothing. An empty one is a persona that's never been worn.
void facesTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    if (image.empty()) {
        s.persona = sim::Persona{};
        intRet(ret, 1);
        return;
    }
    const std::span<const std::uint8_t> bytes{
        reinterpret_cast<const std::uint8_t*>(image.data()), image.size()};
    intRet(ret, s.persona.decodeSave(bytes) ? 1 : 0);
}

// street_rules() -> the Watch's numbers for the street, in the order
// godot/game/ring.gd's Rule enum names them. Add at the END.
void streetRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::kSheatheGraceSeconds,  // 0, seconds a raised blade is given
                     sim::kSheatheOffenceHeat,   // 1, what ignoring it costs
                     sim::kWatchSightTiles,      // 2, how far a watchman sees, in tiles
                     sim::kHeatMax,              // 3, the top of the heat scale
                     sim::kWarrantAt,            // 4, heat at which there's paper out
                     sim::kWarrantLapsesAt,      // 5, and under which it lapses
                     sim::kHeatCoolSeconds,      // 6, seconds the ward takes to forget a point
                     sim::kWatchClosingSeconds,  // 7, seconds a watchman stays on you over one cause
                 });
}

// found() -> 1 if the last find() got there
void found(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, s.found ? 1 : 0);
}

// expansions() -> how many squares the last find() opened
void expansions(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, s.finder != nullptr ? s.finder->lastExpansions() : 0);
}

// abi() -> this file's kAbi
void abi(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, kAbi);
}

struct Method {
    const char* name;
    void (*call)(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr);
    Type returns;
    std::vector<Type> takes;
    std::vector<const char*> called;
};

const std::array<Method, 33> kMethods = {{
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
    {"abi", abi, Type::Int, {}, {}},
    {"strike", strike, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"weapon", "hp", "hp_max", "roll", "bonus", "term_q8", "charge_q8", "guard"}},
    {"draw", draw, Type::Int,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"seed", "tick", "key", "index"}},
    {"npc_swing", npcSwing, Type::Ints, {Type::Int, Type::Int}, {"roll", "professional"}},
    {"wind_reset", windReset, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"might", "agility", "vigor"}},
    {"wind_step", windStep, Type::Ints, {Type::Int, Type::Int}, {"moving", "sprinting"}},
    {"wind_spend", windSpend, Type::Int, {Type::Int}, {"points"}},
    {"melee_bonus", meleeBonus, Type::Int, {}, {}},
    {"rules", rules, Type::Ints, {}, {}},
    {"under_rules", underRules, Type::Ints, {}, {}},
    {"craft_load", craftLoad, Type::Int, {Type::Bytes}, {"json"}},
    {"craft_find", craftFind, Type::Int, {Type::Bytes}, {"id"}},
    {"craft", craft, Type::Ints, {Type::Int}, {"index"}},
    {"craft_offer", craftOffer, Type::Ints, {Type::Int}, {"level"}},
    {"cast", cast, Type::Ints, {Type::Int, Type::Int, Type::Int}, {"index", "level", "roll"}},
    {"tune", tune, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"might", "agility", "vigor", "wit"}},
    {"cast_rules", castRules, Type::Ints, {}, {}},
    {"faces_load", facesLoad, Type::Int, {Type::Bytes}, {"json"}},
    {"face_row", faceRow, Type::Ints, {Type::Int}, {"index"}},
    {"face", face, Type::Int, {}, {}},
    {"put_face", putFace, Type::Int, {Type::Int}, {"face"}},
    {"street_act", streetAct, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"act", "heat", "witnessed", "seer"}},
    {"face_heat", faceHeat, Type::Ints, {Type::Int}, {"face"}},
    {"faces_cool", facesCool, Type::Int, {Type::Int}, {"second"}},
    {"faces_keep", facesKeep, Type::Ints, {}, {}},
    {"faces_take", facesTake, Type::Int, {Type::Bytes}, {"image"}},
    {"street_rules", streetRules, Type::Ints, {}, {}},
}};

GDExtensionVariantType variantTypeOf(Type t) {
    switch (t) {
        case Type::Int:
            return GDEXTENSION_VARIANT_TYPE_INT;
        case Type::Bytes:
            return GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY;
        case Type::Ints:
            return GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY;
    }
    return GDEXTENSION_VARIANT_TYPE_NIL;
}

// The typed road: Godot hands the values over as they are.
void ptrcall(void* userdata, GDExtensionClassInstancePtr instance,
             const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const Method& m = *static_cast<const Method*>(userdata);
    m.call(*static_cast<Sim*>(instance), args, ret);
}

// The untyped road (a script that got the object from ClassDB.instantiate and
// doesn't know its class): unwrap each Variant, take the typed road, wrap the
// answer.
void call(void* userdata, GDExtensionClassInstancePtr instance,
          const GDExtensionConstVariantPtr* args, GDExtensionInt count,
          GDExtensionVariantPtr ret, GDExtensionCallError* error) {
    const Method& m = *static_cast<const Method*>(userdata);
    const std::size_t wanted = m.takes.size();
    if (static_cast<std::size_t>(count) != wanted) {
        error->error = static_cast<std::size_t>(count) < wanted
                           ? GDEXTENSION_CALL_ERROR_TOO_FEW_ARGUMENTS
                           : GDEXTENSION_CALL_ERROR_TOO_MANY_ARGUMENTS;
        error->expected = static_cast<std::int32_t>(wanted);
        return;
    }
    for (std::size_t i = 0; i < wanted; ++i) {
        if (api.variantType(args[i]) != variantTypeOf(m.takes[i])) {
            error->error = GDEXTENSION_CALL_ERROR_INVALID_ARGUMENT;
            error->argument = static_cast<std::int32_t>(i);
            error->expected = static_cast<std::int32_t>(variantTypeOf(m.takes[i]));
            return;
        }
    }
    std::array<std::int64_t, 8> ints{};
    std::array<Packed, 8> packed{};
    std::array<GDExtensionConstTypePtr, 8> ptrs{};
    for (std::size_t i = 0; i < wanted; ++i) {
        if (m.takes[i] == Type::Int) {
            marshal.variantToInt(&ints[i], const_cast<GDExtensionVariantPtr>(args[i]));
            ptrs[i] = &ints[i];
        } else {
            marshal.variantToBytes(&packed[i], const_cast<GDExtensionVariantPtr>(args[i]));
            ptrs[i] = &packed[i];
        }
    }
    if (m.returns == Type::Int) {
        std::int64_t out = 0;
        m.call(*static_cast<Sim*>(instance), ptrs.data(), &out);
        marshal.intToVariant(ret, &out);
    } else {
        Packed out{};
        marshal.newInts(&out, nullptr);
        m.call(*static_cast<Sim*>(instance), ptrs.data(), &out);
        marshal.intsToVariant(ret, &out);
        marshal.freeInts(&out);
    }
    for (std::size_t i = 0; i < wanted; ++i) {
        if (m.takes[i] == Type::Bytes) {
            marshal.freeBytes(&packed[i]);
        }
    }
    error->error = GDEXTENSION_CALL_OK;
}

// A RefCounted that owns a Sim. Godot counts it; the Sim goes when it does.
GDExtensionObjectPtr create(void*, GDExtensionBool notifyPostinitialize) {
    const GDExtensionObjectPtr object = api.construct(&names.parent);
    api.setInstance(object, &names.klass, new Sim());
    if (notifyPostinitialize != 0 && marshal.notification != nullptr) {
        std::int64_t what = 0;  // NOTIFICATION_POSTINITIALIZE
        std::uint8_t reversed = 0;
        const GDExtensionConstTypePtr args[2] = {&what, &reversed};
        api.bindPtrcall(marshal.notification, object, args, nullptr);
    }
    return object;
}

void destroy(void*, GDExtensionClassInstancePtr instance) {
    delete static_cast<Sim*>(instance);
}

GDExtensionPropertyInfo property(Type type, StringName* name) {
    GDExtensionPropertyInfo info{};
    info.type = variantTypeOf(type);
    info.name = name;
    info.class_name = &names.none;
    info.hint = 0;   // PROPERTY_HINT_NONE
    info.hint_string = &names.empty;
    info.usage = 6;  // PROPERTY_USAGE_DEFAULT
    return info;
}

void registerAll() {
    names.klass = nameOf("GranadadSim");
    names.parent = nameOf("RefCounted");
    names.object = nameOf("Object");
    names.notification = nameOf("notification");
    names.none = nameOf("");
    names.size = nameOf("size");
    names.resize = nameOf("resize");
    api.string(&names.empty, "");

    marshal.intToVariant = api.toVariant(GDEXTENSION_VARIANT_TYPE_INT);
    marshal.intsToVariant = api.toVariant(GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY);
    marshal.variantToInt = api.fromVariant(GDEXTENSION_VARIANT_TYPE_INT);
    marshal.variantToBytes = api.fromVariant(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY);
    marshal.newInts = api.ptrConstructor(GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY, 0);
    marshal.freeInts = api.ptrDestructor(GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY);
    marshal.freeBytes = api.ptrDestructor(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY);
    // PackedByteArray.size, PackedInt32Array.resize, Object.notification: the
    // hashes Godot 4.8's own API listing gives. A Godot that has changed one
    // of these signatures answers null here and the class doesn't register.
    marshal.bytesSize = api.builtinMethod(GDEXTENSION_VARIANT_TYPE_PACKED_BYTE_ARRAY,
                                          &names.size, 3173160232LL);
    marshal.intsResize = api.builtinMethod(GDEXTENSION_VARIANT_TYPE_PACKED_INT32_ARRAY,
                                           &names.resize, 848867239LL);
    marshal.notification = api.methodBind(&names.object, &names.notification, 4023243586LL);
    if (marshal.intToVariant == nullptr || marshal.intsToVariant == nullptr ||
        marshal.variantToInt == nullptr || marshal.variantToBytes == nullptr ||
        marshal.newInts == nullptr || marshal.freeInts == nullptr ||
        marshal.freeBytes == nullptr || marshal.bytesSize == nullptr ||
        marshal.intsResize == nullptr || marshal.notification == nullptr) {
        complain("this Godot doesn't have the calls GranadadSim was written against");
        return;
    }

    GDExtensionClassCreationInfo6 klass{};
    klass.is_exposed = 1;
    klass.create_instance_func = create;
    klass.free_instance_func = destroy;
    api.registerClass(library, &names.klass, &names.parent, &klass);

    for (const Method& m : kMethods) {
        StringName methodName = nameOf(m.name);
        std::vector<StringName> argNames;
        std::vector<GDExtensionPropertyInfo> argInfo;
        std::vector<GDExtensionClassMethodArgumentMetadata> argMeta;
        argNames.reserve(m.takes.size());
        for (std::size_t i = 0; i < m.takes.size(); ++i) {
            argNames.push_back(nameOf(m.called[i]));
        }
        for (std::size_t i = 0; i < m.takes.size(); ++i) {
            argInfo.push_back(property(m.takes[i], &argNames[i]));
            argMeta.push_back(GDEXTENSION_METHOD_ARGUMENT_METADATA_NONE);
        }
        GDExtensionPropertyInfo returns = property(m.returns, &names.none);
        GDExtensionClassMethodInfo info{};
        info.name = &methodName;
        info.method_userdata = const_cast<Method*>(&m);
        info.call_func = call;
        info.ptrcall_func = ptrcall;
        info.method_flags = GDEXTENSION_METHOD_FLAGS_DEFAULT;
        info.has_return_value = 1;
        info.return_value_info = &returns;
        info.return_value_metadata = GDEXTENSION_METHOD_ARGUMENT_METADATA_NONE;
        info.argument_count = static_cast<std::uint32_t>(m.takes.size());
        info.arguments_info = argInfo.data();
        info.arguments_metadata = argMeta.data();
        api.registerMethod(library, &names.klass, &info);
    }
}

bool registered = false;

void initialize(void*, GDExtensionInitializationLevel level) {
    if (level != GDEXTENSION_INITIALIZATION_SCENE) {
        return;
    }
    registerAll();
    registered = marshal.notification != nullptr && marshal.intsResize != nullptr &&
                 marshal.bytesSize != nullptr;
}

void deinitialize(void*, GDExtensionInitializationLevel level) {
    if (level != GDEXTENSION_INITIALIZATION_SCENE || !registered) {
        return;
    }
    api.unregisterClass(library, &names.klass);
    registered = false;
}

template <typename F>
bool fetch(GDExtensionInterfaceGetProcAddress get, const char* name, F& out) {
    out = reinterpret_cast<F>(get(name));
    return out != nullptr;
}

}  // namespace

extern "C" {

#if defined(_WIN32)
__declspec(dllexport)
#else
__attribute__((visibility("default")))
#endif
GDExtensionBool granadad_sim_init(GDExtensionInterfaceGetProcAddress get,
                                  GDExtensionClassLibraryPtr lib,
                                  GDExtensionInitialization* init) {
    library = lib;
    bool ok = true;
    ok = fetch(get, "print_error", api.printError) && ok;
    ok = fetch(get, "classdb_register_extension_class6", api.registerClass) && ok;
    ok = fetch(get, "classdb_register_extension_class_method", api.registerMethod) && ok;
    ok = fetch(get, "classdb_unregister_extension_class", api.unregisterClass) && ok;
    ok = fetch(get, "classdb_construct_object3", api.construct) && ok;
    ok = fetch(get, "classdb_get_method_bind", api.methodBind) && ok;
    ok = fetch(get, "object_method_bind_ptrcall", api.bindPtrcall) && ok;
    ok = fetch(get, "object_set_instance", api.setInstance) && ok;
    ok = fetch(get, "string_name_new_with_latin1_chars", api.stringName) && ok;
    ok = fetch(get, "string_new_with_latin1_chars", api.string) && ok;
    ok = fetch(get, "variant_get_type", api.variantType) && ok;
    ok = fetch(get, "get_variant_from_type_constructor", api.toVariant) && ok;
    ok = fetch(get, "get_variant_to_type_constructor", api.fromVariant) && ok;
    ok = fetch(get, "variant_get_ptr_constructor", api.ptrConstructor) && ok;
    ok = fetch(get, "variant_get_ptr_destructor", api.ptrDestructor) && ok;
    ok = fetch(get, "variant_get_ptr_builtin_method", api.builtinMethod) && ok;
    ok = fetch(get, "packed_byte_array_operator_index_const", api.bytesAt) && ok;
    ok = fetch(get, "packed_int32_array_operator_index", api.intsAt) && ok;
    if (!ok) {
        // An older Godot than 4.7: no classdb_register_extension_class6.
        complain("GranadadSim needs Godot 4.7 or newer");
        return 0;
    }
    init->minimum_initialization_level = GDEXTENSION_INITIALIZATION_SCENE;
    init->userdata = nullptr;
    init->initialize = initialize;
    init->deinitialize = deinitialize;
    return 1;
}

}  // extern "C"
