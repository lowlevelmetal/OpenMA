#include "game/subobj/MAModSubObjectPosition.h"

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

// MA 0x0015a400 MAModSubObjectPosition::MAModSubObjectPosition
MAModSubObjectPosition::MAModSubObjectPosition() = default;

// MA 0x0015a920 MAModSubObjectPosition::Create
std::unique_ptr<MoeEntity> MAModSubObjectPosition::create() {
    return std::make_unique<MAModSubObjectPosition>();
}

// MA 0x0015a490 (scalar deleting), MA 0x0015a140 (the destructor), the
// listener's MA 0x0015a3f0
MAModSubObjectPosition::~MAModSubObjectPosition() = default;

// MA 0x0015a170 MAModSubObjectPosition::Reset
bool MAModSubObjectPosition::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    m_played = false;
    return true;
}

// MA 0x0015a330 (unnamed). OpenMA: the fields are taken from a
// MAModSubObjectPosition only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MAModSubObjectPosition::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectPosition"))) {
        const auto& m = static_cast<const MAModSubObjectPosition&>(src);
        m_offset = m.m_offset;
        m_originalPosition = m.m_originalPosition;
        m_randMin = m.m_randMin;
        m_randMax = m.m_randMax;
        m_loop = m.m_loop;
        m_played = m.m_played;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x0015a130 MAModSubObjectPosition::GetClassInfo
const moe::ClassInfo* MAModSubObjectPosition::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectPosition");
    return info;
}

// MA 0x0015a320 (unnamed)
const char* MAModSubObjectPosition::targetLabel() const {
    return "Position Offset - Node";
}

// MA 0x0015a7f0 MAModSubObjectPosition::Update. The three draws come in x, y,
// z order with RandMax as the first bound and RandMin as the second (the
// original pushes them that way); the x and y draws are stored as floats,
// the z draw stays on the x87 stack. offset + original is summed unrounded
// for x and y, rounded to float for z, before its draw is added.
bool MAModSubObjectPosition::isActiveNow() {
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    if (m_captureOriginal) {
        m_originalPosition = bound->position(); // MA 0x0004c200
        m_captureOriginal = false;
    }
    if (m_played && !m_loop)
        return true;
    m_played = true;
    GameRandom& random = GameRandom::get();                                               // MA 0x000c74a0
    const float rx = static_cast<float>(random.randFloatRange(m_randMax.x, m_randMin.x)); // MA 0x001f7110
    const float ry = static_cast<float>(random.randFloatRange(m_randMax.y, m_randMin.y));
    const X87 rz = random.randFloatRange(m_randMax.z, m_randMin.z);
    const X87 sumX = X87(m_offset.x) + X87(m_originalPosition.x);
    const X87 sumY = X87(m_offset.y) + X87(m_originalPosition.y);
    const float sumZ = static_cast<float>(X87(m_offset.z) + X87(m_originalPosition.z));
    const Vec3 position{static_cast<float>(sumX + X87(rx)), static_cast<float>(sumY + X87(ry)),
                        static_cast<float>(X87(sumZ) + rz)};
    bound->setPosition(position); // slot 12 (+0x30)
    return true;
}

// MA 0x0015a9d0 MAModSubObjectPosition::SaveProperties
bool MAModSubObjectPosition::saveProperties(moe::PropertyBag& bag) {
    bag.set("Position", Variant::makeVec3(m_offset));
    bag.set("OriginalPosition", Variant::makeVec3(m_originalPosition));
    bag.set("RandMin", Variant::makeVec3(m_randMin));
    bag.set("RandMax", Variant::makeVec3(m_randMax));
    bag.set("Loop", Variant::makeInt32(m_loop ? 1 : 0));
    bag.set("Played", Variant::makeInt32(m_played ? 1 : 0));
    bag.set("Delay", Variant::makeUInt32(m_startTime)); // the schedule's StartTime (+0x74)
    return MAModSubObject::saveProperties(bag);         // MA 0x00122dd0
}

// MA 0x0015ae60 MAModSubObjectPosition::LoadProperties. The answer is the
// parent's (nothing reads it).
bool MAModSubObjectPosition::loadProperties(const moe::PropertyBag& bag) {
    m_offset = bag.get("Position", Variant::makeVec3(m_offset)).asVec3();
    m_originalPosition = bag.get("OriginalPosition", Variant::makeVec3(m_originalPosition)).asVec3();
    m_randMin = bag.get("RandMin", Variant::makeVec3(m_randMin)).asVec3();
    m_randMax = bag.get("RandMax", Variant::makeVec3(m_randMax)).asVec3();
    m_loop = bag.get("Loop", Variant::makeInt32(m_loop ? 1 : 0)).asInt32() != 0;
    m_played = bag.get("Played", Variant::makeInt32(m_played ? 1 : 0)).asInt32() != 0;
    m_delay = bag.get("Delay", Variant::makeUInt32(m_delay)).asUInt32();
    const bool loaded = MAModSubObject::loadProperties(bag); // MA 0x00122fe0
    if (m_delay != 0) {
        m_startTime = m_delay;
        m_timingFlags |= kUseStartTime;
    }
    return loaded;
}

} // namespace ma::game
