#pragma once

// The two volumes the player's targeting selects candidates with (unit G14,
// local/re/maps/camera.md 10.3 and 12): a cone from the camera along the line
// to the aim point, whose half angle is the weapon group's Targeting Engage
// Arc, and an infinite cylinder around that line, whose radius is the group's
// Engage Cylinder Radius. Neither has a vtable; the HUD builds them on the
// stack each time it acquires targets (MA 0x00185430, 0x001854b0).

#include "core/Math.h"

namespace ma::game {

// 0x34 bytes.
struct EngageCone {
    Vec3 apex;               // +0x00
    Vec3 axis;               // +0x0c (normalized by set)
    float length = 0;        // +0x18
    float halfAngle = 0;     // +0x1c degrees, wrapped to [-180, 180]
    float lengthSquared = 0; // +0x20
    Vec3 end;                // +0x24 apex + axis * length
    float cosHalfAngle = 0;  // +0x30

    // MA 0x0019ab10 EngageCone::Set: the half angle wrapped by
    // Math::WrapDegrees180 (the absolute value the original then computes is
    // thrown away), the axis normalized, the end point, the length squared
    // and the cosine of the half angle.
    EngageCone& set(const Vec3& apex, const Vec3& axis, float length, float halfAngle);
    // MA 0x0019ac00 EngageCone::Contains: the direction from the apex to
    // `point` normalized; its length is compared with the cone's length
    // squared (the shipped test: the cone is unbounded for lengths above 1);
    // then the cosine of the angle to the axis with cosHalfAngle. A NaN passes
    // both tests. `outCos` (when given) receives that cosine.
    bool contains(const Vec3& point, float* outCos) const;
};

// 0x20 bytes: a ray and its radius.
struct EngageCylinder {
    Ray axis;                // +0x00 origin and unit direction
    float radius = 0;        // +0x18
    float radiusSquared = 0; // +0x1c

    // MA 0x0019ada0 EngageCylinder::Set: the radius, the ray (its direction
    // normalized by Ray::Set), then the radius squared.
    EngageCylinder& set(const Vec3& origin, const Vec3& dir, float radius);
    // MA 0x0019ac90 EngageCylinder::Contains: the squared distance from
    // `point` to the axis line (projected with Math::FastLength3 as the
    // axis's length) at most the radius squared; `outDistanceSquared` (when
    // given) receives it rounded to float.
    bool contains(const Vec3& point, float* outDistanceSquared) const;
};

} // namespace ma::game
