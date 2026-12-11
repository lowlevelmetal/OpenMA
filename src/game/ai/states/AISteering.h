#pragma once

// The AI's steering (unit G12; MA 0x0019e3c0-0x0019fcf8, local/re/maps/ai.md
// 2.1): the 0x58-byte object every AI brain embeds at +0x2c. MAAIBrain's
// constructor (MA 0x0018a230) builds it, MAAIBrain::Attach (MA 0x00189fa0)
// attaches it to the unit, MAAIBrain::SetMoveMode (MA 0x0018bab0) and its
// path helpers pick the mode, and the brains' move-to slots (MA 0x00189cd0,
// 0x0018c6a0, 0x0018d3c0, 0x00190ba0) set the goal and steer (unit G11).
//
// One steer computes the velocity the unit wants (arriving at the goal,
// seeking it, or crossing the line through it square to the last leg), adds
// the change from the body's velocity to a "force", then turns force plus
// velocity into the body's throttle percent and target heading. Ground units
// first sweep three probes ahead (the weapon groups' sweep MA 0x00115300,
// unit G43) and steer along an obstacle's tangent; aircraft do the same with
// their own speed rules; a 'Mech told to jump hands the direction to its jump
// jets.
//
// The names are OpenMA's: the original's are unknown (0x0019ebf0 carried the
// guess AIState::ComputeInterceptCourse; it is the obstacle avoidance).
// Parity record: docs/parity/G12-ai-states-1.md.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeAIBrainRoot;
class MoeEntity;
class MoePhysicsBody;
} // namespace ma::engine

namespace ma::game {

class AISteering {
public:
    // The mode (+0x00), which MAAIBrain::SetMoveMode's helpers choose.
    enum Mode : std::int32_t {
        Arrive = 0,     // slow down inside the arrival radius
        Seek = 1,       // full speed at the goal
        FollowLine = 2, // cross the line through the goal square to the last leg
        Idle = 3,       // no desired velocity (the constructor's)
    };

    // The brains' request (0x0c bytes on their stack).
    struct Request {
        float minSpeedPercent = 0.0f; // +0x00 -> +0x2c
        float speedPercent = 0.0f;    // +0x04 -> +0x28
        bool reverse = false;         // +0x08 -> +0x40 a ground unit may back up
        bool jump = false;            // +0x09 a 'Mech uses its jump jets
    };

    // MA 0x0019e450 (unnamed; OpenMA: AISteering::AISteering): Idle, an
    // arrival radius of 1, everything else 0; the owner (+0x50) is left.
    AISteering() = default;

    // MA 0x0019eb20 (unnamed; OpenMA: Attach)(brain): the brain, its body
    // (+0x24) and owner (+0x20) kept; the arrival radius for speed 0; the
    // owner's half depth and half width from its node's world box; the kind
    // flags (flyer, helicopter, plane; else 'Mech or tank).
    void attach(engine::MoeAIBrainRoot* brain);
    // MA 0x0019e440 (unnamed; OpenMA: SetMode)
    void setMode(std::int32_t mode) { m_mode = mode; }
    // MA 0x0019e3c0 (unnamed; OpenMA: SetGoal)(p): taken (the old goal kept
    // as the previous one) only when |dx| + |dz| from the current goal is
    // above 1.
    void setGoal(const Vec3& p);
    // MA 0x0019fbf0 (unnamed; OpenMA: Steer)(out, request): the force of this
    // steer (also left in +0x04).
    Vec3 steer(const Request& request);

    // MA 0x0019e8a0 (unnamed; OpenMA: UpdateArriveRadius)(speed): 5 for an
    // MAMech; otherwise speed^2 / (2 * 3 * max accel) (0 without an
    // acceleration) + 1 + the half depth.
    void updateArriveRadius(float speed);
    // MA 0x0019e4b0 (unnamed; OpenMA: Seek)
    void seek();
    // MA 0x0019e560 (unnamed; OpenMA: Arrive)
    void arrive();
    // MA 0x0019e6c0 (unnamed; OpenMA: FollowLine)
    void followLine();
    // MA 0x0019ebf0 (named AIState::ComputeInterceptCourse; OpenMA:
    // AvoidObstacles)(velocity, out): the direction to steer (its length the
    // velocity's); true when an obstacle shaped it.
    bool avoidObstacles(const Vec3& velocity, Vec3& out);
    // MA 0x0019f560 (unnamed; OpenMA: SteerGround)(force)
    void steerGround(Vec3 force);
    // MA 0x0019f760 (unnamed; OpenMA: SteerFlying)(force)
    void steerFlying(Vec3 force);
    // MA 0x0019f950 (unnamed; OpenMA: SteerJump)(force): 'Mechs only.
    void steerJump(Vec3 force);
    // MA 0x0019e910 (unnamed; OpenMA: ProbeJump)(in, out, hit distance): a
    // 60-unit sweep along in's horizontal direction (the body lowered by 5
    // when more than 5 above the terrain); out is the probe when something
    // is hit (true), else in's direction at in's length.
    bool probeJump(const Vec3& in, Vec3& out, float& hitDistance);

    std::int32_t m_mode = Idle;                // +0x00
    Vec3 m_force;                              // +0x04
    Vec3 m_goal;                               // +0x10
    Vec3 m_prevGoal;                           // +0x1c
    float m_speedPercent = 0.0f;               // +0x28
    float m_minSpeedPercent = 0.0f;            // +0x2c
    float m_arriveRadius = 1.0f;               // +0x30
    float m_probeLength = 0.0f;                // +0x34
    float m_halfDepth = 0.0f;                  // +0x38 the node's world box, z
    float m_halfWidth = 0.0f;                  // +0x3c the node's world box, x (the sweep's radius)
    bool m_reverse = false;                    // +0x40
    bool m_isHelicopter = false;               // +0x41
    bool m_isFlyer = false;                    // +0x42
    bool m_isMech = false;                     // +0x43
    bool m_isPlane = false;                    // +0x44
    bool m_isTank = false;                     // +0x45
    engine::MoeAIBrainRoot* m_brain = nullptr; // +0x48
    engine::MoePhysicsBody* m_body = nullptr;  // +0x4c
    engine::MoeEntity* m_owner = nullptr;      // +0x50 (not set by the constructor)
    engine::MoeEntity* m_lastHit = nullptr;    // +0x54 what the first probe hit
};

} // namespace ma::game
