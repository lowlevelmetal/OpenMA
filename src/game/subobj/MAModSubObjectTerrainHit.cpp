#include "game/subobj/MAModSubObjectTerrainHit.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "game/mission/ResourceCache.h"
#include "game/subobj/G25Pending.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG25;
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

// Whether it rains for the RainOnly effects: precipitation on (0x387d0d) and
// its intensity (0x387d10) above 0.15 (ordered).
bool raining() {
    return pending::MAEnvironment_precipEnabled() &&
           pending::MAEnvironment_precipIntensity() > MAModSubObjectTerrainHit::kRainThreshold;
}

} // namespace

// MA 0x001597d0 MAModSubObjectTerrainHit::MAModSubObjectTerrainHit
MAModSubObjectTerrainHit::MAModSubObjectTerrainHit() = default;

// MA 0x00159900 MAModSubObjectTerrainHit::Create
std::unique_ptr<MoeEntity> MAModSubObjectTerrainHit::create() {
    return std::make_unique<MAModSubObjectTerrainHit>();
}

// MA 0x001599b0 (scalar deleting), MA 0x00159880 (the destructor: the vector
// +0x118 and the file freed), the listener's MA 0x00159870
MAModSubObjectTerrainHit::~MAModSubObjectTerrainHit() = default;

// MA 0x001599d0 (unnamed)
bool MAModSubObjectTerrainHit::validate(void* context, std::string& error) {
    if (!MAModSubObject::validate(context, error)) // MA 0x00170970
        return false;
    return effectFileExists(m_effectFile, error);
}

// MA 0x001594d0 MAModSubObjectTerrainHit::Reset. The World's +0x28 (MA
// 0x000c6eb0) is read first and dropped, and so is the target the original
// asks for when there is no node (MA 0x002139d0). OpenMA: without an effect
// nothing is marked stopped (the original marks through the null pointer; the
// shipped trees always name a file).
bool MAModSubObjectTerrainHit::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    m_inContact = false;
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
    }
    if (MoeEntityLibrary::editorMode()) {
        m_rainStarted = true;
    } else {
        if (m_effect)
            engine::mgfx::SceneNode::from(m_effect)->markStopped(); // MA 0x0020e500
        if (m_rainOnly && raining())
            m_rainStarted = true;
    }
    if (m_effect && (!m_rainOnly || m_rainStarted))
        engine::mgfx::SceneNode::from(m_effect)->start(); // MA 0x0020e340
    return true;
}

// MA 0x00142b20 (MASubObjRespondEffect's OnRemove). The World's scene manager
// (+0x14, MA 0x0002fba0) is read before the release and dropped.
void MAModSubObjectTerrainHit::onRemove() {
    MAModSubObject::onRemove(); // MA 0x001226b0
    if (m_enabled && m_effect) {
        m_effect->destroyTree(); // slot 4 (+0x10)
        m_effect = nullptr;
    }
}

// MA 0x00149520 MAModSubObject::PrecacheEffect
bool MAModSubObjectTerrainHit::preActivate() {
    return precacheEffect(m_effectFile);
}

// MA 0x00159b80 MAModSubObjectTerrainHit::CopyFrom. OpenMA: the fields are
// taken from a MAModSubObjectTerrainHit only (the original asks, ignores the
// answer and reads src's fields whatever src is).
void MAModSubObjectTerrainHit::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectTerrainHit"))) {
        const auto& m = static_cast<const MAModSubObjectTerrainHit&>(src);
        if (&m != this)
            m_effectFile = m.m_effectFile;
        m_triggerHeight = m.m_triggerHeight;
        m_effectResetTime = m.m_effectResetTime;
        m_rainOnly = m.m_rainOnly;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x001593b0 MAModSubObjectTerrainHit::GetClassInfo
const moe::ClassInfo* MAModSubObjectTerrainHit::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectTerrainHit");
    return info;
}

// MA 0x001594c0 (unnamed)
const char* MAModSubObjectTerrainHit::targetLabel() const {
    return "Terrain Hit Effect - Node";
}

// MA 0x00149680 (unnamed)
const char* MAModSubObjectTerrainHit::helpText() const {
    return "Plays an effect when the subobject collides with the terrain";
}

// MA 0x001596a0 MAModSubObjectTerrainHit::Update. The node's height is
// compared with the terrain's height + TriggerHeight unrounded (x87),
// ordered: a NaN is out of contact. OpenMA: without a bound node nothing
// happens (the original reads through the null node; an effect only exists
// once Reset ran, and the data always binds).
bool MAModSubObjectTerrainHit::isActiveNow() {
    SceneNode* bound = node(); // slot 29
    if (!m_effect)
        return true;
    engine::mgfx::SceneNode* fx = engine::mgfx::SceneNode::from(m_effect);
    if (m_rainOnly && !m_rainStarted) {
        if (!raining()) {
            fx->triggerEvent(kEventStop); // MA 0x0020e330
            m_inContact = false;
            return true;
        }
        m_rainStarted = true;
    }
    if (!bound)
        return true;
    const Vec3 position = bound->worldPosition(); // MA 0x0004c900
    const X87 threshold = MoeEntityLibrary::editorMode() ? X87(m_triggerHeight)
                                                         : pending::MATerrain_GetHeight(position) +
                                                               X87(m_triggerHeight); // MA 0x000de590
    if (X87(position.y) <= threshold) {
        const std::uint32_t now = engine::gameTimer().gameTimeMs(); // 0x364608
        if (!m_inContact) {
            m_inContact = true;
            fx->triggerEvent(kEventStart);
            m_contactTime = now;
            return true;
        }
        if (m_effectResetTime + m_contactTime < now) // unsigned
            fx->triggerEvent(kEventStop);
        return true;
    }
    fx->triggerEvent(kEventStop);
    m_inContact = false;
    return true;
}

// MA 0x00159bf0 MAModSubObjectTerrainHit::SaveProperties
bool MAModSubObjectTerrainHit::saveProperties(moe::PropertyBag& bag) {
    bag.set("EffectFile", Variant::makeString(m_effectFile));
    bag.set("TriggerHeight", Variant::makeFloat(m_triggerHeight));
    bag.set("EffectResetTime", Variant::makeUInt32(m_effectResetTime));
    bag.set("RainOnly", Variant::makeInt32(m_rainOnly ? 1 : 0));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00159e80 MAModSubObjectTerrainHit::LoadProperties. The answer is the
// parent's (nothing reads it).
bool MAModSubObjectTerrainHit::loadProperties(const moe::PropertyBag& bag) {
    m_effectFile = cString(bag.get("EffectFile", Variant::makeString(m_effectFile)).asString());
    // The original builds TriggerHeight's default from the file's characters
    // (MA 0x0002bb70, the string Variant), not from the height.
    m_triggerHeight = bag.get("TriggerHeight", Variant::makeString(m_effectFile)).asFloat();
    m_effectResetTime = bag.get("EffectResetTime", Variant::makeUInt32(m_effectResetTime)).asUInt32();
    m_rainOnly = bag.get("RainOnly", Variant::makeInt32(m_rainOnly ? 1 : 0)).asInt32() != 0;
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

} // namespace ma::game
