// OpenMA (frame rate, PLAN 4.11; docs/framerate.md): the game frames must be
// the same at every display rate. Mission01 runs its game frames twice from
// a fresh start, driven by engine::GameClock as app::GameScreen drives it:
// once in the Original mode at the console's 30000/1001 pictures a second
// (each game frame drawing itself), once blended on an irregular uncapped
// schedule with hitches (2-10 ms drawn frames, some of 45 and 90 ms that run
// two or three game frames at once), drawing between the game frames. The
// state after every game frame (frame_log::captureGameFrame: every entity,
// every scene node's world matrix and flags, the random streams) must match,
// and no drawn frame may change it. Each game frame ends exactly one of the
// scene nodes' game frames (the blending's), and no drawn frame ends one.
//
// Without a renderer (as the other retail App tests) the drawing reaches
// less than in the application, where OPENMA_DEBUG_FRAME_LOG and
// OPENMA_DEBUG_DISPLAY_RATE make the same comparison with everything drawn
// (docs/framerate.md).
#include "AppTestSupport.h"
#include "TestData.h"
#include "core/Random.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameClock.h"
#include "engine/scene/SceneNode.h"
#include "game/app/FrameLog.h"
#include "game/world/GameRandom.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <cstdint>
#include <memory>
#include <vector>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;

namespace {

class RetailFrameRate : public AppTest {
protected:
    void TearDown() override {
        World::setFileManager(nullptr);
        GameRandom::setSeedOverride(std::nullopt);
        AppTest::TearDown();
    }
};

enum class Display { Original, Uncapped };

// The irregular schedule of OPENMA_DEBUG_DISPLAY_RATE=unlimited
// (app::timing::DisplaySchedule).
class Irregular {
public:
    double next() {
        ++m_frame;
        if (m_frame % 211 == 0)
            return 0.090;
        if (m_frame % 61 == 0)
            return 0.045;
        m_state = m_state * 1664525u + 1013904223u;
        return 0.002 + static_cast<double>((m_state >> 8) % 8000u) * 1e-6;
    }

private:
    std::uint32_t m_state = 0x2545f491u;
    std::uint64_t m_frame = 0;
};

// Mission01 from a fresh process state, `gameFrames` game frames on the
// display's schedule; the state after each. `drawnChanges` counts the drawn
// frames after which the state differed from before them, and the game or
// drawn frames that did not end exactly one (game) or no (drawn) scene-node
// game frame.
std::vector<frame_log::GameFrameState> runMission01(Display display, int gameFrames, int& drawnChanges) {
    World::destroy();
    game_state::reset();
    app_state::reset();
    engine::gameTimer() = Timer();
    crtRand().seed(1);
    engine::statics::randomA() = MTRandom();
    engine::statics::randomB() = MTRandom();
    GameRandom::setSeedOverride(1234u);

    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    std::vector<frame_log::GameFrameState> states;
    if (!files)
        return states;
    World::setFileManager(files.get());
    World& world = World::get();
    EXPECT_TRUE(world.initFileCache(nullptr));
    EXPECT_TRUE(world.mountCoreArchives(files.get()));
    EXPECT_TRUE(world.loadGlobalLibraries());
    {
        App app;
        app.setMenus(std::make_unique<engine::GoGuiManager>());
        EXPECT_TRUE(app.game()->loadLevelFile("\\Missions\\Mission01.wdf"));
        EXPECT_TRUE(app.loadLevel());
        app.setPhase(App::Phase::Session);

        const bool original = display == Display::Original;
        engine::GameClock clock(original ? engine::GameClock::Mode::Original
                                         : engine::GameClock::Mode::Blended);
        Irregular irregular;
        while (static_cast<int>(states.size()) < gameFrames) {
            clock.advance(original ? engine::GameClock::kFrameSeconds : irregular.next());
            while (clock.pendingFrames() > 0 && static_cast<int>(states.size()) < gameFrames) {
                const bool last = clock.pendingFrames() == 1;
                const std::uint32_t sceneFrame = engine::SceneNode::gameFrame();
                app.gameFrame(100.0 + clock.beginGameFrame(), original && last);
                states.push_back(frame_log::captureGameFrame());
                if (engine::SceneNode::gameFrame() != sceneFrame + 1)
                    ++drawnChanges;
            }
            const frame_log::GameFrameState before = frame_log::captureGameFrame();
            const std::uint32_t sceneFrame = engine::SceneNode::gameFrame();
            app.drawFrame(static_cast<float>(clock.alpha()));
            if (!(frame_log::captureGameFrame() == before) || engine::SceneNode::gameFrame() != sceneFrame)
                ++drawnChanges;
        }
        EXPECT_TRUE(app.game()->reset());
    }
    World::destroy();
    World::setFileManager(nullptr);
    return states;
}

} // namespace

TEST_F(RetailFrameRate, Mission01GameFramesAreTheSameAtEveryDisplayRate) {
    MA_REQUIRE_GAME_DATA();
    constexpr int kGameFrames = 150; // five seconds
    int drawnChangesOriginal = 0, drawnChangesUncapped = 0;
    const auto original = runMission01(Display::Original, kGameFrames, drawnChangesOriginal);
    const auto uncapped = runMission01(Display::Uncapped, kGameFrames, drawnChangesUncapped);
    ASSERT_EQ(original.size(), static_cast<std::size_t>(kGameFrames));
    ASSERT_EQ(uncapped.size(), static_cast<std::size_t>(kGameFrames));
    EXPECT_GT(original.back().entityCount, 100u) << "Mission01's entities";
    EXPECT_EQ(drawnChangesOriginal, 0);
    EXPECT_EQ(drawnChangesUncapped, 0);
    for (int i = 0; i < kGameFrames; ++i) {
        const auto index = static_cast<std::size_t>(i);
        ASSERT_EQ(original[index], uncapped[index])
            << "game frame " << i + 1 << ": original " << original[index].describe() << ", uncapped "
            << uncapped[index].describe();
    }
}
