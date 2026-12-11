#include "game/ai/states/MAPersonStates.h"

#include "core/Geometry.h"
#include "core/Random.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/ai/MoePathNode.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/moe/MoeEntity.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/states/AIStateSupport.h"
#include "game/ai/states/G12Pending.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"

#include <cstdint>

namespace ma::game {

namespace pending = g12_pending;

namespace {

// MACorporal's flag 0x20000 (+0x9c): for a soldier, inside a building.
bool inBuilding(engine::MoeEntity* owner) {
    const MACorporal* c = asCorporal(owner);
    return c != nullptr && ((c->corporalFlags() >> 17) & 1u) != 0;
}

engine::SceneNode* parentOf(engine::SceneNode* node) {
    return node != nullptr ? node->parent() : nullptr; // +0x04
}

// The infantry's aim scatter: (RandMod(3) - 1) * spread computed unsigned,
// as the original does, so a draw of 0 with a spread above 0 adds about 2^32
// (the shot goes wild).
X87 scatter(engine::MoeAIBrainRoot* brain) {
    const std::uint32_t k = engine::statics::randomB().randMod(3);
    const std::uint32_t u = (k - 1u) * static_cast<std::uint32_t>(pending::MAPersonAIBrain_spread(brain));
    return static_cast<X87>(u);
}

// The infantry's shot through its animation (the person has a model): when
// the reload time is past, the firing animation far enough and the barrel
// ready, the shot counts, the next one waits a second and the spread
// narrows.
void animatedShot(engine::MoeAIBrainRoot* brain, engine::MoeEntity* owner, engine::MoeEntity* group) {
    const X87 now = ai_state::gameTime();
    if (now > pending::MAPersonAIBrain_nextShotTime(brain) && pending::MAPerson_animationProgress(owner, 4) > 0.5f &&
        pending::MABarrel_canFire(pending::MAWpnGrp_getBarrel(group), true, false)) {
        pending::MAPersonAIBrain_setFired(brain, true);
        pending::MAPersonAIBrain_setNextShotTime(brain, static_cast<float>(ai_state::gameTime() + 1.0f));
        const std::int32_t spread = pending::MAPersonAIBrain_spread(brain);
        if (spread > 0)
            pending::MAPersonAIBrain_setSpread(brain, spread - 1);
        pending::MAAIBrain_setFireState(brain, 0);
    }
}

} // namespace

// --- Walking -------------------------------------------------------------------------------------

// MA 0x0019fd00 MAPersonWalkingState::MAPersonWalkingState
MAPersonWalkingState::MAPersonWalkingState() : MoeAIState("Person Walking") {}

// MA 0x001a0010 MAPersonWalkingState::ScalarDeletingDtor, MA 0x0019fd20
// MAPersonWalkingState::~MAPersonWalkingState
MAPersonWalkingState::~MAPersonWalkingState() = default;

// MA 0x0019fd30 MAPersonWalkingState::OnEnter
void MAPersonWalkingState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    pending::MAAIBrain_setMoveMode(brain, 0, 2);
}

// MA 0x0019fd50 MAPersonWalkingState::OnUpdate: (IsKindOf(MAPerson) on the
// owner, the answer dropped) no body test.
void MAPersonWalkingState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    pending::MAAIBrain_applyLocomotion(brain, false, false, 0.0f);
}

// MA 0x001a0030 MAPersonWalkingState::CanRun: the flee time is below the
// game time (unsigned ms).
bool MAPersonWalkingState::canRun(engine::MoeAIBrainRoot* brain) {
    if (!MoeAIState::canRun(brain))
        return false;
    return pending::MAPersonAIBrain_fleeUntilMs(brain) < ai_state::gameTimeMs();
}

// --- Flee ----------------------------------------------------------------------------------------

// MA 0x0019fd80 MAPersonFleeState::MAPersonFleeState
MAPersonFleeState::MAPersonFleeState() : MoeAIState("Person Flee") {}

// MA 0x001a0060 MAPersonFleeState::ScalarDeletingDtor, MA 0x0019fda0
// MAPersonFleeState::~MAPersonFleeState
MAPersonFleeState::~MAPersonFleeState() = default;

// MA 0x001a0080 MAPersonFleeState::OnUpdate
void MAPersonFleeState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    engine::MoePhysicsBody* const body = pending::MAAIBrain_body(brain);
    if (body == nullptr)
        return; // OpenMA: the original has a body
    const Vec3 from = pending::MAPersonAIBrain_fleeFrom(brain);
    const Vec3& pos = body->state().position;
    const Vec3 away{static_cast<float>((static_cast<X87>(from.x) - pos.x) * -1.0f), 0.0f,
                    static_cast<float>((static_cast<X87>(from.z) - pos.z) * -1.0f)};
    body->setTargetFromDirection(0, away, true, 1.0f);
    body->setThrottlePercent(100, true);
    pending::MAAIBrain_setRoadNode(brain, nullptr); // +0x14c
}

// MA 0x001a0100 MAPersonFleeState::CanRun
bool MAPersonFleeState::canRun(engine::MoeAIBrainRoot* brain) {
    if (!MoeAIState::canRun(brain))
        return false;
    if (pending::MAPersonAIBrain_fleeUntilMs(brain) > ai_state::gameTimeMs())
        return true;
    if (engine::MoeEntity* threat = pending::MAPersonAIBrain_threat(brain);
        threat != nullptr && pending::AI_withinRange(threat, brain->m_owner, 100.0f, false)) {
        pending::MAPersonAIBrain_setFleeUntilMs(brain, ai_state::gameTimeMs() + 10000u);
        return true;
    }
    const ai_state::DangerPoints& danger = ai_state::dangerPoints();
    if (!danger.active)
        return false;
    engine::MoePhysicsBody* const body = pending::MAAIBrain_body(brain);
    const Vec3 pos = body != nullptr ? body->state().position : Vec3{}; // OpenMA: the original has a body
    const auto toSecond = static_cast<float>(engine::vec3Length(danger.second - pos));
    const X87 toFirst = engine::vec3Length(danger.first - pos);
    if (toSecond <= 20.0f) {
        pending::MAPersonAIBrain_setFleeFrom(brain, danger.second);
    } else if (toFirst <= 20.0f) {
        pending::MAPersonAIBrain_setFleeFrom(brain, danger.first);
    } else {
        return false;
    }
    pending::MAPersonAIBrain_setFleeUntilMs(brain, ai_state::gameTimeMs() + 5000u);
    return true;
}

// --- Patrol --------------------------------------------------------------------------------------

// MA 0x0019fdd0 MAPersonPatrolState::MAPersonPatrolState
MAPersonPatrolState::MAPersonPatrolState() : MoeAIState("Person Patrol") {}

// MA 0x001a0270 MAPersonPatrolState::ScalarDeletingDtor, MA 0x0019fdf0
// MAPersonPatrolState::~MAPersonPatrolState
MAPersonPatrolState::~MAPersonPatrolState() = default;

// MA 0x0019fe00 MAPersonPatrolState::OnEnter
void MAPersonPatrolState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    if (!pending::MAAIBrain_setMoveMode(brain, 2, 3))
        pending::MAAIBrain_setMoveMode(brain, 0, 3);
}

// MA 0x0019fe30 MAPersonPatrolState::OnUpdate
void MAPersonPatrolState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    if (pending::MAAIBrain_body(brain) != nullptr && !inBuilding(brain->m_owner))
        pending::MAAIBrain_applyLocomotion(brain, false, false, 0.0f);
}

// MA 0x001a1460 MAPatrolStateCommon::CanRun (slot 9)
bool MAPersonPatrolState::canRun(engine::MoeAIBrainRoot* brain) {
    return pending::MAPatrolStateCommon_canRun(this, brain);
}

// --- Defend --------------------------------------------------------------------------------------

// MA 0x0019fe70 MAPersonDefendState::MAPersonDefendState
MAPersonDefendState::MAPersonDefendState() : MoeAIState("Person Defend") {}

// MA 0x001a0290 MAPersonDefendState::ScalarDeletingDtor, MA 0x0019fe90
// MAPersonDefendState::~MAPersonDefendState
MAPersonDefendState::~MAPersonDefendState() = default;

// MA 0x001a61a0 MADefendStateCommon::OnEnter (slot 5)
void MAPersonDefendState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    pending::MADefendStateCommon_onEnter(this, machine, brain);
}

// MA 0x0019fea0 MAPersonDefendState::OnUpdate
void MAPersonDefendState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    if (pending::MAAIBrain_body(brain) == nullptr)
        return;
    // (IsKindOf(MAPerson) on the owner, the answer dropped)
    if (ai_state::findByUid(brain->m_owner, pending::MAAIBrain_defendUid(brain)) == nullptr)
        pending::MAAIBrain_setDefending(brain, false);
    pending::MAAIBrain_applyLocomotion(brain, false, false, 0.0f);
}

// MA 0x001a6290 MADefendStateCommon::CanRun (slot 9)
bool MAPersonDefendState::canRun(engine::MoeAIBrainRoot* brain) {
    return pending::MADefendStateCommon_canRun(this, brain);
}

// --- Follow --------------------------------------------------------------------------------------

// MA 0x0019ff00 MAPersonFollowState::MAPersonFollowState
MAPersonFollowState::MAPersonFollowState() : MoeAIState("Person Follow") {}

// MA 0x001a02b0 MAPersonFollowState::ScalarDeletingDtor, MA 0x0019ff20
// MAPersonFollowState::~MAPersonFollowState
MAPersonFollowState::~MAPersonFollowState() = default;

// MA 0x001a6310 MAFollowStateCommon::OnEnter (slot 5)
void MAPersonFollowState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    pending::MAFollowStateCommon_onEnter(this, machine, brain);
}

// MA 0x001a0f50 MAPersonFollowState::OnUpdate: MoeAIState's; with a body
// (IsKindOf(MAPerson) on the owner, the answer dropped) the follow
// (ai_state::updateFollow).
void MAPersonFollowState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    if (pending::MAAIBrain_body(brain) == nullptr)
        return;
    ai_state::updateFollow(brain);
}

// MA 0x001a15f0 MAFollowStateCommon::OnExit (slot 7)
void MAPersonFollowState::onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    pending::MAFollowStateCommon_onExit(this, machine, brain);
}

// MA 0x001a63a0 MAFollowStateCommon::CanRun (slot 9)
bool MAPersonFollowState::canRun(engine::MoeAIBrainRoot* brain) {
    return pending::MAFollowStateCommon_canRun(this, brain);
}

// --- Attack --------------------------------------------------------------------------------------

// MA 0x001a02d0 MAPersonAttackState::MAPersonAttackState
MAPersonAttackState::MAPersonAttackState() : MoeAIState("Person Attack") {
    m_priority = 0;
}

// MA 0x001a02f0 MAPersonAttackState::ScalarDeletingDtor, MA 0x0019ff30
// MAPersonAttackState::~MAPersonAttackState
MAPersonAttackState::~MAPersonAttackState() = default;

// MA 0x0019ff40 MAPersonAttackState::OnEnter
void MAPersonAttackState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    const auto spread = static_cast<std::int32_t>(engine::statics::randomB().randMod(4));
    pending::MAPersonAIBrain_setSpread(brain, spread);
    pending::MAAIBrain_setMoveMode(brain, 4, 3);
}

// MA 0x001a0310 MAPersonAttackState::OnUpdate: face the target; aim at it
// with the spread's scatter (7 up per spread shot, and the unsigned side
// scatter); fire when the firing animation is under way; inside 0.9 x the
// preferred range (the weapon's range when 0) stop, and within 3 degrees
// fire again (through the animation, or the loadout without a model); keep
// 0.7 x the preferred range from the target unless already that near; the
// Defend leash.
void MAPersonAttackState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    engine::MoePhysicsBody* const body = pending::MAAIBrain_body(brain);
    if (body == nullptr)
        return;
    // (IsKindOf(MAPerson) on the owner, the answer dropped)
    engine::MoeEntity* const owner = brain->m_owner;
    engine::MoeEntity* const target = pending::MAAIBrain_target(brain);
    if (target == nullptr)
        return;
    MAMover* const mover = ai_state::asMover(owner);
    MACorporal* const targetCorporal = asCorporal(target);
    engine::MoePhysicsBody* const ownBody = ai_state::bodyOf(owner);
    engine::MoePhysicsBody* const targetBody = ai_state::bodyOf(target);
    if (mover == nullptr || targetCorporal == nullptr || ownBody == nullptr || targetBody == nullptr)
        return; // OpenMA: the original has them all
    const Vec3& ownPos = ownBody->state().position;
    const Vec3& targetPos = targetBody->state().position;
    const Vec3 toTarget = targetPos - ownPos;
    (void)pending::AI_toNodeFrame(toTarget, parentOf(mover->sceneNode())); // computed and dropped
    // A stack slot the target's direction in the node's frame fills, and the
    // move code below may overwrite; the leash reads it when the defended
    // entity is gone.
    Vec3 slot = pending::AI_toNodeFrame(toTarget, mover->sceneNode());
    const Vec3 inFrame = slot;
    Vec3 aim;
    targetCorporal->getTargetPoint(aim); // slot 36
    const bool targetUnarmed = targetCorporal->weaponLoadout() == nullptr;
    aim.y = static_cast<float>(static_cast<X87>(pending::MAPersonAIBrain_spread(brain)) * 7.0f + aim.y);
    aim.x = static_cast<float>(scatter(brain) + aim.x);
    const X87 sz = scatter(brain);
    aim.z = static_cast<float>((sz + sz) + aim.z);
    ownBody->setTargetFromDirection(0, toTarget, true, 1.0f);

    engine::MoeEntity* group = nullptr;
    float range = 0.0f;
    if (mover->weaponLoadout() != nullptr) {
        group = pending::MAWeaponLoadout_selectedGroup(mover->weaponLoadout()); // +0x98
        if (group != nullptr)
            range = pending::MABarrel_range(pending::MAWpnGrp_getBarrel(group));
    }
    if (mover->modelNode() != nullptr && pending::MAPerson_animationProgress(owner, 5) > 0.2f) {
        pending::MAAIBrain_fireAtTarget(brain, ownPos, aim, group, target);
        pending::MAAIBrain_setFireState(brain, 2);
    }
    float preferred = mover->preferredRange();
    if (preferred == 0.0f && group != nullptr)
        preferred = range;
    const bool near = pending::AI_withinRange(target, owner, static_cast<float>(static_cast<X87>(preferred) * 0.5f), false) &&
                      !targetUnarmed;
    const auto keepAway = [&]() {
        slot = ownPos - targetPos;
        Ray ray;
        ray.set(targetPos, slot);
        pending::MAAIBrain_setMoveGoal(brain, ray.pointAt(static_cast<float>(static_cast<X87>(preferred) * 0.7f)));
    };
    if (pending::MAAIBrain_moveMode(brain) == 2 || !near) {
        if (group != nullptr &&
            pending::AI_withinRange(target, owner, static_cast<float>(static_cast<X87>(preferred) * 0.9f), false)) {
            body->setThrottlePercent(0, true);
            if (math::abs(static_cast<float>(pending::AI_headingOf(inFrame) * 57.295776f)) <= 3.0f) {
                if (mover->modelNode() == nullptr)
                    pending::MAWeaponLoadout_fireClass(mover->weaponLoadout(), aim, pending::MAWpnGrp_fireClass(group), 3,
                                                       nullptr, 0, 1.0f, true);
                else
                    animatedShot(brain, owner, group);
            }
        }
        const std::int32_t outside = pending::AI_withinRange(target, owner, preferred, false) ? 0 : 1;
        if (static_cast<X87>(outside) * 0.9f == 0.0)
            pending::MAAIBrain_setMoveGoal(brain, ownPos);
        else
            keepAway();
    } else {
        keepAway();
    }

    // The Defend leash (the anchor falls back on the slot above).
    if (pending::MAAIBrain_defending(brain)) {
        Vec3 anchor = slot;
        engine::MoeEntity* defended = ai_state::findByUid(owner, pending::MAAIBrain_defendUid(brain));
        if (defended == nullptr)
            pending::MAAIBrain_setDefending(brain, false);
        else if (engine::MoePhysicsBody* db = ai_state::bodyOf(defended))
            anchor = db->state().position;
        const Vec3 goal = pending::MAAIBrain_moveGoal(brain);
        const X87 dx = static_cast<X87>(goal.x) - anchor.x;
        const X87 dy = static_cast<X87>(goal.y) - anchor.y;
        const X87 dz = static_cast<X87>(goal.z) - anchor.z;
        const float leash = pending::MAAIBrain_defendRadius(brain);
        if (math::sqrtClamped(static_cast<float>((dz * dz + dy * dy) + dx * dx)) > leash) {
            Ray ray;
            ray.set(anchor, Vec3{static_cast<float>(dx), static_cast<float>(dy), static_cast<float>(dz)});
            pending::MAAIBrain_setMoveGoal(brain, ray.pointAt(leash));
        }
    }
    pending::MAAIBrain_applyLocomotion(brain, true, false, 0.0f);
}

// MA 0x001a0930 MAPersonAttackState::CanRun: MoeAIState's, a body, not
// following; the nearest road node (type 2, within 100 on the road map)
// found once as the goal; not inside a building; the group's MAAttack
// target, or a target not cloaked against us inside the Engagement Radius
// or (attacking already) the Disengage Radius.
bool MAPersonAttackState::canRun(engine::MoeAIBrainRoot* brain) {
    if (!MoeAIState::canRun(brain))
        return false;
    engine::MoePhysicsBody* const body = pending::MAAIBrain_body(brain);
    if (body == nullptr || pending::MAAIBrain_following(brain))
        return false;
    if (pending::MAAIBrain_roadNode(brain) == nullptr) {
        engine::MoeEntity* db = pending::MAAIBrain_pathDB(brain);
        if (db != nullptr && pending::MAPathDB_getGraph(db, 1) != nullptr) {
            engine::MoePathNode* node = pending::MAPathDB_getGraph(db, 1)->findNearestNode(body->state().position, 2, 100.0f);
            pending::MAAIBrain_setRoadNode(brain, node);
            pending::MAAIBrain_setRoadNode150(brain, node);
            if (node != nullptr)
                pending::MAAIBrain_setMoveGoal(brain, node->m_position);
        }
    }
    // (IsKindOf(MAPerson) on the owner, the answer dropped)
    engine::MoeEntity* const owner = brain->m_owner;
    if (inBuilding(owner))
        return false;
    if (engine::MoeEntity* group = pending::MAAIBrain_group(brain)) {
        engine::MoeEntity* behaviour = pending::MAAIGroup_activeBehavior(group);
        if (behaviour != nullptr && behaviour->isExactly(ai_state::attackClassId())) {
            if (engine::MoeEntity* scripted = pending::MAAIBrain_getScriptedAttackTarget(brain)) {
                pending::MAAIBrain_selectFirstWeaponGroup(brain); // slot 8, its answer unused
                pending::MAAIBrain_setTarget(brain, scripted);
                return true;
            }
        }
    }
    pending::MAAIBrain_selectFirstWeaponGroup(brain); // slot 8, its answer unused
    engine::MoeEntity* const target = pending::MAAIBrain_target(brain);
    if (target == nullptr)
        return false;
    const bool engaged = brain->currentSubState() == this;
    if (pending::MAWpnGrp_isTargetCloaked(owner, target, engaged))
        return false;
    MAMover* const mover = ai_state::asMover(owner);
    const float engage = mover != nullptr ? mover->engageRadius() : 0.0f;
    const float disengage = mover != nullptr ? mover->disengageRadius() : 0.0f;
    if (pending::AI_withinRange(target, owner, engage, false))
        return true;
    return engaged && pending::AI_withinRange(target, owner, disengage, false);
}

// --- BuildingAttack ------------------------------------------------------------------------------

// MA 0x001a0ad0 MAPersonBuildingAttackState::MAPersonBuildingAttackState
MAPersonBuildingAttackState::MAPersonBuildingAttackState() : MoeAIState("Person BuildingAttack") {
    m_priority = 0;
}

// MA 0x001a0af0 MAPersonBuildingAttackState::ScalarDeletingDtor, MA
// 0x0019ff80 MAPersonBuildingAttackState::~MAPersonBuildingAttackState
MAPersonBuildingAttackState::~MAPersonBuildingAttackState() = default;

// MA 0x001a0b10 MAPersonBuildingAttackState::OnEnter
void MAPersonBuildingAttackState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    const auto spread = static_cast<std::int32_t>(engine::statics::randomB().randMod(4));
    engine::MoePhysicsBody* const body = pending::MAAIBrain_body(brain);
    pending::MAPersonAIBrain_setSpread(brain, spread);
    if (body != nullptr) // OpenMA: the original has a body
        pending::MAPersonAIBrain_setStartHeading(brain, body->state().heading);
    pending::MAAIBrain_setMoveMode(brain, 7, 3);
}

// MA 0x001a0b50 MAPersonBuildingAttackState::OnUpdate: turn towards the
// target within the Engagement Arc about the starting heading (else hold
// the arc's edge); aim with the spread's scatter; fire when the firing
// animation is under way; within 0.9 x range, 3 degrees of the target and
// the Pitch Limit, fire again. x87: every float store checked against the
// listing; Math::Atan2 is ulp-level.
void MAPersonBuildingAttackState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    if (pending::MAAIBrain_body(brain) == nullptr)
        return;
    // (IsKindOf(MAPerson) on the owner, the answer dropped)
    engine::MoeEntity* const owner = brain->m_owner;
    engine::MoeEntity* const target = pending::MAAIBrain_target(brain);
    if (target == nullptr)
        return;
    MAMover* const mover = ai_state::asMover(owner);
    engine::MoePhysicsBody* const ownBody = ai_state::bodyOf(owner);
    engine::MoePhysicsBody* const targetBody = ai_state::bodyOf(target);
    if (mover == nullptr || ownBody == nullptr || targetBody == nullptr)
        return; // OpenMA: the original has them all
    const Vec3& ownPos = ownBody->state().position;
    const Vec3& targetPos = targetBody->state().position;
    const Vec3 toTarget{static_cast<float>(static_cast<X87>(targetPos.x) - ownPos.x),
                        static_cast<float>((static_cast<X87>(targetPos.y) - ownPos.y) + 8.0f),
                        static_cast<float>(static_cast<X87>(targetPos.z) - ownPos.z)};
    (void)pending::AI_toNodeFrame(toTarget, parentOf(mover->sceneNode())); // computed and dropped
    const Vec3 inFrame = pending::AI_toNodeFrame(toTarget, mover->sceneNode());
    Vec3 aim{targetPos.x,
             static_cast<float>((static_cast<X87>(targetPos.y) + 8.0f) +
                                static_cast<X87>(pending::MAPersonAIBrain_spread(brain)) * 7.0f),
             targetPos.z};
    aim.x = static_cast<float>(scatter(brain) + aim.x);
    const X87 sz = scatter(brain);
    aim.z = static_cast<float>((sz + sz) + aim.z);
    const auto bearing = static_cast<float>(math::atan2(toTarget.x, toTarget.z) * 57.295776f);
    const auto diff = static_cast<float>(pending::AI_angleDifference(bearing, pending::MAPersonAIBrain_startHeading(brain)));
    const float arc = pending::MAPerson_engageArc(owner); // +0x3f8
    if (math::abs(diff) < arc) {
        ownBody->setTargetFromDirection(0, toTarget, true, 1.0f);
    } else {
        // The arc's edge, handed over as the second angle (sic: the pitch
        // slot of MoePhysicsBody::SetTargetAngles), with the heading 0 and no
        // rates.
        const float start = pending::MAPersonAIBrain_startHeading(brain);
        const auto edge = diff > 0.0f ? static_cast<float>(static_cast<X87>(arc) + start)
                                      : static_cast<float>(static_cast<X87>(start) - arc);
        ownBody->setTargetAngles(0.0f, edge, 0.0f, false, 1.0f);
    }

    engine::MoeEntity* group = nullptr;
    float range = 0.0f;
    if (mover->weaponLoadout() != nullptr) {
        group = pending::MAWeaponLoadout_selectedGroup(mover->weaponLoadout());
        if (group != nullptr)
            range = pending::MABarrel_range(pending::MAWpnGrp_getBarrel(group));
    }
    if (mover->modelNode() != nullptr && pending::MAPerson_animationProgress(owner, 5) > 0.2f) {
        pending::MAAIBrain_fireAtTarget(brain, ownPos, aim, group, target);
        pending::MAAIBrain_setFireState(brain, 2);
    }
    if (group == nullptr ||
        !pending::AI_withinRange(target, owner, static_cast<float>(static_cast<X87>(range) * 0.9f), false))
        return;
    float pitch = 0.0f; // radians
    if (inFrame.z != 0.0f)
        pitch = static_cast<float>(math::atan2(inFrame.y, inFrame.z));
    if (!(math::abs(static_cast<float>(math::atan2(inFrame.x, inFrame.z) * 57.295776f)) <= 3.0f))
        return;
    if (!(math::abs(static_cast<float>(static_cast<X87>(pitch) * 57.295776f)) <= pending::MAPerson_pitchLimit(owner)))
        return;
    if (mover->modelNode() == nullptr) {
        pending::MAWeaponLoadout_fireClass(mover->weaponLoadout(), aim, pending::MAWpnGrp_fireClass(group), 3, nullptr, 0,
                                           1.0f, true);
        return;
    }
    animatedShot(brain, owner, group);
}

// MA 0x0019ff90 MAPersonBuildingAttackState::CanRun
bool MAPersonBuildingAttackState::canRun(engine::MoeAIBrainRoot* brain) {
    if (!MoeAIState::canRun(brain) || pending::MAAIBrain_body(brain) == nullptr)
        return false;
    // (IsKindOf(MAPerson) on the owner, the answer dropped)
    engine::MoeEntity* const owner = brain->m_owner;
    if (!inBuilding(owner))
        return false;
    pending::MAAIBrain_selectFirstWeaponGroup(brain); // slot 8, its answer unused
    engine::MoeEntity* const target = pending::MAAIBrain_target(brain);
    if (target == nullptr)
        return false;
    const MAMover* mover = ai_state::asMover(owner);
    return pending::AI_withinRange(target, owner, mover != nullptr ? mover->engageRadius() : 0.0f, false);
}

} // namespace ma::game
