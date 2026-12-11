#include "game/subobj/MASubObjRespondEffect.h"

#include "core/Math.h"
#include "core/Random.h"
#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/scene/SceneNode.h"
#include "game/mission/ResourceCache.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x00142d60 MASubObjRespondEffect::MASubObjRespondEffect
MASubObjRespondEffect::MASubObjRespondEffect() {
    m_respondCapable = true;
}

// MA 0x00142e70 MASubObjRespondEffect::Create
std::unique_ptr<MoeEntity> MASubObjRespondEffect::create() {
    return std::make_unique<MASubObjRespondEffect>();
}

// MA 0x00142f20 (scalar deleting), MA 0x00142e00 (the destructor), the
// listener's MA 0x00142df0
MASubObjRespondEffect::~MASubObjRespondEffect() = default;

// MA 0x00142f40 (unnamed)
bool MASubObjRespondEffect::validate(void* context, std::string& error) {
    if (!MAModSubObject::validate(context, error)) // MA 0x00170970
        return false;
    return effectFileExists(m_effectFile, error);
}

// MA 0x00142b60 (unnamed)
const char* MASubObjRespondEffect::typeName() const {
    return "MASubObjRespondEffect";
}

// MA 0x00142ba0 (unnamed). The World's +0x28 (MA 0x000c6eb0) is read first
// and dropped; without a bound node the original asks for the target and
// ignores it.
bool MASubObjRespondEffect::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    if (!m_effect && !m_effectFile.empty()) {
        m_effect = World::get().resourceCache()->instantiateEffect(m_effectFile);
        if (!m_effect)
            return false;
        m_effect->setName(m_effectFile); // MA 0x0004e740
    }
    if (m_effect) {
        m_effect->setPosition(Vec3{0.0f, 0.0f, 0.0f}); // slot 12 (+0x30)
        if (SceneNode* bound = node())
            bound->addChild(m_effect); // slot 1 (+0x04)
    }
    return true;
}

// MA 0x00142b20 (unnamed). The World's scene manager (+0x14, MA 0x0002fba0)
// is read before the release and dropped.
void MASubObjRespondEffect::onRemove() {
    MAModSubObject::onRemove(); // MA 0x001226b0
    if (m_enabled && m_effect) {
        m_effect->destroyTree(); // slot 4 (+0x10)
        m_effect = nullptr;
    }
}

// MA 0x00149520 MAModSubObject::PrecacheEffect
bool MASubObjRespondEffect::preActivate() {
    return precacheEffect(m_effectFile);
}

// MA 0x00143190 (unnamed). OpenMA: the file is taken from a
// MASubObjRespondEffect only (the original asks, ignores the answer and reads
// src's +0xe4 whatever src is).
void MASubObjRespondEffect::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MASubObjRespondEffect")) && &src != this)
        m_effectFile = static_cast<const MASubObjRespondEffect&>(src).m_effectFile;
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x00142b10 MASubObjRespondEffect::GetClassInfo
const moe::ClassInfo* MASubObjRespondEffect::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MASubObjRespondEffect");
    return info;
}

// MA 0x00143070 (unnamed): the static string 0x388ec8.
const char* MASubObjRespondEffect::targetLabel() const {
    static std::string label;
    return respondLabel(label, "<Response> Effect: ", m_respondState);
}

// MA 0x00142de0 (unnamed)
const char* MASubObjRespondEffect::helpText() const {
    return "Rotates a sub object in response to a game state";
}

// MA 0x00142b70 (unnamed)
bool MASubObjRespondEffect::isActiveNow() {
    if (m_effect && engine::mgfx::SceneNode::from(m_effect)->isFinished()) {
        m_effect->destroyTree(); // slot 4 (+0x10)
        m_effect = nullptr;
    }
    return true;
}

// MA 0x00142ca0 MASubObjRespondEffect::Respond. OpenMA: the new effect is
// named only when the cache gave one (the original names it regardless, a
// crash on none; the class is in no shipped .mtb file).
void MASubObjRespondEffect::activateRespond() {
    MoeEntitySubModifier::activateRespond(); // MA 0x00214430
    if (!m_effectFile.empty()) {
        m_effect = World::get().resourceCache()->instantiateEffect(m_effectFile);
        if (m_effect)
            m_effect->setName(m_effectFile); // MA 0x0004e740
    }
    if (m_effect) {
        m_effect->setPosition(Vec3{0.0f, 0.0f, 0.0f});                                     // slot 12 (+0x30)
        engine::mgfx::SceneNode::from(m_effect)->setDriftVelocity(Vec3{2.0f, 0.0f, 0.0f}); // MA 0x0020e3f0
        if (SceneNode* bound = node())
            bound->addChild(m_effect);                    // slot 1 (+0x04)
        engine::mgfx::SceneNode::from(m_effect)->start(); // MA 0x0020e340
    }
}

// MA 0x000117e0
void MASubObjRespondEffect::deactivateRespond() {}

// MA 0x001431f0 MASubObjRespondEffect::SaveProperties
bool MASubObjRespondEffect::saveProperties(moe::PropertyBag& bag) {
    bag.set("EffectFile", Variant::makeString(m_effectFile));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x001432b0 MASubObjRespondEffect::LoadProperties: the string up to its
// first NUL.
bool MASubObjRespondEffect::loadProperties(const moe::PropertyBag& bag) {
    const std::string file = bag.get("EffectFile", Variant::makeString(m_effectFile)).asString();
    m_effectFile = file.substr(0, file.find('\0'));
    return MAModSubObject::loadProperties(bag);
}

} // namespace ma::game
