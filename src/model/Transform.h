#pragma once

// granny_transform and the Granny runtime's small vector, quaternion and 3x3
// matrix helpers, ported operation by operation (see model/X87.h for how
// the x87 arithmetic is reproduced).
//
// Matrices are 3x3, row-major, and act on column vectors (v' = M v), which
// is Granny's convention; the game transposes when it builds its row-vector
// matrices (MA 0x52340 GetBoneTransformMatrix).

#include <array>
#include <cstdint>
#include <span>

namespace ma::model {

using Vec3 = std::array<float, 3>;
using Quat = std::array<float, 4>; // x, y, z, w
using Mat3 = std::array<float, 9>; // row-major

// Transform flags: which parts are not the identity.
inline constexpr std::uint32_t kHasPosition = 1;
inline constexpr std::uint32_t kHasOrientation = 2;
inline constexpr std::uint32_t kHasScaleShear = 4;

// granny_transform (68 bytes in the file: flags, position, orientation,
// scale/shear).
struct Transform {
    std::uint32_t flags = 0;
    Vec3 position{0.0f, 0.0f, 0.0f};
    Quat orientation{0.0f, 0.0f, 0.0f, 1.0f};
    Mat3 scaleShear{1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f};

    friend bool operator==(const Transform&, const Transform&) = default;
};

// MA 0x77de0 (GrannyQuaternionToMatrix3x3, thunk 0x71c60): the rotation
// matrix of a unit quaternion.
Mat3 quaternionToMatrix3x3(const Quat& q);

// MA 0x77f60 (with 0x77eb0 for a trace that is not positive): the
// quaternion of a rotation matrix.
Quat matrix3x3ToQuaternion(const Mat3& m);

// MA 0x77c00: a * b.
Mat3 multiply3x3(const Mat3& a, const Mat3& b);

// MA 0x77af0: the inverse of m into `out`; `out` is left as it was when the
// determinant is exactly 0, and false is returned.
bool invert3x3(Mat3& out, const Mat3& m);

// MA 0x734a0: m *= s.
void scaleMatrix3x3(Mat3& m, float s);

// MA 0x766c0: q /= |q| (no check for zero).
void normalizeQuaternion(std::span<float, 4> q);

// MA 0x780c0: walks `count` quaternions (4 floats each) and negates each one
// whose dot product with the one before is negative, so neighbours share a
// hemisphere. The one before the first is taken as zero, so the first is
// never negated.
void ensureQuaternionContinuity(int count, std::span<float> quaternions);

// MA 0x78190: v = linear v + affine.
void transformVectorAffine(const Vec3& affine, const Mat3& linear, std::span<float, 3> v);

// MA 0x78200: q = the rotation of (linear * R(q) * inverseLinear), keeping |q|.
void transformQuaternion(const Mat3& linear, const Mat3& inverseLinear, std::span<float, 4> q);

// MA 0x782d0: m = linear * m * inverseLinear.
void transformScaleShear(const Mat3& linear, const Mat3& inverseLinear, std::span<float, 9> m);

// MA 0x78300: the position, orientation and scale/shear of a local transform.
void transformLocal(const Vec3& affine, const Mat3& linear, const Mat3& inverseLinear,
                    std::span<float, 3> position, std::span<float, 4> orientation,
                    std::span<float, 9> scaleShear);

// MA 0x78340: a row-major 4x4 matrix with the translation in row 3 (a bone's
// inverse world transform): its translation as a point and its upper 3x3 (as
// the column-vector matrix it is the transpose of) as a scale/shear.
void transformInverseWorld(const Vec3& affine, const Mat3& linear, const Mat3& inverseLinear,
                           std::span<float, 16> m);

} // namespace ma::model
