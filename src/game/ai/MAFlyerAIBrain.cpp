#include "game/ai/MAFlyerAIBrain.h"

#include "core/Geometry.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/AIClassIds.h"
#include "game/ai/AIStates.h"
#include "game/ai/G11Pending.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"

namespace ma::game {

using engine::MoeEntity;
namespace pending = g11_pending;
namespace ids = ai_class_ids;

namespace {

// The flyer kinds and states MAMover's subclass MAFlyer keeps (unit G10;
// the names are inferred from the brains' use: the dropship's brain lands).
constexpr std::uint32_t kFlyerPlane = 0x3ac;      // climbs with ClimbPlane
constexpr std::uint32_t kFlyerDropship = 0x3cc;   // lands; ClimbDropship
constexpr std::uint32_t kFlyerHelicopter = 0x3cd; // ClimbHelicopter; runs while airborne
constexpr std::uint32_t kFlyerFastClimb = 0x445;  // the dropship climbs at 20
constexpr std::uint32_t kFlyerForceClimb = 0x447; // climbs on the ground too

// The top of an entity's node's world box: its extent's y plus its centre's
// (MA 0x0004dd10 SceneNode::ComputeWorldOBB), unrounded.
bool nodeTop(MoeEntity* entity, X87& top) {
    MACorporal* corporal = asCorporal(entity);
    engine::SceneNode* node = corporal ? corporal->sceneNode() : nullptr; // +0xa8
    if (node == nullptr)
        return false;
    const Obb box = node->computeWorldObb();
    top = static_cast<X87>(box.extent.y) + box.center.y;
    return true;
}

// The shared body of the three climbs (0.5 of the distance a second, at most
// 10 (the tables 0x0034dab8/0x0034dabc, 0x0034dac0/0x0034dac4,
// 0x0034dac8/0x0034dacc), at least 2; 20 for a fast-climbing dropship; at
// least 7 while climbing first) once the height is more than 2 away. The
// distance is |body y - height| rounded.
bool climbRate(MAFlyerAIBrain& brain, float& rate, float& distance, bool fast) {
    const float dy = static_cast<float>(static_cast<X87>(brain.m_body->state().position.y) - brain.m_height);
    distance = static_cast<float>(math::abs(dy)); // MA 0x001f5870
    if (!(distance > 2.0f))                       // MA 0x002eaa64
        return false;
    X87 value = static_cast<X87>(0.5f) * distance;
    if (value > 10.0f)
        value = 10.0f;
    if (value < 2.0f)
        value = 2.0f;
    if (fast)
        value = 20.0f;
    if (brain.m_climbing && value < 7.0f) // MA 0x00311854
        value = 7.0f;
    rate = static_cast<float>(value);
    return true;
}

} // namespace

// MA 0x0018ca70 MAFlyerAIBrain::MAFlyerAIBrain
MAFlyerAIBrain::MAFlyerAIBrain() {
    addState(*this, pending::MAFlyerPatrolState_create(), ids::MAPatrol());
    addState(*this, pending::MAFlyerDefendState_create(), ids::MADefend());
    addState(*this, pending::MAFlyerFollowState_create(), ids::MAFollow());
    addState(*this, pending::MAFlyerAttackState_create(), 0);
}

// MA 0x0018cce0 (scalar deleting), MA 0x0018ca60
MAFlyerAIBrain::~MAFlyerAIBrain() = default;

// MA 0x0018cd00 (unnamed; OpenMA: Attach)
bool MAFlyerAIBrain::attach(MoeEntity* owner) {
    if (!MAAIBrain::attach(owner)) // MA 0x00189fa0
        return false;
    if (owner->isKindOf(ids::MAFlyer()) && m_unit != nullptr) {
        m_radius = m_unit->engageRadius();
        m_lastWaypoint = m_unit->physicsBody()->state().position;
        if (pending::MAFlyer_byte(owner, kFlyerDropship)) {
            clearSubStates(); // MA 0x0021ba30
            addState(*this, pending::MAFlyerDropshipLandingState_create(), 0);
            m_climbing = false;
            m_height = m_body->state().position.y;
        }
    }
    return true;
}

// MA 0x00190e80
void MAFlyerAIBrain::refresh() {
    refreshTarget();
}

// MA 0x0018cdf0 (unnamed; OpenMA: AfterMove)
void MAFlyerAIBrain::afterMove() {
    probeAhead(true); // MA 0x0018b280
}

// MA 0x0018d3c0 (unnamed; OpenMA: MoveTo). A helicopter in the air always
// runs. Climbing first (or in mode FlyerPoint) it only climbs, until within
// 2.5 of the height. Otherwise the throttle (30, 100 to run, or the speed's
// percent of the maximum; the helper's first parameter too in throttle mode
// 3) goes to the helper, and the flyer has arrived within its half length +
// 5 or once it passed the point. In the air it sets its height 8 over what
// lies ahead: the obstacle the helper steers around, or what a 300 probe
// toward the point meets (an entity's box top, else the highest of the
// ground there and 10 and 20 past it). Then the flyer's kind climbs.
bool MAFlyerAIBrain::moveTo(const Vec3& point, bool run, bool face, float speed, bool /*jump*/) {
    if (!MAAIBrain::moveTo(point, run, false, 0.0f, false)) // MA 0x0018a8f0
        return false;
    MoeEntity* flyer = m_owner;
    bool fast = run;
    if (pending::MAFlyer_byte(flyer, kFlyerHelicopter) && m_body->isAirborne(m_body->state())) // slot 3
        fast = true;
    if (m_moveMode == move_mode::FlyerPoint || m_climbing) {
        if (static_cast<X87>(m_height) - m_body->state().position.y < 2.5f) // MA 0x00311858
            m_climbing = false;
        climbPlane();
        afterMove(); // slot 14
        return false;
    }
    X87 percent;
    if (speed == 0.0f)
        percent = fast ? 100.0f : 30.0f;
    else
        percent = (static_cast<X87>(speed) / m_body->maxSpeed()) * 100.0f;
    AISteerParams params;
    params.throttlePercent = static_cast<float>(percent);
    if (m_throttleMode == 3)
        params.field0 = static_cast<float>(percent);
    params.face = face;
    pending::AISteering_setTarget(m_steering, point); // MA 0x0019e3c0
    Vec3 steered;
    pending::AISteering_steer(m_steering, steered, params); // MA 0x0019fbf0
    const Vec3& at = m_body->state().position;
    const float reach =
        static_cast<float>(static_cast<X87>(pending::AISteering_halfLength(m_steering)) + 5.0f); // +0x64
    bool arrived = pending::withinDistance(at, point, reach); // MA 0x00114120
    if (!arrived) {
        const X87 a = static_cast<X87>(point.x) - m_lastWaypoint.x;
        const X87 b = static_cast<X87>(point.z) - m_lastWaypoint.z;
        const X87 c = static_cast<X87>(point.x) - at.x;
        const X87 d = static_cast<X87>(point.z) - at.z;
        if (d * b + c * a <= 0.0)
            arrived = true;
    }
    if (m_body->isAirborne(m_body->state())) {
        X87 top = 0.0;
        if (nodeTop(pending::AISteering_obstacle(m_steering), top)) { // +0x80
            setHeight(static_cast<float>(top + 8.0f), false, true);   // MA 0x0030c064
        } else {
            Vec3 direction{static_cast<float>(static_cast<X87>(point.x) - at.x), 0.0f,
                           static_cast<float>(static_cast<X87>(point.z) - at.z)};
            direction.normalize(); // MA 0x00037c50
            m_lowObstacle = false;
            const Vec3 probe{static_cast<float>(static_cast<X87>(direction.x) * 300.0f), // MA 0x00304730
                             static_cast<float>(static_cast<X87>(direction.y) * 300.0f),
                             static_cast<float>(static_cast<X87>(direction.z) * 300.0f)};
            AIProbeHit hit;
            if (pending::MAWpnGrp_selectTarget(flyer, probe, hit, 5.0f, 1)) { // MA 0x00115300
                float ground = static_cast<float>(pending::MATerrain_heightXZ(hit.point.x, hit.point.z));
                X87 height = 0.0;
                if (hit.entity != nullptr) {
                    X87 entityTop = 0.0;
                    nodeTop(hit.entity, entityTop);
                    height = entityTop;
                } else {
                    if (hit.distance < 50.0f) // MA 0x002ecc68
                        m_lowObstacle = true;
                    Ray ray;
                    ray.set(at, direction); // MA 0x001f7d20
                    const Vec3 near = ray.pointAt(static_cast<float>(static_cast<X87>(hit.distance) + 10.0f));
                    const Vec3 far = ray.pointAt(static_cast<float>(static_cast<X87>(hit.distance) + 20.0f));
                    float ahead = static_cast<float>(pending::MATerrain_heightXZ(near.x, near.z));
                    const X87 beyond = pending::MATerrain_heightXZ(far.x, far.z);
                    if (!(ahead > beyond))
                        ahead = static_cast<float>(beyond);
                    if (!(ground > ahead))
                        ground = ahead;
                    height = ground;
                }
                setHeight(static_cast<float>(height + 8.0f), false, true);
            }
        }
    }
    if (pending::MAFlyer_byte(flyer, kFlyerPlane)) {
        climbPlane();
    } else if (pending::MAFlyer_byte(flyer, kFlyerDropship)) {
        if (m_body->isAirborne(m_body->state()) || pending::MAFlyer_byte(flyer, kFlyerForceClimb))
            climbDropship();
    } else if (pending::MAFlyer_byte(flyer, kFlyerHelicopter)) {
        if (m_body->isAirborne(m_body->state()) || pending::MAFlyer_byte(flyer, kFlyerForceClimb))
            climbHelicopter();
    }
    afterMove();
    return arrived;
}

// MA 0x0018ce00 (unnamed; OpenMA: SetHeight): the offset over the higher of
// the ground under the flyer and the target's ground (with `overTarget`),
// or over 0 without `overGround`. Over the target it stays at least 25 over
// the target's ground and 10 over its own; going lower it must have a clear
// line 100 ahead toward the move target at the new height, or else, when
// more than 15 lower, at half the drop.
void MAFlyerAIBrain::setHeight(float offset, bool overGround, bool overTarget) {
    const Vec3& at = m_body->state().position;
    const float ground = static_cast<float>(pending::MATerrain_heightXZ(at.x, at.z)); // MA 0x000de970
    X87 targetGround = 0.0f;
    if (m_target != nullptr && overTarget) {
        MACorporal* target = asCorporal(m_target);
        if (target != nullptr && target->physicsBody() != nullptr)
            targetGround = target->physicsBody()->state().groundHeight; // body +0x70
    }
    X87 base = ground > targetGround ? static_cast<X87>(ground) : targetGround;
    if (!overGround)
        base = 0.0f;
    float height = static_cast<float>(base + offset);
    if (!overTarget) {
        m_height = height;
        return;
    }
    const X87 overTargetMin = targetGround + 25.0f; // MA 0x002fd4d8
    if (height < overTargetMin)
        height = static_cast<float>(overTargetMin);
    const X87 overGroundMin = static_cast<X87>(ground) + 10.0f; // MA 0x002e8548
    if (height < overGroundMin)
        height = static_cast<float>(overGroundMin);
    if (!(height < m_height)) {
        m_height = height;
        return;
    }
    Vec3 from{at.x, height, at.z};
    Vec3 direction{static_cast<float>(static_cast<X87>(m_moveTarget.x) - at.x), 0.0f,
                   static_cast<float>(static_cast<X87>(m_moveTarget.z) - at.z)};
    direction.normalize();
    const float aheadZ = static_cast<float>(static_cast<X87>(direction.z) * 100.0f);
    Vec3 to{static_cast<float>(static_cast<X87>(direction.x) * 100.0f + from.x),
            static_cast<float>(static_cast<X87>(direction.y) * 100.0f + from.y),
            static_cast<float>(static_cast<X87>(aheadZ) + from.z)};
    if (pending::MAWpnGrp_hasLineOfFire(from, to, m_owner, 0, 2)) { // MA 0x00114b40
        m_height = height;
        return;
    }
    const X87 drop = static_cast<X87>(m_height) - height;
    if (!(drop > 15.0f)) // MA 0x00306770
        return;
    const X87 half = drop * 0.5f;
    from.y = static_cast<float>(static_cast<X87>(from.y) + half);
    to.y = static_cast<float>(half + to.y);
    if (pending::MAWpnGrp_hasLineOfFire(from, to, m_owner, 0, 2))
        m_height = from.y;
}

// MA 0x0018d010 (unnamed; OpenMA: ClimbPlane): a height under the body's
// ground becomes the ground + 5 first.
bool MAFlyerAIBrain::climbPlane() {
    if (m_height < m_body->state().groundHeight) // body +0x70
        m_height = static_cast<float>(static_cast<X87>(m_body->state().groundHeight) + 5.0f);
    engine::MoePhysicsBody* body = m_unit->physicsBody(); // MA 0x000e5e30
    float rate = 0.0f;
    float distance = 0.0f;
    if (!climbRate(*this, rate, distance, false))
        return false;
    const float sign = m_body->state().position.y > m_height ? -1.0f : 1.0f;
    body->freeState().velocity =
        Vec3{0.0f, static_cast<float>(static_cast<X87>(sign) * rate), 0.0f}; // +0x1ac
    return true;
}

// MA 0x0018d130 (unnamed; OpenMA: ClimbDropship): a height under the
// ground becomes the ground; a dropship with +0x445 climbs at 20.
bool MAFlyerAIBrain::climbDropship() {
    if (m_height < m_body->state().groundHeight)
        m_height = m_body->state().groundHeight;
    engine::MoePhysicsBody* body = m_unit->physicsBody();
    const bool fast = pending::MAFlyer_byte(m_owner, kFlyerFastClimb);
    float rate = 0.0f;
    float distance = 0.0f;
    if (!climbRate(*this, rate, distance, fast))
        return false;
    const float sign = m_body->state().position.y > m_height ? -1.0f : 1.0f;
    body->freeState().velocity = Vec3{0.0f, static_cast<float>(static_cast<X87>(sign) * rate), 0.0f};
    return true;
}

// MA 0x0018d270 (unnamed; OpenMA: ClimbHelicopter): as the dropship's
// without the fast climb; within 2 of the height the free velocity is
// cleared.
bool MAFlyerAIBrain::climbHelicopter() {
    if (m_height < m_body->state().groundHeight)
        m_height = m_body->state().groundHeight;
    engine::MoePhysicsBody* body = m_unit->physicsBody();
    float rate = 0.0f;
    float distance = 0.0f;
    if (!climbRate(*this, rate, distance, false)) {
        body->freeState().velocity = Vec3{0.0f, 0.0f, 0.0f};
        return false;
    }
    const float sign = m_body->state().position.y > m_height ? -1.0f : 1.0f;
    body->freeState().velocity = Vec3{0.0f, static_cast<float>(static_cast<X87>(sign) * rate), 0.0f};
    return true;
}

} // namespace ma::game
