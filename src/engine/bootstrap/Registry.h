#pragma once

// The registration the original does in its static initialisers, made
// explicit (local/re/port/PLAN.md 4.9; numerics map sections 9.1, 9.2, 10.5).
//
// The registry holds:
//   * the 101 RuntimeClass and 145 MoeClassInfo classes, in the order the
//     original registers them (the slot order of StaticInitTable.h). Class
//     ids are hashes of the names, so the order changes no lookup; it is the
//     order of the original's class lists, which push each class at the
//     front: walking a list gives the classes newest first (newestFirst());
//   * each class's factory, attached by the unit that ports the class;
//   * the static initialisers of process-lifetime objects whose construction
//     matters (the App, the random streams, the NAL singletons, ...), each
//     in its slot, run in slot order.
//
// The units of the port fill it: each has a registration function, named in
// a <UnitId>.regunit file next to its sources, that the build calls from
// game::registerAll (src/game/bootstrap/RegisterAll.h). A unit's function
// attaches its factories,
//
//     registry.setFactory(classId("MAMech"), &MAMech::create);
//
// and adds the static initialisers its own objects have in the original,
//
//     registry.addStaticInitialiser(3, 0x00234170, "App", &constructApp);
//
// The slot and the stub address are those of StaticInitTable.h, which
// addStaticInitialiser checks.

#include "engine/bootstrap/StaticInitTable.h"
#include "moe/ClassTables.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <ranges>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::engine {

class MoeEntity;  // the root of the Moe entity classes (MoeClassInfo family)
class RuntimeObj; // the root of the mgCore RuntimeClass family

// A class's create function: the original's descriptor field (RuntimeClass
// +0x08, MoeClassInfo +0x20) that allocates and constructs one object. A
// class's factory returns its own object as the family's root type.
using MoeFactory = std::unique_ptr<MoeEntity> (*)();
using RuntimeFactory = std::unique_ptr<RuntimeObj> (*)();
// A static initialiser: constructs (or constructs again) one slot's objects.
using StaticInitialiserFn = void (*)();

// The engine's class id of a name: MA 0x0001d110 HashName and MA 0x0006f450
// MoeHash::HashName, the CRC-32 of the name (core/Crc32.h).
std::uint32_t classId(std::string_view name);

struct RegisteredClass {
    const StaticInitSlot* slot; // where the original registers it
    const moe::ClassInfo* info; // name, parent, id, parent id, size, the original's factory address
};

struct StaticInitialiser {
    int slot;
    std::uint32_t stub;
    std::string_view what;
    StaticInitialiserFn construct;
};

class Registry {
public:
    // Every class registered, in slot order; no factories and no static
    // initialisers yet.
    Registry();

    // Back to the state of a new Registry.
    void reset();

    // A family's classes in registration (slot) order.
    std::span<const RegisteredClass> classes(moe::ClassFamily family) const {
        return m_classes[static_cast<std::size_t>(family)];
    }
    // The order the original's list heads (RuntimeClass 0x356640, MoeClassInfo
    // 0x368620) give: the last registered first.
    auto newestFirst(moe::ClassFamily family) const { return classes(family) | std::views::reverse; }
    const RegisteredClass* find(moe::ClassFamily family, std::uint32_t classId) const;

    // Attaches a class's factory. False (and an error logged) when the id is
    // not a registered class of the factory's family, or when the class
    // already has another factory.
    bool setFactory(std::uint32_t classId, MoeFactory factory);
    bool setFactory(std::uint32_t classId, RuntimeFactory factory);
    // The class's factory; null when the class is not registered or not
    // ported yet.
    MoeFactory moeFactory(std::uint32_t classId) const;
    RuntimeFactory runtimeFactory(std::uint32_t classId) const;
    // OpenMA, for tests: replaces a class's factory (null detaches it).
    // False when the id is not a registered class of that family.
    bool replaceFactory(std::uint32_t classId, RuntimeFactory factory);
    bool replaceFactory(std::uint32_t classId, MoeFactory factory);

    // Adds the static initialiser of one slot. False (and an error logged)
    // when the slot is not a constructor, data or atexit slot of the table,
    // when `stub` is not its stub, or when the slot has one already.
    bool addStaticInitialiser(int slot, std::uint32_t stub, std::string_view what,
                              StaticInitialiserFn construct);
    // The static initialisers added, in slot order.
    std::span<const StaticInitialiser> staticInitialisers() const { return m_initialisers; }
    // Runs them in slot order, as MA 0x0001b6be _cinit runs the table.
    void runStaticInitialisers() const;

private:
    std::size_t indexOf(moe::ClassFamily family, std::uint32_t classId) const;

    std::vector<RegisteredClass> m_classes[2];
    std::unordered_map<std::uint32_t, std::size_t> m_index[2];
    std::vector<MoeFactory> m_moeFactories;
    std::vector<RuntimeFactory> m_runtimeFactories;
    std::vector<StaticInitialiser> m_initialisers;
};

// The process's registry, which game::registerAll fills.
Registry& registry();

} // namespace ma::engine
