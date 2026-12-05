#pragma once

// The engine's bounding sphere (MA 0x001fac70-0x001fadf2): the centre and
// radius every bounding volume keeps at +0x04 and the scene nodes merge into
// their culling spheres. 32-bit floats, the x87 model of core/X87.h. The
// parity record is docs/parity/E18-spatial.md.

#include "core/Matrix.h"
#include "core/Vector.h"

#include <bit>

namespace ma::engine {

// The radius of the empty sphere the volumes start from and the smallest
// radius the ray tests accept: 0x3951b717 (0.0002f), MA 0x2eba28 (also pushed
// as an immediate by the constructors).
inline constexpr float kVolumeMinRadius = std::bit_cast<float>(0x3951b717u);

// A sphere: four floats with no vtable.
struct Sphere {
    Vec3 center;         // +0x00
    float radius = 0.0f; // +0x0c

    // MA 0x001fac70 Sphere::Set: centre and radius as given.
    void set(const Vec3& c, float r);

    // MA 0x001face0 Sphere::Merge: grows this sphere to enclose `other`.
    // The offset d = other.centre - centre is stored as floats and dr =
    // other.radius - radius stays on the x87 stack; with s = float((dx dx +
    // dz dz) + dy dy): when dr dr < s (or a NaN), len = SqrtClamped(s), k =
    // ((len + other.radius) - radius) / (len + len), the centre moves by d k
    // (x unrounded, y and z through float spills) and the radius becomes
    // ((radius + other.radius) + len) * 0.5f; otherwise, when dr >= 0, this
    // becomes `other`, and when dr < 0 nothing changes. Returns true.
    bool merge(const Sphere& other);

    // MA 0x001faca0 Sphere::TransformCenter: the centre through m
    // (Matrix4::TransformPoint, the radius unchanged). Returns true.
    bool transformCenter(const Mat44& m);
};

} // namespace ma::engine
