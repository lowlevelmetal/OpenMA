#pragma once

// The spatial database's 2D geometry (MA 0x0021ee90-0x0021efde): circles and
// rays in the XZ plane. The loose quadtree ignores y (scene map section 8):
// an object is a circle (x, z, radius), a cell is the circle around its loose
// square. The parity record is docs/parity/E18-spatial.md.

#include "core/Vector.h"

namespace ma::engine {

// A circle in the XZ plane: three floats.
struct Circle {
    float x = 0.0f; // +0x00
    float z = 0.0f; // +0x04
    float r = 0.0f; // +0x08
};

// A ray in the XZ plane: origin (x, z) and direction (x, z), four floats.
struct Ray2 {
    Vec2 origin; // +0x00 (x, z)
    Vec2 dir;    // +0x08 (x, z), unit length for the tests below
};

// How a circle lies against another.
enum class CircleOverlap : int {
    Outside = 0,  // disjoint
    Overlaps = 1, // crossing, or `inner` holds the other
    Inside = 2,   // `outer` lies wholly inside the query circle
};

// MA 0x0021ee90 Circle::Classify(cell, query): with d² = (dx dx + dz dz)
// from cell to query (unrounded): d² > (rc + rq)² gives Outside; (rq - rc)²
// <= d² (or a NaN) gives Overlaps; then rc < rq gives Inside, else Overlaps.
CircleOverlap classify(const Circle& cell, const Circle& query);

// MA 0x0021ef00 (unnamed): a 2D ray against a circle, the XZ copy of the ray
// and sphere test MA 0x001f8f00. A radius at or below 0.0002f misses (0).
// With m = centre - origin unrounded, the projection p = float(mz dz + mx dx),
// s = float(mx mx + mz mz) and rr = float(r r): p < 0 and s > rr misses;
// h = s - p p > rr misses; otherwise q = Math::Sqrt(float(rr - h)), and
// either the origin is outside (s > rr: t = p - q, result 1) or inside
// (t = q + p, result 2). *t (when given) receives t rounded to float.
int rayCircle(const Ray2& ray, const Circle& circle, float* t);

} // namespace ma::engine
