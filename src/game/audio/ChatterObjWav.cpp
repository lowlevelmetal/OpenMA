#include "game/audio/ChatterObjWav.h"

#include "engine/bootstrap/Registry.h"
#include "game/audio/ChatterObjEvent.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using moe::Variant;

// MA 0x0017d820 ChatterObjWav::ChatterObjWav
ChatterObjWav::ChatterObjWav() {
    setFlags(flags() | 0x11);
}

// MA 0x0017d920 ChatterObjWav::Create
std::unique_ptr<engine::RuntimeObj> ChatterObjWav::create() {
    chatterObjHeap();
    return std::make_unique<ChatterObjWav>();
}

std::uint32_t ChatterObjWav::staticClassId() {
    static const std::uint32_t id = engine::classId("ChatterObjWav");
    return id;
}

// MA 0x0017d650 ChatterObjWav::GetRuntimeClass
const moe::ClassInfo& ChatterObjWav::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("ChatterObjWav");
    return info;
}

// MA 0x0017dd90 ChatterObjWav::LoadProperties
bool ChatterObjWav::loadProperties(const moe::DBPropertyBag& bag) {
    // MA 0x0002c950 makes the default: a string Variant of the current path.
    // The original assigns the C string, so the path ends at its first NUL.
    const std::string path = bag.get("WavFile", Variant::makeString(m_path)).asString();
    m_path = path.substr(0, path.find('\0'));
    m_source = bag.get("SoundSource", Variant::makeInt32(m_source)).asInt32();
    m_volumeType = bag.get("VolumeType", Variant::makeInt32(m_volumeType)).asInt32();
    m_looping = bag.get("SoundLooping", Variant::makeInt32(m_looping ? 1 : 0)).asInt32() != 0;
    m_startTime = bag.get("Start Time", Variant::makeFloat(m_startTime)).asFloat();
    m_lfe = bag.get("LFE Effect", Variant::makeBool(m_lfe)).asBool();
    m_localized = bag.get("Localized", Variant::makeBool(m_localized)).asBool();
    return DBNode::loadProperties(bag);
}

// MA 0x0017e100 ChatterObjWav::SaveProperties
bool ChatterObjWav::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("WavFile", Variant::makeString(m_path));
    bag.set("SoundSource", Variant::makeInt32(m_source));
    bag.set("VolumeType", Variant::makeInt32(m_volumeType));
    bag.set("SoundLooping", Variant::makeInt32(m_looping ? 1 : 0));
    bag.set("Start Time", Variant::makeFloat(m_startTime));
    bag.set("LFE Effect", Variant::makeBool(m_lfe));
    bag.set("Localized", Variant::makeBool(m_localized));
    return DBNode::saveProperties(bag);
}

// MA 0x0017d7d0 ChatterObjWav::IsValidChild
bool ChatterObjWav::isValidChild(engine::DBNode* child) {
    if (child == nullptr)
        return false;
    return child->isKindOf(ChatterObjEvent::staticClassId()) || child->isKindOf(staticClassId());
}

} // namespace ma::game
