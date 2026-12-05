// Unit E02: the XAPI MulDiv the sound volumes go through
// (docs/parity/E02-sound.md). Reference values are worked by hand from the
// rule MA 0x001f4570 MulDiv implements.
#include "engine/sound/MulDiv.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

using ma::engine::mulDiv;

namespace {

constexpr std::int32_t kMin = std::numeric_limits<std::int32_t>::min();
constexpr std::int32_t kMax = std::numeric_limits<std::int32_t>::max();

// MA 0x001f4570 MulDiv: half the denominator is added before dividing, so
// halves round away from zero, whatever the signs.
TEST(SoundMulDiv, RoundsHalvesAwayFromZero) {
    EXPECT_EQ(mulDiv(1, 1, 2), 1);
    EXPECT_EQ(mulDiv(3, 1, 2), 2);
    EXPECT_EQ(mulDiv(-1, 1, 2), -1);
    EXPECT_EQ(mulDiv(-3, 1, 2), -2);
    EXPECT_EQ(mulDiv(1, 1, 3), 0);
    EXPECT_EQ(mulDiv(7, 3, -2), -11);
    EXPECT_EQ(mulDiv(-7, -3, 2), 11);
    EXPECT_EQ(mulDiv(-7, 3, -2), 11);
    EXPECT_EQ(mulDiv(-7, -3, -2), -11);
}

// The volume products the sound code forms: event volume x master / 0xffff.
TEST(SoundMulDiv, VolumeProducts) {
    EXPECT_EQ(mulDiv(0xffff, 0xc000, 0xffff), 0xc000);
    EXPECT_EQ(mulDiv(0x8000, 0x8000, 0xffff), 16384); // (2^30 + 32767) / 65535 = 16384.5... -> 16384
    EXPECT_EQ(mulDiv(32767, 0x8000, 0xffff), 16384);
    EXPECT_EQ(mulDiv(0, 0xffff, 0xffff), 0);
    // A bank entry's duration: size * 8000 / (bits * channels * rate).
    EXPECT_EQ(mulDiv(36 * 100, 8000, 4 * 1 * 22050), 327); // 28800000 / 88200 = 326.53 -> 327
}

// -1 for a zero denominator and for a quotient that does not fit.
TEST(SoundMulDiv, FailsWithMinusOne) {
    EXPECT_EQ(mulDiv(5, 1, 0), -1);
    EXPECT_EQ(mulDiv(0, 0, 0), -1);
    EXPECT_EQ(mulDiv(0x10000, 0x10000, 1), -1);  // the high dword reaches the divisor
    EXPECT_EQ(mulDiv(kMax, 2, 1), -1);           // a positive result with the top bit set
    EXPECT_EQ(mulDiv(kMax, 2, -1), -1);          // a negative one past INT32_MIN
    EXPECT_EQ(mulDiv(kMax, 1, 1), kMax);
}

// INT32_MIN: its magnitude is 2^31. A quotient of 2^31 fails with either
// sign: negated it is 0x80000000, and the library's JG after the NEG takes it
// (NEG of 0x80000000 sets SF and OF alike), so INT32_MIN is never a result.
// As a denominator its half is the negated pattern shifted arithmetically
// (0xc0000000), as the library computes it.
TEST(SoundMulDiv, Int32MinOperands) {
    EXPECT_EQ(mulDiv(kMin, 1, 1), -1);          // -2^31 refused
    EXPECT_EQ(mulDiv(-0x40000000, 2, 1), -1);   // -2^31 refused
    EXPECT_EQ(mulDiv(-0x40000000, 2, 2), -0x40000000);
    EXPECT_EQ(mulDiv(-kMax, 1, 1), -kMax);      // the most negative result
    EXPECT_EQ(mulDiv(kMin, -1, 1), -1);         // +2^31 does not fit
    EXPECT_EQ(mulDiv(0x40000000, 2, kMin), -2); // (2^31 + 0xc0000000) / 2^31 = 2, negated
}

} // namespace
