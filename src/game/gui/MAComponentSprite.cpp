#include "game/gui/MAComponentSprite.h"

#include "core/Timer.h"
#include "engine/bootstrap/Registry.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/gui/MAComponentMovie.h"
#include "moe/PropertyBag.h"

namespace ma::game {

// MA 0x000b1230 MAComponentSprite::ctor
MAComponentSprite::MAComponentSprite() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000b1310 MAComponentSprite::dtor, MA 0x000b13e0 MAComponentSprite::ScalarDeletingDtor
MAComponentSprite::~MAComponentSprite() = default;

// MA 0x000b1380 MAComponentSprite::Create
std::unique_ptr<engine::RuntimeObj> MAComponentSprite::create() {
    return std::make_unique<MAComponentSprite>();
}

std::uint32_t MAComponentSprite::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentSprite");
    return id;
}

// MA 0x000b0d70 MAComponentSprite::GetRuntimeClass
const moe::ClassInfo& MAComponentSprite::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentSprite");
    return info;
}

// MA 0x000b1700 MAComponentSprite::LoadProperties
bool MAComponentSprite::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_spriteFile = bag.get("SpriteFile", Variant::makeString(m_spriteFile)).asString();
    m_autoPlay = bag.get("AutoPlay", Variant::makeInt32(m_autoPlay ? 1 : 0)).asInt32() != 0;
    m_colour = variantColour(bag.get("SpriteColor", colourVariant(m_colour)));
    m_alpha = bag.get("SpriteAlpha", Variant::makeInt32(m_alpha)).asInt32();
    if (bag.get("AdditiveBlend", Variant::makeInt32(0)).asInt32() != 0)
        m_blending = 3;
    m_blending = bag.get("SpriteBlending", Variant::makeInt32(m_blending)).asInt32();
    m_parentStateRequired =
        bag.get("ParentStateRequiredToShow", Variant::makeInt32(m_parentStateRequired)).asInt32();
    m_playWhilePaused =
        bag.get("PlayWhilePaused", Variant::makeInt32(m_playWhilePaused ? 1 : 0)).asInt32() != 0;
    return MAComponent::loadProperties(bag);
}

// MA 0x000b1b10 MAComponentSprite::WriteAttributes
bool MAComponentSprite::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("SpriteFile", Variant::makeString(m_spriteFile));
    bag.set("AutoPlay", Variant::makeInt32(m_autoPlay ? 1 : 0));
    bag.set("SpriteColor", colourVariant(m_colour));
    bag.set("SpriteAlpha", Variant::makeInt32(m_alpha));
    bag.set("SpriteBlending", Variant::makeInt32(m_blending));
    bag.set("ParentStateRequiredToShow", Variant::makeInt32(m_parentStateRequired));
    bag.set("PlayWhilePaused", Variant::makeInt32(m_playWhilePaused ? 1 : 0));
    return MAComponent::saveProperties(bag);
}

// MA 0x000b0f40 MAComponentSprite::Initialize
bool MAComponentSprite::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    if (!m_spriteFile.empty()) {
        engine::MovieManager* movies = engine::MovieManager::get(nullptr); // MA 0x00206640
        if (!movies->loadDescriptor(m_spriteFile, &m_sprite))              // MA 0x002066b0
            return false;
        if (!m_autoPlay)
            m_sprite->pause(); // slot 4
    }
    return true;
}

// MA 0x00087ce0 MAComponentMovie::Release (the slot MAComponentSprite shares)
void MAComponentSprite::release() {
    MAComponentMovie::releaseMovie(m_sprite);
    GoGuiComponent::release();
}

// MA 0x000b1130 MAComponentSprite::Render
bool MAComponentSprite::render() {
    if (!showsNow())
        return true;
    if (!MAComponent::render())
        return false;
    const engine::GoGuiRect r = viewport();
    if (formShowsOutlines())
        engine::Sprite2DMgr::get()->drawFrame(rectInts(r).data(),
                                              kOutlineColour); // MA 0x000111d0, 0x00048780
    if (m_sprite == nullptr)
        return true;
    const Rgba8 colour = {m_colour[0], m_colour[1], m_colour[2], static_cast<std::uint8_t>(m_alpha)};
    m_sprite->setRect(r.x, r.y, r.width, r.height); // slot 12
    m_sprite->setColor(colour);                     // slot 14
    m_sprite->setBlend(m_blending);                 // slot 21
    m_sprite->draw();                               // slot 22
    return true;
}

// MA 0x000b1030 MAComponentSprite::Update
bool MAComponentSprite::update() {
    if (!GoGuiComponent::update())
        return false;
    if (m_sprite == nullptr)
        return true;
    if (m_fixedFrame >= 0) {
        m_sprite->gotoFrame(m_fixedFrame); // slot 7
        return true;
    }
    const std::int32_t before = m_sprite->currentFrame(); // slot 8
    if (!m_playWhilePaused) {
        m_sprite->update(); // slot 20
    } else {
        const std::int32_t frames = m_sprite->frameCount(); // slot 17
        if (frames > 1) {
            const float duration = static_cast<float>(m_sprite->duration());           // slot 18, stored
            const X87 elapsed = realClockSeconds() - static_cast<X87>(m_lastStepTime); // MA 0x0001f070
            // Ordered less (`test ah, 5 / jp`): NaN does not step.
            if (static_cast<X87>(duration) / static_cast<X87>(frames) < elapsed) {
                const std::int32_t current = m_sprite->currentFrame();
                m_sprite->gotoFrame((current + 1) % frames);
                m_lastStepTime = static_cast<float>(realClockSeconds());
            }
        }
    }
    const std::int32_t after = m_sprite->currentFrame();
    if (after < before)
        m_framesAdvanced = m_sprite->frameCount() + (after - before);
    else
        m_framesAdvanced = after - before;
    return true;
}

// MA 0x000b0fa0
bool MAComponentSprite::showsNow() const {
    if (m_fixedFrame >= 0)
        return true;
    return parentStateAllows(m_parentStateRequired);
}

} // namespace ma::game
