#pragma once

// The root of mgCore's RuntimeClass family (objects map 2.1, vtables map 6.1):
// every class registered with MA 0x0001d670 RuntimeClass::Register (the
// SerializeObj / DBNode database objects, the GoGui dispatches and
// components, the Chatter objects, the debug menu) derives from it. The
// original's RuntimeObj has no vtable of its own (no class registers it);
// the four slots below are those every RT class starts with.
//
// A class's descriptor (RuntimeClass: name, parent name, factory, id, parent
// id) is the moe module's class table entry; its id is the engine CRC-32 of
// its name. Type tests go through the registry by id, as in the original,
// never through C++ RTTI.

#include "moe/ClassTables.h"

#include <cstdint>
#include <string_view>

namespace ma::engine {

class RuntimeObj {
public:
    RuntimeObj() = default;
    RuntimeObj(const RuntimeObj&) = delete;
    RuntimeObj& operator=(const RuntimeObj&) = delete;

    // slot 0: GetRuntimeClass (per class: `mov eax, descriptor; ret`).
    virtual const moe::ClassInfo& runtimeClass() const = 0;
    // slot 1 (+0x04) MA 0x001167a0: GetRuntimeClass()->name. One body shared
    // by all 101 RT classes.
    virtual std::string_view className() const { return runtimeClass().name; }
    // slot 2 (+0x08) MA 0x0001d0a0: GetRuntimeClass()->id. Shared likewise.
    virtual std::uint32_t classId() const { return runtimeClass().id; }
    // slot 3 (+0x0c): the scalar deleting destructor.
    virtual ~RuntimeObj() = default;

    // MA 0x0001d060 RuntimeObj::IsKindOf: whether the object's class is
    // `baseId` or derives from it (false for 0), through the class registry.
    bool isKindOf(std::uint32_t baseId) const;
};

// The RuntimeClass descriptor of a registered class, by name (the moe class
// table; the class must be registered).
const moe::ClassInfo& runtimeClassNamed(std::string_view name);

} // namespace ma::engine
