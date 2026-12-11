#include "game/ai/states/AISteering.h"

#include "core/Geometry.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAMechAIBrain.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMech.h"
#include "game/units/MAFlyer.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/world/GameClassIds.h"
#include "game/world/terrain/MATerrain.h"

namespace ma::game {

namespace {

std::uint32_t flyerClassId() { // 0x388b84
    static const std::uint32_t id = engine::classId("MAFlyer");
    return id;
}
std::uint32_t tankClassId() { // 0x388e60
    static const std::uint32_t id = engine::classId("MATank");
    return id;
}

// The steering's speed limit: the body's maximum speed times the requested
// percent (each steer begins with it, stored as a float).
float speedLimit(const engine::MoePhysicsBody& body, float percent) {
    return static_cast<float>((static_cast<X87>(body.maxSpeed()) * percent) * 0.01f);
}

// force += desired - velocity, in the operation order every desired-velocity
// steer ends with: x rounded before its sum, y not, z's product rounded
// first (it was spilled).
void accumulate(Vec3& force, X87 dx, X87 dy, float dz, const Vec3& velocity) {
    const auto fx = static_cast<float>(dx - velocity.x);
    const X87 fy = dy - velocity.y;
    const X87 fz = static_cast<X87>(dz) - velocity.z;
    force.x = static_cast<float>(static_cast<X87>(fx) + force.x);
    force.y = static_cast<float>(fy + force.y);
    force.z = static_cast<float>(fz + force.z);
}

Vec3 scaled(const Vec3& v, float s) {
    return {static_cast<float>(static_cast<X87>(s) * v.x), static_cast<float>(static_cast<X87>(s) * v.y),
            static_cast<float>(static_cast<X87>(s) * v.z)};
}

// (x*x + y*y) + z*z at 53 bits.
X87 squaredLength(const Vec3& v) {
    return (static_cast<X87>(v.x) * v.x + static_cast<X87>(v.y) * v.y) + static_cast<X87>(v.z) * v.z;
}

engine::MoePhysicsBody* bodyOf(engine::MoeEntity* entity) {
    MACorporal* c = asCorporal(entity);
    return c != nullptr ? c->physicsBody() : nullptr;
}

} // namespace

// MA 0x0019eb20 (unnamed; OpenMA: AISteering::Attach)
void AISteering::attach(engine::MoeAIBrainRoot* brain) {
    m_brain = brain;
    m_body = static_cast<MAAIBrain*>(brain)->m_body; // +0x24
    m_owner = brain->m_owner;                        // +0x20
    updateArriveRadius(0.0f);
    if (MACorporal* c = asCorporal(m_owner); c != nullptr && c->sceneNode() != nullptr) {
        // SceneNode::ComputeWorldOBB (MA 0x0004dd10): +0x38 the box's third
        // extent, +0x3c its first.
        const Obb box = c->sceneNode()->computeWorldObb();
        m_halfDepth = box.extent.z;
        m_halfWidth = box.extent.x;
    }
    if (m_owner == nullptr)
        return; // OpenMA: the original has an owner here
    if (m_owner->isKindOf(flyerClassId())) {
        m_isFlyer = true;
        if (static_cast<const MAFlyer*>(m_owner)->isHelicopter()) {
            m_isHelicopter = true;
            return;
        }
        if (static_cast<const MAFlyer*>(m_owner)->isPlane())
            m_isPlane = true;
        return;
    }
    if (m_owner->isExactly(class_ids::MAMech())) {
        m_isMech = true;
        return;
    }
    if (m_owner->isExactly(tankClassId()))
        m_isTank = true;
}

// MA 0x0019e3c0 (unnamed; OpenMA: AISteering::SetGoal)
void AISteering::setGoal(const Vec3& p) {
    const auto dx = static_cast<float>(static_cast<X87>(p.x) - m_goal.x);
    const auto dz = static_cast<float>(static_cast<X87>(p.z) - m_goal.z);
    const auto adz = static_cast<float>(math::abs(dz)); // spilled as a float
    if (math::abs(dx) + adz > 1.0f) {
        m_prevGoal = m_goal;
        m_goal = p;
    }
}

// MA 0x0019e8a0 (unnamed; OpenMA: AISteering::UpdateArriveRadius)
void AISteering::updateArriveRadius(float speed) {
    if (m_owner != nullptr && m_owner->isExactly(class_ids::MAMech())) {
        m_arriveRadius = 5.0f;
        return;
    }
    X87 braking = 0.0;
    const float accel =
        m_body != nullptr ? m_body->maxAccel() : 0.0f; // OpenMA: a body exists in the original
    if (accel != 0.0f) {
        const X87 a3 = static_cast<X87>(accel) * 3.0f;
        braking = (static_cast<X87>(speed) * speed) / (a3 + a3);
    }
    m_arriveRadius = static_cast<float>((braking + 1.0f) + m_halfDepth);
}

// MA 0x0019e4b0 (unnamed; OpenMA: AISteering::Seek)
void AISteering::seek() {
    const engine::MoePhysicsBody& body = *m_body;
    const float max = speedLimit(body, m_speedPercent);
    const Vec3& pos = body.state().position;
    Vec3 d{static_cast<float>(static_cast<X87>(m_goal.x) - pos.x),
           static_cast<float>(static_cast<X87>(m_goal.y) - pos.y),
           static_cast<float>(static_cast<X87>(m_goal.z) - pos.z)};
    d.normalize();
    accumulate(m_force, static_cast<X87>(d.x) * max, static_cast<X87>(d.y) * max,
               static_cast<float>(static_cast<X87>(d.z) * max), body.state().velocity);
}

// MA 0x0019e560 (unnamed; OpenMA: AISteering::Arrive): horizontal only.
void AISteering::arrive() {
    const engine::MoePhysicsBody& body = *m_body;
    const float max = speedLimit(body, m_speedPercent);
    const Vec3& pos = body.state().position;
    const auto dx = static_cast<float>(static_cast<X87>(m_goal.x) - pos.x);
    const auto dz = static_cast<float>(static_cast<X87>(m_goal.z) - pos.z);
    X87 dist = math::sqrtClamped(static_cast<float>(static_cast<X87>(dz) * dz + static_cast<X87>(dx) * dx));
    if (dist < 1.0f)
        dist = 0.0;
    X87 speed = 0.0;
    if (m_arriveRadius != 0.0f)
        speed = (dist / m_arriveRadius) * max;
    if (m_isMech && dist < m_arriveRadius)
        speed = 0.0;
    if (!(speed < max))
        speed = max;
    X87 vx = 0.0;
    X87 vy = 0.0;
    float vz = 0.0f;
    if (dist == 0.0) {
        vx = static_cast<X87>(dx) * 0.0f;
        vy = 0.0;
        vz = static_cast<float>(static_cast<X87>(dz) * 0.0f);
    } else {
        const auto k = static_cast<float>(speed / dist);
        vx = static_cast<X87>(k) * dx;
        vy = static_cast<X87>(k) * 0.0f;
        vz = static_cast<float>(static_cast<X87>(dz) * k);
    }
    accumulate(m_force, vx, vy, vz, body.state().velocity);
}

// MA 0x0019e6c0 (unnamed; OpenMA: AISteering::FollowLine): towards the
// point of the line through the goal, square to the last leg, nearest the
// unit, or the goal itself when the unit is more than 0.2 arrival radii off
// that line.
void AISteering::followLine() {
    const engine::MoePhysicsBody& body = *m_body;
    const float max = speedLimit(body, m_speedPercent);
    const Vec3& pos = body.state().position;
    // The original keeps the position's copy with its y replaced by the
    // goal's (an FST over it), so the vertical term below is 0.
    Vec3 from{pos.x, m_goal.y, pos.z};
    // The line's direction keeps the goal's y as its y (sic).
    Vec3 n{static_cast<float>(-(static_cast<X87>(m_goal.z) - m_prevGoal.z)), m_goal.y,
           static_cast<float>(static_cast<X87>(m_goal.x) - m_prevGoal.x)};
    n.normalize();
    const auto offset = [&]() -> X87 {
        const X87 ax = static_cast<X87>(m_goal.x) - from.x;
        const X87 ay = static_cast<X87>(m_goal.y) - from.y;
        const X87 az = static_cast<X87>(m_goal.z) - from.z;
        return (az * n.z + ay * n.y) + ax * n.x;
    };
    Vec3 target = m_goal;
    if (!(math::abs(static_cast<float>(offset())) > static_cast<X87>(m_arriveRadius) * 0.2f)) {
        Ray ray;
        ray.set(m_goal, n);
        target = ray.pointAt(static_cast<float>(-offset()));
    }
    Vec3 d{static_cast<float>(static_cast<X87>(target.x) - pos.x),
           static_cast<float>(static_cast<X87>(target.y) - pos.y),
           static_cast<float>(static_cast<X87>(target.z) - pos.z)};
    d.normalize();
    accumulate(m_force, static_cast<X87>(d.x) * max, static_cast<X87>(d.y) * max,
               static_cast<float>(static_cast<X87>(d.z) * max), body.state().velocity);
}

// MA 0x0019ebf0 (named AIState::ComputeInterceptCourse; OpenMA:
// AISteering::AvoidObstacles). x87: every float store checked against the
// listing (the lengths, the probes, the tangents, the 2-degree turn);
// SinCos's results are ulp-level.
bool AISteering::avoidObstacles(const Vec3& velocity, Vec3& out) {
    const Vec3 none{};
    float farLimit = 0.0f;
    float hitAny = 0.0f;
    const auto len = static_cast<float>(math::sqrtClamped(static_cast<float>(squaredLength(velocity))));
    const X87 frameDt = engine::gameTimer().frameDt();
    const auto look = static_cast<float>((frameDt + 0.3f) * len);
    if (!(math::abs(look) <= 0.005f)) {
        updateArriveRadius(len);
        m_probeLength = static_cast<float>(static_cast<X87>(look) + m_arriveRadius);
    } else {
        m_probeLength = 0.0f;
    }
    if (len > 10.0f) {
        const auto look10 = static_cast<float>((frameDt + 0.3f) * 10.0f);
        X87 reach = 0.0;
        if (!(math::abs(look10) <= 0.005f))
            reach = static_cast<X87>(look10) + m_arriveRadius;
        farLimit = static_cast<float>(reach + 5.0f);
    }
    Vec3 dir{velocity.x, 0.0f, velocity.z};
    dir.normalize();
    const Vec3 ahead = scaled(dir, m_probeLength);

    Vec3 probe[3];
    probe[0] = ahead;
    ObstacleHit hit[3];
    const auto clear = [&](Vec3& p) {
        p.normalize();
        p = scaled(p, len);
        out = p;
        return hitAny != 0.0f;
    };
    for (int i = 0; i < 3; ++i) {
        if (!MAWpnGrp::probeObstacles(asCorporal(m_owner), probe[i], hit[i], m_halfWidth, true))
            return clear(probe[i]);
        if (hit[i].distance <= 2.0f && (hit[i].flags & 8) != 0 && m_mode == FollowLine)
            return clear(probe[i]);
        hitAny = 1.0f;
        if (farLimit > 0.0f) {
            if (engine::MoePhysicsBody* ob = bodyOf(m_owner)) {
                const Vec3& pos = ob->state().position;
                const X87 ax = static_cast<X87>(hit[i].point.x) - pos.x;
                const X87 ay = static_cast<X87>(hit[i].point.y) - pos.y;
                const X87 az = static_cast<X87>(hit[i].point.z) - pos.z;
                const X87 d = math::sqrtClamped(static_cast<float>((ax * ax + az * az) + ay * ay));
                if (d > farLimit) {
                    probe[i].normalize();
                    m_probeLength = farLimit;
                    probe[i] = scaled(probe[i], 10.0f);
                    out = probe[i];
                    return true;
                }
            }
        }
        if (i != 0)
            continue;
        // The first probe hit: a moving obstacle going our way is followed.
        if (!m_isMech && (hit[0].flags & 0x10) != 0) {
            engine::MoePhysicsBody* hb = bodyOf(hit[0].entity);
            Vec3 ov = hb != nullptr ? hb->state().velocity : Vec3{}; // OpenMA: the original has a body
            if ((static_cast<X87>(ov.x) * ov.x + static_cast<X87>(ov.z) * ov.z) +
                    static_cast<X87>(ov.y) * ov.y >
                2.0f) {
                const auto speed = static_cast<float>(engine::vec3Length(ov));
                ov.normalize();
                Vec3 w = ahead;
                w.normalize();
                const X87 dot = (static_cast<X87>(ov.x) * w.x + static_cast<X87>(w.z) * ov.z) +
                                static_cast<X87>(w.y) * ov.y;
                const auto dotf = static_cast<float>(dot);
                if (dot > -0.1f) {
                    const Vec3 pos = bodyOf(m_owner) != nullptr ? bodyOf(m_owner)->state().position : Vec3{};
                    const Vec3 dd = hit[0].point - pos;
                    const X87 dist = engine::vec3Length(dd);
                    const X87 m =
                        25.0f > m_arriveRadius ? static_cast<X87>(25.0f) : static_cast<X87>(m_arriveRadius);
                    if (!(dist < m)) {
                        out = ahead;
                        return true;
                    }
                    // MA 0x000610a0 Vec3::ScaledCopy
                    out = w * static_cast<float>(((dist / m) * dotf) * speed);
                    return true;
                }
            }
        }
        // Otherwise the next two probes go along the obstacle's two
        // tangents, the one nearer the unit's heading first.
        const Vec3 nrm = hit[0].normal;
        m_lastHit = hit[0].entity;
        Vec3 a{-nrm.z, 0.0f, nrm.x};
        a.normalize();
        Vec3 b{nrm.z, 0.0f, -nrm.x};
        b.normalize();
        const Vec3& vel = m_body->state().velocity;
        Vec3 heading{vel.x, 0.0f, vel.z};
        if (math::sqrtClamped(static_cast<float>(static_cast<X87>(heading.x) * heading.x +
                                                 static_cast<X87>(heading.z) * heading.z)) < 0.0002f) {
            m_body->getForward(heading);
        }
        heading.normalize();
        const X87 dotA = (static_cast<X87>(a.y) * heading.y + static_cast<X87>(heading.z) * a.z) +
                         static_cast<X87>(heading.x) * a.x;
        const X87 dotB = (static_cast<X87>(b.y) * heading.y + static_cast<X87>(heading.z) * b.z) +
                         static_cast<X87>(heading.x) * b.x;
        if (dotB < dotA) {
            probe[1] = a;
            probe[2] = b;
        } else {
            probe[1] = b;
            probe[2] = a;
        }
        const auto sq =
            static_cast<float>((static_cast<X87>(ahead.x) * ahead.x + static_cast<X87>(ahead.z) * ahead.z) +
                               static_cast<X87>(ahead.y) * ahead.y);
        const X87 l1 = math::sqrtClamped(sq);
        probe[1] = {static_cast<float>(static_cast<X87>(probe[1].x) * l1),
                    static_cast<float>(static_cast<X87>(probe[1].y) * l1),
                    static_cast<float>(static_cast<X87>(probe[1].z) * l1)};
        const X87 l2 = math::sqrtClamped(sq);
        probe[2] = {static_cast<float>(static_cast<X87>(probe[2].x) * l2),
                    static_cast<float>(static_cast<X87>(probe[2].y) * l2),
                    static_cast<float>(static_cast<X87>(probe[2].z) * l2)};
    }
    // All three probes hit something: the first whose hit lacks bit 1 turns
    // 2 degrees (towards bit 4's side) and is taken.
    for (int j = 0; j < 3; ++j) {
        if ((hit[j].flags & 1) != 0)
            continue;
        float s = 0.0f;
        float c = 0.0f;
        math::sinCos((hit[j].flags & 4) != 0 ? 0.034906585f : -0.034906585f, &s, &c);
        Vec3& p = probe[j];
        const X87 x = static_cast<X87>(s) * p.z + static_cast<X87>(c) * p.x;
        const X87 z = static_cast<X87>(c) * p.z - static_cast<X87>(s) * p.x;
        p.x = static_cast<float>(x);
        p.z = static_cast<float>(z);
        p.normalize();
        p = scaled(p, len);
        out = p;
        return true;
    }
    out = none;
    return true;
}

// MA 0x0019f560 (unnamed; OpenMA: AISteering::SteerGround)
void AISteering::steerGround(Vec3 force) {
    engine::MoePhysicsBody& body = *m_body;
    float sign = 1.0f;
    const float max = speedLimit(body, m_speedPercent);
    const Vec3& vel = body.state().velocity;
    const Vec3 v{static_cast<float>(static_cast<X87>(force.x) + vel.x),
                 static_cast<float>(static_cast<X87>(force.y) + vel.y),
                 static_cast<float>(static_cast<X87>(force.z) + vel.z)};
    Vec3 a;
    avoidObstacles(v, a);
    const X87 a2 = squaredLength(a);
    const auto a2f = static_cast<float>(a2);
    if (a2 == 0.0 && squaredLength(m_force) == 0.0) {
        if (a2f != 0.0f)
            return;
        body.setThrottlePercent(0, true);
        return;
    }
    Vec3 fwd;
    body.getForward(fwd);
    const X87 along =
        (static_cast<X87>(a.y) * fwd.y + static_cast<X87>(a.z) * fwd.z) + static_cast<X87>(a.x) * fwd.x;
    float speed = static_cast<float>(along);
    if (along > max)
        speed = max;
    if (speed < 0.0f && m_reverse) {
        sign = -1.0f;
        if (m_isTank && static_cast<X87>(body.maxSpeed()) * 0.5f < math::abs(speed))
            speed = static_cast<float>(static_cast<X87>(body.maxSpeed()) * -0.5f);
    }
    body.setTurnRadius(5.0f); // +0x12c
    body.setThrottlePercent(ftol32((static_cast<X87>(speed) / body.maxSpeed()) * 100.0f), true);
    if (a2f != 0.0f) {
        const Vec3 dir{static_cast<float>(static_cast<X87>(a.x) * sign),
                       static_cast<float>(static_cast<X87>(a.y) * sign),
                       static_cast<float>(static_cast<X87>(a.z) * sign)};
        body.setTargetFromDirection(0, dir, true, 1.0f);
    }
}

// MA 0x0019f760 (unnamed; OpenMA: AISteering::SteerFlying)
void AISteering::steerFlying(Vec3 force) {
    engine::MoePhysicsBody& body = *m_body;
    const float max = speedLimit(body, m_speedPercent);
    const Vec3& vel = body.state().velocity;
    const Vec3 v{static_cast<float>(static_cast<X87>(force.x) + vel.x),
                 static_cast<float>(static_cast<X87>(force.y) + vel.y),
                 static_cast<float>(static_cast<X87>(force.z) + vel.z)};
    Vec3 a;
    const bool avoiding = avoidObstacles(v, a);
    const X87 a2 = squaredLength(a);
    const auto a2f = static_cast<float>(a2);
    if (a2 == 0.0 && squaredLength(m_force) == 0.0) {
        if (a2f != 0.0f)
            return;
        body.setThrottlePercent(0, true);
        return;
    }
    auto speed = static_cast<float>(math::sqrtClamped(a2f));
    if (avoiding || m_minSpeedPercent < 0.0002f) {
        Vec3 fwd;
        body.getForward(fwd);
        speed = static_cast<float>((static_cast<X87>(a.y) * fwd.y + static_cast<X87>(a.z) * fwd.z) +
                                   static_cast<X87>(a.x) * fwd.x);
    } else {
        body.setTurnRadius(5.0f); // +0x12c
    }
    if (speed > max)
        speed = max;
    if (m_isPlane && body.isAirborne(body.state()) && !(speed > 30.0f))
        speed = 30.0f; // a plane in the air keeps flying
    body.setThrottlePercent(ftol32((static_cast<X87>(speed) / body.maxSpeed()) * 100.0f), true);
    if (a2f != 0.0f)
        body.setTargetFromDirection(0, a, true, 1.0f);
}

// MA 0x0019f950 (unnamed; OpenMA: AISteering::SteerJump)
void AISteering::steerJump(Vec3 force) {
    if (!m_isMech)
        return;
    engine::MoePhysicsBody& body = *m_body;
    const Vec3& vel = body.state().velocity;
    Vec3 v;
    v.x = static_cast<float>(static_cast<X87>(force.x) + vel.x);
    v.y = static_cast<float>(static_cast<X87>(force.y) + vel.y);
    const X87 vz = static_cast<X87>(force.z) + vel.z;
    v.z = static_cast<float>(vz); // FST: the square below uses the unrounded sum once
    if ((vz * v.z + static_cast<X87>(v.y) * v.y) + static_cast<X87>(v.x) * v.x != 0.0)
        body.setTargetFromDirection(0, v, true, 1.0f);
    float hitDistance = 0.0f;
    Vec3 out;
    const bool hit = probeJump(v, out, hitDistance);
    v = out;
    asMech(m_owner)->setFuel(asMech(m_owner)->jumpDuration()); // +0x50c = +0x514
    static_cast<MAMechAIBrain*>(m_brain)->m_jumpEnd =
        static_cast<float>(engine::gameTimer().gameTime() + 5.0f);
    const X87 v2 = (static_cast<X87>(v.z) * v.z + static_cast<X87>(v.y) * v.y) + static_cast<X87>(v.x) * v.x;
    if (v2 != 0.0 || squaredLength(m_force) != 0.0) {
        const X87 diff = MAWpnGrp::angleDifference(body.state().heading, body.targetState().heading);
        const bool facing = math::abs(static_cast<float>(diff)) < 1.0f;
        auto pct = static_cast<float>(static_cast<X87>(m_speedPercent) * 0.01f);
        if (hit) {
            asMech(m_owner)->setJumpLimiter(0.0f);
            if (hitDistance > 20.0f) {
                const X87 m =
                    m_speedPercent < 10.0f ? static_cast<X87>(m_speedPercent) : static_cast<X87>(10.0f);
                pct = static_cast<float>((((static_cast<X87>(m_speedPercent) - m) *
                                           ((static_cast<X87>(hitDistance) - 20.0f) * 0.025f)) +
                                          m) *
                                         0.01f);
            } else {
                v = {static_cast<float>(static_cast<X87>(v.x) * 0.0f),
                     static_cast<float>(static_cast<X87>(v.y) * 0.0f),
                     static_cast<float>(static_cast<X87>(v.z) * 0.0f)};
            }
        }
        if (static_cast<X87>(body.state().position.y) - body.state().groundHeight < 8.0f)
            asMech(m_owner)->setJumpLimiter(0.0f);
        if (body.isAirborne(body.state()) || facing)
            (void)static_cast<MAMechAIBrain*>(m_brain)->startJumpJet(v, 1000.0f, 0, pct);
    }
    body.setThrottlePercent(0, true);
}

// MA 0x0019e910 (unnamed; OpenMA: AISteering::ProbeJump)
bool AISteering::probeJump(const Vec3& in, Vec3& out, float& hitDistance) {
    engine::MoePhysicsBody& body = *m_body;
    const auto len = static_cast<float>(math::sqrtClamped(static_cast<float>(squaredLength(in))));
    m_probeLength = 60.0f;
    Vec3 d{in.x, 0.0f, in.z};
    d.normalize();
    hitDistance = 0.0f;
    const Vec3 p = scaled(d, m_probeLength);
    Vec3 saved = body.state().position;
    const float y = saved.y;
    if (MATerrain::getHeight(saved) + 5.0f < y) {
        // Swept from 5 lower; the position restored afterwards keeps the
        // float rounding of the -5 and +5.
        saved.y = static_cast<float>(static_cast<X87>(saved.y) - 5.0f);
        body.state().position = saved;
        saved.y = static_cast<float>(static_cast<X87>(saved.y) + 5.0f);
    }
    ObstacleHit hit;
    if (!MAWpnGrp::probeObstacles(asCorporal(m_owner), p, hit, m_halfWidth, true)) {
        body.state().position = saved;
        Vec3 q = p;
        q.normalize();
        out = {static_cast<float>(static_cast<X87>(q.x) * len),
               static_cast<float>(static_cast<X87>(q.y) * len),
               static_cast<float>(static_cast<X87>(q.z) * len)};
        return false;
    }
    body.state().position = saved;
    hitDistance = hit.distance;
    out = p;
    return true;
}

// MA 0x0019fbf0 (unnamed; OpenMA: AISteering::Steer)
Vec3 AISteering::steer(const Request& request) {
    m_speedPercent = request.speedPercent;
    m_minSpeedPercent = request.minSpeedPercent;
    m_force = Vec3{};
    updateArriveRadius(static_cast<float>(m_body->state().getSpeed()));
    m_reverse = request.reverse;
    m_lastHit = nullptr;
    switch (m_mode) {
    case Arrive:
        arrive();
        break;
    case Seek:
        seek();
        break;
    case FollowLine:
        followLine();
        break;
    default:
        break;
    }
    if (!m_isHelicopter && !m_isPlane) {
        if (m_isMech && request.jump)
            steerJump(m_force);
        else
            steerGround(m_force);
    } else {
        steerFlying(m_force);
    }
    return m_force;
}

} // namespace ma::game
