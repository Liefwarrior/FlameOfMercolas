// The sim, loadable in Godot.
//
// One class, GranadadSim: a RefCounted that owns a Sim (gdext_common.hpp) and
// answers what the scripts ask of it. What it's asked is cut up by what it's
// about, one file each -- gdext_map.cpp (the map and the path finder),
// gdext_fight.cpp, gdext_cast.cpp, gdext_sight.cpp, gdext_ring.cpp,
// gdext_trade.cpp, gdext_lock.cpp, gdext_skills.cpp, gdext_standing.cpp,
// gdext_street.cpp, gdext_crime.cpp -- and every one of them hands its own
// methods over as the library loads. This file is what's left: the class, the
// way a call gets from Godot to a method and back, abi(), and the entry Godot
// looks for.
//
// Written straight against Godot's C interface (gdextension_interface.h, which
// `godot --dump-gdextension-interface` writes out), with no binding library in
// between. That's why the marshalling is by hand and why every method takes
// and returns only ints and packed arrays: those are the types the glue knows
// how to carry across. The three method hashes below come from the same
// Godot's `--dump-extension-api`.
//
// Built by godot/tools/build_sim.ps1. Off by default in CMake.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

// Bumped when a method's meaning changes, so the scripts can tell an old DLL.
// godot/game/sim_bridge.gd's ABI is the other half of it.
constexpr std::int64_t kAbi = 22;

// abi() -> this file's kAbi
void abi(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, kAbi);
}

[[maybe_unused]] const bool added = addMethods({
    {"abi", abi, Type::Int, {}, {}},
});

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

    // Every file's methods, as they handed them over. A name handed over twice
    // is two files fighting over one method: the first keeps it and it's said.
    std::vector<std::string_view> seen;
    for (const Method& m : methods()) {
        if (std::find(seen.begin(), seen.end(), std::string_view(m.name)) != seen.end()) {
            complain((std::string("two files hand over a method called ") + m.name).c_str());
            continue;
        }
        seen.emplace_back(m.name);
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
}  // namespace granadad::gdext

using namespace granadad::gdext;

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
