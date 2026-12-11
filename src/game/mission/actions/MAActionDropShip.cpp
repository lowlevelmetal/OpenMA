#include "game/mission/actions/MAActionDropShip.h"

#include "game/mission/actions/ActionClassIds.h"
#include "game/mission/actions/MAAction.h"
#include "game/units/MAFlyer.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x001675d0 (unnamed; the constructor)
MAActionDropShip::MAActionDropShip() {
    markAsSubclass();
}

// MA 0x00167780 MAActionDropShip::Create
std::unique_ptr<MoeEntity> MAActionDropShip::create() {
    return std::make_unique<MAActionDropShip>();
}

// MA 0x00167610 (scalar deleting), MA 0x00167440 (the destructor)
MAActionDropShip::~MAActionDropShip() = default;

// MA 0x00167b00 (named maybe_MAActionDropShip::PostLoad)
bool MAActionDropShip::validate(void* context, std::string& error) {
    if (!MoeEntity::validate(context, error)) // MA 0x00070e90
        return false;
    if (m_entityUid == 0 || findInLibrary(m_entityUid) != nullptr)
        return true;
    error = "DropShip Entity is not found in current database";
    return false;
}

// MA 0x001674b0
const char* MAActionDropShip::typeName() const {
    return "Action - DropShip TakeOff/Land";
}

// MA 0x00167460 MAActionDropShip::CopyFrom. OpenMA: from an MAActionDropShip
// only (the original reads src's fields unchecked).
void MAActionDropShip::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionDropShip"))) {
        const auto& s = static_cast<const MAActionDropShip&>(src);
        m_takeOff = s.m_takeOff;
        m_land = s.m_land;
        m_crash = s.m_crash;
        m_entityUid = s.m_entityUid;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x00167430 MAActionDropShip::GetClassInfo
const moe::ClassInfo* MAActionDropShip::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionDropShip");
    return info;
}

// MA 0x00167580 MAActionDropShip::Execute
void MAActionDropShip::perform(MoeEntity* /*source*/) {
    if (m_entityUid == 0)
        return;
    MoeEntity* flyer = findInLibrary(m_entityUid);
    if (flyer == nullptr || !flyer->isKindOf(action_ids::MAFlyer()))
        return;
    // MAFlyer +0x447, +0x446, +0x445 (unit G10)
    static_cast<MAFlyer*>(flyer)->setDropShipOrders(m_takeOff, m_land, m_crash);
}

// MA 0x00167860 MAActionDropShip::SaveProperties
bool MAActionDropShip::saveProperties(moe::PropertyBag& bag) {
    bag.set("TakeOff", Variant::makeInt32(m_takeOff ? 1 : 0));
    bag.set("Land", Variant::makeInt32(m_land ? 1 : 0));
    bag.set("Crash", Variant::makeInt32(m_crash ? 1 : 0));
    bag.set("ActionEntity", Variant::makeUInt32(m_entityUid));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x00167b60 MAActionDropShip::LoadProperties
bool MAActionDropShip::loadProperties(const moe::PropertyBag& bag) {
    m_takeOff = bag.get("TakeOff", Variant::makeInt32(m_takeOff ? 1 : 0)).asInt32() != 0;
    m_land = bag.get("Land", Variant::makeInt32(m_land ? 1 : 0)).asInt32() != 0;
    m_crash = bag.get("Crash", Variant::makeInt32(m_crash ? 1 : 0)).asInt32() != 0;
    m_entityUid = bag.get("ActionEntity", Variant::makeUInt32(m_entityUid)).asUInt32();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
