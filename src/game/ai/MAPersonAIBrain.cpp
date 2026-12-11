#include "game/ai/MAPersonAIBrain.h"

#include "engine/physics/MoePhysicsBody.h"
#include "game/ai/AIClassIds.h"
#include "game/ai/AIStates.h"
#include "game/ai/states/MAPersonStates.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"
#include "game/units/MAPerson.h"
#include "game/weapons/MAWpnGrp.h"

namespace ma::game {

using engine::MoeEntity;
namespace ids = ai_class_ids;

// MA 0x0018c4e0 MAPersonAIBrain::MAPersonAIBrain
MAPersonAIBrain::MAPersonAIBrain() {
    addState(*this, std::make_unique<MAPersonWalkingState>(), 0);
    addState(*this, std::make_unique<MAPersonFleeState>(), 0);
}

// MA 0x0018c640 (scalar deleting), MA 0x0018c4d0
MAPersonAIBrain::~MAPersonAIBrain() = default;

// MA 0x0018c9f0 MAPersonAIBrain::Attach. The original asks IsKindOf(MAPerson)
// twice and only uses the second answer.
bool MAPersonAIBrain::attach(MoeEntity* owner) {
    if (!MAAIBrain::attach(owner)) // MA 0x00189fa0
        return false;
    const bool soldier = static_cast<const MAPerson*>(owner)->isSoldier(); // +0x3f0
    if (soldier)
        addSoldierStates(owner);
    if (owner->isKindOf(ids::MAPerson()) && m_unit != nullptr) {
        m_radius = m_unit->engageRadius(); // +0x1a0
        if (!static_cast<const MAPerson*>(owner)->isSoldier())
            m_unit->setNation(5); // +0x90, the NPCs
    }
    return true;
}

// MA 0x0018c660 (unnamed)
void MAPersonAIBrain::refresh() {
    refreshTarget(); // MA 0x0018a420
    m_lastTarget = m_target;
    if (m_target != nullptr) {
        MACorporal* target = asCorporal(m_target);
        if (target != nullptr && target->physicsBody() != nullptr) // MA 0x000e5e30
            m_targetPosition = target->physicsBody()->state().position;
    }
}

// MA 0x0018c6a0 (unnamed; OpenMA: MoveTo)
bool MAPersonAIBrain::moveTo(const Vec3& point, bool run, bool /*face*/, float speed, bool /*jump*/) {
    if (!MAAIBrain::moveTo(point, run, false, 0.0f, false)) // MA 0x0018a8f0
        return false;
    if (MAWpnGrp::withinRangeXZ(m_body->state().position, point, 10.0f)) { // MA 0x00114120
        probeAhead(true);
        return true;
    }
    float throttle;
    if (speed == 0.0f)
        throttle = run ? 100.0f : 30.0f;
    else
        throttle = static_cast<float>((static_cast<X87>(speed) / m_body->maxSpeed()) * 100.0f); // body +0x114
    AISteering::Request params;
    params.speedPercent = throttle;
    params.reverse = false;
    m_steering.setGoal(point); // MA 0x0019e3c0
    Vec3 steered;
    steered = m_steering.steer(params); // MA 0x0019fbf0
    probeAhead(true);
    return false;
}

// MA 0x0018c770 MAPersonAIBrain::AddSoldierStates
void MAPersonAIBrain::addSoldierStates(MoeEntity* person) {
    clearSubStates(); // MA 0x0021ba30
    addState(*this, std::make_unique<MAPersonPatrolState>(), ids::MAPatrol());
    addState(*this, std::make_unique<MAPersonDefendState>(), ids::MADefend());
    addState(*this, std::make_unique<MAPersonFollowState>(), ids::MAFollow());
    MACorporal* corporal = asCorporal(person);
    const bool buildings = corporal != nullptr && (corporal->corporalFlags() & 0x20000u) != 0; // +0x9c
    if (buildings)
        addState(*this, std::make_unique<MAPersonBuildingAttackState>(), 0);
    else
        addState(*this, std::make_unique<MAPersonAttackState>(), 0);
}

} // namespace ma::game
