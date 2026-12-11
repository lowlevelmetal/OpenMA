#include "game/ai/states/MAMechStates.h"

#include "core/X87.h"
#include "engine/moe/MoeEntity.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAAIGroup.h"
#include "game/ai/states/AIStateSupport.h"
#include "game/ai/states/MAStateCommon.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMover.h"
#include "game/weapons/MAWpnGrp.h"

#include <cstdint>

namespace ma::game {

namespace {

// The 'Mech's torso returns to centre: MoePhysicsBody::SetTargetAngles (MA
// 0x00217810) on the torso body (MAMech +0x23c) with all angles 0, the
// rates set at full scale. (Each caller first tests the owner with
// IsKindOf(MAMech) and drops the answer.)
void centreTorso(engine::MoeAIBrainRoot* brain) {
    if (engine::MoePhysicsBody* torso = &asMech(brain->m_owner)->torsoBody())
        torso->setTargetAngles(0.0f, 0.0f, 0.0f, true, 1.0f);
}

} // namespace

// --- Patrol --------------------------------------------------------------------------------------

// MA 0x0019c0b0 MAMechPatrolState::MAMechPatrolState
MAMechPatrolState::MAMechPatrolState() : MoeAIState("Mech Patrol") {
    m_priority = 2;
}

// MA 0x0019c0d0 MAMechPatrolState::ScalarDeletingDtor, MA 0x0019bf20
// MAMechPatrolState::~MAMechPatrolState
MAMechPatrolState::~MAMechPatrolState() = default;

// MA 0x0019bf30 MAMechPatrolState::OnEnter
void MAMechPatrolState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    static_cast<MAAIBrain*>(brain)->m_defending = false;
    if (!static_cast<MAAIBrain*>(brain)->setMoveMode(2, 3)) // the waypoint route
        static_cast<MAAIBrain*>(brain)->setMoveMode(0, 3);  // else the road
}

// MA 0x0019bf70 MAMechPatrolState::OnUpdate
void MAMechPatrolState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    if (static_cast<MAAIBrain*>(brain)->m_body == nullptr)
        return;
    centreTorso(brain);
    static_cast<MAAIBrain*>(brain)->applyLocomotion(false, false, 0.0f);
}

// MA 0x001a1460 MAPatrolStateCommon::CanRun (slot 9)
bool MAMechPatrolState::canRun(engine::MoeAIBrainRoot* brain) {
    return MAPatrolStateCommon::canRun(*this, brain);
}

// --- Defend --------------------------------------------------------------------------------------

// MA 0x0019bfd0 MAMechDefendState::MAMechDefendState
MAMechDefendState::MAMechDefendState() : MoeAIState("Mech Defend") {}

// MA 0x0019c0f0 MAMechDefendState::ScalarDeletingDtor, MA 0x0019bff0
// MAMechDefendState::~MAMechDefendState
MAMechDefendState::~MAMechDefendState() = default;

// MA 0x001a61a0 MADefendStateCommon::OnEnter (slot 5)
void MAMechDefendState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MADefendStateCommon::onEnter(*this, machine, brain);
}

// MA 0x0019c000 MAMechDefendState::OnUpdate
void MAMechDefendState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    if (static_cast<MAAIBrain*>(brain)->m_body == nullptr)
        return;
    centreTorso(brain);
    if (ai_state::findByUid(brain->m_owner, static_cast<MAAIBrain*>(brain)->m_defendUid) == nullptr)
        static_cast<MAAIBrain*>(brain)->m_defending = false;
    static_cast<MAAIBrain*>(brain)->applyLocomotion(false, false, 0.0f);
}

// MA 0x001a6290 MADefendStateCommon::CanRun (slot 9)
bool MAMechDefendState::canRun(engine::MoeAIBrainRoot* brain) {
    return MADefendStateCommon::canRun(*this, brain);
}

// --- Follow --------------------------------------------------------------------------------------

// MA 0x0019c070 MAMechFollowState::MAMechFollowState
MAMechFollowState::MAMechFollowState() : MoeAIState("Mech Follow") {}

// MA 0x0019c110 MAMechFollowState::ScalarDeletingDtor, MA 0x0019c090
// MAMechFollowState::~MAMechFollowState
MAMechFollowState::~MAMechFollowState() = default;

// MA 0x001a6310 MAFollowStateCommon::OnEnter (slot 5)
void MAMechFollowState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MAFollowStateCommon::onEnter(*this, machine, brain);
}

// MA 0x0019c300 MAMechFollowState::OnUpdate: MoeAIState's; with a body, the
// torso back to centre, then the follow (ai_state::updateFollow): when the
// followed entity is seen (a line of fire from 8 above) and the way is clear
// and allowed, head for the point 0.6 follow radii from it (or stay inside
// the radius); otherwise path to it on the 'Mech map (30-unit node search,
// 2 ms), failing that go to where it was last seen (more than 5 away) or the
// 0.6-radius point; then match its speed.
void MAMechFollowState::onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    if (static_cast<MAAIBrain*>(brain)->m_body == nullptr)
        return;
    centreTorso(brain);
    ai_state::updateFollow(brain);
}

// MA 0x001a15f0 MAFollowStateCommon::OnExit (slot 7)
void MAMechFollowState::onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MAFollowStateCommon::onExit(*this, machine, brain);
}

// MA 0x001a63a0 MAFollowStateCommon::CanRun (slot 9)
bool MAMechFollowState::canRun(engine::MoeAIBrainRoot* brain) {
    return MAFollowStateCommon::canRun(*this, brain);
}

// --- Attack (OnUpdate in MAMechAttackState.cpp) --------------------------------------------------

// MA 0x0019c130 MAMechAttackState::MAMechAttackState
MAMechAttackState::MAMechAttackState() : MoeAIState("Mech Attack") {
    m_priority = 0;
}

// MA 0x0019c150 MAMechAttackState::ScalarDeletingDtor, MA 0x0019c0a0
// MAMechAttackState::~MAMechAttackState
MAMechAttackState::~MAMechAttackState() = default;

// MA 0x0019c170 MAMechAttackState::OnEnter: MoeAIState's; move mode 4; the
// first-shot reaction cleared; the defensive device ready in 20 s (2 s in
// the 'Mech states 0x13 and 0x14).
void MAMechAttackState::onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    engine::MoeEntity* const owner = brain->m_owner;
    static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
    static_cast<MAAIBrain*>(brain)->m_reactionDone = false;
    static_cast<MAAIBrain*>(brain)->m_reactionTime = 0.0f;
    static_cast<MAAIBrain*>(brain)->m_nextDefenseTime = static_cast<float>(ai_state::gameTime() + 20.0f);
    const std::int32_t state = asMech(owner)->mechType();
    if (state == 0x13 || state == 0x14)
        static_cast<MAAIBrain*>(brain)->m_nextDefenseTime = static_cast<float>(ai_state::gameTime() + 2.0f);
}

// MA 0x0019c1e0 MAMechAttackState::CanRun (ai.md 2.5): MoeAIState's, a body,
// not following; the group's MAAttack behaviour's target when it has one;
// otherwise a target that is not cloaked against us, inside the Engagement
// Radius, or (already attacking) the Disengage Radius, with a weapon group
// selected (the brain's slot 8, which selects the first one).
bool MAMechAttackState::canRun(engine::MoeAIBrainRoot* brain) {
    if (!MoeAIState::canRun(brain) || static_cast<MAAIBrain*>(brain)->m_body == nullptr)
        return false;
    // (IsKindOf(MAMech) on the owner, the answer dropped)
    engine::MoeEntity* const owner = brain->m_owner;
    if (static_cast<MAAIBrain*>(brain)->m_following)
        return false;
    if (engine::MoeEntity* group = static_cast<MAAIBrain*>(brain)->m_group) {
        engine::MoeEntity* behaviour = static_cast<const MAAIGroup*>(group)->behavior();
        if (behaviour != nullptr && behaviour->isExactly(ai_state::attackClassId())) {
            if (engine::MoeEntity* scripted = static_cast<MAAIBrain*>(brain)->scriptedAttackTarget()) {
                static_cast<MAAIBrain*>(brain)->selectWeaponGroup(); // slot 8, its answer unused here
                static_cast<MAAIBrain*>(brain)->m_target = scripted;
                return true;
            }
        }
    }
    engine::MoeEntity* const target = static_cast<MAAIBrain*>(brain)->m_target;
    if (target == nullptr)
        return false;
    const bool engaged = brain->currentSubState() == this;
    if (MAWpnGrp::isTargetCloaked(asCorporal(owner), target))
        return false;
    MAMover* const mover = ai_state::asMover(owner);
    const float engage = mover != nullptr ? mover->engageRadius() : 0.0f;       // +0x1a0
    const float disengage = mover != nullptr ? mover->disengageRadius() : 0.0f; // +0x1a4
    if (MAWpnGrp::inRange(asCorporal(target), asCorporal(owner), engage, false) &&
        static_cast<MAAIBrain*>(brain)->selectWeaponGroup() != nullptr)
        return true;
    return engaged && MAWpnGrp::inRange(asCorporal(target), asCorporal(owner), disengage, false) &&
           static_cast<MAAIBrain*>(brain)->selectWeaponGroup() != nullptr;
}

} // namespace ma::game
