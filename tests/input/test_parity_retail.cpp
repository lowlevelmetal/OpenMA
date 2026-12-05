// The input layer's constants against the retail executable: the bytes at
// the addresses docs/parity/input.md cites must be the values the port
// uses. The XBE is read as data only (its section table maps the cited
// addresses to file offsets); nothing of it is kept. Needs OPENMA_GAME_DATA
// (a folder of the disc's files; images wait for the vfs module).
#include "TestData.h"
#include "core/File.h"
#include "input/Channels.h"
#include "input/Rumble.h"
#include "input/XboxPad.h"

#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::input;

namespace {

class Xbe {
public:
    bool load(const std::filesystem::path& path) {
        auto bytes = file::readBinary(path);
        if (!bytes || bytes->size() < 0x178)
            return false;
        m_bytes = std::move(*bytes);
        if (std::memcmp(m_bytes.data(), "XBEH", 4) != 0)
            return false;
        const std::uint32_t base = u32(0x104);
        const std::uint32_t count = u32(0x11c);
        const std::uint32_t headers = u32(0x120) - base;
        for (std::uint32_t i = 0; i < count; ++i) {
            const std::size_t at = headers + std::size_t{i} * 0x38;
            if (at + 0x18 > m_bytes.size())
                return false;
            m_sections.push_back({u32(at + 4), u32(at + 8), u32(at + 12), u32(at + 16)});
        }
        return !m_sections.empty();
    }

    // The bytes at an Xbox virtual address, if a section holds them.
    std::optional<std::vector<std::byte>> read(std::uint32_t va, std::size_t n) const {
        for (const Section& s : m_sections) {
            if (va < s.va || va + n > s.va + s.rawSize)
                continue;
            const std::size_t at = s.raw + (va - s.va);
            if (at + n > m_bytes.size())
                return std::nullopt;
            return std::vector<std::byte>(m_bytes.begin() + static_cast<std::ptrdiff_t>(at),
                                          m_bytes.begin() + static_cast<std::ptrdiff_t>(at + n));
        }
        return std::nullopt;
    }
    std::optional<float> f32(std::uint32_t va) const {
        const auto b = read(va, 4);
        return b ? std::optional<float>(loadLE<float>(b->data())) : std::nullopt;
    }
    std::optional<double> f64(std::uint32_t va) const {
        const auto b = read(va, 8);
        return b ? std::optional<double>(loadLE<double>(b->data())) : std::nullopt;
    }
    std::optional<std::string> str(std::uint32_t va, std::size_t n) const {
        const auto b = read(va, n);
        if (!b)
            return std::nullopt;
        return std::string(reinterpret_cast<const char*>(b->data()), n);
    }

private:
    struct Section {
        std::uint32_t va, vsize, raw, rawSize;
    };
    std::uint32_t u32(std::size_t at) const { return loadLE<std::uint32_t>(m_bytes.data() + at); }

    std::vector<std::byte> m_bytes;
    std::vector<Section> m_sections;
};

// The unpatched executable: default.bak next to a media-patched default.xbe.
const Xbe* retailXbe() {
    static const std::optional<Xbe> xbe = []() -> std::optional<Xbe> {
        const test::GameDataLocation* data = test::gameData();
        if (!data || data->isImage)
            return std::nullopt;
        for (const char* name : {"default.bak", "default.xbe"}) {
            Xbe x;
            if (x.load(data->path / name))
                return x;
        }
        return std::nullopt;
    }();
    return xbe ? &*xbe : nullptr;
}

#define REQUIRE_XBE()                                                                                        \
    MA_REQUIRE_GAME_DATA();                                                                                  \
    const Xbe* xbe = retailXbe();                                                                            \
    if (!xbe)                                                                                                \
    GTEST_SKIP() << "no readable default.xbe in the game data folder (disc images need the vfs module)"

} // namespace

// MA 0x000276c0 XboxPad::TranslateToChannels and MA 0x00027830
// XboxPad::SetRumble: the threshold, the scales, the dead zone, the motor
// scale and the 0 and 1 the rescale uses.
TEST(ParityRetail, PadDriverConstants) {
    REQUIRE_XBE();
    EXPECT_EQ(xbe->f32(0x33d908), kAnalogThreshold);
    EXPECT_EQ(xbe->f32(0x33d90c), kStickDeadZone);
    EXPECT_EQ(xbe->f32(0x2e97f0), kStickScale);
    EXPECT_EQ(xbe->f32(0x2e97f4), kAnalogScale);
    EXPECT_EQ(xbe->f32(0x2e97f8), kMotorScale);
    EXPECT_EQ(xbe->f32(0x2e83ac), 0.0f);
    EXPECT_EQ(xbe->f32(0x2e8dc0), 1.0f);
    EXPECT_EQ(xbe->f32(0x2e8dc4), -1.0f);
}

// MA 0x0001cf20 Input::Update (the clock to ms), 0x0001cac0
// Input::UpdateStickDirections (the menu threshold), 0x000b8b10
// Input::GetChannelStateDuration (2^32 and 0.001) and 0x000865a0
// MAGoGui::HandleNavigation (the auto-repeat interval).
TEST(ParityRetail, ChannelTableConstants) {
    REQUIRE_XBE();
    EXPECT_EQ(xbe->f64(0x2e8dc8), 1000.0);
    EXPECT_EQ(xbe->f32(0x33d8a8), ChannelTable::kStickDigitise);
    EXPECT_EQ(xbe->f32(0x2e98bc), 4294967296.0f);
    EXPECT_EQ(xbe->f32(0x2e9b94), 0.001f);
    EXPECT_EQ(xbe->f32(0x34ae50), MenuRepeat::kInterval);
}

// MA 0x0001c5f0 FrameClock::Now / 0x0001c560 FrameClock::OpenRecordFile:
// the switches, their fopen modes and the D:\ the path is put on; the
// rumble mixer's 5000 ms clamp (MA 0x0001c7e0 Rumble::Start); the record
// limit of 20 (MA 0x0001cdf0 Input::ReadPlaybackRecords).
TEST(ParityRetail, RecorderAndRumbleConstants) {
    REQUIRE_XBE();
    EXPECT_EQ(xbe->str(0x2e8da4, 4), std::string("D:\\\0", 4));
    EXPECT_EQ(xbe->str(0x2e8da8, 4), std::string("/So\0", 4));
    EXPECT_EQ(xbe->str(0x2e8dac, 3), std::string("wb\0", 3));
    EXPECT_EQ(xbe->str(0x2e8db0, 4), std::string("/Si\0", 4));
    EXPECT_EQ(xbe->str(0x2e8db4, 3), std::string("rb\0", 3));
    EXPECT_EQ(xbe->f64(0x2e8db8), 0.0);
    // Rumble::Start's duration clamp: the 32-bit operand of its compare at
    // 0x1c8a1 and of the store at 0x1c8b3.
    for (const std::uint32_t va : {0x1c8a1u, 0x1c8b3u}) {
        const auto clamp = xbe->read(va, 4);
        ASSERT_TRUE(clamp.has_value());
        EXPECT_EQ(loadLE<std::uint32_t>(clamp->data()), Rumble::kMaxDurationMs) << std::hex << va;
    }
    // The record limit: the 8-bit operands of the compares in the record
    // path (0x1ce11) and the playback loop (0x1cebd, 0x1ceee).
    for (const std::uint32_t va : {0x1ce11u, 0x1cebdu, 0x1ceeeu}) {
        const auto limit = xbe->read(va, 1);
        ASSERT_TRUE(limit.has_value());
        EXPECT_EQ(std::to_integer<int>((*limit)[0]), 20) << std::hex << va;
    }
}
