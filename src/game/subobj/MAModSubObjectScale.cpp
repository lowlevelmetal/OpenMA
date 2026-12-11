#include "game/subobj/MAModSubObjectScale.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

namespace {

// The sign turn's factor (0x002e8dc4).
constexpr float kMinusOne = -1.0f;

float turned(float sign) {
    return static_cast<float>(X87(sign) * X87(kMinusOne));
}

} // namespace

// MA 0x0015e1b0 MAModSubObjectScale::MAModSubObjectScale
MAModSubObjectScale::MAModSubObjectScale() = default;

// MA 0x0015e7a0 MAModSubObjectScale::Create
std::unique_ptr<MoeEntity> MAModSubObjectScale::create() {
    return std::make_unique<MAModSubObjectScale>();
}

// MA 0x0015e280 (scalar deleting), MA 0x0015de10 (the destructor), the
// listener's MA 0x0015e1a0
MAModSubObjectScale::~MAModSubObjectScale() = default;

// MA 0x0015de50 MAModSubObjectScale::Reset
bool MAModSubObjectScale::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    m_resetPending = true;
    return true;
}

// MA 0x0015e0b0 MAModSubObjectScale::CopyFrom. OpenMA: the fields are taken
// from a MAModSubObjectScale only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MAModSubObjectScale::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAModSubObjectScale"))) {
        const auto& m = static_cast<const MAModSubObjectScale&>(src);
        m_minScale = m.m_minScale;
        m_maxScale = m.m_maxScale;
        m_scaleDelta = m.m_scaleDelta;
        m_pingPong = m.m_pingPong;
        m_loop = m.m_loop;
        m_curSign = m.m_curSign;
        m_randomModifier = m.m_randomModifier;
        m_useRandom = m.m_useRandom;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x0015de00 MAModSubObjectScale::GetClassInfo
const moe::ClassInfo* MAModSubObjectScale::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectScale");
    return info;
}

// MA 0x0015e0a0 (unnamed)
const char* MAModSubObjectScale::targetLabel() const {
    return "Scale - Node";
}

// MA 0x0015de40 (unnamed)
const char* MAModSubObjectScale::helpText() const {
    return "Scales the sub object over time";
}

// MA 0x0015e850 MAModSubObjectScale::Update. The three steps all run (no
// short cut) and all take MinScale.x as their minimum. With the random
// amounts the x and y draws are stored as floats before the scale is added,
// the z draw stays on the x87 stack.
bool MAModSubObjectScale::isActiveNow() {
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    if (m_captureOriginal) {
        m_captureOriginal = false;
        m_originalScale = bound->scale(); // MA 0x0004c240
    }
    if (m_resetPending) {
        m_resetPending = false;
        bound->setScale(m_originalScale); // slot 14 (+0x38)
        m_scale = m_originalScale;
    }
    const bool atX =
        stepClamp(m_scale.x, m_scaleDelta.x, m_curSign.x, m_minScale.x, m_maxScale.x); // MA 0x0015e750
    const bool atY = stepClamp(m_scale.y, m_scaleDelta.y, m_curSign.y, m_minScale.x, m_maxScale.y);
    const bool atZ = stepClamp(m_scale.z, m_scaleDelta.z, m_curSign.z, m_minScale.x, m_maxScale.z);
    if (atX && atY && atZ) {
        if (m_pingPong) {
            m_curSign.x = turned(m_curSign.x);
            m_curSign.y = turned(m_curSign.y);
            m_curSign.z = turned(m_curSign.z);
        } else if (m_loop) {
            m_scale = m_originalScale;
        }
    }
    if (m_useRandom) {
        GameRandom& random = GameRandom::get();                                    // MA 0x000c74a0
        const float rx = static_cast<float>(random.randFloat(m_randomModifier.x)); // MA 0x001f70e0
        const float ry = static_cast<float>(random.randFloat(m_randomModifier.y));
        const X87 rz = random.randFloat(m_randomModifier.z);
        const Vec3 scale{static_cast<float>(X87(rx) + X87(m_scale.x)),
                         static_cast<float>(X87(ry) + X87(m_scale.y)),
                         static_cast<float>(rz + X87(m_scale.z))};
        bound->setScale(scale); // slot 14 (+0x38)
        return true;
    }
    bound->setScale(m_scale); // slot 14 (+0x38)
    return true;
}

// MA 0x0015ea60 MAModSubObjectScale::SaveProperties
bool MAModSubObjectScale::saveProperties(moe::PropertyBag& bag) {
    bag.set("MinScale", Variant::makeVec3(m_minScale));
    bag.set("MaxScale", Variant::makeVec3(m_maxScale));
    bag.set("ScaleDelta", Variant::makeVec3(m_scaleDelta));
    bag.set("Delay", Variant::makeUInt32(m_startTime)); // the schedule's StartTime (+0x74)
    bag.set("PingPong", Variant::makeInt32(m_pingPong ? 1 : 0));
    bag.set("Loop", Variant::makeInt32(m_loop ? 1 : 0));
    bag.set("CurSign", Variant::makeVec3(m_curSign));
    bag.set("RandomModifier", Variant::makeVec3(m_randomModifier));
    bag.set("UseRandomModifier", Variant::makeInt32(m_useRandom ? 1 : 0));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x0015f020 MAModSubObjectScale::LoadProperties. The answer is the
// parent's (nothing reads it).
bool MAModSubObjectScale::loadProperties(const moe::PropertyBag& bag) {
    m_minScale = bag.get("MinScale", Variant::makeVec3(m_minScale)).asVec3();
    m_maxScale = bag.get("MaxScale", Variant::makeVec3(m_maxScale)).asVec3();
    m_scaleDelta = bag.get("ScaleDelta", Variant::makeVec3(m_scaleDelta)).asVec3();
    m_delay = bag.get("Delay", Variant::makeUInt32(m_delay)).asUInt32();
    m_pingPong = bag.get("PingPong", Variant::makeInt32(m_pingPong ? 1 : 0)).asInt32() != 0;
    m_loop = bag.get("Loop", Variant::makeInt32(m_loop ? 1 : 0)).asInt32() != 0;
    m_curSign = bag.get("CurSign", Variant::makeVec3(m_curSign)).asVec3();
    m_randomModifier = bag.get("RandomModifier", Variant::makeVec3(m_randomModifier)).asVec3();
    m_useRandom = bag.get("UseRandomModifier", Variant::makeInt32(m_useRandom ? 1 : 0)).asInt32() != 0;
    const bool loaded = MAModSubObject::loadProperties(bag); // MA 0x00122fe0
    if (m_delay != 0) {
        m_startTime = m_delay;
        m_timingFlags |= kUseStartTime;
    }
    return loaded;
}

} // namespace ma::game
