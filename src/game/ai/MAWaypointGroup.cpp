#include "game/ai/MAWaypointGroup.h"

#include "engine/bootstrap/Registry.h"
#include "game/ai/MAWaypoint.h"
#include "game/gui/ComponentColor.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x00177230 MAWaypointGroup::MAWaypointGroup
MAWaypointGroup::MAWaypointGroup() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x001774a0 MAWaypointGroup::Create
std::unique_ptr<MoeEntity> MAWaypointGroup::create() {
    return std::make_unique<MAWaypointGroup>();
}

// MA 0x00177290 MAWaypointGroup::ScalarDeletingDtor, MA 0x00176fa0
MAWaypointGroup::~MAWaypointGroup() = default;

// MA 0x00176fd0 MAWaypointGroup::IsValidParent
bool MAWaypointGroup::isValidParent(MoeEntity* parent) {
    if (parent == nullptr)
        return false;
    if (!parent->isKindOf(classId("MAMover")) && !parent->isKindOf(classId("MAEvent")) &&
        !parent->isKindOf(classId("MACameraPan")))
        return false;
    return MoeEntity::isValidParent(parent); // MA 0x00070d30 (true)
}

// MA 0x00176fc0
const char* MAWaypointGroup::typeName() const {
    return "Waypoint Group";
}

// MA 0x001772b0 (named maybe_MAWaypointGroup::Activate)
bool MAWaypointGroup::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    m_current = findChildOfClass(classId("MAWaypoint")); // MA 0x0006d6f0
    m_forward = true;
    return true;
}

// MA 0x00177420 MAWaypointGroup::CopyFrom. OpenMA: the fields are read only
// from another MAWaypointGroup (the original's kind test is an assertion
// whose answer is dropped).
void MAWaypointGroup::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAWaypointGroup"))) {
        const auto& g = static_cast<const MAWaypointGroup&>(src);
        if (!keepIdentity) {
            m_groupColor = g.m_groupColor;
            m_stayOnPath = g.m_stayOnPath;
        }
        m_traverseType = g.m_traverseType;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00176f90 MAWaypointGroup::GetClassInfo
const moe::ClassInfo* MAWaypointGroup::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAWaypointGroup");
    return info;
}

// MA 0x001775d0 MAWaypointGroup::SaveProperties
bool MAWaypointGroup::saveProperties(moe::PropertyBag& bag) {
    bag.set("TraverseType", Variant::makeInt32(m_traverseType));
    bag.set("GroupColor", colourVariant(m_groupColor)); // MA 0x00087fd0
    bag.set("StayOnPath", Variant::makeInt32(m_stayOnPath ? 1 : 0));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x001777c0 MAWaypointGroup::LoadProperties
bool MAWaypointGroup::loadProperties(const moe::PropertyBag& bag) {
    m_traverseType = bag.get("TraverseType", Variant::makeInt32(m_traverseType)).asInt32();
    m_groupColor =
        variantColour(bag.get("GroupColor", colourVariant(m_groupColor))); // MA 0x00087fd0, 0x00088460
    m_stayOnPath = bag.get("StayOnPath", Variant::makeInt32(m_stayOnPath ? 1 : 0)).asInt32() != 0;
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x00177110 (unnamed)
bool MAWaypointGroup::nextWaypoint() {
    MoeEntity* current = m_current;
    m_current = nullptr;
    if (current == nullptr)
        return false;
    const std::uint32_t waypoint = classId("MAWaypoint");
    MoeEntity* next = m_forward ? current->findNextSiblingOfClass(waypoint)  // MA 0x0006d760
                                : current->findPrevSiblingOfClass(waypoint); // MA 0x0006d7d0
    if (next == nullptr) {
        switch (m_traverseType) {
        case Loop:
            next = findChildOfClass(waypoint); // MA 0x0006d6f0
            break;
        case Reverse:
            if (!m_forward && current == findChildOfClass(waypoint))
                return false;
            next = current->findPrevSiblingOfClass(waypoint);
            m_forward = false;
            break;
        case PingPong:
            if (!m_forward) {
                next = current->findNextSiblingOfClass(waypoint);
                m_forward = true;
            } else {
                next = current->findPrevSiblingOfClass(waypoint);
                m_forward = false;
            }
            break;
        default:
            return false;
        }
        if (next == nullptr)
            return false;
    }
    m_current = next;
    return true;
}

// MA 0x00177200 (unnamed)
bool MAWaypointGroup::startRoute() {
    m_current = findChildOfClass(classId("MAWaypoint")); // MA 0x0006d6f0
    m_forward = true;
    return m_current != nullptr;
}

// MA 0x00177550 (unnamed)
bool MAWaypointGroup::collectPositions(std::vector<Vec3>& out) const {
    const std::uint32_t waypoint = classId("MAWaypoint");
    MoeEntity* w = findChildOfClass(waypoint); // MA 0x0006d6f0
    if (w == nullptr)
        return false;
    do {
        out.push_back(static_cast<MAWaypoint*>(w)->position()); // slot 24 (+0x60)
        w = w->findNextSiblingOfClass(waypoint);                // MA 0x0006d760
    } while (w != nullptr);
    return true;
}

} // namespace ma::game
