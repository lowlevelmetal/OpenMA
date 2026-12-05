// Adapted from OpenMM2 (GPL-3.0-or-later, same author): the D3DX helpers lookAtLH and perspectiveFovLH.
#include "core/Matrix.h"

#include "core/Libm.h"
#include "core/Scalar.h"

#include <cstdint>

namespace ma {

namespace {

using Rows = float[4][4];

// The order in which Matrix4::Multiply (MA 0x001f5dd0) sums the four
// products of each element: out[i][j] = ((p[k0] + p[k1]) + p[k2]) + p[k3]
// with p[k] = a[i][k] * b[k][j] (exact at 53 bits). Read from the code; the
// in-place path (out == a) uses the same orders.
constexpr std::uint8_t kMultiplyOrder[4][4][4] = {
    {{2, 1, 3, 0}, {2, 3, 1, 0}, {2, 1, 3, 0}, {1, 3, 0, 2}},
    {{2, 3, 0, 1}, {0, 2, 3, 1}, {0, 3, 2, 1}, {3, 1, 0, 2}},
    {{0, 1, 2, 3}, {0, 1, 2, 3}, {0, 1, 3, 2}, {2, 3, 0, 1}},
    {{1, 2, 3, 0}, {1, 2, 3, 0}, {1, 3, 2, 0}, {0, 1, 3, 2}},
};

// One row of Matrix4::Invert's elimination: row -= f * pivot. The first
// product stays on the x87 stack; the other three are spilled as floats
// before they are subtracted.
void eliminate(float (&row)[4], const float (&pivot)[4], float f) {
    const X87 p0 = static_cast<X87>(f) * pivot[0];
    const float p1 = static_cast<float>(static_cast<X87>(f) * pivot[1]);
    const float p2 = static_cast<float>(static_cast<X87>(f) * pivot[2]);
    const float p3 = static_cast<float>(static_cast<X87>(f) * pivot[3]);
    row[0] = static_cast<float>(row[0] - p0);
    row[1] = static_cast<float>(static_cast<X87>(row[1]) - p1);
    row[2] = static_cast<float>(static_cast<X87>(row[2]) - p2);
    row[3] = static_cast<float>(static_cast<X87>(row[3]) - p3);
}

void swapRows(Rows& a, int r0, int r1) {
    for (int k = 0; k < 4; ++k) {
        const float t = a[r0][k];
        a[r0][k] = a[r1][k];
        a[r1][k] = t;
    }
}

} // namespace

// MA 0x001fb830 Matrix3::FromMinor
Mat33 Mat33::minorOf(const Mat44& src, int row, int col) {
    Mat33 r;
    int out = 0;
    for (int i = 0; i < 4; ++i) {
        if (i == row)
            continue;
        int c = 0;
        for (int j = 0; j < 4; ++j) {
            if (j == col)
                continue;
            r.m[out][c++] = src.m[i][j];
        }
        ++out;
    }
    return r;
}

// MA 0x001fb8c0 Matrix3::Determinant
X87 Mat33::determinant() const {
    const auto p = [](float a, float b) { return static_cast<X87>(a) * b; };
    return ((p(m[1][2], m[2][0]) - p(m[2][2], m[1][0])) * m[0][1] +
            (p(m[2][1], m[1][0]) - p(m[2][0], m[1][1])) * m[0][2]) +
           (p(m[2][2], m[1][1]) - p(m[1][2], m[2][1])) * m[0][0];
}

// MA 0x001f5dd0 Matrix4::Multiply
void Mat44::multiply(const Mat44& a, const Mat44& b, Mat44& out) {
    // The original transposes b into a static scratch matrix first, then
    // writes out row by row (through a temporary row when out is a).
    const Mat44 bt = [&] {
        Mat44 t;
        t.setTranspose(b);
        return t;
    }();
    const Mat44 src = a;
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            const std::uint8_t* k = kMultiplyOrder[i][j];
            const auto p = [&](int n) { return static_cast<X87>(src.m[i][k[n]]) * bt.m[j][k[n]]; };
            out.m[i][j] = static_cast<float>(((p(0) + p(1)) + p(2)) + p(3));
        }
    }
}

// MA 0x001f6830 Matrix4::operator*
Mat44 Mat44::operator*(const Mat44& o) const {
    Mat44 r;
    multiply(*this, o, r);
    return r;
}

// MA 0x001f6460 Matrix4::operator*=
Mat44& Mat44::operator*=(const Mat44& o) {
    multiply(*this, o, *this);
    return *this;
}

// MA 0x001f66d0 Matrix4::TransformVec4
Vec4 Mat44::transform(const Vec4& v) const {
    const auto p = [](float a, float b) { return static_cast<X87>(a) * b; };
    Vec4 r;
    r.y = static_cast<float>(((p(m[3][1], v.w) + p(m[2][1], v.z)) + p(m[0][1], v.x)) + p(m[1][1], v.y));
    r.z = static_cast<float>(((p(m[3][2], v.w) + p(m[2][2], v.z)) + p(m[0][2], v.x)) + p(m[1][2], v.y));
    r.w = static_cast<float>(((p(m[3][3], v.w) + p(m[2][3], v.z)) + p(m[0][3], v.x)) + p(m[1][3], v.y));
    r.x = static_cast<float>(((p(m[3][0], v.w) + p(m[2][0], v.z)) + p(m[1][0], v.y)) + p(v.x, m[0][0]));
    return r;
}

// MA 0x001f65f0 Matrix4::TransformPoint
Vec3 Mat44::transformPoint(const Vec3& v) const {
    const auto p = [](float a, float b) { return static_cast<X87>(a) * b; };
    return {static_cast<float>(((p(m[2][0], v.z) + p(m[1][0], v.y)) + p(v.x, m[0][0])) + m[3][0]),
            static_cast<float>(((p(m[2][1], v.z) + p(m[0][1], v.x)) + p(m[1][1], v.y)) + m[3][1]),
            static_cast<float>(((p(m[2][2], v.z) + p(m[0][2], v.x)) + p(m[1][2], v.y)) + m[3][2])};
}

// MA 0x001f6670 Matrix4::TransformPointInPlace
void Mat44::transformPointInPlace(Vec3& v) const {
    const auto p = [](float a, float b) { return static_cast<X87>(a) * b; };
    const float y = static_cast<float>(((p(m[2][1], v.z) + p(m[1][1], v.y)) + p(m[0][1], v.x)) + m[3][1]);
    const float z = static_cast<float>(((p(m[2][2], v.z) + p(m[1][2], v.y)) + p(m[0][2], v.x)) + m[3][2]);
    const float x = static_cast<float>(((p(m[2][0], v.z) + p(m[1][0], v.y)) + p(v.x, m[0][0])) + m[3][0]);
    v = {x, y, z};
}

// MA 0x001f67d0 Matrix4::TransformVector
void Mat44::transformVector(const Vec3& v, Vec3& out) const {
    const auto p = [](float a, float b) { return static_cast<X87>(a) * b; };
    out.x = static_cast<float>((p(m[2][0], v.z) + p(m[1][0], v.y)) + p(v.x, m[0][0]));
    out.y = static_cast<float>((p(m[0][1], v.x) + p(m[2][1], v.z)) + p(m[1][1], v.y));
    out.z = static_cast<float>((p(m[0][2], v.x) + p(m[2][2], v.z)) + p(m[1][2], v.y));
}

// MA 0x001f6770 Vec3::RotateByMatrix3
void Mat44::rotateInPlace(Vec3& v) const {
    const auto p = [](float a, float b) { return static_cast<X87>(a) * b; };
    const float x = static_cast<float>((p(m[2][0], v.z) + p(m[1][0], v.y)) + p(v.x, m[0][0]));
    const float y = static_cast<float>((p(m[2][1], v.z) + p(m[1][1], v.y)) + p(m[0][1], v.x));
    const float z = static_cast<float>((p(m[2][2], v.z) + p(m[1][2], v.y)) + p(m[0][2], v.x));
    v = {x, y, z};
}

// MA 0x001f6520 Matrix4::Transpose
void Mat44::transpose() {
    for (int i = 0; i < 4; ++i) {
        for (int j = i + 1; j < 4; ++j) {
            const float t = m[i][j];
            m[i][j] = m[j][i];
            m[j][i] = t;
        }
    }
}

// MA 0x001f6570 Matrix4::SetTranspose
void Mat44::setTranspose(const Mat44& o) {
    const Mat44 src = o; // the original copies o first, then swaps in place
    *this = src;
    transpose();
}

// MA 0x001f6870 Matrix4::Invert
X87 Mat44::invert() {
    Rows a;
    Rows b = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            a[i][j] = m[i][j];

    for (int c = 0; c < 4; ++c) {
        // Partial pivoting: the first row below with a strictly larger |a[r][c]|.
        int best = c;
        for (int r = c + 1; r < 4; ++r) {
            const float candidate = std::abs(a[r][c]); // Math::Abs stored as float (exact)
            if (math::abs(a[best][c]) < candidate)
                best = r;
        }
        swapRows(a, best, c);
        swapRows(b, best, c);

        if (a[c][c] == 0.0f) {
            *this = identity();
            return 0.0;
        }
        X87 inv = 1.0f / static_cast<X87>(a[c][c]);
        for (int k = 0; k < 4; ++k)
            b[c][k] = static_cast<float>(inv * b[c][k]);
        inv = 1.0f / static_cast<X87>(a[c][c]); // computed again, from the same pivot
        for (int k = 0; k < 4; ++k)
            a[c][k] = static_cast<float>(inv * a[c][k]);

        for (int r = 0; r < 4; ++r) {
            if (r == c)
                continue;
            const float f = a[r][c];
            eliminate(b[r], b[c], f);
            eliminate(a[r], a[c], f);
        }
    }
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            m[i][j] = b[i][j];
    return determinant();
}

// MA 0x001f6480 Matrix4::Determinant
X87 Mat44::determinant() const {
    const X87 d0 = Mat33::minorOf(*this, 0, 0).determinant();
    const X87 d1 = Mat33::minorOf(*this, 0, 1).determinant();
    const X87 d2 = Mat33::minorOf(*this, 0, 2).determinant();
    const X87 d3 = Mat33::minorOf(*this, 0, 3).determinant();
    float t = static_cast<float>(d0 * m[0][0]);
    t = static_cast<float>(t - d1 * m[0][1]);
    t = static_cast<float>(d2 * m[0][2] + t);
    return t - d3 * m[0][3];
}

// MA 0x001f65d0 Matrix4::NormalizeRows
void Mat44::normalizeRows() {
    for (int i = 0; i < 3; ++i) {
        Vec3 r = row(i);
        r.normalize();
        setRow(i, r);
    }
}

// MA 0x001f8540 Matrix4::ScaleRows
void Mat44::scaleRows(const Vec3& s) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            m[i][j] = s[i] * m[i][j];
}

// MA 0x001f85a0 Matrix4::ScaleColumns
void Mat44::scaleColumns(const Vec3& s) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            m[i][j] = s[j] * m[i][j];
}

// MA 0x001f7f00 Matrix4::FromYawPitchRoll
Mat44 Mat44::fromYawPitchRoll(float yaw, float pitch, float roll) {
    float sp = 0, cp = 0, sy = 0, cy = 0, sr = 0, cr = 0;
    math::sinCos(pitch, &sp, &cp);
    math::sinCos(yaw, &sy, &cy);
    math::sinCos(roll, &sr, &cr);
    const auto p = [](float a, float b) { return static_cast<X87>(a) * b; };
    Mat44 r;
    r.m[0][0] = static_cast<float>(p(sr, sy) * sp + p(cr, cy));
    r.m[0][1] = cp * sr;
    r.m[0][2] = static_cast<float>(p(sr, sp) * cy - p(sy, cr));
    r.m[0][3] = 0.0f;
    r.m[1][0] = static_cast<float>(p(sy, sp) * cr - p(sr, cy));
    r.m[1][1] = cp * cr;
    r.m[1][2] = static_cast<float>(p(sp, cr) * cy + p(sr, sy));
    r.m[1][3] = 0.0f;
    r.m[2][0] = cp * sy;
    r.m[2][1] = -sp;
    r.m[2][2] = cp * cy;
    r.m[2][3] = 0.0f;
    r.m[3][0] = r.m[3][1] = r.m[3][2] = 0.0f;
    r.m[3][3] = 1.0f;
    return r;
}

// MA 0x001f8040 Matrix4::FromDirectionUp
Mat44 Mat44::fromDirectionUp(const Vec3& dir, const Vec3& up) {
    Vec3 d = dir;
    Vec3 u = up;
    d.normalize();
    u.normalize();
    const float cosine = static_cast<float>(
        (static_cast<X87>(u.z) * d.z + static_cast<X87>(u.y) * d.y) + static_cast<X87>(u.x) * d.x);
    if (math::abs(cosine) >= 0.9999996) {
        // Parallel: up becomes +Y, or +X when up is (nearly) +-Y. The test
        // value is the dot product with (0, 1, 0) as the compiler folded it.
        const float probe =
            static_cast<float>((static_cast<X87>(u.z) + u.x) * 0.0f + static_cast<X87>(u.y));
        u = math::abs(probe) >= 0.9999996 ? Vec3{1.0f, 0.0f, 0.0f} : Vec3{0.0f, 1.0f, 0.0f};
    }
    Vec3 right = u.cross(d);
    right.normalize();
    const Vec3 newUp = d.cross(right);
    Mat44 r;
    r.setRow(0, right);
    r.setRow(1, newUp);
    r.setRow(2, d);
    r.m[0][3] = r.m[1][3] = r.m[2][3] = 0.0f;
    r.m[3][0] = r.m[3][1] = r.m[3][2] = 0.0f;
    r.m[3][3] = 1.0f;
    return r;
}

// MA 0x001f8230 Matrix4::FromAxisAngle
Mat44 Mat44::fromAxisAngle(const Vec3& axis, float angle) {
    Vec3 n = axis;
    n.normalize();
    float s = 0, c = 0;
    math::sinCos(-angle, &s, &c); // the sine of the negated angle: s = -sin(angle)
    const X87 t = 1.0f - static_cast<X87>(c);
    const auto p = [](float a, float b) { return static_cast<X87>(a) * b; };
    Mat44 r;
    r.m[0][0] = static_cast<float>(p(n.x, n.x) * t + c);
    const X87 yx = p(n.y, n.x) * t;
    r.m[0][1] = static_cast<float>(yx - p(n.z, s));
    // Two terms are spilled as floats and reused for m[2][0].
    const float zx = static_cast<float>(p(n.z, n.x) * t);
    const X87 ys = p(n.y, s);
    r.m[0][2] = static_cast<float>(ys + zx);
    r.m[1][0] = static_cast<float>(p(n.z, s) + yx);
    r.m[1][1] = static_cast<float>(p(n.y, n.y) * t + c);
    const X87 zy = p(n.z, n.y) * t;
    r.m[1][2] = static_cast<float>(zy - p(n.x, s));
    r.m[2][0] = static_cast<float>(static_cast<X87>(zx) - static_cast<float>(ys));
    r.m[2][1] = static_cast<float>(p(n.x, s) + zy);
    r.m[2][2] = static_cast<float>(p(n.z, n.z) * t + c);
    r.m[0][3] = r.m[1][3] = r.m[2][3] = 0.0f;
    r.m[3][0] = r.m[3][1] = r.m[3][2] = 0.0f;
    r.m[3][3] = 1.0f;
    return r;
}

// MA 0x001f8340 Matrix4::FromRotationBetween
Mat44 Mat44::fromRotationBetween(const Vec3& from, const Vec3& to) {
    const float cosine = static_cast<float>((static_cast<X87>(from.x) * to.x + static_cast<X87>(from.y) * to.y) +
                                            static_cast<X87>(to.z) * from.z);
    const float offOne = static_cast<float>(math::abs(cosine) - 1.0f);
    if (!(math::abs(offOne) < 1e-05)) {
        const float angle = static_cast<float>(math::acos(cosine));
        Vec3 axis = from.cross(to);
        axis.normalize();
        return fromAxisAngle(axis, angle);
    }
    if (cosine > 0.0f)
        return identity();
    // Opposite: half a turn about the up axis of a frame looking along `from`.
    const Mat44 frame = fromDirectionUp(from, {0.0f, 1.0f, 0.0f});
    return fromAxisAngle(frame.row(1), math::kPiF);
}

// MA 0x001f84a0 Matrix4::ToYawPitchRoll
void Mat44::toYawPitchRoll(float* yaw, float* pitch, float* roll) const {
    const float p = static_cast<float>(math::asin(-m[2][1]));
    *pitch = p;
    const float offPole = static_cast<float>(math::abs(p) - math::kHalfPiF);
    if (math::abs(offPole) < 0.0002f) {
        *roll = static_cast<float>(math::atan2(m[0][2], m[0][0]));
        *yaw = 0.0f;
        return;
    }
    *roll = static_cast<float>(math::atan2(m[0][1], m[1][1]));
    *yaw = static_cast<float>(math::atan2(m[2][0], m[2][2]));
}

// MA 0x001f7db0 Matrix4::RotationX
Mat44 Mat44::rotationX(float a) {
    float s = 0, c = 0;
    math::sinCos(a, &s, &c);
    Mat44 r;
    r.m[1][1] = c;
    r.m[1][2] = s;
    r.m[2][1] = -s;
    r.m[2][2] = c;
    return r;
}

// MA 0x001f7e20 Matrix4::RotationY
Mat44 Mat44::rotationY(float a) {
    float s = 0, c = 0;
    math::sinCos(a, &s, &c);
    Mat44 r;
    r.m[0][0] = c;
    r.m[0][2] = -s;
    r.m[2][0] = s;
    r.m[2][2] = c;
    return r;
}

// MA 0x001f7e90 Matrix4::RotationZ
Mat44 Mat44::rotationZ(float a) {
    float s = 0, c = 0;
    math::sinCos(a, &s, &c);
    Mat44 r;
    r.m[0][0] = c;
    r.m[0][1] = s;
    r.m[1][0] = -s;
    r.m[1][1] = c;
    return r;
}

// OpenMA: D3DXMatrixLookAtLH.
Mat44 Mat44::lookAtLH(const Vec3& eye, const Vec3& at, const Vec3& up) {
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

// OpenMA: D3DXMatrixPerspectiveFovLH.
Mat44 Mat44::perspectiveFovLH(float fovY, float aspect, float zn, float zf) {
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

// MA 0x001fb720 Quaternion::Normalize
void Quat::normalize() {
    const float s = static_cast<float>(
        ((static_cast<X87>(x) * x + static_cast<X87>(y) * y) + static_cast<X87>(z) * z) + static_cast<X87>(w) * w);
    const X87 k = 1.0f / math::sqrtClamped(s);
    x = static_cast<float>(k * x);
    y = static_cast<float>(k * y);
    z = static_cast<float>(k * z);
    w = static_cast<float>(k * w);
}

// MA 0x001fb780 Quaternion::ToAxisAngle
void Quat::toAxisAngle(Vec3* axis, float* angle) {
    normalize();
    const X87 half = math::acos(w);
    *angle = static_cast<float>(half + half);
    const float sinHalf = static_cast<float>(math::sqrtClamped(static_cast<float>(1.0f - static_cast<X87>(w) * w)));
    const float divisor = math::abs(sinHalf) < 0.0002f ? 1.0f : sinHalf;
    const X87 k = 1.0f / static_cast<X87>(divisor);
    axis->x = static_cast<float>(k * x);
    axis->y = static_cast<float>(k * y);
    axis->z = static_cast<float>(k * z);
}

// MA 0x001fb800 Quaternion::ToMatrix
Mat44 Quat::toMatrix() {
    Vec3 axis;
    float angle = 0.0f;
    toAxisAngle(&axis, &angle);
    return Mat44::fromAxisAngle(axis, angle);
}

} // namespace ma
