#pragma once

// The debug options menu's classes (RuntimeClass registry; vtables map 6):
// DebugOptMenu (parent RuntimeObj, vtable 0x002e7ff4 with 0x002e7ff0 at +0x4,
// 0x94 bytes, descriptor 0x0033cea0) and DebugOptOption (parent DebugOptMenu,
// vtable 0x002e8004 with 0x002e8000 at +0x4, 0x98 bytes, descriptor
// 0x0033ceb8). Both are registered (static initialiser slots 1 and 2) and
// can be made by class id, but nothing in the retail executable or its data
// makes one: their factories set three words and the vtables, and their
// slots are the three every RuntimeClass has. The development menu that
// used them was compiled out.
//
// The sub-object at +0x4 (vtable 0x002e7fec, Class_2e7fec) holds only the
// deleting destructor (the RuntimeClass family's destructor interface,
// vtables map 6.1): C++'s destructor here.

#include "engine/core/RuntimeObj.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class DebugOptMenu : public engine::RuntimeObj {
public:
    DebugOptMenu() = default;
    // +0x4 slot 0: MA 0x00011170 (deleting, through this - 4), MA 0x000111a0
    // (the base vtable 0x002e7fec back) and MA 0x000110d0 (Class_2e7fec's
    // deleting destructor).
    ~DebugOptMenu() override = default;

    // MA 0x000110f0 DebugOptMenu::Create (the class's factory): 0x94 bytes,
    // +0x8, +0xc and +0x10 zero.
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00351284).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000110b0 DebugOptMenu::GetRuntimeClass (descriptor 0x33cea0);
    // slots 1 and 2 are RuntimeObj's (MA 0x001167a0, 0x0001d0a0).
    const moe::ClassInfo& runtimeClass() const override;

    std::uint32_t word8() const { return m_word8; }
    std::uint32_t wordC() const { return m_wordC; }
    std::uint32_t word10() const { return m_word10; }

private:
    std::uint32_t m_word8 = 0;  // +0x08
    std::uint32_t m_wordC = 0;  // +0x0c
    std::uint32_t m_word10 = 0; // +0x10
    // +0x14..+0x94: not initialised by the factory; nothing reads them.
};

class DebugOptOption : public DebugOptMenu {
public:
    DebugOptOption() = default;
    ~DebugOptOption() override = default;

    // MA 0x00011130 DebugOptOption::Create: 0x98 bytes, as DebugOptMenu's.
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00351280).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000110c0 DebugOptOption::GetRuntimeClass (descriptor 0x33ceb8)
    const moe::ClassInfo& runtimeClass() const override;
};

} // namespace ma::game
