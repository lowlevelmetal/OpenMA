#include "game/player/G03Pending.h"

#include "core/Pending.h"

namespace ma::game::g03_pending {

using engine::MoeEntity;

// --- G33 -----------------------------------------------------------------------------------------

bool Profile_invertY(int /*profile*/) {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the profile's +0x11c invert Y)");
    return true; // a new profile's value
}

std::int32_t Profile_stickScheme(int /*profile*/) {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the profile's +0x120 thumbsticks)");
    return 0;
}

std::int32_t Profile_buttonScheme(int /*profile*/) {
    MA_PENDING(0x00089ac0, "MACampaignManager::CreateDefaultProfile (the profile's +0x124 buttons)");
    return 0;
}

// --- G43 -----------------------------------------------------------------------------------------

TargetList* TargetList_create() {
    MA_PENDING(0x00116640, "TargetList::TargetList");
    return nullptr;
}

void TargetList_destroy(TargetList* /*list*/) {
    MA_PENDING(0x001166d0, "TargetList::~TargetList");
}

} // namespace ma::game::g03_pending
