// The App's frames (MA 0x000148f0 GameSession::Frame, MA 0x00014570
// App::FrontEnd's loop, MA 0x00012fe0 App::EndOfGameLoop, MA 0x00015690
// App::Run's phases; local/re/maps/boot.md 4.1, 4.4, 4.5, gameobj.md 5).
#include "AppTestSupport.h"
#include "engine/core/GameTimer.h"
#include "game/app/G01Pending.h"

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;

namespace {

class AppFrame : public AppTest {};

using Steps = std::vector<std::string>;

// One NTSC game frame (two fields).
constexpr double kStep = 1001.0 / 30000.0;

} // namespace

// GameSession::Frame drawing in place (the GameClock's Original mode): the
// order of boot.md 4.4: the debug camera's toggle, the start-of-match wait,
// the time limit, the per-frame table, the timer, the memory frame, ChatterBox,
// the input, Game::Update, RenderScene, Game::PostUpdate, the sound, the
// overlay with the pause, Present, the rumble, the sound statistics, the
// objectives, the mission end.
TEST_F(AppFrame, SessionFrameRunsInTheOriginalOrder) {
    App app;
    giveLevel(app);
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    EXPECT_EQ(app.sessionFrame(nullptr, true), App::SessionResult::Continue);
    const Steps expected{"UpdateDebugCameraToggle",
                         "PauseRequest",
                         "TimeLimit",
                         "FrameHashTable::Clear",
                         "Timer::Tick",
                         "Mem::NewFrame",
                         "ChatterBox::Update",
                         "Input::Update",
                         "Game::Update",
                         "RenderScene",
                         "Game::PostUpdate",
                         "SoundMgr::Update",
                         "DrawOverlayAndUpdatePause",
                         "OverlayDraw",
                         "Present",
                         "Rumble::Update",
                         "SoundMgr::EndFrameStats",
                         "MissionObjectives::Update",
                         "MissionEnd"};
    EXPECT_EQ(trace(), expected);
}

// Drawn apart (blended frames): the game frame runs the logic alone in the
// same order, with RenderScene's game half (the views culled and their
// render items prepared: PLAN 4.11) at its place; the drawn frame draws the
// scene, the overlay and presents.
TEST_F(AppFrame, DrawingIsLeftToTheDrawnFrame) {
    App app;
    giveLevel(app);
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    app.setPhase(App::Phase::Session);
    app.gameFrame(1.0, false);
    const Steps logic{"UpdateDebugCameraToggle",
                      "PauseRequest",
                      "TimeLimit",
                      "FrameHashTable::Clear",
                      "Timer::Tick",
                      "Mem::NewFrame",
                      "ChatterBox::Update",
                      "Input::Update",
                      "Game::Update",
                      "PrepareScene",
                      "Game::PostUpdate",
                      "SoundMgr::Update",
                      "DrawOverlayAndUpdatePause",
                      "Rumble::Update",
                      "SoundMgr::EndFrameStats",
                      "MissionObjectives::Update",
                      "MissionEnd"};
    EXPECT_EQ(trace(), logic);
    EXPECT_EQ(app.drawKind(), App::DrawKind::Session);
    trace().clear();
    app.drawFrame(0.5f);
    EXPECT_EQ(trace(), (Steps{"RenderScene", "OverlayDraw", "Present"}));
    // A game frame that drew already leaves the drawn frame nothing to do.
    trace().clear();
    app.gameFrame(1.0 + kStep, true);
    trace().clear();
    app.drawFrame(1.0f);
    EXPECT_TRUE(trace().empty());
}

// Paused (the menus' pause): no Game::Update, the timer stands still, but
// PostUpdate (messages, limiters) still runs.
TEST_F(AppFrame, PausedFramesSkipTheUpdate) {
    App app;
    giveLevel(app);
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    app.setPhase(App::Phase::Session);
    app_state::setPaused(true);
    app.gameFrame(1.0, false);
    app.gameFrame(1.0 + kStep, false);
    EXPECT_EQ(std::count(trace().begin(), trace().end(), "Game::Update"), 0);
    EXPECT_EQ(std::count(trace().begin(), trace().end(), "Game::PostUpdate"), 2);
    EXPECT_EQ(engine::gameTimer().frameDtMs(), 0u);
    EXPECT_EQ(engine::gameTimer().gameTimeMs(), 0u);
}

// The timer reads the GameClock's reading: the first tick has no earlier
// reading (0 ms), the next one game frame later gives the 33 ms step.
TEST_F(AppFrame, TheTimerSeesTheCadence) {
    App app;
    giveLevel(app);
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    app.setPhase(App::Phase::Session);
    app.gameFrame(10.0, false);
    EXPECT_EQ(engine::gameTimer().frameDtMs(), 0u);
    app.gameFrame(10.0 + kStep, false);
    EXPECT_EQ(engine::gameTimer().frameDtMs(), 33u);
    EXPECT_EQ(engine::gameTimer().gameTimeMs(), 33u);
}

// The time limit (-timelimit:) ends the session once the game time passed it
// (strictly), then EndOfGameLoop runs as its own phase: without a screen it
// ends at once, GameSession ends and Run asks for the relaunch.
TEST_F(AppFrame, TheTimeLimitEndsTheSessionAndRunRelaunches) {
    App app;
    giveLevel(app);
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    app.setPhase(App::Phase::Session);
    app_state::setSessionTimes(0.0, 0.0f, 0.03f);
    app.gameFrame(1.0, false); // 0 ms played: not over
    EXPECT_EQ(app.phase(), App::Phase::Session);
    app.gameFrame(1.0 + kStep, false); // the limit is checked before the tick
    EXPECT_EQ(app.phase(), App::Phase::Session);
    app.gameFrame(1.0 + 2 * kStep, false); // 0.0334 s > 0.03 s
    EXPECT_EQ(trace().back(), "EndOfGameLoop");
    EXPECT_EQ(app.phase(), App::Phase::EndOfGame);
    EXPECT_TRUE(app_state::sessionEnding());
    EXPECT_FALSE(launch::relaunchRequested());
    app.gameFrame(1.0 + 3 * kStep, false);
    EXPECT_EQ(app.phase(), App::Phase::Finished);
    EXPECT_TRUE(app_state::paused());
    EXPECT_TRUE(launch::relaunchRequested());
}

// EndOfGameLoop: the game time stands still, the screen that is not the
// end-mission screen fades out over 21 passes (the step drawn, then counted:
// done once it passes 20).
TEST_F(AppFrame, EndOfGameFadesOut) {
    ASSERT_TRUE(registerScreen("MAMenuMain"));
    App app;
    giveLevel(app);
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    ASSERT_TRUE(app.menus()->switchTo(engine::classId("MAMenuMain")));
    app.setPhase(App::Phase::Session);
    app.gameFrame(1.0, false);
    app.endOfGameBegin();
    app.setPhase(App::Phase::EndOfGame);
    double t = 2.0;
    int passes = 0;
    while (app.phase() == App::Phase::EndOfGame && passes < 100) {
        app.gameFrame(t, false);
        t += kStep;
        ++passes;
    }
    EXPECT_EQ(passes, 21);
    EXPECT_EQ(app.endFade(), 21u);
    EXPECT_EQ(engine::gameTimer().frameDtMs(), 0u);
    EXPECT_EQ(app.phase(), App::Phase::EndOfGameDone);
}

// FrontEnd's pass: the timer, the memory frame, the input, ChatterBox, the
// sound, the screen's command, its drawing, the command acted on. Command 4
// starts the game: the loop ends after that pass.
TEST_F(AppFrame, FrontEndPassRunsInTheOriginalOrder) {
    ASSERT_TRUE(registerScreen("MAMenuMain"));
    App app;
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    ASSERT_TRUE(app.menus()->switchTo(engine::classId("MAMenuMain")));
    ScriptedScreen::commands = {0, App::kCommandStartGame};
    EXPECT_EQ(app.frontEndPass(true), App::Pass::Continue);
    const Steps expected{"Timer::Tick",        "Mem::NewFrame",    "Input::Update",
                         "ChatterBox::Update", "SoundMgr::Update", "Screen::Process",
                         "FrontEndDraw",       "Present",          "Command"};
    EXPECT_EQ(trace(), expected);
    EXPECT_EQ(ScriptedScreen::renders, 1);
    EXPECT_EQ(app.frontEndPass(false), App::Pass::Ended);
    EXPECT_EQ(ScriptedScreen::renders, 1);
    app.drawFrame(1.0f);
    EXPECT_EQ(ScriptedScreen::renders, 2);
}

// Without a screen the front end's loop breaks before the command.
TEST_F(AppFrame, FrontEndWithoutAScreenBreaks) {
    App app;
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    EXPECT_EQ(app.frontEndPass(false), App::Pass::Broke);
    EXPECT_EQ(trace().back(), "SoundMgr::Update");
}

// App::Run's start without a direct launch: the front end's menus (the
// manager's start, the pause cleared), then one pass per game frame.
TEST_F(AppFrame, RunStartsTheFrontEnd) {
    App app;
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    app_state::setPaused(true);
    app.run();
    EXPECT_EQ(app.phase(), App::Phase::Start);
    app.gameFrame(1.0, false);
    EXPECT_FALSE(app_state::paused());
    // No screen: the loop breaks; what follows it needs the level file,
    // which does not load, so Run ends with the relaunch.
    EXPECT_EQ(app.phase(), App::Phase::Finished);
    EXPECT_TRUE(launch::relaunchRequested());
}
