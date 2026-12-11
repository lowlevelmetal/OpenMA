#pragma once

// Small vector and matrix helpers the compiler emitted out of line in the
// renderer's translation unit (MA 0x00037bf0-0x00037d4d, 0x00038180); game
// code all over the executable calls them (the length from 21 functions, the
// sum from three, the rotation from one).

#include "core/Matrix.h"
#include "core/Vector.h"
#include "core/X87.h"

namespace ma::engine {

// MA 0x00037bf0 Vector3::operator+: each component a float sum.
Vec3 vec3Add(const Vec3& a, const Vec3& b);
// MA 0x00037c20 Vector3::Length: Math::SqrtClamped of ((x*x + y*y) + z*z)
// rounded to float (the by-value argument); the root is returned unrounded.
X87 vec3Length(const Vec3& v);
// MA 0x00037cb0 Vector3::RotateX(in, angle, out): Math::SinCos (both
// rounded), then out = (x, c*y - s*z, s*y + c*z); every read of `in` comes
// before the first write, so out may be in.
void vec3RotateX(const Vec3& in, float angle, Vec3& out);
// MA 0x00037d00 Vec3::RotateY(in, angle, out) (the call order: in, then
// the angle, then out): Math::SinCos (both rounded), then out = (s*z + c*x,
// y, c*z - s*x); every read of `in` comes before the first write, so out
// may be in. The AI's aim (unit G11) turns its offsets with it.
void vec3RotateY(const Vec3& in, float angle, Vec3& out);
// MA 0x00038180 Matrix4::SetIdentity (the inline identity constructor).
void setIdentity(Mat44& m);

} // namespace ma::engine
