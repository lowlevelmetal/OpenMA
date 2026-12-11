#include "engine/render/VectorOps.h"

#include "core/Scalar.h"

namespace ma::engine {

// MA 0x00037bf0 Vector3::operator+
Vec3 vec3Add(const Vec3& a, const Vec3& b) {
    return {static_cast<float>(static_cast<X87>(b.x) + a.x), static_cast<float>(static_cast<X87>(b.y) + a.y),
            static_cast<float>(static_cast<X87>(b.z) + a.z)};
}

// MA 0x00037c20 Vector3::Length
X87 vec3Length(const Vec3& v) {
    const X87 x = v.x;
    const X87 y = v.y;
    const X87 z = v.z;
    const float sum = static_cast<float>((x * x + y * y) + z * z);
    return math::sqrtClamped(sum);
}

// MA 0x00037cb0 Vector3::RotateX
void vec3RotateX(const Vec3& in, float angle, Vec3& out) {
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(angle, &s, &c);
    const X87 y = static_cast<X87>(c) * in.y - static_cast<X87>(s) * in.z;
    const X87 z = static_cast<X87>(s) * in.y + static_cast<X87>(c) * in.z;
    out.x = in.x;
    out.y = static_cast<float>(y);
    out.z = static_cast<float>(z);
}

// MA 0x00037d00 Vec3::RotateY (the plan files it with core; it is the
// renderer translation unit's like RotateX): the products of the input
// (c z, s x, s z, c x) unrounded, x' = s z + c x and z' = c z - s x stored.
void vec3RotateY(const Vec3& in, float angle, Vec3& out) {
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(angle, &s, &c); // MA 0x001f5dc0
    const X87 y = in.y;
    const X87 z = static_cast<X87>(c) * in.z - static_cast<X87>(s) * in.x;
    const X87 x = static_cast<X87>(s) * in.z + static_cast<X87>(c) * in.x;
    out.x = static_cast<float>(x);
    out.y = static_cast<float>(y);
    out.z = static_cast<float>(z);
}

// MA 0x00038180 Matrix4::SetIdentity
void setIdentity(Mat44& m) {
    m = Mat44::identity();
}

} // namespace ma::engine
