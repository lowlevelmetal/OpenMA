#include "game/gui/MAComponentMsnSound.h"

#include "engine/bootstrap/Registry.h"
#include "game/audio/ChatterBox.h"
#include "game/player/GameOptions.h"

namespace ma::game {

// MA 0x000adca0 MAComponentMsnSound::ctor
MAComponentMsnSound::MAComponentMsnSound() {
    m_componentFlags &= ~kClearedFlags;
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000adbd0 MAComponentMsnSound::dtor, MA 0x000adcf0 MAComponentMsnSound::ScalarDeletingDtor
MAComponentMsnSound::~MAComponentMsnSound() = default;

// MA 0x000add10 MAComponentMsnSound::Create
std::unique_ptr<engine::RuntimeObj> MAComponentMsnSound::create() {
    return std::make_unique<MAComponentMsnSound>();
}

std::uint32_t MAComponentMsnSound::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentMsnSound");
    return id;
}

MAComponentMsnSound* MAComponentMsnSound::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentMsnSound*>(component)
               : nullptr;
}

// MA 0x000adbc0 MAComponentMsnSound::GetRuntimeClass
const moe::ClassInfo& MAComponentMsnSound::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentMsnSound");
    return info;
}

// MA 0x000adbf0 (named maybe_MAComponentMsnSound::Slot22)
void MAComponentMsnSound::setIndex(std::int32_t index) {
    m_index = index;
}

// MA 0x000adc00 (named maybe_MAComponentMsnSound::Slot23)
std::int32_t MAComponentMsnSound::index() const {
    return m_index;
}

// MA 0x000add70 (named maybe_MAComponentMsnSound::Slot24)
std::uint32_t MAComponentMsnSound::play() {
    if (m_index < 0 || m_index > kSoundCount - 1)
        return 0;
    const std::string& name = GameOptions::get().briefingSound(m_index); // MA 0x000e5620, +0x48 + index * 0xc
    if (!name.empty() && !formFlag3c())
        m_handle = ChatterBox::get()->playEvent(name, nullptr, false); // MA 0x000d2220, MA 0x000d2060
    return m_handle;
}

// MA 0x000adc30 (named maybe_MAComponentMsnSound::Slot25)
void MAComponentMsnSound::stop() {
    if (m_handle == 0)
        return;
    ChatterBox::get()->stopEvent(m_handle); // MA 0x000d2220, MA 0x000d1290
    m_handle = 0;
}

// MA 0x000adc60 (named maybe_MAComponentMsnSound::Slot26)
bool MAComponentMsnSound::isPlaying() const {
    if (m_handle == 0)
        return false;
    return ChatterBox::get()->isEventPlaying(m_handle); // MA 0x000d2220, MA 0x000d12f0
}

} // namespace ma::game
