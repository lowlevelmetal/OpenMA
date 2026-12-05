// Adapted from OpenMM2 (GPL-3.0-or-later, same author): the type skeleton only.
#pragma once

// PLACEHOLDER vector/matrix types. The real library is ported from the
// original's math code (MA 0x001f5000-0x001fc000, local/re/maps/boot.md
// section 11) once it is mapped function by function; until then this
// header gives the engine modules the types they need with the original's
// conventions, which are those of Direct3D 8 and D3DX:
//
//   * 32-bit floats everywhere.
//   * Row vectors: a point is transformed as p' = p * M.
//   * Mat44 is row-major, m[row][column], translation in row 3
//     (m[3][0..2]), as the original stores it (M[12..14]).
//   * Left-handed, +X right, +Y up, +Z forward (into the screen).
//   * Clip space as Direct3D: depth 0 (near) .. 1 (far).
//
// The factory functions below compute what the D3DX functions of the same
// name compute (their definitions are public documentation); summation
// orders and the reciprocal tricks of the original's own code are NOT
// reproduced yet. Game code must not rely on the exact rounding of anything
// here until it has been ported and recorded in docs/parity/. The
// trigonometry goes through core/Libm.h, so the results are at least the
// same on every platform.

#include "core/Libm.h"

#include <cmath>
#include <cstdint>
#include <numbers>

namespace ma {

inline constexpr float kPi = std::numbers::pi_v<float>;
inline constexpr float kTwoPi = 2.0f * kPi;
inline constexpr float kHalfPi = 0.5f * kPi;
inline constexpr float kDegToRad = kPi / 180.0f;
inline constexpr float kRadToDeg = 180.0f / kPi;

constexpr float lerp(float a, float b, float t) {
    return a + (b - a) * t;
}
constexpr float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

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
};

struct Vec3 {
    float x = 0, y = 0, z = 0;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3& operator+=(const Vec3& o) { return *this = *this + o; }
    constexpr Vec3& operator-=(const Vec3& o) { return *this = *this - o; }
    constexpr bool operator==(const Vec3&) const = default;

    constexpr float dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    constexpr Vec3 cross(const Vec3& o) const {
        return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x};
    }
    float length() const { return std::sqrt(dot(*this)); }
    // Unit length; the zero vector stays zero.
    Vec3 normalized() const {
        const float l = length();
        return l > 0.0f ? Vec3{x / l, y / l, z / l} : Vec3{};
    }
};

struct Vec4 {
    float x = 0, y = 0, z = 0, w = 0;

    constexpr Vec4() = default;
    constexpr Vec4(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    constexpr Vec4(const Vec3& v, float w_) : x(v.x), y(v.y), z(v.z), w(w_) {}

    constexpr Vec3 xyz() const { return {x, y, z}; }
    constexpr bool operator==(const Vec4&) const = default;
};

// 4x4 matrix, row-major, for row vectors (Direct3D's D3DMATRIX layout).
struct Mat44 {
    float m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};

    static constexpr Mat44 identity() { return {}; }

    // this * o: applies this first, then o (row vectors).
    constexpr Mat44 operator*(const Mat44& o) const {
        Mat44 r;
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j)
                r.m[i][j] =
                    m[i][0] * o.m[0][j] + m[i][1] * o.m[1][j] + m[i][2] * o.m[2][j] + m[i][3] * o.m[3][j];
        return r;
    }
    // v * this.
    constexpr Vec4 transform(const Vec4& v) const {
        return {v.x * m[0][0] + v.y * m[1][0] + v.z * m[2][0] + v.w * m[3][0],
                v.x * m[0][1] + v.y * m[1][1] + v.z * m[2][1] + v.w * m[3][1],
                v.x * m[0][2] + v.y * m[1][2] + v.z * m[2][2] + v.w * m[3][2],
                v.x * m[0][3] + v.y * m[1][3] + v.z * m[2][3] + v.w * m[3][3]};
    }
    constexpr bool operator==(const Mat44&) const = default;

    // D3DXMatrixTranslation, D3DXMatrixScaling.
    static constexpr Mat44 translation(const Vec3& t) {
        Mat44 r;
        r.m[3][0] = t.x;
        r.m[3][1] = t.y;
        r.m[3][2] = t.z;
        return r;
    }
    static constexpr Mat44 scaling(const Vec3& s) {
        Mat44 r;
        r.m[0][0] = s.x;
        r.m[1][1] = s.y;
        r.m[2][2] = s.z;
        return r;
    }
    // D3DXMatrixRotationX/Y/Z: angles in radians, clockwise when looking
    // along the axis towards the origin (left-handed).
    static Mat44 rotationX(float a) {
        const float c = libm::cos(a), s = libm::sin(a);
        Mat44 r;
        r.m[1][1] = c;
        r.m[1][2] = s;
        r.m[2][1] = -s;
        r.m[2][2] = c;
        return r;
    }
    static Mat44 rotationY(float a) {
        const float c = libm::cos(a), s = libm::sin(a);
        Mat44 r;
        r.m[0][0] = c;
        r.m[0][2] = -s;
        r.m[2][0] = s;
        r.m[2][2] = c;
        return r;
    }
    static Mat44 rotationZ(float a) {
        const float c = libm::cos(a), s = libm::sin(a);
        Mat44 r;
        r.m[0][0] = c;
        r.m[0][1] = s;
        r.m[1][0] = -s;
        r.m[1][1] = c;
        return r;
    }
    // D3DXMatrixLookAtLH: the view matrix of a camera at `eye` looking at `at`.
    static Mat44 lookAtLH(const Vec3& eye, const Vec3& at, const Vec3& up) {
        const Vec3 z = (at - eye).normalized();
        const Vec3 x = up.cross(z).normalized();
        const Vec3 y = z.cross(x);
        Mat44 r;
        const Vec3 axes[3] = {x, y, z};
        for (int c = 0; c < 3; ++c) {
            r.m[0][c] = axes[c].x;
            r.m[1][c] = axes[c].y;
            r.m[2][c] = axes[c].z;
            r.m[3][c] = -axes[c].dot(eye);
        }
        return r;
    }
    // D3DXMatrixPerspectiveFovLH: vertical field of view in radians,
    // aspect = width / height; view-space z in [zn, zf] maps to depth 0..1.
    static Mat44 perspectiveFovLH(float fovY, float aspect, float zn, float zf) {
        const float yScale = 1.0f / libm::tan(fovY * 0.5f);
        Mat44 r;
        r.m[0][0] = yScale / aspect;
        r.m[1][1] = yScale;
        r.m[2][2] = zf / (zf - zn);
        r.m[2][3] = 1.0f;
        r.m[3][2] = -zn * zf / (zf - zn);
        r.m[3][3] = 0.0f;
        return r;
    }
    // D3DXMatrixOrthoOffCenterLH: x in [l, r] to -1..1, y in [b, t] to
    // -1..1, z in [zn, zf] to 0..1. With b > t, y grows downwards (pixels).
    static constexpr Mat44 orthoOffCenterLH(float l, float r, float b, float t, float zn, float zf) {
        Mat44 o;
        o.m[0][0] = 2.0f / (r - l);
        o.m[1][1] = 2.0f / (t - b);
        o.m[2][2] = 1.0f / (zf - zn);
        o.m[3][0] = (l + r) / (l - r);
        o.m[3][1] = (t + b) / (b - t);
        o.m[3][2] = zn / (zn - zf);
        return o;
    }
};

} // namespace ma
