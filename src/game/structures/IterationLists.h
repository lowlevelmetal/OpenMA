#pragma once

// The three marker groups of the level tree (unit G20, local/re/maps/subobj.md
// 8 and gameobj.md 4): plain MoeEntity groups, 0x74 bytes each, that override
// nothing but their names. The World's reshaping after a level loads
// (World::NoIterationFilter, MA 0x000c6f70) does not descend into any of them,
// and moves the static entities into the "No Iteration list" MANoIteration it
// makes under the root, whose children the Update pass never visits.
//
//   MANoIteration    MoeClassInfo 0x0034c6b4, vtables 0x003025f0 /
//                    0x003025e4 at +0x20 / 0x003025dc at +0x24
//   MAModifierHolder MoeClassInfo 0x0034c6dc, vtables 0x00302680 /
//                    0x00302674 / 0x0030266c
//   MASeldomIterate  MoeClassInfo 0x0034c704, vtables 0x003026f8 /
//                    0x003026ec / 0x003026e4
//
// Their other slots are the bodies MoeEntity's other subclasses share, with
// MoeEntity's behaviour: slot 2 MA 0x00070e90 (Validate), 3 MA 0x00070d30
// (true), 7 MA 0x00127c00 (no-op), 9 MA 0x00070d10 (ResolveSetMembers), 10
// MA 0x00070d20 (no-op), 11 MA 0x001433e0 (true), 14 MA 0x0006e430
// (CopyFrom); both property slots MA 0x00070d30 (true); the receiver's slot 0
// MA 0x00216570 (MoeEntity's HandleMessage, then the message's type read
// again and dropped: unit E16's MoeSubObject body) and slot 1 MA 0x0006dcc0.
// Slots 16-18 (MA 0x00116df0, 0x00070d60, 0x00070d70) are the editor's.

#include "engine/moe/MoeEntity.h"

#include <memory>

namespace ma::game {

class MANoIteration : public engine::MoeEntity {
public:
    // MA 0x00116c70 MANoIteration::MANoIteration: MoeEntity's, then +0x35
    // cleared (the Update pass skips the children).
    MANoIteration();
    // MA 0x00116cc0 MANoIteration::Create (0x74 bytes from the "Moe\MoeEntity"
    // heap in the original; the port uses the C++ allocator, as unit E15's
    // classes do).
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00116ca0 (the scalar deleting destructor), MA
    // 0x00116c40 MANoIteration::~MANoIteration.
    ~MANoIteration() override;
    // slot 4 (+0x10) MA 0x00116c60: "No Iteration List".
    const char* typeName() const override;
    // slot 20 (+0x50) MA 0x00116c30 MANoIteration::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
};

class MAModifierHolder : public engine::MoeEntity {
public:
    // MA 0x00116da0 MAModifierHolder::MAModifierHolder: MoeEntity's.
    MAModifierHolder();
    // MA 0x00116e10 MAModifierHolder::Create (0x74 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00116ee0 (the scalar deleting destructor), MA
    // 0x00116dc0 (the destructor).
    ~MAModifierHolder() override;
    // slot 4 (+0x10) MA 0x00116de0: "MAModifierHolder".
    const char* typeName() const override;
    // slot 20 (+0x50) MA 0x00116d90 MAModifierHolder::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
};

class MASeldomIterate : public engine::MoeEntity {
public:
    // MA 0x00116f10 MASeldomIterate::MASeldomIterate: MoeEntity's.
    MASeldomIterate();
    // MA 0x00116f60 MASeldomIterate::Create (0x74 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00117030 (the scalar deleting destructor), MA
    // 0x00116f30 (the destructor).
    ~MASeldomIterate() override;
    // slot 4 (+0x10) MA 0x00116f50: "Seldom Iterate List".
    const char* typeName() const override;
    // slot 20 (+0x50) MA 0x00116f00 MASeldomIterate::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
};

} // namespace ma::game
