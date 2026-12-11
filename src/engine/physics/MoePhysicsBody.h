#pragma once

// MoePhysicsBody (vtable 0x002fd4b0, 8 slots, 0x274 bytes; MAPhysicsBody,
// unit G07, derives from it with vtable 0x002fd518 and 0x2a4 bytes): the
// kinematic body every moving entity steps once per Update
// (local/re/maps/mech.md 3, vtables.md 7.6). Not a rigid-body solver: it
// turns heading, pitch and roll towards commanded rates or angles, drives at
// a commanded speed along its forward vector, adds a free velocity (gravity,
// jets, falls) and slides along contact normals. MACorporal, the tank's
// turret, the mech's torso and the collapsing pieces of buildings own one.
//
// Units: positions in world units with +Y up, angles in degrees (heading 0
// looks along +Z and grows towards +X), rates in degrees per second, steps
// in whole milliseconds read as unsigned. Every expression keeps the x87's
// 53-bit intermediates (X87) and rounds where the original stores a float;
// the notes at each function say where.

#include "core/Vector.h"
#include "core/X87.h"
#include "engine/physics/MoeImpactInfo.h"
#include "engine/physics/MoeMotionState.h"

#include <cstdint>

namespace ma::engine {

class MoeEntity;

class MoePhysicsBody {
public:
    static constexpr int kMaxContacts = 6;

    // MA 0x00217d90 MoePhysicsBody::MoePhysicsBody: every state cleared
    // (MA 0x0021b190); limits, mass and inertia 0; gravity (0, -10, 0) (the
    // constructor stores -10 for y, then copies the static vector at
    // 0x351050, the same); restitution 0.5; no contacts; steer-to-angle,
    // collision response, terrain follow and drive on, every other flag off;
    // no axis limited or locked; no network correction.
    MoePhysicsBody();
    // MA 0x000ef1b0 (emitted with MAMech, unit G05): the copy constructor,
    // every field after the vtable copied (MAMech::ComputeTorsoLimits steps a
    // copy of the mech's body).
    MoePhysicsBody(const MoePhysicsBody&) = default;
    MoePhysicsBody& operator=(const MoePhysicsBody&) = default;

    // --- vtable 0x002fd4b0 ---------------------------------------------------
    // slot 0 (+0x00) MA 0x000f10f0 (scalar deleting), MA 0x00216e70
    // MoePhysicsBody::~MoePhysicsBody (the six states' destructors are the
    // no-op MA 0x000117e0).
    virtual ~MoePhysicsBody();
    // slot 1 (+0x04) MA 0x00219360 MoePhysicsBody::ComputeDriveVelocity(out,
    // dtMs): with drive on, speed = float(ApproachRate(state speed, target
    // speed, max accel, dt)) along GetForward (each component rounded);
    // (0, 0, 0) otherwise. Returns out. (MAPhysicsBody: MA 0x001872d0, the
    // mech's animation-driven speed.)
    virtual Vec3& computeDriveVelocity(Vec3& out, std::uint32_t dtMs);
    // slot 2 (+0x08) MA 0x00218380 MoePhysicsBody::Move(pos, vel, dtMs): pos
    // += vel * dt with dt unrounded; the x product unrounded into the sum, y
    // and z products rounded first. (MAPhysicsBody: MA 0x00188150, move and
    // collide with the world.)
    virtual void move(Vec3& pos, Vec3& vel, std::uint32_t dtMs);
    // slot 3 (+0x0c) MA 0x00217080 MoePhysicsBody::IsAirborne(state): the
    // height above the ground (unrounded) > 0.05, or the vertical velocity
    // > 0. MAPhysicsBody keeps it.
    virtual bool isAirborne(const MoeMotionState& state) const;
    // slot 4 (+0x10) GetGroundHeight(pos): MA 0x00212420, an /OPT:ICF body
    // shared with mgFX (returns 0). (MAPhysicsBody: MA 0x00187d60, the ground
    // probe.)
    virtual X87 groundHeight(const Vec3& /*pos*/) { return 0.0; }
    // slot 5 (+0x14) MA 0x002181c0 (unnamed; OpenMA: GetGroundNormal)(out,
    // state): (0, 1, 0). Returns out. (MAPhysicsBody: MA 0x001870e0, the
    // terrain's normal.)
    virtual Vec3& groundNormal(Vec3& out, const MoeMotionState& state);
    // slot 6 (+0x18) MA 0x002181e0 MoePhysicsBody::ResetKinematicOverrides:
    // after a kinematic step (position set from outside) the state's and
    // the target's velocity and speed are zeroed; after a kinematic rotation
    // their angular rates; both flags cleared.
    virtual void resetKinematicOverrides();
    // slot 7 (+0x1c) ApplyCorrectionSpeed(speed, vel) (OpenMA name):
    // MA 0x00011b40, a shared no-op (`ret 8`). NetCorrectionBlend calls it
    // with the blend's speed and velocity. (MAPhysicsBody: MA 0x001876f0,
    // the mech's animation speed.)
    virtual void applyCorrectionSpeed(float /*speed*/, Vec3& /*vel*/) {}

    // --- the step ----------------------------------------------------------
    // MA 0x00219d60 MoePhysicsBody::Step(dtMs) (mech.md 3.3): the state is
    // copied to the previous state; IntegrateRotation; unless frozen: the
    // linear step (IntegrateLinear, or NetCorrectionBlend while a correction
    // time is set), the contacts cleared, DecayImpulse, DecayAngularOverride.
    void step(std::uint32_t dtMs);
    // MA 0x00219410 MoePhysicsBody::IntegrateRotation
    void integrateRotation(std::uint32_t dtMs);
    // MA 0x00219930 MoePhysicsBody::IntegrateLinear
    void integrateLinear(std::uint32_t dtMs);
    // MA 0x00219ac0 MoePhysicsBody::NetCorrectionBlend: false (nothing done)
    // when no correction time is left.
    bool netCorrectionBlend(std::uint32_t dtMs);
    // MA 0x00218f60 MoePhysicsBody::DecayImpulse
    void decayImpulse(std::uint32_t dtMs);
    // MA 0x00217b60 MoePhysicsBody::DecayAngularOverride
    void decayAngularOverride(std::uint32_t dtMs);
    // MA 0x00218280 MoePhysicsBody::ApplyGravity
    void applyGravity(std::uint32_t dtMs);
    // MA 0x00218120 MoePhysicsBody::ClampToGround(state)
    void clampToGround(MoeMotionState& state);
    // MA 0x00218d50 MoePhysicsBody::ResolveContacts(pos, vel) (pos unused)
    void resolveContacts(const Vec3& pos, Vec3& vel);
    // MA 0x00219830 MoePhysicsBody::CheckLanding
    void checkLanding();
    // MA 0x00218580 MoePhysicsBody::TurnRateLimit(velocity, radius): the
    // largest yaw rate the speed allows (mech.md 3.4).
    X87 turnRateLimit(Vec3 velocity, float radius) const;
    // MA 0x00217b00 MoePhysicsBody::ApplyRateOverrides(&yaw, &pitch, &roll):
    // each non-zero override (the impulse state's rates) replaces the rate.
    void applyRateOverrides(float& yaw, float& pitch, float& roll) const;
    // MA 0x00219150 MoePhysicsBody::HasRateOverride: the overrides' sum is
    // not 0, or the impulse is not zero.
    bool hasRateOverride() const;

    // --- impacts -----------------------------------------------------------
    // MA 0x00219710 (unnamed; OpenMA: MoePhysicsBody::ApplyImpact)(impact,
    // contactOnly): with collision response on: when the body carries no
    // impulse and no rate override and `contactOnly` is false, the step is
    // undone (position and angles from the previous state) and the impact's
    // linear and angular impulses applied to the impulse state; otherwise
    // the impact's normal joins the contacts (at most six).
    void applyImpact(const MoeImpactInfo& impact, bool contactOnly);
    // MA 0x00218660 (unnamed; OpenMA: ApplyLinearImpulse)(impact, out)
    void applyLinearImpulse(const MoeImpactInfo& impact, MoeMotionState& out);
    // MA 0x002188e0 (unnamed; OpenMA: ApplyAngularImpulse)(impact, out)
    void applyAngularImpulse(const MoeImpactInfo& impact, MoeMotionState& out);

    // --- commands ----------------------------------------------------------
    // MA 0x00216f10 MoePhysicsBody::SetMaxSpeed: the template maximum and
    // the current cap.
    void setMaxSpeed(float v) {
        m_maxSpeed = v;
        m_speedCap = v;
    }
    // MA 0x00216f30 MoePhysicsBody::SetSpeedCap: 0 below 0, the maximum
    // above it, else the value (NaN kept).
    void setSpeedCap(float v);
    // MA 0x00216f80 MoePhysicsBody::SetMaxAccel
    void setMaxAccel(float v) { m_maxAccel = v; }
    // MA 0x00216f90 MoePhysicsBody::SetMaxRotationSpeed: the current maximum
    // and the clamp.
    void setMaxRotationSpeed(float v) {
        m_maxRotSpeed = v;
        m_rotSpeedClamp = v;
    }
    // MA 0x00216fb0 MoePhysicsBody::SetMaxRotationAccel
    void setMaxRotationAccel(float v) { m_maxRotAccel = v; }
    // MA 0x00216fc0 MoePhysicsBody::SetCollisionCoeff
    void setCollisionCoeff(float v) { m_collisionCoeff = v; }
    // MA 0x00216fd0 MoePhysicsBody::SetSteerToAngle
    void setSteerToAngle(bool on) { m_steerToAngle = on; }
    // MA 0x00216fe0 MoePhysicsBody::SetGravityDisabled
    void setGravityDisabled(bool on) { m_gravityDisabled = on; }
    // MA 0x00216ff0 MoePhysicsBody::SetTerrainFollow
    void setTerrainFollow(bool on) { m_terrainFollow = on; }
    // MA 0x00217000 MoePhysicsBody::SetDriveEnabled
    void setDriveEnabled(bool on) { m_driveEnabled = on; }
    // MA 0x002191c0 MoePhysicsBody::SetMass: the mass and its inverse
    // inertia (MA 0x002180b0).
    void setMass(float mass);

    // MA 0x00217690 MoePhysicsBody::SetThrottlePercent(pct, clamp): the
    // target speed pct * max speed * 0.01 (rounded), with `clamp` limited to
    // the cap both ways.
    void setThrottlePercent(int pct, bool clamp);
    // MA 0x00217710 MoePhysicsBody::SetTurnPercent(yaw, pitch, roll, clamp):
    // the target rates pct * max rotation speed * 0.01, with `clamp` limited
    // to the rotation clamp both ways, through SetAngularRates.
    void setTurnPercent(int yawPct, int pitchPct, int rollPct, bool clamp);

    // MA 0x00217010 (unnamed; OpenMA: ClampAngle)(axis, angle): for a
    // limited axis, Math::WrapDegrees180 clamped to the axis's [min, max]
    // (comparisons at 53 bits); the angle unchanged otherwise.
    X87 clampAngle(int axis, float angle) const;
    // MA 0x00217390 (unnamed; OpenMA: AngleDirection)(axis, from, to): -1, 0
    // or 1, the way the shortest turn goes from `from` to `to` (0 within
    // 0.005 degrees); a limited axis compares in (-180, 180] (MA 0x00217330)
    // so that it never turns through the gap.
    int angleDirection(int axis, float from, float to) const;
    // MA 0x00217810 (unnamed; OpenMA: SetTargetAngles)(yaw, pitch, roll,
    // setRates, rateScale): the target angles, each limited axis clamped;
    // with `setRates` the target rates direction * rotation clamp * scale
    // through SetAngularRates.
    void setTargetAngles(float yaw, float pitch, float roll, bool setRates, float rateScale);
    // MA 0x002179e0 (unnamed; OpenMA: SetTargetAngle)(axis, angle, setRate,
    // rateScale): one axis of SetTargetAngles, the rate stored without the
    // +-360 clamp.
    void setTargetAngle(int axis, float angle, bool setRate, float rateScale);
    // MA 0x002183e0 (unnamed; OpenMA: SetTargetFromDirection)(axis, dir,
    // setRate, rateScale): SetTargetAngle with the heading (axis 0,
    // atan2(x, z)) or the pitch (axis 1, atan2(-y, |xz|)) of `dir` in
    // degrees; axis 2 targets a roll of 0.
    void setTargetFromDirection(int axis, const Vec3& dir, bool setRate, float rateScale);
    // MA 0x00217ff0 (unnamed; OpenMA: SetAngleLimits)(axis, min, max): the
    // limits wrapped into (-180, 180], then the axis's current angle clamped
    // (when the axis is limited). The limited flag itself is set by the
    // owner (setAngleLimited).
    void setAngleLimits(int axis, float minDegrees, float maxDegrees);

    // MA 0x002191e0 MoePhysicsBody::GetForward(out): (sin h, 0, cos h) from
    // Math::SinCos of the heading (degrees times 0.017453292); with gravity
    // disabled and the planar flag off, (0, 0, 1) through the full
    // yaw-pitch-roll matrix. Returns out.
    Vec3& getForward(Vec3& out) const;
    // MA 0x00219300 MoePhysicsBody::GetForwardSpeed: (velocity - free
    // velocity) . forward, summed y, z, then x, unrounded.
    X87 getForwardSpeed() const;

    // --- state (OpenMA accessors; the original's callers read the fields) ---
    MoeMotionState& prevState() { return m_prevState; }
    const MoeMotionState& prevState() const { return m_prevState; }
    MoeMotionState& state() { return m_state; }
    const MoeMotionState& state() const { return m_state; }
    MoeMotionState& targetState() { return m_targetState; }
    const MoeMotionState& targetState() const { return m_targetState; }
    MoeMotionState& netState() { return m_netState; }
    const MoeMotionState& netState() const { return m_netState; }
    MoeMotionState& impulseState() { return m_impulseState; }
    const MoeMotionState& impulseState() const { return m_impulseState; }
    MoeMotionState& freeState() { return m_freeState; }
    const MoeMotionState& freeState() const { return m_freeState; }

    float maxSpeed() const { return m_maxSpeed; }
    float speedCap() const { return m_speedCap; }
    float maxAccel() const { return m_maxAccel; }
    float maxRotationSpeed() const { return m_maxRotSpeed; }
    float rotationSpeedClamp() const { return m_rotSpeedClamp; }
    float maxRotationAccel() const { return m_maxRotAccel; }
    float turnRadius() const { return m_turnRadius; }
    void setTurnRadius(float r) { m_turnRadius = r; }
    const Vec3& gravity() const { return m_gravity; }
    void setGravity(const Vec3& g) { m_gravity = g; }
    float mass() const { return m_mass; }
    const Vec3& inverseInertia() const { return m_invInertia; }
    float collisionCoeff() const { return m_collisionCoeff; }
    MoeEntity* lastImpactOther() const { return m_lastImpactOther; }
    int contactCount() const { return m_contactCount; }
    const Vec3& contactNormal(int i) const { return m_contactNormals[i]; }
    float angleMin(int axis) const { return m_angleMin[axis]; }
    float angleMax(int axis) const { return m_angleMax[axis]; }

    bool steerToAngle() const { return m_steerToAngle; }
    bool gravityDisabled() const { return m_gravityDisabled; }
    bool planarHeading() const { return m_planarHeading; }
    void setPlanarHeading(bool on) { m_planarHeading = on; }
    bool collisionResponse() const { return m_collisionResponse; }
    void setCollisionResponse(bool on) { m_collisionResponse = on; }
    bool noGroundClamp() const { return m_noGroundClamp; }
    void setNoGroundClamp(bool on) { m_noGroundClamp = on; }
    bool kinematic() const { return m_kinematic; }
    void setKinematic(bool on) { m_kinematic = on; }
    bool kinematicRotation() const { return m_kinematicRotation; }
    void setKinematicRotation(bool on) { m_kinematicRotation = on; }
    bool terrainFollow() const { return m_terrainFollow; }
    bool driveEnabled() const { return m_driveEnabled; }
    bool landImpactPending() const { return m_landImpactPending; }
    void setLandImpactPending(bool on) { m_landImpactPending = on; }
    bool frozen() const { return m_frozen; }
    void setFrozen(bool on) { m_frozen = on; }
    bool blocked() const { return m_blocked; }
    bool angleLimited(int axis) const { return m_angleLimited[axis]; }
    void setAngleLimited(int axis, bool on) { m_angleLimited[axis] = on; }
    bool axisLocked(int axis) const { return m_lockAxis[axis]; }
    void setAxisLocked(int axis, bool on) { m_lockAxis[axis] = on; }
    float netCorrectionTime() const { return m_netCorrectionTime; }
    void setNetCorrectionTime(float seconds) { m_netCorrectionTime = seconds; }

protected:
    MoeMotionState m_prevState;   // +0x004 (the state before this step)
    MoeMotionState m_state;       // +0x048 (the current state)
    MoeMotionState m_targetState; // +0x08c (target angles, rates and speed)
    // +0x0d0: the network target (position and speed); IntegrateLinear keeps
    // its velocity equal to the state's.
    MoeMotionState m_netState;
    float m_maxSpeed = 0.0f;            // +0x114 (template "Max Speed")
    float m_speedCap = 0.0f;            // +0x118 (current cap, <= the maximum)
    float m_maxAccel = 0.0f;            // +0x11c
    float m_maxRotSpeed = 0.0f;         // +0x120 (the turn limit's ceiling, SetTurnPercent's scale)
    float m_rotSpeedClamp = 0.0f;       // +0x124
    float m_maxRotAccel = 0.0f;         // +0x128
    float m_turnRadius = 0.0f;          // +0x12c (TurnRateLimit's radius term; 0: no limit)
    Vec3 m_gravity{0.0f, -10.0f, 0.0f}; // +0x130 (MA 0x351050)
    float m_mass = 0.0f;                // +0x13c
    Vec3 m_unknown140;                  // +0x140 (0; no reader in unit E16)
    Vec3 m_invInertia;                  // +0x14c (12 / (mass * 200) on each axis)
    float m_collisionCoeff = 0.5f;      // +0x158 (restitution)
    // +0x15c: the impulse state. Its velocity (+0x168) is a knockback impulse
    // that replaces the velocity while it decays; its rates (+0x194 pitch,
    // +0x198 yaw, +0x19c roll) override the integrated rates.
    MoeMotionState m_impulseState;
    // +0x1a0: the free state. Its velocity (+0x1ac) is the free velocity
    // (gravity, jump jets, falls) added on top of the drive velocity.
    MoeMotionState m_freeState;
    MoeEntity* m_lastImpactOther = nullptr; // +0x1e4 (the last impact's MoeImpactInfo::other)
    int m_contactCount = 0;                 // +0x1e8
    Vec3 m_contactNormals[kMaxContacts];    // +0x1ec
    // +0x234..+0x243: 16 bytes the constructor leaves (no reader in unit E16).
    float m_angleMin[3] = {};       // +0x244
    float m_angleMax[3] = {};       // +0x250
    bool m_steerToAngle = true;     // +0x25c (turn towards the target angles)
    bool m_gravityDisabled = false; // +0x25d
    // +0x25e: the forward vector stays level (heading only) even with gravity
    // disabled, and the turn limit's speed term is halved. OpenMA name.
    bool m_planarHeading = false;
    bool m_collisionResponse = true;  // +0x25f (impacts move the body)
    bool m_noGroundClamp = false;     // +0x260 (no ground clamp, no landing check)
    bool m_kinematic = false;         // +0x261 (the position was set from outside)
    bool m_kinematicRotation = false; // +0x262 (the angles were set from outside)
    bool m_terrainFollow = true;      // +0x263 (query the ground height)
    bool m_driveEnabled = true;       // +0x264
    bool m_landImpactPending = false; // +0x265 (an upward impulse: report the landing)
    bool m_frozen = false;            // +0x266 (no linear step)
    bool m_blocked = false;           // +0x267 (a contact stopped the horizontal motion)
    bool m_angleLimited[3] = {};      // +0x268
    bool m_lockAxis[3] = {};          // +0x26b (heading, pitch, roll)
    float m_netCorrectionTime = 0.0f; // +0x270 (seconds of network correction left)
};

} // namespace ma::engine
