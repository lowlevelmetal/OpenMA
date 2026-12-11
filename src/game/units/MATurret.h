#pragma once

// MATurret, the gun emplacements and spotlights (MoeClassInfo 0x0034cc50,
// 0x8ac bytes, primary vtable 0x00306798 with 47 slots, scene node observer
// 0x00306780 at +0x98, message receiver 0x00306788 at +0x24, property
// interface 0x00306790 at +0x20; unit G10, local/re/maps/mech.md 9, ai.md
// 2.1 and 2.4): an MAMover whose body does not move, steered by its
// MATurretAIBrain (+0x1e4, unit G11). Two more physics bodies turn the
// turret (yaw, +0x398, limited to the turret arc) and its barrel (pitch,
// +0x610); each frame their angles go to the model's nodes that the
// sub-object states mark as the turret's (bit 0) and the barrel's (bit 1).
//
// Slots it keeps from MAMover: 0, 5, 6, 8, 11-13, 15, 19, 22-25, 27-46 but
// 26. Slot 2 is MA 0x001378e0 and slot 10 MA 0x001286f0 (see MAPerson.h):
// inherited; the receiver's slot 0 is MA 0x00110440 (inherited, see
// MAPerson.h) and slot 1 MoeEntity's. Slots 16-18 (MA 0x00137f90
// DeclareAttributes, 0x00138460 SetAttribute, 0x00138620 GetAttribute) are
// the editor's and not ported.

#include "engine/physics/MoePhysicsBody.h"
#include "game/mech/MAMover.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MATurret : public MAMover {
public:
    // MA 0x001381b0 MATurret::MATurret: see the members; the brain (MA
    // 0x00190650, unit G11); both bodies built (MA 0x00217d90) with a maximum
    // rotation speed of 120 and acceleration of 1000; MoeEntity's flag 0x8
    // set; collision type 2.
    MATurret();
    // MA 0x001389c0 MATurret::Create (0x8ac bytes from the "Moe\MoeEntity"
    // heap in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x00306798 ------------------------------------------------
    // slot 1 (+0x04) MA 0x001382e0 MATurret::ScalarDeletingDtor, MA 0x00137ec0
    // (the destructor: both bodies', the brain's MA 0x00190610, MAMover's).
    ~MATurret() override;
    // slot 3 (+0x0c) MA 0x00137f50: as MAPerson's.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00138130: "Turret".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x001380e0 MATurret::Update: the brain (slot 6), the
    // turret's body steps, the barrel's when there is a barrel node, then
    // MAMover's.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00138300 (named maybe_MATurret::Activate)
    bool activate() override;
    // slot 14 (+0x38) MA 0x00138910 MATurret::CopyFrom
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00137eb0 MATurret::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001387c0 (unnamed; OpenMA:
    // MATurret::SyncModelToBody): MACorporal's, then the bodies' angles to
    // the nodes.
    bool syncModelToBody(std::uint32_t dtMs) override;
    // slot 26 (+0x68) MA 0x00138140: the brain's slot 10 (MA 0x00190620).
    std::int32_t slot26() override;
    // slot 42 (+0xa8) MA 0x001113f0: the brain (+0x1e4).
    MAAIBrain* brain() override { return m_brain.get(); }

    // --- property interface (+0x20, vtable 0x00306790) ---------------------------
    // slot 0 MA 0x00138a70 MATurret::SaveProperties
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x001390c0 MATurret::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- scene node observer (+0x98, vtable 0x00306780) --------------------------
    // slot 0 MA 0x001381a0 (the thunk to the deleting destructor).

    // --- non-virtual -------------------------------------------------------------
    // MA 0x00138150 MATurret::FindTrackNodesCallback (unitFindTrackNodes).
    static bool findTrackNodesCallback(engine::MoeEntity& entity, MATurret& turret);

    // --- fields --------------------------------------------------------------------
    engine::MoePhysicsBody& turretBody() { return m_turretBody; }
    engine::MoePhysicsBody& barrelBody() { return m_barrelBody; }
    engine::SceneNode* turretNode() const { return m_turretNode; }
    engine::SceneNode* barrelNode() const { return m_barrelNode; }
    bool spotlight() const { return m_spotlight; }
    float turretArc() const { return m_turretArc; }
    // +0x890 TurretRadius: MAMover::Activate makes it the engagement radius.
    float turretRadius() const { return m_turretRadius; }
    float acquireArc() const { return m_acquireArc; }
    float firingArc() const { return m_firingArc; }
    std::uint32_t acquireTime() const { return m_acquireTime; }
    std::uint32_t disengageTime() const { return m_disengageTime; }
    float maxPitch() const { return m_maxPitch; }
    float minPitch() const { return m_minPitch; }

protected:
    // +0x1e4: the MATurretAIBrain (embedded in the original; unit G11 owns the
    // class, null while it is pending).
    std::unique_ptr<MAAIBrain> m_brain;
    engine::MoePhysicsBody m_turretBody;       // +0x398 the yaw (its max rotation speed is TurretSpeed)
    engine::SceneNode* m_turretNode = nullptr; // +0x60c
    engine::MoePhysicsBody m_barrelBody;       // +0x610 the pitch
    engine::SceneNode* m_barrelNode = nullptr; // +0x884
    bool m_spotlight = false;                  // +0x888 SpotLightTurret
    float m_turretArc = 270.0f;                // +0x88c TurretArc (degrees; below 360 limits the yaw)
    float m_turretRadius = 0.0f;               // +0x890 TurretRadius (not set by the constructor)
    float m_acquireArc = 90.0f;                // +0x894 AquireArc
    float m_firingArc = 10.0f;                 // +0x898 FiringArc
    std::uint32_t m_acquireTime = 1000;        // +0x89c AquireTime (ms)
    std::uint32_t m_disengageTime = 1000;      // +0x8a0 DisengageTime (ms)
    float m_maxPitch = 20.0f;                  // +0x8a4 MaxPitch
    float m_minPitch = -20.0f;                 // +0x8a8 MinPitch
};

// The entity as an MATurret: null when it is none.
MATurret* asTurret(engine::MoeEntity* entity);

} // namespace ma::game
