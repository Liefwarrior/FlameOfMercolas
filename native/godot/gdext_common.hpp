#pragma once

// What every file of the glue shares: Godot's side of it (the calls Godot
// hands over, its value types held as the bytes they are, the marshalling),
// the Sim a GranadadSim owns, and how a file puts its methods on the class.
//
// The glue is one class, GranadadSim, cut up by what the sim gets asked: the
// map, the fight, the cast, who can see who, the ring, the counter, locks,
// skills, the guilds, the street's purses, the crimes. Each is its own
// gdext_<what>.cpp, and each hands its methods over with addMethods() as the
// library loads. So a new one is a new file and one line in CMakeLists.txt
// (the granadad-godot target), and nothing in here or in any other file moves.
//
// State a file needs that the Sim doesn't carry goes in a Part of its own
// (s.part<Mine>(), made the first time it's asked for), so that doesn't mean
// touching the Sim either. What more than one file reads -- the map, the
// sheet, the pack, the crime ledger -- stays on the Sim.
//
// Only ints and packed arrays cross: those are the types this knows how to
// carry. A method takes ints, packed byte arrays (bytes, or text as bytes)
// and returns an int or a packed int32 array.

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

namespace granadad::gdext {

// What step_band answers for "can't". SimMap.NONE on the script side.
inline constexpr std::int64_t kNone = -9999;
// One square of VOID all round and one level under: the baked map sits inside
// the world the way a loaded one sits inside its border ring.
inline constexpr std::int32_t kPad = 1;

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

inline Api api;
inline GDExtensionClassLibraryPtr library = nullptr;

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

inline StringName nameOf(const char* latin1) {
    StringName n{};
    api.stringName(&n, latin1, 1);
    return n;
}

struct Names {
    StringName klass, parent, object, notification, none;
    StringName size, resize;
    GdString empty;
};
inline Names names;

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
inline Marshal marshal;

inline void complain(const char* what) {
    if (api.printError != nullptr) {
        api.printError(what, "granadad_sim", __FILE__, __LINE__, 0);
    }
}

// --- the sim's side ---------------------------------------------------------

// Something a file keeps on a Sim that no other file reads. Each kind gets a
// slot of its own the first time it's asked for; the Sim owns it and it goes
// when the Sim does. Not kept and not hashed unless the file says so.
struct Part {
    virtual ~Part() = default;
};

inline std::size_t newPartSlot() {
    static std::size_t next = 0;
    return next++;
}

template <typename P>
std::size_t partSlot() {
    static const std::size_t slot = newPartSlot();
    return slot;
}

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
    // What you've done and what the Watch has heard of it, under your own
    // name (crime.hpp): the six acts' tallies, the heat, the paper, the loot,
    // the sack, and everything the bench writes on it. One ledger for every
    // file that asks about it -- the crimes, the Watch, the court.
    sim::CrimeLedger crimes;
    // What a file keeps that nothing else here does. See Part.
    std::vector<std::unique_ptr<Part>> parts;

    template <typename P>
    P& part() {
        const std::size_t at = partSlot<P>();
        if (parts.size() <= at) {
            parts.resize(at + 1);
        }
        if (parts[at] == nullptr) {
            parts[at] = std::make_unique<P>();
        }
        return static_cast<P&>(*parts[at]);
    }

    [[nodiscard]] bool inside(std::int64_t x, std::int64_t y, std::int64_t z) const noexcept {
        return tiles != nullptr && x >= 0 && y >= 0 && z >= 0 && x < sizeX && y < sizeY &&
               z < sizeZ;
    }
};

enum class Type : std::uint8_t { Int, Bytes, Ints };

inline std::int64_t intArg(const GDExtensionConstTypePtr* args, int i) {
    return *static_cast<const std::int64_t*>(args[i]);
}

inline void intRet(GDExtensionTypePtr ret, std::int64_t value) {
    *static_cast<std::int64_t*>(ret) = value;
}

inline void intsRet(GDExtensionTypePtr ret, std::initializer_list<std::int64_t> values) {
    std::int64_t length = static_cast<std::int64_t>(values.size());
    std::int64_t unused = 0;
    const GDExtensionConstTypePtr want[1] = {&length};
    marshal.intsResize(ret, want, &unused, 1);
    std::int32_t* out = api.intsAt(ret, 0);
    for (const std::int64_t v : values) {
        *out++ = static_cast<std::int32_t>(v);
    }
}

inline void intsRet(GDExtensionTypePtr ret, const std::vector<std::int64_t>& values) {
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

inline std::int32_t smallArg(const GDExtensionConstTypePtr* args, int i) {
    return static_cast<std::int32_t>(
        std::clamp<std::int64_t>(intArg(args, i), -1000000, 1000000));
}

inline void intsOut(GDExtensionTypePtr ret, const std::vector<std::int64_t>& values) {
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
inline std::string_view textArg(const GDExtensionConstTypePtr* args, int i) {
    std::int64_t count = 0;
    marshal.bytesSize(const_cast<GDExtensionTypePtr>(args[i]), nullptr, &count, 0);
    if (count <= 0) {
        return {};
    }
    return {reinterpret_cast<const char*>(api.bytesAt(args[i], 0)),
            static_cast<std::size_t>(count)};
}

// The pool as the fight and the tunings both answer it: [points, max, winded,
// term_q8].
inline void windRet(const Sim& s, GDExtensionTypePtr ret) {
    intsRet(ret, {s.wind.currentPoints(), s.wind.maxPoints(), s.wind.winded() ? 1 : 0,
                  s.wind.termQ8()});
}

// --- the methods ------------------------------------------------------------

struct Method {
    const char* name;
    void (*call)(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr);
    Type returns;
    std::vector<Type> takes;
    std::vector<const char*> called;
};

// Every method any file has handed over, in the order they came. Filled while
// the library loads, before Godot asks for any of it, and never after.
inline std::vector<Method>& methods() {
    static std::vector<Method> all;
    return all;
}

// A file's methods onto the class. Called once from each gdext_*.cpp, at
// namespace scope, so it runs when the library is loaded:
//
//     [[maybe_unused]] const bool added = addMethods({
//         {"crime_note", crimeNote, Type::Ints, {Type::Int, Type::Int}, {"act", "witnessed"}},
//     });
//
// A name that's already been handed over is refused at registration, loudly.
inline bool addMethods(std::initializer_list<Method> some) {
    for (const Method& m : some) {
        methods().push_back(m);
    }
    return true;
}

}  // namespace granadad::gdext
