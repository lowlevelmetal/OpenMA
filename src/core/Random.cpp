#include "core/Random.h"

namespace ma {

namespace {

constexpr std::uint32_t kUpper = 0x80000000u; // MA 0x31a5ec
constexpr std::uint32_t kLower = 0x7fffffffu; // MA 0x31a5f0

} // namespace

// MA 0x001f71c0 MTRandom::MTRandom
MTRandom::MTRandom() {
    m_seedCount = 0;
    seed(kDefaultSeed);
}

MTRandom::MTRandom(std::uint32_t s) : MTRandom() {
    seed(s);
}

// MA 0x001f7150 MTRandom::Seed
void MTRandom::seed(std::uint32_t s) {
    if (s == 0)
        s = kDefaultSeed;
    m_mt[0] = s;
    for (int i = 1; i < kStateSize; ++i)
        m_mt[i] = m_mt[i - 1] * kMultiplier;
    m_index = 0;
    m_calls = 0;
    m_last = 0xffffffffu;
    m_seed = s;
    ++m_seedCount;
}

// MA 0x001f6fa0 MTRandom::Next
std::uint32_t MTRandom::next() {
    if (m_index == kStateSize)
        m_index = 0;
    const int i = m_index;
    if (i < kStateSize - kShift) {
        const std::uint32_t y = (m_mt[i] & kUpper) | (m_mt[i + 1] & kLower);
        m_mt[i] = m_mt[i + kShift] ^ (y >> 1) ^ kMag01[y & 1];
    } else if (i < kStateSize - 1) {
        const std::uint32_t y = (m_mt[i] & kUpper) | (m_mt[i + 1] & kLower);
        m_mt[i] = m_mt[i + kShift - kStateSize] ^ (y >> 1) ^ kMag01[y & 1];
    } else {
        const std::uint32_t y = (m_mt[kStateSize - 1] & kUpper) | (m_mt[0] & kLower);
        m_mt[kStateSize - 1] = m_mt[kShift - 1] ^ (y >> 1) ^ kMag01[y & 1];
    }
    std::uint32_t y = m_mt[m_index++];
    y ^= y >> 11;
    y ^= (y << 7) & 0x9d2c5680u;
    y ^= (y << 15) & 0xefc60000u;
    y ^= y >> 18;
    m_last = y;
    ++m_calls;
    return y;
}

// MA 0x001f70a0 MTRandom::RandMod
std::uint32_t MTRandom::randMod(std::uint32_t n) {
    const std::uint32_t u = next();
    return n != 0 ? u % n : 0u;
}

// MA 0x001f70b0 MTRandom::RandRange
std::int32_t MTRandom::randRange(std::int32_t lo, std::int32_t hi) {
    const std::uint32_t u = next();
    const std::uint32_t span = static_cast<std::uint32_t>(hi) - static_cast<std::uint32_t>(lo);
    const std::uint32_t r = (span != 0 ? u % span : 0u) + static_cast<std::uint32_t>(lo);
    return static_cast<std::int32_t>(r);
}

// MA 0x001f70e0 MTRandom::RandFloat
X87 MTRandom::randFloat(float max) {
    const X87 f = static_cast<X87>(next()) * kUnitScale;
    return f * max;
}

// MA 0x001f7110 MTRandom::RandFloatRange
X87 MTRandom::randFloatRange(float lo, float hi) {
    const X87 f = static_cast<X87>(next()) * kUnitScale;
    return (static_cast<X87>(hi) * f + lo) - f * lo;
}

CrtRand& crtRand() {
    static CrtRand stream;
    return stream;
}

} // namespace ma
