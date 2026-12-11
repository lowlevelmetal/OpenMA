#include "game/subobj/MAModSubObjectEffect.h"

#include "core/Math.h"
#include "core/Random.h"
#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/fx/Emitter.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/fx/Sequencer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/SceneNode.h"
#include "game/mission/ResourceCache.h"
#include "game/world/Game.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "game/world/environment/MAEnvironment.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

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

// MA 0x00120f40 MAModSubObjectEffect::MAModSubObjectEffect
MAModSubObjectEffect::MAModSubObjectEffect() = default;

// MA 0x001210a0 MAModSubObjectEffect::Create
std::unique_ptr<MoeEntity> MAModSubObjectEffect::create() {
    return std::make_unique<MAModSubObjectEffect>();
}

// MA 0x00121150 MAModSubObjectEffect::`scalar deleting dtor', MA 0x00121030
// MAModSubObjectEffect::~MAModSubObjectEffect (the listener's MA 0x00121010)
MAModSubObjectEffect::~MAModSubObjectEffect() = default;

// MA 0x00121170 MAModSubObjectEffect::ResolveTemplate. OpenMA: File::Exists
// asks the file manager singleton (MA 0x00026790 FileManager::Get), which the
// vfs foundation does not have yet; without one the check passes (the
// original would ask the host's drive).
bool MAModSubObjectEffect::validate(void* context, std::string& error) {
    if (!MAModSubObject::validate(context, error)) // MA 0x00170970
        return false;
    return effectFileExists(m_effectFile, error);
}

// MA 0x00120780 (unnamed)
const char* MAModSubObjectEffect::typeName() const {
    return "MAModSubObjectEffect";
}

// MA 0x00120710 MAModSubObjectEffect::Reset
bool MAModSubObjectEffect::activate() {
    if (!MAModSubObject::activate())
        return false;
    m_state = 0;
    node();
    m_state |= kStartPending;
    if (m_deadTimeMax != 0 || m_deadTimeMin != 0 || m_aliveTimeMin != 0 || m_aliveTimeMax != 0)
        m_state |= kLooping;
    return true;
}

// MA 0x00120b70 MAModSubObjectEffect::OnRemove. The World's scene manager
// (+0x14, MA 0x0002fba0) is read first and dropped.
void MAModSubObjectEffect::onRemove() {
    if (m_enabled && m_effect) {
        if (MoeEntityLibrary::editorMode() || m_kill || (m_state & kStarted) == 0 || game_state::unloading())
            engine::mgfx::SceneNode::from(m_effect)->markStopped(); // MA 0x0020e500
        m_effect->destroyTree();                                    // slot 4 (+0x10)
        m_effect = nullptr;
    }
    MAModSubObject::onRemove(); // MA 0x001226b0
}

// MA 0x00149520 MAModSubObject::PrecacheEffect
bool MAModSubObjectEffect::preActivate() {
    return precacheEffect(m_effectFile);
}

// MA 0x00121470 MAModSubObjectEffect::CopyFrom. OpenMA: the fields are taken
// from an effect modifier only (the original asks whether src is one,
// ignores the answer and reads its fields whatever it is).
void MAModSubObjectEffect::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectEffect"))) {
        const auto& m = static_cast<const MAModSubObjectEffect&>(src);
        if (&m != this)
            m_effectFile = m.m_effectFile;
        m_offset = m.m_offset;
        m_startTimeKey = m.m_startTimeKey;
        m_rainOnly = m.m_rainOnly;
        m_kill = m.m_kill;
        m_aliveTimeMin = m.m_aliveTimeMin;
        m_aliveTimeMax = m.m_aliveTimeMax;
        m_deadTimeMin = m.m_deadTimeMin;
        m_deadTimeMax = m.m_deadTimeMax;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x00120700 MAModSubObjectEffect::GetClassInfo
const moe::ClassInfo* MAModSubObjectEffect::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectEffect");
    return info;
}

// MA 0x00120960 (named MAModSubObjectEffect::GetTypeName)
const char* MAModSubObjectEffect::targetLabel() const {
    return "EFX - Node";
}

// MA 0x00120e70 MAModSubObjectEffect::Update. Before the memory check the
// original reads the World's +0x28 (MA 0x000c6eb0) and drops it.
bool MAModSubObjectEffect::isActiveNow() {
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    if ((m_state & kStartPending) != 0) {
        // The free memory sampled each frame (0x33d8b4), compared signed.
        if (static_cast<std::int32_t>(engine::mem::availablePhysicalMemory()) < kMinFreeMemory)
            return false;
        if (!ensureEffect())
            return false;
        attachEffect();
    }
    if (!m_effect)
        return true;
    if (m_rainOnly) {
        if (!checkRain())
            return true;
        applyRainIntensity();
    }
    if ((m_state & kStartPending) != 0) {
        m_state &= ~kStartPending;
        startEffect();
    }
    if ((m_state & kLooping) != 0)
        updateLoop();
    if (!MoeEntityLibrary::editorMode() && engine::mgfx::SceneNode::from(m_effect)->isFinished())
        setPendingDelete(true);
    return true;
}

// MA 0x00121530 MAModSubObjectEffect::SaveProperties
bool MAModSubObjectEffect::saveProperties(moe::PropertyBag& bag) {
    bag.set("EffectFile", Variant::makeString(m_effectFile));
    bag.set("Offset", Variant::makeVec3(m_offset));
    bag.set("StartTime", Variant::makeUInt32(m_startTimeKey));
    bag.set("Delay", Variant::makeUInt32(m_startTime)); // the schedule's StartTime (+0x74)
    bag.set("RainOnly", Variant::makeInt32(m_rainOnly ? 1 : 0));
    bag.set("Kill", Variant::makeInt32(m_kill ? 1 : 0));
    bag.set("AliveTimeMin", Variant::makeUInt32(m_aliveTimeMin));
    bag.set("AliveTimeMax", Variant::makeUInt32(m_aliveTimeMax));
    bag.set("DeadTimeMin", Variant::makeUInt32(m_deadTimeMin));
    bag.set("DeadTimeMax", Variant::makeUInt32(m_deadTimeMax));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x00121b50 MAModSubObjectEffect::LoadProperties. The answer is the
// parent's (nothing reads it).
bool MAModSubObjectEffect::loadProperties(const moe::PropertyBag& bag) {
    m_effectFile = cString(bag.get("EffectFile", Variant::makeString(m_effectFile)).asString());
    m_offset = bag.get("Offset", Variant::makeVec3(m_offset)).asVec3();
    m_startTimeKey = bag.get("StartTime", Variant::makeUInt32(m_startTimeKey)).asUInt32();
    m_delay = bag.get("Delay", Variant::makeUInt32(m_delay)).asUInt32();
    m_rainOnly = bag.get("RainOnly", Variant::makeInt32(m_rainOnly ? 1 : 0)).asInt32() != 0;
    m_kill = bag.get("Kill", Variant::makeInt32(m_kill ? 1 : 0)).asInt32() != 0;
    m_aliveTimeMin = bag.get("AliveTimeMin", Variant::makeUInt32(m_aliveTimeMin)).asUInt32();
    m_aliveTimeMax = bag.get("AliveTimeMax", Variant::makeUInt32(m_aliveTimeMax)).asUInt32();
    m_deadTimeMin = bag.get("DeadTimeMin", Variant::makeUInt32(m_deadTimeMin)).asUInt32();
    m_deadTimeMax = bag.get("DeadTimeMax", Variant::makeUInt32(m_deadTimeMax)).asUInt32();
    const bool parent = MAModSubObject::loadProperties(bag);
    if (m_delay != 0) {
        m_startTime = m_delay;
        m_timingFlags |= kUseStartTime;
    }
    return parent;
}

// MA 0x00120970 MAModSubObjectEffect::CheckRain
bool MAModSubObjectEffect::checkRain() {
    if ((m_state & kRainStarted) != 0)
        return true;
    // The weather globals 0x387d0d, 0x387d10 and 0x387d0c (MAEnvironment).
    if (MAEnvironment::precipEnabledGlobal() && MAEnvironment::precipIntensityGlobal() > kRainThreshold &&
        MAEnvironment::rainEffect()) {
        engine::mgfx::SceneNode::from(m_effect)->setEmissionRate(m_emissionRate); // MA 0x0020e440
        m_state |= kRainStarted;
        return true;
    }
    return false;
}

// MA 0x001209d0 MAModSubObjectEffect::EnsureEffect
bool MAModSubObjectEffect::ensureEffect() {
    if (!m_effect && !m_effectFile.empty()) {
        m_effect = World::get().resourceCache()->instantiateEffect(m_effectFile);
        if (!m_effect)
            return false;
        m_effect->setName(m_effectFile); // MA 0x0004e740
    }
    return true;
}

// MA 0x00120a20 MAModSubObjectEffect::AttachEffect
void MAModSubObjectEffect::attachEffect() {
    if (!m_effect)
        return;
    m_effect->setPosition(m_offset);                                                   // slot 12 (+0x30)
    engine::mgfx::SceneNode::from(m_effect)->setDriftVelocity(Vec3{2.0f, 0.0f, 0.0f}); // MA 0x0020e3f0
    m_emissionRate =
        static_cast<float>(engine::mgfx::SceneNode::from(m_effect)->emissionRate()); // MA 0x0020e4a0
    if (SceneNode* bound = node()) {
        bound->addChild(m_effect); // slot 1 (+0x04)
        return;
    }
    engine::mgfx::SceneNode::from(m_effect)->markStopped(); // MA 0x0020e500
    m_effect->destroyTree();                                // slot 4 (+0x10)
    m_effect = nullptr;
}

// MA 0x00120ae0 MAModSubObjectEffect::StartEffect
void MAModSubObjectEffect::startEffect() {
    m_state |= kStarted | kAlive;
    const std::uint32_t now = engine::gameTimer().gameTimeMs(); // 0x364608
    if (m_aliveTimeMax == 0) {
        m_nextToggle = now;
    } else {
        const std::int32_t wait = GameRandom::get().randRange(static_cast<std::int32_t>(m_aliveTimeMin),
                                                              static_cast<std::int32_t>(m_aliveTimeMax));
        m_nextToggle = static_cast<std::uint32_t>(wait) + now;
    }
    engine::mgfx::SceneNode::from(m_effect)->start(); // MA 0x0020e340
    m_effect->setPosition(m_offset);                  // slot 12 (+0x30)
}

// MA 0x00120d40 MAModSubObjectEffect::UpdateLoop
void MAModSubObjectEffect::updateLoop() {
    const std::uint32_t now = engine::gameTimer().gameTimeMs();
    if (now <= m_nextToggle)
        return;
    if ((m_state & kAlive) != 0) {
        if (m_deadTimeMax == 0) {
            m_nextToggle = now;
        } else {
            const std::int32_t wait = GameRandom::get().randRange(static_cast<std::int32_t>(m_deadTimeMin),
                                                                  static_cast<std::int32_t>(m_deadTimeMax));
            m_nextToggle = static_cast<std::uint32_t>(wait) + now;
        }
        m_state = (m_state & ~kAlive) | kDead;
        engine::mgfx::SceneNode::from(m_effect)->setEmissionRate(0.0f); // MA 0x0020e440
        return;
    }
    if ((m_state & kDead) != 0) {
        m_state = (m_state & ~kDead) | kStartPending;
        engine::mgfx::SceneNode::from(m_effect)->setEmissionRate(m_emissionRate); // MA 0x0020e440
    }
}

// MA 0x00120e10 MAModSubObjectEffect::ApplyRainIntensity
void MAModSubObjectEffect::applyRainIntensity() {
    const float intensity = MAEnvironment::precipIntensityGlobal(); // 0x387d10
    if (engine::mgfx::Sequencer* sequencer = engine::mgfx::SceneNode::from(m_effect)->sequencer()) { // +0x16c
        if (engine::mgfx::Emitter* emitter = sequencer->getEmitter(0)) // MA 0x0005cf90
            emitter->setAlphaOverride(intensity);                      // slot 8, MA 0x002105b0
    }
    engine::mgfx::SceneNode::from(m_effect)->setRainIntensity(intensity); // +0x190
}

} // namespace ma::game
