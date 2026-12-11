// Tests of the ported math library (core/Math.h). Each test names the
// original function whose rule it checks; the parity record is
// docs/parity/core.md.
#include "core/Libm.h"
#include "core/Math.h"
#include "core/Random.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>

using namespace ma;

namespace {

std::uint32_t bitsOf(float f) {
    return std::bit_cast<std::uint32_t>(f);
}

bool nearMat(const Mat44& a, const Mat44& b, float eps) {
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            if (std::abs(a.m[i][j] - b.m[i][j]) > eps)
                return false;
    return true;
}

Mat44 rows(std::initializer_list<float> v) {
    Mat44 m;
    auto it = v.begin();
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            m.m[i][j] = *it++;
    return m;
}

} // namespace

// MA 0x001d0a50 _ftol2: truncation, the low dword of the int64 for callers.
TEST(X87, FtolTruncatesAndKeepsTheLowDword) {
    EXPECT_EQ(ftol(2.9), 2);
    EXPECT_EQ(ftol(-2.9), -2);
    EXPECT_EQ(ftol(-0.5), 0);
    EXPECT_EQ(ftolU32(3e9), 3000000000u);
    EXPECT_EQ(ftol32(3e9), -1294967296);
    EXPECT_EQ(ftol(std::numeric_limits<double>::quiet_NaN()), std::numeric_limits<std::int64_t>::min());
    EXPECT_EQ(ftol(0x1p63), std::numeric_limits<std::int64_t>::min());
    EXPECT_EQ(ftol(-0x1p63), std::numeric_limits<std::int64_t>::min());
    EXPECT_EQ(ftol32(std::numeric_limits<double>::infinity()), 0);
    // 15.625 ms of game time is 15 whole milliseconds.
    EXPECT_EQ(ftolU32(0.015625 * 1000.0), 15u);
}

// mgFX's inline FISTP: round half to even.
TEST(X87, FistpRoundsHalfToEven) {
    EXPECT_EQ(fistpNearest(0.5), 0);
    EXPECT_EQ(fistpNearest(1.5), 2);
    EXPECT_EQ(fistpNearest(2.5), 2);
    EXPECT_EQ(fistpNearest(3.5), 4);
    EXPECT_EQ(fistpNearest(-2.5), -2);
    EXPECT_EQ(fistpNearest(-3.5), -4);
    EXPECT_EQ(fistpNearest(2.4999999), 2);
    EXPECT_EQ(fistpNearest(-2.5000001), -3);
    EXPECT_EQ(fistpNearest32(std::numeric_limits<double>::quiet_NaN()), 0);
    EXPECT_EQ(fistpChop32(-7.9), -7);
    EXPECT_EQ(fistpChop32(3e9), std::numeric_limits<std::int32_t>::min());
}

// MA 0x001f5870 Math::Abs, 0x001f5880 Math::FMod
// MA 0x0004c6d0 Vector3::NearlyEqual: each difference rounded to float, at
// or below the tolerance; NaN fails.
TEST(MathVector, NearlyEqualIsInclusiveAndFailsOnNaN) {
    const Vec3 one{1.0f, 1.0f, 1.0f};
    EXPECT_TRUE(one.nearlyEqual(one, 0.0f));
    EXPECT_TRUE((Vec3{1.0001f, 0.9999f, 1.0f}).nearlyEqual(one, 0.0002f));
    EXPECT_FALSE((Vec3{1.0f, 1.0f, 1.0003f}).nearlyEqual(one, 0.0002f));
    // 0.5 + 0.25 is exactly 0.25 away: at the tolerance counts.
    EXPECT_TRUE((Vec3{0.75f, 0.0f, 0.0f}).nearlyEqual({0.5f, 0.0f, 0.0f}, 0.25f));
    EXPECT_FALSE((Vec3{std::numeric_limits<float>::quiet_NaN(), 1.0f, 1.0f}).nearlyEqual(one, 1.0f));
}

TEST(MathScalar, AbsAndFMod) {
    EXPECT_EQ(math::abs(-3.5f), 3.5);
    EXPECT_FALSE(std::signbit(math::abs(-0.0f)));
    EXPECT_EQ(math::fmod(7.5f, 2.0f), 1.5);
    EXPECT_EQ(math::fmod(-7.5f, 2.0f), -1.5);
    EXPECT_EQ(math::fmod(7.5f, -2.0f), 1.5); // the sign of a
    EXPECT_EQ(math::fmod(5.0f, 0.0f), 0.0);  // +0.0 as the divisor: 0
    EXPECT_TRUE(std::isnan(math::fmod(5.0f, -0.0f)));
    // The remainder is exact: 0.1f mod 0.03f has no rounding.
    EXPECT_EQ(math::fmod(0.1f, 0.03f), std::fmod(static_cast<double>(0.1f), static_cast<double>(0.03f)));
}

// MA 0x001f5900 Math::FastLength3
TEST(MathScalar, FastLength3SortsAndWeighs) {
    // |x|,|y|,|z| = 3, 4, 12: ((3 * 0.2987f) + (4 * 0.3893f)) + 12 * 0.9398f.
    EXPECT_EQ(math::fastLength3(3.0f, -4.0f, 12.0f), 0x1.b76388fp+3);
    EXPECT_EQ(math::fastLength3(12.0f, 3.0f, -4.0f), 0x1.b76388fp+3);
    EXPECT_EQ(math::fastLength3(-4.0f, 12.0f, 3.0f), 0x1.b76388fp+3);
    EXPECT_EQ(math::fastLength3(1.0f, 1.0f, 1.0f), 0x1.a0b7808p+0);
    EXPECT_EQ(math::fastLength3(0.0f, 0.0f, 0.0f), 0.0);
}

// MA 0x001f59c0 / 0x001f59f0 / 0x001f5a30 the angle wraps
TEST(MathScalar, Wraps) {
    EXPECT_EQ(math::wrapDegrees360(370.0f), 10.0);
    EXPECT_EQ(math::wrapDegrees360(-10.0f), 350.0);
    EXPECT_EQ(math::wrapDegrees360(360.0f), 0.0);
    EXPECT_EQ(math::wrapDegrees180(190.0f), -170.0);
    EXPECT_EQ(math::wrapDegrees180(-190.0f), 170.0);
    EXPECT_EQ(math::wrapDegrees180(180.0f), 180.0);
    EXPECT_EQ(math::wrapDegrees180(-180.0f), -180.0);
    EXPECT_EQ(math::wrapDegrees180(540.0f), 180.0);
    EXPECT_EQ(math::wrapDegrees180(-540.0f), -180.0);
    EXPECT_EQ(math::wrapRadians2Pi(-1.0f), static_cast<double>(math::kTwoPiF) - 1.0);
    EXPECT_EQ(math::wrapRadians2Pi(1.0f), 1.0);
}

// MA 0x001f5a60 Math::Sin, 0x001f5a70 Math::Cos, 0x001f5a80 Math::SinCos,
// 0x001f5aa0 Math::Tan, 0x001f5ab0 Math::Atan2
TEST(MathScalar, Trigonometry) {
    float s = 0, c = 0;
    math::sinCos(0.5f, &s, &c);
    EXPECT_EQ(bitsOf(s), 0x3ef57744u); // sin(0.5) rounded to float
    EXPECT_EQ(bitsOf(c), 0x3f60a940u);
    EXPECT_EQ(math::sin(0.5f), libm::sin(0.5));
    EXPECT_EQ(math::cos(0.0f), 1.0);
    EXPECT_EQ(math::tan(0.0f), 0.0);
    // Outside the x87's reduction range the operand comes back.
    EXPECT_EQ(math::sin(0x1p63f), 0x1p63);
    EXPECT_EQ(math::cos(-0x1p70f), -0x1p70);
    EXPECT_TRUE(std::isnan(math::sin(std::numeric_limits<float>::infinity())));
    math::sinCos(0x1p64f, &s, &c);
    EXPECT_EQ(c, 0x1p64f);
    EXPECT_TRUE(std::isnan(s));
    // Atan2(y, x).
    EXPECT_NEAR(math::atan2(1.0f, 0.0f), std::numbers::pi / 2, 1e-15);
    EXPECT_NEAR(math::atan2(0.0f, -1.0f), std::numbers::pi, 1e-15);
    EXPECT_NEAR(math::atan2(-1.0f, -1.0f), -3.0 * std::numbers::pi / 4, 1e-15);
}

// MA 0x001f5ac0 Math::Asin, 0x001f5af0 Math::Acos
TEST(MathScalar, AsinAcosThroughAtan) {
    EXPECT_NEAR(math::asin(1.0f), std::numbers::pi / 2, 1e-15);
    EXPECT_NEAR(math::asin(-1.0f), -std::numbers::pi / 2, 1e-15);
    EXPECT_EQ(math::asin(0.0f), 0.0);
    EXPECT_TRUE(std::signbit(math::asin(-0.0f)));
    EXPECT_TRUE(std::isnan(math::asin(1.5f)));
    EXPECT_NEAR(math::asin(0.5f), std::numbers::pi / 6, 1e-15);
    EXPECT_NEAR(math::acos(0.0f), std::numbers::pi / 2, 1e-15);
    EXPECT_NEAR(math::acos(-0.0f), std::numbers::pi / 2, 1e-15);
    EXPECT_NEAR(math::acos(-1.0f), std::numbers::pi, 1e-15);
    EXPECT_EQ(math::acos(1.0f), 0.0);
    EXPECT_NEAR(math::acos(-0.5f), 2.0 * std::numbers::pi / 3, 1e-15);
}

// MA 0x001f5b20 Math::Exp2, 0x001f5b90 Math::Pow
TEST(MathScalar, Exp2AndPow) {
    EXPECT_EQ(math::exp2(3.0f), 8.0);
    EXPECT_EQ(math::exp2(-2.0f), 0.25);
    EXPECT_EQ(math::exp2(0.0f), 1.0);
    EXPECT_NEAR(math::exp2(-2.5f), 0.17677669529663687, 1e-15);
    EXPECT_NEAR(math::exp2(10.5f), 1448.1546878700492, 1e-12);
    EXPECT_EQ(math::pow(2.0f, 10.0f), 1024.0);
    EXPECT_EQ(math::pow(4.0f, 0.5f), 2.0);
    EXPECT_NEAR(math::pow(10.0f, 2.0f), 100.0, 1e-4);
    EXPECT_EQ(math::pow(0.0f, 2.0f), 0.0);
}

// MA 0x001f5bc0 Math::Log2OfPowerOfTwo, 0x001f5bf0 Math::PopCount32
TEST(MathScalar, IntegerHelpers) {
    EXPECT_EQ(math::log2OfPowerOfTwo(0), 0);
    EXPECT_EQ(math::log2OfPowerOfTwo(1), 0);
    EXPECT_EQ(math::log2OfPowerOfTwo(2), 1);
    EXPECT_EQ(math::log2OfPowerOfTwo(1024), 10);
    EXPECT_EQ(math::log2OfPowerOfTwo(0x80000000u), 31);
    EXPECT_EQ(math::log2OfPowerOfTwo(6), 0);
    EXPECT_EQ(math::popCount32(0), 0);
    EXPECT_EQ(math::popCount32(0xffffffffu), 32);
    EXPECT_EQ(math::popCount32(0x80000001u), 2);
}

// MA 0x001f5c80 Math::SqrtClamped, 0x001f5db0 Math::Sqrt
TEST(MathScalar, SquareRoots) {
    EXPECT_EQ(math::sqrtClamped(-4.0f), 0.0);
    EXPECT_EQ(math::sqrtClamped(16.0f), 4.0);
    EXPECT_TRUE(std::signbit(math::sqrtClamped(-0.0f)));
    EXPECT_TRUE(std::isnan(math::sqrtClamped(std::numeric_limits<float>::quiet_NaN())));
    EXPECT_TRUE(std::isnan(math::sqrt(-4.0f)));
    EXPECT_EQ(math::sqrt(2.0f), std::sqrt(2.0)); // 53-bit, not rounded to float
}

// MA 0x001f5ca0 Math::FastExpSSE
TEST(MathScalar, FastExpSSE) {
    EXPECT_EQ(math::fastExpSSE(0.0f), 1.0f);
    EXPECT_EQ(math::fastExpSSE(-88.0f), 0.0f);  // 2^-127 has no float exponent: the scale is 0
    EXPECT_EQ(math::fastExpSSE(-1000.0f), 0.0f); // clamped to -88
    EXPECT_NEAR(math::fastExpSSE(1.0f), 2.7182818f, 2e-6f);
    EXPECT_NEAR(math::fastExpSSE(-2.0f), 0.13533528f, 1e-6f);
    EXPECT_NEAR(math::fastExpSSE(10.0f) / 22026.465f, 1.0f, 1e-6f);
    // A NaN loses against MAXSS: it becomes -88.
    EXPECT_EQ(math::fastExpSSE(std::numeric_limits<float>::quiet_NaN()), 0.0f);
}

// MA 0x00037c50 Vector3::Normalize, 0x001f7480 Vector3::NormalizeCopy,
// 0x001f6ed0 Vec3::SetNormalized
TEST(MathVector, Normalize) {
    Vec3 v{3.0f, 4.0f, 0.0f};
    EXPECT_EQ(v.normalize(), 5.0);
    EXPECT_EQ(v, Vec3(0.6f, 0.8f, 0.0f));
    // At or below 1e-6 the vector becomes zero, keeping the signs of 0 * x.
    Vec3 tiny{-1e-7f, 1e-7f, 0.0f};
    tiny.normalize();
    EXPECT_EQ(tiny, Vec3());
    EXPECT_TRUE(std::signbit(tiny.x));
    EXPECT_FALSE(std::signbit(tiny.y));
    Vec3 w{0.0f, 0.0f, -2.0f};
    EXPECT_EQ(w.normalizeUnclamped(), 2.0);
    EXPECT_EQ(w, Vec3(0.0f, 0.0f, -1.0f));
    Vec3 out;
    EXPECT_EQ(out.setNormalized({0.0f, 10.0f, 0.0f}), 10.0);
    EXPECT_EQ(out, Vec3(0.0f, 1.0f, 0.0f));
    Vec3 self{2.0f, 0.0f, 0.0f};
    self.setNormalized(self);
    EXPECT_EQ(self, Vec3(1.0f, 0.0f, 0.0f));
    EXPECT_EQ(Vec3().normalized(), Vec3());
}

TEST(MathVector, DotAndCross) {
    EXPECT_EQ(Vec3(1, 2, 3).dot({4, 5, 6}), 32.0f);
    EXPECT_EQ(Vec3(1, 0, 0).cross({0, 1, 0}), Vec3(0, 0, 1));
    EXPECT_EQ(Vec3(0, 1, 0).cross({0, 0, 1}), Vec3(1, 0, 0));
    EXPECT_EQ(Vec3(2, 3, 4).cross({5, 6, 7}), Vec3(-3, 6, -3));
}

// MA 0x001f5dd0 Matrix4::Multiply, 0x001f6830 operator*, 0x001f6460 operator*=
TEST(MathMatrix, MultiplyMatchesTheProduct) {
    const Mat44 a = rows({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16});
    const Mat44 b = rows({2, 0, 1, 0, 0, 1, 0, 3, 1, 0, 2, 0, 0, 4, 0, 1});
    Mat44 expect;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            float s = 0;
            for (int k = 0; k < 4; ++k)
                s += a.m[i][k] * b.m[k][j];
            expect.m[i][j] = s; // small integers: exact in any order
        }
    EXPECT_EQ(a * b, expect);
    Mat44 c = a;
    c *= b;
    EXPECT_EQ(c, expect);
    Mat44 out = b;
    Mat44::multiply(a, out, out); // out aliasing b
    EXPECT_EQ(out, expect);
    EXPECT_EQ(Mat44::identity() * a, a);
    // Row vectors: translation then scaling moves (0,0,0) to (3,0,0).
    const Mat44 m = Mat44::translation({1, 0, 0}) * Mat44::scaling({3, 3, 3});
    EXPECT_EQ(m.transformPoint({0, 0, 0}), Vec3(3, 0, 0));
}

// MA 0x001f65f0 Matrix4::TransformPoint, 0x001f6670, 0x001f66d0,
// 0x001f6770 Vec3::RotateByMatrix3, 0x001f67d0 Matrix4::TransformVector
TEST(MathMatrix, Transforms) {
    const Mat44 m = rows({0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 10, 20, 30, 1});
    EXPECT_EQ(m.transformPoint({1, 2, 3}), Vec3(8, 21, 33));
    Vec3 p{1, 2, 3};
    m.transformPointInPlace(p);
    EXPECT_EQ(p, Vec3(8, 21, 33));
    Vec3 v{1, 2, 3};
    m.rotateInPlace(v);
    EXPECT_EQ(v, Vec3(-2, 1, 3));
    Vec3 out;
    m.transformVector({1, 2, 3}, out);
    EXPECT_EQ(out, Vec3(-2, 1, 3));
    // In place, the y and z of TransformVector read the new x.
    Vec3 alias{1, 2, 3};
    m.transformVector(alias, alias);
    EXPECT_EQ(alias, Vec3(-2, -2, 3));
    EXPECT_EQ(m.transform({1, 2, 3, 1}), Vec4(8, 21, 33, 1));
    EXPECT_EQ(m.transform({1, 2, 3, 0}), Vec4(-2, 1, 3, 0));
}

// MA 0x001f6870 Matrix4::Invert, 0x001f6480 Matrix4::Determinant,
// 0x001fb830 Matrix3::FromMinor, 0x001fb8c0 Matrix3::Determinant
TEST(MathMatrix, InvertAndDeterminant) {
    Mat44 s = Mat44::scaling({2, 4, 8});
    EXPECT_EQ(s.determinant(), 64.0);
    EXPECT_EQ(s.invert(), 1.0 / 64.0); // the inverse's determinant
    EXPECT_EQ(s, Mat44::scaling({0.5f, 0.25f, 0.125f}));

    // Partial pivoting takes the translation row as a pivot, so even the
    // inverse of a translation picks up rounding (as in the original).
    Mat44 t = Mat44::translation({1, -2, 3});
    t.invert();
    EXPECT_TRUE(nearMat(t, Mat44::translation({-1, 2, -3}), 1e-6f));

    const Mat44 r = rows({2, -1, 0, 0, -1, 2, -1, 0, 0, -1, 2, 0, 0, 0, 0, 1});
    EXPECT_EQ(r.determinant(), 4.0);
    Mat44 inv = r;
    EXPECT_NEAR(inv.invert(), 0.25, 1e-7);
    EXPECT_TRUE(nearMat(r * inv, Mat44::identity(), 1e-6f));

    // Pivoting: a zero on the diagonal is swapped away.
    const Mat44 p = rows({0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 5, 6, 7, 1});
    Mat44 pinv = p;
    pinv.invert();
    EXPECT_TRUE(nearMat(p * pinv, Mat44::identity(), 1e-6f));

    // A singular matrix becomes the identity and the result is 0.
    Mat44 sing = rows({1, 2, 3, 4, 2, 4, 6, 8, 0, 0, 1, 0, 0, 0, 0, 1});
    EXPECT_EQ(sing.invert(), 0.0);
    EXPECT_EQ(sing, Mat44::identity());

    const Mat33 minor = Mat33::minorOf(rows({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}), 0, 1);
    EXPECT_EQ(minor.m[0][0], 5.0f);
    EXPECT_EQ(minor.m[0][1], 7.0f);
    EXPECT_EQ(minor.m[2][2], 16.0f);
    EXPECT_EQ(minor.determinant(), 0.0);
}

// MA 0x001f6520 Transpose, 0x001f6570 SetTranspose, 0x001f65d0 NormalizeRows,
// 0x001f8540 ScaleRows, 0x001f85a0 ScaleColumns
TEST(MathMatrix, RowAndColumnHelpers) {
    Mat44 m = rows({1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16});
    Mat44 t;
    t.setTranspose(m);
    EXPECT_EQ(t.m[0][3], 13.0f);
    t.transpose();
    EXPECT_EQ(t, m);
    Mat44 sr = Mat44::identity();
    sr.scaleRows({2, 3, 4});
    EXPECT_EQ(sr, Mat44::scaling({2, 3, 4}));
    Mat44 sc = rows({1, 1, 1, 9, 1, 1, 1, 9, 1, 1, 1, 9, 9, 9, 9, 9});
    sc.scaleColumns({2, 3, 4});
    EXPECT_EQ(sc.row(1), Vec3(2, 3, 4));
    EXPECT_EQ(sc.m[1][3], 9.0f);
    Mat44 n = Mat44::scaling({2, 3, 4});
    n.normalizeRows();
    EXPECT_EQ(n, Mat44::identity());
}

// MA 0x001f7db0 / 0x001f7e20 / 0x001f7e90 RotationX/Y/Z, 0x001f7f00
// Matrix4::FromYawPitchRoll (D3DXMatrixRotationYawPitchRoll)
TEST(MathMatrix, EulerFollowsD3DX) {
    // D3DXMatrixRotationY: +Z (forward) turns towards +X for a positive angle.
    const Vec4 z = Mat44::rotationY(kHalfPi).transform({0, 0, 1, 0});
    EXPECT_NEAR(z.x, 1.0f, 1e-6f);
    EXPECT_NEAR(z.z, 0.0f, 1e-6f);
    const Vec4 y = Mat44::rotationX(kHalfPi).transform({0, 1, 0, 0});
    EXPECT_NEAR(y.z, 1.0f, 1e-6f);
    const Vec4 x = Mat44::rotationZ(kHalfPi).transform({1, 0, 0, 0});
    EXPECT_NEAR(x.y, 1.0f, 1e-6f);

    // Yaw alone is RotationY, pitch alone RotationX, roll alone RotationZ.
    EXPECT_EQ(Mat44::fromYawPitchRoll(0.7f, 0.0f, 0.0f), Mat44::rotationY(0.7f));
    EXPECT_EQ(Mat44::fromYawPitchRoll(0.0f, 0.7f, 0.0f), Mat44::rotationX(0.7f));
    EXPECT_EQ(Mat44::fromYawPitchRoll(0.0f, 0.0f, 0.7f), Mat44::rotationZ(0.7f));
    // Roll, then pitch, then yaw.
    const Mat44 ypr = Mat44::fromYawPitchRoll(0.3f, -0.4f, 0.2f);
    EXPECT_TRUE(nearMat(ypr, Mat44::rotationZ(0.2f) * Mat44::rotationX(-0.4f) * Mat44::rotationY(0.3f), 1e-6f));
    // Positive pitch looks down: the forward row's y is -sin(pitch).
    const Mat44 down = Mat44::fromYawPitchRoll(0.0f, 0.5f, 0.0f);
    float s = 0, c = 0;
    math::sinCos(0.5f, &s, &c);
    EXPECT_EQ(down.row(2), Vec3(0.0f, -s, c));
}

// MA 0x001f84a0 Matrix4::ToYawPitchRoll
TEST(MathMatrix, ToYawPitchRoll) {
    float yaw = 0, pitch = 0, roll = 0;
    Mat44::fromYawPitchRoll(0.3f, -0.4f, 0.2f).toYawPitchRoll(&yaw, &pitch, &roll);
    EXPECT_NEAR(yaw, 0.3f, 1e-6f);
    EXPECT_NEAR(pitch, -0.4f, 1e-6f);
    EXPECT_NEAR(roll, 0.2f, 1e-6f);
    // Looking straight down: yaw is 0 and the roll takes the whole turn.
    Mat44::fromYawPitchRoll(0.3f, kHalfPi, 0.2f).toYawPitchRoll(&yaw, &pitch, &roll);
    EXPECT_EQ(yaw, 0.0f);
    EXPECT_NEAR(pitch, kHalfPi, 1e-3f);
}

// MA 0x001f8230 Matrix4::FromAxisAngle (D3DXMatrixRotationAxis)
TEST(MathMatrix, AxisAngle) {
    EXPECT_TRUE(nearMat(Mat44::fromAxisAngle({0, 2, 0}, 0.9f), Mat44::rotationY(0.9f), 1e-7f));
    EXPECT_TRUE(nearMat(Mat44::fromAxisAngle({1, 0, 0}, -0.4f), Mat44::rotationX(-0.4f), 1e-7f));
    EXPECT_TRUE(nearMat(Mat44::fromAxisAngle({0, 0, -1}, 0.4f), Mat44::rotationZ(-0.4f), 1e-7f));
    // A rotation about (1,1,1) by 120 degrees permutes the axes.
    const Mat44 m = Mat44::fromAxisAngle({1, 1, 1}, 2.0943952f);
    Vec3 out;
    m.transformVector({1, 0, 0}, out);
    EXPECT_NEAR(out.y, 1.0f, 1e-6f);
    EXPECT_NEAR(out.x, 0.0f, 1e-6f);
}

// MA 0x001f8040 Matrix4::FromDirectionUp, 0x001f8340 Matrix4::FromRotationBetween
TEST(MathMatrix, DirectionFrames) {
    EXPECT_EQ(Mat44::fromDirectionUp({0, 0, 5}, {0, 1, 0}), Mat44::identity());
    // Looking along +Y with up +Y: the up vector falls back to +X.
    const Mat44 m = Mat44::fromDirectionUp({0, 1, 0}, {0, 1, 0});
    EXPECT_EQ(m.row(0), Vec3(0, 0, 1));
    EXPECT_EQ(m.row(1), Vec3(1, 0, 0));
    EXPECT_EQ(m.row(2), Vec3(0, 1, 0));
    // Looking along +X with up +X: the up vector falls back to +Y.
    const Mat44 n = Mat44::fromDirectionUp({1, 0, 0}, {1, 0, 0});
    EXPECT_EQ(n.row(1), Vec3(0, 1, 0));

    Vec3 out;
    Mat44::fromRotationBetween({1, 0, 0}, {0, 1, 0}).transformVector({1, 0, 0}, out);
    EXPECT_NEAR(out.x, 0.0f, 1e-6f);
    EXPECT_NEAR(out.y, 1.0f, 1e-6f);
    EXPECT_EQ(Mat44::fromRotationBetween({0, 1, 0}, {0, 1, 0}), Mat44::identity());
    Mat44::fromRotationBetween({0, 0, 1}, {0, 0, -1}).transformVector({0, 0, 1}, out);
    EXPECT_NEAR(out.z, -1.0f, 1e-6f);
}

// MA 0x001fb720 Quaternion::Normalize, 0x001fb780 ToAxisAngle, 0x001fb800 ToMatrix
TEST(MathMatrix, Quaternion) {
    const float h = 0.35f;
    Quat q{0.0f, 2.0f * libm::sin(h), 0.0f, 2.0f * libm::cos(h)}; // not unit
    Vec3 axis;
    float angle = 0;
    Quat copy = q;
    copy.toAxisAngle(&axis, &angle);
    EXPECT_NEAR(angle, 0.7f, 1e-6f);
    EXPECT_NEAR(axis.y, 1.0f, 1e-6f);
    EXPECT_TRUE(nearMat(q.toMatrix(), Mat44::rotationY(0.7f), 1e-6f));
    EXPECT_NEAR(q.w, libm::cos(h), 1e-7f); // normalized in place
    // No rotation: the axis divisor falls back to 1.
    Quat id;
    id.toAxisAngle(&axis, &angle);
    EXPECT_EQ(angle, 0.0f);
    EXPECT_EQ(axis, Vec3());
}

// MA 0x001f5560-0x001f57d0 Transform
TEST(MathTransform, FormsAndLazyMatrix) {
    Transform t;
    t.setIdentityEuler();
    EXPECT_EQ(t.flags(), 0x203u);
    EXPECT_EQ(t.matrix(), Mat44::identity());
    EXPECT_EQ(t.flags(), 0x202u);

    t.setEuler(0.3f, -0.4f, 0.2f);
    EXPECT_EQ(t.flags(), 0x201u);
    EXPECT_EQ(t.matrix(), Mat44::fromYawPitchRoll(0.3f, -0.4f, 0.2f));
    float yaw = 0, pitch = 0, roll = 0;
    t.getEuler(&yaw, &pitch, &roll);
    EXPECT_EQ(yaw, 0.3f); // the stored angles, not recomputed
    EXPECT_EQ(pitch, -0.4f);
    EXPECT_EQ(roll, 0.2f);

    t.setAxisAngle({0, 1, 0}, 0.9f);
    EXPECT_EQ(t.matrix(), Mat44::fromAxisAngle({0, 1, 0}, 0.9f));

    t.setDirectionUp({0, 0, 3}, {0, 1, 0});
    EXPECT_EQ(t.matrix(), Mat44::identity());

    const Mat44 m = Mat44::rotationY(0.5f);
    t.setMatrix(m);
    EXPECT_EQ(t.flags(), 0x100u);
    Vec3 dir, up;
    t.getDirectionUp(&dir, &up);
    EXPECT_EQ(dir, m.row(2));
    EXPECT_EQ(up, m.row(1));
    EXPECT_EQ(t.flags(), 0x400u); // the matrix's rows became the parameters
    t.getEuler(&yaw, &pitch, &roll);
    EXPECT_NEAR(yaw, 0.5f, 1e-6f);

    t.setQuaternion({0.0f, 0.0f, 0.0f, 3.0f});
    EXPECT_EQ(t.matrix(), Mat44::identity());
}

// MA 0x001f74e0 / 0x001f7560 / 0x001f8600 / 0x001f75f0 the oriented box
TEST(MathGeometry, ObbSetAndTransform) {
    Obb b;
    b.setFromAxes({1, 2, 3}, {2, 0, 0}, {0, 3, 0}, {0, 0, 4});
    EXPECT_EQ(b.extent, Vec3(2, 3, 4));
    EXPECT_EQ(b.axis[2], Vec3(0, 0, 1));
    Obb moved;
    Obb::transform(b, Mat44::scaling({2, 2, 2}) * Mat44::translation({10, 0, 0}), moved);
    EXPECT_EQ(moved.center, Vec3(12, 4, 6));
    EXPECT_EQ(moved.extent, Vec3(4, 6, 8));
    EXPECT_EQ(moved.axis[0], Vec3(1, 0, 0));
    Obb a;
    a.setAxisAligned({0, 0, 0}, 1, 2, 3);
    EXPECT_EQ(a.axis[1], Vec3(0, 1, 0));
    EXPECT_EQ(a.extent, Vec3(1, 2, 3));
}

// MA 0x001f71e0 the boxes' corner points
TEST(MathGeometry, ObbCornersInTheOriginalsOrder) {
    Obb b;
    b.setAxisAligned({10, 20, 30}, 1, 2, 3);
    Vec3 c[8];
    b.corners(c);
    // (A+B)-C, (A+B)+C, (A-B)+C, (A-B)-C, (-A+B)-C, (-A+B)+C, (-A-B)+C, (-A-B)-C
    EXPECT_EQ(c[0], Vec3(11, 22, 27));
    EXPECT_EQ(c[1], Vec3(11, 22, 33));
    EXPECT_EQ(c[2], Vec3(11, 18, 33));
    EXPECT_EQ(c[3], Vec3(11, 18, 27));
    EXPECT_EQ(c[4], Vec3(9, 22, 27));
    EXPECT_EQ(c[5], Vec3(9, 22, 33));
    EXPECT_EQ(c[6], Vec3(9, 18, 33));
    EXPECT_EQ(c[7], Vec3(9, 18, 27));

    // The z of A + B is spilled as a float while B's and C's z stay
    // unrounded: here that gives 3.7742403, where rounding every product
    // would give 3.7742405.
    b.set({0, 0, 0}, {0, 0, 0.88490057f}, {0, 0, 0.47979715f}, {0, 0, 0.84465f}, 7.9724164f, 6.266727f,
          7.4436913f);
    b.corners(c);
    EXPECT_EQ(c[0].z, 3.7742403f);
}

// MA 0x001f76c0 OBB::Intersects
TEST(MathGeometry, ObbSeparatingAxes) {
    Obb a;
    a.setAxisAligned({0, 0, 0}, 1, 1, 1);
    Obb b;
    b.setAxisAligned({2.5f, 0, 0}, 1, 1, 1);
    EXPECT_FALSE(a.intersects(b));
    b.setAxisAligned({2.0f, 0, 0}, 1, 1, 1); // touching counts
    EXPECT_TRUE(a.intersects(b));
    EXPECT_TRUE(b.intersects(a));
    b.setAxisAligned({0.5f, 0.5f, -0.5f}, 0.1f, 0.1f, 0.1f);
    EXPECT_TRUE(a.intersects(b));

    // b turned 45 degrees about Y reaches sqrt(2) along X.
    const float k = 0.70710677f;
    b.set({2.3f, 0, 0}, {k, 0, -k}, {0, 1, 0}, {k, 0, k}, 1, 1, 1);
    EXPECT_TRUE(a.intersects(b));
    b.center = {2.5f, 0, 0};
    EXPECT_FALSE(a.intersects(b));
}

// MA 0x001f76c0 OBB::Intersects against a plain double-precision
// separating-axis test, on random boxes away from the touching cases.
TEST(MathGeometry, ObbMatchesReferenceSat) {
    MTRandom rng(1234);
    const auto uniform = [&](float lo, float hi) { return static_cast<float>(rng.randFloatRange(lo, hi)); };
    const auto dot = [](const Vec3& a, const Vec3& b) {
        return static_cast<double>(a.x) * b.x + static_cast<double>(a.y) * b.y + static_cast<double>(a.z) * b.z;
    };
    const auto cross = [](const Vec3& a, const Vec3& b) {
        return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    };
    int separatedByEdge = 0, overlapping = 0, separated = 0;
    for (int n = 0; n < 4000; ++n) {
        Obb box[2];
        for (Obb& b : box) {
            const Mat44 r = Mat44::fromYawPitchRoll(uniform(-3.2f, 3.2f), uniform(-1.6f, 1.6f), uniform(-3.2f, 3.2f));
            b.set({uniform(-2, 2), uniform(-2, 2), uniform(-2, 2)}, r.row(0), r.row(1), r.row(2), uniform(0.1f, 1.5f),
                  uniform(0.1f, 1.5f), uniform(0.1f, 1.5f));
        }
        const Vec3 t = box[1].center - box[0].center;
        const float ea[3] = {box[0].extent.x, box[0].extent.y, box[0].extent.z};
        const float eb[3] = {box[1].extent.x, box[1].extent.y, box[1].extent.z};
        bool sep = false, faceSep = false, ambiguous = false;
        const auto test = [&](const Vec3& l, bool face) {
            if (dot(l, l) < 1e-6)
                return;
            double r = 0;
            for (int i = 0; i < 3; ++i)
                r += ea[i] * std::abs(dot(box[0].axis[i], l)) + eb[i] * std::abs(dot(box[1].axis[i], l));
            const double d = std::abs(dot(t, l));
            if (std::abs(d - r) < 1e-3)
                ambiguous = true;
            if (d > r) {
                sep = true;
                faceSep = faceSep || face;
            }
        };
        for (int i = 0; i < 3; ++i) {
            test(box[0].axis[i], true);
            test(box[1].axis[i], true);
        }
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                test(cross(box[0].axis[i], box[1].axis[j]), false);
        if (ambiguous)
            continue;
        EXPECT_EQ(box[0].intersects(box[1]), !sep) << "case " << n;
        EXPECT_EQ(box[1].intersects(box[0]), !sep) << "case " << n;
        separated += sep ? 1 : 0;
        overlapping += sep ? 0 : 1;
        separatedByEdge += (sep && !faceSep) ? 1 : 0;
    }
    EXPECT_GT(separated, 100);
    EXPECT_GT(overlapping, 100);
    EXPECT_GT(separatedByEdge, 5); // the edge axes are exercised
}

// MA 0x001f7d20 Ray::Set, 0x001f7d50 Ray::PointAt, 0x001f6f40 Plane::Set
TEST(MathGeometry, RayAndPlane) {
    Ray r;
    r.set({1, 2, 3}, {0, 0, 2});
    EXPECT_EQ(r.dir, Vec3(0, 0, 1));
    EXPECT_EQ(r.pointAt(4.0f), Vec3(1, 2, 7));
    Plane p;
    p.set({5, 2, 0}, {0, 3, 0});
    EXPECT_EQ(p.normal, Vec3(0, 1, 0));
    EXPECT_EQ(p.d, -2.0f);
}

// MA 0x001f9bb0 Math::PointSegmentDistSq, 0x001f9cc0 Math::PointSegmentDist
TEST(MathGeometry, PointSegmentDistance) {
    float t = -1;
    EXPECT_EQ(pointSegmentDistSq({0, 1, 0}, {-1, 0, 0}, {1, 0, 0}, &t), 1.0);
    EXPECT_EQ(t, 0.5f);
    EXPECT_EQ(pointSegmentDistSq({-3, 0, 0}, {-1, 0, 0}, {1, 0, 0}, &t), 4.0);
    EXPECT_EQ(t, 0.0f);
    EXPECT_EQ(pointSegmentDistSq({5, 2, 0}, {-1, 0, 0}, {1, 0, 0}, &t), 20.0);
    EXPECT_EQ(t, 1.0f);
    EXPECT_EQ(pointSegmentDist({0, 3, 4}, {0, 0, 0}, {0, 0, 0}), 5.0); // a point segment
    EXPECT_EQ(pointSegmentDist({1, 4, 0}, {1, 0, -2}, {1, 0, 2}), 4.0);
    // A NaN projection passes the t > 0 test and then the "before b" test
    // too (both branch only on ordered compares): t is NaN, not 1.
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_TRUE(std::isnan(pointSegmentDistSq({nan, 0, 0}, {0, 0, 0}, {1, 0, 0}, &t)));
    EXPECT_TRUE(std::isnan(t));
    // An infinite segment against an offset that zeroes a product: inf * 0
    // makes the projection NaN, so the result is NaN rather than b's distance.
    const float inf = std::numeric_limits<float>::infinity();
    EXPECT_TRUE(std::isnan(pointSegmentDistSq({0, 1, 0}, {0, 0, 0}, {inf, 0, 0}, &t)));
    EXPECT_TRUE(std::isnan(t));
}
