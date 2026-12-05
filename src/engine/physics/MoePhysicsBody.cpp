#include "engine/physics/MoePhysicsBody.h"

#include "core/Matrix.h"
#include "core/Scalar.h"
#include "engine/physics/MoePhysics.h"

namespace ma::engine {

namespace {

constexpr float kAirborneHeight = 0.05f;   // MA 0x2e854c
constexpr float kPercent = 0.01f;          // MA 0x2f5c84
constexpr float kDegToRadF = 0.017453292f; // MA 0x2ea128 (0x3c8efa35)
constexpr float kRadToDegF = 57.29578f;    // MA 0x2f6cc0 (0x42652ee0)
constexpr float kTurnSpeedScale = 0.1f;    // MA 0x2e8678
constexpr float kPlanarTurnDivisor = 2.0f; // MA 0x35104c
constexpr float kTurnRateFactor = 3.0f;    // MA 0x2ecd40
constexpr float kMinusOne = -1.0f;         // MA 0x2e8dc4
constexpr float kOne = 1.0f;               // MA 0x2e8dc0
constexpr float kHalf = 0.5f;              // MA 0x2e9e64
constexpr float kNormalSnap = 0.0002f;     // MA 0x2eba28
constexpr float kImpulseFriction = 0.95f;  // MA 0x3205dc (negated in the FPU)
constexpr float kRateFriction = 0.98f;     // MA 0x3205e0
constexpr float kImpulseRest = 5.0f;       // MA 0x3205e4
constexpr float kRateRest = 3.0f;          // MA 0x3205e8
constexpr float kMsPerSecond = 1000.0f;    // MA 0x2ecebc

constexpr X87 mul(float a, float b) {
    return static_cast<X87>(a) * b;
}

// (x*x + y*y) + z*z as the inline length tests sum it, rounded where the
// original stores it (the argument of Math::SqrtClamped).
float lengthSqXYZ(const Vec3& v) {
    return static_cast<float>((mul(v.x, v.x) + mul(v.y, v.y)) + mul(v.z, v.z));
}

// (z*z + y*y) + x*x, the order DecayImpulse and ApplyLinearImpulse sum in.
float lengthSqZYX(float x, float y, float z) {
    return static_cast<float>((mul(z, z) + mul(y, y)) + mul(x, x));
}

} // namespace

// MA 0x00217d90 MoePhysicsBody::MoePhysicsBody. The member initialisers hold
// every value it stores.
MoePhysicsBody::MoePhysicsBody() = default;

// MA 0x00216e70 MoePhysicsBody::~MoePhysicsBody, MA 0x000f10f0 (scalar
// deleting)
MoePhysicsBody::~MoePhysicsBody() = default;

// MA 0x00216f30 MoePhysicsBody::SetSpeedCap
void MoePhysicsBody::setSpeedCap(float v) {
    if (v < 0.0f)
        m_speedCap = 0.0f;
    else if (v > m_maxSpeed)
        m_speedCap = m_maxSpeed;
    else
        m_speedCap = v;
}

// MA 0x002191c0 MoePhysicsBody::SetMass
void MoePhysicsBody::setMass(float mass) {
    m_mass = mass;
    MoePhysics::inverseInertia(m_invInertia, mass);
}

// MA 0x00217010 (unnamed; OpenMA: MoePhysicsBody::ClampAngle). OpenMA: a
// negative axis (which the original would index before the arrays) is left
// unclamped like an axis of 3 or more.
X87 MoePhysicsBody::clampAngle(int axis, float angle) const {
    if (axis < 0 || axis >= 3 || !m_angleLimited[axis])
        return angle;
    X87 r = math::wrapDegrees180(angle);
    if (r < m_angleMin[axis])
        r = m_angleMin[axis];
    if (r > m_angleMax[axis])
        return m_angleMax[axis];
    return r;
}

// MA 0x00217390 (unnamed; OpenMA: MoePhysicsBody::AngleDirection). The free
// axis wraps both angles into [0, 360) at 53 bits (the first rounded by its
// store, a no-op for Math::FMod's exact remainder) and takes the shortest
// difference in [-180, 180).
int MoePhysicsBody::angleDirection(int axis, float from, float to) const {
    if (m_angleLimited[axis])
        return MoePhysics::angleDirection180(from, to);
    X87 a = static_cast<float>(math::fmod(from, 360.0f));
    X87 b = math::fmod(to, 360.0f);
    if (a < 0.0)
        a += 360.0f;
    if (b < 0.0)
        b += 360.0f;
    X87 d = b - a;
    if (d < 0.0)
        d += 360.0f;
    if (d >= 180.0f)
        d -= 360.0f;
    const int up = d > 0.005f ? 1 : 0;
    const int down = d < -static_cast<X87>(0.005f) ? 1 : 0;
    return up - down;
}

// MA 0x00217690 MoePhysicsBody::SetThrottlePercent
void MoePhysicsBody::setThrottlePercent(int pct, bool clamp) {
    float speed = static_cast<float>(static_cast<X87>(pct) * m_maxSpeed * kPercent);
    if (clamp) {
        if (!(speed < m_speedCap))
            speed = m_speedCap;
        const float lo = -m_speedCap;
        if (!(speed > lo)) {
            m_targetState.setSpeed(lo);
            return;
        }
    }
    m_targetState.setSpeed(speed);
}

// MA 0x00217710 MoePhysicsBody::SetTurnPercent
void MoePhysicsBody::setTurnPercent(int yawPct, int pitchPct, int rollPct, bool clamp) {
    float yaw = static_cast<float>(static_cast<X87>(yawPct) * m_maxRotSpeed * kPercent);
    float pitch = static_cast<float>(static_cast<X87>(pitchPct) * m_maxRotSpeed * kPercent);
    float roll = static_cast<float>(static_cast<X87>(rollPct) * m_maxRotSpeed * kPercent);
    if (clamp) {
        if (!(yaw < m_rotSpeedClamp))
            yaw = m_rotSpeedClamp;
        if (!(pitch < m_rotSpeedClamp))
            pitch = m_rotSpeedClamp;
        if (!(roll < m_rotSpeedClamp))
            roll = m_rotSpeedClamp;
        const float lo = -m_rotSpeedClamp;
        if (!(yaw > lo))
            yaw = lo;
        if (!(pitch > lo))
            pitch = lo;
        if (!(roll > lo))
            roll = lo;
    }
    m_targetState.setAngularRates(yaw, pitch, roll);
}

// MA 0x00217810 (unnamed; OpenMA: MoePhysicsBody::SetTargetAngles). The
// wrapped angle is stored as a float, then compared unrounded with the
// minimum; the maximum is compared with the stored float.
void MoePhysicsBody::setTargetAngles(float yaw, float pitch, float roll, bool setRates, float rateScale) {
    float t[3] = {yaw, pitch, roll};
    for (int axis = 0; axis < 3; ++axis) {
        if (!m_angleLimited[axis])
            continue;
        const X87 w = math::wrapDegrees180(t[axis]);
        t[axis] = static_cast<float>(w);
        if (w < m_angleMin[axis])
            t[axis] = m_angleMin[axis];
        if (t[axis] > m_angleMax[axis])
            t[axis] = m_angleMax[axis];
    }
    m_targetState.heading = t[0];
    m_targetState.pitch = t[1];
    m_targetState.roll = t[2];
    if (setRates) {
        const int s0 = angleDirection(0, m_state.heading, t[0]);
        const auto yawRate = static_cast<float>(static_cast<X87>(s0) * m_rotSpeedClamp * rateScale);
        const int s1 = angleDirection(1, m_state.pitch, t[1]);
        const auto pitchRate = static_cast<float>(static_cast<X87>(s1) * m_rotSpeedClamp * rateScale);
        const int s2 = angleDirection(2, m_state.roll, t[2]);
        const auto rollRate = static_cast<float>(static_cast<X87>(s2) * m_rotSpeedClamp * rateScale);
        m_targetState.setAngularRates(yawRate, pitchRate, rollRate);
    }
}

// MA 0x002179e0 (unnamed; OpenMA: MoePhysicsBody::SetTargetAngle)
void MoePhysicsBody::setTargetAngle(int axis, float angle, bool setRate, float rateScale) {
    const auto rateFor = [&](int a, float current, float target) {
        return static_cast<float>(static_cast<X87>(angleDirection(a, current, target)) * m_rotSpeedClamp *
                                  rateScale);
    };
    switch (axis) {
    case 0: {
        const auto t = static_cast<float>(clampAngle(0, angle));
        m_targetState.heading = t;
        if (setRate)
            m_targetState.yawRate = rateFor(0, m_state.heading, t);
        break;
    }
    case 1: {
        const auto t = static_cast<float>(clampAngle(1, angle));
        m_targetState.pitch = t;
        if (setRate)
            m_targetState.pitchRate = rateFor(1, m_state.pitch, t);
        break;
    }
    case 2: {
        const auto t = static_cast<float>(clampAngle(2, angle));
        m_targetState.roll = t;
        if (setRate)
            m_targetState.rollRate = rateFor(2, m_state.roll, t);
        break;
    }
    default:
        break;
    }
}

// MA 0x002183e0 (unnamed; OpenMA: MoePhysicsBody::SetTargetFromDirection)
void MoePhysicsBody::setTargetFromDirection(int axis, const Vec3& dir, bool setRate, float rateScale) {
    switch (axis) {
    case 0: {
        const auto heading = static_cast<float>(math::atan2(dir.x, dir.z) * kRadToDegF);
        setTargetAngle(0, heading, setRate, rateScale);
        break;
    }
    case 1: {
        const float down = -dir.y;
        const auto level =
            static_cast<float>(math::sqrtClamped(static_cast<float>(mul(dir.z, dir.z) + mul(dir.x, dir.x))));
        const auto pitch = static_cast<float>(math::atan2(down, level) * kRadToDegF);
        setTargetAngle(1, pitch, setRate, rateScale);
        break;
    }
    case 2:
        setTargetAngle(2, 0.0f, setRate, rateScale);
        break;
    default:
        break;
    }
}

// MA 0x00217ff0 (unnamed; OpenMA: MoePhysicsBody::SetAngleLimits). OpenMA: an
// axis outside 0-2 (which the original would write past the arrays) is
// ignored.
void MoePhysicsBody::setAngleLimits(int axis, float minDegrees, float maxDegrees) {
    if (axis < 0 || axis >= 3)
        return;
    m_angleMin[axis] = static_cast<float>(math::wrapDegrees180(minDegrees));
    m_angleMax[axis] = static_cast<float>(math::wrapDegrees180(maxDegrees));
    if (axis == 0)
        m_state.heading = static_cast<float>(clampAngle(0, m_state.heading));
    else if (axis == 1)
        m_state.pitch = static_cast<float>(clampAngle(1, m_state.pitch));
    else
        m_state.roll = static_cast<float>(clampAngle(2, m_state.roll));
}

// MA 0x00217080 MoePhysicsBody::IsAirborne (slot 3)
bool MoePhysicsBody::isAirborne(const MoeMotionState& s) const {
    return static_cast<X87>(s.position.y) - s.groundHeight > kAirborneHeight || s.velocity.y > 0.0f;
}

// MA 0x002181c0 (unnamed; OpenMA: MoePhysicsBody::GetGroundNormal) (slot 5)
Vec3& MoePhysicsBody::groundNormal(Vec3& out, const MoeMotionState& /*state*/) {
    out = {0.0f, 1.0f, 0.0f};
    return out;
}

// MA 0x002181e0 MoePhysicsBody::ResetKinematicOverrides (slot 6)
void MoePhysicsBody::resetKinematicOverrides() {
    if (m_kinematic) {
        m_state.velocity = {0.0f, 0.0f, 0.0f};
        m_state.setSpeed(0.0f);
        m_targetState.velocity = {0.0f, 0.0f, 0.0f};
        m_targetState.setSpeed(0.0f);
    }
    if (m_kinematicRotation) {
        m_state.setAngularRates(0.0f, 0.0f, 0.0f);
        m_targetState.setAngularRates(0.0f, 0.0f, 0.0f);
    }
    m_kinematic = false;
    m_kinematicRotation = false;
}

// MA 0x00218380 MoePhysicsBody::Move (slot 2). The step dt stays unrounded;
// the x product goes into the sum unrounded, y and z are stored first.
void MoePhysicsBody::move(Vec3& pos, Vec3& vel, std::uint32_t dtMs) {
    const X87 dt = MoePhysics::msToSeconds(dtMs);
    const X87 dx = dt * vel.x;
    const auto dy = static_cast<float>(dt * vel.y);
    const auto dz = static_cast<float>(dt * vel.z);
    pos.x = static_cast<float>(dx + pos.x);
    pos.y = dy + pos.y;
    pos.z = dz + pos.z;
}

// MA 0x00219360 MoePhysicsBody::ComputeDriveVelocity (slot 1)
Vec3& MoePhysicsBody::computeDriveVelocity(Vec3& out, std::uint32_t dtMs) {
    Vec3 v{0.0f, 0.0f, 0.0f};
    if (m_driveEnabled) {
        const auto current = static_cast<float>(m_state.getSpeed());
        const auto target = static_cast<float>(m_targetState.getSpeed());
        const auto speed = static_cast<float>(MoePhysics::approachRate(current, target, m_maxAccel, dtMs));
        Vec3 fwd;
        getForward(fwd);
        v = {speed * fwd.x, speed * fwd.y, speed * fwd.z};
    }
    out = v;
    return out;
}

// MA 0x002191e0 MoePhysicsBody::GetForward. The level path is (0, 0, 1)
// turned about Y the way Vec3::RotateY does it, inlined: x = z s + x c, z =
// z c - s x, each rounded once.
Vec3& MoePhysicsBody::getForward(Vec3& out) const {
    Vec3 f{0.0f, 0.0f, 1.0f};
    if (m_gravityDisabled && !m_planarHeading) {
        const auto yaw = static_cast<float>(mul(m_state.heading, kDegToRadF));
        const auto pitch = static_cast<float>(mul(m_state.pitch, kDegToRadF));
        const auto roll = static_cast<float>(mul(m_state.roll, kDegToRadF));
        // The original fills an identity first; Matrix4::FromYawPitchRoll
        // writes every element.
        const Mat44 m = Mat44::fromYawPitchRoll(yaw, pitch, roll);
        m.transformPointInPlace(f);
    } else {
        float s = 0.0f;
        float c = 0.0f;
        math::sinCos(static_cast<float>(mul(m_state.heading, kDegToRadF)), &s, &c);
        const X87 z = mul(f.z, c) - mul(s, f.x);
        const auto x = static_cast<float>(mul(f.z, s) + mul(f.x, c));
        f.x = x;
        f.z = static_cast<float>(z);
    }
    out = f;
    return out;
}

// MA 0x00219300 MoePhysicsBody::GetForwardSpeed
X87 MoePhysicsBody::getForwardSpeed() const {
    Vec3 f;
    getForward(f);
    const X87 a = static_cast<X87>(m_state.velocity.x) - m_freeState.velocity.x;
    const X87 b = static_cast<X87>(m_state.velocity.y) - m_freeState.velocity.y;
    const X87 c = static_cast<X87>(m_state.velocity.z) - m_freeState.velocity.z;
    return (b * f.y + c * f.z) + a * f.x;
}

// MA 0x00218580 MoePhysicsBody::TurnRateLimit (mech.md 3.4). The speed term
// k is compared with the radius unrounded after its store.
X87 MoePhysicsBody::turnRateLimit(Vec3 v, float radius) const {
    if (radius == 0.0f)
        return m_maxRotSpeed;
    const X87 s87 = (mul(v.z, v.z) + mul(v.x, v.x)) + mul(v.y, v.y);
    if (s87 == 0.0)
        return m_maxRotSpeed;
    const auto s = static_cast<float>(s87);
    X87 k87 = mul(s, kTurnSpeedScale);
    auto k = static_cast<float>(k87);
    if (m_planarHeading) {
        k87 /= kPlanarTurnDivisor;
        k = static_cast<float>(k87);
    }
    if (!(k87 > radius))
        k = radius;
    const auto rate = static_cast<float>(math::sqrtClamped(s) / k * kRadToDegF * kTurnRateFactor);
    if (math::abs(m_maxRotSpeed) < rate)
        return math::abs(m_maxRotSpeed);
    return rate;
}

// MA 0x00217b00 MoePhysicsBody::ApplyRateOverrides
void MoePhysicsBody::applyRateOverrides(float& yaw, float& pitch, float& roll) const {
    if (m_impulseState.yawRate != 0.0f)
        yaw = m_impulseState.yawRate;
    if (m_impulseState.pitchRate != 0.0f)
        pitch = m_impulseState.pitchRate;
    if (m_impulseState.rollRate != 0.0f)
        roll = m_impulseState.rollRate;
}

// MA 0x00219150 MoePhysicsBody::HasRateOverride. The overrides are summed
// roll, yaw, pitch.
bool MoePhysicsBody::hasRateOverride() const {
    const X87 sum =
        (static_cast<X87>(m_impulseState.rollRate) + m_impulseState.yawRate) + m_impulseState.pitchRate;
    if (sum != 0.0)
        return true;
    return math::sqrtClamped(lengthSqXYZ(m_impulseState.velocity)) != 0.0;
}

// MA 0x00219410 MoePhysicsBody::IntegrateRotation (mech.md 3.3). The rates
// and the heading and pitch are spilled as floats; the roll stays in the FPU
// until it is stored.
void MoePhysicsBody::integrateRotation(std::uint32_t dtMs) {
    if (m_kinematicRotation) {
        MoePhysicsBody::resetKinematicOverrides(); // a direct call in the original
        return;
    }
    const auto dt = static_cast<float>(MoePhysics::msToSeconds(dtMs));
    float yawRate = m_state.yawRate;
    float pitchRate = m_state.pitchRate;
    float rollRate = m_state.rollRate;
    float heading = m_state.heading;
    float pitch = m_state.pitch;
    const float roll = m_state.roll;
    if (!m_lockAxis[0])
        yawRate =
            static_cast<float>(MoePhysics::approachRate(yawRate, m_targetState.yawRate, m_maxRotAccel, dtMs));
    if (!m_lockAxis[1])
        pitchRate = static_cast<float>(
            MoePhysics::approachRate(pitchRate, m_targetState.pitchRate, m_maxRotAccel, dtMs));
    if (!m_lockAxis[2])
        rollRate = static_cast<float>(
            MoePhysics::approachRate(rollRate, m_targetState.rollRate, m_maxRotAccel, dtMs));

    const auto limit = static_cast<float>(turnRateLimit(m_state.velocity, m_turnRadius));
    if (math::abs(yawRate) > limit)
        yawRate = yawRate > 0.0f ? limit : static_cast<float>(mul(limit, kMinusOne));

    applyRateOverrides(yawRate, pitchRate, rollRate);

    X87 newRoll;
    if (m_steerToAngle && !hasRateOverride()) {
        if (!m_lockAxis[0])
            heading = static_cast<float>(
                MoePhysics::stepAngleToward(heading, m_targetState.heading, &yawRate, dtMs));
        if (!m_lockAxis[1])
            pitch =
                static_cast<float>(MoePhysics::stepAngleToward(pitch, m_targetState.pitch, &pitchRate, dtMs));
        newRoll = !m_lockAxis[2] ? MoePhysics::stepAngleToward(roll, m_targetState.roll, &rollRate, dtMs)
                                 : static_cast<X87>(roll);
        // Arrived: the target rate is spent.
        if (yawRate == 0.0f)
            m_targetState.yawRate = 0.0f;
        if (pitchRate == 0.0f)
            m_targetState.pitchRate = 0.0f;
        if (rollRate == 0.0f)
            m_targetState.rollRate = 0.0f;
    } else {
        heading = static_cast<float>(mul(yawRate, dt) + heading);
        pitch = static_cast<float>(mul(pitchRate, dt) + pitch);
        newRoll = mul(rollRate, dt) + roll;
    }

    if (!m_lockAxis[0]) {
        m_state.yawRate = yawRate;
        m_state.heading = heading;
    }
    if (!m_lockAxis[1]) {
        m_state.pitchRate = pitchRate;
        m_state.pitch = pitch;
    }
    if (!m_lockAxis[2]) {
        m_state.roll = static_cast<float>(newRoll);
        m_state.rollRate = rollRate;
    }
}

// MA 0x00218120 MoePhysicsBody::ClampToGround(state): with terrain follow (and
// the clamp not switched off), the position's y is raised to the state's
// ground height, and on the ground (the body's own state, slot 3) a downward
// velocity becomes 0.
void MoePhysicsBody::clampToGround(MoeMotionState& s) {
    if (m_noGroundClamp || !m_terrainFollow)
        return;
    Vec3 vel = s.velocity;
    if (!isAirborne(m_state) && vel.y < 0.0f)
        vel.y = 0.0f;
    float y = s.position.y;
    if (y < s.groundHeight)
        y = s.groundHeight;
    s.position.y = y;
    s.velocity = vel;
}

// MA 0x00218280 MoePhysicsBody::ApplyGravity: the free state clamped to its
// ground first, then free velocity += gravity * dt while airborne (gravity
// not disabled). The register pressure gives three roundings: x adds the
// product unrounded, y too, z adds the product rounded to float.
void MoePhysicsBody::applyGravity(std::uint32_t dtMs) {
    Vec3 g{0.0f, 0.0f, 0.0f};
    const auto dt = static_cast<float>(MoePhysics::msToSeconds(dtMs));
    clampToGround(m_freeState);
    if (!m_gravityDisabled && isAirborne(m_state))
        g = m_gravity;
    Vec3& fv = m_freeState.velocity;
    const auto gz = static_cast<float>(mul(g.z, dt));
    const auto x = static_cast<float>(mul(g.x, dt) + fv.x);
    const auto y = static_cast<float>(static_cast<X87>(fv.y) + mul(g.y, dt));
    const float z = fv.z + gz;
    fv = {x, y, z};
}

// MA 0x00218d50 MoePhysicsBody::ResolveContacts. A non-zero impulse
// (FastLength3) replaces the velocity; each contact normal is normalized in
// place (MA 0x00037c50 Vector3::Normalize, inlined) with components below
// 0.0002 zeroed, and the velocity's component into it removed. The body is
// blocked when a contact leaves (z*z + x*x) <= 1 of a velocity that was
// moving (FastLength3 > 1e-6). The original also sums the normals into a
// local it never reads.
void MoePhysicsBody::resolveContacts(const Vec3& /*pos*/, Vec3& vel) {
    const Vec3& imp = m_impulseState.velocity;
    if (math::fastLength3(imp.x, imp.y, imp.z) != 0.0)
        vel = imp;
    m_blocked = false;
    const bool moving = math::fastLength3(vel.x, vel.y, vel.z) > kNormalizeEpsilon;
    for (int i = 0; i < m_contactCount; ++i) {
        Vec3& n = m_contactNormals[i];
        n.normalize();
        if (math::abs(n.x) < kNormalSnap)
            n.x = 0.0f;
        if (math::abs(n.y) < kNormalSnap)
            n.y = 0.0f;
        if (math::abs(n.z) < kNormalSnap)
            n.z = 0.0f;
        MoePhysics::removeNormalComponent(vel, vel, n);
        if (!(mul(vel.z, vel.z) + mul(vel.x, vel.x) > kOne) && moving)
            m_blocked = true;
    }
}

// MA 0x00219930 MoePhysicsBody::IntegrateLinear (mech.md 3.3; ported from the
// assembly, the decompile is damaged): drive velocity (slot 1) plus the free
// velocity after gravity, the contacts, the move (slot 2), the ground height
// (slot 4) under the new x and z at the old height, then the state's
// position, velocity (also the network target's) and forward speed, the
// landing check and the ground clamp.
void MoePhysicsBody::integrateLinear(std::uint32_t dtMs) {
    if (m_kinematic) {
        resetKinematicOverrides();
        return;
    }
    const float startY = m_state.position.y;
    Vec3 pos = m_state.position;
    Vec3 vel{0.0f, 0.0f, 0.0f};
    Vec3 driveOut;
    const Vec3& drive = computeDriveVelocity(driveOut, dtMs);
    vel = {vel.x + drive.x, vel.y + drive.y, vel.z + drive.z};
    applyGravity(dtMs);
    const Vec3& fv = m_freeState.velocity;
    vel = {vel.x + fv.x, vel.y + fv.y, vel.z + fv.z};
    resolveContacts(pos, vel);
    move(pos, vel, dtMs);
    if (m_terrainFollow) {
        const Vec3 probe{pos.x, startY, pos.z};
        m_state.groundHeight = static_cast<float>(groundHeight(probe));
    }
    m_state.velocity = vel;
    m_netState.velocity = vel;
    m_state.position = pos;
    m_state.setSpeed(static_cast<float>(getForwardSpeed()));
    if (m_terrainFollow)
        checkLanding();
    clampToGround(m_state);
}

// MA 0x00219ac0 MoePhysicsBody::NetCorrectionBlend (ported from the assembly).
// While more correction time is left than this step takes, the body moves
// from the previous position towards the network target at the velocity
// that reaches it when the time runs out: the state's speed becomes the
// velocity's FastLength3 (and raises the target speed from 1 up), slot 7 may
// adjust the velocity, the position advances by it (the ground height read
// at the pre-step height), the network target keeps the velocity and the
// state's velocity is cleared. When the time runs out within this step, the
// body takes the target's position and speed and integrates the rest of the
// step normally.
bool MoePhysicsBody::netCorrectionBlend(std::uint32_t dtMs) {
    const auto dt = static_cast<float>(MoePhysics::msToSeconds(dtMs));
    if (m_netCorrectionTime < 0.0f || m_netCorrectionTime == 0.0f)
        return false;
    if (m_netCorrectionTime > dt) {
        const Vec3 p = m_prevState.position;
        const X87 dx = static_cast<X87>(m_netState.position.x) - p.x;
        const X87 dy = static_cast<X87>(m_netState.position.y) - p.y;
        const float dz = m_netState.position.z - p.z;
        const float startY = m_state.position.y;
        const float inv = kOne / m_netCorrectionTime;
        Vec3 v{static_cast<float>(dx * inv), static_cast<float>(dy * inv), dz * inv};
        m_netCorrectionTime -= dt;
        const auto speed = static_cast<float>(math::fastLength3(v.x, v.y, v.z));
        m_state.setSpeed(speed);
        if (speed >= kOne && m_targetState.getSpeed() < speed)
            m_targetState.setSpeed(speed);
        applyCorrectionSpeed(speed, v);
        const float ox = v.x * dt;
        const float oy = v.y * dt;
        const float oz = v.z * dt;
        m_state.velocity = v;
        m_netState.velocity = v;
        m_state.position = {ox + p.x, oy + p.y, oz + p.z};
        if (m_terrainFollow) {
            const Vec3 probe{m_state.position.x, startY, m_state.position.z};
            m_state.groundHeight = static_cast<float>(groundHeight(probe));
        }
        m_state.velocity = {0.0f, 0.0f, 0.0f};
        return true;
    }
    m_state.position = m_netState.position;
    m_state.setSpeed(static_cast<float>(m_netState.getSpeed()));
    m_targetState.setSpeed(static_cast<float>(m_netState.getSpeed()));
    const std::uint32_t used = ftolU32(mul(m_netCorrectionTime, kMsPerSecond));
    integrateLinear(dtMs - used);
    m_netCorrectionTime = 0.0f;
    return true;
}

// MA 0x00218f60 MoePhysicsBody::DecayImpulse (mech.md 3.5; ported from the
// assembly). A non-zero impulse falls with gravity while airborne and
// decays by -0.95 impulse per second on the ground; below a length of 5 the
// impulse, the free velocity and the state's velocity are zeroed. The x
// change is rounded before it is added; on the ground the x decay term stays
// unrounded until then while y and z are rounded first.
void MoePhysicsBody::decayImpulse(std::uint32_t dtMs) {
    const auto dt = static_cast<float>(MoePhysics::msToSeconds(dtMs));
    Vec3& imp = m_impulseState.velocity;
    float ix = imp.x;
    float iy = imp.y;
    float iz = imp.z;
    if (math::sqrtClamped(lengthSqZYX(ix, iy, iz)) == 0.0)
        return;
    X87 ax = 0.0;
    float ay = 0.0f;
    float az = 0.0f;
    if (!isAirborne(m_state)) {
        const X87 c = -static_cast<X87>(kImpulseFriction);
        ax = ix * c;
        ay = static_cast<float>(iy * c);
        az = static_cast<float>(iz * c);
    } else {
        ax = m_gravity.x;
        ay = m_gravity.y;
        az = m_gravity.z;
    }
    const auto dx = static_cast<float>(ax * dt);
    ix = dx + ix;
    imp.x = ix;
    iy = static_cast<float>(mul(ay, dt) + iy);
    imp.y = iy;
    iz = static_cast<float>(mul(az, dt) + iz);
    imp.z = iz;
    if (math::sqrtClamped(lengthSqZYX(ix, iy, iz)) < kImpulseRest) {
        m_freeState.velocity = {0.0f, 0.0f, 0.0f};
        imp = {0.0f, 0.0f, 0.0f};
        m_state.velocity = {0.0f, 0.0f, 0.0f};
    }
}

// MA 0x00217b60 MoePhysicsBody::DecayAngularOverride (mech.md 3.5; ported
// from the assembly). Non-zero overrides decay by 0.98 override * dt per
// second on the ground; each below 3 snaps to 0; once all three have
// snapped, the free state's, the impulse state's and the state's angular
// rates are zeroed as well.
void MoePhysicsBody::decayAngularOverride(std::uint32_t dtMs) {
    const auto dt = static_cast<float>(MoePhysics::msToSeconds(dtMs));
    float pitchO = m_impulseState.pitchRate;
    float rollO = m_impulseState.rollRate;
    float yawO = m_impulseState.yawRate;
    if (yawO == 0.0f && pitchO == 0.0f && rollO == 0.0f)
        return;
    if (!isAirborne(m_state)) {
        yawO = static_cast<float>(static_cast<X87>(m_impulseState.yawRate) - mul(kRateFriction, yawO) * dt);
        pitchO =
            static_cast<float>(static_cast<X87>(m_impulseState.pitchRate) - mul(kRateFriction, pitchO) * dt);
        rollO =
            static_cast<float>(static_cast<X87>(m_impulseState.rollRate) - mul(kRateFriction, rollO) * dt);
    }
    if (math::abs(yawO) < kRateRest)
        yawO = 0.0f;
    if (math::abs(pitchO) < kRateRest)
        pitchO = 0.0f;
    if (math::abs(rollO) < kRateRest)
        rollO = 0.0f;
    m_impulseState.setAngularRates(yawO, pitchO, rollO);
    if (math::abs(yawO) < kRateRest && math::abs(pitchO) < kRateRest && math::abs(rollO) < kRateRest) {
        m_freeState.setAngularRates(0.0f, 0.0f, 0.0f);
        m_impulseState.setAngularRates(0.0f, 0.0f, 0.0f);
        m_state.setAngularRates(0.0f, 0.0f, 0.0f);
    }
}

// MA 0x00219830 MoePhysicsBody::CheckLanding: when the body was airborne
// before this step and is not now (the clamp not switched off) and an upward
// impulse left a landing pending, an impact with no mass and the ground's
// normal (slot 5) is applied (ApplyImpact, not contact-only), which undoes
// the step's move when no impulse or override is active.
void MoePhysicsBody::checkLanding() {
    if (m_noGroundClamp || !isAirborne(m_prevState))
        return;
    if (isAirborne(m_state) || !m_landImpactPending)
        return;
    MoeImpactInfo impact;
    impact.initFromBody(nullptr);
    impact.leverArm = {0.0f, 0.0f, 0.0f};
    m_landImpactPending = false;
    Vec3 normal;
    impact.normal = groundNormal(normal, m_state);
    applyImpact(impact, false);
}

// MA 0x00219710 (unnamed; OpenMA: MoePhysicsBody::ApplyImpact)
void MoePhysicsBody::applyImpact(const MoeImpactInfo& impact, bool contactOnly) {
    if (!m_collisionResponse)
        return;
    const bool idle = math::sqrtClamped(lengthSqXYZ(m_impulseState.velocity)) == 0.0 &&
                      m_impulseState.yawRate == 0.0f && m_impulseState.pitchRate == 0.0f &&
                      m_impulseState.rollRate == 0.0f && !contactOnly;
    if (idle) {
        m_state.heading = m_prevState.heading;
        m_state.position = m_prevState.position;
        m_state.pitch = m_prevState.pitch;
        m_state.roll = m_prevState.roll;
        applyLinearImpulse(impact, m_impulseState);
        applyAngularImpulse(impact, m_impulseState);
    } else if (m_contactCount < kMaxContacts) {
        m_contactNormals[m_contactCount] = impact.normal;
        ++m_contactCount;
    }
}

// MA 0x00218660 (unnamed; OpenMA: MoePhysicsBody::ApplyLinearImpulse)(impact,
// out): the impulse along the normal that the two restitutions' mean (e,
// clamped to [0, 1]) and the inverse masses give the relative velocity:
// j = (-(e + 1) dv . n) / ((n . n)(1/m_other + 1/m)) / m. A resulting
// velocity change longer than 5 replaces out's velocity with the body's
// velocity plus the change, clears the free velocity, and leaves a landing
// pending when the new vertical velocity exceeds 1. The impact's entity is
// remembered unless the denominator is 0.
void MoePhysicsBody::applyLinearImpulse(const MoeImpactInfo& impact, MoeMotionState& out) {
    X87 e = (static_cast<X87>(impact.collisionCoeff) + m_collisionCoeff) * kHalf;
    const Vec3 n = impact.normal;
    if (e < 0.0)
        e = 0.0;
    else if (e > 1.0)
        e = 1.0;
    const float dvx = m_state.velocity.x - impact.velocity.x;
    const float dvy = m_state.velocity.y - impact.velocity.y;
    const float dvz = m_state.velocity.z - impact.velocity.z;
    const X87 k = -(e + kOne);
    const X87 num = (n.z * (dvz * k) + n.y * (k * dvy)) + n.x * (dvx * k);
    const X87 invMass = m_mass == 0.0f ? 0.0 : kOne / static_cast<X87>(m_mass);
    const X87 invMassOther = impact.mass == 0.0f ? 0.0 : kOne / static_cast<X87>(impact.mass);
    const X87 nn = (mul(n.z, n.z) + mul(n.y, n.y)) + mul(n.x, n.x);
    const X87 den = nn * (invMassOther + invMass);
    if (den == 0.0)
        return;
    const X87 j = (num / den) * invMass;
    const auto jx = static_cast<float>(n.x * j);
    const auto jy = static_cast<float>(n.y * j);
    const auto jz = static_cast<float>(n.z * j);
    if (math::sqrtClamped(lengthSqZYX(jx, jy, jz)) > kImpulseRest) {
        out.velocity.x = jx + m_state.velocity.x;
        const X87 vy = static_cast<X87>(jy) + m_state.velocity.y;
        out.velocity.y = static_cast<float>(vy);
        out.velocity.z = jz + m_state.velocity.z;
        m_freeState.velocity = {0.0f, 0.0f, 0.0f};
        if (vy > kOne)
            m_landImpactPending = true;
    }
    m_lastImpactOther = impact.other;
}

// MA 0x002188e0 (unnamed; OpenMA: MoePhysicsBody::ApplyAngularImpulse)(impact,
// out): the impulse at the contact point with both bodies' rotational terms
// in the denominator, j = (-(e + 1) dv . n) / ((n . n)(1/m_other + 1/m) +
// ((I r x n) x r + (I_other r x n) x r) . n); the angular velocity change I
// (r x j n) (radians) is added to the state's rates and, when it exceeds 3
// degrees per second, written to out's rates. Ported from the assembly:
// which intermediates are rounded follows the original's spills.
void MoePhysicsBody::applyAngularImpulse(const MoeImpactInfo& impact, MoeMotionState& out) {
    const Vec3 ib = m_invInertia;
    const Vec3 io = impact.invInertia;
    const Vec3 r = impact.leverArm;
    const Vec3 n = impact.normal;
    const X87 eRaw = (static_cast<X87>(impact.collisionCoeff) + m_collisionCoeff) * kHalf;
    auto e = static_cast<float>(eRaw);
    if (eRaw < 0.0)
        e = 0.0f;
    else if (e > kOne)
        e = kOne;
    const X87 invMass = m_mass == 0.0f ? 0.0 : kOne / static_cast<X87>(m_mass);
    const X87 invMassOther = impact.mass == 0.0f ? 0.0 : kOne / static_cast<X87>(impact.mass);

    // This body: c2 = (I (r x n)) x r.
    const X87 c1x = mul(n.z, r.y) - mul(n.y, r.z);
    const X87 c1y = mul(r.z, n.x) - mul(n.z, r.x);
    const auto c1z = static_cast<float>(mul(n.y, r.x) - mul(r.y, n.x));
    const auto w1x = static_cast<float>(c1x * ib.x);
    const X87 w1y = ib.y * c1y;
    const X87 w1z = mul(ib.z, c1z);
    const auto c2x = static_cast<float>(w1y * r.z - w1z * r.y);
    const auto c2y = static_cast<float>(w1z * r.x - mul(r.z, w1x));
    const auto c2z = static_cast<float>(mul(r.y, w1x) - w1y * r.x);

    // The other body: c3 = (I_other (r x n)) x r.
    const X87 d1x = mul(r.y, n.z) - mul(r.z, n.y);
    const X87 d1y = mul(r.z, n.x) - mul(n.z, r.x);
    const auto d1z = static_cast<float>(mul(n.y, r.x) - mul(r.y, n.x));
    const auto u1x = static_cast<float>(d1x * io.x);
    const X87 u1y = io.y * d1y;
    const X87 u1z = mul(io.z, d1z);
    const auto c3x = static_cast<float>(u1y * r.z - u1z * r.y);
    const X87 c3y = u1z * r.x - mul(r.z, u1x);
    const auto c3z = static_cast<float>(mul(r.y, u1x) - u1y * r.x);

    const float sx = c3x + c2x;
    const X87 sy = c3y + c2y;
    const X87 sz = static_cast<X87>(c3z) + c2z;

    const float dvx = m_state.velocity.x - impact.velocity.x;
    const float dvy = m_state.velocity.y - impact.velocity.y;
    const float dvz = m_state.velocity.z - impact.velocity.z;
    const X87 k = -(static_cast<X87>(e) + kOne);
    const auto kdvx = static_cast<float>(dvx * k);
    const auto kdvy = static_cast<float>(dvy * k);
    const auto kdvz = static_cast<float>(k * dvz);

    const X87 nn = (mul(n.y, n.y) + mul(n.z, n.z)) + mul(n.x, n.x);
    const X87 linear = nn * (invMassOther + invMass);
    const X87 rotational = (sy * n.y + sz * n.z) + mul(sx, n.x);
    const X87 den = linear + rotational;
    if (den == 0.0)
        return;
    const X87 num = (mul(n.z, kdvz) + mul(n.y, kdvy)) + mul(n.x, kdvx);
    const X87 j = num / den;

    // The state's rates in radians per second (stored pitch, yaw, roll).
    const auto w0 = static_cast<float>(mul(m_state.pitchRate, kDegToRadF));
    const auto w1 = static_cast<float>(mul(m_state.yawRate, kDegToRadF));
    const auto w2 = static_cast<float>(mul(m_state.rollRate, kDegToRadF));
    const Vec3 impulse{static_cast<float>(n.x * j), static_cast<float>(n.y * j), static_cast<float>(n.z * j)};
    const Vec3 torque = MoePhysics::cross(r, impulse);
    const X87 ax = mul(torque.x, ib.x);
    const X87 ay = mul(torque.y, ib.y);
    const X87 az = mul(torque.z, ib.z);
    const auto nw0 = static_cast<float>(ax + w0);
    const auto nw1 = static_cast<float>(ay + w1);
    const auto nw2 = static_cast<float>(static_cast<X87>(w2) + az);
    const auto change = static_cast<float>((az * az + ay * ay) + ax * ax);
    if (math::sqrtClamped(change) * kRadToDegF > kRateRest) {
        out.setAngularRates(static_cast<float>(mul(nw1, kRadToDegF)),
                            static_cast<float>(mul(nw0, kRadToDegF)),
                            static_cast<float>(mul(nw2, kRadToDegF)));
    }
    m_lastImpactOther = impact.other;
}

// MA 0x00219d60 MoePhysicsBody::Step (mech.md 3.3, read in the assembly: the
// contacts and both decays run only when the body is not frozen).
void MoePhysicsBody::step(std::uint32_t dtMs) {
    m_prevState = m_state;
    integrateRotation(dtMs);
    if (m_frozen)
        return;
    if (m_netCorrectionTime == 0.0f)
        integrateLinear(dtMs);
    else
        netCorrectionBlend(dtMs);
    m_contactCount = 0;
    decayImpulse(dtMs);
    decayAngularOverride(dtMs);
}

} // namespace ma::engine
