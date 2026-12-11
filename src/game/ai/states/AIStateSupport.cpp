#include "game/ai/states/AIStateSupport.h"

#include "core/Geometry.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/ai/MoePath.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "game/ai/states/G12Pending.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"
#include "game/mech/MAPhysicsBody.h"

namespace ma::game::ai_state {

namespace pending = g12_pending;

X87 gameTime() {
    return engine::gameTimer().gameTime();
}

std::uint32_t gameTimeMs() {
    return engine::gameTimer().gameTimeMs();
}

std::uint32_t personClassId() {
    static const std::uint32_t id = engine::classId("MAPerson");
    return id;
}

std::uint32_t tankClassId() {
    static const std::uint32_t id = engine::classId("MATank");
    return id;
}

std::uint32_t attackClassId() {
    static const std::uint32_t id = engine::classId("MAAttack");
    return id;
}

engine::MoePhysicsBody* bodyOf(engine::MoeEntity* entity) {
    MACorporal* c = asCorporal(entity);
    return c != nullptr ? c->physicsBody() : nullptr;
}

MAPhysicsBody* physicsOf(engine::MoeEntity* entity) {
    // MACorporal::CreatePhysicsBody makes every corporal's body an
    // MAPhysicsBody.
    return static_cast<MAPhysicsBody*>(bodyOf(entity));
}

MAMover* asMover(engine::MoeEntity* entity) {
    static const std::uint32_t moverId = engine::classId("MAMover");
    if (entity == nullptr || !entity->isKindOf(moverId))
        return nullptr;
    return static_cast<MAMover*>(entity);
}

engine::MoeEntity* findByUid(engine::MoeEntity* owner, std::uint32_t uid) {
    if (owner == nullptr || owner->library() == nullptr)
        return nullptr;
    return owner->library()->findByUid(uid, true);
}

// MA 0x0019c300 MAMechFollowState::OnUpdate, MA 0x001a0f50
// MAPersonFollowState::OnUpdate: their common part.
void updateFollow(engine::MoeAIBrainRoot* brain) {
    engine::MoeEntity* const owner = brain->m_owner;
    engine::MoeEntity* const follow = findByUid(owner, pending::MAAIBrain_followUid(brain));
    if (follow == nullptr)
        pending::MAAIBrain_setFollowing(brain, false);
    engine::MoePhysicsBody* const body = pending::MAAIBrain_body(brain);
    engine::MoePhysicsBody* const followBody = bodyOf(follow);
    if (body == nullptr || followBody == nullptr)
        return; // OpenMA: the original reads the missing entity's body
    const Vec3 own = body->state().position;
    const Vec3 fp = followBody->state().position;
    // The ray from the followed entity back towards this unit.
    Ray back;
    back.set(fp, own - fp);
    const Vec3 ownEye{own.x, static_cast<float>(static_cast<X87>(own.y) + 8.0f), own.z};
    const Vec3 followEye{fp.x, static_cast<float>(static_cast<X87>(fp.y) + 8.0f), fp.z};
    bool canSee = false;
    if (pending::MAWpnGrp_hasLineOfFire(ownEye, followEye, owner, follow, 2)) {
        pending::MAAIBrain_setLastSeen(brain, fp);
        canSee = true;
    }
    pending::SweepHit info;
    bool clear = !pending::MAWpnGrp_evaluateTarget(owner, fp - own, info);
    if (MAPhysicsBody* zone = physicsOf(owner); zone != nullptr && !zone->isZoneAllowed(own))
        clear = false;
    const float radius = pending::MAAIBrain_followRadius(brain);
    const X87 ax = static_cast<X87>(own.x) - fp.x;
    const X87 ay = static_cast<X87>(own.y) - fp.y;
    const X87 az = static_cast<X87>(own.z) - fp.z;
    const auto excess = static_cast<float>(((az * az + ay * ay) + ax * ax) - static_cast<X87>(radius) * radius);
    if (canSee && clear) {
        pending::MAAIBrain_setMoveMode(brain, 4, 3);
        if (!(excess <= 0.0f))
            pending::MAAIBrain_setMoveGoal(brain, back.pointAt(static_cast<float>(static_cast<X87>(radius) * 0.6f)));
        else
            pending::MAAIBrain_setMoveGoal(brain, own);
    } else if (pending::MAAIBrain_moveMode(brain) == 1) {
        if (pending::MAAIBrain_pathDone(brain))
            pending::MAAIBrain_setMoveMode(brain, 4, 3);
    } else if (engine::MoeEntity* db = pending::MAAIBrain_pathDB(brain)) {
        if (engine::MoePathGraph* graph = pending::MAPathDB_getGraph(db, 0)) {
            engine::MoePathNode* from = graph->findNearestNode(own, 0, 30.0f);
            engine::MoePathNode* to = graph->findNearestNode(fp, 0, 30.0f);
            pending::MAAIBrain_setPathGraph(brain, graph);
            if (engine::MoePath* path = pending::MAAIBrain_path(brain))
                path->compute(from, to, 2.0f);
            if (!pending::MAAIBrain_setMoveMode(brain, 1, 3)) {
                pending::MAAIBrain_setMoveMode(brain, 4, 3);
                const Vec3 seen = pending::MAAIBrain_lastSeen(brain);
                if (seen.lengthSquared() != 0.0 && engine::vec3Length(own - seen) > 5.0f)
                    pending::MAAIBrain_setMoveGoal(brain, seen);
                else
                    pending::MAAIBrain_setMoveGoal(brain,
                                                   back.pointAt(static_cast<float>(static_cast<X87>(radius) * 0.6f)));
            }
        }
    }
    // Keep pace with the followed entity: its speed, nothing below 5, full
    // speed when it is far, unseen or blocked.
    const Vec3& v = followBody->state().velocity;
    auto speed = static_cast<float>(math::sqrtClamped(
        static_cast<float>((static_cast<X87>(v.x) * v.x + static_cast<X87>(v.y) * v.y) + static_cast<X87>(v.z) * v.z)));
    if (excess > 10000.0f || !clear || !canSee)
        speed = 100.0f;
    else if (speed < 5.0f)
        speed = 0.0f;
    pending::MAAIBrain_applyLocomotion(brain, false, false, speed);
}

DangerPoints& dangerPoints() {
    static DangerPoints points;
    return points;
}

} // namespace ma::game::ai_state
