// The game's GetTickCount (World::tickCount, MA 0x00016876): the steady
// clock's milliseconds when live; while an input recording plays back (the
// original's /Si), the recording's frame clock in milliseconds, so that what
// the game draws from it (the game RNG's seed, MA 0x00120660 GameRandom::
// GameRandom; a damaged building's flicker) repeats at every run of the
// recording instead of following the machine's uptime.
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "input/InputLayer.h"
#include "input/VirtualPad.h"

#include <gtest/gtest.h>

#include <bit>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <vector>

using namespace ma;
using namespace ma::game;

namespace {

// A recording's frame entry as the recorder writes it: the clock's eight
// bytes with the low dword raised to at least 20.
void appendClock(std::vector<std::byte>& out, double seconds) {
    std::uint64_t bits = std::bit_cast<std::uint64_t>(seconds);
    if (static_cast<std::uint32_t>(bits) < 20u)
        bits = (bits & 0xffffffff00000000ull) | 20u;
    for (int i = 0; i < 8; ++i)
        out.push_back(static_cast<std::byte>((bits >> (8 * i)) & 0xffu));
}

std::uint32_t steadyMs() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

class WorldClock : public ::testing::Test {
protected:
    void SetUp() override {
        m_layer.pad().setSource(&m_none);
        World::setInputLayer(&m_layer);
        GameRandom::setSeedOverride(std::nullopt);
    }
    void TearDown() override { World::setInputLayer(nullptr); }

    input::PortStates m_none{};
    input::InputLayer m_layer;
};

} // namespace

TEST_F(WorldClock, TickCountIsTheSteadyClockWhenLive) {
    const std::uint32_t before = steadyMs();
    const std::uint32_t now = World::tickCount();
    const std::uint32_t after = steadyMs();
    EXPECT_GE(now, before);
    EXPECT_LE(now, after);
    World::setInputLayer(nullptr); // no input layer: live too
    EXPECT_GE(World::tickCount(), before);
}

TEST_F(WorldClock, TickCountFollowsAPlayback) {
    std::vector<std::byte> stream;
    appendClock(stream, 12.5);
    appendClock(stream, 12.5 + 1001.0 / 30000.0);
    appendClock(stream, 12.5 + 2.0 * 1001.0 / 30000.0);
    m_layer.recorder().startPlayback(stream);
    // FrameClock::Now's first reading takes the first frame's clock.
    EXPECT_EQ(static_cast<std::uint32_t>(m_layer.frameClock(5000.0) * 1000.0), 12500u);
    EXPECT_EQ(World::tickCount(), 12500u);
    if (std::getenv("OPENMA_DEBUG_SEED") == nullptr) {
        EXPECT_EQ(GameRandom::constructionSeed(), 12500u); // Seed(GetTickCount())
    }
    // Each Input::Update ends on the next frame's clock.
    m_layer.update(true);
    EXPECT_EQ(World::tickCount(), 12533u);
    m_layer.update(true);
    EXPECT_EQ(World::tickCount(), 12566u);
}
