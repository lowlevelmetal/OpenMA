#include "game/ai/states/MATurretStates.h"

#include "core/Math.h"
#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/ai/MoePath.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MATurretAIBrain.h"
#include "game/ai/states/MAStateCommon.h"
#include "game/mech/MAMover.h"
#include "game/units/MATurret.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/weapons/MAWpnGrp.h"

#include <bit>
#include <cstdint>

namespace ma::game {

using engine::MoeAIBrainRoot;
using engine::MoeAIState;
using engine::MoeAIStateMachine;
using engine::MoeEntity;
using engine::MoePhysicsBody;
using engine::SceneNode;

namespace {

float f(X87 v) {
    return static_cast<float>(v);
}

constexpr float kRadToDeg = 57.295776f;  // MA 0x002f6cc0 (0x42652ee0)
constexpr float kHalf = 0.5f;            // MA 0x002e9e64
constexpr float kWideBarrelArc = 180.0f; // MA 0x002fd4dc
constexpr float kOnTarget = 1.0f;        // MA 0x002e8dc0
constexpr float kPercent = 0.01f;        // MA 0x002f5c84
constexpr float kReactionScale = 1.5f;   // MA 0x002ebfac
constexpr float kReactionMin = 50.0f;    // push 0x42480000
constexpr float kReactionMax = 100.0f;   // push 0x42c80000
constexpr std::int32_t kFullTurn = 100;  // push 0x64
static_assert(std::bit_cast<std::uint32_t>(kRadToDeg) == 0x42652ee0u);

// The original asks MoeEntity::IsKindOf(MATurret) (MA 0x0006d630) and drops
// the answer.
void askIsTurret(MoeEntity* owner) {
    (void)owner->isKindOf(engine::classId("MATurret"));
}

// The targeting both tracking states share, up to the aim: whether the
// turret aims (+0x194) after the target has been within the Engagement
// Radius for the Targeting Time; out of range for longer than the
// Disengage Time the attack ends (false). `restPitch` (the attack) points
// the barrel back to the rest pitch when the target leaves the range.
bool keepTracking(MATurretAIBrain& b, MACorporal* target, MAMover* owner, bool restPitch) {
    if (!b.m_aiming && b.m_inRange &&
        b.m_refreshTimeMs - b.m_acquiredAtMs >= static_cast<const MATurret*>(owner)->acquireTime())
        b.m_aiming = true;
    if (MAWpnGrp::inRange(target, owner, static_cast<const MATurret*>(owner)->turretRadius(), false)) {
        b.m_inRange = true;
        return true;
    }
    if (b.m_inRange)
        b.m_lostAtMs = b.m_refreshTimeMs;
    if (b.m_refreshTimeMs - b.m_lostAtMs > static_cast<const MATurret*>(owner)->disengageTime()) {
        b.m_engaged = false;
        return false;
    }
    b.m_aiming = false;
    b.m_locked = false;
    b.m_acquiredAtMs = b.m_refreshTimeMs;
    b.m_inRange = false;
    if (restPitch) {
        if (MoePhysicsBody* barrel = &static_cast<MATurret*>(owner)->barrelBody(); barrel != nullptr)
            barrel->setTargetAngles(0.0f, b.m_restPitch, 0.0f, true, 1.0f);
    }
    return true;
}

// The directions to the target the tracking turns by: in the frame's
// parent's frame (the turret's heading), in the frame (the barrel's
// alignment), and the direction it locked on, in the frame. The frame is
// the turret's node (+0x60c), else the unit's node.
struct TrackingFrames {
    Vec3 inParent;
    Vec3 inFrame;
    Vec3 lockedInFrame;
};

TrackingFrames trackingFrames(MAMover* owner, const Vec3& toTarget, const Vec3& lockedDir) {
    SceneNode* frame = static_cast<const MATurret*>(owner)->turretNode();
    if (frame == nullptr)
        frame = owner->sceneNode();
    SceneNode* parent = frame != nullptr ? frame->parent() : nullptr;
    TrackingFrames out;
    out.inParent = MAWpnGrp::worldToLocalDirection(toTarget, parent);
    out.inFrame = MAWpnGrp::worldToLocalDirection(toTarget, frame);
    out.lockedInFrame = MAWpnGrp::worldToLocalDirection(lockedDir, frame);
    return out;
}

void setTurretHeading(MAMover* owner, const Vec3& inParent) {
    if (MoePhysicsBody* turret = &static_cast<MATurret*>(owner)->turretBody(); turret != nullptr)
        turret->setTargetFromDirection(0, inParent, true, 1.0f);
}

void setTurretRest(MAMover* owner) {
    if (MoePhysicsBody* turret = &static_cast<MATurret*>(owner)->turretBody(); turret != nullptr)
        turret->setTargetAngles(0.0f, 0.0f, 0.0f, true, 1.0f);
}

void setBarrelPitch(MAMover* owner, float pitch) {
    if (MoePhysicsBody* barrel = &static_cast<MATurret*>(owner)->barrelBody(); barrel != nullptr)
        barrel->setTargetAngles(0.0f, pitch, 0.0f, true, 1.0f);
}

X87 gameTime() {
    return engine::gameTimer().gameTime(); // 0x364610
}

} // namespace

// --- MATurretPatrolState -----------------------------------------------------------------------

// MA 0x001a4fe0 MATurretPatrolState::MATurretPatrolState
MATurretPatrolState::MATurretPatrolState() : MoeAIState("Turret Patrol") {}

// MA 0x001a52d0 MATurretPatrolState::`scalar deleting destructor'
// MA 0x001a5000 MATurretPatrolState::~MATurretPatrolState
MATurretPatrolState::~MATurretPatrolState() = default;

// MA 0x001a5010 MATurretPatrolState::OnUpdate
void MATurretPatrolState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
}

// MA 0x001a1460 MAPatrolStateCommon::CanRun
bool MATurretPatrolState::canRun(MoeAIBrainRoot* brain) {
    return MAPatrolStateCommon::canRun(*this, brain);
}

// --- MATurretAttackState -----------------------------------------------------------------------

// MA 0x001a52f0 MATurretAttackState::MATurretAttackState
MATurretAttackState::MATurretAttackState() : MoeAIState("Turret Attack") {
    m_priority = 0;
}

// MA 0x001a5310 MATurretAttackState::`scalar deleting destructor'
// MA 0x001a5020 MATurretAttackState::~MATurretAttackState
MATurretAttackState::~MATurretAttackState() = default;

// MA 0x001a5030 MATurretAttackState::OnEnter
void MATurretAttackState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    MAMover* owner = ai_state::owner(brain);
    if (owner == nullptr) // OpenMA: the original reads the owner without asking
        return;
    askIsTurret(owner);
    owner->requestRespondState(1); // MA 0x000e7d30
    MATurretAIBrain& b = *static_cast<MATurretAIBrain*>(brain);
    b.m_aiming = false;
    b.m_locked = false;
    b.m_engaged = true;
    b.m_acquiredAtMs = b.m_refreshTimeMs;
    b.m_lostAtMs = 0;
    b.m_inRange = true;
    b.m_restPitchUnset = true;
    b.m_reactionDone = false;
    b.m_reactionTime = 0.0f;
}

// MA 0x001a5330 MATurretAttackState::OnUpdate. Once the turret's respond
// state has settled it reads the barrel's rest pitch (the barrel node's
// pitch), snaps the barrel to it and steers it. Then the tracking (above)
// and, while aiming: unlocked, it turns towards the target (within half the
// Turret Arc, else back to rest) and locks once the barrel faces the target
// (within 1 degree, or the Barrel Arc when that is 180 or more); locked, it
// follows the target until it leaves half the Targeting Arc around the
// direction it locked on. Locked, after the first shot's delay (a random
// 0.75 to 1.5 s from stream B, drawn once per attack) and with the target
// within the barrel's range and the Barrel Arc, the brain fires: from the
// barrel's muzzle when the barrel can fire and has a line of fire, from the
// body when the group has no barrel node.
void MATurretAttackState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MATurretAIBrain& b = *static_cast<MATurretAIBrain*>(brain);
    MAMover* owner = ai_state::owner(brain);
    if (b.m_body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsTurret(owner);
    if (owner->respondActivating() != 0) // +0x178
        return;
    if (owner->respondRequested() == 0 && b.m_restPitchUnset) { // +0x17c
        b.m_restPitch = 0.0f;
        if (SceneNode* barrelNode = static_cast<const MATurret*>(owner)->barrelNode();
            barrelNode != nullptr) {
            Transform rotation;
            rotation.setIdentityEuler();
            rotation = barrelNode->rotation(); // MA 0x0004c210, MA 0x00022870 Transform::Assign
            float yaw = 0.0f;
            float pitch = 0.0f;
            float roll = 0.0f;
            rotation.getEuler(&yaw, &pitch, &roll);
            b.m_restPitch = f(X87(pitch) * kRadToDeg);
        }
        b.m_restPitchUnset = false;
        if (MoePhysicsBody* barrel = &static_cast<MATurret*>(owner)->barrelBody(); barrel != nullptr) {
            barrel->setSteerToAngle(true);
            barrel->state().pitch = b.m_restPitch; // turret +0x688
        }
    }

    MACorporal* target = asCorporal(b.m_target);
    if (target == nullptr) {
        b.m_engaged = false;
        return;
    }
    if (!keepTracking(b, target, owner, true) || !b.m_aiming)
        return;

    MoePhysicsBody* ob = owner->physicsBody();
    MoePhysicsBody* tb = target->physicsBody();
    if (ob == nullptr || tb == nullptr) // OpenMA: the original reads both bodies without asking
        return;
    const Vec3& op = ob->state().position;
    const Vec3& tp = tb->state().position;
    const Vec3 toTarget{f(X87(tp.x) - op.x), f(X87(tp.y) - op.y), f(X87(tp.z) - op.z)}; // [esp+0x24]
    const TrackingFrames frames = trackingFrames(owner, toTarget, b.m_lockedDir);
    Vec3 aim;                    // [esp+0x60]
    target->getTargetPoint(aim); // slot 36

    // The barrel's pitch to the aim point, within Min and Max Pitch, above
    // its rest pitch.
    float pitchTarget = 0.0f; // [esp+0x10]
    if (SceneNode* barrelNode = static_cast<const MATurret*>(owner)->barrelNode(); barrelNode != nullptr) {
        const Vec3 from = barrelNode->worldPosition();
        const Vec3 level{f(X87(aim.x) - from.x), 0.0f, f(X87(aim.z) - from.z)};
        const float rise = f(X87(aim.y) - from.y);
        const float across = f(engine::vec3Length(level));
        X87 pitch = math::atan2(-rise, across) * kRadToDeg;
        if (pitch > static_cast<const MATurret*>(owner)->maxPitch())
            pitch = static_cast<const MATurret*>(owner)->maxPitch();
        if (pitch < static_cast<const MATurret*>(owner)->minPitch())
            pitch = static_cast<const MATurret*>(owner)->minPitch();
        pitchTarget = f(pitch + b.m_restPitch);
    }

    if (!b.m_locked) {
        if (MAWpnGrp::inArc(target, owner,
                            f(X87(static_cast<const MATurret*>(owner)->turretArc()) * kHalf))) {
            setTurretHeading(owner, frames.inParent);
            setBarrelPitch(owner, pitchTarget);
        } else {
            setTurretRest(owner);
            setBarrelPitch(owner, b.m_restPitch);
        }
        float tolerance = kOnTarget;
        if (static_cast<const MATurret*>(owner)->firingArc() >= kWideBarrelArc)
            tolerance = static_cast<const MATurret*>(owner)->firingArc();
        if (math::abs(f(MAWpnGrp::headingOf(frames.inFrame) * kRadToDeg)) <= tolerance) {
            b.m_lockedDir = toTarget;
            b.m_locked = true;
        }
        return;
    }

    const float targetingArc = static_cast<const MATurret*>(owner)->acquireArc();
    const X87 offLock = math::abs(f(MAWpnGrp::headingOf(frames.lockedInFrame) * kRadToDeg));
    if (!(X87(targetingArc) * kHalf >= offLock)) {
        b.m_aiming = false;
        b.m_locked = false;
        b.m_acquiredAtMs = b.m_refreshTimeMs;
    } else {
        setTurretHeading(owner, frames.inParent);
        setBarrelPitch(owner, pitchTarget);
    }

    // The first shot's delay.
    if (!b.m_reactionDone) {
        if (b.m_reactionTime == 0.0f) {
            const X87 delay =
                engine::statics::randomB().randFloatRange(kReactionMin, kReactionMax); // MA 0x001f7110
            b.m_reactionTime = f(delay * kPercent * kReactionScale + gameTime());
        } else if (gameTime() > b.m_reactionTime) {
            b.m_reactionDone = true;
        }
    }

    MoeEntity* group = static_cast<MAAIBrain*>(brain)->selectWeaponGroup(); // slot 8
    if (group == nullptr || !b.m_reactionDone)
        return;
    const float range = asBarrel(asWpnGrp(group)->barrel())->range();
    if (!(engine::vec3Length(toTarget) < range))
        return;
    const float barrelArc = static_cast<const MATurret*>(owner)->firingArc();
    if (!(math::abs(f(MAWpnGrp::headingOf(frames.inFrame) * kRadToDeg)) <= barrelArc))
        return;
    if (asWpnGrp(group)->updateBayNode() == nullptr) {
        (void)static_cast<MAAIBrain*>(brain)->fireDirect(b.m_body->state().position, aim, group, target);
        return;
    }
    const Vec3 muzzle = asWpnGrp(group)->updateBayNode()->worldPosition();
    if (!asBarrel(asWpnGrp(group)->barrel())->canFire(true, false))
        return;
    if (!MAWpnGrp::hasLineOfFire(muzzle, aim, owner, target, 2))
        return;
    (void)static_cast<MAAIBrain*>(brain)->fireDirect(muzzle, aim, group, target);
}

// MA 0x001a50a0 MATurretAttackState::OnExit
void MATurretAttackState::onExit(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onExit(machine, brain); // MA 0x00011b40, the shared no-op
    MAMover* owner = ai_state::owner(brain);
    if (owner == nullptr) // OpenMA: the original reads the owner without asking
        return;
    askIsTurret(owner);
    static_cast<MATurretAIBrain*>(brain)->m_engaged = false;
    owner->requestRespondState(2);
    setTurretRest(owner);
    MoePhysicsBody* barrel = &static_cast<MATurret*>(owner)->barrelBody();
    if (barrel != nullptr && static_cast<const MATurret*>(owner)->barrelNode() != nullptr)
        barrel->setSteerToAngle(false);
}

// MA 0x001a5a20 MATurretAttackState::CanRun
bool MATurretAttackState::canRun(MoeAIBrainRoot* brain) {
    MATurretAIBrain& b = *static_cast<MATurretAIBrain*>(brain);
    MAMover* owner = ai_state::owner(brain);
    if (!MoeAIState::canRun(brain) || b.m_body == nullptr ||
        owner == nullptr) // OpenMA: also without an owner
        return false;
    askIsTurret(owner);
    if (b.m_target != nullptr) {
        if (MAWpnGrp::isTargetCloaked(owner, b.m_target))
            return false;
        if (MAWpnGrp::inRange(asCorporal(b.m_target), owner,
                              static_cast<const MATurret*>(owner)->turretRadius(), false))
            return true;
    }
    return b.m_engaged;
}

// --- MATurretSpotlightState --------------------------------------------------------------------

// MA 0x001a5ac0 MATurretSpotlightState::MATurretSpotlightState
MATurretSpotlightState::MATurretSpotlightState() : MoeAIState("Turret Spotlight") {
    m_priority = 0;
}

// MA 0x001a5ae0 MATurretSpotlightState::`scalar deleting destructor'
// MA 0x001a5110 MATurretSpotlightState::~MATurretSpotlightState
MATurretSpotlightState::~MATurretSpotlightState() = default;

// MA 0x001a5120 MATurretSpotlightState::OnEnter
void MATurretSpotlightState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    MAMover* owner = ai_state::owner(brain);
    if (owner == nullptr) // OpenMA: the original reads the owner without asking
        return;
    askIsTurret(owner);
    MATurretAIBrain& b = *static_cast<MATurretAIBrain*>(brain);
    b.m_aiming = false;
    b.m_locked = false;
    b.m_lostAtMs = 0;
    b.m_engaged = true;
    b.m_acquiredAtMs = b.m_refreshTimeMs;
    b.m_inRange = true;
    b.m_restPitchUnset = true;
    if (MoePhysicsBody* barrel = &static_cast<MATurret*>(owner)->barrelBody(); barrel != nullptr)
        barrel->setSteerToAngle(true);
}

// MA 0x001a5b00 MATurretSpotlightState::OnUpdate: the attack's tracking
// (MA 0x001a5330) without the rest pitch: the barrel pitches straight at the
// target's position (the pitch rounded, then kept within Max and Min Pitch),
// it locks within 1 degree, and locked, with the target within the barrel's
// range and 1 degree and a line of fire from the barrel's muzzle (when it
// has a node), the loadout plays the group's effect (the beam) instead of
// firing. There is no first-shot delay and no body check.
void MATurretSpotlightState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MATurretAIBrain& b = *static_cast<MATurretAIBrain*>(brain);
    MAMover* owner = ai_state::owner(brain);
    MACorporal* target = asCorporal(b.m_target);
    if (target == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    if (!keepTracking(b, target, owner, false) || !b.m_aiming)
        return;

    MoePhysicsBody* ob = owner->physicsBody();
    MoePhysicsBody* tb = target->physicsBody();
    if (ob == nullptr || tb == nullptr) // OpenMA: the original reads both bodies without asking
        return;
    const Vec3& op = ob->state().position;
    const Vec3& tp = tb->state().position;
    const Vec3 toTarget{f(X87(tp.x) - op.x), f(X87(tp.y) - op.y), f(X87(tp.z) - op.z)}; // [esp+0x10]
    const TrackingFrames frames = trackingFrames(owner, toTarget, b.m_lockedDir);
    const Vec3 at = tp; // [esp+0x40]

    float pitchTarget = 0.0f; // [esp+0x6c]
    if (SceneNode* barrelNode = static_cast<const MATurret*>(owner)->barrelNode(); barrelNode != nullptr) {
        const Vec3 from = barrelNode->worldPosition();
        const Vec3 level{f(X87(at.x) - from.x), 0.0f, f(X87(at.z) - from.z)};
        const float rise = f(X87(at.y) - from.y);
        const float across = f(engine::vec3Length(level));
        const X87 pitch = math::atan2(-rise, across) * kRadToDeg;
        pitchTarget = f(pitch);
        if (pitch > static_cast<const MATurret*>(owner)->maxPitch()) // the unrounded value
            pitchTarget = static_cast<const MATurret*>(owner)->maxPitch();
        if (pitchTarget < static_cast<const MATurret*>(owner)->minPitch())
            pitchTarget = static_cast<const MATurret*>(owner)->minPitch();
    }

    if (!b.m_locked) {
        if (MAWpnGrp::inArc(target, owner, f(X87(static_cast<const MATurret*>(owner)->turretArc()) * kHalf)))
            setTurretHeading(owner, frames.inParent);
        else
            setTurretRest(owner);
        setBarrelPitch(owner, pitchTarget);
        if (math::abs(f(math::atan2(frames.inFrame.x, frames.inFrame.z) * kRadToDeg)) <= kOnTarget) {
            b.m_lockedDir = toTarget;
            b.m_locked = true;
        }
        return;
    }

    const float targetingArc = static_cast<const MATurret*>(owner)->acquireArc();
    const X87 offLock = math::abs(f(math::atan2(frames.lockedInFrame.x, frames.lockedInFrame.z) * kRadToDeg));
    if (!(X87(targetingArc) * kHalf >= offLock)) {
        b.m_aiming = false;
        b.m_locked = false;
        b.m_acquiredAtMs = b.m_refreshTimeMs;
    } else {
        setTurretHeading(owner, frames.inParent);
        setBarrelPitch(owner, pitchTarget);
    }

    MoeEntity* group = static_cast<MAAIBrain*>(brain)->selectWeaponGroup(); // slot 8
    if (group == nullptr)
        return;
    const float range = asBarrel(asWpnGrp(group)->barrel())->range();
    if (!(engine::vec3Length(toTarget) < range))
        return;
    if (!(math::abs(f(MAWpnGrp::headingOf(frames.inFrame) * kRadToDeg)) <= kOnTarget))
        return;
    if (asWpnGrp(group)->updateBayNode() != nullptr) {
        const Vec3 muzzle = asWpnGrp(group)->updateBayNode()->worldPosition();
        if (!MAWpnGrp::hasLineOfFire(muzzle, at, owner, target, 2))
            return;
    }
    (void)MAWeaponLoadout::fireGroupEffect(group, false, 3u, 1.0f);
}

// MA 0x001a5190 MATurretSpotlightState::OnExit
void MATurretSpotlightState::onExit(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onExit(machine, brain); // MA 0x00011b40, the shared no-op
    static_cast<MATurretAIBrain*>(brain)->m_engaged = false;
    if (MAMover* owner = ai_state::owner(brain); owner != nullptr)
        setTurretRest(owner);
}

// MA 0x001a51d0 MATurretSpotlightState::CanRun
bool MATurretSpotlightState::canRun(MoeAIBrainRoot* brain) {
    if (!MoeAIState::canRun(brain))
        return false;
    MATurretAIBrain& b = *static_cast<MATurretAIBrain*>(brain);
    MAMover* owner = ai_state::owner(brain);
    if (owner == nullptr) // OpenMA: the original reads the owner without asking
        return b.m_engaged;
    askIsTurret(owner);
    if (b.m_target != nullptr &&
        MAWpnGrp::inRange(asCorporal(b.m_target), owner, static_cast<const MATurret*>(owner)->turretRadius(),
                          false))
        return true;
    return b.m_engaged;
}

// --- MATurretSpotlightPatrolState --------------------------------------------------------------

// MA 0x001a5240 MATurretSpotlightPatrolState::MATurretSpotlightPatrolState
MATurretSpotlightPatrolState::MATurretSpotlightPatrolState() : MoeAIState("Turret Spotlight Patrol") {}

// MA 0x001a6010 MATurretSpotlightPatrolState::`scalar deleting destructor'
// MA 0x001a5260 MATurretSpotlightPatrolState::~MATurretSpotlightPatrolState
MATurretSpotlightPatrolState::~MATurretSpotlightPatrolState() = default;

// MA 0x001a6030 MATurretSpotlightPatrolState::OnEnter
void MATurretSpotlightPatrolState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    MAMover* owner = ai_state::owner(brain);
    MoePhysicsBody* barrel = owner != nullptr ? &static_cast<MATurret*>(owner)->barrelBody() : nullptr;
    if (barrel == nullptr) // OpenMA: the original reads the turret without asking
        return;
    float pitch = barrel->state().pitch; // turret +0x688
    if (pitch > static_cast<const MATurret*>(owner)->maxPitch())
        pitch = static_cast<const MATurret*>(owner)->maxPitch();
    if (pitch < static_cast<const MATurret*>(owner)->minPitch())
        pitch = static_cast<const MATurret*>(owner)->minPitch();
    barrel->setSteerToAngle(true);
    barrel->state().pitch = pitch;
    if (MoePhysicsBody* turret = &static_cast<MATurret*>(owner)->turretBody(); turret != nullptr)
        turret->setSteerToAngle(false);
}

// MA 0x001a5270 MATurretSpotlightPatrolState::OnUpdate
void MATurretSpotlightPatrolState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAMover* owner = ai_state::owner(brain);
    MoePhysicsBody* turret = owner != nullptr ? &static_cast<MATurret*>(owner)->turretBody() : nullptr;
    if (turret != nullptr) // OpenMA: the original reads the turret without asking
        turret->setTurnPercent(kFullTurn, 0, 0, true);
}

// MA 0x001a52a0 MATurretSpotlightPatrolState::OnExit
void MATurretSpotlightPatrolState::onExit(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MAMover* owner = ai_state::owner(brain);
    if (MoePhysicsBody* turret = owner != nullptr ? &static_cast<MATurret*>(owner)->turretBody() : nullptr;
        turret != nullptr)
        turret->setSteerToAngle(true);
    MoeAIState::onExit(machine, brain); // MA 0x00011b40, the shared no-op
}

// MA 0x001a1460 MAPatrolStateCommon::CanRun
bool MATurretSpotlightPatrolState::canRun(MoeAIBrainRoot* brain) {
    return MAPatrolStateCommon::canRun(*this, brain);
}

} // namespace ma::game
