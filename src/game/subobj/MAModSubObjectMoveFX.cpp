#include "game/subobj/MAModSubObjectMoveFX.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "game/mission/ResourceCache.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using engine::SceneNode;
using moe::Variant;

namespace {

// A string property as the original copies it: up to its first NUL.
std::string cString(const std::string& s) {
    return s.substr(0, s.find('\0'));
}

} // namespace

// MA 0x001495f0 MAModSubObjectMoveFX::MAModSubObjectMoveFX
MAModSubObjectMoveFX::MAModSubObjectMoveFX() = default;

// MA 0x00149720 MAModSubObjectMoveFX::Create
std::unique_ptr<MoeEntity> MAModSubObjectMoveFX::create() {
    return std::make_unique<MAModSubObjectMoveFX>();
}

// MA 0x001497d0 (scalar deleting), MA 0x001496a0 (the destructor), the
// listener's MA 0x00149690
MAModSubObjectMoveFX::~MAModSubObjectMoveFX() = default;

// MA 0x001497f0 (unnamed)
bool MAModSubObjectMoveFX::validate(void* context, std::string& error) {
    if (!MAModSubObject::validate(context, error)) // MA 0x00170970
        return false;
    return effectFileExists(m_effectFile, error);
}

// MA 0x00149420 MAModSubObjectMoveFX::Start
bool MAModSubObjectMoveFX::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    m_playing = false;
    (void)World::get(); // MA 0x000cb000; its +0x28 (MA 0x000c6eb0) is read and dropped
    if (!m_effect && !m_effectFile.empty()) {
        m_effect = World::get().resourceCache()->instantiateEffect(m_effectFile); // MA 0x000fc680
        if (!m_effect)
            return false;
        m_effect->setName(m_effectFile); // MA 0x0004e740
    }
    if (m_effect) {
        m_effect->setPosition(Vec3{0.0f, 0.0f, 0.0f}); // slot 12 (+0x30)
        if (SceneNode* bound = node())                 // slot 29
            bound->addChild(m_effect);                 // slot 1 (+0x04)
        else
            (void)target();                               // MA 0x002139d0 (dropped)
        engine::mgfx::SceneNode::from(m_effect)->start(); // MA 0x0020e340
    }
    // OpenMA: only an effect is marked (the original calls through a null
    // effect when it has none).
    if (!MoeEntityLibrary::editorMode() && m_effect)
        engine::mgfx::SceneNode::from(m_effect)->markStopped(); // MA 0x0020e500
    m_lastPosition = Vec3{0.0f, 0.0f, 0.0f};
    return true;
}

// MA 0x00142b20 (the body of MASubObjRespondEffect::OnRemove)
void MAModSubObjectMoveFX::onRemove() {
    MAModSubObject::onRemove(); // MA 0x001226b0
    if (m_enabled && m_effect) {
        (void)World::get().sceneMgr(); // MA 0x000cb000, MA 0x0002fba0 (dropped)
        m_effect->destroyTree();       // slot 4 (+0x10)
        m_effect = nullptr;
    }
}

// MA 0x00149520 MAModSubObject::PrecacheEffect
bool MAModSubObjectMoveFX::preActivate() {
    return precacheEffect(m_effectFile);
}

// MA 0x001498c0 (unnamed). OpenMA: the file is taken from a
// MAModSubObjectMoveFX only (the original asks, ignores the answer and reads
// src's +0xe4 whatever src is).
void MAModSubObjectMoveFX::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectMoveFX")) && &src != this)
        m_effectFile = static_cast<const MAModSubObjectMoveFX&>(src).m_effectFile;
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x00149340 MAModSubObjectMoveFX::GetClassInfo
const moe::ClassInfo* MAModSubObjectMoveFX::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectMoveFX");
    return info;
}

// MA 0x001493b0 (unnamed)
const char* MAModSubObjectMoveFX::targetLabel() const {
    return "Moving Effect";
}

// MA 0x00149680 (unnamed)
const char* MAModSubObjectMoveFX::helpText() const {
    return "Plays an effect when the subobject collides with the terrain";
}

// MA 0x001493c0 MAModSubObjectMoveFX::Update
bool MAModSubObjectMoveFX::isActiveNow() {
    if (!m_effect)
        return true;
    if (isMoving() && !m_playing) {                                         // slot 30 (+0x78)
        engine::mgfx::SceneNode::from(m_effect)->triggerEvent(kEventStart); // MA 0x0020e330
        m_playing = true;
        return true;
    }
    if (m_playing) {
        engine::mgfx::SceneNode::from(m_effect)->triggerEvent(kEventStop); // MA 0x0020e330
        m_playing = false;
    }
    return true;
}

// MA 0x00149570 (unnamed). The squares are summed as (dz^2 + dx^2) + dy^2
// and rounded to float for Math::SqrtClamped; the comparison with 0 is
// ordered (NaN is not moving).
bool MAModSubObjectMoveFX::isMoving() {
    if (MoeEntityLibrary::editorMode())
        return true;
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return false;
    const Vec3 at = bound->worldPosition(); // MA 0x0004c900
    const X87 dx = X87(at.x) - X87(m_lastPosition.x);
    const X87 dy = X87(at.y) - X87(m_lastPosition.y);
    const X87 dz = X87(at.z) - X87(m_lastPosition.z);
    m_lastPosition = at;
    const float lengthSquared = static_cast<float>((dz * dz + dx * dx) + dy * dy);
    return math::sqrtClamped(lengthSquared) > 0.0; // MA 0x001f5c80, 0x002e83ac (0.0f)
}

// MA 0x00149910 MAModSubObjectMoveFX::SaveProperties
bool MAModSubObjectMoveFX::saveProperties(moe::PropertyBag& bag) {
    bag.set("EffectFile", Variant::makeString(m_effectFile));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x001499d0 MAModSubObjectMoveFX::LoadProperties
bool MAModSubObjectMoveFX::loadProperties(const moe::PropertyBag& bag) {
    m_effectFile = cString(bag.get("EffectFile", Variant::makeString(m_effectFile)).asString());
    return MAModSubObject::loadProperties(bag);
}

} // namespace ma::game
