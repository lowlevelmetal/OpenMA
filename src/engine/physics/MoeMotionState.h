#pragma once

// MoeMotionState (0x44 bytes): one kinematic state of a physics body
// (local/re/maps/mech.md 3.2). A MoePhysicsBody holds six of them: the state
// of the previous step, the current state, the commanded target, the
// network target, the impulse state and the free state; each uses the fields
// its role needs.
//
// Angles are in degrees: the heading (yaw, angle 0) turns from +Z towards
// +X, the pitch is angle 1 and the roll angle 2. The rates are stored pitch,
// yaw, roll (+0x38, +0x3c, +0x40), not in the angles' order; SetAngularRates
// takes them yaw, pitch, roll.

#include "core/Vector.h"
#include "core/X87.h"

namespace ma::engine {

struct MoeMotionState {
    Vec3 position;             // +0x00 (y is up)
    Vec3 velocity;             // +0x0c (world units per second)
    Vec3 unknown18;            // +0x18 (cleared; no reader in unit E16)
    float speed = 0.0f;        // +0x24 (along the forward vector)
    float groundHeight = 0.0f; // +0x28 (the ground under the position)
    float heading = 0.0f;      // +0x2c (angle 0)
    float pitch = 0.0f;        // +0x30 (angle 1)
    float roll = 0.0f;         // +0x34 (angle 2)
    float pitchRate = 0.0f;    // +0x38 (degrees per second)
    float yawRate = 0.0f;      // +0x3c
    float rollRate = 0.0f;     // +0x40

    // MA 0x0021b190 MoeMotionState::Clear, which the body's constructor runs
    // on each of its states (the constructor of the state): every field 0.
    // The member initialisers give the same; clear() does it again.
    void clear();

    // The three angles (+0x2c heading, pitch, roll) as callers read and
    // write them together (OpenMA accessors).
    Vec3 angles() const { return Vec3{heading, pitch, roll}; }
    void setAngles(const Vec3& a) {
        heading = a.x;
        pitch = a.y;
        roll = a.z;
    }

    // MA 0x0021b0b0 MoeMotionState::GetSpeed (the float, left in ST0)
    X87 getSpeed() const { return speed; }
    // MA 0x0021b0c0 MoeMotionState::SetSpeed
    void setSpeed(float s) { speed = s; }
    // MA 0x0021b0d0 MoeMotionState::SetAngularRates(yaw, pitch, roll): each
    // clamped to [-360, 360] (a value below -360 becomes -360, then one above
    // 360 becomes 360; NaN passes), stored pitch, yaw, roll.
    void setAngularRates(float yaw, float pitch, float roll);
};

} // namespace ma::engine
