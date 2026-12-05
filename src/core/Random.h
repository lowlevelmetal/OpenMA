#pragma once

// The engine's random number generators (local/re/maps/boot.md section 10,
// numerics.md section 8).
//
//   * MTRandom: the Mersenne Twister MT19937 with the original 1998 sgenrand
//     seeding (Matsumoto and Nishimura's mt19937int.c), MA 0x001f6fa0-
//     0x001f71c0. Instances in the original: two statics seeded 4357 at boot
//     (0x3679c8, 0x5254c8), the game RNG singleton 0x384980 reseeded from
//     GetTickCount(), one inside the 0x387c2c manager, and CD1Net's seeded
//     from the session's "rseed".
//   * CrtRand: the Microsoft C runtime's rand(), MA 0x001d2934, one stream
//     shared by the AI, the sound events and the mgFX particles on the main
//     thread (seed 1, never reseeded: the image has no srand).

#include "core/X87.h"

#include <cstdint>

namespace ma {

class MTRandom {
public:
    static constexpr int kStateSize = 624;            // MA 0x31a5e0
    static constexpr int kShift = 397;                // MA 0x31a5e4
    static constexpr std::uint32_t kDefaultSeed = 4357; // 0x1105
    static constexpr std::uint32_t kMultiplier = 69069; // sgenrand's, 0x10dcd
    static constexpr std::uint32_t kMag01[2] = {0u, 0x9908b0dfu}; // MA 0x31a5fc
    // The float helpers' scale, 1 / (2^32 - 1) as a double (MA 0x31a608): an
    // output of 0xffffffff gives exactly 1.0, so the ranges are closed.
    static constexpr double kUnitScale = 1.0 / 4294967295.0;

    // MA 0x001f71c0 MTRandom::MTRandom: the seed counter cleared, then
    // seed(4357).
    MTRandom();
    // OpenMA: constructed and seeded with `s` (seed(s) after the default).
    explicit MTRandom(std::uint32_t s);

    // MA 0x001f7150 MTRandom::Seed: s == 0 means 4357; mt[0] = s and
    // mt[i] = mt[i-1] * 69069 (mod 2^32); the index restarts at 0, the last
    // output becomes 0xffffffff and the seed counter goes up by one.
    void seed(std::uint32_t s);

    // MA 0x001f6fa0 MTRandom::Next (and MTRandom::RandRaw 0x001f70d0): the
    // next tempered word. The original regenerates one state word per call
    // instead of the reference code's 624 at a time; the sequence is the same.
    std::uint32_t next();

    // MA 0x001f70a0 MTRandom::RandMod: next() % n (unsigned). OpenMA: n == 0,
    // a division fault in the original that the game never reaches, gives 0.
    std::uint32_t randMod(std::uint32_t n);
    // MA 0x001f70b0 MTRandom::RandRange: next() % (hi - lo) + lo, the
    // remainder taken unsigned. OpenMA: hi == lo gives lo (a fault in the
    // original).
    std::int32_t randRange(std::int32_t lo, std::int32_t hi);
    // MA 0x001f70e0 MTRandom::RandFloat: (u * kUnitScale) * max with
    // u = next() as unsigned, unrounded (ST0): [0, max].
    X87 randFloat(float max);
    // MA 0x001f7110 MTRandom::RandFloatRange: f = u * kUnitScale, then
    // (hi * f + lo) - f * lo, unrounded: [lo, hi].
    X87 randFloatRange(float lo, float hi);

    // The counters the original keeps (+0x9c0 .. +0x9d0).
    int index() const { return m_index; }
    std::uint32_t calls() const { return m_calls; }
    std::uint32_t seedCount() const { return m_seedCount; }
    std::uint32_t lastOutput() const { return m_last; }
    std::uint32_t seedValue() const { return m_seed; }

private:
    std::uint32_t m_mt[kStateSize] = {};
    int m_index = 0;               // +0x9c0
    std::uint32_t m_calls = 0;     // +0x9c4
    std::uint32_t m_seedCount = 0; // +0x9c8
    std::uint32_t m_last = 0;      // +0x9cc
    std::uint32_t m_seed = 0;      // +0x9d0
};

// MA 0x001d2934 rand (the C runtime, statically linked): the per-thread
// holdrand starts at 1; each call does s = s * 214013 + 2531011 and returns
// (s >> 16) & 0x7fff. A replaced library whose algorithm the game's
// randomness depends on, so it is reproduced exactly.
class CrtRand {
public:
    int next() {
        m_state = m_state * 214013u + 2531011u;
        return static_cast<int>((m_state >> 16) & 0x7fffu);
    }
    // OpenMA: srand(s), which the original never calls.
    void seed(std::uint32_t s) { m_state = s; }
    std::uint32_t state() const { return m_state; }

private:
    std::uint32_t m_state = 1;
};

// The process's one rand() stream: the main thread's holdrand, which every
// caller of MA 0x001d2934 shares in call order (MoeAIState::SelectBestSubState
// 0x0021be20, MAGame::PickRandomPlayer 0x000c7db0, EventInstance::StartChildren
// 0x00183750 and the mgFX emitters 0x0020f920, 0x0020ff80, 0x00212530,
// 0x002127a0, 0x002128e0). The AI's choices therefore depend on how many
// particles were emitted before them, as in the original.
CrtRand& crtRand();

} // namespace ma
