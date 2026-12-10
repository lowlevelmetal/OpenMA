#include "game/gui/MAComponentSprite.h"

#include "core/Timer.h"
#include "engine/bootstrap/Registry.h"
#include "game/gui/G34Pending.h"
#include "game/gui/MAComponentMovie.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG34;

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
        pending::MovieManager_Get();
        if (!pending::MovieDesc_Load(m_spriteFile, &m_sprite))
            return false;
        if (!m_autoPlay)
            pending::Movie_Pause(m_sprite); // slot 4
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
        pending::Sprite2D_DrawFrame(pending::SpriteBatch_Get(), r, kOutlineColour);
    if (m_sprite == nullptr)
        return true;
    const Rgba8 colour = {m_colour[0], m_colour[1], m_colour[2], static_cast<std::uint8_t>(m_alpha)};
    pending::Movie_SetRect(m_sprite, r.x, r.y, r.width, r.height); // slot 12
    pending::Movie_SetColor(m_sprite, colour);                     // slot 14
    pending::Movie_SetBlending(m_sprite, m_blending);              // slot 21
    pending::Movie_Draw(m_sprite);                                 // slot 22
    return true;
}

// MA 0x000b1030 MAComponentSprite::Update
bool MAComponentSprite::update() {
    if (!GoGuiComponent::update())
        return false;
    if (m_sprite == nullptr)
        return true;
    if (m_fixedFrame >= 0) {
        pending::Movie_GotoFrame(m_sprite, m_fixedFrame); // slot 7
        return true;
    }
    const std::int32_t before = pending::Movie_CurrentFrame(m_sprite); // slot 8
    if (!m_playWhilePaused) {
        pending::Movie_Update(m_sprite); // slot 20
    } else {
        const std::int32_t frames = pending::Movie_FrameCount(m_sprite); // slot 17
        if (frames > 1) {
            const float duration = static_cast<float>(pending::Movie_Duration(m_sprite)); // slot 18, stored
            const X87 elapsed = realClockSeconds() - static_cast<X87>(m_lastStepTime);    // MA 0x0001f070
            // Ordered less (`test ah, 5 / jp`): NaN does not step.
            if (static_cast<X87>(duration) / static_cast<X87>(frames) < elapsed) {
                const std::int32_t current = pending::Movie_CurrentFrame(m_sprite);
                pending::Movie_GotoFrame(m_sprite, (current + 1) % frames);
                m_lastStepTime = static_cast<float>(realClockSeconds());
            }
        }
    }
    const std::int32_t after = pending::Movie_CurrentFrame(m_sprite);
    if (after < before)
        m_framesAdvanced = pending::Movie_FrameCount(m_sprite) + (after - before);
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
