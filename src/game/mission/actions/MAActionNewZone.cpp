#include "game/mission/actions/MAActionNewZone.h"

#include "game/mission/actions/G29Pending.h"
#include "game/mission/actions/MAAction.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/Game.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x0016dfb0 MAActionNewZone::MAActionNewZone
MAActionNewZone::MAActionNewZone() {
    markAsSubclass();
}

// MA 0x0016e110 MAActionNewZone::Create
std::unique_ptr<MoeEntity> MAActionNewZone::create() {
    return std::make_unique<MAActionNewZone>();
}

// MA 0x0016e1c0 (scalar deleting), MA 0x0016e020 (the destructor)
MAActionNewZone::~MAActionNewZone() = default;

// MA 0x0016df00
const char* MAActionNewZone::typeName() const {
    return "Action New Zone";
}

// MA 0x0016e1e0 MAActionNewZone::CopyFrom. OpenMA: from an MAActionNewZone
// only (the original reads src's string unchecked).
void MAActionNewZone::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(engine::classId("MAActionNewZone")) && &src != this)
        m_nextMission = static_cast<const MAActionNewZone&>(src).m_nextMission;
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x0016ded0 MAActionNewZone::GetClassInfo
const moe::ClassInfo* MAActionNewZone::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionNewZone");
    return info;
}

// MA 0x0016e080 MAActionNewZone::Execute
void MAActionNewZone::perform(MoeEntity* /*source*/) {
    MoeEntity* player = PlayerList::getPlayer(0, nullptr);              // MA 0x000d2770
    if (player == nullptr || player_access::vehicle(player) == nullptr) // MA 0x000d2880
        return;
    const std::string path(m_nextMission.c_str());                  // a std::string of the characters
    Game::requestLevelChange(path, player_access::vehicle(player)); // MA 0x000ce8f0
}

// MA 0x0016e290 MAActionNewZone::SaveProperties
bool MAActionNewZone::saveProperties(moe::PropertyBag& bag) {
    bag.set("NextMission", Variant::makeString(m_nextMission));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x0016e340 MAActionNewZone::LoadProperties
bool MAActionNewZone::loadProperties(const moe::PropertyBag& bag) {
    const std::string name = bag.get("NextMission", Variant::makeString(m_nextMission)).asString();
    m_nextMission = name.substr(0, name.find('\0'));
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
