#include "game/ai/MAWaypoint.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x00176880 MAWaypoint::MAWaypoint
MAWaypoint::MAWaypoint() {
    m_flags = (m_flags & ~ma_flag::Flag400) | ma_flag::NoDamage | engine::moe_flag::Group;
}

// MA 0x00176a80 MAWaypoint::Create
std::unique_ptr<MoeEntity> MAWaypoint::create() {
    return std::make_unique<MAWaypoint>();
}

// MA 0x00176900 MAWaypoint::ScalarDeletingDtor, MA 0x001766e0
MAWaypoint::~MAWaypoint() = default;

// MA 0x00176750 (named maybe_MAWaypoint::PostLoad)
bool MAWaypoint::validate(void* context, std::string& error) {
    return MAEntity::validate(context, error); // MA 0x00103f50
}

// MA 0x00176770 MAWaypoint::IsValidParent
bool MAWaypoint::isValidParent(MoeEntity* parent) {
    return parent != nullptr && parent->isKindOf(classId("MAWaypointGroup"));
}

// MA 0x00176760
const char* MAWaypoint::typeName() const {
    return "Waypoint";
}

// MA 0x00176820 MAWaypoint::CopyFrom. OpenMA: the fields are read only from
// another MAWaypoint (the original's kind test is an assertion whose answer
// is dropped).
void MAWaypoint::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAWaypoint"))) {
        const auto& w = static_cast<const MAWaypoint&>(src);
        m_pauseTime = w.m_pauseTime;
        if (!keepIdentity) {
            m_pathNode.copyFrom(w.m_pathNode); // MA 0x0021b5f0
            m_speed = w.m_speed;
        }
    }
    MADummyObj::copyFrom(src, keepIdentity); // MA 0x0017c1f0
}

// MA 0x001766d0 MAWaypoint::GetClassInfo
const moe::ClassInfo* MAWaypoint::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAWaypoint");
    return info;
}

// MA 0x00176a40 (unnamed)
void MAWaypoint::setPosition(const Vec3& position) {
    m_position = position;
    m_pathNode.m_position = position;
}

// MA 0x00176b30 MAWaypoint::SaveProperties
bool MAWaypoint::saveProperties(moe::PropertyBag& bag) {
    bag.set("WptPauseTime", Variant::makeFloat(m_pauseTime));
    bag.set("WptSpeed", Variant::makeFloat(m_speed));
    bag.set("Jump", Variant::makeInt32(m_jump ? 1 : 0));
    return MADummyObj::saveProperties(bag); // MA 0x0017c4a0
}

// MA 0x00176d50 MAWaypoint::LoadProperties: AsFloat's x87 results stored as
// floats.
bool MAWaypoint::loadProperties(const moe::PropertyBag& bag) {
    m_pauseTime = bag.get("WptPauseTime", Variant::makeFloat(m_pauseTime)).asFloat();
    m_speed = bag.get("WptSpeed", Variant::makeFloat(m_speed)).asFloat();
    m_jump = bag.get("Jump", Variant::makeInt32(0)).asInt32() != 0;
    return MADummyObj::loadProperties(bag); // MA 0x0017c580
}

} // namespace ma::game
