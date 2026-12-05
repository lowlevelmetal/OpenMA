// Parity checks of core against the retail executable: the constants the
// ported math, random and timer code uses must be the ones the XBE stores at
// the cited addresses. The XBE is read as data only (its section table maps
// an address to a file offset); the test needs OPENMA_GAME_DATA to be a
// folder of the disc's files and skips otherwise.
#include "TestData.h"
#include "core/Random.h"
#include "core/Scalar.h"
#include "core/Timer.h"
#include "core/Vector.h"

#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <vector>

using namespace ma;

namespace {

// The unpatched XBE: default.bak when the folder has one (a media-patched
// default.xbe keeps the original under that name), else default.xbe.
std::vector<std::uint8_t> readXbe() {
    const test::GameDataLocation* data = test::gameData();
    if (!data || data->isImage)
        return {};
    std::filesystem::path p = data->path / "default.bak";
    if (!std::filesystem::exists(p))
        p = data->path / "default.xbe";
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::uint32_t le32(const std::vector<std::uint8_t>& b, std::size_t at) {
    return static_cast<std::uint32_t>(b[at]) | (static_cast<std::uint32_t>(b[at + 1]) << 8) |
           (static_cast<std::uint32_t>(b[at + 2]) << 16) | (static_cast<std::uint32_t>(b[at + 3]) << 24);
}

// The bytes at a virtual address of the XBE image, through its section
// headers (base address at 0x104, section count at 0x11c, headers at 0x120;
// each header: flags, virtual address, virtual size, raw address, raw size).
std::optional<std::vector<std::uint8_t>> at(const std::vector<std::uint8_t>& xbe, std::uint32_t va, std::size_t n) {
    if (xbe.size() < 0x124 || le32(xbe, 0) != 0x48454258u) // "XBEH"
        return std::nullopt;
    const std::uint32_t base = le32(xbe, 0x104);
    const std::uint32_t count = le32(xbe, 0x11c);
    const std::uint32_t headers = le32(xbe, 0x120) - base;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t h = headers + 56u * i;
        if (h + 20 > xbe.size())
            return std::nullopt;
        const std::uint32_t sva = le32(xbe, h + 4);
        const std::uint32_t raw = le32(xbe, h + 12);
        const std::uint32_t rawSize = le32(xbe, h + 16);
        if (va >= sva && va + n <= sva + rawSize && raw + (va - sva) + n <= xbe.size())
            return std::vector<std::uint8_t>(xbe.begin() + raw + (va - sva), xbe.begin() + raw + (va - sva) + n);
    }
    return std::nullopt;
}

std::uint32_t u32(const std::vector<std::uint8_t>& xbe, std::uint32_t va) {
    const auto b = at(xbe, va, 4);
    EXPECT_TRUE(b.has_value()) << std::hex << va;
    return b ? le32(*b, 0) : 0u;
}

float f32(const std::vector<std::uint8_t>& xbe, std::uint32_t va) {
    return std::bit_cast<float>(u32(xbe, va));
}

double f64(const std::vector<std::uint8_t>& xbe, std::uint32_t va) {
    const auto b = at(xbe, va, 8);
    EXPECT_TRUE(b.has_value()) << std::hex << va;
    if (!b)
        return 0.0;
    std::uint64_t v = 0;
    for (int i = 7; i >= 0; --i)
        v = (v << 8) | (*b)[static_cast<std::size_t>(i)];
    return std::bit_cast<double>(v);
}

} // namespace

#define MA_REQUIRE_XBE(xbe)                                                                                   \
    MA_REQUIRE_GAME_DATA();                                                                                  \
    const std::vector<std::uint8_t> xbe = readXbe();                                                         \
    if (xbe.empty())                                                                                         \
        GTEST_SKIP() << "the XBE is read from a folder of the disc's files (a disc image needs the vfs module)"

// MA 0x001f5870-0x001f5dc0 the math module's constants.
TEST(ParityCore, MathConstantsMatchTheXbe) {
    MA_REQUIRE_XBE(xbe);
    EXPECT_EQ(f32(xbe, 0x31a4b8), math::kFastLengthMax);
    EXPECT_EQ(f32(xbe, 0x31a4bc), math::kFastLengthMid);
    EXPECT_EQ(f32(xbe, 0x31a4c0), math::kFastLengthMin);
    EXPECT_EQ(f32(xbe, 0x2eba00), math::kTwoPiF);
    EXPECT_EQ(f32(xbe, 0x2ebc70), math::kHalfPiF);
    EXPECT_EQ(f32(xbe, 0x306af4), math::kDegrees360);
    EXPECT_EQ(f32(xbe, 0x2fd4dc), math::kDegrees180);
    EXPECT_EQ(f32(xbe, 0x31a4c4), math::kDegreesMinus180);
    EXPECT_EQ(f32(xbe, 0x2ea0d0), kNormalizeEpsilon);
    // WrapRadians2Pi pushes 2 pi as an immediate; FromRotationBetween pi.
    EXPECT_EQ(u32(xbe, 0x1f5a35), std::bit_cast<std::uint32_t>(math::kTwoPiF));
    EXPECT_EQ(u32(xbe, 0x1f8404), std::bit_cast<std::uint32_t>(math::kPiF));
    EXPECT_EQ(f32(xbe, 0x31a5b0), math::kFastExpP0);
    EXPECT_EQ(f32(xbe, 0x31a5b4), math::kFastExpP1);
    EXPECT_EQ(f32(xbe, 0x31a5b8), math::kFastExpQ0);
    EXPECT_EQ(f32(xbe, 0x31a5bc), math::kFastExpQ1);
    EXPECT_EQ(f32(xbe, 0x31a5c0), math::kFastExpQ2);
    EXPECT_EQ(f32(xbe, 0x31a5c4), math::kFastExpQ3);
    EXPECT_EQ(f32(xbe, 0x31a5c8), math::kFastExpLog2e);
    EXPECT_EQ(f32(xbe, 0x31a5cc), math::kFastExpLn2Hi);
    EXPECT_EQ(f32(xbe, 0x31a5d0), math::kFastExpLn2Lo);
    EXPECT_EQ(f32(xbe, 0x31a5d4), math::kFastExpMax);
    EXPECT_EQ(f32(xbe, 0x31a5d8), math::kFastExpMin);
    // The parallel threshold of FromDirectionUp, FromRotationBetween's and
    // ToYawPitchRoll's, GetEuler's, as doubles and floats.
    EXPECT_EQ(f64(xbe, 0x31a610), 0.9999996);
    EXPECT_EQ(f64(xbe, 0x31a618), 1e-05);
    EXPECT_EQ(f32(xbe, 0x2eba28), 0.0002f);
    EXPECT_EQ(f64(xbe, 0x31a488), 0.995);
}

// MA 0x001f6fa0-0x001f71c0 MTRandom
TEST(ParityCore, RandomConstantsMatchTheXbe) {
    MA_REQUIRE_XBE(xbe);
    EXPECT_EQ(u32(xbe, 0x31a5e0), static_cast<std::uint32_t>(MTRandom::kStateSize));
    EXPECT_EQ(u32(xbe, 0x31a5e4), static_cast<std::uint32_t>(MTRandom::kShift));
    EXPECT_EQ(u32(xbe, 0x31a5fc), MTRandom::kMag01[0]);
    EXPECT_EQ(u32(xbe, 0x31a600), MTRandom::kMag01[1]);
    EXPECT_EQ(u32(xbe, 0x1f7176), MTRandom::kMultiplier); // imul's immediate in Seed
    EXPECT_EQ(u32(xbe, 0x1f71c1), MTRandom::kDefaultSeed); // the constructor's push
    EXPECT_EQ(f64(xbe, 0x31a608), MTRandom::kUnitScale);
}

// MA 0x0001eff0-0x0001f430 Timer
TEST(ParityCore, TimerConstantsMatchTheXbe) {
    MA_REQUIRE_XBE(xbe);
    EXPECT_EQ(f64(xbe, 0x2e9570), Timer::kHitch);
    EXPECT_EQ(f64(xbe, 0x2e9568), Timer::kMinLastDt);
    EXPECT_EQ(f64(xbe, 0x2e9560), Timer::kHitchFallback);
    EXPECT_EQ(f64(xbe, 0x2e8dc8), Timer::kMsPerSecond);
    EXPECT_EQ(f32(xbe, 0x2e9550), Timer::kDefaultFps);
    EXPECT_EQ(f64(xbe, 0x33d8c8), Timer::kInitialLastDt);
    EXPECT_EQ(f64(xbe, 0x33d8c0), Timer::kInitialTimeScale);
}
