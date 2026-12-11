// App::Run and the frames (local/re/maps/boot.md 4; PLAN 4.11): the
// original's nested loops as phases, one pass per game frame, and the drawn
// frames that draw what the last pass drew.
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/render/materials/AnimatedMaterial.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneRenderer.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/app/App.h"
#include "game/app/G01Pending.h"
#include "game/app/Launch.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/MACampaignManager.h"
#include "game/mission/MissionState.h"
#include "game/world/World.h"
#include "input/InputLayer.h"

namespace ma::game {

// MA 0x00015690 App::Run: MissionState::Reset, the default profile, FrontEnd,
// GameSession when a game was chosen, then PersistDisplay and the relaunch.
// OpenMA: the loops run one pass per game frame (gameFrame); Run's start runs
// in the first.
std::uint32_t App::run() {
    m_phase = Phase::Start;
    return 1;
}

// The frame clock the timer reads this game frame: MA 0x0001c5f0
// FrameClock::Now on the GameClock's reading (the input recorder may play a
// recording back instead).
double App::tickClock() const {
    input::InputLayer* in = World::inputLayer();
    return in != nullptr ? in->frameClock(m_frameClock) : m_frameClock;
}

void App::gameFrame(double frameClock, bool draw) {
    // OpenMA (frame rate, docs/framerate.md 3.10): the scene nodes' game frame
    // ends with the whole game frame, so that what moves after the scene's
    // update (the effects' update, the Execute pass) is blended as well, and
    // a game frame without a scene update (the game paused, the menus) ends
    // too.
    struct EndOfGameFrame {
        EndOfGameFrame() = default;
        EndOfGameFrame(const EndOfGameFrame&) = delete;
        EndOfGameFrame& operator=(const EndOfGameFrame&) = delete;
        ~EndOfGameFrame() { engine::SceneNode::finishGameFrame(); }
    } endOfGameFrame;
    m_frameClock = frameClock;
    if (draw)
        engine::RenderItem::setDrawAlpha(1.0f);
    // The phase changes of a game frame are the original's blocking work
    // between its loops; each loop's pass ends the game frame.
    for (;;) {
        switch (m_phase) {
        case Phase::NotStarted:
        case Phase::Finished:
            return;
        case Phase::Start:
            MissionState::get().reset();               // MA 0x000fc440
            MACampaignManager::createDefaultProfile(); // MA 0x00089ac0
            m_phase = frontEndBegin() ? Phase::FrontEnd : Phase::FrontEndDone;
            continue;
        case Phase::FrontEnd: {
            const Pass pass = frontEndPass(draw);
            if (pass == Pass::Continue) {
                m_drawnSinceDraw = draw;
                return;
            }
            m_phase = Phase::FrontEndDone;
            if (pass == Pass::Ended) {
                m_drawnSinceDraw = draw;
                return;
            }
            continue;
        }
        case Phase::FrontEndDone:
            if (!frontEndEnd()) {
                finishRun();
                return;
            }
            if (!sessionBegin()) { // App::GameSession returns at once when the level does not load
                finishRun();
                return;
            }
            m_phase = Phase::Session;
            continue;
        case Phase::Session: {
            const SessionResult result = sessionFrame(nullptr, draw);
            m_drawnSinceDraw = draw;
            if (result == SessionResult::EndNow)
                m_phase = Phase::SessionDone;
            return;
        }
        case Phase::EndOfGame: {
            const Pass pass = endOfGamePass(draw);
            if (pass == Pass::Continue) {
                m_drawnSinceDraw = draw;
                return;
            }
            m_phase = Phase::EndOfGameDone;
            if (pass == Pass::Ended) {
                m_drawnSinceDraw = draw;
                return;
            }
            continue;
        }
        case Phase::EndOfGameDone:
            endOfGameEnd();
            app_state::setPaused(true); // GameSession::Frame's tail after EndOfGameLoop
            m_phase = Phase::SessionDone;
            continue;
        case Phase::SessionDone:
            sessionEnd();
            finishRun();
            return;
        }
    }
}

// App::Run's tail: renderer slot 23 (+0x5c, PersistDisplay), then MA
// 0x00081810 MAFrontEnd::RelaunchXbe(""), whose XLaunchNewImage carries the
// store serialised (OpenMA: the soft relaunch at the end of the game frame).
void App::finishRun() {
    engine::mgD3DRenderer::get()->persistDisplay();
    frontend::relaunchXbe(("")); // MA 0x00081810, which requests the relaunch
    m_phase = Phase::Finished;
}

void App::drawFrame(float alpha) {
    if (m_drawnSinceDraw) {
        m_drawnSinceDraw = false;
        return;
    }
    engine::RenderItem::setDrawAlpha(alpha);
    // The flipbook materials' clock between the two game frames, as the tree
    // shader takes it (TreeRustleShader::apply).
    if (alpha < 1.0f) {
        const Timer& timer = engine::gameTimer();
        engine::AnimatedMaterial::setDrawnGameTime(timer.gameTime() - (1.0 - alpha) * timer.frameDt());
    }
    // OpenMA (frame rate): the game frame prepared the render items (in its
    // RenderScene or prepareScene); a drawn frame only draws.
    engine::SceneRenderer::setPrepareItems(false);
    switch (m_drawKind) {
    case DrawKind::None:
        break;
    case DrawKind::FrontEnd:
        drawFrontEnd(m_drawScreen);
        break;
    case DrawKind::Session:
        drawSession(m_drawForm);
        break;
    case DrawKind::EndOfGame:
        drawEndOfGame(m_drawScreen);
        break;
    }
    engine::SceneRenderer::setPrepareItems(true);
    engine::AnimatedMaterial::setDrawnGameTime(std::nullopt);
    engine::RenderItem::setDrawAlpha(1.0f);
}

void App::present() {
    app_trace::note("Present");
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    renderer->present(); // slot 22 (+0x58)
}

// The drawing of FrontEnd's pass: Clear(0x17), BeginScene, the screen
// (slot 6), the version and frame-rate overlays, EndScene, the sprites,
// Present.
void App::drawFrontEnd(engine::GoGuiDispatch* screen) {
    app_trace::note("FrontEndDraw");
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    renderer->clear(0x17, 0, 1.0f, 0);
    renderer->beginScene();
    if (screen != nullptr)
        screen->render();
    versionOverlay(false, true);
    fpsOverlay(false, true);
    renderer->endScene();
    engine::Sprite2DMgr::get()->flushAll(); // MA 0x00048960
    present();
}

// The drawing of GameSession::Frame: RenderScene and the overlay's drawing,
// the sprites, Present; none of it with the debug camera.
void App::drawSession(engine::GoGuiForm* form) {
    if (m_drawDebugCamera)
        return;
    renderScene(false);
    overlayDrawBegin(m_drawScreen);
    overlayDrawEnd(form);
    engine::Sprite2DMgr::get()->flushAll(); // MA 0x00048960
    present();
}

// The drawing of EndOfGameLoop's pass.
void App::drawEndOfGame(engine::GoGuiDispatch* screen) {
    renderScene(false);
    overlayDrawBegin(screen);
    overlayDrawEnd(nullptr);
    drawEndOfGameFade();
    engine::Sprite2DMgr::get()->flushAll(); // MA 0x00048960
    present();
}

} // namespace ma::game
