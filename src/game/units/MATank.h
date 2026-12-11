#pragma once

// MATank, the tanks, hover tanks and boats (MoeClassInfo 0x0034cc78, 0x8a8
// bytes, primary vtable 0x00306ba0 with 47 slots, scene node observer
// 0x00306b84 at +0x98, message receiver 0x00306b8c at +0x24, property
// interface 0x00306b94 at +0x20; unit G10, local/re/maps/mech.md 9, ai.md
// 2.1 and 2.4): an MAMover that follows the ground's slope, steered by its
// MATankAIBrain (+0x1e4, unit G11). Like MATurret it carries a turret body
// (yaw, +0x3b0) and a barrel body (pitch, +0x62c) posed onto the model's
// marked nodes; unlike it, it steps them after its brain, and a projectile's
// hit tilts it once a frame. A boat (IsBoat) is not tilted, stays on its
// zones and cannot be pushed off by another mover (MAPhysicsBody, unit G07).
//
// Slots it keeps from MAMover: 0, 5, 6, 8, 11-13, 15, 19, 22-40, 43-46. Slot
// 2 is MA 0x001378e0 and slot 10 MA 0x001286f0 (see MAPerson.h): inherited;
// the receiver's slot 0 is MA 0x00110440 (inherited, see MAPerson.h) and
// slot 1 MoeEntity's. Slots 16-18 (MA 0x00139800 DeclareAttributes,
// 0x00139bd0 SetAttribute, 0x00139d60 GetAttribute) are the editor's and not
// ported.

#include "engine/physics/MoePhysicsBody.h"
#include "game/mech/MAMover.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MATank : public MAMover {
public:
    // MA 0x001399e0 MATank::MATank: see the members; the brain (MA
    // 0x00190940, unit G11); the turret body's maximum rotation speed 120,
    // the barrel's 10, both accelerations 1000; MoeEntity's flag 0x8 and the
    // corporal's 0x800 (AlignToTerrain) set; collision type 2.
    MATank();
    // MA 0x0013a130 MATank::Create (0x8a8 bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00306ba0 ------------------------------------------------
    // slot 1 (+0x04) MA 0x00139b30 MATank::ScalarDeletingDtor, MA 0x00139770
    // (the destructor: both bodies', the brain's MA 0x001908d0, MAMover's).
    ~MATank() override;
    // slot 3 (+0x0c) MA 0x00137910: false without a parent, else MAMover's.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00139970: "Tank" (0x00306cd8).
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00139920 MATank::Update: MAMover's, the brain (slot
    // 6), the tilt allowed again, then the turret's and the barrel's bodies
    // step.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00139b50 MATank::Activate
    bool activate() override;
    // slot 14 (+0x38) MA 0x0013a080 MATank::CopyFrom
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00139760 MATank::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00139fa0 (unnamed; OpenMA:
    // MATank::SyncModelToBody): MACorporal's, then the turret's yaw and the
    // barrel's pitch to their nodes.
    bool syncModelToBody(std::uint32_t dtMs) override;
    // slot 41 (+0xa4) MA 0x00139eb0 (unnamed; OpenMA: MATank::PostDamage)
    void postDamage(const engine::MoeMsg& msg) override;
    // slot 42 (+0xa8) MA 0x001113f0: the brain (+0x1e4).
    MAAIBrain* brain() override { return m_brain.get(); }

    // --- property interface (+0x20, vtable 0x00306b94) ---------------------------
    // slot 0 MA 0x0013a1e0 MATank::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0013a840 MATank::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- scene node observer (+0x98, vtable 0x00306b84) --------------------------
    // slot 0 MA 0x001399d0 (the thunk to the deleting destructor).

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00139980 MATank::FindTrackNodesCallback (unitFindTrackNodes).
    static bool findTrackNodesCallback(engine::MoeEntity& entity, MATank& tank);

    // --- fields --------------------------------------------------------------------
    float tankEngageRadius() const { return m_tankEngageRadius; }
    float firingArc() const { return m_firingArc; }
    bool slowToFire() const { return m_slowToFire; }
    float maxFireSpeed() const { return m_maxFireSpeed; }
    float atSpeedTime() const { return m_atSpeedTime; }
    float evasionArc() const { return m_evasionArc; }
    bool evasionShot() const { return m_evasionShot; }
    engine::MoePhysicsBody& turretBody() { return m_turretBody; }
    engine::MoePhysicsBody& barrelBody() { return m_barrelBody; }
    engine::SceneNode* turretNode() const { return m_turretNode; }
    engine::SceneNode* barrelNode() const { return m_barrelNode; }
    float turretArc() const { return m_turretArc; }
    bool tiltedThisFrame() const { return m_tiltedThisFrame; }
    // +0x8a5 IsBoat: read by MAPhysicsBody's zones and pushes (unit G07) and
    // by MACorporal's ram sound (unit G04).
    bool isBoat() const { return m_isBoat; }

protected:
    // +0x1e4: the MATankAIBrain (embedded in the original; unit G11 owns the
    // class, null while it is pending).
    std::unique_ptr<MAAIBrain> m_brain;
    float m_tankEngageRadius = 100.0f;         // +0x394 EngageRadius (MAMover's +0x1a0 takes it when 0)
    float m_firingArc = 15.0f;                 // +0x398 FiringArc
    bool m_slowToFire = false;                 // +0x39c SlowToFire
    float m_maxFireSpeed = 0.0f;               // +0x3a0 MaxFireSpeed
    float m_atSpeedTime = 0.01f;               // +0x3a4 AtSpeedTime
    float m_evasionArc = 70.0f;                // +0x3a8 EvasionArc
    bool m_evasionShot = false;                // +0x3ac EvasionShot
    engine::MoePhysicsBody m_turretBody;       // +0x3b0 the yaw (its max rotation speed is TurretSpeed)
    engine::SceneNode* m_turretNode = nullptr; // +0x624
    float m_turretArc = 270.0f;                // +0x628 TurretArc
    engine::MoePhysicsBody m_barrelBody;       // +0x62c the pitch
    engine::SceneNode* m_barrelNode = nullptr; // +0x8a0
    bool m_tiltedThisFrame = false;            // +0x8a4 a projectile tilted it this frame
    bool m_isBoat = false;                     // +0x8a5 IsBoat
};

// The entity as an MATank: null when it is none.
MATank* asTank(engine::MoeEntity* entity);
const MATank* asTank(const engine::MoeEntity* entity);

} // namespace ma::game
