#include "game/mission/actions/MAActionSound.h"

#include "core/Math.h"
#include "game/audio/ChatterBox.h"
#include "game/mission/actions/MAAction.h"
#include "game/player/GameOptions.h"
#include "game/world/Game.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

namespace {
std::vector<std::uint32_t> g_interruptible; // 0x389168 (begin, end 0x38916c, capacity 0x389170)

std::string upToNul(const std::string& s) {
    return s.substr(0, s.find('\0'));
}
} // namespace

// MA 0x0016ce60 MAActionSound::MAActionSound
MAActionSound::MAActionSound() {
    markAsSubclass();
}

// MA 0x0016cf40 MAActionSound::Create
std::unique_ptr<MoeEntity> MAActionSound::create() {
    return std::make_unique<MAActionSound>();
}

// MA 0x0016cff0 (scalar deleting), MA 0x0016cee0 (the destructor)
MAActionSound::~MAActionSound() = default;

// MA 0x0016d140 (named maybe_MAActionSound::PostLoad)
bool MAActionSound::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_soundEvent.empty())
        return true;
    if (!(ChatterBox::get())->hasEvent((m_soundEvent.c_str()))) // MA 0x000d1670
        return true;
    error = "Sound event not available '";
    error += m_soundEvent;
    error += "'";
    return false;
}

// MA 0x0016cca0
const char* MAActionSound::typeName() const {
    return "Action Sound";
}

// MA 0x0016d0d0 MAActionSound::CopyFrom. OpenMA: from an MAActionSound only
// (the original reads src's fields unchecked).
void MAActionSound::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(engine::classId("MAActionSound"))) {
        const auto& s = static_cast<const MAActionSound&>(src);
        if (&s != this)
            m_soundEvent = s.m_soundEvent;
        if (!keepIdentity) {
            m_interruptible = s.m_interruptible;
            m_interrupts = s.m_interrupts;
            m_stopsMusic = s.m_stopsMusic;
        }
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016cc90 MAActionSound::GetClassInfo
const moe::ClassInfo* MAActionSound::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionSound");
    return info;
}

// MA 0x0016ce10 MAActionSound::StopInterruptibleSounds
void MAActionSound::stopInterruptibleSounds() {
    for (const std::uint32_t handle : g_interruptible)
        ChatterBox::get()->stopEvent(handle); // MA 0x000d2220, 0x000d1290 // MA 0x000d2220, 0x000d1290
    g_interruptible.clear();
}

const std::vector<std::uint32_t>& MAActionSound::interruptibleSounds() {
    return g_interruptible;
}

// OpenMA (see the header).
void MAActionSound::forgetInterruptibleSounds() {
    g_interruptible.clear();
}

// MA 0x0016d010 MAActionSound::Execute
void MAActionSound::perform(MoeEntity* /*source*/) {
    if (m_soundEvent.empty())
        return;
    if (m_interrupts)
        stopInterruptibleSounds();
    if (m_stopsMusic) {
        // MA 0x000e5620 GameOptions::Get (+0x124 the Game), MA 0x000cbdc0
        // Game's music controller, MA 0x00181570 MusicController::SetEnabled.
        // OpenMA: nothing while the game options (unit G03) are pending.
        if (Game* game = GameOptions::get().game())
            (game->musicController())->setEnabled(false); // MA 0x00181570
    }
    const std::uint32_t handle = ChatterBox::get()->playEvent((m_soundEvent.c_str()), nullptr, 0);
    if (m_interruptible)
        g_interruptible.push_back(handle);
}

// MA 0x0016d2e0 MAActionSound::SaveProperties. The name's Variant is made by
// MA 0x0002bb70 from its characters (up to the first NUL).
bool MAActionSound::saveProperties(moe::PropertyBag& bag) {
    bag.set("SoundEvent", Variant::makeString(m_soundEvent.c_str()));
    bag.set("InterruptableSound", Variant::makeInt32(m_interruptible ? 1 : 0));
    bag.set("InterruptsOtherSound", Variant::makeInt32(m_interrupts ? 1 : 0));
    bag.set("StopsMusic", Variant::makeInt32(m_stopsMusic ? 1 : 0));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016d570 MAActionSound::LoadProperties. Unlike the other actions, the
// three flags' defaults are constants (1, 1 and 0, the constructor's values),
// not the members' current values: a missing key resets the flag.
bool MAActionSound::loadProperties(const moe::PropertyBag& bag) {
    m_soundEvent = upToNul(bag.get("SoundEvent", Variant::makeString(m_soundEvent.c_str())).asString());
    m_interruptible = bag.get("InterruptableSound", Variant::makeInt32(1)).asInt32() != 0;
    m_interrupts = bag.get("InterruptsOtherSound", Variant::makeInt32(1)).asInt32() != 0;
    m_stopsMusic = bag.get("StopsMusic", Variant::makeInt32(0)).asInt32() != 0;
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
