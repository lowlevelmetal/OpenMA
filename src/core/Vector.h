// Adapted from OpenMM2 (GPL-3.0-or-later, same author): the Vec2/Vec4 skeleton.
#pragma once

// The engine's vectors (local/re/maps/boot.md section 11, numerics.md
// section 3): 32-bit floats, D3D conventions (left-handed, +X right, +Y up,
// +Z forward).
//
// The element-wise operators round each result to float, which is what the
// original's x87 code gives when it stores the result of one operation (the
// double result of a float + - * / rounds to the same float as the float
// operation does). Chains differ: the x87 keeps intermediates at 53 bits, so
// ported code writes a chain out in X87 (double) with the original's order
// and rounds where the original stores. The original has no out-of-line dot
// product: every one is inlined and summed in its own order, so dot() is an
// OpenMA convenience and ported code spells its sums out.

#include "core/Scalar.h"
#include "core/X87.h"

namespace ma {

// The length at or below which the normalizers make a vector zero, MA 0x2ea0d0.
inline constexpr float kNormalizeEpsilon = 1e-6f;

// OpenMA: 2D points for the UI and the renderer. The original's Vector2
// operations are all inline (for example in the Terrain code) and are ported
// where they are used.
struct Vec2 {
    float x = 0, y = 0;

    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}

    constexpr Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    constexpr Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    constexpr Vec2 operator-() const { return {-x, -y}; }
    constexpr Vec2 operator*(float s) const { return {x * s, y * s}; }
    constexpr Vec2& operator+=(Vec2 o) { return *this = *this + o; }
    constexpr Vec2& operator-=(Vec2 o) { return *this = *this - o; }
    constexpr bool operator==(const Vec2&) const = default;

    // MA 0x00196aa0 Vector2::Normalize (emitted among the decals' code, unit
    // G09): len = SqrtClamped(float(x*x + y*y)); a length at or below 1e-6f
    // (or NaN) scales both components by 0, otherwise each becomes
    // float((1 / len) * c) with the reciprocal unrounded. Returns len (ST0).
    X87 normalize();
};

struct Vec3 {
    float x = 0, y = 0, z = 0;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    constexpr float& operator[](int i) { return i == 0 ? x : (i == 1 ? y : z); }
    constexpr float operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }

    constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    // MA 0x0004c6a0 (a Vector3 scale the plan gives unit E07): each component
    // times s, rounded once.
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3& operator+=(const Vec3& o) { return *this = *this + o; }
    constexpr Vec3& operator-=(const Vec3& o) { return *this = *this - o; }
    constexpr Vec3& operator*=(float s) { return *this = *this * s; }
    constexpr bool operator==(const Vec3&) const = default;

    // OpenMA: x, y, z summed left to right at 53 bits, rounded to float.
    constexpr float dot(const Vec3& o) const {
        return static_cast<float>((static_cast<X87>(x) * o.x + static_cast<X87>(y) * o.y) +
                                  static_cast<X87>(z) * o.z);
    }
    // this x o as the original's inline cross products compute it when they
    // store the result: each component a*b - c*d with both products exact
    // and one rounding to float (MA 0x001f8040, 0x001f8340 and others).
    constexpr Vec3 cross(const Vec3& o) const {
        return {static_cast<float>(static_cast<X87>(y) * o.z - static_cast<X87>(z) * o.y),
                static_cast<float>(static_cast<X87>(z) * o.x - static_cast<X87>(x) * o.z),
                static_cast<float>(static_cast<X87>(x) * o.y - static_cast<X87>(y) * o.x)};
    }
    // OpenMA: the length, sqrt((x*x + y*y) + z*z) rounded to float once.
    float length() const;

    // MA 0x00037c50 Vector3::Normalize: s = float((x*x + y*y) + z*z),
    // len = SqrtClamped(s); a length at or below 1e-6f (or NaN) makes the
    // vector zero, otherwise each component becomes float((1 / len) * c)
    // with the reciprocal unrounded. Returns len (ST0).
    X87 normalize();
    // MA 0x001f7480 Vector3::NormalizeCopy (a misleading name: it works in
    // place): normalize() with Math::Sqrt instead of Math::SqrtClamped.
    X87 normalizeUnclamped();
    // MA 0x001f6ed0 Vec3::SetNormalized: this = v normalized as normalize()
    // does it (v may be this). Returns the length.
    X87 setNormalized(const Vec3& v);
    // MA 0x0004c6d0 Vector3::NearlyEqual: each difference this - o, rounded
    // to float, has Math::Abs at or below `tolerance` (NaN fails).
    bool nearlyEqual(const Vec3& o, float tolerance) const;
    // MA 0x00053e50 (unnamed, a Vector3 COMDAT in unit E08's range):
    // (x*x + y*y) + z*z, unrounded (ST0).
    X87 lengthSquared() const;
    // OpenMA: a normalized copy (normalize() rules).
    Vec3 normalized() const {
        Vec3 r = *this;
        r.normalize();
        return r;
    }
};

// MA 0x00037d00 Vec3::RotateY(v, angle, out): v turned by `angle` radians
// about +Y with Math::SinCos's float sine and cosine: x' = float(s*z + c*x),
// y' = y, z' = float(c*z - s*x), each with its products unrounded; every
// component of v is read before the result is written, so out may be v.
// (Filed with the renderer by the plan's index; a foundation function, added
// in wave 4, where units G15 and G43 both ported it and the merge kept one.)
Vec3 rotateY(const Vec3& v, float angle);

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;

    constexpr Vec4() = default;
    constexpr Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Vec4(const Vec3& v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}

    constexpr Vec3 xyz() const { return {x, y, z}; }
    constexpr bool operator==(const Vec4&) const = default;
};

} // namespace ma
