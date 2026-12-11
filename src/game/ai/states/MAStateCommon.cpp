#include "game/ai/states/MAStateCommon.h"

#include "core/Geometry.h"
#include "core/Math.h"
#include "core/Scalar.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/ai/MoePath.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAAIGroup.h"
#include "game/ai/MADefend.h"
#include "game/ai/MAFollow.h"
#include "game/ai/MAPathDB.h"
#include "game/mech/MAMover.h"
#include "game/mech/MAPhysicsBody.h"
#include "game/weapons/MAWpnGrp.h"

namespace ma::game {

using engine::MoeAIBrainRoot;
using engine::MoeAIState;
using engine::MoeAIStateMachine;
using engine::MoeEntity;

namespace ai_state {

MAMover* owner(MoeAIBrainRoot* brain) {
    return asMover(brain->m_owner);
}

namespace {

float f(X87 v) {
    return static_cast<float>(v);
}

constexpr float kEyeHeight = 8.0f;     // MA 0x0030c064
constexpr float kApproach = 0.6f;      // MA 0x00302a58
constexpr float kNodeRadius = 30.0f;   // push 0x41f00000
constexpr float kPathBudgetMs = 2.0f;  // push 0x40000000
constexpr float kLastSeenNear = 5.0f;  // MA 0x002e9de8
constexpr float kFarBeyond = 10000.0f; // MA 0x00312894
constexpr float kFullSpeed = 100.0f;   // 0x42c80000
constexpr float kStandStill = 5.0f;    // MA 0x002e9de8

} // namespace

// MA 0x001a29a0 MAFlyerFollowState::OnUpdate (`ground` false)
// MA 0x001a7c70 MATankFollowState::OnUpdate
// MA 0x001a8400 MAVehicleFollowState::OnUpdate
// (from the follow target's lookup on; the three are one body, the Flyer's
// without the way and zone checks).
void followUpdate(MoeAIBrainRoot* brain, MAMover* unit, bool ground) {
    MAAIBrain& b = *static_cast<MAAIBrain*>(brain);
    MoeEntity* found = findByUid(unit, b.m_followUid);
    if (found == nullptr)
        b.m_following = false;
    MACorporal* followed = asCorporal(found);
    engine::MoePhysicsBody* fb = followed != nullptr ? followed->physicsBody() : nullptr;
    // OpenMA: the original goes on to read the missing entity's body through
    // a null pointer (and any entity's +0xa0 as its body); it stops here.
    if (fb == nullptr)
        return;

    const Vec3 self = b.m_body->state().position; // [esp+0x14]
    const Vec3 there = fb->state().position;      // [esp+0x20]
    Ray ray;                                      // from the followed entity towards the unit
    ray.set(there, Vec3{f(X87(self.x) - there.x), f(X87(self.y) - there.y), f(X87(self.z) - there.z)});
    const Vec3 eye{self.x, f(X87(self.y) + kEyeHeight), self.z};
    const Vec3 seenAt{there.x, f(X87(there.y) + kEyeHeight), there.z};
    bool seen = false;
    if (MAWpnGrp::hasLineOfFire(eye, seenAt, unit, followed, 2)) {
        b.m_lastSeen = there;
        seen = true;
    }
    bool clear = true;
    if (ground) {
        const Vec3 toward{f(X87(there.x) - self.x), f(X87(there.y) - self.y), f(X87(there.z) - self.z)};
        ObstacleHit drop; // MA 0x00114730's record, not read here
        clear = !MAWpnGrp::probeTerrain(unit, toward, drop);
        engine::MoePhysicsBody* body = unit->physicsBody();
        if (body != nullptr && !static_cast<MAPhysicsBody*>(body)->isZoneAllowed(self)) // MA 0x001880d0
            clear = false;
    }
    const X87 dx = X87(self.x) - there.x;
    const X87 dy = X87(self.y) - there.y;
    const X87 dz = X87(self.z) - there.z;
    const X87 radius = b.m_followRadius;
    const float beyond = f(((dz * dz + dy * dy) + dx * dx) - radius * radius); // [esp+0x3c]

    if (seen && clear) {
        static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
        if (beyond <= 0.0f)
            b.m_moveTarget = self;
        else
            b.m_moveTarget = ray.pointAt(f(X87(b.m_followRadius) * kApproach));
    } else if (b.m_moveMode == 1) {
        if (b.m_pathDone)
            static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
    } else if (b.m_pathDb != nullptr) {
        if (engine::MoePathGraph* graph = b.m_pathDb->graph(0); graph != nullptr) {
            engine::MoePathNode* start = graph->findNearestNode(self, 0, kNodeRadius);
            engine::MoePathNode* goal = graph->findNearestNode(there, 0, kNodeRadius);
            b.m_path.m_graph = graph;
            b.m_path.compute(start, goal, kPathBudgetMs);
            if (!static_cast<MAAIBrain*>(brain)->setMoveMode(1, 3)) {
                static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
                const Vec3 fromLastSeen{f(X87(self.x) - b.m_lastSeen.x), f(X87(self.y) - b.m_lastSeen.y),
                                        f(X87(self.z) - b.m_lastSeen.z)};
                if (b.m_lastSeen.lengthSquared() != 0.0 && engine::vec3Length(fromLastSeen) > kLastSeenNear)
                    b.m_moveTarget = b.m_lastSeen;
                else
                    b.m_moveTarget = ray.pointAt(f(X87(b.m_followRadius) * kApproach));
            }
        }
    }

    const Vec3& v = fb->state().velocity;
    auto speed = f(math::sqrtClamped(f((X87(v.x) * v.x + X87(v.y) * v.y) + X87(v.z) * v.z)));
    if (beyond > kFarBeyond || !clear || !seen)
        speed = kFullSpeed;
    else if (speed < kStandStill)
        speed = 0.0f;
    static_cast<MAAIBrain*>(brain)->applyLocomotion(false, false, speed);
}

} // namespace ai_state

namespace {

// The squad's behaviour when it is exactly of the class `classId`: the
// brain's group (+0x174), its behaviour (+0x9c) and MoeEntity::IsExactly (MA
// 0x0006d670).
MoeEntity* behaviorOfClass(MoeAIBrainRoot* brain, std::uint32_t classId) {
    MoeEntity* group = static_cast<MAAIBrain*>(brain)->m_group;
    if (group == nullptr)
        return nullptr;
    MoeEntity* behavior = static_cast<const MAAIGroup*>(group)->behavior();
    if (behavior == nullptr || !behavior->isExactly(classId))
        return nullptr;
    return behavior;
}

} // namespace

// MA 0x001a1460 MAPatrolStateCommon::CanRun
bool MAPatrolStateCommon::canRun(MoeAIState& state, MoeAIBrainRoot* brain) {
    return state.MoeAIState::canRun(brain);
}

// MA 0x001a61a0 MADefendStateCommon::OnEnter
void MADefendStateCommon::onEnter(MoeAIState& state, MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    state.MoeAIState::onEnter(machine, brain);
    static_cast<MAAIBrain*>(brain)->setMoveMode(2, 3);
    takeOrders(brain, brain->m_owner);
}

void MADefendStateCommon::takeOrders(MoeAIBrainRoot* brain, MoeEntity* unit) {
    MoeEntity* defend = behaviorOfClass(brain, engine::classId("MADefend"));
    if (defend == nullptr)
        return;
    const std::uint32_t uid = static_cast<const MADefend*>(defend)->defendUid(); // +0x98
    if (uid == 0 || unit == nullptr ||
        ai_state::findByUid(unit, uid) == nullptr) // OpenMA: also without a unit
        return;
    MAAIBrain& b = *static_cast<MAAIBrain*>(brain);
    b.m_defendUid = static_cast<const MADefend*>(defend)->defendUid();
    b.m_defending = true;
    b.m_defendRadius = static_cast<const MADefend*>(defend)->defendRadius(); // +0x9c
}

// MA 0x001a6290 MADefendStateCommon::CanRun
bool MADefendStateCommon::canRun(MoeAIState& state, MoeAIBrainRoot* brain) {
    if (!state.MoeAIState::canRun(brain) || !static_cast<MAAIBrain*>(brain)->m_defending)
        return false;
    return behaviorOfClass(brain, engine::classId("MADefend")) != nullptr;
}

// MA 0x001a6310 MAFollowStateCommon::OnEnter
void MAFollowStateCommon::onEnter(MoeAIState& state, MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    state.MoeAIState::onEnter(machine, brain);
    static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
    takeOrders(brain, brain->m_owner);
}

void MAFollowStateCommon::takeOrders(MoeAIBrainRoot* brain, MoeEntity* unit) {
    MoeEntity* follow = behaviorOfClass(brain, engine::classId("MAFollow"));
    if (follow == nullptr)
        return;
    const std::uint32_t uid = static_cast<const MAFollow*>(follow)->followUid(); // +0x98
    if (uid == 0 || unit == nullptr ||
        ai_state::findByUid(unit, uid) == nullptr) // OpenMA: also without a unit
        return;
    MAAIBrain& b = *static_cast<MAAIBrain*>(brain);
    b.m_following = true;
    b.m_followUid = static_cast<const MAFollow*>(follow)->followUid();
    b.m_followRadius = static_cast<const MAFollow*>(follow)->followRadius(); // +0x9c
}

// MA 0x001a15f0 MAFollowStateCommon::OnExit
void MAFollowStateCommon::onExit(MoeAIState& state, MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    static_cast<MAAIBrain*>(brain)->m_following = false;
    state.MoeAIState::onExit(machine, brain); // MA 0x00011b40, the shared no-op
}

// MA 0x001a63a0 MAFollowStateCommon::CanRun
bool MAFollowStateCommon::canRun(MoeAIState& state, MoeAIBrainRoot* brain) {
    if (!state.MoeAIState::canRun(brain) || !static_cast<MAAIBrain*>(brain)->m_following)
        return false;
    return behaviorOfClass(brain, engine::classId("MAFollow")) != nullptr;
}

// MA 0x001a60e0 MAGroundVehicleStateCommon::OnEnter
void MAGroundVehicleStateCommon::onEnter(MoeAIState& state, MoeAIStateMachine* machine,
                                         MoeAIBrainRoot* brain) {
    state.MoeAIState::onEnter(machine, brain);
    if (!static_cast<MAAIBrain*>(brain)->setMoveMode(2, 3))
        static_cast<MAAIBrain*>(brain)->setMoveMode(0, 1);
}

} // namespace ma::game
