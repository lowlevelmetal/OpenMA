// Tests of the engine's random number generators (core/Random.h).
#include "core/Random.h"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <vector>

using namespace ma;

namespace {

// Matsumoto and Nishimura's 1998 mt19937int.c as published: sgenrand's
// multiplier 69069 and the 624-word block refill, written out independently
// of the port (which regenerates one word per call).
class ReferenceMt {
public:
    explicit ReferenceMt(std::uint32_t seed) {
        m_mt[0] = seed;
        for (int i = 1; i < 624; ++i)
            m_mt[i] = 69069u * m_mt[i - 1];
    }
    std::uint32_t next() {
        static constexpr std::uint32_t mag01[2] = {0u, 0x9908b0dfu};
        if (m_index >= 624) {
            int kk = 0;
            for (; kk < 624 - 397; ++kk) {
                const std::uint32_t y = (m_mt[kk] & 0x80000000u) | (m_mt[kk + 1] & 0x7fffffffu);
                m_mt[kk] = m_mt[kk + 397] ^ (y >> 1) ^ mag01[y & 1];
            }
            for (; kk < 623; ++kk) {
                const std::uint32_t y = (m_mt[kk] & 0x80000000u) | (m_mt[kk + 1] & 0x7fffffffu);
                m_mt[kk] = m_mt[kk + 397 - 624] ^ (y >> 1) ^ mag01[y & 1];
            }
            const std::uint32_t y = (m_mt[623] & 0x80000000u) | (m_mt[0] & 0x7fffffffu);
            m_mt[623] = m_mt[396] ^ (y >> 1) ^ mag01[y & 1];
            m_index = 0;
        }
        std::uint32_t y = m_mt[m_index++];
        y ^= y >> 11;
        y ^= (y << 7) & 0x9d2c5680u;
        y ^= (y << 15) & 0xefc60000u;
        y ^= y >> 18;
        return y;
    }

private:
    std::array<std::uint32_t, 624> m_mt{};
    int m_index = 624;
};

} // namespace

// MA 0x001f71c0 MTRandom::MTRandom, 0x001f7150 MTRandom::Seed,
// 0x001f6fa0 MTRandom::Next: the published output of mt19937int.c for the
// default seed 4357.
TEST(MTRandom, DefaultSeedGivesTheReferenceSequence) {
    MTRandom rng;
    const std::uint32_t expect[10] = {3510405877u, 4290933890u, 2191955339u, 564929546u, 152112058u,
                                      4262624192u, 2687398418u, 268830360u,  1763988213u, 578848526u};
    for (std::uint32_t e : expect)
        EXPECT_EQ(rng.next(), e);
    EXPECT_EQ(rng.calls(), 10u);
    EXPECT_EQ(rng.seedCount(), 1u);
    EXPECT_EQ(rng.lastOutput(), 578848526u);
    EXPECT_EQ(rng.seedValue(), 4357u);
}

TEST(MTRandom, MatchesTheBlockReferenceAcrossRefills) {
    for (std::uint32_t seed : {4357u, 1u, 0x12345678u, 0xffffffffu}) {
        MTRandom rng(seed);
        ReferenceMt ref(seed);
        for (int i = 0; i < 3000; ++i)
            ASSERT_EQ(rng.next(), ref.next()) << "seed " << seed << " output " << i;
    }
    // Spot values past the first refill (seed 4357).
    MTRandom rng;
    std::vector<std::uint32_t> out;
    for (int i = 0; i < 2000; ++i)
        out.push_back(rng.next());
    EXPECT_EQ(out[623], 730882493u);
    EXPECT_EQ(out[624], 2222118351u);
    EXPECT_EQ(out[1999], 842677508u);
}

TEST(MTRandom, SeedZeroMeansTheDefault) {
    MTRandom a;
    a.seed(0);
    MTRandom b;
    EXPECT_EQ(a.next(), b.next());
    EXPECT_EQ(a.seedValue(), 4357u);
    EXPECT_EQ(a.seedCount(), 2u);
    a.seed(99);
    EXPECT_EQ(a.index(), 0);
    EXPECT_EQ(a.calls(), 0u);
    EXPECT_EQ(a.lastOutput(), 0xffffffffu);
}

// MA 0x001f70a0 RandMod, 0x001f70b0 RandRange, 0x001f70e0 RandFloat,
// 0x001f7110 RandFloatRange
TEST(MTRandom, Helpers) {
    MTRandom a, b;
    EXPECT_EQ(a.randMod(1000), b.next() % 1000u); // 3510405877 % 1000 = 877
    EXPECT_EQ(a.randRange(-5, 5), static_cast<std::int32_t>(b.next() % 10u) - 5);
    EXPECT_EQ(a.randRange(10, 20), static_cast<std::int32_t>(b.next() % 10u + 10u));
    // u * (1 / (2^32 - 1)) * max, unrounded.
    const double k = 1.0 / 4294967295.0;
    const std::uint32_t u = b.next();
    EXPECT_EQ(a.randFloat(2.0f), static_cast<double>(u) * k * 2.0);
    // (hi * f + lo) - f * lo.
    const std::uint32_t v = b.next();
    const double f = static_cast<double>(v) * k;
    EXPECT_EQ(a.randFloatRange(-1.0f, 3.0f), (3.0 * f + -1.0) - f * -1.0);
    for (int i = 0; i < 1000; ++i) {
        const double x = a.randFloatRange(-2.0f, 5.0f);
        EXPECT_GE(x, -2.0);
        EXPECT_LE(x, 5.0);
    }
    MTRandom c;
    EXPECT_EQ(c.randMod(0), 0u); // OpenMA: a fault in the original
    EXPECT_EQ(c.randRange(7, 7), 7);
}

// MA 0x001d2934 rand: the Microsoft C runtime's LCG, seed 1.
TEST(CrtRand, MsvcSequence) {
    CrtRand r;
    const int expect[10] = {41, 18467, 6334, 26500, 19169, 15724, 11478, 29358, 26962, 24464};
    for (int e : expect)
        EXPECT_EQ(r.next(), e);
    CrtRand s;
    s.seed(1);
    EXPECT_EQ(s.next(), 41);
    // One shared stream: two consumers interleave on the same sequence.
    CrtRand shared;
    const int first = shared.next();
    const int second = shared.next();
    EXPECT_EQ(first, 41);
    EXPECT_EQ(second, 18467);
}
