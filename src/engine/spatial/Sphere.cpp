#include "engine/spatial/Sphere.h"

#include "core/Scalar.h"
#include "core/X87.h"

namespace ma::engine {

namespace {

constexpr X87 mul(float a, float b) {
    return static_cast<X87>(a) * b;
}

} // namespace

// MA 0x001fac70 Sphere::Set
void Sphere::set(const Vec3& c, float r) {
    center = c;
    radius = r;
}

// MA 0x001face0 Sphere::Merge
bool Sphere::merge(const Sphere& other) {
    // The centre offset is spilled as floats; the radius difference is not.
    const float dx = other.center.x - center.x;
    const float dy = other.center.y - center.y;
    const float dz = other.center.z - center.z;
    const X87 dr = static_cast<X87>(other.radius) - radius;
    const float distSq = static_cast<float>((mul(dx, dx) + mul(dz, dz)) + mul(dy, dy));
    if (!(dr * dr >= distSq)) {
        // Neither sphere holds the other (or a NaN): the sphere through the
        // two far ends of the line between the centres.
        const X87 len = math::sqrtClamped(distSq);
        const X87 k = ((len + other.radius) - radius) / (len + len);
        const float stepY = static_cast<float>(dy * k);
        const float stepZ = static_cast<float>(dz * k);
        const float x = static_cast<float>(dx * k + center.x);
        const float y = static_cast<float>(static_cast<X87>(stepY) + center.y);
        const float z = static_cast<float>(static_cast<X87>(stepZ) + center.z);
        center = {x, y, z};
        radius = static_cast<float>(((static_cast<X87>(radius) + other.radius) + len) * 0.5f);
    } else if (dr >= 0.0) {
        // `other` holds this sphere.
        *this = other;
    }
    return true;
}

// MA 0x001faca0 Sphere::TransformCenter
bool Sphere::transformCenter(const Mat44& m) {
    center = m.transformPoint(center);
    return true;
}

} // namespace ma::engine
