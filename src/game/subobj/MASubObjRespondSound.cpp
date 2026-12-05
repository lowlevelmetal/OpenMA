#include "game/subobj/MASubObjRespondSound.h"

#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "game/subobj/G22Pending.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG22;
using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x00143640 MASubObjRespondSound::MASubObjRespondSound
MASubObjRespondSound::MASubObjRespondSound() = default;

// MA 0x00143760 MASubObjRespondSound::Create
std::unique_ptr<MoeEntity> MASubObjRespondSound::create() {
    return std::make_unique<MASubObjRespondSound>();
}

// MA 0x00143810 (scalar deleting), MA 0x001436f0 (the destructor), the
// listener's MA 0x001436e0
MASubObjRespondSound::~MASubObjRespondSound() = default;

// MA 0x001647d0 MAModSubObject::ResolveTemplate
bool MASubObjRespondSound::validate(void* context, std::string& error) {
    return MAModSubObject::validate(context, error); // MA 0x00170970
}

// MA 0x001433d0 (unnamed)
const char* MASubObjRespondSound::typeName() const {
    return "MASubObjRespondSound";
}

// MA 0x00143510 MAModSubObject::ResetShared
bool MASubObjRespondSound::activate() {
    return MAModSubObject::activate(); // MA 0x00122440
}

// MA 0x001433a0 (unnamed)
void MASubObjRespondSound::onRemove() {
    if (m_voice) {
        pending::SoundVoice_Release(m_voice, 0);
        m_voice = nullptr;
    }
    MAModSubObject::onRemove(); // MA 0x001226b0
}

// MA 0x00143aa0 (unnamed). OpenMA: the fields are taken from a
// MASubObjRespondSound only (the original asks, ignores the answer and reads
// src's fields whatever src is).
void MASubObjRespondSound::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MASubObjRespondSound"))) {
        const auto& m = static_cast<const MASubObjRespondSound&>(src);
        if (&m != this)
            m_soundResource = m.m_soundResource;
        m_minDist = m.m_minDist;
        m_maxDist = m.m_maxDist;
        m_overrideDist = m.m_overrideDist;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x00143390 MASubObjRespondSound::GetClassInfo
const moe::ClassInfo* MASubObjRespondSound::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MASubObjRespondSound");
    return info;
}

// MA 0x00143980 (unnamed): the static string 0x388ee4.
const char* MASubObjRespondSound::targetLabel() const {
    static std::string label;
    return respondLabel(label, "<Response> Sound: ", m_respondState);
}

// MA 0x001436d0 (unnamed)
const char* MASubObjRespondSound::helpText() const {
    return "Plays a sound during a response from a game state";
}

// MA 0x001435c0 (unnamed)
bool MASubObjRespondSound::isActiveNow() {
    if (m_respondState != kRespondNone && !isActivated())
        return true;
    if (!m_stopped && m_voice) {
        if (!pending::SoundVoice_IsPlaying(m_voice))
            deactivateRespond(); // slot 26
        if (SceneNode* bound = node())
            pending::SoundVoice_SetPosition(m_voice, bound->worldPosition()); // MA 0x0004c900
    }
    return true;
}

// MA 0x001434a0 (unnamed)
void MASubObjRespondSound::activateRespond() {
    MoeEntitySubModifier::activateRespond(); // MA 0x00214430
    if (m_voice) {
        m_stopped = false;
        pending::SoundVoice_Play(m_voice);
        return;
    }
    deactivateRespond(); // slot 26
}

// MA 0x001434d0 (unnamed)
void MASubObjRespondSound::deactivateRespond() {
    m_stopped = false;
}

// MA 0x001434e0 (unnamed)
bool MASubObjRespondSound::isDone() {
    return !isActivated() || m_stopped; // MA 0x00214450
}

// MA 0x00143b20 MASubObjRespondSound::SaveProperties
bool MASubObjRespondSound::saveProperties(moe::PropertyBag& bag) {
    bag.set("SoundResource", Variant::makeString(m_soundResource));
    bag.set("SoundMinDist", Variant::makeFloat(m_minDist));
    bag.set("SoundMaxDist", Variant::makeFloat(m_maxDist));
    bag.set("SoundOverrideDist", Variant::makeInt32(m_overrideDist ? 1 : 0));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x00143db0 MASubObjRespondSound::LoadProperties: the string up to its
// first NUL; the floats stored from the x87 return.
bool MASubObjRespondSound::loadProperties(const moe::PropertyBag& bag) {
    const std::string name = bag.get("SoundResource", Variant::makeString(m_soundResource)).asString();
    m_soundResource = name.substr(0, name.find('\0'));
    m_minDist = bag.get("SoundMinDist", Variant::makeFloat(m_minDist)).asFloat();
    m_maxDist = bag.get("SoundMaxDist", Variant::makeFloat(m_maxDist)).asFloat();
    m_overrideDist = bag.get("SoundOverrideDist", Variant::makeInt32(m_overrideDist ? 1 : 0)).asInt32() != 0;
    return MAModSubObject::loadProperties(bag);
}

} // namespace ma::game
