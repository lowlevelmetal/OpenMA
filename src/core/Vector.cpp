#include "core/Vector.h"

#include <cmath>

namespace ma {

namespace {

// The sum the normalizers pass to the square root: (x*x + y*y) + z*z at 53
// bits, stored as the float argument.
float squaredLengthArg(const Vec3& v) {
    return static_cast<float>((static_cast<X87>(v.x) * v.x + static_cast<X87>(v.y) * v.y) +
                              static_cast<X87>(v.z) * v.z);
}

// 1 / len unrounded, or 0 when len <= 1e-6f (and when len is NaN: the
// branch is taken on "below or equal or unordered").
X87 inverseOrZero(X87 len) {
    return len > kNormalizeEpsilon ? 1.0 / len : 0.0;
}

} // namespace

// MA 0x00196aa0 Vector2::Normalize
X87 Vec2::normalize() {
    const auto s = static_cast<float>(static_cast<X87>(x) * x + static_cast<X87>(y) * y);
    const X87 len = math::sqrtClamped(s);
    const X87 k = inverseOrZero(len);
    x = static_cast<float>(k * x);
    y = static_cast<float>(k * y);
    return len;
}

float Vec3::length() const {
    return static_cast<float>(
        std::sqrt((static_cast<X87>(x) * x + static_cast<X87>(y) * y) + static_cast<X87>(z) * z));
}

// MA 0x00037c50 Vector3::Normalize
X87 Vec3::normalize() {
    const X87 len = math::sqrtClamped(squaredLengthArg(*this));
    const X87 k = inverseOrZero(len);
    x = static_cast<float>(k * x);
    y = static_cast<float>(k * y);
    z = static_cast<float>(k * z);
    return len;
}

// MA 0x001f7480 Vector3::NormalizeCopy
X87 Vec3::normalizeUnclamped() {
    const X87 len = math::sqrt(squaredLengthArg(*this));
    const X87 k = inverseOrZero(len);
    x = static_cast<float>(k * x);
    y = static_cast<float>(k * y);
    z = static_cast<float>(k * z);
    return len;
}

// MA 0x001f6ed0 Vec3::SetNormalized
X87 Vec3::setNormalized(const Vec3& v) {
    const X87 len = math::sqrtClamped(squaredLengthArg(v));
    const X87 k = inverseOrZero(len);
    // Each component is read from v just before this one is written, as the
    // original does, so v may be *this.
    x = static_cast<float>(k * v.x);
    y = static_cast<float>(k * v.y);
    z = static_cast<float>(k * v.z);
    return len;
}

// MA 0x0004c6d0 Vector3::NearlyEqual
bool Vec3::nearlyEqual(const Vec3& o, float tolerance) const {
    const float dx = static_cast<float>(static_cast<X87>(x) - o.x);
    const float dy = static_cast<float>(static_cast<X87>(y) - o.y);
    const float dz = static_cast<float>(static_cast<X87>(z) - o.z);
    // Each test fails on "above or unordered".
    return math::abs(dx) <= tolerance && math::abs(dy) <= tolerance && math::abs(dz) <= tolerance;
}

// MA 0x00053e50 (Vector3::LengthSquared)
X87 Vec3::lengthSquared() const {
    return (static_cast<X87>(x) * x + static_cast<X87>(y) * y) + static_cast<X87>(z) * z;
}

// MA 0x00037d00 Vec3::RotateY. Every component of v is read before the
// result is written (the original may be given out == v).
Vec3 rotateY(const Vec3& v, float angle) {
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(angle, &s, &c); // MA 0x001f5dc0
    const X87 z = static_cast<X87>(c) * v.z - static_cast<X87>(s) * v.x;
    const X87 x = static_cast<X87>(s) * v.z + static_cast<X87>(c) * v.x;
    return {static_cast<float>(x), v.y, static_cast<float>(z)};
}

} // namespace ma
