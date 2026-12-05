// Adapted from OpenMM2 (GPL-3.0-or-later, same author): the Mat44 skeleton and the D3DX helpers.
#pragma once

// The engine's matrices (MA 0x001f5dd0-0x001f8600, local/re/maps/boot.md
// section 11), with the conventions of Direct3D 8 and D3DX:
//
//   * 32-bit floats everywhere.
//   * Row vectors: a point is transformed as p' = p * M.
//   * Mat44 is row-major, m[row][column], translation in row 3
//     (m[3][0..2]), as the original stores it (M[12..14]).
//   * Left-handed, +X right, +Y up, +Z forward (into the screen).
//   * Euler angles in radians: positive pitch looks down.
//
// Each ported function sums its products in the original's order (the
// compiler scheduled every element of a product differently) with 53-bit
// intermediates, rounding to float where the original stores. The parity
// record is docs/parity/core.md.

#include "core/Vector.h"
#include "core/X87.h"

namespace ma {

struct Mat44;

// A 3x3 matrix, row-major: the minors of Matrix4::Determinant.
struct Mat33 {
    float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};

    // MA 0x001fb830 Matrix3::FromMinor: m without row `row` and column `col`.
    static Mat33 minorOf(const Mat44& m, int row, int col);
    // MA 0x001fb8c0 Matrix3::Determinant: ((m12 m20 - m22 m10) m01 +
    // (m21 m10 - m20 m11) m02) + (m22 m11 - m12 m21) m00, unrounded.
    X87 determinant() const;
};

// 4x4 matrix, row-major, for row vectors (Direct3D's D3DMATRIX layout).
struct Mat44 {
    float m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};

    static constexpr Mat44 identity() { return {}; }
    constexpr bool operator==(const Mat44&) const = default;

    constexpr Vec3 row(int i) const { return {m[i][0], m[i][1], m[i][2]}; }
    constexpr void setRow(int i, const Vec3& v) {
        m[i][0] = v.x;
        m[i][1] = v.y;
        m[i][2] = v.z;
    }

    // MA 0x001f5dd0 Matrix4::Multiply: out = a * b (a first, then b, for row
    // vectors). b is transposed into a scratch copy first and out may be a
    // or b.
    static void multiply(const Mat44& a, const Mat44& b, Mat44& out);
    // MA 0x001f6830 Matrix4::operator*: this * o.
    Mat44 operator*(const Mat44& o) const;
    // MA 0x001f6460 Matrix4::operator*=: this = this * o.
    Mat44& operator*=(const Mat44& o);

    // MA 0x001f66d0 Matrix4::TransformVec4: v * this, every component from
    // the original v.
    Vec4 transform(const Vec4& v) const;
    // MA 0x001f65f0 Matrix4::TransformPoint: v * this with w = 1.
    Vec3 transformPoint(const Vec3& v) const;
    // MA 0x001f6670 Matrix4::TransformPointInPlace: the same product summed in
    // another order for y and z.
    void transformPointInPlace(Vec3& v) const;
    // MA 0x001f67d0 Matrix4::TransformVector: v * the upper 3x3 into out,
    // component by component; a later component reads v after out's earlier
    // ones were written, so out may be v.
    void transformVector(const Vec3& v, Vec3& out) const;
    // MA 0x001f6770 Vec3::RotateByMatrix3: v = v * the upper 3x3.
    void rotateInPlace(Vec3& v) const;

    // MA 0x001f6520 Matrix4::Transpose (in place).
    void transpose();
    // MA 0x001f6570 Matrix4::SetTranspose: this = transpose(o).
    void setTranspose(const Mat44& o);
    // MA 0x001f6870 Matrix4::Invert: Gauss-Jordan elimination with partial
    // pivoting. A zero pivot makes this the identity and returns 0; otherwise
    // this becomes the inverse and the inverse's determinant is returned.
    X87 invert();
    // MA 0x001f6480 Matrix4::Determinant: cofactor expansion along row 0.
    X87 determinant() const;
    // MA 0x001f65d0 Matrix4::NormalizeRows: Vector3::Normalize on rows 0-2.
    void normalizeRows();
    // MA 0x001f8540 Matrix4::ScaleRows: row i of the 3x3 times s[i].
    void scaleRows(const Vec3& s);
    // MA 0x001f85a0 Matrix4::ScaleColumns: column j of the 3x3 times s[j].
    void scaleColumns(const Vec3& s);

    // MA 0x001f7f00 Matrix4::FromYawPitchRoll: D3DXMatrixRotationYawPitchRoll
    // (roll about Z, then pitch about X, then yaw about Y; row 2 is the
    // forward axis (cos p sin y, -sin p, cos p cos y)).
    static Mat44 fromYawPitchRoll(float yaw, float pitch, float roll);
    // MA 0x001f8040 Matrix4::FromDirectionUp: row 2 = dir normalized, row 0 =
    // up x dir normalized, row 1 = dir x row 0. When |dir . up| >= 0.9999996
    // up becomes (0, 1, 0), or (1, 0, 0) when up's y is that close to +-1.
    static Mat44 fromDirectionUp(const Vec3& dir, const Vec3& up);
    // MA 0x001f8230 Matrix4::FromAxisAngle: D3DXMatrixRotationAxis (the axis is
    // normalized first).
    static Mat44 fromAxisAngle(const Vec3& axis, float angle);
    // MA 0x001f8340 Matrix4::FromRotationBetween: the rotation turning `from`
    // into `to` (both unit) about their cross product; identity when they
    // are parallel, a half turn about an axis perpendicular to `from` when
    // they are opposite.
    static Mat44 fromRotationBetween(const Vec3& from, const Vec3& to);
    // MA 0x001f84a0 Matrix4::ToYawPitchRoll: pitch = asin(-m21), yaw =
    // atan2(m20, m22), roll = atan2(m01, m11); when |pitch| is within
    // 0.0002f of pi/2, roll = atan2(m02, m00) and yaw = 0.
    void toYawPitchRoll(float* yaw, float* pitch, float* roll) const;

    // MA 0x001f7db0 / 0x001f7e20 / 0x001f7e90 Matrix4::RotationX / Y / Z:
    // D3DXMatrixRotationX/Y/Z (clockwise looking along the axis towards the
    // origin), sine and cosine from Math::SinCos.
    static Mat44 rotationX(float a);
    static Mat44 rotationY(float a);
    static Mat44 rotationZ(float a);

    // OpenMA: D3DXMatrixTranslation, D3DXMatrixScaling (D3DX is replaced, not
    // ported; these follow its documentation).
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
    // OpenMA: D3DXMatrixLookAtLH, the view matrix of a camera at `eye` looking
    // at `at`.
    static Mat44 lookAtLH(const Vec3& eye, const Vec3& at, const Vec3& up);
    // OpenMA: D3DXMatrixPerspectiveFovLH: vertical field of view in radians,
    // aspect = width / height; view-space z in [zn, zf] maps to depth 0..1.
    static Mat44 perspectiveFovLH(float fovY, float aspect, float zn, float zf);
    // OpenMA: D3DXMatrixOrthoOffCenterLH: x in [l, r] to -1..1, y in [b, t] to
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

// The engine's quaternion (x, y, z, w), MA 0x001fb720-0x001fb800, the 0x1000
// form of Transform.
struct Quat {
    float x = 0, y = 0, z = 0, w = 1;

    constexpr bool operator==(const Quat&) const = default;

    // MA 0x001fb720 Quaternion::Normalize: scaled by 1 / sqrt(((x*x + y*y) +
    // z*z) + w*w), without a zero check.
    void normalize();
    // MA 0x001fb780 Quaternion::ToAxisAngle: normalizes this in place, then
    // angle = 2 acos(w) and axis = (x, y, z) / sqrt(1 - w*w), the divisor
    // replaced by 1 when it is below 0.0002f.
    void toAxisAngle(Vec3* axis, float* angle);
    // MA 0x001fb800 Quaternion::ToMatrix: Mat44::fromAxisAngle of
    // toAxisAngle (which normalizes this).
    Mat44 toMatrix();
};

} // namespace ma
