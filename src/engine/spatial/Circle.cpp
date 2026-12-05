#include "engine/spatial/Circle.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/spatial/Sphere.h"

namespace ma::engine {

namespace {

constexpr X87 mul(float a, float b) {
    return static_cast<X87>(a) * b;
}

} // namespace

// MA 0x0021ee90 Circle::Classify
CircleOverlap classify(const Circle& cell, const Circle& query) {
    const X87 dx = static_cast<X87>(query.x) - cell.x;
    const X87 dz = static_cast<X87>(query.z) - cell.z;
    const X87 distSq = dx * dx + dz * dz;
    const X87 sum = static_cast<X87>(cell.r) + query.r;
    if (sum * sum < distSq)
        return CircleOverlap::Outside;
    const X87 diff = static_cast<X87>(query.r) - cell.r;
    // Ordered "less": a NaN goes to Overlaps.
    if (!(distSq < diff * diff))
        return CircleOverlap::Overlaps;
    return cell.r < query.r ? CircleOverlap::Inside : CircleOverlap::Overlaps;
}

// MA 0x0021ef00 (unnamed): ray against circle in XZ
int rayCircle(const Ray2& ray, const Circle& circle, float* t) {
    if (circle.r <= kVolumeMinRadius) // ordered: a NaN radius goes on
        return 0;
    const X87 mx = static_cast<X87>(circle.x) - ray.origin.x;
    const X87 mz = static_cast<X87>(circle.z) - ray.origin.y;
    const float proj = static_cast<float>(mz * ray.dir.y + mx * ray.dir.x);
    const float distSq = static_cast<float>(mx * mx + mz * mz);
    const float rSq = static_cast<float>(mul(circle.r, circle.r));
    if (proj < 0.0f && distSq > rSq)
        return 0; // behind the origin, which is outside
    const X87 h = static_cast<X87>(distSq) - mul(proj, proj);
    if (h > rSq)
        return 0; // the line passes outside
    const X87 q = math::sqrt(static_cast<float>(static_cast<X87>(rSq) - h));
    int result;
    X87 hit;
    if (distSq > rSq) {
        hit = static_cast<X87>(proj) - q;
        result = 1;
    } else {
        hit = q + proj;
        result = 2;
    }
    if (t)
        *t = static_cast<float>(hit);
    return result;
}

} // namespace ma::engine
