#pragma once

// MADummyObj (MoeClassInfo 0x0034d954, 0xa4 bytes, primary vtable 0x003103d0
// with 26 slots, property interface 0x003103c8, message receiver 0x003103c0;
// unit G04): an MAEntity with a position, "ObjPosition". It is the base of
// MAPlayer, MAWaypoint, MAPointLight, MASpotLight and MACrateGenerator.
//
// Its vtable fills several slots with bodies the plan gives other units,
// all equivalent to what it inherits here: slot 2 MA 0x00133f70 (G18, a
// forward to MAEntity's Validate), 3 MA 0x0012db10 (E15, true), 7 MA
// 0x00124720 (G13, the no-op then slot 21, as MAEntity::Update), 9 MA
// 0x00122280 (G27, MAEntity::Activate), 10 MA 0x00124670 (G13, no-op), the
// receiver's slot 0 MA 0x00126890 (G13, MoeEntity's HandleMessage). Slots 24
// and 25 (MA 0x000d3cb0, 0x000d3cc0, given to unit G03) are introduced here
// and written inline. Slots 16-18 (MA 0x0017c150, 0x0017c2b0, 0x0017c370)
// are the editor's.

#include "core/Math.h"
#include "game/entity/MAEntity.h"

#include <memory>

namespace ma::game {

class MADummyObj : public MAEntity {
public:
    // MA 0x0017c240 MADummyObj::MADummyObj: position zero, flag 0x100
    // cleared and 0x400 set, +0x80 = 1.
    MADummyObj();
    // MA 0x0017c3f0 MADummyObj::Create (0xa4 bytes).
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0017c290 MADummyObj::ScalarDeletingDtor, 0x0017c130
    // (the destructor: the vtables reset, then MAEntity's; the plan gives the
    // body to unit G27).
    ~MADummyObj() override;
    // slot 4 (+0x10) MA 0x0017c1e0: "Dummy Object".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0017c1f0 MADummyObj::CopyFrom: the position unless
    // keepIdentity, then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0017c120 MADummyObj::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 24 (+0x60) MA 0x000d3cb0: the position (+0x98).
    virtual Vec3& position() { return m_position; }
    // slot 25 (+0x64) MA 0x000d3cc0: sets the position.
    virtual void setPosition(const Vec3& position) { m_position = position; }

    // --- property interface (+0x20, vtable 0x003103c8) -----------------------
    // slot 0 MA 0x0017c4a0 MADummyObj::SaveProperties: ObjPosition, then
    // MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0017c580 MADummyObj::LoadProperties: ObjPosition (the
    // current position by default) through slot 25, then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

protected:
    Vec3 m_position; // +0x98 ObjPosition
};

} // namespace ma::game
