#include "game/ai/states/MAFlyerStates.h"

#include "core/Geometry.h"
#include "core/Scalar.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/states/G42Pending.h"
#include "game/ai/states/MAStateCommon.h"
#include "game/entity/MADummyObj.h"
#include "game/mech/MAMover.h"

#include <bit>
#include <cstdint>

namespace ma::game {

using engine::MoeAIBrainRoot;
using engine::MoeAIState;
using engine::MoeAIStateMachine;
using engine::MoeEntity;
using engine::MoePhysicsBody;
using namespace g42_pending;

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
    if (!MAAIBrain_setMoveMode(brain, 2, 3) && !MAAIBrain_setMoveMode(brain, 0, 3))
        MAAIBrain_setMoveMode(brain, 5, 3);
}

// MA 0x001a1410 MAFlyerPatrolState::OnUpdate
void MAFlyerPatrolState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAMover* owner = ai_state::owner(brain);
    if (MAAIBrain_fields(brain).body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsFlyer(owner);
    MAFlyerAIBrain_setAltitude(brain, MAFlyer_defaultHeight(owner), true, true);
    MAAIBrain_applyLocomotion(brain, 0, 0, 0.0f);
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
    if (!MAAIBrain_setMoveMode(brain, 2, 3))
        MAAIBrain_setMoveMode(brain, 5, 3);
    MADefendStateCommon::takeOrders(brain, brain->m_owner);
}

// MA 0x001a1550 MAFlyerDefendState::OnUpdate: the defence ends when the
// defended entity is gone.
void MAFlyerDefendState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAAIBrainFields& b = MAAIBrain_fields(brain);
    MAMover* owner = ai_state::owner(brain);
    if (b.body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsFlyer(owner);
    if (ai_state::findByUid(owner, b.defendUid) == nullptr)
        b.defending = false;
    MAFlyerAIBrain_setAltitude(brain, MAFlyer_defaultHeight(owner), true, true);
    MAAIBrain_applyLocomotion(brain, 0, 0, 0.0f);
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
    if (MAAIBrain_fields(brain).body == nullptr || owner == nullptr) // OpenMA: also without an owner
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
    MAAIBrain_setMoveMode(brain, 4, 3);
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
    MAAIBrainFields& b = MAAIBrain_fields(brain);
    MAMover* owner = ai_state::owner(brain);
    if (b.body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsFlyer(owner);

    MACorporal* target = b.target;
    MoePhysicsBody* ob = owner->physicsBody();
    MoePhysicsBody* tb = target != nullptr ? target->physicsBody() : nullptr;
    // OpenMA: the original reads both bodies without asking; a corporal
    // always has one.
    if (target != nullptr && ob != nullptr && tb != nullptr) {
        const Vec3& op = ob->state().position;
        const Vec3& tp = tb->state().position;
        const Vec3 toTarget{f(X87(tp.x) - op.x), f(X87(tp.y) - op.y), f(X87(tp.z) - op.z)};
        engine::SceneNode* node = owner->sceneNode();
        const Vec3 inParent = toNodeFrame(toTarget, node != nullptr ? node->parent() : nullptr);
        const Vec3 inNode = toNodeFrame(toTarget, node);
        scratch = inNode;
        Vec3 aim;                    // [esp+0x78]
        target->getTargetPoint(aim); // slot 36
        ob->setTargetFromDirection(0, inParent, true, 1.0f);

        MoeEntity* loadout = owner->weaponLoadout(); // +0xbc
        MoeEntity* group = nullptr;
        float range = 0.0f; // [esp+0x20]
        if (loadout != nullptr) {
            group = MAWeaponLoadout_currentGroup(loadout);
            if (group != nullptr)
                range = MABarrel_range(MAWpnGrp_barrel(group));
        }
        fireSpeed = f(X87(MAFlyer_maxFireSpeed(owner)) * kPercent * ob->maxSpeed());
        const auto speed = static_cast<float>(ob->state().getSpeed());
        bool tooFast = math::abs(speed) > fireSpeed;
        if (math::abs(speed) < kStopped)
            tooFast = false;
        if (!b.slow && !tooFast)
            b.slowSince = f(gameTime());
        b.slow = !tooFast;

        if (group != nullptr && isWithinRange(target, owner, f(X87(range) * kInRange), false)) {
            b.body->setThrottlePercent(0, true);
            const float heading = f(math::atan2(inNode.x, inNode.z) * kRadToDeg);
            if (math::abs(heading) <= kFiringArc) {
                engine::SceneNode* barrel = MAWpnGrp_updateBarrel(group);
                if (barrel == nullptr) {
                    MAWeaponLoadout_setClassEffects(loadout, MAWpnGrp_index(group), 3, false, 1.0f);
                } else {
                    const Vec3 muzzle = barrel->worldPosition(); // [esp+0x30]
                    if (MAWpnGrp_hasLineOfFire(muzzle, aim, owner, target, 2)) {
                        bool fire = true;
                        if (MAFlyer_slowToFire(owner)) {
                            slowToFire = true;
                            fire = b.slow && !(MAFlyer_minTimeAtFireSpeed(owner) > gameTime() - b.slowSince);
                        }
                        if (fire)
                            MAAIBrain_fireAtTarget(brain, muzzle, aim, group, target);
                    }
                }
            }
        }

        float engage = owner->engageRadius(); // [esp+0x3c]
        if (engage > kMaxEngage)
            engage = kMaxEngage;

        if (b.attackMode != 3) {
            if (!isWithinRange(target, owner, f(X87(owner->engageRadius()) * kPassRange), true))
                b.attackMode = 0;
            else if (slowToFire && MAFlyer_maxFireSpeed(owner) < kStopped)
                b.attackMode = 5;
            if (b.attackMode != 1 && b.attackMode != 5) {
                // A new pass: beyond the target, engage * 0.7 farther.
                Vec3 v = tp - op; // MA 0x000300e0 Vec3::Sub
                v.y = 0.0f;
                const float reach = f(engine::vec3Length(v) + X87(engage) * kOvershoot);
                (void)v.normalize();
                b.attackMode = 1;
                v = Vec3{f(X87(v.x) * reach), f(X87(reach) * v.y), f(X87(v.z) * reach)};
                scratch = v;
                b.moveGoal = Vec3{f(X87(v.x) + op.x), f(X87(v.y) + op.y), f(X87(v.z) + op.z)};
                b.passStart = op;
                b.passTarget = tp;
                b.modeTime = f(gameTime());
            }
            // Out of [25, 40] above the brain's altitude: 25 above the target.
            const X87 above = X87(tp.y) - b.altitude;
            if ((above < kAbove || above > kHighAbove) && b.unknown80 == 0)
                MAFlyerAIBrain_setAltitude(brain, f(X87(tp.y) + kAbove), false, true);
        }

        switch (b.attackMode) {
        case 0:
        case 2: {
            // 35 (mode 0) or 75 (mode 2) from the target on the flyer's side.
            Vec3 v = op - tp;
            v.y = 0.0f;
            Ray ray;
            ray.set(tp, v);
            b.moveGoal = ray.pointAt(b.attackMode == 0 ? 35.0f : 75.0f); // push 0x420c0000 / 0x42960000
            break;
        }
        case 1: {
            Vec3 v = tp - op; // [esp+0x24]
            v.y = 0.0f;
            Vec3 sincePass = tp - b.passStart;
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
                b.moveGoal = ray.pointAt(reach);
                b.passTarget = tp;
            } else if (along < 0.0f) {
                // Turned away from the target.
                if (!(math::fastLength3(v.x, v.y, v.z) > kCircleRange) && b.unknown170 == 0 &&
                    b.unknown80 == 0 && !b.unknown1b8) {
                    if (b.body->state().getSpeed() == 0.0f) {
                        b.attackMode = 0;
                        Vec3 w = tp - op;
                        w.y = 0.0f;
                        Ray ray;
                        ray.set(op, w);
                        b.moveGoal = ray.pointAt(135.0f); // push 0x43070000
                    }
                } else {
                    // Start circling: a quarter turn to a random side.
                    b.attackMode = 3;
                    b.modeTime = f(gameTime());
                    ob->getForward(scratch);
                    b.passTarget = scratch;
                    b.circleLeft = (engine::statics::randomB().next() & 1u) != 0; // MA 0x001f6fa0, 0x5254c8
                    const float side = b.circleLeft ? 1.0f : -1.0f;               // MA 0x002e8dc0, 0x002e8dc4
                    scratch = Vec3{f(X87(scratch.x) * engage), f(X87(scratch.y) * engage),
                                   f(X87(scratch.z) * engage)};
                    engine::vec3RotateY(scratch, f(X87(side) * kHalfPi), scratch);
                    const Vec3& bp = b.body->state().position;
                    b.moveGoal =
                        Vec3{f(X87(scratch.x) + bp.x), f(X87(scratch.y) + bp.y), f(X87(scratch.z) + bp.z)};
                    b.circleTurning = false;
                    MAFlyerAIBrain_setAltitude(brain, f(X87(b.altitude) + kHighAbove), false, true);
                }
            }
            break;
        }
        case 3: {
            Vec3 forward; // [esp+0xc0]
            ob->getForward(forward);
            const float alignment = f((X87(forward.z) * b.passTarget.z + X87(forward.y) * b.passTarget.y) +
                                      X87(forward.x) * b.passTarget.x); // [esp+0x68]
            float side = 1.0f;                                          // [esp+0x20]
            if (!b.circleLeft)
                side = -1.0f;
            scratch = Vec3{f(X87(aim.x) - op.x), 0.0f, f(X87(aim.z) - op.z)};
            (void)scratch.normalize();
            Vec3 nose; // [esp+0xd8]
            ob->getForward(nose);
            const X87 facing = (X87(scratch.z) * nose.z + X87(scratch.y) * nose.y) + X87(scratch.x) * nose.x;
            if (facing > kFacingTarget || X87(kCircleSeconds) + b.modeTime < gameTime()) {
                // Out of the circle: 35 from the target on the flyer's side.
                b.attackMode = 0;
                Vec3 v = op - tp;
                v.y = 0.0f;
                Ray ray;
                ray.set(tp, v);
                b.moveGoal = ray.pointAt(35.0f);
            } else if (b.circleTurning) {
                ob->getForward(scratch);
                scratch =
                    Vec3{f(X87(scratch.x) * engage), f(X87(scratch.y) * engage), f(X87(scratch.z) * engage)};
                engine::vec3RotateY(scratch, f(X87(side) * kMinusHalfPi), scratch);
                const Vec3& bp = b.body->state().position;
                b.moveGoal =
                    Vec3{f(X87(scratch.x) + bp.x), f(X87(scratch.y) + bp.y), f(X87(scratch.z) + bp.z)};
            } else if (alignment < kOvershoot) {
                b.circleTurning = true;
            }
            break;
        }
        case 4: {
            // The road map's path to the target, else 30 towards it.
            bool direct = true;
            if (b.moveMode == 1) {
                if (b.unknown158)
                    MAAIBrain_setMoveMode(brain, 4, 3);
                direct = false;
            } else if (b.pathDb != nullptr) {
                if (engine::MoePathGraph* graph = MAPathDB_getGraph(b.pathDb, 1); graph != nullptr) {
                    engine::MoePathNode* start = graph->findNearestNode(b.body->state().position, 1, 30.0f);
                    engine::MoePathNode* goal = graph->findNearestNode(tp, 1, 30.0f);
                    b.pathGraph = graph;
                    b.path.compute(start, goal, 1.0f);
                    if (MAAIBrain_setMoveMode(brain, 1, 3))
                        direct = false;
                    else
                        MAAIBrain_setMoveMode(brain, 4, 3);
                }
            }
            if (direct) {
                const Vec3 v = tp - op; // [esp+0x24]
                Ray ray;
                ray.set(op, v);
                b.moveGoal = ray.pointAt(30.0f); // push 0x41f00000
            }
            break;
        }
        case 5:
            MAAIBrain_setMoveMode(brain, 4, 3);
            b.moveGoal = op;
            break;
        default:
            break;
        }
    }

    // The Defend leash: the goal kept within the radius around the defended
    // entity.
    if (b.defending) {
        MoeEntity* defended = ai_state::findByUid(owner, b.defendUid);
        if (defended == nullptr) {
            b.defending = false;
        } else if (MACorporal* corporal = asCorporal(defended);
                   corporal != nullptr && corporal->physicsBody() != nullptr) {
            // OpenMA: the original reads any entity's +0xa0 as its body.
            scratch = corporal->physicsBody()->state().position;
        }
        const X87 dx = X87(b.moveGoal.x) - scratch.x;
        const X87 dy = X87(b.moveGoal.y) - scratch.y;
        const X87 dz = X87(b.moveGoal.z) - scratch.z;
        if (math::sqrtClamped(f((dz * dz + dy * dy) + dx * dx)) > b.defendRadius) {
            const Vec3 out{f(X87(b.moveGoal.x) - scratch.x), f(X87(b.moveGoal.y) - scratch.y),
                           f(X87(b.moveGoal.z) - scratch.z)};
            Ray ray;
            ray.set(scratch, out);
            b.moveGoal = ray.pointAt(b.defendRadius);
        }
    }

    const float speed = slowToFire ? fireSpeed : 0.0f;
    if (b.attackMode == 1 || b.attackMode == 3)
        MAAIBrain_applyLocomotion(brain, 1, 1, speed);
    else
        MAAIBrain_applyLocomotion(brain, 0, 1, speed);
}

// MA 0x001a2660 MAFlyerAttackState::CanRun: not while following; under an
// MAAttack behaviour with a scripted target, that target; otherwise a
// target that is not hidden by a cloak, within the engage radius
// (horizontally), or, while this state runs, within the disengage radius,
// and a weapon group to fire.
bool MAFlyerAttackState::canRun(MoeAIBrainRoot* brain) {
    MAAIBrainFields& b = MAAIBrain_fields(brain);
    MAMover* owner = ai_state::owner(brain);
    if (!MoeAIState::canRun(brain) || b.body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return false;
    askIsFlyer(owner);
    if (b.following)
        return false;
    if (b.group != nullptr) {
        MoeEntity* behavior = MAAIGroup_behavior(b.group);
        if (behavior != nullptr && behavior->isExactly(engine::classId("MAAttack"))) {
            if (MACorporal* scripted = MAAIBrain_getScriptedAttackTarget(brain); scripted != nullptr) {
                (void)MAAIBrain_weaponGroup(brain); // slot 8, its answer dropped
                b.target = scripted;
                return true;
            }
        }
    }
    if (b.target == nullptr)
        return false;
    const bool attacking = brain->currentSubState() == this;
    if (MAWpnGrp_isTargetCloaked(owner, b.target, attacking))
        return false;
    if (isWithinRange(b.target, owner, owner->engageRadius(), true) &&
        MAAIBrain_weaponGroup(brain) != nullptr)
        return true;
    return attacking && isWithinRange(b.target, owner, owner->disengageRadius(), false) &&
           MAAIBrain_weaponGroup(brain) != nullptr;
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
    if (MAAIBrain_setMoveMode(brain, 2, 3) || MAAIBrain_setMoveMode(brain, 0, 3))
        return;
    MAAIBrain_setMoveMode(brain, 4, 3);
    MAAIBrainFields& b = MAAIBrain_fields(brain);
    if (b.body != nullptr) // OpenMA: the original reads the body without asking
        b.moveGoal = b.body->state().position;
}

// MA 0x001a2800 MAFlyerDropshipLandingState::OnUpdate: the loadout's class 3
// effects (the thrusters) follow the landing: on (0, then 1) in the air,
// off (2) once it has stood 2 s on the ground. The altitude (SetAltitude
// adds the ground and keeps a floor) goes to 500 when +0x447 is set, to the
// waypoint's height when there is one, and to -1500 (as low as it allows)
// when +0x445 or +0x446 is set.
void MAFlyerDropshipLandingState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAAIBrainFields& b = MAAIBrain_fields(brain);
    MAMover* owner = ai_state::owner(brain);
    if (b.body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsFlyer(owner);
    MoePhysicsBody* ob = owner->physicsBody();
    MoeEntity* loadout = owner->weaponLoadout(); // +0xbc
    if (ob != nullptr) {                         // OpenMA: the original reads the body without asking
        if (!ob->isAirborne(ob->state())) {
            if (loadout != nullptr) {
                if (ob->isAirborne(ob->prevState()))
                    b.modeTime = f(gameTime()); // touched down this step
                if (b.thrustersOn && gameTime() < X87(b.modeTime) + kLandedEffects) {
                    MAWeaponLoadout_setClassEffects(loadout, 3, 1, true, 1.0f);
                } else {
                    MAWeaponLoadout_setClassEffects(loadout, 3, 2, true, 1.0f);
                    b.thrustersOn = false;
                }
            }
        } else if (loadout != nullptr) {
            if (b.thrustersOn) {
                MAWeaponLoadout_setClassEffects(loadout, 3, 1, true, 1.0f);
            } else {
                MAWeaponLoadout_setClassEffects(loadout, 3, 0, true, 1.0f);
                b.thrustersOn = true;
            }
        }
    }
    if (MAFlyer_field447(owner))
        MAFlyerAIBrain_setAltitude(brain, kTakeOffAltitude, true, false);
    if (b.waypoint != nullptr)
        MAFlyerAIBrain_setAltitude(brain, b.waypoint->position().y, true, true); // slot 24
    if (MAFlyer_field446(owner) || MAFlyer_field445(owner))
        MAFlyerAIBrain_setAltitude(brain, kLandAltitude, true, false);
    MAAIBrain_applyLocomotion(brain, 0, 0, 0.0f);
}

// MA 0x001a1670 MAFlyerDropshipLandingState::CanRun
bool MAFlyerDropshipLandingState::canRun(MoeAIBrainRoot* brain) {
    MAMover* owner = ai_state::owner(brain);
    if (!MoeAIState::canRun(brain) || MAAIBrain_fields(brain).body == nullptr || owner == nullptr)
        return false; // OpenMA: also without an owner
    askIsFlyer(owner);
    return MAFlyer_isDropShip(owner);
}

} // namespace ma::game
