#include "game/subobj/MAModSubObjectState.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"

#include <array>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x0015d530 (unnamed; inlined in MA 0x0015d8a0 Create)
MAModSubObjectState::MAModSubObjectState() = default;

// MA 0x0015d8a0 MAModSubObjectState::Create
std::unique_ptr<MoeEntity> MAModSubObjectState::create() {
    return std::make_unique<MAModSubObjectState>();
}

// MA 0x0015d980 MAModSubObjectState::`scalar deleting dtor', MA 0x0015d580
// (the destructor), the listener's MA 0x0015d890
MAModSubObjectState::~MAModSubObjectState() = default;

// MA 0x0015d5b0 (unnamed)
const char* MAModSubObjectState::typeName() const {
    return "SubObject State";
}

// MA 0x00011b30 (the shared no-op)
void MAModSubObjectState::update(std::uint32_t dtMs) {
    (void)dtMs;
}

// MA 0x0015d830 MAModSubObjectState::CopyFrom. OpenMA: the bits are taken
// from a MAModSubObjectState only (the original asks, ignores the answer and
// reads src's field whatever src is).
void MAModSubObjectState::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAModSubObjectState")))
        m_subObjState = static_cast<const MAModSubObjectState&>(src).m_subObjState;
    MAModSubObject::copyFrom(src, keepIdentity); // MA 0x001225a0
}

// MA 0x0015d520 MAModSubObjectState::GetClassInfo
const moe::ClassInfo* MAModSubObjectState::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAModSubObjectState");
    return info;
}

// MA 0x0015d820 (unnamed)
const char* MAModSubObjectState::targetLabel() const {
    return "State - Node";
}

// MA 0x0015d570 (unnamed)
const char* MAModSubObjectState::helpText() const {
    return "Set game specifc values to a sub object";
}

// MA 0x00011690 (the shared `return true`)
bool MAModSubObjectState::isActiveNow() {
    return true;
}

// MA 0x0015dc30 MAModSubObjectState::SaveProperties
bool MAModSubObjectState::saveProperties(moe::PropertyBag& bag) {
    bag.set("SubObjState", Variant::makeUInt32(m_subObjState));
    return MAModSubObject::saveProperties(bag); // MA 0x00122dd0
}

// MA 0x0015dd10 MAModSubObjectState::LoadProperties
bool MAModSubObjectState::loadProperties(const moe::PropertyBag& bag) {
    m_subObjState = bag.get("SubObjState", Variant::makeUInt32(m_subObjState)).asUInt32();
    return MAModSubObject::loadProperties(bag); // MA 0x00122fe0
}

// MA 0x0015d870 MAModSubObjectState::WeaponBayBit: the table 0x0034d224.
std::uint32_t MAModSubObjectState::weaponBayBit(std::uint32_t bay) {
    static constexpr std::array<std::uint32_t, kWeaponBays> kBits = {
        0x4, 0x8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x200, 0x10000, 0x20000, 0x40000, 0x80000, 0x100000};
    if (bay < kWeaponBays)
        return kBits[bay];
    return 0;
}

} // namespace ma::game
