#pragma once

// MAModSubObjRotSnap (MoeClassInfo 0x0034cf9c, 0x10c bytes, vtables
// 0x00308f68, 0x00308f5c at +0x20, 0x00308f54 at +0x24, the node listener
// 0x00308f4c at +0xc4; local/re/maps/subobj.md 5.7): while its gate and time
// window hold, the bound node is turned to the SnapTo angles (degrees); once
// the gate closes it eases back towards the angles it had at Reset at
// SnapSpeed per second, snapping home within 5 degrees. No shipped .mtb file
// uses it (MAModSubObjRotRecoil is its barrel-driven cousin, unit G24).
//
// The angles captured at Reset are the node's Euler angles in radians, but
// they are turned into the node's rotation as degrees like the SnapTo
// angles (the original's; kept).

#include "core/Math.h"
#include "game/subobj/MAModSubObject.h"

#include <memory>

namespace ma::game {

class MAModSubObjRotSnap : public MAModSubObject {
public:
    // Degrees to radians (0x002ea128) and the distance below which the
    // easing snaps home (0x003090c8, 5 degrees in radians).
    static constexpr float kDegToRad = 0.017453292f;
    static constexpr float kSnapHome = 0.08726647f;

    // MA 0x0014c4f0 MAModSubObjRotSnap::MAModSubObjRotSnap: MAModSubObject's;
    // SnapTo and the rest angles 0, speed 4, not snapped. (The current angles
    // are left as they are: 0 here.)
    MAModSubObjRotSnap();
    // MA 0x0014c860 MAModSubObjRotSnap::Create (0x10c bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0014c550 (scalar deleting), MA 0x0014c310 (the
    // destructor); the listener's slot 0 MA 0x0014c4e0.
    ~MAModSubObjRotSnap() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x0014c340 (unnamed): "SubObject Snap Rotation".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0014c6d0 (unnamed; OpenMA: Tick): the parent's
    // (MA 0x00122570); then, while ShouldRun (slot 24) is false and the node
    // is snapped, the current angles ease towards the rest angles by
    // (rest - current) * SnapSpeed * frameDt, within 5 degrees (the length
    // of the difference, Math::SqrtClamped) they become the rest angles and
    // the node is no longer snapped; the node is turned to them (MA
    // 0x0014c400).
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00151ac0 MAModSubObjRotRecoil::Reset (the body
    // MAModSubObjRotRecoil shares, unit G24): the parent's; then with a
    // node, the rest angles are its rotation's Euler angles (Transform::
    // GetEuler on the node's own transform) and the current angles too.
    bool activate() override;
    // slot 10: MA 0x001440e0 (inherited). slot 11: MA 0x00011690 (true).
    // slot 14 (+0x38) MA 0x0014c480 (unnamed): SnapTo and SnapSpeed unless
    // keepIdentity, then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0014c300 MAModSubObjRotSnap::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0014c3f0 (unnamed): "Snap Rot - Node".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50 (no description, inherited).
    // slot 23 (+0x5c) MA 0x0014c820 (unnamed; OpenMA: Update): inside the
    // time window the current angles become SnapTo and, when the node takes
    // them (MA 0x0014c400), the node is snapped. True.
    bool isActiveNow() override;
    // +0x24 slot 0: MA 0x00120940 (inherited).

    // +0x20 slot 0: MA 0x0014c910 MAModSubObjRotSnap::SaveProperties (SnapTo,
    // vec3; SnapSpeed, float), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0014caa0 MAModSubObjRotSnap::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x0014c400 (unnamed; OpenMA: ApplyRotation): with a node, its
    // rotation becomes the Euler angles current * (pi / 180) (each rounded
    // to float; slot 13); false without one.
    bool applyRotation();

    const Vec3& snapTo() const { return m_snapTo; }
    const Vec3& restAngles() const { return m_restAngles; }
    const Vec3& currentAngles() const { return m_current; }
    float snapSpeed() const { return m_snapSpeed; }
    bool snapped() const { return m_snapped; }

protected:
    Vec3 m_snapTo{};          // +0xe0 (degrees, key SnapTo)
    Vec3 m_restAngles{};      // +0xec (the node's Euler angles at Reset)
    Vec3 m_current{};         // +0xf8 (not set by the constructor)
    float m_snapSpeed = 4.0f; // +0x104 (key SnapSpeed)
    bool m_snapped = false;   // +0x108
};

} // namespace ma::game
