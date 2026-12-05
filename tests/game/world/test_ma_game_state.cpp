// MAGameState, the per-frame work budget (MA 0x00182030 .. 0x00181fe0;
// local/re/maps/gameobj.md 6.3), the difficulty table (MA 0x00181b00
// MADifficulty::GetScale), GlobalSettings (MA 0x000cbdd0 .. 0x000cbfb0) and
// the game RNG (MA 0x00120660).
#include "WorldTestSupport.h"
#include "core/Random.h"
#include "engine/core/GameTimer.h"
#include "game/entity/MACorporal.h"
#include "game/world/GameRandom.h"
#include "game/world/GlobalSettings.h"
#include "game/world/MAGameState.h"

#include <array>
#include <bit>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;

namespace {

class GameStateTest : public WorldTest {
protected:
    void TearDown() override {
        delete MAGameState::instance();
        WorldTest::TearDown();
    }
};

} // namespace

// The constructor: the singleton, a 500 camera radius, the RNG seeded 4357,
// the counters zero and the AI on.
TEST_F(GameStateTest, ConstructorDefaults) {
    MAGameState& s = MAGameState::get();
    EXPECT_EQ(MAGameState::instance(), &s);
    EXPECT_EQ(s.cameraRadius(), 500.0f);
    EXPECT_EQ(s.unknown9f0(), 10000.0f);
    MTRandom reference;
    EXPECT_EQ(s.random().next(), reference.next());
    EXPECT_TRUE(MAGameState::aiEnabled());
    delete &s;
    EXPECT_EQ(MAGameState::instance(), nullptr);
}

// The difficulty table: 1 everywhere but rows 0, 1, 2 and 4; difficulty 4 is
// the profile's (1 until G03 lands); out of range gives 1.
TEST_F(GameStateTest, DifficultyTable) {
    MAGameState::get();
    EXPECT_EQ(MADifficulty::getScale(0, 0), 0.75);
    EXPECT_EQ(MADifficulty::getScale(0, 1), 1.0);
    EXPECT_EQ(MADifficulty::getScale(0, 2), 1.25);
    EXPECT_EQ(MADifficulty::getScale(0, 3), 1.5);
    EXPECT_EQ(MADifficulty::getScale(1, 0), 1.5);
    EXPECT_EQ(MADifficulty::getScale(1, 3), 0.5);
    EXPECT_EQ(MADifficulty::getScale(2, 2), 1.25);
    EXPECT_EQ(MADifficulty::getScale(4, 0), 2.0);
    EXPECT_EQ(MADifficulty::getScale(4, 3), 0.5);
    EXPECT_EQ(MADifficulty::getScale(6, 3), 1.0);
    EXPECT_EQ(MADifficulty::getScale(7, 0), 1.0);
    EXPECT_EQ(MADifficulty::getScale(0, -1), 1.0);
}

// RescheduleAI: next = RandMod(5) * interval * 0.1f + (float)(gameTime +
// interval), rounded to float once.
TEST_F(GameStateTest, RescheduleAIDrawsFromItsOwnStream) {
    MAGameState& s = MAGameState::get();
    engine::gameTimer().reset(12.5);
    float interval = 0.4f;
    float next = 0.0f;
    AIScheduleView brain{nullptr, &interval, &next, 0};
    MTRandom reference;
    const std::uint32_t u = reference.randMod(5);
    s.rescheduleAI(brain);
    const float base = static_cast<float>(12.5 + static_cast<double>(interval));
    const float expected = static_cast<float>(
        static_cast<double>(u) * static_cast<double>(interval) * static_cast<double>(0.1f) + base);
    EXPECT_EQ(next, expected);
    engine::gameTimer().reset(0.0);
}

// ShouldUpdateAI: mode 0 always updates (rescheduled and counted); with the
// AI off nothing updates.
TEST_F(GameStateTest, ShouldUpdateAIModes) {
    MAGameState& s = MAGameState::get();
    s.beginFrame();
    float interval = 0.5f;
    float next = 0.0f;
    AIScheduleView brain{nullptr, &interval, &next, 0};
    EXPECT_TRUE(s.shouldUpdateAI(brain));
    EXPECT_EQ(s.aiUpdates(), 1);
    EXPECT_NE(next, 0.0f);
    MAGameState::setAiEnabled(false);
    EXPECT_FALSE(s.shouldUpdateAI(brain));
    EXPECT_EQ(s.aiUpdates(), 1);
    MAGameState::setAiEnabled(true);
    s.beginFrame();
    EXPECT_EQ(s.aiUpdates(), 0);
    EXPECT_EQ(s.aiSlot(), 0);
}

// The first AI update of each brain is staggered by the frame's slot:
// next = (float)(slot * 0.0333f + (float)now); the slot wraps at
// ftol(interval * 30.030029f) (0x311050 is 0x41f03d80, not the float nearest
// 30.03): an interval of 0x3dcc9860 (0.09990001f) gives 3 slots (2 with
// 30.03f). Without a camera nor bit 8 of its flags, the unit (unit G04's
// MACorporal, as the brain's unit is one) is then not updated.
TEST_F(GameStateTest, ShouldUpdateAIStaggersBySlot) {
    MACorporal corporal;
    ASSERT_EQ(corporal.corporalFlags() & 0x100u, 0u);
    engine::MoeEntity* unit = &corporal;
    MAGameState& s = MAGameState::get();
    s.beginFrame();
    engine::gameTimer().reset(2.0);
    float interval = std::bit_cast<float>(0x3dcc9860u);
    std::array<float, 3> next{};
    for (std::size_t i = 0; i < next.size(); ++i) {
        AIScheduleView brain{unit, &interval, &next[i], 2};
        EXPECT_FALSE(s.shouldUpdateAI(brain));
        EXPECT_EQ(s.aiSlot(), i + 1 < next.size() ? static_cast<std::int32_t>(i + 1) : 0);
        const float expected =
            static_cast<float>(static_cast<double>(i) * static_cast<double>(0.0333f) + 2.0);
        EXPECT_EQ(next[i], expected);
    }
    EXPECT_EQ(s.aiUpdates(), 0);
    engine::gameTimer().reset(0.0);
}

// ForgetEntity clears the first matching entry only.
TEST_F(GameStateTest, ForgetEntityClearsTheFirstEntry) {
    MAGameState& s = MAGameState::get();
    int a = 0;
    int b = 0;
    s.tracked() = {&a, &b, &a};
    s.forgetEntity(&a);
    EXPECT_EQ(s.tracked()[0], nullptr);
    EXPECT_EQ(s.tracked()[1], &b);
    EXPECT_EQ(s.tracked()[2], &a);
}

// GlobalSettings: the file's layout (signature, 0x24, payload), a bad size
// or signature refused; GetVolumes fails until a file exists, SetVolumes
// caches and writes.
TEST(GlobalSettings, FileLayoutAndCache) {
    GlobalSettings::reset();
    const GlobalVolumes v{0x1234, 0x5678, 0x9abc};
    auto file = GlobalSettings::encode(v);
    ASSERT_EQ(file.size(), 0x24u);
    EXPECT_EQ(file[0x14], std::byte{0x24});
    EXPECT_EQ(file[0x18], std::byte{0x34});
    EXPECT_EQ(file[0x19], std::byte{0x12});
    const auto back = GlobalSettings::decode(file);
    ASSERT_TRUE(back);
    EXPECT_EQ(back->sfx, 0x1234u);
    EXPECT_EQ(back->music, 0x5678u);
    EXPECT_EQ(back->speech, 0x9abcu);
    auto badSize = file;
    badSize[0x14] = std::byte{0x23};
    EXPECT_FALSE(GlobalSettings::decode(badSize));
    auto badSig = file;
    badSig[0x20] ^= std::byte{1};
    EXPECT_FALSE(GlobalSettings::decode(badSig));
    EXPECT_FALSE(GlobalSettings::decode(std::span<const std::byte>(file).first(0x20)));

    GlobalVolumes out;
    EXPECT_FALSE(GlobalSettings::getVolumes(out));
    GlobalSettings::setVolumes(GlobalSettings::kDefaults);
    ASSERT_TRUE(GlobalSettings::getVolumes(out));
    EXPECT_EQ(out.sfx, 0xcf3cu);
    EXPECT_EQ(out.music, 0xe79du);
    EXPECT_EQ(out.speech, 0xcf3cu);
    GlobalVolumes reread;
    EXPECT_TRUE(GlobalSettings::read(reread));
    EXPECT_EQ(reread.music, 0xe79du);
    GlobalSettings::reset();
}

// The game RNG: an MTRandom seeded from the clock, or from the override.
TEST(GameRandom, SeedOverride) {
    GameRandom::destroy();
    GameRandom::setSeedOverride(1234u);
    GameRandom& r = GameRandom::get();
    EXPECT_EQ(GameRandom::instance(), &r);
    MTRandom reference(1234u);
    EXPECT_EQ(r.next(), reference.next());
    GameRandom::destroy();
    EXPECT_EQ(GameRandom::instance(), nullptr);
    GameRandom::setSeedOverride(std::nullopt);
}
