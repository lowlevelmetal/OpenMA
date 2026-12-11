#include "game/gui/MAComponentMsnMovie.h"

#include "engine/bootstrap/Registry.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/gui/MAComponentMovie.h"
#include "game/player/GameOptions.h"

namespace ma::game {

// MA 0x000ade80 MAComponentMsnMovie::ctor
MAComponentMsnMovie::MAComponentMsnMovie() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000ade00 MAComponentMsnMovie::dtor, MA 0x000adeb0 MAComponentMsnMovie::ScalarDeletingDtor
MAComponentMsnMovie::~MAComponentMsnMovie() = default;

// MA 0x000adf90 MAComponentMsnMovie::Create
std::unique_ptr<engine::RuntimeObj> MAComponentMsnMovie::create() {
    return std::make_unique<MAComponentMsnMovie>();
}

std::uint32_t MAComponentMsnMovie::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentMsnMovie");
    return id;
}

// MA 0x000addf0 MAComponentMsnMovie::GetRuntimeClass
const moe::ClassInfo& MAComponentMsnMovie::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentMsnMovie");
    return info;
}

// MA 0x000ae020 MAComponentMsnMovie::Initialize
bool MAComponentMsnMovie::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    const std::string& path = GameOptions::get().briefingMovie(); // MA 0x000e5620, +0x3c
    if (!path.empty()) {
        engine::MovieManager* movies = engine::MovieManager::get(nullptr); // MA 0x00206640
        if (!movies->loadDescriptor(path, &m_movie))                       // MA 0x002066b0
            return false;
    }
    return true;
}

// MA 0x00087ce0 MAComponentMovie::Release (the slot MAComponentMsnMovie shares)
void MAComponentMsnMovie::release() {
    MAComponentMovie::releaseMovie(m_movie);
    GoGuiComponent::release();
}

// MA 0x000aded0 MAComponentMsnMovie::Render
bool MAComponentMsnMovie::render() {
    if (!MAComponent::render())
        return false;
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    const engine::GoGuiRect r = viewport();
    if (formShowsOutlines())
        sprites->drawFrame(rectInts(r).data(), kOutlineColour);               // MA 0x00048780
    if (m_movie != nullptr && m_movie->isPlaying() && !m_movie->isPaused()) { // slots 11, 9
        m_movie->setRect(r.x, r.y, r.width, r.height);                        // slot 12
        m_movie->draw();                                                      // slot 22
    }
    return true;
}

// MA 0x00087d20 MAComponentMovie::Update (the slot MAComponentMsnMovie shares)
bool MAComponentMsnMovie::update() {
    if (!GoGuiComponent::update())
        return false;
    if (m_movie != nullptr)
        m_movie->update(); // slot 20
    return true;
}

} // namespace ma::game
