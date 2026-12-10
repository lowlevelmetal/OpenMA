#include "game/mission/MALevelChange.h"

#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/entity/MACorporal.h"
#include "game/mission/PropertyHelpers.h"
#include "game/world/Game.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using mission_detail::cString;
using moe::Variant;

// MA 0x0017b8a0 MALevelChange::MALevelChange
MALevelChange::MALevelChange() {
    m_flags = (m_flags & ~engine::moe_flag::Group) | 0x500u;
}

// MA 0x0017b9a0 MALevelChange::Create
std::unique_ptr<MoeEntity> MALevelChange::create() {
    return std::make_unique<MALevelChange>();
}

// MA 0x0017ba50 MALevelChange::ScalarDeletingDtor, MA 0x0017b930
MALevelChange::~MALevelChange() = default;

// MA 0x0017b6a0
const char* MALevelChange::typeName() const {
    return "Level Change Trigger";
}

// MA 0x0017b790 MALevelChange::Update. The original asks IsKindOf(MACorporal)
// of the vehicle and ignores the answer, then reads its body. OpenMA: a
// vehicle that is no MACorporal, or has no body, is not in range.
void MALevelChange::update(std::uint32_t dtMs) {
    if (m_vehicle != nullptr && m_vehicle->isKindOf(classId("MACorporal"))) {
        const engine::MoePhysicsBody* body =
            static_cast<MACorporal*>(m_vehicle)->physicsBody(); // MA 0x000e5e30
        if (body != nullptr) {
            const Vec3& at = body->state().position; // body +0x48
            const float dx = static_cast<float>(static_cast<X87>(m_position.x) - at.x);
            const float dy = static_cast<float>(static_cast<X87>(m_position.y) - at.y);
            const float dz = static_cast<float>(static_cast<X87>(m_position.z) - at.z);
            if (math::fastLength3(dx, dy, dz) < m_changeRadius)     // MA 0x001f5900
                Game::requestLevelChange(m_nextMission, m_vehicle); // MA 0x000ce8f0
        }
    }
    MADummyObj::update(dtMs); // MA 0x00124720
}

// MA 0x0017b880 (named maybe_MALevelChange::Activate)
bool MALevelChange::activate() {
    if (!MADummyObj::activate()) // MA 0x00122280
        return false;
    findVehicle();
    return true;
}

// MA 0x0017b830 (unnamed). The original asks IsKindOf(MACorporal) of the
// vehicle and ignores the answer.
bool MALevelChange::findVehicle() {
    engine::MoeEntityLibrary* lib = library();
    MoeEntity* root = lib != nullptr ? lib->root() : nullptr; // MA 0x00071640
    if (root == nullptr)
        return false;
    MoeEntity* input = lib->findFirstOfClass(*root, classId("MAInput")); // MA 0x0006bdc0
    if (input == nullptr)
        return false;
    m_vehicle = input->parent();
    return true;
}

// MA 0x0017bb00 MALevelChange::CopyFrom. The original asks
// IsKindOf(MALevelChange) and ignores the answer. OpenMA: copied only from an
// MALevelChange.
void MALevelChange::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MALevelChange")) && &src != this) {
        const auto& c = static_cast<const MALevelChange&>(src);
        m_changeRadius = c.m_changeRadius;
        m_nextMission = c.m_nextMission;
    }
    MADummyObj::copyFrom(src, keepIdentity); // MA 0x0017c1f0
}

// MA 0x0017b680 MALevelChange::GetClassInfo
const moe::ClassInfo* MALevelChange::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MALevelChange");
    return info;
}

// MA 0x0017bb60 MALevelChange::SaveProperties
bool MALevelChange::saveProperties(moe::PropertyBag& bag) {
    bag.set("RadiusChange", Variant::makeFloat(m_changeRadius));
    bag.set("NextMission", Variant::makeString(m_nextMission)); // MA 0x0002c950
    return MADummyObj::saveProperties(bag);                     // MA 0x0017c4a0
}

// MA 0x0017bcc0 MALevelChange::LoadProperties
bool MALevelChange::loadProperties(const moe::PropertyBag& bag) {
    m_changeRadius = bag.get("RadiusChange", Variant::makeFloat(m_changeRadius)).asFloat();
    m_nextMission = cString(bag.get("NextMission", Variant::makeString(m_nextMission)));
    return MADummyObj::loadProperties(bag); // MA 0x0017c580
}

} // namespace ma::game
