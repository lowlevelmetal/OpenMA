#pragma once

// MABuildingDestroyed, the collapse of a building (MoeClassInfo 0x0034ca28,
// 0x1b0 bytes, primary vtable 0x003045f0 with 42 slots, scene node observer
// 0x003045d8 at +0x98, message receiver 0x003045e0 at +0x24, property
// interface 0x003045e8 at +0x20; unit G20, local/re/maps/subobj.md 6.3-6.4).
// MABuilding::OnDestroyed makes one from its DestroyedBuilding template: its
// model is the "_CS" collapse sequence whose modifier tree plays the
// collapse. For DamageDuration after activation it is collidable and damages
// what it touches (MACorporal::PreDamage turns its collision damage into
// DamageRate per second), shakes the active cameras and rumbles the pads of
// the local players near it; 20 s after that it removes itself.
//
// Slots kept from MACorporal: 0, 5, 6, 8, 11-13, 15, 19, 21-41; slot 2 MA
// 0x0017ad30 and slot 3 MA 0x00126cd0 are copies of MACorporal's Validate
// and IsValidParent (it inherits them). Slots 16-18 (MA 0x00126e90,
// 0x00127100, 0x00127170) are the editor's. The observer's slot 0 MA
// 0x00126fc0 is the thunk to the deleting destructor; its slot 1 MACorporal's
// Notify.

#include "core/Math.h"
#include "game/entity/MACorporal.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MABuildingDestroyed : public MACorporal {
public:
    // MA 0x00126fd0 MABuildingDestroyed::MABuildingDestroyed: MACorporal's;
    // a 5000 ms damage duration and a damage rate of 500; flag 0x4 cleared;
    // not indestructible; the rest 0.
    MABuildingDestroyed();
    // MA 0x00127690 MABuildingDestroyed::Create (0x1b0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // --- primary vtable 0x003045f0 ------------------------------------------------------------
    // slot 1 (+0x04) MA 0x00127050 MABuildingDestroyed::`scalar deleting
    // dtor', MA 0x00126e40 (the destructor: MACorporal's).
    ~MABuildingDestroyed() override;
    // slot 4 (+0x10) MA 0x00126f00: "Building (Destroyed)".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x001271d0 MABuildingDestroyed::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00127070 MABuildingDestroyed::Activate: MACorporal's;
    // the damage ends DamageDuration from now; flag 0x1000 cleared,
    // collidable, not indestructible, +0x11c = 0, collision type 2; the
    // model's "INTERIOR" node (FindByHash, children too).
    bool activate() override;
    // slot 10 (+0x28) MA 0x00126e70 MABuildingDestroyed::OnRemove: +0x1ac's
    // slot 4 when it is set (no writer of +0x1ac found: it stays 0, and the
    // call is not reproduced), then MACorporal's.
    void onRemove() override;
    // slot 14 (+0x38) MA 0x00126f70 MABuildingDestroyed::CopyFrom: the damage
    // rate and duration whatever keepIdentity is, then MACorporal's. (The
    // original asks IsExactly(MABuildingDestroyed), ignores the answer and
    // reads the fields whatever src is; OpenMA reads them from an
    // MABuildingDestroyed only.)
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00126e30 MABuildingDestroyed::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- message receiver (+0x24, vtable 0x003045e0) -------------------------------------------
    // slot 0 MA 0x00126f10 MABuildingDestroyed::OnMessage: MACorporal's (which
    // handles a damage message already), then a damage message (0x65) is
    // handled once more (MACorporal::OnDamageMessage): the original applies
    // the damage twice.
    void handleMessage(engine::MoeMsg& msg) override;

    // --- property interface (+0x20, vtable 0x003045e8) -----------------------------------------
    // slot 0 MA 0x00127740 MABuildingDestroyed::SaveProperties: DamageRate
    // (float), DamageDuration (uint32), then MACorporal's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x001278c0 MABuildingDestroyed::LoadProperties: likewise, the
    // current values by default.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- non-virtual ----------------------------------------------------------------------------
    // MA 0x00126f40 MABuildingDestroyed::GetImpactDir, MA 0x00126f50
    // MABuildingDestroyed::SetImpactDir (+0x19c): the direction the hole
    // that brought the building down faced (MABuilding's hole normal).
    const Vec3& impactDir() const { return m_impactDir; }
    void setImpactDir(const Vec3& dir) { m_impactDir = dir; }

    // +0x194 DamageRate: the collision damage per second MACorporal::PreDamage
    // and MechArmor read.
    float damageRate() const { return m_damageRate; }
    std::uint32_t damageDuration() const { return m_damageDuration; }
    std::uint32_t damageEndTime() const { return m_damageEnd; }
    // +0x190: the destroyed building's maximum hit points (MABuilding's
    // OnDestroyed sets it), which scale the shaking.
    std::int32_t sourceMaxHitPoints() const { return m_sourceMaxHitPoints; }
    void setSourceMaxHitPoints(std::int32_t hitPoints) { m_sourceMaxHitPoints = hitPoints; }
    engine::SceneNode* interiorNode() const { return m_interiorNode; }

private:
    std::uint32_t m_damageEnd = 0;               // +0x188 the game time the damage ends (ms)
    std::uint32_t m_damageDuration = 5000;       // +0x18c DamageDuration (ms)
    std::int32_t m_sourceMaxHitPoints = 0;       // +0x190 (not set by the constructor)
    float m_damageRate = 500.0f;                 // +0x194 DamageRate
    bool m_ambientPlayed = false;                // +0x198
    Vec3 m_impactDir;                            // +0x19c
    engine::SceneNode* m_interiorNode = nullptr; // +0x1a8 the model's "INTERIOR" node
    // +0x1ac: 0 (constructor); OnRemove calls its slot 4 when set, but no
    // writer was found.
};

// The entity as an MABuildingDestroyed: null when it is none.
MABuildingDestroyed* asBuildingDestroyed(engine::MoeEntity* entity);
const MABuildingDestroyed* asBuildingDestroyed(const engine::MoeEntity* entity);

} // namespace ma::game
