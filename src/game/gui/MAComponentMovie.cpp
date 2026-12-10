#include "game/gui/MAComponentMovie.h"

#include "engine/bootstrap/Registry.h"
#include "game/gui/G34Pending.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG34;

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
        pending::MovieManager_Get();
        if (!pending::MovieDesc_Load(m_moviePath, &m_movie))
            return false;
    }
    return true;
}

// MA 0x00087ce0 MAComponentMovie::Release (the movie part)
void MAComponentMovie::releaseMovie(engine::MovieBase*& movie) {
    if (movie == nullptr)
        return;
    pending::Movie_Unload(movie); // slot 2
    pending::Movie_Delete(movie); // slot 0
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
        pending::Sprite2D_DrawFrame(pending::SpriteBatch_Get(), r, kOutlineColour);
    if (m_movie == nullptr || !pending::Movie_IsPlaying(m_movie) || pending::Movie_IsPaused(m_movie))
        return true;
    const Rgba8 colour = {m_colour[0], m_colour[1], m_colour[2], static_cast<std::uint8_t>(m_alpha)};
    pending::Movie_SetRect(m_movie, r.x, r.y, r.width, r.height); // slot 12
    pending::Movie_SetColor(m_movie, colour);                     // slot 14
    pending::Movie_SetBlending(m_movie, m_blending);              // slot 21
    pending::Movie_Draw(m_movie);                                 // slot 22
    return true;
}

// MA 0x00087d20 MAComponentMovie::Update
bool MAComponentMovie::update() {
    if (!GoGuiComponent::update())
        return false;
    if (m_movie != nullptr)
        pending::Movie_Update(m_movie); // slot 20
    return true;
}

// MA 0x00087f50
bool MAComponentMovie::parentStateShows() const {
    return parentStateAllows(m_parentStateRequired);
}

} // namespace ma::game
