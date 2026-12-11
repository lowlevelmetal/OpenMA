#include "game/ai/states/MATankStates.h"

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
#include "game/mech/MAMover.h"
#include "game/mech/MAPhysicsBody.h"

#include <array>
#include <bit>
#include <cstdint>

namespace ma::game {

using engine::MoeAIBrainRoot;
using engine::MoeAIState;
using engine::MoeAIStateMachine;
using engine::MoeEntity;
using engine::MoePhysicsBody;
using engine::SceneNode;
using namespace g42_pending;

namespace {

float f(X87 v) {
    return static_cast<float>(v);
}

// The constants of MATankAttackState::OnUpdate.
constexpr float kPercent = 0.01f;                                    // MA 0x002f5c84
constexpr float kStopped = std::bit_cast<float>(0x3951b717u);        // 2.0e-4f, MA 0x002eba28
constexpr float kInRange = 0.9f;                                     // MA 0x002fc334
constexpr float kHalf = 0.5f;                                        // MA 0x002e9e64
constexpr float kMinusHalf = -0.5f;                                  // MA 0x002ea0dc
constexpr float kRadToDeg = 57.295776f;                              // MA 0x002f6cc0 (0x42652ee0)
constexpr float kMinusRadToDeg = -57.295776f;                        // MA 0x00312d6c (0xc2652ee0)
constexpr float kMaxPitch = 30.0f;                                   // MA 0x002e9550
constexpr float kMinPitch = -30.0f;                                  // MA 0x00312d68
constexpr float kMaxClose = 25.0f;                                   // MA 0x002fd4d8
constexpr float kRecentHit = 8.0f;                                   // MA 0x0030c064
constexpr float kDefenseDelayMin = 2.0f;                             // push 0x40000000
constexpr float kDefenseDelayMax = 6.0f;                             // push 0x40c00000
constexpr float kBroadside = 0.8f;                                   // MA 0x002fcba8
constexpr float kHeadOn = 0.95f;                                     // MA 0x002fda10
constexpr double kHeadOnRetreat = 0.95;                              // MA 0x00312d60 (a double)
constexpr float kStandOff = 0.7f;                                    // MA 0x002eba1c
constexpr float kPathRange = 0.8f;                                   // MA 0x002fcba8
constexpr float kDegToRad = 0.017453292f;                            // MA 0x002ea128
constexpr float kTwoTo32 = 4294967296.0f;                            // MA 0x002e98bc
constexpr float kQuarterPi = std::bit_cast<float>(0x3f490fdbu);      // MA 0x00312d58
constexpr float kMinusQuarterPi = std::bit_cast<float>(0xbf490fdbu); // MA 0x00312d54
constexpr float kProbeReach = 65.0f;                                 // MA 0x00312d50
constexpr float kProbeClear = 32.0f;                                 // MA 0x00312d4c
constexpr float kAligned = 1.0f;                                     // MA 0x002e8dc0
constexpr float kEvadeEvery = 5.0f;                                  // MA 0x002e9de8
constexpr float kReactionMin = 50.0f;                                // push 0x42480000
constexpr float kReactionMax = 100.0f;                               // push 0x42c80000
constexpr float kReactionScale = 1.5f;                               // MA 0x002ebfac
constexpr float kNodeRadius = 30.0f;                                 // push 0x41f00000
constexpr float kPathBudgetMs = 2.0f;                                // push 0x40000000
static_assert(std::bit_cast<std::uint32_t>(kRadToDeg) == 0x42652ee0u);
static_assert(std::bit_cast<std::uint32_t>(kMinusRadToDeg) == 0xc2652ee0u);

X87 gameTime() {
    return engine::gameTimer().gameTime(); // 0x364610
}

// The original asks MoeEntity::IsKindOf(MATank) (MA 0x0006d630) and drops
// the answer.
void askIsTank(MoeEntity* owner) {
    (void)owner->isKindOf(engine::classId("MATank"));
}

Vec3 negated(const Vec3& v) {
    return Vec3{-v.x, -v.y, -v.z};
}

// A random turn of `dir` on stream B, three times in ten: 0 to 28 degrees
// in steps of 7 to a random side. The original converts the signed product
// as unsigned, so a turn to the negative side becomes 2^32 - 7n degrees.
void jitter(Vec3& dir) {
    MTRandom& random = engine::statics::randomB(); // 0x5254c8
    if (random.randMod(10) >= 3)                   // MA 0x001f70a0
        return;
    const std::int32_t sign = (random.next() & 1u) != 0 ? 1 : -1; // MA 0x001f6fa0
    const auto steps = sign * static_cast<std::int32_t>(random.randMod(5)) * 7;
    X87 degrees = static_cast<X87>(steps);
    if (steps < 0)
        degrees += kTwoTo32;
    engine::vec3RotateY(dir, f(degrees * kDegToRad), dir);
}

} // namespace

// --- MATankPatrolState -------------------------------------------------------------------------

// MA 0x001a60b0 MATankPatrolState::MATankPatrolState
MATankPatrolState::MATankPatrolState() : MoeAIState("Tank Patrol") {}

// MA 0x001a6430 MATankPatrolState::`scalar deleting destructor'
// MA 0x001a60d0 MATankPatrolState::~MATankPatrolState
MATankPatrolState::~MATankPatrolState() = default;

// MA 0x001a60e0 MAGroundVehicleStateCommon::OnEnter
void MATankPatrolState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MAGroundVehicleStateCommon::onEnter(*this, machine, brain);
}

// MA 0x001a6110 MATankPatrolState::OnUpdate
void MATankPatrolState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAMover* owner = ai_state::owner(brain);
    if (MAAIBrain_fields(brain).body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsTank(owner);
    if (MoePhysicsBody* turret = MATank_turretBody(owner); turret != nullptr)
        turret->setTargetAngles(0.0f, 0.0f, 0.0f, true, 1.0f);
    MAAIBrain_applyLocomotion(brain, 0, 0, 0.0f);
}

// MA 0x001a1460 MAPatrolStateCommon::CanRun
bool MATankPatrolState::canRun(MoeAIBrainRoot* brain) {
    return MAPatrolStateCommon::canRun(*this, brain);
}

// --- MATankDefendState -------------------------------------------------------------------------

// MA 0x001a6170 MATankDefendState::MATankDefendState
MATankDefendState::MATankDefendState() : MoeAIState("Tank Defend") {}

// MA 0x001a6450 MATankDefendState::`scalar deleting destructor'
// MA 0x001a6190 MATankDefendState::~MATankDefendState
MATankDefendState::~MATankDefendState() = default;

// MA 0x001a61a0 MADefendStateCommon::OnEnter
void MATankDefendState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MADefendStateCommon::onEnter(*this, machine, brain);
}

// MA 0x001a6230 MATankDefendState::OnUpdate
void MATankDefendState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAAIBrainFields& b = MAAIBrain_fields(brain);
    MAMover* owner = ai_state::owner(brain);
    if (b.body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsTank(owner);
    if (ai_state::findByUid(owner, b.defendUid) == nullptr)
        b.defending = false;
    MAAIBrain_applyLocomotion(brain, 0, 0, 0.0f);
}

// MA 0x001a6290 MADefendStateCommon::CanRun
bool MATankDefendState::canRun(MoeAIBrainRoot* brain) {
    return MADefendStateCommon::canRun(*this, brain);
}

// --- MATankFollowState -------------------------------------------------------------------------

// MA 0x001a62e0 MATankFollowState::MATankFollowState
MATankFollowState::MATankFollowState() : MoeAIState("Tank Follow") {}

// MA 0x001a6470 MATankFollowState::`scalar deleting destructor'
// MA 0x001a6300 MATankFollowState::~MATankFollowState
MATankFollowState::~MATankFollowState() = default;

// MA 0x001a6310 MAFollowStateCommon::OnEnter
void MATankFollowState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MAFollowStateCommon::onEnter(*this, machine, brain);
}

// MA 0x001a7c70 MATankFollowState::OnUpdate
void MATankFollowState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAMover* owner = ai_state::owner(brain);
    if (MAAIBrain_fields(brain).body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsTank(owner);
    ai_state::followUpdate(brain, owner, true);
}

// MA 0x001a15f0 MAFollowStateCommon::OnExit
void MATankFollowState::onExit(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MAFollowStateCommon::onExit(*this, machine, brain);
}

// MA 0x001a63a0 MAFollowStateCommon::CanRun
bool MATankFollowState::canRun(MoeAIBrainRoot* brain) {
    return MAFollowStateCommon::canRun(*this, brain);
}

// --- MATankAttackState -------------------------------------------------------------------------

// MA 0x001a6490 MATankAttackState::MATankAttackState
MATankAttackState::MATankAttackState() : MoeAIState("Tank Attack") {
    m_priority = 0;
}

// MA 0x001a64b0 MATankAttackState::`scalar deleting destructor'
// MA 0x001a63f0 MATankAttackState::~MATankAttackState
MATankAttackState::~MATankAttackState() = default;

// MA 0x001a6400 MATankAttackState::OnEnter
void MATankAttackState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    MAAIBrain_setMoveMode(brain, 4, 3);
    MAAIBrainFields& b = MAAIBrain_fields(brain);
    b.reacted = false;
    b.reactionTime = 0.0f;
}

// MA 0x001a64d0 MATankAttackState::OnUpdate. With a target the tank aims:
// the turret turns towards the target while it is within half the Turret
// Arc (else the hull turns and the turret swings to the side it turns to),
// the barrel pitches at the aim point within 30 degrees, or, without a
// turret, the hull turns. With the weapon in range (0.9) and the target
// within the Firing Arc of the turret, after the first shot's delay (0.75 to
// 1.5 s) and, for a "Slow To Fire" tank, after Min Time At Fire Speed below
// Max Fire Speed, the brain fires (from the body when the group says so or
// has no barrel node). The defensive device fires when charged and due
// (the AMS at the aim point), then again after its recharge and 2 to 6 s.
// Then the manoeuvre (brain +0x194):
//
//   3 no line of fire or a blocked way: the mech map's path, else 0.8 of the
//     weapon's range from the target on the tank's side;
//   2 a slow-to-fire tank that must stop (Max Fire Speed 0): hold;
//   1 the target armed and within half the preferred range (at most 25):
//     back off, broadside or away from it, half the weapon's range;
//   0 beyond the preferred range (0: 0.9 of the weapon's range): close in,
//     to 0.7 of the preferred range, broadside when facing it or away;
//   4 a mech target with the tank in its Evasion Arc (and, for "Evade Only
//     When Shot", hit within 8 s): sidestep every 5 s (or when stopped and
//     aligned): seven directions around the line to the target probed 65
//     ahead, the first free one taken (else the farthest beyond 32), the
//     goal at half the weapon's range kept within 0.8 of the preferred
//     range from the target;
//
// with the random turns of 0 to 28 degrees of modes 0 and 1 (three times in
// ten when head-on) from stream B. A Defend leash keeps the goal within the
// defended entity's radius; the locomotion runs at the fire speed while
// slowing to fire.
void MATankAttackState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    bool slowToFire = false; // [esp+0x23]
    float fireSpeed = 0.0f;  // [esp+0x6c]
    // [esp+0x4c], the original's scratch vector: the direction to the target
    // in the turret's (or hull's) frame, then the evasion's direction. The
    // leash below measures from it when the defended entity is gone
    // (without a target, uninitialised stack, which OpenMA makes zero).
    Vec3 scratch;
    MAAIBrainFields& b = MAAIBrain_fields(brain);
    MAMover* owner = ai_state::owner(brain);
    if (b.body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return;
    askIsTank(owner);

    MACorporal* target = b.target;
    MoePhysicsBody* ob = owner->physicsBody();
    MoePhysicsBody* tb = target != nullptr ? target->physicsBody() : nullptr;
    // OpenMA: the original reads both bodies without asking.
    if (target != nullptr && ob != nullptr && tb != nullptr) {
        const Vec3& op = ob->state().position;
        const Vec3& tp = tb->state().position;
        const Vec3 toTarget{f(X87(tp.x) - op.x), f(X87(tp.y) - op.y), f(X87(tp.z) - op.z)}; // [esp+0x88]
        SceneNode* node = owner->sceneNode();
        SceneNode* hullParent = node != nullptr ? node->parent() : nullptr;
        SceneNode* turretNode = MATank_turretNode(owner);
        Vec3 inParent; // [esp+0x94]
        Vec3 inHull;   // [esp+0x7c] (with a turret)
        if (turretNode != nullptr) {
            inParent = toNodeFrame(toTarget, turretNode->parent());
            scratch = toNodeFrame(toTarget, turretNode);
            inHull = toNodeFrame(toTarget, hullParent);
        } else {
            inParent = toNodeFrame(toTarget, hullParent);
            scratch = toNodeFrame(toTarget, node);
        }
        const Vec3 inFrame = scratch;

        const bool targetIsMech = target->isKindOf(engine::classId("MAMech")); // [esp+0x5b]
        Vec3 aim;                                                              // [esp+0x70]
        target->getTargetPoint(aim);                                           // slot 36
        const bool targetUnarmed = target->weaponLoadout() == nullptr;         // [esp+0x3f]

        // The barrel's pitch to the aim point, within 30 degrees.
        float pitchTarget = 0.0f; // [esp+0x24]
        if (SceneNode* barrelNode = MATank_barrelNode(owner); barrelNode != nullptr) {
            const Vec3 from = barrelNode->worldPosition();
            const X87 dx = X87(aim.x) - from.x;
            const float rise = f(X87(aim.y) - from.y);
            const X87 dz = X87(aim.z) - from.z;
            const float across = f(math::sqrtClamped(f(dz * dz + dx * dx)));
            const X87 pitch = math::atan2(rise, across) * kMinusRadToDeg;
            pitchTarget = f(pitch);
            if (pitch > kMaxPitch)
                pitchTarget = kMaxPitch;
            else if (pitchTarget < kMinPitch)
                pitchTarget = kMinPitch;
        }
        MoePhysicsBody* turret = MATank_turretBody(owner);
        MoePhysicsBody* barrel = MATank_barrelBody(owner);
        if (turretNode == nullptr) {
            ob->setTargetFromDirection(0, inParent, true, 1.0f);
            if (barrel != nullptr)
                barrel->setTargetAngles(0.0f, pitchTarget, 0.0f, true, 1.0f);
        } else if (isWithinArc(target, owner, f(X87(MATank_turretArc(owner)) * kHalf))) {
            if (turret != nullptr)
                turret->setTargetFromDirection(0, inParent, true, 1.0f);
            if (barrel != nullptr)
                barrel->setTargetAngles(0.0f, pitchTarget, 0.0f, true, 1.0f);
        } else {
            ob->setTargetFromDirection(0, inHull, true, 1.0f);
            const bool turningRight = ob->targetState().yawRate > 0.0f;
            const float side = f(X87(MATank_turretArc(owner)) * (turningRight ? kHalf : kMinusHalf));
            if (turret != nullptr)
                turret->setTargetAngles(side, 0.0f, 0.0f, true, 1.0f);
        }

        MoeEntity* loadout = owner->weaponLoadout(); // +0xbc
        MoeEntity* group = nullptr;
        float range = 0.0f; // [esp+0x5c]
        if (loadout != nullptr) {
            group = MAWeaponLoadout_currentGroup(loadout);
            if (group != nullptr)
                range = MABarrel_range(MAWpnGrp_barrel(group));
        }
        fireSpeed = f(X87(MATank_maxFireSpeed(owner)) * kPercent * ob->maxSpeed());
        const auto speed = static_cast<float>(ob->state().getSpeed());
        bool tooFast = math::abs(speed) > fireSpeed;
        if (math::abs(speed) < kStopped)
            tooFast = false;
        if (!b.slow && !tooFast)
            b.slowSince = f(gameTime());
        b.slow = !tooFast;

        // Slow To Fire: only after Min Time At Fire Speed at or below it.
        auto slowEnough = [&]() {
            if (!MATank_slowToFire(owner))
                return true;
            slowToFire = true;
            return b.slow && !(MATank_minTimeAtFireSpeed(owner) > gameTime() - b.slowSince);
        };
        bool lineOfFire = true; // [esp+0x3e]
        if (group != nullptr && isWithinRange(target, owner, f(X87(range) * kInRange), false)) {
            if (MAWpnGrp_firesFromBody(group)) {
                MAAIBrain_fireAtTarget(brain, ob->state().position, aim, group, target);
            } else if (math::abs(f(headingOf(inFrame) * kRadToDeg)) <= MATank_firingArc(owner)) {
                SceneNode* barrelPoint = MAWpnGrp_updateBarrel(group);
                if (barrelPoint == nullptr) {
                    if (slowEnough())
                        MAAIBrain_fireFrom(brain, b.body->state().position, aim, group, target);
                } else {
                    const Vec3 muzzle = barrelPoint->worldPosition();
                    if (MABarrel_canFire(MAWpnGrp_barrel(group), true, false)) {
                        if (!MAWpnGrp_hasLineOfFire(muzzle, aim, owner, target, 2)) {
                            lineOfFire = false;
                        } else if (!b.reacted) {
                            if (b.reactionTime == 0.0f) {
                                const X87 delay =
                                    engine::statics::randomB().randFloatRange(kReactionMin, kReactionMax);
                                b.reactionTime = f(delay * kPercent * kReactionScale + gameTime());
                            } else if (gameTime() > b.reactionTime) {
                                b.reacted = true;
                            }
                        } else if (slowEnough()) {
                            MAAIBrain_fireAtTarget(brain, muzzle, aim, group, target);
                        }
                    }
                }
            }
        }

        // The way to the aim point and the ground under the tank.
        const Vec3 toAim{f(X87(aim.x) - op.x), f(X87(aim.y) - op.y), f(X87(aim.z) - op.z)};
        bool clear = !MAWpnGrp_evaluateTarget(owner, toAim);
        if (!static_cast<MAPhysicsBody*>(ob)->isZoneAllowed(ob->state().position)) // MA 0x001880d0
            clear = false;
        bool canEvade = false; // [esp+0x37]
        if (MATank_evasionArc(owner) > kStopped) {
            canEvade = true;
            if (MATank_evadeOnlyWhenShot(owner) && gameTime() - b.hitAt > kRecentHit &&
                gameTime() - b.attackedAt > kRecentHit)
                canEvade = false;
        }

        float preferred = owner->preferredRange(); // [esp+0x24]
        if (preferred == 0.0f && group != nullptr)
            preferred = f(X87(range) * kInRange);
        const X87 halfPreferred = X87(preferred) * kHalf;
        const float close = X87(kMaxClose) < halfPreferred ? kMaxClose : f(halfPreferred); // [esp+0x38]

        // The defensive device.
        if (owner->defenseType() != 0 && owner->defenseMeter() == 1.0 && gameTime() > b.nextDefense) {
            if (owner->defenseType() == defense_type::Ams)
                MAWeaponLoadout_fireClass(owner->weaponLoadout(), aim, 4, 0, target, 0, 1.0f, true);
            else
                owner->setDefense(true, false); // slot 43
            b.nextDefense = f(X87(owner->defenseRechargeTime()) + gameTime());
            const X87 delay = engine::statics::randomB().randFloatRange(kDefenseDelayMin, kDefenseDelayMax);
            b.nextDefense = f(delay + b.nextDefense);
        }

        std::int32_t mode = 2;
        if (!lineOfFire || !clear)
            mode = 3;
        else if (slowToFire && MATank_maxFireSpeed(owner) < kStopped)
            mode = 2;
        else if (isWithinRange(target, owner, close, false) && !targetUnarmed)
            mode = 1;
        else if (!isWithinRange(target, owner, preferred, false))
            mode = 0;
        else if (targetIsMech && canEvade && isWithinEvasionArc(owner, target, MATank_evasionArc(owner)))
            mode = 4;
        b.tankMode = mode;

        switch (mode) {
        case 0: {
            MAAIBrain_setMoveMode(brain, 4, 3);
            Vec3 away = op - tp; // MA 0x000300e0 Vec3::Sub, [esp+0x40]
            (void)away.normalize();
            Vec3 forward; // [esp+0x28]
            ob->getForward(forward);
            const X87 facing = (X87(forward.z) * away.z + X87(forward.x) * away.x) + X87(away.y) * forward.y;
            const float facingStored = f(facing); // [esp+0x10]
            if (facing > 0.0)
                forward = negated(forward);
            if (math::abs(facingStored) > kBroadside) {
                if (math::abs(facingStored) > kHeadOn)
                    jitter(forward);
                Ray ray;
                ray.set(op, forward);
                b.moveGoal = ray.pointAt(f(X87(preferred) * kStandOff));
            } else {
                Ray ray;
                ray.set(tp, op - tp);
                b.moveGoal = ray.pointAt(f(X87(preferred) * kStandOff));
            }
            break;
        }
        case 1: {
            MAAIBrain_setMoveMode(brain, 4, 3);
            Vec3 away = op - tp;
            (void)away.normalize();
            Vec3 forward;
            ob->getForward(forward);
            const X87 facing = (X87(forward.z) * away.z + X87(forward.x) * away.x) + X87(forward.y) * away.y;
            const float facingStored = f(facing);
            if (facing < 0.0)
                forward = negated(forward);
            if (math::abs(facingStored) > kHeadOnRetreat)
                jitter(forward);
            Ray ray;
            ray.set(op, forward);
            b.moveGoal = ray.pointAt(f(X87(range) * kHalf));
            break;
        }
        case 2:
            MAAIBrain_setMoveMode(brain, 4, 3);
            b.moveGoal = op;
            break;
        case 3:
            if (b.moveMode == 1) {
                if (b.unknown158)
                    MAAIBrain_setMoveMode(brain, 4, 3);
            } else if (b.pathDb != nullptr) {
                if (engine::MoePathGraph* graph = MAPathDB_getGraph(b.pathDb, 0); graph != nullptr) {
                    engine::MoePathNode* start =
                        graph->findNearestNode(b.body->state().position, 0, kNodeRadius);
                    engine::MoePathNode* goal = graph->findNearestNode(tp, 0, kNodeRadius);
                    b.pathGraph = graph;
                    b.path.compute(start, goal, kPathBudgetMs);
                    if (!MAAIBrain_setMoveMode(brain, 1, 3)) {
                        MAAIBrain_setMoveMode(brain, 4, 3);
                        Ray ray;
                        ray.set(tp, op - tp);
                        b.moveGoal = ray.pointAt(f(X87(range) * kPathRange));
                    }
                }
            }
            break;
        case 4: {
            MAAIBrain_setMoveMode(brain, 4, 3);
            bool evade = false;
            if (ob->targetState().getSpeed() == 0.0) {
                const float turn = f(angleBetween(ob->state().heading, ob->targetState().heading));
                evade = math::abs(turn) < kAligned;
            }
            if (!evade)
                evade = !(X87(b.evadeTime) + kEvadeEvery >= gameTime());
            if (!evade)
                break;
            b.evadeTime = f(gameTime());
            Vec3 toward = tp - op; // [esp+0x40]
            (void)toward.normalize();
            // The target's aim: its heading, a mech's with its torso's turn.
            X87 heading = tb->state().heading;
            if (MAMech_field4b0(target) != 0)
                heading += MAMech_field2b0(target);
            Vec3 aimDir{0.0f, 0.0f, 1.0f}; // [esp+0x14]
            engine::vec3RotateY(aimDir, f(heading * kDegToRad), aimDir);
            // (The original also asks the target's body for its forward
            // vector and drops it.)
            Vec3 motion = ob->state().velocity; // [esp+0x28]
            bool stationary = false;
            if (motion.lengthSquared() == 0.0 && ob->targetState().velocity.lengthSquared() == 0.0) {
                ob->getForward(motion);
                stationary = true;
            } else {
                (void)motion.normalize();
            }
            const float minusTowardZ = -toward.z; // [esp+0x60]
            const float towardX = toward.x;       // [esp+0x68]
            X87 sideOf;
            if (stationary)
                sideOf = (X87(toward.z) * aimDir.x + X87(toward.x) * -aimDir.z) + X87(toward.y) * 0.0f;
            else
                sideOf = (X87(motion.z) * towardX + X87(motion.x) * minusTowardZ) + X87(motion.y) * 0.0f;
            const bool right = sideOf > 0.0;

            // Seven directions: across the line to the target (to the side
            // it moves), 45 degrees either way of it, the other way across
            // and 45 degrees either way of that, and straight away.
            std::array<Vec3, 7> probes; // [esp+0xb8]
            const float sign = right ? 1.0f : -1.0f;
            probes[0] = Vec3{f(X87(minusTowardZ) * sign), f(X87(0.0f) * sign), f(X87(sign) * towardX)};
            const float turnSign = right ? 1.0f : -1.0f;
            engine::vec3RotateY(probes[0], f(X87(turnSign) * kQuarterPi), probes[1]);
            engine::vec3RotateY(probes[0], f(X87(turnSign) * kMinusQuarterPi), probes[2]);
            probes[3] = negated(probes[0]);
            const float otherSign = right ? -1.0f : 1.0f;
            engine::vec3RotateY(probes[3], f(X87(otherSign) * kQuarterPi), probes[4]);
            engine::vec3RotateY(probes[3], f(X87(otherSign) * kMinusQuarterPi), probes[5]);
            probes[6] = negated(toward);

            Vec3 best = motion;          // [esp+0x4c]
            std::int32_t bestIndex = -1; // [esp+0x10]
            float farthest = 0.0f;       // [esp+0x38]
            bool found = false;
            for (std::int32_t i = 0; i < 7; ++i) {
                const Vec3 probe{f(X87(probes[i].x) * kProbeReach), f(X87(probes[i].y) * kProbeReach),
                                 f(X87(probes[i].z) * kProbeReach)};
                float hitDistance = 0.0f;
                if (!MAWpnGrp_selectTarget(owner, probe, 1.0f, 0, &hitDistance)) {
                    best = probes[i];
                    found = true;
                    break;
                }
                if (hitDistance > farthest) {
                    farthest = hitDistance;
                    bestIndex = i;
                }
            }
            if (!found && farthest > kProbeClear)
                best = probes[bestIndex];
            scratch = best;

            Ray ray;
            ray.set(op, best);
            b.moveGoal = ray.pointAt(f(X87(range) * kHalf));
            // Kept within 0.8 of the preferred range from the target.
            const Vec3 fromTarget{f(X87(b.moveGoal.x) - tp.x), f(X87(b.moveGoal.y) - tp.y),
                                  f(X87(b.moveGoal.z) - tp.z)};
            if (math::fastLength3(fromTarget.x, fromTarget.y, fromTarget.z) > preferred) {
                Vec3 dir = fromTarget;
                (void)dir.normalize();
                const X87 x = X87(dir.x) * preferred;
                const X87 y = X87(dir.y) * preferred;
                const float z = f(X87(dir.z) * preferred);
                const Vec3 offset{f(x * kBroadside), f(y * kBroadside), f(X87(z) * kBroadside)};
                b.moveGoal = Vec3{f(X87(offset.x) + tp.x), f(X87(offset.y) + tp.y), f(X87(offset.z) + tp.z)};
            }
            break;
        }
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

    MAAIBrain_applyLocomotion(brain, 1, 1, slowToFire ? fireSpeed : 0.0f);
}

// MA 0x001a7b50 MATankAttackState::CanRun
bool MATankAttackState::canRun(MoeAIBrainRoot* brain) {
    MAAIBrainFields& b = MAAIBrain_fields(brain);
    MAMover* owner = ai_state::owner(brain);
    if (!MoeAIState::canRun(brain) || b.body == nullptr || owner == nullptr) // OpenMA: also without an owner
        return false;
    askIsTank(owner);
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
    if (isWithinRange(b.target, owner, owner->engageRadius(), false) &&
        MAAIBrain_weaponGroup(brain) != nullptr)
        return true;
    return attacking && isWithinRange(b.target, owner, owner->disengageRadius(), false) &&
           MAAIBrain_weaponGroup(brain) != nullptr;
}

} // namespace ma::game
