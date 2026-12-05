#pragma once

// The helpers of the Moe physics (MA 0x002170c0-0x00218100) that do not read
// a body: rate and angle stepping, the contact slide, the inertia of a mass,
// the damped spring (local/re/maps/mech.md 3).
//
// Times come in whole milliseconds, read as unsigned (the original's FILD
// plus 2^32 when the sign bit is set) and scaled by 0.001f; angles in
// degrees. Results the original leaves in ST0 are returned unrounded (X87).

#include "core/Vector.h"
#include "core/X87.h"

#include <cstdint>

namespace ma::engine {

struct MoePhysics {
    // The original's frame step in seconds: dtMs as unsigned times 0.001f,
    // at 53 bits (not rounded to float: callers that store it round it).
    static constexpr X87 msToSeconds(std::uint32_t dtMs) {
        return static_cast<X87>(dtMs) * static_cast<X87>(0.001f);
    }

    // MA 0x002170c0 MoePhysics::ApproachRate(current, target, accel, dtMs):
    // the target when float(target - current) is within 0.005 (NaN goes on);
    // otherwise a step float(dt * accel), tripled (rounded again) when the
    // target and the current value lie on opposite sides of zero or the
    // difference points across zero from the target; the target again when
    // the difference is within the step; else current minus the step (the
    // difference negative) or the step plus current.
    static X87 approachRate(float current, float target, float accel, std::uint32_t dtMs);

    // MA 0x002171f0 (unnamed; OpenMA: MoePhysics::StepAngleTowardAtRate)
    // (angle, target, rate, dtMs): both angles wrapped into [0, 360) (fmod,
    // then +360 when negative, each rounded), the shortest difference in
    // [-180, 180) (rounded); the target when |difference| is within
    // float(dt * rate); otherwise angle minus or plus that step (by the
    // difference's sign), wrapped once into [0, 360) at 53 bits.
    static X87 stepAngleTowardAtRate(float angle, float target, float rate, std::uint32_t dtMs);

    // MA 0x00217330 (unnamed; OpenMA: MoePhysics::AngleDirection180)(from,
    // to): both through Math::WrapDegrees180 (from rounded, to kept): 0 when
    // |float(to - from)| < 0.005, -1 when the rounded `to` is below `from`,
    // else 1 (a NaN gives 1).
    static int angleDirection180(float from, float to);

    // MA 0x00217470 MoePhysics::StepAngleToward(angle, target, &rate, dtMs):
    // as stepAngleTowardAtRate with the step float(dt * rate), except that
    // arrival (|difference| <= |step|) also zeroes *rate.
    static X87 stepAngleToward(float angle, float target, float* rate, std::uint32_t dtMs);

    // MA 0x002175c0 MoePhysics::RemoveNormalComponent(in, out, normal): out =
    // in, then x is zeroed when in.x and normal.x have opposite signs (both
    // non-zero), y when in.y > 0 and normal.y < 0, z as x. `out` may be `in`.
    static void removeNormalComponent(const Vec3& in, Vec3& out, const Vec3& normal);

    // MA 0x00217d30 (unnamed; OpenMA: MoePhysics::Cross)(out, a, b): a x b,
    // each component one product difference rounded once (core's Vec3::cross).
    static Vec3 cross(const Vec3& a, const Vec3& b) { return a.cross(b); }

    // MA 0x00218080 (unnamed; OpenMA: MoePhysics::DampedSpring)(x, v, k, c):
    // one explicit Euler step of x'' = -k x - c v over the game timer's frame
    // step (the double at 0x364600): v = float(v + (-(k x) - c v) dt), then x
    // = float(x + v' dt) with v' unrounded. Returns the new x unrounded.
    static X87 dampedSpring(float& x, float& v, float k, float c);

    // MA 0x002180b0 (unnamed; OpenMA: MoePhysics::InverseInertia)(out, mass):
    // (0, 0, 0) for a zero mass, else each component 12 / (mass * 200).
    static void inverseInertia(Vec3& out, float mass);
};

} // namespace ma::engine
