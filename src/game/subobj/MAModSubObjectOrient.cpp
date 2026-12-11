#include "game/subobj/MAModSubObjectOrient.h"

#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

namespace {

// Degrees to radians (MA 0x002ea128).
constexpr float kDegToRad = 0.017453292f;

} // namespace

// MA 0x001626a0 MAModSubObjectOrient::MAModSubObjectOrient
MAModSubObjectOrient::MAModSubObjectOrient() = default;

// MA 0x001629f0 MAModSubObjectOrient::Create
std::unique_ptr<MoeEntity> MAModSubObjectOrient::create() {
    return std::make_unique<MAModSubObjectOrient>();
}

// MA 0x001626f0 (scalar deleting), MA 0x001624f0 (the destructor), the
// listener's MA 0x00162690
MAModSubObjectOrient::~MAModSubObjectOrient() = default;

// MA 0x00162520 (unnamed)
const char* MAModSubObjectOrient::typeName() const {
    return "SubObject Orientation";
}

// MA 0x00162620 (unnamed). OpenMA: the fields are taken from a
// MAModSubObjectOrient only (the original asks, ignores the answer and reads
// src's fields whatever src is).
void MAModSubObjectOrient::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectOrient"))) {
        const auto& m = static_cast<const MAModSubObjectOrient&>(src);
        m_orientation = m.m_orientation;
        m_setX = m.m_setX;
        m_setY = m.m_setY;
        m_setZ = m.m_setZ;
    }
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x001624e0 MAModSubObjectOrient::GetClassInfo
const moe::ClassInfo* MAModSubObjectOrient::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectOrient");
    return info;
}

// MA 0x00162610 (unnamed)
const char* MAModSubObjectOrient::targetLabel() const {
    return "Orient - Node";
}

// MA 0x001628e0 MAModSubObjectOrient::Update
bool MAModSubObjectOrient::isActiveNow() {
    if (!MAModSubObject::isActiveNow()) // MA 0x00122590
        return true;
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    Transform rotation = bound->rotation(); // MA 0x0004c210, copied
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    rotation.getEuler(&yaw, &pitch, &roll); // MA 0x001f5750
    if (m_setX != 0)
        yaw = static_cast<float>(X87(m_orientation.x) * X87(kDegToRad));
    if (m_setY != 0)
        pitch = static_cast<float>(X87(m_orientation.y) * X87(kDegToRad));
    if (m_setZ != 0)
        roll = static_cast<float>(X87(m_orientation.z) * X87(kDegToRad));
    rotation.setEuler(yaw, pitch, roll); // MA 0x001f5580
    bound->setRotation(rotation);        // slot 13 (+0x34)
    return true;
}

// MA 0x00162aa0 MAModSubObjectOrient::SaveProperties
bool MAModSubObjectOrient::saveProperties(moe::PropertyBag& bag) {
    bag.set("Orientation", Variant::makeVec3(m_orientation));
    bag.set("SetX", Variant::makeInt32(m_setX));
    bag.set("SetY", Variant::makeInt32(m_setY));
    bag.set("SetZ", Variant::makeInt32(m_setZ));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x00162d60 MAModSubObjectOrient::LoadProperties
bool MAModSubObjectOrient::loadProperties(const moe::PropertyBag& bag) {
    m_orientation = bag.get("Orientation", Variant::makeVec3(m_orientation)).asVec3();
    m_setX = bag.get("SetX", Variant::makeInt32(m_setX)).asInt32();
    m_setY = bag.get("SetY", Variant::makeInt32(m_setY)).asInt32();
    m_setZ = bag.get("SetZ", Variant::makeInt32(m_setZ)).asInt32();
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

} // namespace ma::game
