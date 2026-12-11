#include "game/subobj/MAModSubObjectBlink.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x00161890 MAModSubObjectBlink::MAModSubObjectBlink
MAModSubObjectBlink::MAModSubObjectBlink() = default;

// MA 0x00161a90 MAModSubObjectBlink::Create
std::unique_ptr<MoeEntity> MAModSubObjectBlink::create() {
    return std::make_unique<MAModSubObjectBlink>();
}

// MA 0x00161b40 (scalar deleting), MA 0x00161900 (the destructor), the
// listener's MA 0x00161a80
MAModSubObjectBlink::~MAModSubObjectBlink() = default;

// MA 0x00161930 (unnamed)
const char* MAModSubObjectBlink::typeName() const {
    return "MAModSubObjectBlink";
}

// MA 0x00161b60 MAModSubObjectBlink::Reset
bool MAModSubObjectBlink::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    GameRandom& random = GameRandom::get(); // MA 0x000c74a0
    m_on = false;
    m_firstTime = 0;
    m_lastToggle = 0;
    const std::uint32_t extra = m_randOffset != 0 ? random.randMod(m_randOffset) : 0; // MA 0x001f70a0
    m_wait = m_offset + extra;
    if (SceneNode* bound = node())  // slot 29
        bound->setVisible(m_on, 1); // MA 0x0004c180
    return true;
}

// MA 0x00161a10 (unnamed). OpenMA: the fields are taken from a
// MAModSubObjectBlink only (the original asks, ignores the answer and reads
// src's fields whatever src is).
void MAModSubObjectBlink::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectBlink"))) {
        const auto& m = static_cast<const MAModSubObjectBlink&>(src);
        m_offTime = m.m_offTime;
        m_onTime = m.m_onTime;
        m_offset = m.m_offset;
        m_randOffset = m.m_randOffset;
        m_onWhenDisabled = m.m_onWhenDisabled;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x00161880 MAModSubObjectBlink::GetClassInfo
const moe::ClassInfo* MAModSubObjectBlink::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectBlink");
    return info;
}

// MA 0x00161a00 (unnamed)
const char* MAModSubObjectBlink::targetLabel() const {
    return "Blink - Node";
}

// MA 0x00161d80 MAModSubObjectBlink::Update
bool MAModSubObjectBlink::isActiveNow() {
    const std::uint32_t now = engine::gameTimer().gameTimeMs(); // 0x364608
    if (m_firstTime == 0)
        m_firstTime = now;
    if (now - m_firstTime < m_wait)
        return true;
    const std::uint32_t since = now - m_lastToggle;
    if (m_on ? since <= m_onTime : since <= m_offTime)
        return true;
    m_lastToggle = now;
    m_on = !m_on;
    if (SceneNode* bound = node())  // slot 29
        bound->setVisible(m_on, 1); // MA 0x0004c180
    return true;
}

// MA 0x00161e10 MAModSubObjectBlink::SaveProperties
bool MAModSubObjectBlink::saveProperties(moe::PropertyBag& bag) {
    bag.set("Blink Off Time", Variant::makeUInt32(m_offTime));
    bag.set("Blink On Time", Variant::makeUInt32(m_onTime));
    bag.set("Blink Offset", Variant::makeUInt32(m_offset));
    bag.set("Blink Rand Offset", Variant::makeUInt32(m_randOffset));
    bag.set("BlinkOnWhenDisabled", Variant::makeInt32(m_onWhenDisabled ? 1 : 0));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00162150 MAModSubObjectBlink::LoadProperties
bool MAModSubObjectBlink::loadProperties(const moe::PropertyBag& bag) {
    m_offTime = bag.get("Blink Off Time", Variant::makeUInt32(m_offTime)).asUInt32();
    m_onTime = bag.get("Blink On Time", Variant::makeUInt32(m_onTime)).asUInt32();
    m_offset = bag.get("Blink Offset", Variant::makeUInt32(m_offset)).asUInt32();
    m_randOffset = bag.get("Blink Rand Offset", Variant::makeUInt32(m_randOffset)).asUInt32();
    m_onWhenDisabled =
        bag.get("BlinkOnWhenDisabled", Variant::makeInt32(m_onWhenDisabled ? 1 : 0)).asInt32() != 0;
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

} // namespace ma::game
