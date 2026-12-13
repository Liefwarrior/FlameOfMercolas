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
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gdextension_interface.h"

#include "granadad/content/coords.hpp"
#include "granadad/content/lanes.hpp"
#include "granadad/content/world.hpp"
#include "granadad/sim/actor.hpp"
#include "granadad/sim/attributes.hpp"
#include "granadad/sim/barks.hpp"
#include "granadad/sim/barter.hpp"
#include "granadad/sim/brawl.hpp"
#include "granadad/sim/chargen.hpp"
#include "granadad/sim/chargen_origin.hpp"
#include "granadad/sim/chargen_raws.hpp"
#include "granadad/sim/companions.hpp"
#include "granadad/sim/crime.hpp"
#include "granadad/sim/difficulty.hpp"
#include "granadad/sim/dungeon.hpp"
#include "granadad/sim/faction.hpp"
#include "granadad/sim/fatigue.hpp"
#include "granadad/sim/human_scale.hpp"
#include "granadad/sim/items.hpp"
#include "granadad/sim/lockpick.hpp"
#include "granadad/sim/path_finder.hpp"
#include "granadad/sim/persona.hpp"
#include "granadad/sim/region_path.hpp"
#include "granadad/sim/rng.hpp"
#include "granadad/sim/shops.hpp"
#include "granadad/sim/sight.hpp"
#include "granadad/sim/social.hpp"
#include "granadad/sim/spellbook.hpp"
#include "granadad/sim/spellforge.hpp"
#include "granadad/sim/stealth.hpp"
#include "granadad/sim/street_economy.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/tile_query.hpp"
#include "granadad/sim/ward_actors.hpp"
#include "granadad/sim/watch.hpp"

namespace {

using namespace granadad;

// Bumped when a method's meaning changes, so the scripts can tell an old DLL.
constexpr std::int64_t kAbi = 18;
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
    // What you carry and what's in your purse, and the ward's counters with
    // what's on their shelves (items.hpp, shops.hpp).
    sim::ItemRegistry items;
    sim::Kit kit;
    std::int32_t coin = 0;
    sim::ShopRaws shops;
    sim::ShopLedger ledger;
    // One lock under the wire at a time (lockpick.hpp). Which locks are open or
    // jammed is the caller's: a lock here is just the pins and the attempt.
    sim::Lockpicking picking;
    // The player's skills: the levels, the uses toward the next, and the
    // dagger's pace (social.hpp's SkillTrack, the same one the tavern levels).
    sim::SkillTrack skills;
    // Where you stand with the ward's five guilds (faction.hpp): on the roll or
    // not, which rung, what they think of you and what each is worth in the
    // ward. The registry is shared because the ledger holds on to it.
    std::shared_ptr<const sim::FactionRegistry> factions;
    sim::FactionLedger standings;
    // The street's purses (street_economy.hpp): everybody the cells have put
    // in front of you, fed or not, flush or not, and where they sleep.
    sim::StreetEconomy street;
    // Who's where, for who can see who (sight.hpp): the square each of the
    // cell's people is stood on, by their place in the cell's list, which way
    // they face, and the player's square. In the cell's own squares; the
    // map's first square is the origin, so the two line up. Not kept and not
    // hashed -- the cell puts them all back every look.
    struct Body {
        std::int32_t x = 0, y = 0, z = 0;
        sim::Angle facing = 0;
        bool here = false;
    };
    std::vector<Body> bodies;
    Body player;
    std::int32_t originX = 0, originY = 0, originZ = 0;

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

void intsRet(GDExtensionTypePtr ret, const std::vector<std::int64_t>& values) {
    std::int64_t length = static_cast<std::int64_t>(values.size());
    std::int64_t unused = 0;
    const GDExtensionConstTypePtr want[1] = {&length};
    marshal.intsResize(ret, want, &unused, 1);
    if (values.empty()) {
        return;
    }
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

// link_rules(level) -> [most_fine, back_fine_per_second]
// The link meter's top at this LINKCRAFT and the sheet's WIT as it stands (a
// held tuning counts), and what comes back to it a second. See spellforge.hpp.
void linkRules(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t wit = s.attributes.value(sim::AttributeId::Wit);
    intsRet(ret, {static_cast<std::int64_t>(sim::linkMaxPoints(wit, smallArg(args, 0))) *
                      sim::kFatiguePointFine,
                  sim::linkBackFinePerSecond(wit)});
}

// dial_rules() -> [lowest, highest, step]
// The difficulty dial's reach and the step a setting moves it by (difficulty.hpp).
void dialRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {sim::kDifficultyMin, sim::kDifficultyMax, sim::kDifficultyStep});
}

// dial_label(dial) -> the sim's own word for where it sits, a letter a number
// ("FAIR", "HARD +40"). There's no string out of here, so it comes as codes.
void dialLabel(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string label = sim::difficultyLabel(smallArg(args, 0));
    std::vector<std::int64_t> codes;
    codes.reserve(label.size());
    for (const char c : label) {
        codes.push_back(static_cast<unsigned char>(c));
    }
    intsRet(ret, codes);
}

// dial_scale(kind, amount, dial, hard) -> what the dial makes of it. The
// identity at 0, every kind. kind:
//   0  a blow that landed on you            1  one your guard caught (hard: a hard swing)
//   2  a blow you landed                    3  a tavern fighter's wind-up, in steps
//   4  the Outfall's tell (amount unread)   5  the Outfall's wind-up (amount unread)
void dialScale(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t amount = smallArg(args, 1);
    const std::int32_t dial = sim::clampDifficulty(smallArg(args, 2));
    const bool hard = intArg(args, 3) != 0;
    std::int64_t out = amount;
    switch (intArg(args, 0)) {
        case 0: out = sim::scaleDamageTaken(amount, dial); break;
        case 1: out = sim::scaleDamageCaught(amount, dial, hard); break;
        case 2: out = sim::scaleDamageDealt(amount, dial); break;
        case 3: out = sim::scaleTellSteps(amount, dial); break;
        case 4: out = sim::foeTellSteps(dial); break;
        case 5: out = sim::foeWindUpSteps(dial); break;
        default: break;
    }
    intRet(ret, out);
}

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

// --- who can see who ---------------------------------------------------------
//
// The street's eyes, worked out here and not off the cell's physics: the cell
// says which square everybody's stood on (the map's own squares, sim_map.gd's
// near()) and which way they face, and gets back who can see you, how far off
// they are and whether you're in front of them. Line of sight is sight.hpp's,
// over the map load_map was given. With no map there's nothing known to be in
// the way, and the line is open.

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

// cast_link(index, level, roll, meter_fine) -> [outcome, chance, meter_fine, cost_fine]
// One try at opening a crafting off the link meter. Same outcomes as cast():
//   0  it opened, and it's paid      1  the link slipped, paid all the same
//   2  not enough on the meter       3  it can't be opened at all
// Nothing cools after: the meter is the only thing between one and the next.
// The wind isn't touched and doesn't weigh the roll.
void castLink(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t meter = std::max<std::int64_t>(0, intArg(args, 3));
    const sim::Spell* spell = craftAt(s, intArg(args, 0));
    if (spell == nullptr || craftRefusal(*spell) != 0) {
        intsRet(ret, {3, 0, meter, 0});
        return;
    }
    const std::int64_t cost = static_cast<std::int64_t>(sim::linkCost(*spell)) * sim::kFatiguePointFine;
    if (meter < cost) {
        intsRet(ret, {2, 0, meter, cost});
        return;
    }
    const std::int32_t wit = s.attributes.value(sim::AttributeId::Wit);
    const std::int32_t chance = std::clamp(
        sim::kCastBasePercent + sim::kCastPercentPerLevel * smallArg(args, 1) -
            sim::kCastPercentPerDifficulty * sim::spellDifficulty(*spell) + sim::castWitBonusPercent(wit),
        sim::kCastFloorPercent, sim::kCastCeilPercent);
    const std::uint64_t roll = static_cast<std::uint64_t>(intArg(args, 2));
    const bool opened = static_cast<std::int32_t>(roll % 100U) < chance;
    intsRet(ret, {opened ? 0 : 1, chance, meter - cost, cost});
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

// --- the counter ------------------------------------------------------------
//
// What you carry, your purse, and the ward's counters: the sim's ItemRegistry,
// Kit and ShopLedger, and its own prices (shops.hpp, barter.hpp). Who the
// keeper is to you and how good either of you is at a haggle are the script's
// to pass in, till the standings and the skills come over too.

const sim::ItemDef* itemAt(const Sim& s, std::int64_t index) {
    if (index < 0 || index > 1000000) {
        return nullptr;
    }
    return s.items.at(static_cast<std::int32_t>(index));
}

const sim::ShopCounter* counterAt(const Sim& s, std::int64_t index) {
    const std::vector<sim::ShopCounter>& counters = s.shops.counters();
    if (index < 0 || static_cast<std::size_t>(index) >= counters.size()) {
        return nullptr;
    }
    return &counters[static_cast<std::size_t>(index)];
}

sim::Attitude attitudeArg(const GDExtensionConstTypePtr* args, int i) {
    return static_cast<sim::Attitude>(
        std::clamp(smallArg(args, i), 0, static_cast<std::int32_t>(sim::Attitude::Kin)));
}

std::int32_t loadBudget(const Sim& s) {
    return sim::loadCapDrams(s.attributes.value(sim::AttributeId::Might));
}

std::int64_t indexOfCounter(const Sim& s, const sim::ShopCounter* counter) {
    return counter == nullptr ? -1 : static_cast<std::int64_t>(counter - s.shops.counters().data());
}

// Every unit of a counter's shelf is the ledger's. A counter the ledger has
// never heard of keeps an endless shelf, which is the tavern's rule too.
std::int32_t shelfStock(const Sim& s, const sim::ShopCounter& counter, std::string_view id) {
    if (s.ledger.counter(counter.id) == nullptr) {
        return 1;
    }
    return s.ledger.stockOf(counter.id, id);
}

// items_load(json) -> rows. content/raws/items/items.json, whole. A second
// call starts again, and empties the pack.
void itemsLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.items = sim::ItemRegistry::fromJson(textArg(args, 0));
    s.kit = sim::Kit(s.items.size());
    intRet(ret, static_cast<std::int64_t>(s.items.size()));
}

// items_add(json) -> rows. One of the other items_*.json files, laid after.
// What's in the pack stays where it is.
void itemsAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.items.appendJson(textArg(args, 0));
    s.kit.resize(s.items.size());
    intRet(ret, static_cast<std::int64_t>(s.items.size()));
}

// item_find(id) -> its row, or -1. Rows are the order the raws came in, less
// any the sim threw out, so ask by id.
void itemFind(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.items.indexOf(textArg(args, 0)));
}

// item(index) -> [drams, royals, slot, weapon, damage_lo, damage_hi, grip, dr,
//                 heat, fixed, contraband, uses, category], or [] past the end.
// slot, weapon, grip and category are items.hpp's and brawl.hpp's enums.
void itemRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ItemDef* def = itemAt(s, intArg(args, 0));
    if (def == nullptr) {
        intsOut(ret, {});
        return;
    }
    intsRet(ret, {def->drams, def->royals, static_cast<std::int64_t>(def->slot),
                  static_cast<std::int64_t>(def->weaponClass), def->damageLo, def->damageHi,
                  static_cast<std::int64_t>(def->grip), def->dr, def->heat, def->fixed ? 1 : 0,
                  def->contraband.empty() ? 0 : 1, static_cast<std::int64_t>(def->effects.size()),
                  static_cast<std::int64_t>(sim::itemCategory(*def))});
}

// pack() -> [index, count, stolen, worn] for every row you've got any of, in
// row order.
void pack(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::int64_t> out;
    for (std::size_t i = 0; i < s.kit.rows(); ++i) {
        const auto index = static_cast<std::int32_t>(i);
        const std::int32_t count = s.kit.count(index);
        if (count > 0) {
            out.insert(out.end(), {index, count, s.kit.stolen(index), s.kit.isWorn(index) ? 1 : 0});
        }
    }
    intsOut(ret, out);
}

// pack_give(index, units, stolen) -> [result, count]
//   0  it's in the pack
//   1  too much on you already: nothing went in (the load rule TAKE uses)
//   2  not a thing you can carry: no such row, a strongbox, a sack good
// `stolen` 1 marks what went in as somebody else's.
void packGive(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ItemDef* def = itemAt(s, intArg(args, 0));
    const std::int32_t units = std::max(0, smallArg(args, 1));
    if (def == nullptr || def->fixed || !def->contraband.empty() || units == 0) {
        intsRet(ret, {2, def == nullptr ? 0 : s.kit.count(static_cast<std::int32_t>(intArg(args, 0)))});
        return;
    }
    const auto index = static_cast<std::int32_t>(intArg(args, 0));
    const std::int32_t drams = def->drams * units;
    if (drams > 0 && s.kit.weight(s.items) + drams > loadBudget(s)) {
        intsRet(ret, {1, s.kit.count(index)});
        return;
    }
    s.kit.add(index, units);
    if (intArg(args, 2) != 0) {
        s.kit.markStolen(index, units);
    }
    intsRet(ret, {0, s.kit.count(index)});
}

// pack_drop(index, units) -> how many came out. Taken to nothing, it's off you too.
void packDrop(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    if (itemAt(s, intArg(args, 0)) == nullptr) {
        intRet(ret, 0);
        return;
    }
    intRet(ret, s.kit.take(static_cast<std::int32_t>(intArg(args, 0)),
                           std::max(0, smallArg(args, 1))));
}

// pack_wear(index) -> 1 if it's on. Whatever was in its slot comes off, and so does
// whatever the two-hand rule takes off.
void packWear(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    if (itemAt(s, intArg(args, 0)) == nullptr) {
        intRet(ret, 0);
        return;
    }
    intRet(ret, s.kit.wear(s.items, static_cast<std::int32_t>(intArg(args, 0))) ? 1 : 0);
}

// pack_bare(slot) -> the row that was in it, or -1
void packBare(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t slot = smallArg(args, 0);
    if (slot <= 0 || slot > static_cast<std::int32_t>(sim::kWornSlotCount)) {
        intRet(ret, -1);
        return;
    }
    const auto which = static_cast<sim::ItemSlot>(slot);
    const std::int32_t was = s.kit.worn(which);
    s.kit.bare(which);
    intRet(ret, was);
}

// pack_use(index, hp, hp_max) -> [result, hp_after, attribute, size, seconds, ...]
//   0  used: one unit's gone, hp_after is what it mended you to, and every held
//      tuning it lays follows as a triple (attributes.hpp's order, signed, room seconds)
//   1  you haven't got one
//   2  it has no use
//   3  you're well already and all it does is mend, so nothing's spent
// Tavern::useItem, line for line: a mend tops out at hp_max, a harm stops at the
// vitality floor. The tunings are the caller's to lay (game/craft.gd keeps them).
void packUse(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ItemDef* def = itemAt(s, intArg(args, 0));
    const std::int32_t hpMax = std::max(1, smallArg(args, 2));
    std::int32_t hp = std::clamp(smallArg(args, 1), 0, hpMax);
    if (def == nullptr || s.kit.count(static_cast<std::int32_t>(intArg(args, 0))) <= 0) {
        intsRet(ret, {1, hp});
        return;
    }
    if (def->effects.empty()) {
        intsRet(ret, {2, hp});
        return;
    }
    bool lands = false;
    for (const sim::ItemEffect& effect : def->effects) {
        lands = lands || effect.kind == sim::ItemEffectKind::Attribute || effect.magnitude < 0 || hp < hpMax;
    }
    if (!lands) {
        intsRet(ret, {3, hp});
        return;
    }
    s.kit.take(static_cast<std::int32_t>(intArg(args, 0)), 1);
    std::vector<std::int64_t> out{0, 0};
    for (const sim::ItemEffect& effect : def->effects) {
        if (effect.kind == sim::ItemEffectKind::Vitality) {
            hp = effect.magnitude > 0 ? std::min(hpMax, hp + effect.magnitude)
                                      : std::max(sim::kVitalityFloor, hp + effect.magnitude);
            continue;
        }
        out.insert(out.end(), {static_cast<std::int64_t>(effect.attribute), effect.magnitude, effect.seconds});
    }
    out[1] = hp;
    intsOut(ret, out);
}

// pack_load() -> [drams, budget, legs_q8, dr]. What's on you, what you can carry on
// the sheet as it stands, what that leaves your legs, and what your coat turns.
void packLoad(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::int32_t drams = s.kit.weight(s.items);
    const std::int32_t budget = loadBudget(s);
    intsRet(ret, {drams, budget, sim::loadSpeedScaleQ8(drams, budget), s.kit.wornDr(s.items)});
}

// purse(delta) -> what's in it after, or -1 and nothing moved if it won't
// cover the delta. purse(0) just looks.
void purse(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t delta = std::clamp<std::int64_t>(intArg(args, 0), -1000000000, 1000000000);
    const std::int64_t after = static_cast<std::int64_t>(s.coin) + delta;
    if (after < 0 || after > 1000000000) {
        intRet(ret, -1);
        return;
    }
    s.coin = static_cast<std::int32_t>(after);
    intRet(ret, s.coin);
}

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

// skills_load(content_dir) -> how many skills the raws have. Every one at 0,
// nothing used. A body coming through a door takes its own back after this.
void skillsLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.skills = sim::SkillTrack::load(std::filesystem::path(std::string(textArg(args, 0))));
    intRet(ret, static_cast<std::int64_t>(s.skills.size()));
}

// skills_start(content_dir, companion, calling, homeland) -> skills set
// A new body's skills, the way the old build's door made them
// (render/character_build.cpp): a quick start's sheet whole off its companion
// file, or else the calling's Primary, Major and Minor at their starting
// levels, and the homeland's leanings on top of either. Empty means none.
void skillsStart(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::filesystem::path dir(std::string(textArg(args, 0)));
    const std::string companion(textArg(args, 1));
    const std::string calling(textArg(args, 2));
    const std::string homeland(textArg(args, 3));
    s.skills = sim::SkillTrack::load(dir);
    std::int64_t set = 0;
    if (!companion.empty()) {
        const sim::CompanionTemplate quick = sim::CompanionTemplate::load(dir, companion);
        if (quick.loaded()) {
            set += quick.applyStartingSkills(s.skills);
        }
    } else if (!calling.empty()) {
        const sim::CallingRegistry callings = sim::CallingRegistry::load(dir, s.skills);
        if (const sim::CallingTemplate* trade = callings.find(calling); trade != nullptr) {
            const auto tier = [&s, &set](const std::vector<std::string>& ids, sim::SkillDesignation d) {
                for (const std::string& id : ids) {
                    if (s.skills.setLevel(id, sim::startingLevelFor(d))) {
                        ++set;
                    }
                }
            };
            tier(trade->primary, sim::SkillDesignation::Primary);
            tier(trade->major, sim::SkillDesignation::Major);
            tier(trade->minor, sim::SkillDesignation::Minor);
        }
    }
    if (!homeland.empty()) {
        const sim::FactionRegistry factions = sim::FactionRegistry::load(dir);
        const sim::HomelandRegistry lands = sim::HomelandRegistry::load(dir, s.skills, factions);
        if (const sim::Homeland* land = lands.find(homeland); land != nullptr) {
            sim::ChargenEffects fx;
            sim::foldHomeland(fx, *land);
            set += sim::applySkillDeltas(s.skills, fx);
        }
    }
    intRet(ret, set);
}

// skill(id) -> [level, uses, need, governing, aptitude], or [] for no such
// skill. `need` is the uses the next level takes at this body's pace (0 at
// the top); `governing` is the attribute's index or -1; `aptitude` is
// attributes.hpp's AptitudeTier.
void skillRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::SkillTrack::Entry* e = s.skills.find(textArg(args, 0));
    if (e == nullptr) {
        intsOut(ret, {});
        return;
    }
    const std::int64_t need = e->level >= 100 ? 0 : s.skills.scaledUsesForLevel(e->id, e->level);
    intsRet(ret, {e->level, e->uses, need,
                  e->governingAttribute.has_value() ? static_cast<std::int64_t>(*e->governingAttribute) : -1,
                  static_cast<std::int64_t>(e->aptitudeTier)});
}

// skill_use(id, effort) -> [rose, level, uses, need]
// You get better at a thing by doing it (SkillTrack::use): `effort` uses
// toward the next level, and `rose` is 1 when that was the one that did it.
void skillUse(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string id(textArg(args, 0));
    const bool rose = s.skills.use(id, std::max(1, smallArg(args, 1)));
    const sim::SkillTrack::Entry* e = s.skills.find(id);
    if (e == nullptr) {
        intsOut(ret, {});
        return;
    }
    const std::int64_t need = e->level >= 100 ? 0 : s.skills.scaledUsesForLevel(e->id, e->level);
    intsRet(ret, {rose ? 1 : 0, e->level, e->uses, need});
}

// skills_add(id, delta) -> the level it's at now, or -1 for no such skill.
// What a past or a calling of your own puts on top of where the sheet started
// it, clamped the way every setLevel is (chargen_raws.cpp's applySkillDeltas,
// one skill at a time).
void skillsAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string id(textArg(args, 0));
    if (!s.skills.setLevel(id, s.skills.level(id) + smallArg(args, 1))) {
        intRet(ret, -1);
        return;
    }
    intRet(ret, s.skills.level(id));
}

// skills_keep() -> the skills as bytes (SkillTrack's own save frame).
void skillsKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::uint8_t> image;
    s.skills.encodeSave(image);
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// skills_take(image) -> 1 if it took. Atomic: refused whole, nothing changes.
void skillsTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    const std::vector<std::uint8_t> bytes(image.begin(), image.end());
    intRet(ret, s.skills.decodeSave(bytes) ? 1 : 0);
}

// standings_load(content_dir) -> how many guilds the raws have. Every row at
// nothing: off the roll, standing 0, influence where the ladder starts it.
void standingsLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.factions = std::make_shared<const sim::FactionRegistry>(
        sim::FactionRegistry::load(std::filesystem::path(std::string(textArg(args, 0)))));
    s.standings.attach(s.factions);
    intRet(ret, static_cast<std::int64_t>(s.standings.size()));
}

// standings_seed(content_dir, homeland) -> rows seeded. What a homeland's
// people already think of you before you've done a thing, the old build's
// character_build.cpp: seeded straight onto the row, no rival mirror.
void standingsSeed(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::filesystem::path dir(std::string(textArg(args, 0)));
    const std::string homeland(textArg(args, 1));
    std::int64_t seeded = 0;
    if (s.factions != nullptr && !homeland.empty()) {
        const sim::SkillTrack raws = sim::SkillTrack::load(dir);
        const sim::HomelandRegistry lands = sim::HomelandRegistry::load(dir, raws, *s.factions);
        if (const sim::Homeland* land = lands.find(homeland); land != nullptr) {
            sim::ChargenEffects fx;
            sim::foldHomeland(fx, *land);
            for (const auto& [id, delta] : fx.factionStandings) {
                const std::int32_t index = s.factions->indexOf(id);
                if (index >= 0 && delta != 0) {
                    s.standings.seedStanding(index, delta);
                    ++seeded;
                }
            }
        }
    }
    intRet(ret, seeded);
}

// standing_seed(faction, standing) -> 1 if the guild's there. A new body's
// row written straight, the way character_build.cpp seeds the homeland and the
// past together: the sum goes on once, no rival mirror.
void standingSeedRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t index = s.factions == nullptr ? -1 : s.factions->indexOf(textArg(args, 0));
    if (index < 0) {
        intRet(ret, 0);
        return;
    }
    s.standings.seedStanding(index, smallArg(args, 1));
    intRet(ret, 1);
}

std::int32_t factionArg(const Sim& s, const GDExtensionConstTypePtr* args, int i) {
    return s.factions == nullptr ? -1 : s.factions->indexOf(textArg(args, i));
}

// standing(faction) -> [index, member, rank, standing, influence, next_standing,
//                       next_skill], or [] for no such guild. The next two are
// what the next rung costs, -1 for both at the top of the ladder.
void standingRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = factionArg(s, args, 0);
    if (i < 0) {
        intsOut(ret, {});
        return;
    }
    const sim::FactionRank* next = s.standings.nextRung(i);
    intsRet(ret, {i, s.standings.isMember(i) ? 1 : 0, s.standings.rank(i), s.standings.standing(i),
                  s.standings.influence(i), next == nullptr ? -1 : next->standing,
                  next == nullptr ? -1 : next->skillLevel});
}

// standing_unlocked(faction, token) -> 1 when a rung you hold opens it.
void standingUnlocked(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.standings.unlocked(factionArg(s, args, 0), textArg(args, 1)) ? 1 : 0);
}

// standing_deed(faction, deed) -> your standing with them after. `deed` is
// social.hpp's Deed: a thing done to one of theirs, which they hear about
// secondhand.
void standingDeed(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = factionArg(s, args, 0);
    const std::int64_t deed = intArg(args, 1);
    if (i >= 0 && deed >= 0 && deed < static_cast<std::int64_t>(sim::kDeedCount)) {
        s.standings.recordDeed(i, static_cast<sim::Deed>(deed));
    }
    intRet(ret, s.standings.standing(i));
}

// standing_add(faction, delta) -> your standing with them after. The rivals
// take half of it the other way (the mirror).
void standingAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = factionArg(s, args, 0);
    if (i >= 0) {
        s.standings.addStanding(i, std::clamp(smallArg(args, 1), -200, 200));
    }
    intRet(ret, s.standings.standing(i));
}

// standing_join(faction) / standing_advance(faction) -> faction.hpp's
// LadderResult, 0 granted. Every rung is earned, the first included: standing
// with them and a level in the ladder's own skill, off your sheet.
void standingJoin(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, static_cast<std::int64_t>(s.standings.join(factionArg(s, args, 0), s.skills)));
}

void standingAdvance(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, static_cast<std::int64_t>(s.standings.advance(factionArg(s, args, 0), s.skills)));
}

// standing_price(faction) -> the percent a counter run by one of theirs moves
// for you (guildPricePercent), 0 for no guild.
void standingPrice(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = factionArg(s, args, 0);
    intRet(ret, i < 0 ? 0 : sim::guildPricePercent(s.standings, i));
}

// faction_for_job(family) -> the guild that claims a job family ("trade",
// "clergy"), or -1. Out of the owner's factions.json, not a table here.
void factionForJob(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.factions == nullptr ? -1 : s.factions->factionForJobPrefix(textArg(args, 0)));
}

// standings_keep() -> the ledger as bytes (FactionLedger's own codec).
void standingsKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.standings.encode();
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// standings_take(image) -> 1 if it took. Decoded over a copy of the loaded
// ledger so the registry stays attached, and refused whole if the row count
// isn't the raws' (a save from before a guild was added).
void standingsTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    sim::FactionLedger next = s.standings;
    if (s.factions == nullptr ||
        !sim::FactionLedger::decode(std::vector<std::uint8_t>(image.begin(), image.end()), next) ||
        next.size() != s.factions->size()) {
        intRet(ret, 0);
        return;
    }
    s.standings = std::move(next);
    intRet(ret, 1);
}

// Every shelf row checked against what's loaded, the tavern's own test: a
// fixed thing, a sack good, a worthless one or an id the raws haven't got is
// dropped. Keepers aren't checked: the notables are the script's.
void pruneShelves(Sim& s) {
    s.shops.prune(
        [&s](const std::string& id) {
            const sim::ItemDef* def = s.items.find(id);
            return def != nullptr && !def->fixed && def->contraband.empty() && def->royals > 0;
        },
        [](const std::string&) { return true; });
    s.ledger.seed(s.shops);
}

// shops_load(json) -> counters. content/raws/shops/shops.json, whole. Load the
// items first: a shelf row the items don't have is dropped. Every shelf goes
// back to what the raws stock it with.
void shopsLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.shops = sim::ShopRaws::fromJson(textArg(args, 0));
    pruneShelves(s);
    intRet(ret, static_cast<std::int64_t>(s.shops.counters().size()));
}

// shops_add(json) -> counters. shops_extra.json, laid after: a counter or a
// keeper already in isn't touched. The shelves are stocked again.
void shopsAdd(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.shops.appendJson(textArg(args, 0));
    pruneShelves(s);
    intRet(ret, static_cast<std::int64_t>(s.shops.counters().size()));
}

// shop_find(id) -> the counter, or -1
void shopFind(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, indexOfCounter(s, s.shops.find(textArg(args, 0))));
}

// shop_keeper(notable) -> the counter this notable keeps, or -1
void shopKeeper(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, indexOfCounter(s, s.shops.forKeeper(textArg(args, 0))));
}

// shelf(counter, attitude, haggle, keeper_haggle, guild_percent)
//   -> [item, stock, price, least] for each thing it sells
// price is what it's marked at to you, least as low as it'll go on a haggle.
// attitude is barks.hpp's (0 hostile .. 5 kin), the haggles are skill levels.
void shelf(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ShopCounter* counter = counterAt(s, intArg(args, 0));
    std::vector<std::int64_t> out;
    if (counter != nullptr) {
        const sim::Attitude attitude = attitudeArg(args, 1);
        for (const std::string& id : counter->sells) {
            const std::int32_t index = s.items.indexOf(id);
            const sim::ItemDef* def = s.items.at(index);
            if (def == nullptr) {
                continue;
            }
            out.insert(out.end(),
                       {index, shelfStock(s, *counter, id),
                        sim::counterBuyPrice(def->royals, attitude, smallArg(args, 2),
                                             smallArg(args, 3), smallArg(args, 4)),
                        sim::counterMinBuyPrice(def->royals, attitude, smallArg(args, 2),
                                                smallArg(args, 3), smallArg(args, 4))});
        }
    }
    intsOut(ret, out);
}

// pawn(counter, attitude, haggle, keeper_haggle, guild_percent, heat)
//   -> [item, count, stolen, check, offer, most] for each thing you could sell
// What a counter that buys would take off you: carried, not worn, worth
// something, not a sack good and not on its never list. check is shops.hpp's
// SaleCheck (1 won't touch stolen, 2 you're too hot, 3 taxed for the heat,
// 4 won't deal with you), offer what it says first, most as far as a haggle
// gets it. A counter that doesn't buy gives [].
void pawn(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ShopCounter* counter = counterAt(s, intArg(args, 0));
    std::vector<std::int64_t> out;
    if (counter != nullptr && counter->buys()) {
        const sim::Attitude attitude = attitudeArg(args, 1);
        for (std::size_t i = 0; i < s.kit.rows(); ++i) {
            const auto index = static_cast<std::int32_t>(i);
            const std::int32_t count = s.kit.count(index);
            const sim::ItemDef* def = s.items.at(index);
            if (count <= 0 || s.kit.isWorn(index) || def == nullptr || def->fixed ||
                !def->contraband.empty() || def->royals <= 0 ||
                std::find(counter->neverBuys.begin(), counter->neverBuys.end(), def->id) !=
                    counter->neverBuys.end()) {
                continue;
            }
            const bool stolen = s.kit.stolen(index) > 0;
            const sim::SellQuote quote = sim::counterSellQuote(
                def->royals, counter->buysPercent, counter->acceptsStolen, stolen,
                smallArg(args, 5), attitude, smallArg(args, 2), smallArg(args, 3),
                smallArg(args, 4));
            const std::int32_t most =
                quote.refused() ? 0
                                : std::max(quote.offer, sim::counterMaxSellPrice(
                                                            def->royals, attitude, smallArg(args, 2),
                                                            smallArg(args, 3), smallArg(args, 4)));
            out.insert(out.end(), {index, count, stolen ? 1 : 0,
                                   static_cast<std::int64_t>(quote.check),
                                   quote.refused() ? 0 : quote.offer, most});
        }
    }
    intsOut(ret, out);
}

// buy(counter, item, price) -> [result, purse]
//   0  it's yours: the coin's gone and the shelf's one down
//   1  out of stock
//   2  your purse won't cover it
//   3  too much on you already
//   4  not for sale here
// The price is the script's (shelf()'s, or a haggle's), the tavern's rule.
void buy(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ShopCounter* counter = counterAt(s, intArg(args, 0));
    const sim::ItemDef* def = itemAt(s, intArg(args, 1));
    const std::int32_t price = smallArg(args, 2);
    const auto answer = [&](std::int64_t result) { intsRet(ret, {result, s.coin}); };
    if (counter == nullptr || def == nullptr || price <= 0 ||
        std::find(counter->sells.begin(), counter->sells.end(), def->id) == counter->sells.end()) {
        answer(4);
        return;
    }
    if (shelfStock(s, *counter, def->id) <= 0) {
        answer(1);
        return;
    }
    if (s.coin < price) {
        answer(2);
        return;
    }
    if (def->drams > 0 && s.kit.weight(s.items) + def->drams > loadBudget(s)) {
        answer(3);
        return;
    }
    s.kit.add(static_cast<std::int32_t>(intArg(args, 1)), 1);
    s.coin -= price;
    if (s.ledger.counter(counter->id) != nullptr) {
        (void)s.ledger.take(counter->id, def->id, 1);
    }
    answer(0);
}

// sell(counter, item, price) -> [result, purse]
//   0  sold: the coin's yours and it's on their shelf
//   1  you're not carrying it
//   2  take it off first
//   3  they don't buy
void sell(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const sim::ShopCounter* counter = counterAt(s, intArg(args, 0));
    const sim::ItemDef* def = itemAt(s, intArg(args, 1));
    const std::int32_t price = smallArg(args, 2);
    const auto answer = [&](std::int64_t result) { intsRet(ret, {result, s.coin}); };
    if (counter == nullptr || !counter->buys() || price <= 0) {
        answer(3);
        return;
    }
    const auto index = static_cast<std::int32_t>(intArg(args, 1));
    if (def == nullptr || s.kit.count(index) <= 0) {
        answer(1);
        return;
    }
    if (s.kit.isWorn(index)) {
        answer(2);
        return;
    }
    if (s.kit.take(index, 1) != 1) {
        answer(1);
        return;
    }
    s.coin = static_cast<std::int32_t>(std::min<std::int64_t>(1000000000, s.coin + price));
    if (s.ledger.counter(counter->id) != nullptr) {
        s.ledger.put(counter->id, def->id, 1);
    }
    answer(0);
}

// haggle(buying, worth, most, attitude, haggle, keeper_haggle, guild_percent,
//        slider) -> [struck, price, reach, effort, at_nought, at_full]
// One deal on the slider (0..100): buying, `worth` is the thing's royals;
// selling, it's what they offered first and `most` is pawn()'s most. Not
// struck is "not that far": no price, nothing moves. effort is the haggle
// practice it earns (0 at their price, 1 fair, 2 hard). at_nought and at_full
// are the two ends of the slider in coin, so the screen can draw it.
void haggle(Sim&, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    sim::HaggleTerms terms;
    const bool buying = intArg(args, 0) != 0;
    terms.basePrice = std::max(1, smallArg(args, 1));
    terms.attitude = attitudeArg(args, 3);
    terms.playerSkill = smallArg(args, 4);
    terms.merchantSkill = smallArg(args, 5);
    terms.goods = buying ? sim::Goods::BuyItem : sim::Goods::SellItem;
    terms.guildPercent = smallArg(args, 6);
    if (!buying && smallArg(args, 2) > 0) {
        terms.maxSellReserve = smallArg(args, 2);
    }
    const sim::SlideVerdict verdict = sim::slideVerdict(terms, smallArg(args, 7));
    const sim::SlideGround ground = sim::slideGround(terms);
    intsRet(ret, {verdict.struck ? 1 : 0, verdict.struck ? verdict.price : 0, verdict.reach,
                  verdict.effort, ground.atZero, ground.atFull});
}

// restock(day, supply) -> units put back on shelves. Once a day; a day that's
// been done does nothing. `supply` is what the ward made that day.
void restock(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.ledger.restockForDay(intArg(args, 0), std::max(0, smallArg(args, 1))));
}

// pack_keep() -> the pack's save image, as bytes. Keyed by id, so a raws row
// added later doesn't move it.
void packKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.kit.encode(s.items);
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// pack_take(image) -> 1 if it took. The sim's own decode: one that names a
// thing the raws have lost is refused whole, and changes nothing.
void packTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    const std::vector<std::uint8_t> bytes(image.begin(), image.end());
    sim::Kit kit;
    if (!sim::Kit::decode(bytes, s.items, kit)) {
        intRet(ret, 0);
        return;
    }
    kit.resize(s.items.size());
    s.kit = std::move(kit);
    intRet(ret, 1);
}

// shelves_keep() -> every counter's shelf and the last day stocked, as bytes
void shelvesKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.ledger.encode();
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// shelves_take(image) -> 1 if it took
void shelvesTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    sim::ShopLedger ledger;
    if (!ledger.decode(reinterpret_cast<const std::uint8_t*>(image.data()), image.size())) {
        intRet(ret, 0);
        return;
    }
    s.ledger = std::move(ledger);
    intRet(ret, 1);
}

// --- the street's purses (street_economy.hpp) ------------------------------

// street_load(json) -> the houses it read, or -1 if it isn't the raws. Forgets
// everybody: load first, then join, then street_restore a save over it.
void streetLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.street.load(textArg(args, 0)) ? static_cast<std::int64_t>(s.street.houses().size()) : -1);
}

// street_join(key, job, coin, who) -> the body's index. Once a key.
void streetJoin(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string key(textArg(args, 0));
    const std::string job(textArg(args, 1));
    intRet(ret, s.street.join(key, job, std::max(0, smallArg(args, 2)), textArg(args, 3)));
}

// street_hours(from, hours) -> street_ledger() after them
void streetLedger(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret);
void streetHours(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.street.hours(smallArg(args, 0), smallArg(args, 1));
    streetLedger(s, args, ret);
}

// street_body(key) -> [index, coin, belly, dry, tired, doing, where, job, keeps], or []
// for a key that's never joined. `keeps` is 1 if they keep a house.
void streetBody(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = s.street.find(textArg(args, 0));
    if (i < 0) {
        intsRet(ret, std::vector<std::int64_t>{});
        return;
    }
    const sim::StreetBody& b = s.street.bodies()[static_cast<std::size_t>(i)];
    intsRet(ret, {i, b.coin, b.belly, b.dry, b.tired, static_cast<std::int64_t>(b.doing), b.where, b.job,
                  s.street.keepsAny(i) ? 1 : 0});
}

// street_house(i) -> [kind, price, left, daily, till, keeper body or -1], or [] past the end
void streetHouse(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t i = intArg(args, 0);
    if (i < 0 || static_cast<std::size_t>(i) >= s.street.houses().size()) {
        intsRet(ret, std::vector<std::int64_t>{});
        return;
    }
    const sim::StreetHouse& h = s.street.houses()[static_cast<std::size_t>(i)];
    intsRet(ret, {static_cast<std::int64_t>(h.kind), h.price, h.left, h.daily, h.till,
                  s.street.keeperOf(static_cast<std::int32_t>(i))});
}

// street_take(key, coin) -> what they had of it (a hand in the coat)
void streetTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    intRet(ret, s.street.take(s.street.find(textArg(args, 0)), smallArg(args, 1)));
}

// street_pay(key, coin) -> coin paid, or 0 for a key that's never joined (across a counter)
void streetPay(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int32_t i = s.street.find(textArg(args, 0));
    const std::int32_t coin = std::max(0, smallArg(args, 1));
    if (i < 0) {
        intRet(ret, 0);
        return;
    }
    s.street.pay(i, coin);
    intRet(ret, coin);
}

// street_ledger() -> [minted, sunk, held, meals, ales, beds let, nights rough,
// hours hungry, coins begged, bodies]
void streetLedger(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const sim::StreetLedger& l = s.street.ledger();
    intsRet(ret, {l.minted, l.sunk, s.street.held(), l.meals, l.ales, l.bedsLet, l.rough, l.hungry, l.begged,
                  static_cast<std::int64_t>(s.street.bodies().size())});
}

// street_keep() -> the street's save image, as bytes
void streetKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    const std::vector<std::uint8_t> image = s.street.encode();
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// street_restore(image) -> 1 if it took. Refused whole, nothing changed, if not.
void streetRestore(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    intRet(ret, s.street.decode(reinterpret_cast<const std::uint8_t*>(image.data()), image.size()) ? 1 : 0);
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

const std::array<Method, 110> kMethods = {{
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
    {"items_load", itemsLoad, Type::Int,
     {Type::Bytes},
     {"json"}},
    {"items_add", itemsAdd, Type::Int,
     {Type::Bytes},
     {"json"}},
    {"item_find", itemFind, Type::Int,
     {Type::Bytes},
     {"id"}},
    {"item", itemRow, Type::Ints,
     {Type::Int},
     {"index"}},
    {"pack", pack, Type::Ints,
     {},
     {}},
    {"pack_give", packGive, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"index", "units", "stolen"}},
    {"pack_drop", packDrop, Type::Int,
     {Type::Int, Type::Int},
     {"index", "units"}},
    {"pack_wear", packWear, Type::Int,
     {Type::Int},
     {"index"}},
    {"pack_bare", packBare, Type::Int,
     {Type::Int},
     {"slot"}},
    {"pack_use", packUse, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"index", "hp", "hp_max"}},
    {"pack_load", packLoad, Type::Ints,
     {},
     {}},
    {"purse", purse, Type::Int,
     {Type::Int},
     {"delta"}},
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
    {"skills_load", skillsLoad, Type::Int,
     {Type::Bytes},
     {"content_dir"}},
    {"skills_start", skillsStart, Type::Int,
     {Type::Bytes, Type::Bytes, Type::Bytes, Type::Bytes},
     {"content_dir", "companion", "calling", "homeland"}},
    {"skill", skillRow, Type::Ints,
     {Type::Bytes},
     {"id"}},
    {"skill_use", skillUse, Type::Ints,
     {Type::Bytes, Type::Int},
     {"id", "effort"}},
    {"skills_add", skillsAdd, Type::Int,
     {Type::Bytes, Type::Int},
     {"id", "delta"}},
    {"skills_keep", skillsKeep, Type::Ints,
     {},
     {}},
    {"skills_take", skillsTake, Type::Int,
     {Type::Bytes},
     {"image"}},
    {"standings_load", standingsLoad, Type::Int, {Type::Bytes}, {"content_dir"}},
    {"standings_seed", standingsSeed, Type::Int, {Type::Bytes, Type::Bytes}, {"content_dir", "homeland"}},
    {"standing_seed", standingSeedRow, Type::Int, {Type::Bytes, Type::Int}, {"faction", "standing"}},
    {"standing", standingRow, Type::Ints, {Type::Bytes}, {"faction"}},
    {"standing_unlocked", standingUnlocked, Type::Int, {Type::Bytes, Type::Bytes}, {"faction", "token"}},
    {"standing_deed", standingDeed, Type::Int, {Type::Bytes, Type::Int}, {"faction", "deed"}},
    {"standing_add", standingAdd, Type::Int, {Type::Bytes, Type::Int}, {"faction", "delta"}},
    {"standing_join", standingJoin, Type::Int, {Type::Bytes}, {"faction"}},
    {"standing_advance", standingAdvance, Type::Int, {Type::Bytes}, {"faction"}},
    {"standing_price", standingPrice, Type::Int, {Type::Bytes}, {"faction"}},
    {"faction_for_job", factionForJob, Type::Int, {Type::Bytes}, {"family"}},
    {"standings_keep", standingsKeep, Type::Ints, {}, {}},
    {"standings_take", standingsTake, Type::Int, {Type::Bytes}, {"image"}},
    {"shops_load", shopsLoad, Type::Int,
     {Type::Bytes},
     {"json"}},
    {"shops_add", shopsAdd, Type::Int,
     {Type::Bytes},
     {"json"}},
    {"shop_find", shopFind, Type::Int,
     {Type::Bytes},
     {"id"}},
    {"shop_keeper", shopKeeper, Type::Int,
     {Type::Bytes},
     {"notable"}},
    {"shelf", shelf, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"counter", "attitude", "haggle", "keeper_haggle", "guild_percent"}},
    {"pawn", pawn, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"counter", "attitude", "haggle", "keeper_haggle", "guild_percent", "heat"}},
    {"buy", buy, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"counter", "item", "price"}},
    {"sell", sell, Type::Ints,
     {Type::Int, Type::Int, Type::Int},
     {"counter", "item", "price"}},
    {"haggle", haggle, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int, Type::Int},
     {"buying", "worth", "most", "attitude", "haggle", "keeper_haggle", "guild_percent", "slider"}},
    {"restock", restock, Type::Int,
     {Type::Int, Type::Int},
     {"day", "supply"}},
    {"pack_keep", packKeep, Type::Ints,
     {},
     {}},
    {"pack_take", packTake, Type::Int,
     {Type::Bytes},
     {"image"}},
    {"shelves_keep", shelvesKeep, Type::Ints,
     {},
     {}},
    {"shelves_take", shelvesTake, Type::Int,
     {Type::Bytes},
     {"image"}},
    {"link_rules", linkRules, Type::Ints, {Type::Int}, {"level"}},
    {"cast_link", castLink, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"index", "level", "roll", "meter_fine"}},
    {"dial_rules", dialRules, Type::Ints, {}, {}},
    {"dial_label", dialLabel, Type::Ints, {Type::Int}, {"dial"}},
    {"dial_scale", dialScale, Type::Int,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"kind", "amount", "dial", "hard"}},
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
    {"street_load", streetLoad, Type::Int, {Type::Bytes}, {"json"}},
    {"street_join", streetJoin, Type::Int, {Type::Bytes, Type::Bytes, Type::Int, Type::Bytes},
     {"key", "job", "coin", "who"}},
    {"street_hours", streetHours, Type::Ints, {Type::Int, Type::Int}, {"from", "hours"}},
    {"street_body", streetBody, Type::Ints, {Type::Bytes}, {"key"}},
    {"street_house", streetHouse, Type::Ints, {Type::Int}, {"i"}},
    {"street_take", streetTake, Type::Int, {Type::Bytes, Type::Int}, {"key", "coin"}},
    {"street_pay", streetPay, Type::Int, {Type::Bytes, Type::Int}, {"key", "coin"}},
    {"street_ledger", streetLedger, Type::Ints, {}, {}},
    {"street_keep", streetKeep, Type::Ints, {}, {}},
    {"street_restore", streetRestore, Type::Int, {Type::Bytes}, {"image"}},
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
