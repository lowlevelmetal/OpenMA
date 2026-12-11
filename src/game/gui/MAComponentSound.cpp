#include "game/gui/MAComponentSound.h"

#include "engine/bootstrap/Registry.h"
#include "game/audio/ChatterBox.h"
#include "moe/PropertyBag.h"

namespace ma::game {

// MA 0x000bc9e0 MAComponentSound::ctor
MAComponentSound::MAComponentSound() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
    m_componentFlags &= ~kClearedFlags;
}

// MA 0x000bca80 MAComponentSound::dtor, MA 0x000bcb50 MAComponentSound::ScalarDeletingDtor
MAComponentSound::~MAComponentSound() = default;

// MA 0x000bcaf0 MAComponentSound::Create
std::unique_ptr<engine::RuntimeObj> MAComponentSound::create() {
    return std::make_unique<MAComponentSound>();
}

std::uint32_t MAComponentSound::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentSound");
    return id;
}

MAComponentSound* MAComponentSound::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentSound*>(component)
               : nullptr;
}

// MA 0x000bc780 MAComponentSound::GetRuntimeClass
const moe::ClassInfo& MAComponentSound::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentSound");
    return info;
}

// MA 0x000bcc00 MAComponentSound::LoadProperties
bool MAComponentSound::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_soundEvent = bag.get("SoundEvent", Variant::makeString(m_soundEvent)).asString();
    m_playState = bag.get("PlayState", Variant::makeInt32(m_playState)).asInt32();
    return MAComponent::loadProperties(bag);
}

// MA 0x000bcd30 MAComponentSound::WriteAttributes
bool MAComponentSound::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("SoundEvent", Variant::makeString(m_soundEvent));
    bag.set("PlayState", Variant::makeInt32(m_playState));
    return MAComponent::saveProperties(bag);
}

// MA 0x000bc820 MAComponentSound::Initialize
bool MAComponentSound::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    // The parent (+0x14) read as a component. OpenMA: a parent that is not
    // a GoGui component (none is in a form) takes no listener.
    if (GoGuiComponent* parent = GoGuiComponent::fromNode(m_parent))
        parent->addListener(this); // MA 0x00069d70
    return true;
}

// MA 0x000bc840 MAComponentSound::Release
void MAComponentSound::release() {
    if (GoGuiComponent* parent = GoGuiComponent::fromNode(m_parent))
        parent->removeListener(this); // MA 0x00069b10
    GoGuiComponent::release();
}

// MA 0x000bc860 MAComponentSound::OnParentStateChanged
void MAComponentSound::onStateChanged(std::int32_t /*oldState*/, std::int32_t newState) {
    if (formShowsOutlines())
        return;
    if (newState != m_playState || m_soundEvent.empty() || formFlag3c())
        return;
    ChatterBox::get()->playEvent(m_soundEvent, nullptr, false); // MA 0x000d2220, MA 0x000d2060
}

} // namespace ma::game
