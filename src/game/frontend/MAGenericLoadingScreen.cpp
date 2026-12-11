#include "game/frontend/MAGenericLoadingScreen.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "engine/sound/SoundStream.h"
#include "game/app/App.h"
#include "game/frontend/MAMenuMain.h"
#include "game/frontend/MenuInput.h"
#include "game/world/World.h"
#include "input/InputLayer.h"

namespace ma::game {

// MA 0x000a2940 MAGenericLoadingScreen::ctor
MAGenericLoadingScreen::MAGenericLoadingScreen() {
    m_keepOnBackStack = false; // +0x1d
}

// MA 0x000a2a50 MAGenericLoadingScreen::dtor, MA 0x000a2b70 MAGenericLoadingScreen::ScalarDeletingDtor
MAGenericLoadingScreen::~MAGenericLoadingScreen() {
    releaseMovie();
}

void MAGenericLoadingScreen::releaseMovie() {
    if (m_movie != nullptr) {
        m_movie->unload(); // slot 2
        delete m_movie;    // slot 0
        m_movie = nullptr;
    }
}

// MA 0x000a29e0 MAGenericLoadingScreen::Create
std::unique_ptr<engine::RuntimeObj> MAGenericLoadingScreen::create() {
    return std::make_unique<MAGenericLoadingScreen>();
}

std::uint32_t MAGenericLoadingScreen::staticClassId() {
    static const std::uint32_t id = engine::classId("MAGenericLoadingScreen"); // 0x003841b8
    return id;
}

// MA 0x000a2930 MAGenericLoadingScreen::GetRuntimeClass
const moe::ClassInfo& MAGenericLoadingScreen::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAGenericLoadingScreen");
    return info;
}

// MA 0x000a2ac0 MAGenericLoadingScreen::Open
void MAGenericLoadingScreen::open() {
    MAGoGuiDispatch::open();
    if (engine::SoundStream* music = app_state::frontEndMusic())                 // 0x0035242c
        music->pause(true);                                                      // slot 15
    if (engine::MovieManager* movies = engine::MovieManager::get(nullptr))       // MA 0x00206640
        movies->loadDescriptor("Movie\\AttractMode\\AttractMode.mgv", &m_movie); // MA 0x002066b0
    if (m_movie != nullptr)
        m_movie->play(false); // slot 3
}

// MA 0x000a2970 MAGenericLoadingScreen::Close
void MAGenericLoadingScreen::close() {
    MAGoGuiDispatch::close();
    releaseMovie();
    if (engine::SoundStream* music = app_state::frontEndMusic())
        music->pause(false); // slot 15
}

// MA 0x000a2b10 MAGenericLoadingScreen::Update
std::uint32_t MAGenericLoadingScreen::update() {
    std::uint32_t command = 0;
    bool playing = false;
    if (m_movie != nullptr) {
        const input::ChannelTable* table = menu_input::channels();
        const bool pressed =
            table != nullptr && table->anyButtonPressed(0); // MA 0x0001c480 Input::AnyPressedA
        const input::InputLayer* in = World::inputLayer();
        const bool changed = in != nullptr && in->deviceChanges(nullptr, nullptr); // MA 0x0001c400
        playing = !pressed && !changed && m_movie->isPlaying();                    // slot 11
    }
    if (playing) {
        command = engine::GoGuiDispatch::update(); // MA 0x00068e30
    } else {
        const bool popped = m_manager != nullptr && m_manager->requestPop();   // MA 0x00068660
        command = popped ? engine::kCommandNone : MAMenuMain::staticClassId(); // 0x00383874
    }
    // The movie's step of the original's RenderUnderlay, after its drawing.
    if (m_movie != nullptr) {
        m_movie->setRect(0, 0, 0x280, 0x1e0); // slot 12
        m_movie->update();                    // slot 20
    }
    return command;
}

// MA 0x000a29b0 MAGenericLoadingScreen::RenderUnderlay
void MAGenericLoadingScreen::renderUnderlay() {
    if (m_movie == nullptr)
        return;
    m_movie->setRect(0, 0, 0x280, 0x1e0); // slot 12
    m_movie->draw();                      // slot 22
}

} // namespace ma::game
