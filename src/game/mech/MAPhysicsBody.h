#pragma once

// MAPhysicsBody, the game's physics body (vtable 0x002fd518, 8 slots, 0x2a4
// bytes; unit G07, local/re/maps/mech.md 3.7-3.8, vtables.md 7.6): the
// engine's kinematic body (MoePhysicsBody, unit E16) with the game's ground:
// the ground probe casts a ray down through the scene for the surface under
// a mover (a corporal's roof, a bridge) and pushes it off other movers and
// buildings; the move keeps a mover on the terrain, stops it at the zones it
// may not enter (water, lava, the impassable layer) and slides it down
// slopes that are too steep; a 'Mech's drive speed comes from its walk
// animation. Every MACorporal gets one (MACorporal::CreatePhysicsBody).
//
// Slots: 0 MA 0x000f10d0 (the deleting destructor; MA 0x001870c0), 1 MA
// 0x001872d0, 2 MA 0x00188150, 3 MoePhysicsBody's IsAirborne, 4 MA
// 0x00187d60, 5 MA 0x001870e0, 6 MA 0x00187100 (a jump to
// MoePhysicsBody::ResetKinematicOverrides MA 0x002181e0, which it
// inherits), 7 MA 0x001876f0.

#include "core/Math.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneQuery.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MACorporal;

// MAGroundProbeFilter (vtable 0x00311618, one slot; built on the stack by
// MAPhysicsBody::GetGroundHeight): which scene nodes the ground probe may
// land on.
class MAGroundProbeFilter final : public engine::SceneQueryFilter {
public:
    explicit MAGroundProbeFilter(engine::MoeEntity* owner) : m_owner(owner) {}
    // slot 0 MA 0x00187210 MAGroundProbeFilter::Accept(node): a node owned by
    // another entity that is not the terrain, is collidable, is not a plain
    // corporal of a tree group (flag 0x10000000), not a shield effect nor a
    // falling building, not a mover that crushes (flag 0x40), and not a
    // power-up.
    bool accept(engine::SceneNode* node) override;

private:
    engine::MoeEntity* m_owner = nullptr; // +0x04 the probing body's owner
};

class MAPhysicsBody : public engine::MoePhysicsBody {
public:
    // MA 0x001871a0 MAPhysicsBody::MAPhysicsBody(owner): MoePhysicsBody's,
    // the owner, every field of its own cleared. (MA 0x001870d0
    // MAPhysicsBody::SetOwner sets the owner again.)
    explicit MAPhysicsBody(MACorporal* owner);
    // MA 0x000f1010 (emitted with MAMech, unit G05): the copy constructor,
    // MoePhysicsBody's copy (MA 0x000ef1b0) and then every field of its own.
    MAPhysicsBody(const MAPhysicsBody&) = default;
    MAPhysicsBody& operator=(const MAPhysicsBody&) = default;

    // --- vtable 0x002fd518 ---------------------------------------------------
    // slot 0 (+0x00) MA 0x000f10d0 (scalar deleting), MA 0x001870c0 (the
    // destructor: the vtable restored, MoePhysicsBody's).
    ~MAPhysicsBody() override;
    // slot 1 (+0x04) MA 0x001872d0 MAPhysicsBody::ComputeDriveVelocity:
    // MoePhysicsBody's; for a 'Mech that drives, does not slide and has a
    // target speed, the speed (the velocity's length, negative when it
    // points backwards) goes to MAMech::ApplyAnimSpeed, whose vector is the
    // answer.
    Vec3& computeDriveVelocity(Vec3& out, std::uint32_t dtMs) override;
    // slot 2 (+0x08) MA 0x00188150 MAPhysicsBody::Move: see the definition.
    void move(Vec3& pos, Vec3& vel, std::uint32_t dtMs) override;
    // slot 4 (+0x10) MA 0x00187d60 MAPhysicsBody::GetGroundHeight: see the
    // definition.
    X87 groundHeight(const Vec3& pos) override;
    // slot 5 (+0x14) MA 0x001870e0 (unnamed; OpenMA: GetGroundNormal):
    // MATerrain::GetNormal at the state's position.
    Vec3& groundNormal(Vec3& out, const engine::MoeMotionState& state) override;
    // slot 7 (+0x1c) MA 0x001876f0 (unnamed; OpenMA: ApplyCorrectionSpeed):
    // a driving 'Mech with a target speed hands the network correction's
    // speed (negated when `vel` points backwards) to MAMech::ApplyAnimSpeed.
    void applyCorrectionSpeed(float speed, Vec3& vel) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x001870d0 MAPhysicsBody::SetOwner
    void setOwner(MACorporal* owner) { m_owner = owner; }
    MACorporal* owner() const { return m_owner; }
    // MA 0x00187110 (unnamed; OpenMA: InImpassableZone)(pos): the terrain
    // info's zone 0 at the position.
    static bool inImpassableZone(const Vec3& pos);
    // MA 0x00187140 MAPhysicsBody::AddSlopeContact(on, normal): the slope
    // contact and its normal, the push cleared.
    void setSlopeContact(bool on, const Vec3& normal);
    // MA 0x00187170 (unnamed; OpenMA: SetPush)(on, direction): the push and
    // its direction, the slope contact cleared.
    void setPush(bool on, const Vec3& direction);
    // MA 0x001873e0 MAPhysicsBody::TerrainSlopeNormal(pos, out, d): the
    // terrain's normal from four heights `d` away along x and z.
    static void terrainSlopeNormal(const Vec3& pos, Vec3& out, float d);
    // MA 0x00187520 MAPhysicsBody::IsOnGround(pos): within 0.05 above the
    // terrain (MATerrain::GetHeight).
    static bool isOnGround(const Vec3& pos);
    // MA 0x00187550 (unnamed; OpenMA: ComputeZoneMask): the zone layers the
    // owner may not enter (+0x284), see the definition.
    void computeZoneMask();
    // MA 0x00187790 MAPhysicsBody::ResolveSteepSlope(pos, vel, slideTime,
    // dt): see the definition.
    void resolveSteepSlope(Vec3& pos, Vec3& vel, float slideTime, float dt);
    // MA 0x00187aa0 (unnamed; OpenMA: ApplyPush)(pos, vel, slideTime, dt):
    // with the push set, the position moves along it at min(50 * slideTime,
    // 70) per second; the push is cleared.
    void applyPush(Vec3& pos, Vec3& vel, float slideTime, float dt);
    // MA 0x00187b80 MAPhysicsBody::PushOffMover(hit): a mover hit within 2
    // pushes this body away, level (not a tank with +0x8a5 nor a crushing
    // mover); true for any mover hit within 2.
    bool pushOffMover(const engine::SceneQueryResult& hit);
    // MA 0x00187c60 MAPhysicsBody::PushOffBuilding(hit): an AI 'Mech steering
    // to an angle is pushed away, level, from a building (not a bridge) hit
    // within 2.
    bool pushOffBuilding(const engine::SceneQueryResult& hit);
    // MA 0x001880b0 (unnamed; OpenMA: ZoneMask): computed on first use.
    std::uint32_t zoneMask();
    // MA 0x001880d0 (unnamed; OpenMA: IsZoneAllowed)(pos): false where the
    // terrain info's zone bits meet the mask (or, for a tank with +0x8a5,
    // where there are none).
    bool isZoneAllowed(const Vec3& pos);

    // --- fields (OpenMA accessors) --------------------------------------------------
    float slideTime() const { return m_slideTime; }
    void setSlideTime(float t) { m_slideTime = t; }
    bool resting() const { return m_resting; }
    bool onBridge() const { return m_onBridge; }
    const Vec3& pushDirection() const { return m_pushDir; }
    bool slopeContact() const { return m_slopeContact; }
    bool pushing() const { return m_push; }
    bool zoneMaskValid() const { return m_zoneMaskValid; }

protected:
    MACorporal* m_owner = nullptr;  // +0x274
    std::uint32_t m_unknown278 = 0; // +0x278 (no reader found)
    std::uint32_t m_unknown27c = 0; // +0x27c (no reader found)
    std::uint32_t m_unknown280 = 0; // +0x280 (no reader found)
    std::uint32_t m_zoneMask = 0;   // +0x284 the zone bits the owner may not enter
    bool m_zoneMaskValid = false;   // +0x288
    // +0x28c: how long the body has been sliding (s), the slide's speed ramp;
    // 0 while it does not slide (Move clears it each step). OpenMA name.
    float m_slideTime = 0.0f;
    bool m_resting = false;      // +0x290 the probe found nothing above the terrain
    bool m_onBridge = false;     // +0x291 the probe landed on a bridge
    Vec3 m_pushDir;              // +0x294 the push's direction or the slope's normal
    bool m_slopeContact = false; // +0x2a0
    bool m_push = false;         // +0x2a1
};

} // namespace ma::game
