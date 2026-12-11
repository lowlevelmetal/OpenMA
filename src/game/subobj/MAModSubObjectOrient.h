#pragma once

// MAModSubObjectOrient (MoeClassInfo 0x0034d2dc, 0xf8 bytes, vtables
// 0x0030c3a0 with 30 slots, 0x0030c398 at +0x20, 0x0030c390 at +0x24 and the
// node listener 0x0030c388 at +0xc4; local/re/maps/subobj.md 5.7): holds
// chosen Euler angles of its bound node at fixed values (degrees) while its
// time window is open. No shipped tree uses it.
//
// The editor slots 16-18 (MA 0x00162530 DeclareAttributes, 0x00162710
// SetAttribute, 0x00162810 GetAttribute) are not ported.

#include "core/Vector.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjectOrient : public MAModSubObject {
public:
    // MA 0x001626a0 MAModSubObjectOrient::MAModSubObjectOrient:
    // MAModSubObject's; the angles 0, no axis set.
    MAModSubObjectOrient();
    // MA 0x001629f0 MAModSubObjectOrient::Create (0xf8 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x001626f0 (scalar deleting), MA 0x001624f0 (the destructor:
    // MAModSubObject's); the listener's slot 0 MA 0x00162690.
    ~MAModSubObjectOrient() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x00162520 (unnamed): "SubObject Orientation".
    const char* typeName() const override;
    // slot 9: MA 0x00143510 MAModSubObject::ResetShared (the parent's
    // Reset, inherited). slot 10: MA 0x001440e0 (inherited).
    // slot 14 (+0x38) MA 0x00162620 (unnamed): the angles and the three axis
    // flags (whatever keepIdentity says), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001624e0 MAModSubObjectOrient::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00162610 (unnamed): "Orient - Node".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50 (inherited).
    // slot 23 (+0x5c) MA 0x001628e0 MAModSubObjectOrient::Update: when the
    // time window is open (MA 0x00122590) and a node is bound: a copy of the
    // node's rotation gives its Euler angles; each axis whose flag is set
    // (SetX yaw, SetY pitch, SetZ roll) becomes its angle times 0.017453292
    // (rounded to float); the copy gets the angles and becomes the node's
    // rotation. True.
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x00162aa0 MAModSubObjectOrient::SaveProperties
    // (Orientation vec3 in degrees; SetX, SetY, SetZ int32), then the
    // parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00162d60 MAModSubObjectOrient::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    const Vec3& orientation() const { return m_orientation; }
    std::int32_t setX() const { return m_setX; }
    std::int32_t setY() const { return m_setY; }
    std::int32_t setZ() const { return m_setZ; }

protected:
    Vec3 m_orientation;      // +0xe0 (yaw, pitch, roll in degrees)
    std::int32_t m_setX = 0; // +0xec (yaw)
    std::int32_t m_setY = 0; // +0xf0 (pitch)
    std::int32_t m_setZ = 0; // +0xf4 (roll)
};

} // namespace ma::game
