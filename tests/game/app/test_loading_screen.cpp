// The loading screen (MA 0x00015ea0 LoadingScreen::LoadingScreen, MA
// 0x000156f0 LoadingScreen::ProgressCallback, MA 0x000159d0 its draw hook, MA
// 0x00015cf0 LoadingScreen::LoadBackground, MA 0x00015800 the reveal).
#include "AppTestSupport.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/moe/MoeSystem.h"
#include "game/app/LoadingScreen.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentImage.h"

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;

namespace {

class LoadingScreenTest : public AppTest {};

// A component that reports a given class (the MA components are not ported).
class FakeComponent : public engine::GoGuiComponent {
public:
    explicit FakeComponent(const char* cls) : m_cls(cls) {}
    const moe::ClassInfo& runtimeClass() const override { return engine::runtimeClassNamed(m_cls); }

private:
    const char* m_cls;
};

} // namespace

// The constructor makes the screen current; without its file there is no
// form; the destructor makes none current.
TEST_F(LoadingScreenTest, ConstructionWithoutAFile) {
    {
        LoadingScreen screen("menus\\load\\missing.ggf", false);
        EXPECT_EQ(LoadingScreen::current(), &screen);
        EXPECT_EQ(screen.form(), nullptr);
        EXPECT_EQ(screen.total(), 0);
        EXPECT_EQ(screen.done(), 0);
        EXPECT_EQ(screen.percent(), -1);
        EXPECT_FALSE(LoadingScreen::forceLoadFailure());
    }
    EXPECT_EQ(LoadingScreen::current(), nullptr);
}

// ProgressCallback: the done count moves on by one, clamped to [0, total];
// the percentage is done * 100 / total, -1 without a total.
TEST_F(LoadingScreenTest, ProgressCountsAndClamps) {
    LoadingScreen screen("none.ggf", false);
    engine::MoeEntity entity;
    entity.setExecuteEnabled(true);
    LoadingScreen::progressCallback(entity, 0);
    // Without a total: min(1, 0) < 1 gives 0.
    EXPECT_EQ(screen.done(), 0);
    EXPECT_EQ(screen.percent(), -1);
    LoadingScreen::setTotal(3);
    LoadingScreen::progressCallback(entity, 0);
    EXPECT_EQ(screen.done(), 1);
    EXPECT_EQ(screen.percent(), 33);
    LoadingScreen::progressCallback(entity, 0);
    LoadingScreen::progressCallback(entity, 0);
    EXPECT_EQ(screen.done(), 3);
    EXPECT_EQ(screen.percent(), 100);
    LoadingScreen::progressCallback(entity, 0);
    EXPECT_EQ(screen.done(), 3); // clamped to the total
}

// The draw hook: on its first call the total comes from the entity's library
// (CountTree on the library: its newest entity's tree and later siblings,
// plus one); the next draw is 0.1 s later, so an immediate second call does
// not draw again.
TEST_F(LoadingScreenTest, DrawHookTakesTheTotalOnce) {
    LoadingScreen screen("none.ggf", false);
    engine::MoeEntityLibrary lib;
    engine::MoeEntity* a = lib.createEntity(engine::classId("MoeEntity"));
    engine::MoeEntity* b = lib.createEntity(engine::classId("MoeEntity"));
    b->attachTo(a, true);
    // The newest entity (b) has no children and no later sibling: 1 + 1.
    EXPECT_EQ(LoadingScreen::countLibraryTree(&lib), 2);
    LoadingScreen::drawHook(*a, 0);
    EXPECT_EQ(screen.total(), 2);
    EXPECT_GE(screen.nextDraw(), 0.1f);
    const float next = screen.nextDraw();
    LoadingScreen::setTotal(0);
    LoadingScreen::drawHook(*a, 0);
    EXPECT_EQ(screen.nextDraw(), next); // not drawn: the total stays 0
    EXPECT_EQ(screen.total(), 0);
}

// LoadBackground: the objectives' lines (MAComponentDebugText with tab ids
// 2-5) are hidden and listed while within the objectives' count (0 for a
// new GameOptions: none listed); tab 1 keeps its flags.
TEST_F(LoadingScreenTest, BackgroundHidesTheObjectiveLines) {
    LoadingScreen screen("none.ggf", false);
    MAComponentDebugText title;
    title.setTabId(1);
    MAComponentDebugText line;
    line.setTabId(3);
    MAComponentImage other;
    other.setTabId(3);
    const std::uint32_t flags = line.componentFlags();
    screen.loadBackground(&title);
    screen.loadBackground(&line);
    screen.loadBackground(&other);
    EXPECT_EQ(title.componentFlags(), flags);
    EXPECT_EQ(line.componentFlags(), flags & ~engine::GoGuiComponent::kVisible);
    EXPECT_EQ(other.componentFlags(), flags);
    EXPECT_TRUE(screen.images().empty());
}

// MAGame's level transition makes and deletes a loading screen (G02's
// BeginLevelTransition / EndLevelTransition).
TEST_F(LoadingScreenTest, LevelTransitionScreen) {
    MAGame game;
    game.beginLevelTransition();
    ASSERT_NE(game.transitionScreen(), nullptr);
    EXPECT_EQ(LoadingScreen::current(), game.transitionScreen());
    EXPECT_TRUE(game.transitionScreen()->flag());
    game.endLevelTransition();
    EXPECT_EQ(game.transitionScreen(), nullptr);
    EXPECT_EQ(LoadingScreen::current(), nullptr);
}
