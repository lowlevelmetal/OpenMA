// MA 0x00037d00 Vec3::RotateY: the turn about +Y with Math::SinCos's float
// sine and cosine, each component's two products summed unrounded.

#include "core/Scalar.h"
#include "core/Vector.h"

#include <gtest/gtest.h>

namespace ma {
namespace {

TEST(RotateY, QuarterTurnsAndTheRoundingOfEachComponent) {
    const Vec3 v{1.0f, 2.0f, 3.0f};
    const Vec3 zero = rotateY(v, 0.0f);
    EXPECT_EQ(zero, v);

    // The reference: the same sums at 53 bits from the float sine and cosine.
    const float angle = 0.7f;
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(angle, &s, &c);
    const Vec3 r = rotateY(v, angle);
    EXPECT_EQ(r.x, static_cast<float>(static_cast<double>(s) * 3.0 + static_cast<double>(c) * 1.0));
    EXPECT_EQ(r.y, 2.0f);
    EXPECT_EQ(r.z, static_cast<float>(static_cast<double>(c) * 3.0 - static_cast<double>(s) * 1.0));

    // A quarter turn takes +Z to +X (the heading convention: x = sin, z = cos).
    const Vec3 q = rotateY({0.0f, 0.0f, 1.0f}, math::kHalfPiF);
    EXPECT_NEAR(q.x, 1.0f, 1e-6f);
    EXPECT_NEAR(q.z, 0.0f, 1e-6f);
}

} // namespace
} // namespace ma
