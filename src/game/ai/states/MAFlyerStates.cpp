#include "game/ai/states/MAFlyerStates.h"

#include "core/Geometry.h"
#include "core/Math.h"
#include "core/Scalar.h"
#include "engine/ai/MoePath.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAAIGroup.h"
#include "game/ai/MAFlyerAIBrain.h"
#include "game/ai/MAPathDB.h"
#include "game/ai/states/MAStateCommon.h"
#include "game/entity/MADummyObj.h"
#include "game/mech/MAMover.h"
#include "game/units/MAFlyer.h"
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

namespace {

float f(X87 v) {
    return static_cast<float>(v);
}

// The constants of MAFlyerAttackState::OnUpdate.
constexpr float kPercent = 0.01f;                                 // MA 0x002f5c84
constexpr float kStopped = std::bit_cast<float>(0x3951b717u);     // 2.0e-4f, MA 0x002eba28
constexpr float kInRange = 0.9f;                                  // MA 0x002fc334
constexpr float kRadToDeg = 57.295776f;                           // MA 0x002f6cc0 (0x42652ee0)
constexpr float kFiringArc = 30.0f;                               // MA 0x002e9550
constexpr float kMaxEngage = 300.0f;                              // MA 0x00304730
constexpr float kPassRange = 0.8f;                                // MA 0x002fcba8
constexpr float kOvershoot = 0.7f;                                // MA 0x002eba1c
constexpr float kAbove = 25.0f;                                   // MA 0x002fd4d8
constexpr float kHighAbove = 40.0f;                               // MA 0x002fc344
constexpr float kPastAlignment = 0.85f;                           // MA 0x0031289c
constexpr float kCircleRange = 150.0f;                            // MA 0x00312b60
constexpr float kFacingTarget = 0.95f;                            // MA 0x002fda10
constexpr float kCircleSeconds = 6.0f;                            // MA 0x0034e18c
constexpr float kHalfPi = std::bit_cast<float>(0x3fc90fdbu);      // MA 0x002ebc70
constexpr float kMinusHalfPi = std::bit_cast<float>(0xbfc90fdbu); // MA 0x002f89d8
constexpr float kLandedEffects = 2.0f;                            // MA 0x002eaa64
constexpr float kTakeOffAltitude = 500.0f;                        // push 0x43fa0000
constexpr float kLandAltitude = -1500.0f;                         // push 0xc4bb8000
static_assert(std::bit_cast<std::uint32_t>(kRadToDeg) == 0x42652ee0u);

X87 gameTime() {
    return engine::gameTimer().gameTime(); // 0x364610
}

// The flyer's MAFlyer attributes read by IsKindOf-checked casts: the
// original asks MoeEntity::IsKindOf(MAFlyer) (MA 0x0006d630) and drops the
// answer.
void askIsFlyer(MAMover* owner) {
    (void)owner->isKindOf(engine::classId("MAFlyer"));
}

} // namespace

// --- MAFlyerPatrolState ------------------------------------------------------------------------

// MA 0x001a13a0 MAFlyerPatrolState::MAFlyerPatrolState
MAFlyerPatrolState::MAFlyerPatrolState() : MoeAIState("Flyer Patrol") {}

// MA 0x001a16b0 MAFlyerPatrolState::`scalar deleting destructor'
// MA 0x001a13c0 MAFlyerPatrolState::~MAFlyerPatrolState
MAFlyerPatrolState::~MAFlyerPatrolState() = default;

// MA 0x001a13d0 MAFlyerPatrolState::OnEnter: the waypoint route, else the
// road, else hold (mode 5).
void MAFlyerPatrolState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    if (!static_cast<MAAIBrain*>(brain)->setMoveMode(2, 3) &&
        !static_cast<MAAIBrain*>(brain)->setMoveMode(0, 3))
        static_cast<MAAIBrain*>(brain)->setMoveMode(5, 3);
}

// MA 0x001a1410 MAFlyerPatrolState::OnUpdate
void MAFlyerPatrolState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAMover* owner = ai_state::owner(brain);
    if (static_cast<MAFlyerAIBrain*>(brain)->m_body == nullptr ||
        owner == nullptr) // OpenMA: also without an owner
        return;
    askIsFlyer(owner);
    static_cast<MAFlyerAIBrain*>(brain)->setHeight(static_cast<const MAFlyer*>(owner)->defaultHeight(), true,
                                                   true);
    static_cast<MAAIBrain*>(brain)->applyLocomotion(false, false, 0.0f);
}

// MA 0x001a1460 MAPatrolStateCommon::CanRun
bool MAFlyerPatrolState::canRun(MoeAIBrainRoot* brain) {
    return MAPatrolStateCommon::canRun(*this, brain);
}

// --- MAFlyerDefendState ------------------------------------------------------------------------

// MA 0x001a1480 MAFlyerDefendState::MAFlyerDefendState
MAFlyerDefendState::MAFlyerDefendState() : MoeAIState("Flyer Defend") {}

// MA 0x001a16d0 MAFlyerDefendState::`scalar deleting destructor'
// MA 0x001a14a0 MAFlyerDefendState::~MAFlyerDefendState
MAFlyerDefendState::~MAFlyerDefendState() = default;

// MA 0x001a14b0 MAFlyerDefendState::OnEnter: the waypoint route, else hold
// (mode 5); then the Defend behaviour's orders as MADefendStateCommon takes
// them.
void MAFlyerDefendState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    if (!static_cast<MAAIBrain*>(brain)->setMoveMode(2, 3))
        static_cast<MAAIBrain*>(brain)->setMoveMode(5, 3);
    MADefendStateCommon::takeOrders(brain, brain->m_owner);
}

// MA 0x001a1550 MAFlyerDefendState::OnUpdate: the defence ends when the
// defended entity is gone.
void MAFlyerDefendState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAFlyerAIBrain& b = *static_cast<MAFlyerAIBrain*>(brain);
    MAMover* owner = ai_state::owner(brain);
    if (b.m_body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsFlyer(owner);
    if (ai_state::findByUid(owner, b.m_defendUid) == nullptr)
        b.m_defending = false;
    static_cast<MAFlyerAIBrain*>(brain)->setHeight(static_cast<const MAFlyer*>(owner)->defaultHeight(), true,
                                                   true);
    static_cast<MAAIBrain*>(brain)->applyLocomotion(false, false, 0.0f);
}

// MA 0x001a6290 MADefendStateCommon::CanRun
bool MAFlyerDefendState::canRun(MoeAIBrainRoot* brain) {
    return MADefendStateCommon::canRun(*this, brain);
}

// --- MAFlyerFollowState ------------------------------------------------------------------------

// MA 0x001a15c0 MAFlyerFollowState::MAFlyerFollowState
MAFlyerFollowState::MAFlyerFollowState() : MoeAIState("Flyer Follow") {}

// MA 0x001a16f0 MAFlyerFollowState::`scalar deleting destructor'
// MA 0x001a15e0 MAFlyerFollowState::~MAFlyerFollowState
MAFlyerFollowState::~MAFlyerFollowState() = default;

// MA 0x001a6310 MAFollowStateCommon::OnEnter
void MAFlyerFollowState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MAFollowStateCommon::onEnter(*this, machine, brain);
}

// MA 0x001a29a0 MAFlyerFollowState::OnUpdate: ai_state::followUpdate with
// the owner, airborne (no ground checks).
void MAFlyerFollowState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAMover* owner = ai_state::owner(brain);
    if (static_cast<MAFlyerAIBrain*>(brain)->m_body == nullptr ||
        owner == nullptr) // OpenMA: also without an owner
        return;
    askIsFlyer(owner);
    ai_state::followUpdate(brain, owner, false);
}

// MA 0x001a15f0 MAFollowStateCommon::OnExit
void MAFlyerFollowState::onExit(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MAFollowStateCommon::onExit(*this, machine, brain);
}

// MA 0x001a63a0 MAFollowStateCommon::CanRun
bool MAFlyerFollowState::canRun(MoeAIBrainRoot* brain) {
    return MAFollowStateCommon::canRun(*this, brain);
}

// --- MAFlyerAttackState ------------------------------------------------------------------------

// MA 0x001a1710 MAFlyerAttackState::MAFlyerAttackState
MAFlyerAttackState::MAFlyerAttackState() : MoeAIState("Flyer Attack") {
    m_priority = 0;
}

// MA 0x001a1730 MAFlyerAttackState::`scalar deleting destructor'
// MA 0x001a1610 MAFlyerAttackState::~MAFlyerAttackState
MAFlyerAttackState::~MAFlyerAttackState() = default;

// MA 0x001a1620 MAFlyerAttackState::OnEnter
void MAFlyerAttackState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
}

// MA 0x001a1750 MAFlyerAttackState::OnUpdate. With a target the flyer turns
// towards it (the heading from the direction in its node's parent's frame),
// and with a weapon in range (0.9 of the weapon's range), the target within
// 30 degrees of its nose and a line of fire from the barrel it fires (a
// "Slow To Fire" flyer only after Min Time At Fire Speed at or below Max
// Fire Speed percent of its speed). Then its manoeuvre (+0x1b4):
//
//   1 an attack pass: started out of range or after modes 0, 2, 4 (towards a
//     point beyond the target, engage * 0.7 farther than it, the engage
//     radius capped at 300); once past the target (the pass direction and
//     the start-to-target direction within 0.85) it flies on beyond it;
//     turned away and within 150 it climbs back (mode 0 at 135 ahead when
//     it has stopped), farther it starts circling;
//   3 circling: a quarter turn to a random side at the engage radius,
//     climbing 40 above its altitude, until it faces the aim point (0.95)
//     or 6 s have passed (then mode 0 at 35 from the target);
//   5 hovering where it is (a Slow To Fire flyer whose Max Fire Speed is 0);
//   0, 2 35 or 75 from the target on its side, 4 the road map's path or 30
//     towards the target (not reached from here: the mode is 1, 3 or 5 when
//     the switch runs).
//
// Out of [25, 40] above the brain's altitude it sets its altitude 25 above
// the target. A Defend leash keeps the goal within the defended entity's
// radius. The locomotion runs at the fire speed while slowing to fire.
void MAFlyerAttackState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    bool slowToFire = false; // [esp+0x1f]
    float fireSpeed = 0.0f;  // [esp+0x40]
    // [esp+0x10], the original's scratch vector: the leash below measures
    // from it even when the defended entity is gone (then it holds whatever
    // the code before left there; without a target, uninitialised stack,
    // which OpenMA makes zero).
    Vec3 scratch;
    MAFlyerAIBrain& b = *static_cast<MAFlyerAIBrain*>(brain);
    MAMover* owner = ai_state::owner(brain);
    if (b.m_body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsFlyer(owner);

    MACorporal* target = asCorporal(b.m_target);
    MoePhysicsBody* ob = owner->physicsBody();
    MoePhysicsBody* tb = target != nullptr ? target->physicsBody() : nullptr;
    // OpenMA: the original reads both bodies without asking; a corporal
    // always has one.
    if (target != nullptr && ob != nullptr && tb != nullptr) {
        const Vec3& op = ob->state().position;
        const Vec3& tp = tb->state().position;
        const Vec3 toTarget{f(X87(tp.x) - op.x), f(X87(tp.y) - op.y), f(X87(tp.z) - op.z)};
        engine::SceneNode* node = owner->sceneNode();
        const Vec3 inParent =
            MAWpnGrp::worldToLocalDirection(toTarget, node != nullptr ? node->parent() : nullptr);
        const Vec3 inNode = MAWpnGrp::worldToLocalDirection(toTarget, node);
        scratch = inNode;
        Vec3 aim;                    // [esp+0x78]
        target->getTargetPoint(aim); // slot 36
        ob->setTargetFromDirection(0, inParent, true, 1.0f);

        MoeEntity* loadout = owner->weaponLoadout(); // +0xbc
        MoeEntity* group = nullptr;
        float range = 0.0f; // [esp+0x20]
        if (loadout != nullptr) {
            group = asWeaponLoadout(loadout)->cursor();
            if (group != nullptr)
                range = asBarrel(asWpnGrp(group)->barrel())->range();
        }
        fireSpeed = f(X87(static_cast<const MAFlyer*>(owner)->maxFireSpeed()) * kPercent * ob->maxSpeed());
        const auto speed = static_cast<float>(ob->state().getSpeed());
        bool tooFast = math::abs(speed) > fireSpeed;
        if (math::abs(speed) < kStopped)
            tooFast = false;
        if (!b.m_wasSlow && !tooFast)
            b.m_slowSinceTime = f(gameTime());
        b.m_wasSlow = !tooFast;

        if (group != nullptr && MAWpnGrp::inRange(target, owner, f(X87(range) * kInRange), false)) {
            b.m_body->setThrottlePercent(0, true);
            const float heading = f(math::atan2(inNode.x, inNode.z) * kRadToDeg);
            if (math::abs(heading) <= kFiringArc) {
                engine::SceneNode* barrel = asWpnGrp(group)->updateBayNode();
                if (barrel == nullptr) {
                    (void)asWeaponLoadout(loadout)->setClassEffects(asWpnGrp(group)->fireClass(), 3u, false,
                                                                    1.0f);
                } else {
                    const Vec3 muzzle = barrel->worldPosition(); // [esp+0x30]
                    if (MAWpnGrp::hasLineOfFire(muzzle, aim, owner, target, 2)) {
                        bool fire = true;
                        if (static_cast<const MAFlyer*>(owner)->slowToFire()) {
                            slowToFire = true;
                            fire = b.m_wasSlow && !(static_cast<const MAFlyer*>(owner)->atSpeedTime() >
                                                    gameTime() - b.m_slowSinceTime);
                        }
                        if (fire)
                            (void)static_cast<MAAIBrain*>(brain)->fireAtTarget(muzzle, aim, group, target);
                    }
                }
            }
        }

        float engage = owner->engageRadius(); // [esp+0x3c]
        if (engage > kMaxEngage)
            engage = kMaxEngage;

        if (b.m_attackMode != 3) {
            if (!MAWpnGrp::inRange(target, owner, f(X87(owner->engageRadius()) * kPassRange), true))
                b.m_attackMode = 0;
            else if (slowToFire && static_cast<const MAFlyer*>(owner)->maxFireSpeed() < kStopped)
                b.m_attackMode = 5;
            if (b.m_attackMode != 1 && b.m_attackMode != 5) {
                // A new pass: beyond the target, engage * 0.7 farther.
                Vec3 v = tp - op; // MA 0x000300e0 Vec3::Sub
                v.y = 0.0f;
                const float reach = f(engine::vec3Length(v) + X87(engage) * kOvershoot);
                (void)v.normalize();
                b.m_attackMode = 1;
                v = Vec3{f(X87(v.x) * reach), f(X87(reach) * v.y), f(X87(v.z) * reach)};
                scratch = v;
                b.m_moveTarget = Vec3{f(X87(v.x) + op.x), f(X87(v.y) + op.y), f(X87(v.z) + op.z)};
                b.m_passStart = op;
                b.m_passTarget = tp;
                b.m_modeTime = f(gameTime());
            }
            // Out of [25, 40] above the brain's altitude: 25 above the target.
            const X87 above = X87(tp.y) - b.m_height;
            if ((above < kAbove || above > kHighAbove) && b.m_steering.m_lastHit == 0)
                static_cast<MAFlyerAIBrain*>(brain)->setHeight(f(X87(tp.y) + kAbove), false, true);
        }

        switch (b.m_attackMode) {
        case 0:
        case 2: {
            // 35 (mode 0) or 75 (mode 2) from the target on the flyer's side.
            Vec3 v = op - tp;
            v.y = 0.0f;
            Ray ray;
            ray.set(tp, v);
            b.m_moveTarget = ray.pointAt(b.m_attackMode == 0 ? 35.0f : 75.0f); // push 0x420c0000 / 0x42960000
            break;
        }
        case 1: {
            Vec3 v = tp - op; // [esp+0x24]
            v.y = 0.0f;
            Vec3 sincePass = tp - b.m_passStart;
            (void)sincePass.normalize();
            scratch = v;
            (void)scratch.normalize();
            const X87 along =
                (X87(sincePass.z) * scratch.z + X87(sincePass.y) * scratch.y) + X87(sincePass.x) * scratch.x;
            if (along > kPastAlignment) {
                // Still on the pass: fly on beyond the target.
                Ray ray;
                ray.set(tp, v);
                const float reach = f(engine::vec3Length(v) + X87(engage) * kOvershoot);
                b.m_moveTarget = ray.pointAt(reach);
                b.m_passTarget = tp;
            } else if (along < 0.0f) {
                // Turned away from the target.
                if (!(math::fastLength3(v.x, v.y, v.z) > kCircleRange) && b.m_blocker == 0 &&
                    b.m_steering.m_lastHit == 0 && !b.m_lowObstacle) {
                    if (b.m_body->state().getSpeed() == 0.0f) {
                        b.m_attackMode = 0;
                        Vec3 w = tp - op;
                        w.y = 0.0f;
                        Ray ray;
                        ray.set(op, w);
                        b.m_moveTarget = ray.pointAt(135.0f); // push 0x43070000
                    }
                } else {
                    // Start circling: a quarter turn to a random side.
                    b.m_attackMode = 3;
                    b.m_modeTime = f(gameTime());
                    ob->getForward(scratch);
                    b.m_passTarget = scratch;
                    b.m_circleLeft = (engine::statics::randomB().next() & 1u) != 0; // MA 0x001f6fa0, 0x5254c8
                    const float side = b.m_circleLeft ? 1.0f : -1.0f; // MA 0x002e8dc0, 0x002e8dc4
                    scratch = Vec3{f(X87(scratch.x) * engage), f(X87(scratch.y) * engage),
                                   f(X87(scratch.z) * engage)};
                    scratch = rotateY(scratch, f(X87(side) * kHalfPi));
                    const Vec3& bp = b.m_body->state().position;
                    b.m_moveTarget =
                        Vec3{f(X87(scratch.x) + bp.x), f(X87(scratch.y) + bp.y), f(X87(scratch.z) + bp.z)};
                    b.m_circleTurning = false;
                    static_cast<MAFlyerAIBrain*>(brain)->setHeight(f(X87(b.m_height) + kHighAbove), false,
                                                                   true);
                }
            }
            break;
        }
        case 3: {
            Vec3 forward; // [esp+0xc0]
            ob->getForward(forward);
            const float alignment =
                f((X87(forward.z) * b.m_passTarget.z + X87(forward.y) * b.m_passTarget.y) +
                  X87(forward.x) * b.m_passTarget.x); // [esp+0x68]
            float side = 1.0f;                        // [esp+0x20]
            if (!b.m_circleLeft)
                side = -1.0f;
            scratch = Vec3{f(X87(aim.x) - op.x), 0.0f, f(X87(aim.z) - op.z)};
            (void)scratch.normalize();
            Vec3 nose; // [esp+0xd8]
            ob->getForward(nose);
            const X87 facing = (X87(scratch.z) * nose.z + X87(scratch.y) * nose.y) + X87(scratch.x) * nose.x;
            if (facing > kFacingTarget || X87(kCircleSeconds) + b.m_modeTime < gameTime()) {
                // Out of the circle: 35 from the target on the flyer's side.
                b.m_attackMode = 0;
                Vec3 v = op - tp;
                v.y = 0.0f;
                Ray ray;
                ray.set(tp, v);
                b.m_moveTarget = ray.pointAt(35.0f);
            } else if (b.m_circleTurning) {
                ob->getForward(scratch);
                scratch =
                    Vec3{f(X87(scratch.x) * engage), f(X87(scratch.y) * engage), f(X87(scratch.z) * engage)};
                scratch = rotateY(scratch, f(X87(side) * kMinusHalfPi));
                const Vec3& bp = b.m_body->state().position;
                b.m_moveTarget =
                    Vec3{f(X87(scratch.x) + bp.x), f(X87(scratch.y) + bp.y), f(X87(scratch.z) + bp.z)};
            } else if (alignment < kOvershoot) {
                b.m_circleTurning = true;
            }
            break;
        }
        case 4: {
            // The road map's path to the target, else 30 towards it.
            bool direct = true;
            if (b.m_moveMode == 1) {
                if (b.m_pathDone)
                    static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
                direct = false;
            } else if (b.m_pathDb != nullptr) {
                if (engine::MoePathGraph* graph = b.m_pathDb->graph(1); graph != nullptr) {
                    engine::MoePathNode* start = graph->findNearestNode(b.m_body->state().position, 1, 30.0f);
                    engine::MoePathNode* goal = graph->findNearestNode(tp, 1, 30.0f);
                    b.m_path.m_graph = graph;
                    b.m_path.compute(start, goal, 1.0f);
                    if (static_cast<MAAIBrain*>(brain)->setMoveMode(1, 3))
                        direct = false;
                    else
                        static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
                }
            }
            if (direct) {
                const Vec3 v = tp - op; // [esp+0x24]
                Ray ray;
                ray.set(op, v);
                b.m_moveTarget = ray.pointAt(30.0f); // push 0x41f00000
            }
            break;
        }
        case 5:
            static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
            b.m_moveTarget = op;
            break;
        default:
            break;
        }
    }

    // The Defend leash: the goal kept within the radius around the defended
    // entity.
    if (b.m_defending) {
        MoeEntity* defended = ai_state::findByUid(owner, b.m_defendUid);
        if (defended == nullptr) {
            b.m_defending = false;
        } else if (MACorporal* corporal = asCorporal(defended);
                   corporal != nullptr && corporal->physicsBody() != nullptr) {
            // OpenMA: the original reads any entity's +0xa0 as its body.
            scratch = corporal->physicsBody()->state().position;
        }
        const X87 dx = X87(b.m_moveTarget.x) - scratch.x;
        const X87 dy = X87(b.m_moveTarget.y) - scratch.y;
        const X87 dz = X87(b.m_moveTarget.z) - scratch.z;
        if (math::sqrtClamped(f((dz * dz + dy * dy) + dx * dx)) > b.m_defendRadius) {
            const Vec3 out{f(X87(b.m_moveTarget.x) - scratch.x), f(X87(b.m_moveTarget.y) - scratch.y),
                           f(X87(b.m_moveTarget.z) - scratch.z)};
            Ray ray;
            ray.set(scratch, out);
            b.m_moveTarget = ray.pointAt(b.m_defendRadius);
        }
    }

    const float speed = slowToFire ? fireSpeed : 0.0f;
    if (b.m_attackMode == 1 || b.m_attackMode == 3)
        static_cast<MAAIBrain*>(brain)->applyLocomotion(true, true, speed);
    else
        static_cast<MAAIBrain*>(brain)->applyLocomotion(false, true, speed);
}

// MA 0x001a2660 MAFlyerAttackState::CanRun: not while following; under an
// MAAttack behaviour with a scripted target, that target; otherwise a
// target that is not hidden by a cloak, within the engage radius
// (horizontally), or, while this state runs, within the disengage radius,
// and a weapon group to fire.
bool MAFlyerAttackState::canRun(MoeAIBrainRoot* brain) {
    MAFlyerAIBrain& b = *static_cast<MAFlyerAIBrain*>(brain);
    MAMover* owner = ai_state::owner(brain);
    if (!MoeAIState::canRun(brain) || b.m_body == nullptr ||
        owner == nullptr) // OpenMA: also without an owner
        return false;
    askIsFlyer(owner);
    if (b.m_following)
        return false;
    if (b.m_group != nullptr) {
        MoeEntity* behavior = static_cast<const MAAIGroup*>(b.m_group)->behavior();
        if (behavior != nullptr && behavior->isExactly(engine::classId("MAAttack"))) {
            if (MACorporal* scripted = asCorporal(static_cast<MAAIBrain*>(brain)->scriptedAttackTarget());
                scripted != nullptr) {
                (void)static_cast<MAAIBrain*>(brain)->selectWeaponGroup(); // slot 8, its answer dropped
                b.m_target = scripted;
                return true;
            }
        }
    }
    if (b.m_target == nullptr)
        return false;
    const bool attacking = brain->currentSubState() == this;
    if (MAWpnGrp::isTargetCloaked(owner, b.m_target))
        return false;
    if (MAWpnGrp::inRange(asCorporal(b.m_target), owner, owner->engageRadius(), true) &&
        static_cast<MAAIBrain*>(brain)->selectWeaponGroup() != nullptr)
        return true;
    return attacking && MAWpnGrp::inRange(asCorporal(b.m_target), owner, owner->disengageRadius(), false) &&
           static_cast<MAAIBrain*>(brain)->selectWeaponGroup() != nullptr;
}

// --- MAFlyerDropshipLandingState ---------------------------------------------------------------

// MA 0x001a1640 MAFlyerDropshipLandingState::MAFlyerDropshipLandingState
MAFlyerDropshipLandingState::MAFlyerDropshipLandingState() : MoeAIState("Flyer Dropship Landing") {}

// MA 0x001a2780 MAFlyerDropshipLandingState::`scalar deleting destructor'
// MA 0x001a1660 MAFlyerDropshipLandingState::~MAFlyerDropshipLandingState
MAFlyerDropshipLandingState::~MAFlyerDropshipLandingState() = default;

// MA 0x001a27a0 MAFlyerDropshipLandingState::OnEnter: the waypoint route,
// else the road, else hold where it is (mode 4, the goal its position).
void MAFlyerDropshipLandingState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    if (static_cast<MAAIBrain*>(brain)->setMoveMode(2, 3) ||
        static_cast<MAAIBrain*>(brain)->setMoveMode(0, 3))
        return;
    static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
    MAFlyerAIBrain& b = *static_cast<MAFlyerAIBrain*>(brain);
    if (b.m_body != nullptr) // OpenMA: the original reads the body without asking
        b.m_moveTarget = b.m_body->state().position;
}

// MA 0x001a2800 MAFlyerDropshipLandingState::OnUpdate: the loadout's class 3
// effects (the thrusters) follow the landing: on (0, then 1) in the air,
// off (2) once it has stood 2 s on the ground. The altitude (SetAltitude
// adds the ground and keeps a floor) goes to 500 when +0x447 is set, to the
// waypoint's height when there is one, and to -1500 (as low as it allows)
// when +0x445 or +0x446 is set.
void MAFlyerDropshipLandingState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAFlyerAIBrain& b = *static_cast<MAFlyerAIBrain*>(brain);
    MAMover* owner = ai_state::owner(brain);
    if (b.m_body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsFlyer(owner);
    MoePhysicsBody* ob = owner->physicsBody();
    MoeEntity* loadout = owner->weaponLoadout(); // +0xbc
    if (ob != nullptr) {                         // OpenMA: the original reads the body without asking
        if (!ob->isAirborne(ob->state())) {
            if (loadout != nullptr) {
                if (ob->isAirborne(ob->prevState()))
                    b.m_modeTime = f(gameTime()); // touched down this step
                if (b.m_thrustersOn && gameTime() < X87(b.m_modeTime) + kLandedEffects) {
                    (void)asWeaponLoadout(loadout)->setClassEffects(3, 1u, true, 1.0f);
                } else {
                    (void)asWeaponLoadout(loadout)->setClassEffects(3, 2u, true, 1.0f);
                    b.m_thrustersOn = false;
                }
            }
        } else if (loadout != nullptr) {
            if (b.m_thrustersOn) {
                (void)asWeaponLoadout(loadout)->setClassEffects(3, 1u, true, 1.0f);
            } else {
                (void)asWeaponLoadout(loadout)->setClassEffects(3, 0u, true, 1.0f);
                b.m_thrustersOn = true;
            }
        }
    }
    if (static_cast<const MAFlyer*>(owner)->orderTakeOff())
        static_cast<MAFlyerAIBrain*>(brain)->setHeight(kTakeOffAltitude, true, false);
    if (b.m_waypoint != nullptr)
        static_cast<MAFlyerAIBrain*>(brain)->setHeight(static_cast<MADummyObj*>(b.m_waypoint)->position().y,
                                                       true, true); // slot 24
    if (static_cast<const MAFlyer*>(owner)->orderLand() || static_cast<const MAFlyer*>(owner)->orderCrash())
        static_cast<MAFlyerAIBrain*>(brain)->setHeight(kLandAltitude, true, false);
    static_cast<MAAIBrain*>(brain)->applyLocomotion(false, false, 0.0f);
}

// MA 0x001a1670 MAFlyerDropshipLandingState::CanRun
bool MAFlyerDropshipLandingState::canRun(MoeAIBrainRoot* brain) {
    MAMover* owner = ai_state::owner(brain);
    if (!MoeAIState::canRun(brain) || static_cast<MAFlyerAIBrain*>(brain)->m_body == nullptr ||
        owner == nullptr)
        return false; // OpenMA: also without an owner
    askIsFlyer(owner);
    return static_cast<const MAFlyer*>(owner)->isDropShip();
}

} // namespace ma::game
