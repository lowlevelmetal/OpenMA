#include "game/subobj/MAModSubObjectSound.h"

#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "engine/sound/SoundVoice.h"
#include "game/entity/MACorporal.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x00164a90 MAModSubObjectSound::MAModSubObjectSound
MAModSubObjectSound::MAModSubObjectSound() = default;

// MA 0x00164bd0 MAModSubObjectSound::Create
std::unique_ptr<MoeEntity> MAModSubObjectSound::create() {
    return std::make_unique<MAModSubObjectSound>();
}

// MA 0x00164c80 (scalar deleting), MA 0x00164b60 (the destructor), the
// listener's MA 0x00164b50
MAModSubObjectSound::~MAModSubObjectSound() = default;

// MA 0x001647f0 (unnamed)
const char* MAModSubObjectSound::typeName() const {
    return "MAModSubObjectSound";
}

// MA 0x001647a0 (unnamed)
void MAModSubObjectSound::onRemove() {
    if (m_voice) {
        m_voice->release(0); // MA 0x00030340
        m_voice = nullptr;
    }
    MAModSubObject::onRemove(); // MA 0x001226b0
}

// MA 0x00164e60 (unnamed). OpenMA: the fields are taken from a
// MAModSubObjectSound only (the original asks, ignores the answer and reads
// src's fields whatever src is).
void MAModSubObjectSound::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectSound"))) {
        const auto& m = static_cast<const MAModSubObjectSound&>(src);
        if (&m != this)
            m_soundResource = m.m_soundResource;
        m_minDist = m.m_minDist;
        m_maxDist = m.m_maxDist;
        m_overrideDist = m.m_overrideDist;
        m_loop = m.m_loop;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x00164790 MAModSubObjectSound::GetClassInfo
const moe::ClassInfo* MAModSubObjectSound::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectSound");
    return info;
}

// MA 0x001648d0 (unnamed)
const char* MAModSubObjectSound::targetLabel() const {
    return "Sound Node";
}

// MA 0x00164b40 (unnamed)
const char* MAModSubObjectSound::helpText() const {
    return "Plays a sound at the sub object's position";
}

// MA 0x001648e0 MAModSubObjectSound::Update
bool MAModSubObjectSound::isActiveNow() {
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    if (m_firstFrame)
        m_firstFrame = false;
    if (m_voice) {
        const Vec3 position = bound->worldPosition(); // MA 0x0004c900, copied
        m_voice->setPosition(position);               // MA 0x00030900
        if (!m_played) {
            m_voice->play(); // MA 0x00030130
            m_played = true;
        }
    }
    return true;
}

// MA 0x00164a30 (named maybe_MAModSubObjectSound::ShouldRun)
bool MAModSubObjectSound::shouldRun() {
    if (!m_enabled) // +0x94
        return false;
    MoeEntity* t = target();
    if (t && m_warningLevel != 0 && t->isKindOf(classId("MACorporal"))) { // 0x387df4
        // MACorporal slot 26 (+0x68). OpenMA: a stand-in of a corporal class
        // not ported yet answers 0.
        MACorporal* corporal = asCorporal(t);
        const std::int32_t level = corporal != nullptr ? corporal->slot26() : 0;
        return level == m_warningLevel;
    }
    return true;
}

// MA 0x00164ef0 MAModSubObjectSound::SaveProperties
bool MAModSubObjectSound::saveProperties(moe::PropertyBag& bag) {
    bag.set("SoundResource", Variant::makeString(m_soundResource));
    bag.set("SoundMinDist", Variant::makeFloat(m_minDist));
    bag.set("SoundMaxDist", Variant::makeFloat(m_maxDist));
    bag.set("SoundOverrideDist", Variant::makeInt32(m_overrideDist ? 1 : 0));
    bag.set("SoundLoop", Variant::makeInt32(m_loop ? 1 : 0));
    bag.set("Delay", Variant::makeUInt32(m_startTime)); // the StartTime (+0x74), not +0xfc
    return MAModSubObject::saveProperties(bag);         // MA 0x00122dd0
}

// MA 0x001652b0 MAModSubObjectSound::LoadProperties. The name is copied up to
// its first NUL (the original assigns the C string).
bool MAModSubObjectSound::loadProperties(const moe::PropertyBag& bag) {
    const std::string name = bag.get("SoundResource", Variant::makeString(m_soundResource)).asString();
    m_soundResource = name.substr(0, name.find('\0'));
    m_minDist = bag.get("SoundMinDist", Variant::makeFloat(m_minDist)).asFloat();
    m_maxDist = bag.get("SoundMaxDist", Variant::makeFloat(m_maxDist)).asFloat();
    m_overrideDist = bag.get("SoundOverrideDist", Variant::makeInt32(m_overrideDist ? 1 : 0)).asInt32() != 0;
    m_loop = bag.get("SoundLoop", Variant::makeInt32(m_loop ? 1 : 0)).asInt32() != 0;
    m_delay = bag.get("Delay", Variant::makeUInt32(m_delay)).asUInt32();
    const bool parent = MAModSubObject::loadProperties(bag); // MA 0x00122fe0
    if (m_delay != 0) {
        m_startTime = m_delay;
        m_timingFlags |= kUseStartTime;
    }
    return parent;
}

} // namespace ma::game
