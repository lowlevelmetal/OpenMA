#pragma once

// MAModSubObjRotRecoil (MoeClassInfo 0x0034d08c, 0x118 bytes, vtables
// 0x00309b88 with 30 slots, 0x00309b80 at +0x20, 0x00309b78 at +0x24 and
// the node listener 0x00309b70 at +0xc4; local/re/maps/subobj.md 5.7): a
// barrel's recoil as a rotation (4233 instances in the retail .mtb files:
// the 'Mechs' arms and guns). When its corporal fires one of its barrels
// (MACorporal +0x108 bit 1 and the barrel's bit in BarrelBits), the angles
// snap to SnapTo (degrees), at once or easing at SnapSpeed2 per second, then
// ease back to the rest angles at SnapSpeed per second (or at once). The
// enabled axes of the node take the angles as radians.
//
// The rest angles are read from the node in radians at Reset and the
// current angles start there, while SnapTo is in degrees and ApplyAngles
// converts the current angles from degrees: the original mixes the units,
// which only shows for a node at rest away from zero (the data's recoiling
// nodes rest at zero).

#include "core/Vector.h"
#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjRotRecoil : public MAModSubObject {
public:
    // MA 0x00151e90 MAModSubObjRotRecoil::MAModSubObjRotRecoil:
    // MAModSubObject's; SnapTo and the rest 0, all axes enabled, both speeds
    // 4, SnapInstant2 set, no barrels, neither triggered nor recoiling.
    MAModSubObjRotRecoil();
    // MA 0x00152920 MAModSubObjRotRecoil::Create (0x118 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00151f30 (scalar deleting), MA 0x00151a90 (the destructor);
    // the listener's slot 0 MA 0x00151e80.
    ~MAModSubObjRotRecoil() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (the inherited
    // Validate). slot 3: MA 0x00120790 (true, as inherited).
    // slot 4 (+0x10) MA 0x00151b20 (unnamed): "SubObject Recoil Rotation".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00152ca0 MAModSubObjRotRecoil::Tick: the parent's
    // tick (MA 0x00122570); then a triggered modifier snaps out (SnapOut);
    // otherwise, while ShouldRun says no and the angles are out, they return:
    // with SnapInstant1 to the rest at once, else easing at SnapSpeed until
    // within 5 degrees of the rest (MA 0x00037c20 the length) or past it
    // (MA 0x00151d60 against -SnapTo); then ApplyAngles.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00151ac0 MAModSubObjRotRecoil::Reset: see
    // resetAngles. (MAModSubObjRotSnap's slot 9 is the same function.)
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 11: MA 0x00011690 (true, as inherited).
    // slot 14 (+0x38) MA 0x00151dd0 MAModSubObjRotRecoil::CopyFrom: unless
    // keepIdentity, SnapTo, both speeds, both instants, BarrelBits and the
    // three axis switches; then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slots 16-18: the editor's (MA 0x00151f50 DeclareAttributes, 0x001525d0
    // SetAttribute, 0x00152790 GetAttribute), not ported.
    // slot 20 (+0x50) MA 0x00151a80 MAModSubObjRotRecoil::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00151d50 (unnamed): "Recoil Rot - Node".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50 (the default help text, inherited).
    // slot 23 (+0x5c) MA 0x00151db0 MAModSubObjRotRecoil::Update: in the time
    // window the modifier is triggered. True either way (the window's
    // answer is not returned).
    bool isActiveNow() override;
    // slot 24 (+0x60) MA 0x00151cf0 MAModSubObjRotRecoil::ShouldRun: for an
    // MACorporal target, whether it fired this frame (+0x108 bit 1) with a
    // barrel whose bit (+0x10c, the barrel index) BarrelBits has; for any
    // other target (or none), MAModSubObject's gate.
    bool shouldRun() override;

    // +0x20 slot 0: MA 0x00152ea0 MAModSubObjRotRecoil::SaveProperties
    // (SnapTo vec3; SnapSpeed, SnapSpeed2 floats; BarrelBits uint32;
    // SnapInstant1, SnapInstant2, EnableX, EnableY, EnableZ bools), then the
    // parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00153450 MAModSubObjRotRecoil::LoadProperties:
    // SnapTo, SnapSpeed, SnapSpeed2, SnapInstant1, SnapInstant2, EnableX,
    // EnableY, EnableZ, BarrelBits; then the parent's.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slot 0: MA 0x00120940 (the message's type read, nothing done).

    // MA 0x00151ac0 MAModSubObjRotRecoil::Reset, for any sub-object modifier
    // with this layout (MAModSubObjRotSnap's slot 9 is the same function, unit
    // G23): MAModSubObject's Reset; then, with a bound node, `rest` takes the
    // Euler angles of the node's rotation (MA 0x001f5750, on the node's own
    // transform) and `current` copies them. Answers false only when the
    // parent's Reset does.
    static bool resetAngles(MAModSubObject& modifier, Vec3& rest, Vec3& current);
    // MA 0x001529d0 MAModSubObjRotRecoil::ApplyAngles: with a bound node, the
    // Euler angles of a copy of its rotation, each enabled axis replaced by
    // the current angle times 0.0174532924f (degrees to radians), set as the
    // node's rotation (slot 13). False without a node.
    bool applyAngles();
    // MA 0x00152b10 MAModSubObjRotRecoil::SnapOut: with SnapInstant2 the
    // angles are SnapTo at once; otherwise they ease towards it at SnapSpeed2
    // and are there within 5 degrees or once past it (MA 0x00151d60 against
    // SnapTo); there, the modifier recoils and is no longer triggered. Then
    // ApplyAngles. True.
    bool snapOut();

    const Vec3& snapTo() const { return m_snapTo; }
    const Vec3& rest() const { return m_rest; }
    const Vec3& current() const { return m_current; }
    bool enableX() const { return m_enableX; }
    bool enableY() const { return m_enableY; }
    bool enableZ() const { return m_enableZ; }
    float snapSpeed() const { return m_snapSpeed; }
    float snapSpeed2() const { return m_snapSpeed2; }
    bool snapInstant1() const { return m_snapInstant1; }
    bool snapInstant2() const { return m_snapInstant2; }
    bool triggered() const { return m_triggered; }
    bool recoiling() const { return m_recoiling; }
    std::uint32_t barrelBits() const { return m_barrelBits; }

    // The degrees-to-radians factor of ApplyAngles (0x3c8efa35 at 0x2ea128).
    static constexpr float kDegToRad = 0x1.1df46ap-6f;

protected:
    Vec3 m_snapTo{};                // +0xe0 SnapTo (degrees)
    Vec3 m_rest{};                  // +0xec the node's Euler angles at Reset (radians)
    Vec3 m_current{};               // +0xf8 (not set by the constructor; Reset sets it)
    bool m_enableX = true;          // +0x104 EnableX
    bool m_enableY = true;          // +0x105 EnableY
    bool m_enableZ = true;          // +0x106 EnableZ
    float m_snapSpeed = 4.0f;       // +0x108 SnapSpeed (the return, per second)
    float m_snapSpeed2 = 4.0f;      // +0x10c SnapSpeed2 (the snap out)
    bool m_snapInstant1 = false;    // +0x110 SnapInstant1 (the return at once)
    bool m_snapInstant2 = true;     // +0x111 SnapInstant2 (the snap out at once)
    bool m_triggered = false;       // +0x112
    bool m_recoiling = false;       // +0x113
    std::uint32_t m_barrelBits = 0; // +0x114 BarrelBits
};

} // namespace ma::game
