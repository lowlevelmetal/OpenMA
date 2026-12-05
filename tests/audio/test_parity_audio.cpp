// Parity tests for the audio rules taken from the original executable: the
// game's volume table and rolloff curve (class P), and the DirectSound 3D
// arithmetic of the DSOUND library linked into it (class O, following the
// library's code). docs/parity/audio.md has the records.
#include "TestData.h"
#include "audio/Ds3d.h"
#include "audio/Volume.h"
#include "core/File.h"
#include "core/StringUtil.h"

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <limits>
#include <optional>
#include <vector>

using namespace ma;
using namespace ma::audio;

namespace {

// The retail XBE of the game data folder, read as data: the original
// default.bak when the disc's default.xbe is a media-patched copy.
std::optional<std::vector<std::byte>> retailXbe() {
    const auto* loc = test::gameData();
    if (!loc || loc->isImage)
        return std::nullopt;
    std::filesystem::path xbe;
    std::error_code ec;
    for (const char* name : {"default.bak", "default.xbe"}) {
        for (const auto& e : std::filesystem::directory_iterator(loc->path, ec))
            if (xbe.empty() && str::iequals(str::fromPath(e.path().filename()), name))
                xbe = e.path();
    }
    if (xbe.empty())
        return std::nullopt;
    return file::readBinary(xbe);
}

// `size` bytes at Xbox address `va` of the XBE image (section table walk).
std::optional<std::vector<std::byte>> readVirtual(const std::vector<std::byte>& xbe, std::uint32_t va,
                                                  std::size_t size) {
    if (xbe.size() < 0x178 || std::memcmp(xbe.data(), "XBEH", 4) != 0)
        return std::nullopt;
    const auto base = loadLE<std::uint32_t>(xbe.data() + 0x104);
    const auto count = loadLE<std::uint32_t>(xbe.data() + 0x11C);
    const auto headers = loadLE<std::uint32_t>(xbe.data() + 0x120) - base;
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::size_t h = headers + i * 0x38u;
        if (h + 0x38 > xbe.size())
            return std::nullopt;
        const auto vaddr = loadLE<std::uint32_t>(xbe.data() + h + 4);
        const auto raw = loadLE<std::uint32_t>(xbe.data() + h + 0xC);
        const auto rawSize = loadLE<std::uint32_t>(xbe.data() + h + 0x10);
        if (va >= vaddr && va + size <= static_cast<std::uint64_t>(vaddr) + rawSize) {
            const std::size_t off = raw + (va - vaddr);
            if (off + size > xbe.size())
                return std::nullopt;
            return std::vector<std::byte>(xbe.begin() + static_cast<std::ptrdiff_t>(off),
                                          xbe.begin() + static_cast<std::ptrdiff_t>(off + size));
        }
    }
    return std::nullopt;
}

} // namespace

// MA 0x33db38: the formula's key points.
TEST(ParityAudio, VolumeTableKeyPoints) {
    const auto& t = volumeTable();
    for (int i = 0; i <= 16; ++i)
        EXPECT_EQ(t[static_cast<std::size_t>(i)], -10000) << i; // 1000 * log2(16/16384) = -10000
    EXPECT_EQ(t[17], -9912);
    EXPECT_EQ(t[4096], -2000);
    EXPECT_EQ(t[8192], -1000);
    EXPECT_EQ(t[12288], -415); // 1000 * log2(0.75) = -415.04
    EXPECT_EQ(t[16383], 0);    // -0.088 truncates to 0
    for (std::size_t i = 1; i < t.size(); ++i)
        ASSERT_LE(t[i - 1], t[i]) << i;
}

// MA 0x33570 VolumeToMillibels: index volume >> 2, clamped at both ends.
TEST(ParityAudio, VolumeToMillibels) {
    EXPECT_EQ(volumeToMillibels(0), -10000);
    EXPECT_EQ(volumeToMillibels(-5), -10000);
    EXPECT_EQ(volumeToMillibels(0xffff), 0);
    EXPECT_EQ(volumeToMillibels(0x10000), 0);
    EXPECT_EQ(volumeToMillibels(0x8000), -1000); // the default music master volume
    EXPECT_EQ(volumeToMillibels(0xc000), -415);  // the default SFX master volume
    EXPECT_EQ(volumeToMillibels(0x7fff), -1000); // 0x7fff >> 2 == 0x1fff: -1000.18
    EXPECT_EQ(volumeToMillibels(0x4000), -2000);
}

// The table against the retail executable's data, all 16384 entries.
TEST(ParityAudio, VolumeTableMatchesTheExecutable) {
    MA_REQUIRE_GAME_DATA();
    const auto xbe = retailXbe();
    if (!xbe)
        GTEST_SKIP() << "the retail XBE is read from a folder of the disc's files only (until vfs)";
    const auto bytes = readVirtual(*xbe, 0x33db38, kVolumeTableSize * 2);
    ASSERT_TRUE(bytes);
    const auto& t = volumeTable();
    for (std::size_t i = 0; i < kVolumeTableSize; ++i)
        ASSERT_EQ(t[i], loadLE<std::int16_t>(bytes->data() + 2 * i)) << "entry " << i;
}

// MA 0x33daf8: the game's rolloff curve, against the executable.
TEST(ParityAudio, RolloffCurveMatchesTheExecutable) {
    MA_REQUIRE_GAME_DATA();
    const auto xbe = retailXbe();
    if (!xbe)
        GTEST_SKIP() << "the retail XBE is read from a folder of the disc's files only (until vfs)";
    const auto bytes = readVirtual(*xbe, 0x33daf8, 16 * 4);
    ASSERT_TRUE(bytes);
    for (std::size_t i = 0; i < 16; ++i)
        EXPECT_EQ(ds3d::kGameRolloffCurve[i], loadLE<float>(bytes->data() + 4 * i)) << i;
}

// DSOUND 0x296fc9: millibels to the hardware's 1/64 dB code.
TEST(ParityAudio, AttenuationCode) {
    EXPECT_EQ(attenuationCode(0), 0u);
    EXPECT_EQ(attenuationCode(-1), 0u);    // 64 / 100
    EXPECT_EQ(attenuationCode(-100), 64u); // 1 dB
    EXPECT_EQ(attenuationCode(-600), 384u);
    EXPECT_EQ(attenuationCode(-6398), 4094u);
    EXPECT_EQ(attenuationCode(-6400), 0xfffu);
    EXPECT_EQ(attenuationCode(-10000), 0xfffu);
    EXPECT_EQ(attenuationCode(100), 0xfffu); // a positive level wraps to silence
    EXPECT_FLOAT_EQ(attenuationGain(0), 1.0f);
    EXPECT_NEAR(attenuationGain(1280), 0.1f, 1e-6f); // 20 dB
    EXPECT_EQ(attenuationGain(0xfff), 0.0f);
}

// DSOUND 0x294f04 and 0x294e86.
TEST(ParityAudio, GainAndInverseDistanceToMillibels) {
    EXPECT_EQ(ds3d::gainToMillibels(0.0f), -10000);
    EXPECT_EQ(ds3d::gainToMillibels(-1.0f), -10000);
    EXPECT_EQ(ds3d::gainToMillibels(1.0f), 0);
    EXPECT_EQ(ds3d::gainToMillibels(2.0f), 0);
    EXPECT_EQ(ds3d::gainToMillibels(0.5f), -602);
    EXPECT_EQ(ds3d::gainToMillibels(0.1f), -2000);
    EXPECT_EQ(ds3d::gainToMillibels(1e-6f), -12000); // not clamped
    EXPECT_EQ(ds3d::inverseDistanceMillibels(-1.0f), 0);
    EXPECT_EQ(ds3d::inverseDistanceMillibels(0.0f), 0);
    EXPECT_EQ(ds3d::inverseDistanceMillibels(1.0f), -602);
    EXPECT_EQ(ds3d::inverseDistanceMillibels(9.0f), -2000);
}

// DSOUND 0x295120 with the game's curve between 1 and 17 m: one metre per point.
TEST(ParityAudio, DistanceAttenuationWithTheGameCurve) {
    ds3d::Source s;
    s.minDistance = 1.0f;
    s.maxDistance = 17.0f;
    s.rolloffCurve = ds3d::kGameRolloffCurve;
    const auto at = [&](float d) { return ds3d::distanceAttenuation(d, s, 1.0f); };
    EXPECT_EQ(at(0.5f), 0);
    EXPECT_EQ(at(1.0f), 0);
    EXPECT_EQ(at(1.5f), 0);   // first segment: from 1 to the first point (1)
    EXPECT_EQ(at(2.0f), 0);   // the first point
    EXPECT_EQ(at(2.5f), -27); // halfway to 0.9375: 0.96875
    EXPECT_EQ(at(3.0f), -56); // 0.9375
    EXPECT_EQ(at(13.0f), -1010);
    EXPECT_EQ(at(14.0f), -1453); // 0.1875, where 0.25 belongs
    EXPECT_EQ(at(16.5f), -3010); // 0.03125
    EXPECT_EQ(at(17.0f), -10000);
    EXPECT_EQ(at(1000.0f), -10000); // beyond max: the value at max
    // DSBCAPS_MUTE3DATMAXDISTANCE: silent from max on, unchanged before
    // (shown without a curve, whose last point is silent anyway).
    s.rolloffCurve = {};
    s.maxDistance = 10.0f;
    const std::int32_t before = at(9.5f);
    EXPECT_EQ(at(10.0f), -2000);
    s.muteAtMaxDistance = true;
    EXPECT_EQ(at(9.5f), before);
    EXPECT_EQ(at(10.0f), -10000);
    EXPECT_EQ(at(40.0f), -10000);
}

// DSOUND 0x295120 without a curve: the inverse-distance rule.
TEST(ParityAudio, DistanceAttenuationWithoutCurve) {
    ds3d::Source s;
    s.minDistance = 2.0f;
    s.maxDistance = 100.0f;
    EXPECT_EQ(ds3d::distanceAttenuation(2.0f, s, 1.0f), 0);
    EXPECT_EQ(ds3d::distanceAttenuation(4.0f, s, 1.0f), -602);   // half the gain
    EXPECT_EQ(ds3d::distanceAttenuation(20.0f, s, 1.0f), -2000); // a tenth
    EXPECT_EQ(ds3d::distanceAttenuation(200.0f, s, 1.0f), ds3d::distanceAttenuation(100.0f, s, 1.0f));
    s.rolloffFactor = 2.0f;
    EXPECT_EQ(ds3d::distanceAttenuation(4.0f, s, 1.0f), -954); // 1 / (1 + 2)
    EXPECT_EQ(ds3d::distanceAttenuation(4.0f, s, 0.0f), 0);    // listener rolloff 0
}

// DSOUND 0x295120 at the edges: a zero-width range (max == min) gives the
// curve index _ftol2(NaN), whose low 32 bits are 0; max below min takes the
// last point.
TEST(ParityAudio, DistanceAttenuationDegenerateRanges) {
    ds3d::Source s;
    s.rolloffCurve = ds3d::kGameRolloffCurve;
    s.minDistance = 5.0f;
    s.maxDistance = 5.0f;
    // d clamps to max = min: from-min 0 times an infinite 1/segment is NaN,
    // index 0, and t = inf * 0 = NaN: the gain is NaN and so is CVTTSS2SI.
    EXPECT_EQ(ds3d::distanceAttenuation(6.0f, s, 1.0f), INT32_MIN);
    s.maxDistance = 3.0f; // max below min: from-min -2, segment -1/8: index 16, held at 15
    EXPECT_EQ(ds3d::distanceAttenuation(6.0f, s, 1.0f), -10000);
}

// DSOUND 0x296a42: a component of exactly FLT_MAX gives the distance FLT_MAX
// and leaves the vector unnormalised.
TEST(ParityAudio, Calculate3DFarAway) {
    ds3d::Listener l;
    ds3d::Source s;
    constexpr float kFar = std::numeric_limits<float>::max();
    s.position = {kFar, 3.0f, 0.0f};
    const auto r = ds3d::calculate(l, s);
    EXPECT_EQ(r.distance, kFar);
    EXPECT_EQ(r.direction, (Vec3{kFar, 3.0f, 0.0f}));
    EXPECT_EQ(r.distanceMillibels, ds3d::distanceAttenuation(kFar, s, 1.0f));
    // OpenMA's pan still sees it to the right, without overflowing.
    EXPECT_EQ(r.panMillibels[0], -10000);
    EXPECT_EQ(r.panMillibels[2], -10000);
    EXPECT_EQ(r.panMillibels[1], r.panMillibels[3]);
    EXPECT_GT(r.panMillibels[1], -400);
    // A degenerate listener orientation pans as straight ahead, never NaN.
    l.front = {};
    s.position = {1.0f, 2.0f, 3.0f};
    const auto ahead = ds3d::calculate(l, s);
    EXPECT_EQ(ahead.panMillibels[0], ahead.panMillibels[1]);
    EXPECT_EQ(ahead.panMillibels[2], -10000);
    EXPECT_EQ(ahead.panMillibels[3], -10000);
}

// DSOUND 0x29554c / 0x296ab3: 4096 * log2(1 - x / 343); +4096 at or below
// -343, the sentinel -32767 at or above 343.
TEST(ParityAudio, DopplerPitch) {
    EXPECT_EQ(ds3d::dopplerPitch(0.0), 0);
    EXPECT_EQ(ds3d::dopplerPitch(171.5), -4096);
    EXPECT_EQ(ds3d::dopplerPitch(-171.5), static_cast<int>(std::nearbyint(4096.0 * std::log2(1.5))));
    EXPECT_EQ(ds3d::dopplerPitch(300.0), -12271); // below an octave: 4096 * log2(43 / 343)
    EXPECT_EQ(ds3d::dopplerPitch(343.0), ds3d::kDopplerPitchAtSpeedOfSound);
    EXPECT_EQ(ds3d::dopplerPitch(1000.0), -32767);
    EXPECT_EQ(ds3d::dopplerPitch(-343.0), 4096);
    EXPECT_EQ(ds3d::dopplerPitch(-1000.0), 4096);
    EXPECT_EQ(ds3d::dopplerPitch(std::nan("")), INT32_MIN);
}

// The whole 3D calculation with the game's doppler factor (MA 0x2e030
// SoundMgr::SetDopplerFactor(0.33)).
TEST(ParityAudio, Calculate3D) {
    ds3d::Listener l;
    l.dopplerFactor = 0.33f;
    ds3d::Source s;
    s.position = {0.0f, 0.0f, 10.0f};
    s.velocity = {0.0f, 0.0f, 10.0f}; // moving away at 10 m/s
    s.minDistance = 1.0f;
    s.maxDistance = 17.0f;
    s.rolloffCurve = ds3d::kGameRolloffCurve;
    const auto r = ds3d::calculate(l, s);
    EXPECT_FLOAT_EQ(r.distance, 10.0f);
    EXPECT_EQ(r.direction, (Vec3{0.0f, 0.0f, 1.0f}));
    EXPECT_EQ(r.distanceMillibels, ds3d::distanceAttenuation(10.0f, s, 1.0f));
    const double ratio = static_cast<float>(1.0 - 10.0 * static_cast<double>(0.33f) / 343.0);
    EXPECT_EQ(r.dopplerPitch, static_cast<int>(std::nearbyint(4096.0 * std::log2(ratio))));
    // Straight ahead: front left and right equal, the back silent.
    EXPECT_EQ(r.panMillibels[0], r.panMillibels[1]);
    EXPECT_EQ(r.panMillibels[2], -10000);
    EXPECT_EQ(r.panMillibels[3], -10000);

    // To the right (+X): the right bins only.
    s.position = {5.0f, 0.0f, 0.0f};
    s.velocity = {};
    const auto right = ds3d::calculate(l, s);
    EXPECT_EQ(right.panMillibels[0], -10000);
    EXPECT_EQ(right.panMillibels[2], -10000);
    EXPECT_EQ(right.panMillibels[1], right.panMillibels[3]);
    EXPECT_EQ(right.dopplerPitch, 0);

    // Head-relative: the position is the listener-relative one already.
    l.position = {100.0f, 0.0f, 0.0f};
    s.mode = ds3d::Mode::HeadRelative;
    s.position = {0.0f, 0.0f, 2.0f};
    EXPECT_FLOAT_EQ(ds3d::calculate(l, s).distance, 2.0f);
}
