#include "game/player/G03Pending.h"

#include "core/Pending.h"

namespace ma::game::g03_pending {

using engine::MoeEntity;

// --- G43 -----------------------------------------------------------------------------------------

TargetList* TargetList_create() {
    MA_PENDING(0x00116640, "TargetList::TargetList");
    return nullptr;
}

void TargetList_destroy(TargetList* /*list*/) {
    MA_PENDING(0x001166d0, "TargetList::~TargetList");
}

} // namespace ma::game::g03_pending
