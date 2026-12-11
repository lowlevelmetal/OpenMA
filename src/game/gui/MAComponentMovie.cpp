#include "game/gui/MAComponentMovie.h"

#include "engine/bootstrap/Registry.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "moe/PropertyBag.h"

namespace ma::game {

// MA 0x00088150 MAComponentMovie::ctor
MAComponentMovie::MAComponentMovie() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x00088230 MAComponentMovie::dtor, MA 0x00088310 MAComponentMovie::ScalarDeletingDtor
MAComponentMovie::~MAComponentMovie() = default;

// MA 0x000882b0 MAComponentMovie::Create
std::unique_ptr<engine::RuntimeObj> MAComponentMovie::create() {
    return std::make_unique<MAComponentMovie>();
}

std::uint32_t MAComponentMovie::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentMovie");
    return id;
}

// MA 0x00087cd0 MAComponentMovie::GetRuntimeClass
const moe::ClassInfo& MAComponentMovie::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentMovie");
    return info;
}

// MA 0x000886e0 MAComponentMovie::LoadProperties
bool MAComponentMovie::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_moviePath = bag.get("Movie", Variant::makeString(m_moviePath)).asString();
    m_colour = variantColour(bag.get("MovieColor", colourVariant(m_colour)));
    m_alpha = bag.get("MovieAlpha", Variant::makeInt32(m_alpha)).asInt32();
    if (bag.get("AdditiveBlend", Variant::makeInt32(0)).asInt32() != 0)
        m_blending = 3;
    m_blending = bag.get("MovieBlending", Variant::makeInt32(m_blending)).asInt32();
    m_parentStateRequired =
        bag.get("ParentStateRequiredToShow", Variant::makeInt32(m_parentStateRequired)).asInt32();
    m_target = bag.get("Target", Variant::makeString(m_target)).asString();
    return MAComponent::loadProperties(bag);
}

// MA 0x00088a40 MAComponentMovie::WriteAttributes
bool MAComponentMovie::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("Movie", Variant::makeString(m_moviePath));
    bag.set("MovieColor", colourVariant(m_colour));
    bag.set("MovieAlpha", Variant::makeInt32(m_alpha));
    bag.set("MovieBlending", Variant::makeInt32(m_blending));
    bag.set("ParentStateRequiredToShow", Variant::makeInt32(m_parentStateRequired));
    bag.set("Target", Variant::makeString(m_target));
    return MAComponent::saveProperties(bag);
}

// MA 0x00087f00 MAComponentMovie::Initialize
bool MAComponentMovie::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    if (!m_moviePath.empty()) {
        engine::MovieManager* movies = engine::MovieManager::get(nullptr); // MA 0x00206640
        if (!movies->loadDescriptor(m_moviePath, &m_movie))                // MA 0x002066b0
            return false;
    }
    return true;
}

// MA 0x00087ce0 MAComponentMovie::Release (the movie part)
void MAComponentMovie::releaseMovie(engine::Movie*& movie) {
    if (movie == nullptr)
        return;
    movie->unload(); // slot 2
    delete movie;    // slot 0
    movie = nullptr;
}

// MA 0x00087ce0 MAComponentMovie::Release
void MAComponentMovie::release() {
    releaseMovie(m_movie);
    GoGuiComponent::release();
}

// MA 0x00088030 MAComponentMovie::Render
bool MAComponentMovie::render() {
    if (!parentStateShows())
        return true;
    if (!MAComponent::render())
        return false;
    const engine::GoGuiRect r = viewport();
    if (formShowsOutlines())
        engine::Sprite2DMgr::get()->drawFrame(rectInts(r).data(),
                                              kOutlineColour);              // MA 0x000111d0, 0x00048780
    if (m_movie == nullptr || !m_movie->isPlaying() || m_movie->isPaused()) // slots 11, 9
        return true;
    const Rgba8 colour = {m_colour[0], m_colour[1], m_colour[2], static_cast<std::uint8_t>(m_alpha)};
    m_movie->setRect(r.x, r.y, r.width, r.height); // slot 12
    m_movie->setColor(colour);                     // slot 14
    m_movie->setBlend(m_blending);                 // slot 21
    m_movie->draw();                               // slot 22
    return true;
}

// MA 0x00087d20 MAComponentMovie::Update
bool MAComponentMovie::update() {
    if (!GoGuiComponent::update())
        return false;
    if (m_movie != nullptr)
        m_movie->update(); // slot 20
    return true;
}

// MA 0x00087f50
bool MAComponentMovie::parentStateShows() const {
    return parentStateAllows(m_parentStateRequired);
}

} // namespace ma::game
