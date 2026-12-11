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
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAPathDB.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"
#include "game/mech/MAPhysicsBody.h"
#include "game/weapons/MAWpnGrp.h"

namespace ma::game::ai_state {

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
    engine::MoeEntity* const follow = findByUid(owner, static_cast<MAAIBrain*>(brain)->m_followUid);
    if (follow == nullptr)
        static_cast<MAAIBrain*>(brain)->m_following = false;
    engine::MoePhysicsBody* const body = static_cast<MAAIBrain*>(brain)->m_body;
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
    if (MAWpnGrp::hasLineOfFire(ownEye, followEye, asCorporal(owner), follow, 2)) {
        static_cast<MAAIBrain*>(brain)->m_lastSeen = fp;
        canSee = true;
    }
    ObstacleHit info;
    bool clear = !MAWpnGrp::probeTerrain(asCorporal(owner), fp - own, info);
    if (MAPhysicsBody* zone = physicsOf(owner); zone != nullptr && !zone->isZoneAllowed(own))
        clear = false;
    const float radius = static_cast<MAAIBrain*>(brain)->m_followRadius;
    const X87 ax = static_cast<X87>(own.x) - fp.x;
    const X87 ay = static_cast<X87>(own.y) - fp.y;
    const X87 az = static_cast<X87>(own.z) - fp.z;
    const auto excess =
        static_cast<float>(((az * az + ay * ay) + ax * ax) - static_cast<X87>(radius) * radius);
    if (canSee && clear) {
        static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
        if (!(excess <= 0.0f))
            static_cast<MAAIBrain*>(brain)->m_moveTarget =
                back.pointAt(static_cast<float>(static_cast<X87>(radius) * 0.6f));
        else
            static_cast<MAAIBrain*>(brain)->m_moveTarget = own;
    } else if (static_cast<MAAIBrain*>(brain)->m_moveMode == 1) {
        if (static_cast<MAAIBrain*>(brain)->m_pathDone)
            static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
    } else if (engine::MoeEntity* db =
                   static_cast<engine::MoeEntity*>(static_cast<MAAIBrain*>(brain)->m_pathDb)) {
        if (engine::MoePathGraph* graph = static_cast<MAPathDB*>(db)->graph(0)) {
            engine::MoePathNode* from = graph->findNearestNode(own, 0, 30.0f);
            engine::MoePathNode* to = graph->findNearestNode(fp, 0, 30.0f);
            static_cast<MAAIBrain*>(brain)->m_path.m_graph = graph;
            if (engine::MoePath* path = &static_cast<MAAIBrain*>(brain)->m_path)
                path->compute(from, to, 2.0f);
            if (!static_cast<MAAIBrain*>(brain)->setMoveMode(1, 3)) {
                static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
                const Vec3 seen = static_cast<MAAIBrain*>(brain)->m_lastSeen;
                if (seen.lengthSquared() != 0.0 && engine::vec3Length(own - seen) > 5.0f)
                    static_cast<MAAIBrain*>(brain)->m_moveTarget = seen;
                else
                    static_cast<MAAIBrain*>(brain)->m_moveTarget =
                        back.pointAt(static_cast<float>(static_cast<X87>(radius) * 0.6f));
            }
        }
    }
    // Keep pace with the followed entity: its speed, nothing below 5, full
    // speed when it is far, unseen or blocked.
    const Vec3& v = followBody->state().velocity;
    auto speed = static_cast<float>(math::sqrtClamped(static_cast<float>(
        (static_cast<X87>(v.x) * v.x + static_cast<X87>(v.y) * v.y) + static_cast<X87>(v.z) * v.z)));
    if (excess > 10000.0f || !clear || !canSee)
        speed = 100.0f;
    else if (speed < 5.0f)
        speed = 0.0f;
    static_cast<MAAIBrain*>(brain)->applyLocomotion(false, false, speed);
}

DangerPoints& dangerPoints() {
    static DangerPoints points;
    return points;
}

} // namespace ma::game::ai_state
