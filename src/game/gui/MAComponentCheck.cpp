#include "game/gui/MAComponentCheck.h"

#include "engine/bootstrap/Registry.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "game/frontend/MenuInput.h"
#include "game/gui/MAComponentMovie.h"
#include "input/Channels.h"
#include "moe/PropertyBag.h"

namespace ma::game {

// MA 0x000acb10 MAComponentCheck::ctor
MAComponentCheck::MAComponentCheck() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000acbe0 MAComponentCheck::dtor, MA 0x000accc0 MAComponentCheck::ScalarDeletingDtor
MAComponentCheck::~MAComponentCheck() = default;

// MA 0x000acc60 MAComponentCheck::Create
std::unique_ptr<engine::RuntimeObj> MAComponentCheck::create() {
    return std::make_unique<MAComponentCheck>();
}

std::uint32_t MAComponentCheck::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentCheck");
    return id;
}

MAComponentCheck* MAComponentCheck::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentCheck*>(component)
               : nullptr;
}

// MA 0x000ac7d0 MAComponentCheck::GetRuntimeClass
const moe::ClassInfo& MAComponentCheck::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentCheck");
    return info;
}

// MA 0x000ad040 MAComponentCheck::LoadProperties
bool MAComponentCheck::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_checkIdTag = bag.get("CheckIDTag", Variant::makeString(m_checkIdTag)).asString();
    m_spriteFile = bag.get("SpriteFile", Variant::makeString(m_spriteFile)).asString();
    m_spriteAdditive = bag.get("CheckBoxAdditiveBlend", Variant::makeBool(m_spriteAdditive)).asBool();
    m_checked = bag.get("CheckedBox", Variant::makeBool(m_checked)).asBool();
    m_spriteColour = variantColour(bag.get("SpriteColor", colourVariant(m_spriteColour)));
    m_spriteAlpha = bag.get("SpriteAlpha", Variant::makeInt32(m_spriteAlpha)).asInt32();
    return MAComponentDebugText::loadProperties(bag);
}

// MA 0x000ad330 MAComponentCheck::WriteAttributes
bool MAComponentCheck::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("CheckIDTag", Variant::makeString(m_checkIdTag));
    bag.set("SpriteFile", Variant::makeString(m_spriteFile));
    bag.set("CheckBoxAdditiveBlend", Variant::makeBool(m_spriteAdditive));
    bag.set("CheckedBox", Variant::makeBool(m_checked));
    bag.set("SpriteColor", colourVariant(m_spriteColour));
    bag.set("SpriteAlpha", Variant::makeInt32(m_spriteAlpha));
    return MAComponentDebugText::saveProperties(bag);
}

// MA 0x000ac9b0 MAComponentCheck::Initialize
bool MAComponentCheck::initialize() {
    if (!MAComponentDebugText::initialize())
        return false;
    if (!m_spriteFile.empty()) {
        engine::MovieManager* movies = engine::MovieManager::get(nullptr); // MA 0x00206640
        if (!movies->loadDescriptor(m_spriteFile, &m_sprite))              // MA 0x002066b0
            return false;
        m_sprite->play(true); // slot 3
    }
    return true;
}

// MA 0x000ac7e0 MAComponentCheck::Release
void MAComponentCheck::release() {
    MAComponentMovie::releaseMovie(m_sprite); // slots 2 and 0
    MAComponentDebugText::release();
}

// MA 0x000a8d40 (named MAComponentCheck::Slot24)
bool MAComponentCheck::takesInput() const {
    return m_state > 1 && m_state < 5;
}

// MA 0x000ac860 MAComponentCheck::PollToggleInput
void MAComponentCheck::pollToggleInput() {
    const input::ChannelTable* table = menu_input::channels();
    if (table == nullptr)
        return;
    if (table->menuLeftPressed(0)) { // MA 0x0001cc70, any pad
        m_checked = true;
        return;
    }
    if (table->menuRightPressed(0)) // MA 0x0001cce0
        m_checked = false;
}

std::int32_t MAComponentCheck::spriteFrame() const {
    std::int32_t frame = m_state == kStateFocused ? 1 : 0;
    if (m_checked)
        frame += 2;
    return frame;
}

// MA 0x000ac820 MAComponentCheck::Update
bool MAComponentCheck::update() {
    if (!MAComponentDebugText::update())
        return false;
    if (takesInput())      // slot 24
        pollToggleInput(); // slot 25
    if (m_sprite != nullptr)
        m_sprite->update(); // slot 20
    // OpenMA: Render's frame (see the header).
    if (m_sprite != nullptr && isDrawnByForm())
        m_sprite->gotoFrame(spriteFrame()); // slot 7
    return true;
}

// MA 0x000aca00 MAComponentCheck::Render
bool MAComponentCheck::render() {
    MAComponentDebugText::render(); // the answer is not used
    if (m_sprite == nullptr)
        return true;
    const Rgba8 colour = {m_spriteColour[0], m_spriteColour[1], m_spriteColour[2],
                          static_cast<std::uint8_t>(m_spriteAlpha)};
    // Centred on the viewport's height (integer halves toward zero).
    const std::int32_t top = (m_viewportHeight / 2 - m_sprite->height() / 2) + m_viewportY; // slot 16
    const std::int32_t height = m_sprite->height();
    const std::int32_t width = m_sprite->width();       // slot 15
    m_sprite->setRect(m_viewportX, top, width, height); // slot 12
    m_sprite->setColor(colour);                         // slot 14
    m_sprite->setBlend(m_spriteAdditive ? 3 : 2);       // slot 21
    m_sprite->gotoFrame(spriteFrame());                 // slot 7
    m_sprite->draw();                                   // slot 22
    return true;
}

} // namespace ma::game
